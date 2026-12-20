/**
 * @file test_lin_diag.c
 * @brief Responder diagnostic server: exact response bytes.
 */
#include <string.h>

#include "unity.h"
#include "lin_diag.h"

static uint16_t fake_count(lin_error_t err, void *ctx)
{
    (void)ctx;
    switch (err) {
    case LIN_ERR_NO_RESPONSE: return 0x0102;
    case LIN_ERR_CHECKSUM:    return 0x0003;
    case LIN_ERR_BIT:         return 0x0000;
    case LIN_ERR_FRAMING:     return 0x0A0B;
    default:                  return 0xFFFF;
    }
}

static const lin_diag_io_t io = { fake_count, NULL };
static uint8_t resp[64];

void setUp(void) { memset(resp, 0, sizeof resp); }
void tearDown(void) {}

static size_t ask(const uint8_t *req, size_t len)
{
    return lin_diag_handle(&io, req, len, resp, sizeof resp);
}

static void read_by_identifier_product_id(void)
{
    const uint8_t req[] = { 0xB2, 0x00, 0xFF, 0x7F, 0xFF, 0xFF };
    const uint8_t expected[] = { 0xF2, 0xFF, 0x7F, 0x01, 0x00, 0x01 };
    TEST_ASSERT_EQUAL_size_t(6, ask(req, sizeof req));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, resp, 6);
}

static void read_by_identifier_own_function_id(void)
{
    const uint8_t req[] = { 0xB2, 0x00, 0xFF, 0x7F, 0x01, 0x00 };
    TEST_ASSERT_EQUAL_size_t(6, ask(req, sizeof req));
}

static void read_by_identifier_other_supplier_no_response(void)
{
    const uint8_t req[] = { 0xB2, 0x00, 0x34, 0x12, 0xFF, 0xFF };
    TEST_ASSERT_EQUAL_size_t(0, ask(req, sizeof req));
}

static void read_by_identifier_other_id_rejected(void)
{
    const uint8_t req[] = { 0xB2, 0x05, 0xFF, 0x7F, 0xFF, 0xFF };
    const uint8_t expected[] = { 0x7F, 0xB2, 0x12 };
    TEST_ASSERT_EQUAL_size_t(3, ask(req, sizeof req));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, resp, 3);
}

static void read_sw_version(void)
{
    const uint8_t req[] = { 0x22, 0xF1, 0x95 };
    const uint8_t expected[] = { 0x62, 0xF1, 0x95, '0', '.', '1', '.', '0' };
    TEST_ASSERT_EQUAL_size_t(8, ask(req, sizeof req));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, resp, 8);
}

static void read_serial_number(void)
{
    const uint8_t req[] = { 0x22, 0xF1, 0x8C };
    TEST_ASSERT_EQUAL_size_t(19, ask(req, sizeof req));
    TEST_ASSERT_EQUAL_HEX8(0x62, resp[0]);
    TEST_ASSERT_EQUAL_HEX8(0xF1, resp[1]);
    TEST_ASSERT_EQUAL_HEX8(0x8C, resp[2]);
    TEST_ASSERT_EQUAL_MEMORY("LDM-0000-0000-01", &resp[3], 16);
}

static void read_error_counters(void)
{
    const uint8_t req[] = { 0x22, 0x01, 0x00 };
    const uint8_t expected[] = { 0x62, 0x01, 0x00, 0x01, 0x02, 0x00, 0x03, 0x00, 0x00, 0x0A, 0x0B };
    TEST_ASSERT_EQUAL_size_t(11, ask(req, sizeof req));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, resp, 11);
}

static void unknown_did_rejected(void)
{
    const uint8_t req[] = { 0x22, 0x12, 0x34 };
    const uint8_t expected[] = { 0x7F, 0x22, 0x31 };
    TEST_ASSERT_EQUAL_size_t(3, ask(req, sizeof req));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, resp, 3);
}

static void unknown_service_rejected(void)
{
    const uint8_t req[] = { 0x10, 0x01 };
    const uint8_t expected[] = { 0x7F, 0x10, 0x11 };
    TEST_ASSERT_EQUAL_size_t(3, ask(req, sizeof req));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, resp, 3);
}

static void short_request_ignored(void)
{
    const uint8_t req[] = { 0x22 };
    TEST_ASSERT_EQUAL_size_t(0, ask(req, 0));
    const uint8_t expected[] = { 0x7F, 0x22, 0x13 };   /* 0x22 without a DID: wrong length */
    TEST_ASSERT_EQUAL_size_t(3, ask(req, 1));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, resp, 3);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(read_by_identifier_product_id);
    RUN_TEST(read_by_identifier_own_function_id);
    RUN_TEST(read_by_identifier_other_supplier_no_response);
    RUN_TEST(read_by_identifier_other_id_rejected);
    RUN_TEST(read_sw_version);
    RUN_TEST(read_serial_number);
    RUN_TEST(read_error_counters);
    RUN_TEST(unknown_did_rejected);
    RUN_TEST(unknown_service_rejected);
    RUN_TEST(short_request_ignored);
    return UNITY_END();
}
