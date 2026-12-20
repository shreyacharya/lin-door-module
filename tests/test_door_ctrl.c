/**
 * @file test_door_ctrl.c
 * @brief Commander application: light command from switch status, lost responder, counters.
 */
#include <string.h>

#include "unity.h"
#include "door_ctrl.h"

static door_view_t last_view;
static int  report_calls;
static bool lost_led;

static void fake_report(const door_view_t *view, void *ctx)
{
    (void)ctx;
    last_view = *view;
    report_calls++;
}

static void fake_lost_led(bool on, void *ctx)
{
    (void)ctx;
    lost_led = on;
}

static const door_io_t io = { fake_report, fake_lost_led, NULL };
static door_ctrl_t door;
static uint8_t cmd[LIN_MAX_DATA];

void setUp(void)
{
    memset(&last_view, 0, sizeof last_view);
    report_calls = 0;
    lost_led = false;
    door_init(&door, &io);
}

void tearDown(void) {}

static void status(uint8_t pressed, uint8_t counter, uint8_t flags)
{
    const uint8_t d[4] = { pressed, counter, flags, 0 };
    door_on_switch_status(&door, d, 4);
}

static void green_toggles_on_new_press(void)
{
    status(0, 5, 0);                       /* first status: just learn the counter */
    TEST_ASSERT_TRUE(door_fill_light_cmd(&door, cmd));
    TEST_ASSERT_EQUAL_HEX8(0x03, cmd[0]);  /* mode: follow switch */
    TEST_ASSERT_EQUAL_HEX8(0x00, cmd[1] & 0x02u);
    status(1, 6, 0);
    door_fill_light_cmd(&door, cmd);
    TEST_ASSERT_EQUAL_HEX8(0x02, cmd[1] & 0x02u);
    status(1, 6, 0);                       /* same press */
    door_fill_light_cmd(&door, cmd);
    TEST_ASSERT_EQUAL_HEX8(0x02, cmd[1] & 0x02u);
    status(0, 6, 0);
    status(1, 7, 0);
    door_fill_light_cmd(&door, cmd);
    TEST_ASSERT_EQUAL_HEX8(0x00, cmd[1] & 0x02u);
}

static void purple_follows_pressed(void)
{
    status(1, 1, 0);
    door_fill_light_cmd(&door, cmd);
    TEST_ASSERT_EQUAL_HEX8(0x01, cmd[1] & 0x01u);
    status(0, 1, 0);
    door_fill_light_cmd(&door, cmd);
    TEST_ASSERT_EQUAL_HEX8(0x00, cmd[1] & 0x01u);
}

static void three_misses_mark_lost(void)
{
    status(0, 1, 0);
    door_on_error(&door, 0x10, LIN_ERR_NO_RESPONSE);
    door_on_error(&door, 0x10, LIN_ERR_NO_RESPONSE);
    TEST_ASSERT_FALSE(last_view.responder_lost);
    door_on_error(&door, 0x10, LIN_ERR_NO_RESPONSE);
    TEST_ASSERT_TRUE(last_view.responder_lost);
    door_step(&door, 1000);
    TEST_ASSERT_TRUE(lost_led);
    door_step(&door, 1250);
    TEST_ASSERT_FALSE(lost_led);
    TEST_ASSERT_TRUE(door_fill_light_cmd(&door, cmd));   /* LIGHT_CMD keeps going */
    status(0, 1, 0);
    TEST_ASSERT_FALSE(last_view.responder_lost);
    door_step(&door, 1500);
    TEST_ASSERT_FALSE(lost_led);
}

static void misses_reset_by_good_status(void)
{
    door_on_error(&door, 0x10, LIN_ERR_NO_RESPONSE);
    door_on_error(&door, 0x10, LIN_ERR_NO_RESPONSE);
    status(0, 1, 0);
    door_on_error(&door, 0x10, LIN_ERR_NO_RESPONSE);
    TEST_ASSERT_FALSE(last_view.responder_lost);
}

static void error_counters_per_kind(void)
{
    door_on_error(&door, 0x10, LIN_ERR_CHECKSUM);
    door_on_error(&door, 0x10, LIN_ERR_CHECKSUM);
    door_on_error(&door, 0x11, LIN_ERR_BIT);
    TEST_ASSERT_EQUAL_UINT16(2, door_error_count(&door, LIN_ERR_CHECKSUM));
    TEST_ASSERT_EQUAL_UINT16(1, door_error_count(&door, LIN_ERR_BIT));
    TEST_ASSERT_EQUAL_UINT16(0, door_error_count(&door, LIN_ERR_NO_RESPONSE));
}

static void report_called_on_change_only(void)
{
    status(0, 1, 0);
    int after_first = report_calls;
    TEST_ASSERT_EQUAL_INT(1, after_first);
    status(0, 1, 0);
    TEST_ASSERT_EQUAL_INT(1, report_calls);
    status(1, 2, 0);
    TEST_ASSERT_EQUAL_INT(2, report_calls);
    TEST_ASSERT_EQUAL_UINT8(1, last_view.pressed);
    TEST_ASSERT_EQUAL_UINT8(2, last_view.press_counter);
    status(1, 2, 0x01);
    TEST_ASSERT_EQUAL_INT(3, report_calls);
    TEST_ASSERT_EQUAL_UINT8(1, last_view.response_error);
}

static void short_status_ignored(void)
{
    const uint8_t d[2] = { 1, 9 };
    door_on_switch_status(&door, d, 2);
    TEST_ASSERT_EQUAL_INT(0, report_calls);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(green_toggles_on_new_press);
    RUN_TEST(purple_follows_pressed);
    RUN_TEST(three_misses_mark_lost);
    RUN_TEST(misses_reset_by_good_status);
    RUN_TEST(error_counters_per_kind);
    RUN_TEST(report_called_on_change_only);
    RUN_TEST(short_status_ignored);
    return UNITY_END();
}
