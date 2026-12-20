/**
 * @file test_lin_timing.c
 * @brief Nominal frame length and the 1.4 x maximum frame time.
 */
#include "unity.h"
#include "lin_timing.h"

void setUp(void) {}
void tearDown(void) {}

static void nominal_bits(void)
{
    TEST_ASSERT_EQUAL_UINT32(84u, lin_frame_nominal_bits(4));
    TEST_ASSERT_EQUAL_UINT32(124u, lin_frame_nominal_bits(8));
}

static void max_us_values_19200(void)
{
    TEST_ASSERT_EQUAL_UINT32(3938u, lin_frame_max_us(1, LIN_BITRATE));
    TEST_ASSERT_EQUAL_UINT32(4667u, lin_frame_max_us(2, LIN_BITRATE));
    TEST_ASSERT_EQUAL_UINT32(6125u, lin_frame_max_us(4, LIN_BITRATE));
    TEST_ASSERT_EQUAL_UINT32(9042u, lin_frame_max_us(8, LIN_BITRATE));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(nominal_bits);
    RUN_TEST(max_us_values_19200);
    return UNITY_END();
}
