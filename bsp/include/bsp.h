/**
 * @file bsp.h
 * @brief Board support: clocks, log output, LEDs and the button.
 */
#ifndef BSP_H
#define BSP_H

#include <stdbool.h>
#include <stdint.h>

#define BSP_LOG_LINE_MAX   128u
#define BSP_LOG_RING_SIZE  4096u   /* RAM log, readable with a debugger: bsp_log_ring */

typedef enum {
    BSP_LED_PURPLE,   /* PD4 */
    BSP_LED_GREEN     /* PI4 */
} bsp_led_t;

/** Power, clocks (SYSCLK 400 MHz), I-cache, and the wired-up peripherals. */
void bsp_init(void);

/** printf-style log line (adds \r\n). Goes to the RAM ring and, when wired up, the UART. */
void bsp_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

void bsp_led_set(bsp_led_t led, bool on);

/** Milliseconds since boot (the RTOS tick once the scheduler runs). */
uint32_t bsp_millis(void);

/** User button SW3 (PI8). */
bool bsp_button_pressed(void);

#endif /* BSP_H */
