/**
 * @file bsp_time.c
 * @brief TIM2 counting at 1 MHz. TIM2 sits on APB1: 100 MHz PCLK1, doubled to 200 MHz
 *        for the timers because APB1 is divided by 2.
 */
#include "bsp_internal.h"
#include "bsp_time.h"
#include "stm32h7xx_hal.h"

#define TIM2_CLOCK_HZ 200000000u
#define TICK_HZ       1000000u

void bsp_time_init(void)
{
    __HAL_RCC_TIM2_CLK_ENABLE();
    TIM2->CR1 = 0u;
    TIM2->PSC = (TIM2_CLOCK_HZ / TICK_HZ) - 1u;
    TIM2->ARR = 0xFFFFFFFFu;
    TIM2->CNT = 0u;
    TIM2->EGR = TIM_EGR_UG;   /* load the prescaler now */
    TIM2->CR1 = TIM_CR1_CEN;
}

uint32_t bsp_micros(void)
{
    return TIM2->CNT;
}
