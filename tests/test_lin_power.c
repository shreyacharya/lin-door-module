/**
 * @file test_lin_power.c
 * @brief Sleep and wake-up timing.
 */
#include "unity.h"
#include "lin_power.h"

static lin_power_t pwr;

void setUp(void) {}
void tearDown(void) {}

static void go_to_sleep_frame_recognised(void)
{
    const uint8_t sleep[8] = { 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
    const uint8_t other[8] = { 0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
    TEST_ASSERT_TRUE(lin_is_go_to_sleep(0x3C, sleep, 8));
    TEST_ASSERT_FALSE(lin_is_go_to_sleep(0x3C, other, 8));
    TEST_ASSERT_FALSE(lin_is_go_to_sleep(0x10, sleep, 8));
    TEST_ASSERT_FALSE(lin_is_go_to_sleep(0x3C, sleep, 0));
}

static void go_to_sleep_enters_sleep(void)
{
    lin_power_init(&pwr, false, 0);
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_ENTER_SLEEP, lin_power_on_go_to_sleep(&pwr, 100));
    TEST_ASSERT_EQUAL(LIN_PWR_SLEEP, lin_power_state(&pwr));
}

static void responder_sleeps_after_4s_idle(void)
{
    lin_power_init(&pwr, false, 0);
    lin_power_on_activity(&pwr, 0);
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_NONE, lin_power_poll(&pwr, 3999));
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_ENTER_SLEEP, lin_power_poll(&pwr, 4000));
    TEST_ASSERT_EQUAL(LIN_PWR_SLEEP, lin_power_state(&pwr));
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_NONE, lin_power_poll(&pwr, 9000));
}

static void commander_never_sleeps_on_idle(void)
{
    lin_power_init(&pwr, true, 0);
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_NONE, lin_power_poll(&pwr, 100000));
    TEST_ASSERT_EQUAL(LIN_PWR_AWAKE, lin_power_state(&pwr));
}

static void commander_resumes_100ms_after_wakeup_seen(void)
{
    lin_power_init(&pwr, true, 0);
    lin_power_on_go_to_sleep(&pwr, 10);
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_NONE, lin_power_on_activity(&pwr, 5000));
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_NONE, lin_power_poll(&pwr, 5099));
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_RESUME_SCHEDULE, lin_power_poll(&pwr, 5100));
    TEST_ASSERT_EQUAL(LIN_PWR_AWAKE, lin_power_state(&pwr));
}

static void responder_wakeup_retries_3_then_waits(void)
{
    lin_power_init(&pwr, false, 0);
    lin_power_on_go_to_sleep(&pwr, 0);
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_SEND_WAKEUP, lin_power_request_wakeup(&pwr, 0));
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_NONE, lin_power_poll(&pwr, 149));
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_SEND_WAKEUP, lin_power_poll(&pwr, 150));
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_SEND_WAKEUP, lin_power_poll(&pwr, 300));
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_NONE, lin_power_poll(&pwr, 450));
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_NONE, lin_power_poll(&pwr, 1949));
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_SEND_WAKEUP, lin_power_poll(&pwr, 1950));
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_NONE, lin_power_on_activity(&pwr, 2000));   /* a header */
    TEST_ASSERT_EQUAL(LIN_PWR_AWAKE, lin_power_state(&pwr));
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_NONE, lin_power_poll(&pwr, 2100));
}

static void own_pulse_echo_ignored(void)
{
    lin_power_init(&pwr, false, 0);
    lin_power_on_go_to_sleep(&pwr, 0);
    lin_power_request_wakeup(&pwr, 1000);
    lin_power_on_activity(&pwr, 1005);              /* echo of our own pulse, seen late by the task */
    TEST_ASSERT_EQUAL(LIN_PWR_WAKING, lin_power_state(&pwr));
    lin_power_on_activity(&pwr, 1010);              /* a real header */
    TEST_ASSERT_EQUAL(LIN_PWR_AWAKE, lin_power_state(&pwr));
}

static void commander_local_wakeup(void)
{
    lin_power_init(&pwr, true, 0);
    lin_power_on_go_to_sleep(&pwr, 0);
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_SEND_WAKEUP, lin_power_request_wakeup(&pwr, 1000));
    lin_power_on_activity(&pwr, 1001);              /* own echo: does not move the deadline */
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_NONE, lin_power_poll(&pwr, 1099));
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_RESUME_SCHEDULE, lin_power_poll(&pwr, 1100));
}

static void wakeup_request_while_awake_does_nothing(void)
{
    lin_power_init(&pwr, false, 0);
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_NONE, lin_power_request_wakeup(&pwr, 10));
    TEST_ASSERT_EQUAL(LIN_PWR_AWAKE, lin_power_state(&pwr));
}

static void sleeping_responder_woken_by_bus(void)
{
    lin_power_init(&pwr, false, 0);
    lin_power_on_go_to_sleep(&pwr, 0);
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_NONE, lin_power_on_activity(&pwr, 500));
    TEST_ASSERT_EQUAL(LIN_PWR_AWAKE, lin_power_state(&pwr));
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_NONE, lin_power_poll(&pwr, 4499));
    TEST_ASSERT_EQUAL(LIN_PWR_ACT_ENTER_SLEEP, lin_power_poll(&pwr, 4500));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(go_to_sleep_frame_recognised);
    RUN_TEST(go_to_sleep_enters_sleep);
    RUN_TEST(responder_sleeps_after_4s_idle);
    RUN_TEST(commander_never_sleeps_on_idle);
    RUN_TEST(commander_resumes_100ms_after_wakeup_seen);
    RUN_TEST(responder_wakeup_retries_3_then_waits);
    RUN_TEST(own_pulse_echo_ignored);
    RUN_TEST(commander_local_wakeup);
    RUN_TEST(wakeup_request_while_awake_does_nothing);
    RUN_TEST(sleeping_responder_woken_by_bus);
    return UNITY_END();
}
