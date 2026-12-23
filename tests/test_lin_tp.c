/**
 * @file test_lin_tp.c
 * @brief LIN transport layer: single/first/consecutive frames, NAD filter, aborts.
 */
#include <string.h>

#include "unity.h"
#include "lin_tp.h"

static lin_tp_t tx;
static lin_tp_t rx;
static uint8_t frame[8];
static uint8_t msg[LIN_TP_MAX_MSG];
static uint8_t nad;

void setUp(void)
{
    lin_tp_init(&tx, 0x01);
    lin_tp_init(&rx, 0x02);
    memset(msg, 0, sizeof msg);
}

void tearDown(void) {}

static void single_frame_roundtrip(void)
{
    const uint8_t req[] = { 0x22, 0xF1, 0x95 };
    const uint8_t expected[8] = { 0x02, 0x03, 0x22, 0xF1, 0x95, 0xFF, 0xFF, 0xFF };
    TEST_ASSERT_TRUE(lin_tp_send(&tx, 0x02, req, 3));
    TEST_ASSERT_TRUE(lin_tp_next_frame(&tx, frame));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, frame, 8);
    TEST_ASSERT_FALSE(lin_tp_next_frame(&tx, frame));
    TEST_ASSERT_TRUE(lin_tp_on_frame(&rx, frame, false));
    TEST_ASSERT_EQUAL_size_t(3, lin_tp_take(&rx, &nad, msg, sizeof msg));
    TEST_ASSERT_EQUAL_HEX8(0x02, nad);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(req, msg, 3);
    TEST_ASSERT_EQUAL_size_t(0, lin_tp_take(&rx, &nad, msg, sizeof msg));   /* taken once */
}

static void multi_frame_19_bytes(void)
{
    uint8_t long_msg[19];
    for (uint8_t i = 0; i < 19; i++) {
        long_msg[i] = (uint8_t)(0xA0 + i);
    }
    TEST_ASSERT_TRUE(lin_tp_send(&tx, 0x02, long_msg, 19));
    const uint8_t ff[8]  = { 0x02, 0x10, 0x13, 0xA0, 0xA1, 0xA2, 0xA3, 0xA4 };
    const uint8_t cf1[8] = { 0x02, 0x21, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA };
    const uint8_t cf2[8] = { 0x02, 0x22, 0xAB, 0xAC, 0xAD, 0xAE, 0xAF, 0xB0 };
    const uint8_t cf3[8] = { 0x02, 0x23, 0xB1, 0xB2, 0xFF, 0xFF, 0xFF, 0xFF };
    const uint8_t *expected[] = { ff, cf1, cf2, cf3 };
    for (int i = 0; i < 4; i++) {
        TEST_ASSERT_TRUE(lin_tp_next_frame(&tx, frame));
        TEST_ASSERT_EQUAL_HEX8_ARRAY(expected[i], frame, 8);
        TEST_ASSERT_EQUAL(i == 3, lin_tp_on_frame(&rx, frame, false));
    }
    TEST_ASSERT_FALSE(lin_tp_next_frame(&tx, frame));
    TEST_ASSERT_EQUAL_size_t(19, lin_tp_take(&rx, &nad, msg, sizeof msg));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(long_msg, msg, 19);
}

static void cf_wrong_sn_aborts(void)
{
    const uint8_t ff[8]  = { 0x02, 0x10, 0x0A, 1, 2, 3, 4, 5 };
    const uint8_t cf2[8] = { 0x02, 0x22, 6, 7, 8, 9, 10, 0xFF };
    const uint8_t cf1[8] = { 0x02, 0x21, 6, 7, 8, 9, 10, 0xFF };
    const uint8_t sf[8]  = { 0x02, 0x01, 0x3E, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
    TEST_ASSERT_FALSE(lin_tp_on_frame(&rx, ff, false));
    TEST_ASSERT_FALSE(lin_tp_on_frame(&rx, cf2, false));    /* SN 2 instead of 1 */
    TEST_ASSERT_FALSE(lin_tp_on_frame(&rx, cf1, false));    /* transfer already dropped */
    TEST_ASSERT_EQUAL_size_t(0, lin_tp_take(&rx, &nad, msg, sizeof msg));
    TEST_ASSERT_TRUE(lin_tp_on_frame(&rx, sf, false));
    TEST_ASSERT_EQUAL_size_t(1, lin_tp_take(&rx, &nad, msg, sizeof msg));
    TEST_ASSERT_EQUAL_HEX8(0x3E, msg[0]);
}

static void new_request_aborts_pending_response(void)
{
    uint8_t long_msg[19] = {0};
    TEST_ASSERT_TRUE(lin_tp_send(&tx, 0x02, long_msg, 19));
    TEST_ASSERT_TRUE(lin_tp_next_frame(&tx, frame));        /* FF */
    TEST_ASSERT_TRUE(lin_tp_next_frame(&tx, frame));        /* CF 1 */
    lin_tp_abort(&tx);
    TEST_ASSERT_FALSE(lin_tp_next_frame(&tx, frame));
}

static void other_nad_ignored(void)
{
    const uint8_t for_3[8] = { 0x03, 0x01, 0x3E, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
    const uint8_t bcast[8] = { 0x7F, 0x01, 0x3E, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
    TEST_ASSERT_FALSE(lin_tp_on_frame(&rx, for_3, false));
    TEST_ASSERT_EQUAL_size_t(0, lin_tp_take(&rx, &nad, msg, sizeof msg));
    TEST_ASSERT_TRUE(lin_tp_on_frame(&rx, bcast, false));
    TEST_ASSERT_EQUAL_size_t(1, lin_tp_take(&rx, &nad, msg, sizeof msg));
    TEST_ASSERT_EQUAL_HEX8(0x7F, nad);
    TEST_ASSERT_TRUE(lin_tp_on_frame(&rx, for_3, true));    /* commander side accepts any NAD */
}

static void too_long_rejected(void)
{
    uint8_t big[65] = {0};
    TEST_ASSERT_FALSE(lin_tp_send(&tx, 0x02, big, 65));
    TEST_ASSERT_FALSE(lin_tp_send(&tx, 0x02, big, 0));
    TEST_ASSERT_FALSE(lin_tp_next_frame(&tx, frame));
    const uint8_t ff65[8] = { 0x02, 0x10, 0x41, 1, 2, 3, 4, 5 };
    const uint8_t cf1[8]  = { 0x02, 0x21, 6, 7, 8, 9, 10, 11 };
    TEST_ASSERT_FALSE(lin_tp_on_frame(&rx, ff65, false));
    TEST_ASSERT_FALSE(lin_tp_on_frame(&rx, cf1, false));
    TEST_ASSERT_EQUAL_size_t(0, lin_tp_take(&rx, &nad, msg, sizeof msg));
}

static void sf_length_zero_ignored(void)
{
    const uint8_t sf0[8] = { 0x02, 0x00, 0x3E, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
    TEST_ASSERT_FALSE(lin_tp_on_frame(&rx, sf0, false));
    TEST_ASSERT_EQUAL_size_t(0, lin_tp_take(&rx, &nad, msg, sizeof msg));
}

static void sf_length_7_ignored(void)
{
    const uint8_t sf7[8] = { 0x02, 0x07, 1, 2, 3, 4, 5, 6 };
    TEST_ASSERT_FALSE(lin_tp_on_frame(&rx, sf7, false));
    TEST_ASSERT_EQUAL_size_t(0, lin_tp_take(&rx, &nad, msg, sizeof msg));
}

static void multi_frame_64_bytes(void)
{
    uint8_t long_msg[64];
    for (uint8_t i = 0; i < 64; i++) {
        long_msg[i] = i;
    }
    TEST_ASSERT_TRUE(lin_tp_send(&tx, 0x02, long_msg, 64));
    bool done = false;
    int frames = 0;
    while (lin_tp_next_frame(&tx, frame)) {
        if (frames == 10) {
            TEST_ASSERT_EQUAL_HEX8(0x2A, frame[1]);          /* last CF: SN 10 */
        }
        done = lin_tp_on_frame(&rx, frame, false);
        frames++;
    }
    TEST_ASSERT_TRUE(done);
    TEST_ASSERT_EQUAL_INT(1 + 10, frames);                   /* 5 + 10 x 6 >= 64 */
    TEST_ASSERT_EQUAL_size_t(64, lin_tp_take(&rx, &nad, msg, sizeof msg));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(long_msg, msg, 64);
}

static void new_request_frame_drops_queued_response(void)
{
    uint8_t answer[19] = {0};
    const uint8_t req[8] = { 0x02, 0x03, 0x22, 0xF1, 0x95, 0xFF, 0xFF, 0xFF };
    TEST_ASSERT_TRUE(lin_tp_send(&rx, 0x02, answer, 19));
    TEST_ASSERT_TRUE(lin_tp_next_frame(&rx, frame));        /* FF of the old answer */
    TEST_ASSERT_TRUE(lin_tp_on_frame(&rx, req, false));     /* a new request arrives */
    TEST_ASSERT_FALSE(lin_tp_next_frame(&rx, frame));       /* old answer dropped */
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(single_frame_roundtrip);
    RUN_TEST(multi_frame_19_bytes);
    RUN_TEST(cf_wrong_sn_aborts);
    RUN_TEST(new_request_aborts_pending_response);
    RUN_TEST(other_nad_ignored);
    RUN_TEST(too_long_rejected);
    RUN_TEST(sf_length_zero_ignored);
    RUN_TEST(sf_length_7_ignored);
    RUN_TEST(multi_frame_64_bytes);
    RUN_TEST(new_request_frame_drops_queued_response);
    return UNITY_END();
}
