/**
 * @file test_lin_node.c
 * @brief Frame engine: header parsing, publish with echo check, subscribe, errors, timeouts.
 */
#include <string.h>

#include "unity.h"
#include "lin_checksum.h"
#include "lin_node.h"
#include "lin_pid.h"
#include "lin_timing.h"

/* ---- fake io: records every callback ---- */
typedef struct {
    int     received_calls;
    uint8_t received_id;
    uint8_t received_data[LIN_MAX_DATA];
    uint8_t received_len;
    int     error_calls;
    uint8_t error_id;
    lin_error_t error;
    int     send_calls;
    uint8_t sent[LIN_MAX_DATA + 1u];
    uint8_t sent_len;
    int     fill_calls;
    bool    fill_result;
    uint8_t fill_data[LIN_MAX_DATA];
} fake_t;

static fake_t fake;

static bool fake_fill(uint8_t id, uint8_t data[LIN_MAX_DATA], void *ctx)
{
    (void)id;
    (void)ctx;
    fake.fill_calls++;
    memcpy(data, fake.fill_data, LIN_MAX_DATA);
    return fake.fill_result;
}

static void fake_received(uint8_t id, const uint8_t *data, uint8_t len, void *ctx)
{
    (void)ctx;
    fake.received_calls++;
    fake.received_id = id;
    memcpy(fake.received_data, data, len);
    fake.received_len = len;
}

static void fake_error(uint8_t id, lin_error_t err, void *ctx)
{
    (void)ctx;
    fake.error_calls++;
    fake.error_id = id;
    fake.error = err;
}

static void fake_send(const uint8_t *bytes, uint8_t len, void *ctx)
{
    (void)ctx;
    fake.send_calls++;
    memcpy(fake.sent, bytes, len);
    fake.sent_len = len;
}

static const lin_node_io_t io = { fake_fill, fake_received, fake_error, fake_send, NULL };
static const lin_frame_def_t table[] = {
    { 0x10, 4, LIN_DIR_SUBSCRIBE },
    { 0x11, 2, LIN_DIR_PUBLISH },
};
static lin_node_t node;

void setUp(void)
{
    memset(&fake, 0, sizeof fake);
    fake.fill_result = true;
    lin_node_init(&node, table, 2, &io, LIN_BITRATE);
}

void tearDown(void) {}

static void feed_bytes(const uint8_t *bytes, uint8_t len, uint32_t t)
{
    for (uint8_t i = 0; i < len; i++) {
        lin_node_on_byte(&node, bytes[i], false, t);
    }
}

static void feed_header(uint8_t id, uint32_t t)
{
    lin_node_on_break(&node, t);
    lin_node_on_byte(&node, LIN_SYNC, false, t);
    lin_node_on_byte(&node, lin_pid(id), false, t);
}

static const uint8_t good_response[] = { 0x4A, 0x55, 0x93, 0xE5, 0x96 };

static void subscribe_good_frame_delivered(void)
{
    feed_header(0x10, 1000);
    feed_bytes(good_response, 5, 1000);
    TEST_ASSERT_EQUAL_INT(1, fake.received_calls);
    TEST_ASSERT_EQUAL_HEX8(0x10, fake.received_id);
    TEST_ASSERT_EQUAL_UINT8(4, fake.received_len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(good_response, fake.received_data, 4);
    TEST_ASSERT_EQUAL_INT(0, fake.error_calls);
    TEST_ASSERT_TRUE(lin_node_idle(&node));
}

static void subscribe_bad_checksum_reported(void)
{
    const uint8_t bad[] = { 0x4A, 0x55, 0x93, 0xE5, 0x97 };
    feed_header(0x10, 1000);
    feed_bytes(bad, 5, 1000);
    TEST_ASSERT_EQUAL_INT(0, fake.received_calls);
    TEST_ASSERT_EQUAL_INT(1, fake.error_calls);
    TEST_ASSERT_EQUAL(LIN_ERR_CHECKSUM, fake.error);
    TEST_ASSERT_EQUAL_HEX8(0x10, fake.error_id);
}

static void publish_sends_data_and_checksum(void)
{
    fake.fill_data[0] = 0x03;
    fake.fill_data[1] = 0x01;
    feed_header(0x11, 1000);
    TEST_ASSERT_EQUAL_INT(1, fake.send_calls);
    TEST_ASSERT_EQUAL_UINT8(3, fake.sent_len);
    TEST_ASSERT_EQUAL_HEX8(0x03, fake.sent[0]);
    TEST_ASSERT_EQUAL_HEX8(0x01, fake.sent[1]);
    TEST_ASSERT_EQUAL_HEX8(lin_checksum(LIN_CHECKSUM_ENHANCED, lin_pid(0x11), fake.fill_data, 2), fake.sent[2]);
}

static void publish_fill_false_sends_nothing(void)
{
    fake.fill_result = false;
    feed_header(0x11, 1000);
    TEST_ASSERT_EQUAL_INT(1, fake.fill_calls);
    TEST_ASSERT_EQUAL_INT(0, fake.send_calls);
    TEST_ASSERT_TRUE(lin_node_idle(&node));
}

static void publish_echo_match_no_error(void)
{
    fake.fill_data[0] = 0x03;
    feed_header(0x11, 1000);
    TEST_ASSERT_EQUAL_INT(1, fake.send_calls);
    TEST_ASSERT_FALSE(lin_node_idle(&node));     /* waiting for the echo */
    feed_bytes(fake.sent, fake.sent_len, 1500);
    TEST_ASSERT_EQUAL_INT(0, fake.error_calls);
    TEST_ASSERT_TRUE(lin_node_idle(&node));
}

static void bit_error_stops_publishing(void)
{
    fake.fill_data[0] = 0x03;
    feed_header(0x11, 1000);
    lin_node_on_byte(&node, 0x07, false, 1500);   /* sent 0x03, read back 0x07 */
    TEST_ASSERT_EQUAL_INT(1, fake.error_calls);
    TEST_ASSERT_EQUAL(LIN_ERR_BIT, fake.error);
    TEST_ASSERT_EQUAL_HEX8(0x11, fake.error_id);
    TEST_ASSERT_TRUE(lin_node_idle(&node));
    feed_bytes(&fake.sent[1], 2, 1600);           /* rest of the echo: ignored */
    TEST_ASSERT_EQUAL_INT(1, fake.error_calls);
}

static void no_response_after_frame_max(void)
{
    uint32_t max = lin_frame_max_us(4, LIN_BITRATE);
    feed_header(0x10, 1000);
    lin_node_poll(&node, 1000 + max - 1u);
    TEST_ASSERT_EQUAL_INT(0, fake.error_calls);
    lin_node_poll(&node, 1000 + max);
    TEST_ASSERT_EQUAL_INT(1, fake.error_calls);
    TEST_ASSERT_EQUAL(LIN_ERR_NO_RESPONSE, fake.error);
    TEST_ASSERT_TRUE(lin_node_idle(&node));
}

static void incomplete_response_after_frame_max(void)
{
    feed_header(0x10, 1000);
    feed_bytes(good_response, 2, 2000);
    lin_node_poll(&node, 1000 + lin_frame_max_us(4, LIN_BITRATE));
    TEST_ASSERT_EQUAL(LIN_ERR_INCOMPLETE, fake.error);
    TEST_ASSERT_EQUAL_INT(1, fake.error_calls);
}

static void timeout_across_u32_wrap(void)
{
    uint32_t start = 0xFFFFF000u;
    uint32_t max = lin_frame_max_us(4, LIN_BITRATE);
    feed_header(0x10, start);
    lin_node_poll(&node, start + 100u);
    lin_node_poll(&node, start + max - 1u);        /* already wrapped past zero */
    TEST_ASSERT_EQUAL_INT(0, fake.error_calls);
    lin_node_poll(&node, start + max);
    TEST_ASSERT_EQUAL_INT(1, fake.error_calls);
    TEST_ASSERT_EQUAL(LIN_ERR_NO_RESPONSE, fake.error);
}

static void break_mid_response_restarts_header(void)
{
    feed_header(0x10, 1000);
    feed_bytes(good_response, 2, 1500);
    feed_header(0x10, 11000);
    feed_bytes(good_response, 5, 11500);
    TEST_ASSERT_EQUAL_INT(0, fake.error_calls);
    TEST_ASSERT_EQUAL_INT(1, fake.received_calls);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(good_response, fake.received_data, 4);
}

static void parity_error_ignored_no_response(void)
{
    lin_node_on_break(&node, 1000);
    lin_node_on_byte(&node, LIN_SYNC, false, 1000);
    lin_node_on_byte(&node, (uint8_t)(lin_pid(0x11) ^ 0x80u), false, 1000);
    TEST_ASSERT_EQUAL(LIN_ERR_PARITY, fake.error);
    TEST_ASSERT_EQUAL_HEX8(LIN_ID_UNKNOWN, fake.error_id);
    TEST_ASSERT_EQUAL_INT(0, fake.fill_calls);
    TEST_ASSERT_EQUAL_INT(0, fake.send_calls);
    TEST_ASSERT_TRUE(lin_node_idle(&node));
}

static void unknown_id_ignored(void)
{
    feed_header(0x20, 1000);
    feed_bytes(good_response, 5, 1000);
    lin_node_poll(&node, 1000000);
    TEST_ASSERT_EQUAL_INT(0, fake.error_calls);
    TEST_ASSERT_EQUAL_INT(0, fake.received_calls);
    TEST_ASSERT_EQUAL_INT(0, fake.send_calls);
}

static void bad_sync_ignored(void)
{
    lin_node_on_break(&node, 1000);
    lin_node_on_byte(&node, 0x54, false, 1000);
    TEST_ASSERT_EQUAL(LIN_ERR_SYNC, fake.error);
    lin_node_on_byte(&node, lin_pid(0x11), false, 1000);
    TEST_ASSERT_EQUAL_INT(0, fake.fill_calls);
    TEST_ASSERT_EQUAL_INT(1, fake.error_calls);
}

static void framing_error_in_response(void)
{
    feed_header(0x10, 1000);
    lin_node_on_byte(&node, 0x4A, false, 1100);
    lin_node_on_byte(&node, 0x00, true, 1200);
    TEST_ASSERT_EQUAL(LIN_ERR_FRAMING, fake.error);
    TEST_ASSERT_EQUAL_HEX8(0x10, fake.error_id);
    TEST_ASSERT_TRUE(lin_node_idle(&node));
}

static void bytes_without_break_ignored(void)
{
    const uint8_t stray[] = { LIN_SYNC, 0x50, 0x4A, 0x55, 0x93, 0xE5, 0x96 };
    feed_bytes(stray, sizeof stray, 1000);
    TEST_ASSERT_EQUAL_INT(0, fake.received_calls);
    TEST_ASSERT_EQUAL_INT(0, fake.error_calls);
    TEST_ASSERT_TRUE(lin_node_idle(&node));
}

static void break_while_publishing_reports_cut(void)
{
    fake.fill_data[0] = 0x03;
    feed_header(0x11, 1000);
    lin_node_on_byte(&node, fake.sent[0], false, 1500);   /* first echo byte back */
    TEST_ASSERT_TRUE(lin_node_on_break(&node, 2000));      /* rest of our response must be dropped */
    TEST_ASSERT_EQUAL_INT(0, fake.error_calls);
}

static void break_while_idle_or_receiving_not_cut(void)
{
    TEST_ASSERT_FALSE(lin_node_on_break(&node, 1000));     /* idle */
    lin_node_on_byte(&node, LIN_SYNC, false, 1000);
    lin_node_on_byte(&node, lin_pid(0x10), false, 1000);
    lin_node_on_byte(&node, good_response[0], false, 1500);
    TEST_ASSERT_FALSE(lin_node_on_break(&node, 2000));     /* subscribing: nothing of ours queued */
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(subscribe_good_frame_delivered);
    RUN_TEST(subscribe_bad_checksum_reported);
    RUN_TEST(publish_sends_data_and_checksum);
    RUN_TEST(publish_fill_false_sends_nothing);
    RUN_TEST(publish_echo_match_no_error);
    RUN_TEST(bit_error_stops_publishing);
    RUN_TEST(no_response_after_frame_max);
    RUN_TEST(incomplete_response_after_frame_max);
    RUN_TEST(timeout_across_u32_wrap);
    RUN_TEST(break_mid_response_restarts_header);
    RUN_TEST(parity_error_ignored_no_response);
    RUN_TEST(unknown_id_ignored);
    RUN_TEST(bad_sync_ignored);
    RUN_TEST(framing_error_in_response);
    RUN_TEST(bytes_without_break_ignored);
    RUN_TEST(break_while_publishing_reports_cut);
    RUN_TEST(break_while_idle_or_receiving_not_cut);
    return UNITY_END();
}
