/**
 * @file lin_timing.h
 * @brief Frame length in bit times and the maximum frame time (LIN 2.x: 1.4 x nominal).
 */
#ifndef LIN_TIMING_H
#define LIN_TIMING_H

#include "lin_types.h"

/** Nominal frame length: 34 header bits + 10 bits per data byte and the checksum. */
uint32_t lin_frame_nominal_bits(uint8_t len);

/** Longest a whole frame may take, from the start of the break, in microseconds (rounded up). */
uint32_t lin_frame_max_us(uint8_t len, uint32_t bitrate);

#endif /* LIN_TIMING_H */
