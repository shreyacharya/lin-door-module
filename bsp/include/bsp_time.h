/**
 * @file bsp_time.h
 * @brief Free-running microsecond counter (TIM2, 32 bit, wraps after 71.6 minutes).
 */
#ifndef BSP_TIME_H
#define BSP_TIME_H

#include <stdint.h>

void bsp_time_init(void);

/** Microseconds since bsp_time_init; compare with (int32_t)(a - b). */
uint32_t bsp_micros(void);

#endif /* BSP_TIME_H */
