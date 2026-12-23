/**
 * @file test_diag_client.c
 * @brief Diagnostic client against a simulated responder (lin_tp + lin_diag), with timing.
 */
#include <string.h>

#include "unity.h"
#include "diag_client.h"
#include "lin_diag.h"

/* ---- recorded client output ---- */
static int         reports;
static diag_item_t report_items[16];
static size_t      report_lens[16];
static int         timeouts;
static diag_item_t timeout_item;

static void fake_report(diag_item_t item, const uint8_t *resp, size_t len, void *ctx)
{
    (void)resp;
    (void)ctx;
    report_items[reports] = item;
    report_lens[reports] = len;
    reports++;
}

static void fake_timeout(diag_item_t item, void *ctx)
{
    (void)ctx;
    timeouts++;
    timeout_item = item;
}

static uint16_t zero_count(lin_error_t err, void *ctx)
{
    (void)err;
    (void)ctx;
    return 0;
}

static const diag_client_io_t io = { fake_report, fake_timeout, NULL };
static const lin_diag_io_t diag_io = { zero_count, NULL };
static diag_client_t client;
static lin_tp_t responder;
static bool responder_alive;

void setUp(void)
{
    reports = 0;
    timeouts = 0;
    responder_alive = true;
    diag_client_init(&client, &io, 0);
    lin_tp_init(&responder, LIN_DIAG_NAD);
}

void tearDown(void) {}

/* One 10 ms slot of the commander: run whatever schedule the client asks for. */
static diag_sched_t slot(uint32_t now)
{
    uint8_t frame[8];
    diag_sched_t sched = diag_client_poll(&client, now);
    if (sched == DIAG_SCHED_REQUEST && diag_client_fill_master_req(&client, frame) && responder_alive) {
        if (lin_tp_on_frame(&responder, frame, false)) {
            uint8_t req[LIN_TP_MAX_MSG], resp[LIN_TP_MAX_MSG], nad;
            size_t n = lin_tp_take(&responder, &nad, req, sizeof req);
            size_t r = lin_diag_handle(&diag_io, req, n, resp, sizeof resp);
            if (r > 0) {
                lin_tp_send(&responder, LIN_DIAG_NAD, resp, r);
            }
        }
    } else if (sched == DIAG_SCHED_RESPONSE && responder_alive && lin_tp_next_frame(&responder, frame)) {
        diag_client_on_slave_resp(&client, frame, 8, now);
    }
    return sched;
}

static void run(uint32_t from, uint32_t to)
{
    for (uint32_t t = from; t < to; t += 10u) {
        slot(t);
    }
}

static void nothing_before_first_round(void)
{
    TEST_ASSERT_EQUAL(DIAG_SCHED_NORMAL, diag_client_poll(&client, 0));
    TEST_ASSERT_EQUAL(DIAG_SCHED_NORMAL, diag_client_poll(&client, 999));
    TEST_ASSERT_EQUAL(DIAG_SCHED_REQUEST, diag_client_poll(&client, 1000));
}

static void round_reads_all_four_items(void)
{
    run(0, 2000);
    TEST_ASSERT_EQUAL_INT(0, timeouts);
    TEST_ASSERT_EQUAL_INT(4, reports);
    TEST_ASSERT_EQUAL(DIAG_ITEM_PRODUCT_ID, report_items[0]);
    TEST_ASSERT_EQUAL(DIAG_ITEM_SW_VERSION, report_items[1]);
    TEST_ASSERT_EQUAL(DIAG_ITEM_SERIAL, report_items[2]);
    TEST_ASSERT_EQUAL(DIAG_ITEM_ERRORS, report_items[3]);
    TEST_ASSERT_EQUAL_size_t(6, report_lens[0]);
    TEST_ASSERT_EQUAL_size_t(8, report_lens[1]);
    TEST_ASSERT_EQUAL_size_t(19, report_lens[2]);   /* multi-frame answer */
    TEST_ASSERT_EQUAL_size_t(11, report_lens[3]);
    TEST_ASSERT_EQUAL(DIAG_SCHED_NORMAL, diag_client_poll(&client, 2000));
}

static void timeout_after_1000ms_moves_on(void)
{
    responder_alive = false;
    TEST_ASSERT_EQUAL(DIAG_SCHED_REQUEST, slot(1000));      /* request frame goes out */
    TEST_ASSERT_EQUAL(DIAG_SCHED_RESPONSE, slot(1010));     /* waiting from 1010 */
    run(1020, 2010);
    TEST_ASSERT_EQUAL_INT(0, timeouts);
    TEST_ASSERT_EQUAL(DIAG_SCHED_REQUEST, slot(2010));      /* timed out: next item */
    TEST_ASSERT_EQUAL_INT(1, timeouts);
    TEST_ASSERT_EQUAL(DIAG_ITEM_PRODUCT_ID, timeout_item);
    TEST_ASSERT_EQUAL_INT(0, reports);
}

static void rounds_every_30s(void)
{
    run(0, 2000);
    TEST_ASSERT_EQUAL(DIAG_SCHED_NORMAL, diag_client_poll(&client, 30999));
    TEST_ASSERT_EQUAL(DIAG_SCHED_REQUEST, diag_client_poll(&client, 31000));
    run(31000, 32000);
    TEST_ASSERT_EQUAL_INT(8, reports);
}

static void describe_items(void)
{
    char text[80];
    const uint8_t product[] = { 0xF2, 0xFF, 0x7F, 0x01, 0x00, 0x01 };
    diag_describe(DIAG_ITEM_PRODUCT_ID, product, sizeof product, text, sizeof text);
    TEST_ASSERT_EQUAL_STRING("product supplier=0x7FFF function=0x0001 variant=1", text);
    const uint8_t sw[] = { 0x62, 0xF1, 0x95, '0', '.', '1', '.', '0' };
    diag_describe(DIAG_ITEM_SW_VERSION, sw, sizeof sw, text, sizeof text);
    TEST_ASSERT_EQUAL_STRING("sw=0.1.0", text);
    const uint8_t errors[] = { 0x62, 0x01, 0x00, 0x00, 0x05, 0x00, 0x03, 0x00, 0x00, 0x01, 0x00 };
    diag_describe(DIAG_ITEM_ERRORS, errors, sizeof errors, text, sizeof text);
    TEST_ASSERT_EQUAL_STRING("errors nores=5 cks=3 bit=0 fe=256", text);
    const uint8_t negative[] = { 0x7F, 0x22, 0x31 };
    diag_describe(DIAG_ITEM_SERIAL, negative, sizeof negative, text, sizeof text);
    TEST_ASSERT_EQUAL_STRING("negative response 0x31 to service 0x22", text);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(nothing_before_first_round);
    RUN_TEST(round_reads_all_four_items);
    RUN_TEST(timeout_after_1000ms_moves_on);
    RUN_TEST(rounds_every_30s);
    RUN_TEST(describe_items);
    return UNITY_END();
}
