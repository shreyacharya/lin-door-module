/**
 * @file lin_timing.c
 * @brief T_frame_max = 1.4 x (34 + 10 x (N + 1)) bit times.
 */
#include "lin_timing.h"

#define HEADER_BITS      34u
#define BITS_PER_BYTE    10u   /* start + 8 data + stop */
#define MAX_FACTOR_NUM   14u   /* 1.4 = 14 / 10 */
#define MAX_FACTOR_DEN   10u
#define US_PER_S         1000000u

uint32_t lin_frame_nominal_bits(uint8_t len)
{
    return HEADER_BITS + BITS_PER_BYTE * ((uint32_t)len + 1u);
}

uint32_t lin_frame_max_us(uint8_t len, uint32_t bitrate)
{
    uint64_t numerator = (uint64_t)lin_frame_nominal_bits(len) * MAX_FACTOR_NUM * US_PER_S;
    uint64_t denominator = (uint64_t)MAX_FACTOR_DEN * bitrate;
    return (uint32_t)((numerator + denominator - 1u) / denominator);
}
