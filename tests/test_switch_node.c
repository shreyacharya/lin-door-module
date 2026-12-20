/**
 * @file test_switch_node.c
 * @brief Responder application: status bytes, fault injection by holding SW3, light modes.
 */
#include <string.h>

#include "unity.h"
#include "switch_node.h"

static bool led_purple;
static bool led_green;
static int  led_calls;

static void fake_set_leds(bool purple, bool green, void *ctx)
{
    (void)ctx;
    led_purple = purple;
    led_green = green;
    led_calls++;
}

static const sw_io_t io = { fake_set_leds, NULL };
static switch_node_t sw;
static uint8_t data[LIN_MAX_DATA];

void setUp(void)
{
    led_purple = led_green = false;
    led_calls = 0;
    memset(data, 0, sizeof data);
    sw_init(&sw, &io, 0);
}

void tearDown(void) {}

/* Hold the button from t0 to t1 in 10 ms steps, then release at t1 + 10. */
static void hold(uint32_t t0, uint32_t t1)
{
    for (uint32_t t = t0; t <= t1; t += 10u) {
        sw_step(&sw, true, t);
    }
    sw_step(&sw, false, t1 + 10u);
}

static void status_bytes_reflect_button(void)
{
    sw_step(&sw, false, 0);
    sw_step(&sw, true, 10);
    TEST_ASSERT_TRUE(sw_fill_status(&sw, data));
    TEST_ASSERT_EQUAL_HEX8(0x01, data[0]);
    TEST_ASSERT_EQUAL_UINT8(1, data[1]);
    TEST_ASSERT_EQUAL_UINT8(0, data[3]);
    sw_step(&sw, true, 20);
    TEST_ASSERT_TRUE(sw_fill_status(&sw, data));
    TEST_ASSERT_EQUAL_UINT8(1, data[1]);          /* still the same press */
    TEST_ASSERT_EQUAL_UINT8(1, data[3]);          /* rolling counter +1 per response */
    sw_step(&sw, false, 30);
    sw_fill_status(&sw, data);
    TEST_ASSERT_EQUAL_HEX8(0x00, data[0]);
    sw_step(&sw, true, 40);
    sw_fill_status(&sw, data);
    TEST_ASSERT_EQUAL_UINT8(2, data[1]);
}

static void hold_2s_cycles_fault(void)
{
    for (uint32_t t = 0; t <= 1990u; t += 10u) {
        sw_step(&sw, true, t);
    }
    TEST_ASSERT_EQUAL(SW_FAULT_NONE, sw_fault(&sw));
    sw_step(&sw, true, 2000);
    TEST_ASSERT_EQUAL(SW_FAULT_BAD_CHECKSUM, sw_fault(&sw));
    sw_step(&sw, true, 4500);                      /* still the same hold: no second step */
    TEST_ASSERT_EQUAL(SW_FAULT_BAD_CHECKSUM, sw_fault(&sw));
    sw_step(&sw, false, 4510);
    TEST_ASSERT_TRUE(sw_fill_status(&sw, data));
    TEST_ASSERT_EQUAL_HEX8(0x02, data[2] & 0x02u); /* fault-active bit */
    hold(5000, 7000);
    TEST_ASSERT_EQUAL(SW_FAULT_NO_RESPONSE, sw_fault(&sw));
    hold(8000, 10000);
    TEST_ASSERT_EQUAL(SW_FAULT_NONE, sw_fault(&sw));
    TEST_ASSERT_TRUE(sw_fill_status(&sw, data));
    TEST_ASSERT_EQUAL_UINT8(3, data[1]);           /* each hold counted as one press */
    TEST_ASSERT_EQUAL_HEX8(0x00, data[2] & 0x02u);
}

static void no_response_fault_fill_false(void)
{
    hold(0, 2000);
    hold(3000, 5000);
    TEST_ASSERT_EQUAL(SW_FAULT_NO_RESPONSE, sw_fault(&sw));
    TEST_ASSERT_FALSE(sw_fill_status(&sw, data));
}

static void response_error_set_then_cleared_after_one_report(void)
{
    sw_on_error(&sw, LIN_ERR_CHECKSUM);
    TEST_ASSERT_TRUE(sw_fill_status(&sw, data));
    TEST_ASSERT_EQUAL_HEX8(0x01, data[2] & 0x01u);
    TEST_ASSERT_TRUE(sw_fill_status(&sw, data));
    TEST_ASSERT_EQUAL_HEX8(0x00, data[2] & 0x01u);
}

static void error_counters_per_kind(void)
{
    sw_on_error(&sw, LIN_ERR_CHECKSUM);
    sw_on_error(&sw, LIN_ERR_CHECKSUM);
    sw_on_error(&sw, LIN_ERR_FRAMING);
    TEST_ASSERT_EQUAL_UINT16(2, sw_error_count(&sw, LIN_ERR_CHECKSUM));
    TEST_ASSERT_EQUAL_UINT16(1, sw_error_count(&sw, LIN_ERR_FRAMING));
    TEST_ASSERT_EQUAL_UINT16(0, sw_error_count(&sw, LIN_ERR_BIT));
}

static void light_cmd_modes(void)
{
    const uint8_t off[] = { SW_LIGHT_OFF, 0x03 };
    const uint8_t on_green[] = { SW_LIGHT_ON, 0x02 };
    const uint8_t follow_purple[] = { SW_LIGHT_FOLLOW, 0x01 };
    const uint8_t blink_both[] = { SW_LIGHT_BLINK, 0x03 };

    sw_on_light_cmd(&sw, off, 2);
    sw_step(&sw, false, 1000);
    TEST_ASSERT_FALSE(led_purple);
    TEST_ASSERT_FALSE(led_green);

    sw_on_light_cmd(&sw, on_green, 2);
    sw_step(&sw, false, 1010);
    TEST_ASSERT_FALSE(led_purple);
    TEST_ASSERT_TRUE(led_green);

    sw_on_light_cmd(&sw, follow_purple, 2);
    sw_step(&sw, false, 1020);
    TEST_ASSERT_TRUE(led_purple);
    TEST_ASSERT_FALSE(led_green);

    sw_on_light_cmd(&sw, blink_both, 2);
    sw_step(&sw, false, 1500);
    TEST_ASSERT_TRUE(led_purple && led_green);
    sw_step(&sw, false, 1749);
    TEST_ASSERT_TRUE(led_purple && led_green);
    sw_step(&sw, false, 1750);
    TEST_ASSERT_FALSE(led_purple || led_green);
    sw_step(&sw, false, 1999);
    TEST_ASSERT_FALSE(led_purple || led_green);
    sw_step(&sw, false, 2000);
    TEST_ASSERT_TRUE(led_purple && led_green);
}

static void short_light_cmd_ignored(void)
{
    const uint8_t on_both[] = { SW_LIGHT_ON, 0x03 };
    sw_on_light_cmd(&sw, on_both, 2);
    sw_on_light_cmd(&sw, (const uint8_t[]){ SW_LIGHT_OFF }, 1);
    sw_step(&sw, false, 10);
    TEST_ASSERT_TRUE(led_purple && led_green);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(status_bytes_reflect_button);
    RUN_TEST(hold_2s_cycles_fault);
    RUN_TEST(no_response_fault_fill_false);
    RUN_TEST(response_error_set_then_cleared_after_one_report);
    RUN_TEST(error_counters_per_kind);
    RUN_TEST(light_cmd_modes);
    RUN_TEST(short_light_cmd_ignored);
    return UNITY_END();
}
