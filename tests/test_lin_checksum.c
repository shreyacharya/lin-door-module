/**
 * @file test_lin_checksum.c
 * @brief Classic and enhanced checksum (inverted 8-bit sum with carry).
 */
#include "unity.h"
#include "lin_checksum.h"

void setUp(void) {}
void tearDown(void) {}

static const uint8_t data4[] = { 0x4A, 0x55, 0x93, 0xE5 };

static void classic_vector(void)
{
    TEST_ASSERT_EQUAL_HEX8(0xE6, lin_checksum(LIN_CHECKSUM_CLASSIC, 0x50, data4, 4));
}

static void enhanced_vector(void)
{
    TEST_ASSERT_EQUAL_HEX8(0x96, lin_checksum(LIN_CHECKSUM_ENHANCED, 0x50, data4, 4));
}

static void carry_wraps(void)
{
    const uint8_t all_ff[8] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
    const uint8_t sleep[8] = { 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
    TEST_ASSERT_EQUAL_HEX8(0x00, lin_checksum(LIN_CHECKSUM_CLASSIC, 0x3C, all_ff, 8));
    TEST_ASSERT_EQUAL_HEX8(0x00, lin_checksum(LIN_CHECKSUM_CLASSIC, 0x3C, sleep, 8));
}

static void type_for_ids(void)
{
    TEST_ASSERT_EQUAL(LIN_CHECKSUM_CLASSIC, lin_checksum_type_for(0x3C));
    TEST_ASSERT_EQUAL(LIN_CHECKSUM_CLASSIC, lin_checksum_type_for(0x3D));
    TEST_ASSERT_EQUAL(LIN_CHECKSUM_ENHANCED, lin_checksum_type_for(0x00));
    TEST_ASSERT_EQUAL(LIN_CHECKSUM_ENHANCED, lin_checksum_type_for(0x10));
    TEST_ASSERT_EQUAL(LIN_CHECKSUM_ENHANCED, lin_checksum_type_for(0x3B));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(classic_vector);
    RUN_TEST(enhanced_vector);
    RUN_TEST(carry_wraps);
    RUN_TEST(type_for_ids);
    return UNITY_END();
}
