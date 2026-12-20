/**
 * @file lin_diag.h
 * @brief Responder diagnostic server (NAD 0x02): 0xB2 ReadByIdentifier and UDS 0x22.
 *
 * 0xB2 id 0 -> supplier 0x7FFF, function 0x0001, variant 0x01.
 * 0x22 F195 software version, F18C serial number, 0100 error counters
 * (no response, checksum, bit, framing; u16 big-endian each).
 */
#ifndef LIN_DIAG_H
#define LIN_DIAG_H

#include <stddef.h>

#include "lin_node.h"

#define LIN_DIAG_NAD          0x02u
#define LIN_DIAG_SUPPLIER_ID  0x7FFFu   /* also the supplier wildcard */
#define LIN_DIAG_FUNCTION_ID  0x0001u
#define LIN_DIAG_FUNCTION_ANY 0xFFFFu
#define LIN_DIAG_VARIANT      0x01u
#define LIN_DIAG_SW_VERSION   "0.1.0"
#define LIN_DIAG_SERIAL       "LDM-0000-0000-01"

#define LIN_DIAG_DID_SW_VERSION 0xF195u
#define LIN_DIAG_DID_SERIAL     0xF18Cu
#define LIN_DIAG_DID_ERRORS     0x0100u

typedef struct {
    uint16_t (*error_count)(lin_error_t err, void *ctx);
    void *ctx;
} lin_diag_io_t;

/** Answer one request; returns the response length (0 = no response). */
size_t lin_diag_handle(const lin_diag_io_t *io, const uint8_t *req, size_t len, uint8_t *resp, size_t capacity);

#endif /* LIN_DIAG_H */
