/**
 * @file test_lin_pid.c
 * @brief Protected identifier: parity bits P0/P1 over the 6-bit frame ID.
 */
#include "unity.h"
#include "lin_pid.h"

void setUp(void) {}
void tearDown(void) {}

static void pid_known_values(void)
{
    TEST_ASSERT_EQUAL_HEX8(0x80, lin_pid(0x00));
    TEST_ASSERT_EQUAL_HEX8(0x50, lin_pid(0x10));
    TEST_ASSERT_EQUAL_HEX8(0x11, lin_pid(0x11));
    TEST_ASSERT_EQUAL_HEX8(0x3C, lin_pid(0x3C));
    TEST_ASSERT_EQUAL_HEX8(0x7D, lin_pid(0x3D));
    TEST_ASSERT_EQUAL_HEX8(0xBF, lin_pid(0x3F));
}

static void pid_check_roundtrip_all_64(void)
{
    for (uint8_t id = 0u; id < 64u; id++) {
        uint8_t out = 0xFFu;
        TEST_ASSERT_TRUE(lin_pid_check(lin_pid(id), &out));
        TEST_ASSERT_EQUAL_UINT8(id, out);
    }
}

static void pid_check_rejects_flipped_parity_bits(void)
{
    for (uint8_t id = 0u; id < 64u; id++) {
        uint8_t out;
        TEST_ASSERT_FALSE(lin_pid_check((uint8_t)(lin_pid(id) ^ 0x40u), &out));
        TEST_ASSERT_FALSE(lin_pid_check((uint8_t)(lin_pid(id) ^ 0x80u), &out));
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(pid_known_values);
    RUN_TEST(pid_check_roundtrip_all_64);
    RUN_TEST(pid_check_rejects_flipped_parity_bits);
    return UNITY_END();
}
