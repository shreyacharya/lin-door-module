/**
 * @file lin_diag.c
 * @brief Responder diagnostic services. Requests that are not for this product (other
 *        supplier or function ID in 0xB2) get no response at all, as LIN 2.x requires.
 */
#include "lin_diag.h"

#include <string.h>

#define SID_READ_BY_ID       0xB2u
#define SID_READ_DATA_BY_ID  0x22u
#define POSITIVE_OFFSET      0x40u
#define NEGATIVE_RESPONSE    0x7Fu
#define NRC_SERVICE_NOT_SUPPORTED 0x11u
#define NRC_SUBFUNCTION_NOT_SUPPORTED 0x12u
#define NRC_WRONG_LENGTH     0x13u
#define NRC_OUT_OF_RANGE     0x31u
#define READ_BY_ID_PRODUCT   0x00u

static size_t negative(uint8_t sid, uint8_t nrc, uint8_t *resp, size_t capacity)
{
    if (capacity < 3u) {
        return 0u;
    }
    resp[0] = NEGATIVE_RESPONSE;
    resp[1] = sid;
    resp[2] = nrc;
    return 3u;
}

static size_t read_by_identifier(const uint8_t *req, size_t len, uint8_t *resp, size_t capacity)
{
    if (len < 6u) {
        return negative(SID_READ_BY_ID, NRC_WRONG_LENGTH, resp, capacity);
    }
    uint16_t supplier = (uint16_t)(req[2] | (req[3] << 8));
    uint16_t function = (uint16_t)(req[4] | (req[5] << 8));
    if (supplier != LIN_DIAG_SUPPLIER_ID ||
        (function != LIN_DIAG_FUNCTION_ID && function != LIN_DIAG_FUNCTION_ANY)) {
        return 0u;   /* addressed to another product */
    }
    if (req[1] != READ_BY_ID_PRODUCT) {
        return negative(SID_READ_BY_ID, NRC_SUBFUNCTION_NOT_SUPPORTED, resp, capacity);
    }
    if (capacity < 6u) {
        return 0u;
    }
    resp[0] = SID_READ_BY_ID + POSITIVE_OFFSET;
    resp[1] = (uint8_t)(LIN_DIAG_SUPPLIER_ID & 0xFFu);
    resp[2] = (uint8_t)(LIN_DIAG_SUPPLIER_ID >> 8);
    resp[3] = (uint8_t)(LIN_DIAG_FUNCTION_ID & 0xFFu);
    resp[4] = (uint8_t)(LIN_DIAG_FUNCTION_ID >> 8);
    resp[5] = LIN_DIAG_VARIANT;
    return 6u;
}

static size_t positive_did(uint16_t did, const uint8_t *data, size_t data_len, uint8_t *resp, size_t capacity)
{
    if (capacity < 3u + data_len) {
        return 0u;
    }
    resp[0] = SID_READ_DATA_BY_ID + POSITIVE_OFFSET;
    resp[1] = (uint8_t)(did >> 8);
    resp[2] = (uint8_t)(did & 0xFFu);
    memcpy(&resp[3], data, data_len);
    return 3u + data_len;
}

static size_t read_data_by_id(const lin_diag_io_t *io, const uint8_t *req, size_t len, uint8_t *resp, size_t capacity)
{
    if (len < 3u) {
        return negative(SID_READ_DATA_BY_ID, NRC_WRONG_LENGTH, resp, capacity);
    }
    uint16_t did = (uint16_t)((req[1] << 8) | req[2]);
    switch (did) {
    case LIN_DIAG_DID_SW_VERSION:
        return positive_did(did, (const uint8_t *)LIN_DIAG_SW_VERSION, sizeof LIN_DIAG_SW_VERSION - 1u, resp, capacity);
    case LIN_DIAG_DID_SERIAL:
        return positive_did(did, (const uint8_t *)LIN_DIAG_SERIAL, sizeof LIN_DIAG_SERIAL - 1u, resp, capacity);
    case LIN_DIAG_DID_ERRORS: {
        static const lin_error_t reported[] = { LIN_ERR_NO_RESPONSE, LIN_ERR_CHECKSUM, LIN_ERR_BIT, LIN_ERR_FRAMING };
        uint8_t counts[2u * (sizeof reported / sizeof reported[0])];
        for (size_t i = 0u; i < sizeof reported / sizeof reported[0]; i++) {
            uint16_t n = io->error_count(reported[i], io->ctx);
            counts[2u * i] = (uint8_t)(n >> 8);
            counts[2u * i + 1u] = (uint8_t)(n & 0xFFu);
        }
        return positive_did(did, counts, sizeof counts, resp, capacity);
    }
    default:
        return negative(SID_READ_DATA_BY_ID, NRC_OUT_OF_RANGE, resp, capacity);
    }
}

size_t lin_diag_handle(const lin_diag_io_t *io, const uint8_t *req, size_t len, uint8_t *resp, size_t capacity)
{
    if (len == 0u) {
        return 0u;
    }
    switch (req[0]) {
    case SID_READ_BY_ID:
        return read_by_identifier(req, len, resp, capacity);
    case SID_READ_DATA_BY_ID:
        return read_data_by_id(io, req, len, resp, capacity);
    default:
        return negative(req[0], NRC_SERVICE_NOT_SUPPORTED, resp, capacity);
    }
}
