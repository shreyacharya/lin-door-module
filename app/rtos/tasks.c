/**
 * @file tasks.c
 * @brief RTOS tasks (static allocation).
 *
 * Alive (prio 1): purple LED + log line every second, proves the board runs.
 * Built with -DLIN_ECHO_DEMO=ON, the Echo task (prio 2) sends one frame every 100 ms and
 * logs every event the UART reports: with 12 V on J10 the transceiver echoes it all back.
 */
#include "bsp.h"
#include "bsp_lin.h"
#include "lin_types.h"
#include "FreeRTOS.h"
#include "task.h"
#include "tasks.h"

#define ALIVE_PERIOD_MS   1000u
#define ALIVE_STACK_WORDS 256u
#define ALIVE_PRIORITY    1u

#define ECHO_PERIOD_MS    100u
#define ECHO_STACK_WORDS  512u
#define ECHO_PRIORITY     2u
#define ECHO_RING_SIZE    32u   /* events of one frame: break + 7 bytes, with room to spare */

static void alive_task(void *arg)
{
    (void)arg;
    uint32_t count = 0u;
    bool led_on = false;
    TickType_t last_wake = xTaskGetTickCount();
    for (;;) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(ALIVE_PERIOD_MS));
        led_on = !led_on;
        bsp_led_set(BSP_LED_PURPLE, led_on);
        count++;
        bsp_log("alive %lu", (unsigned long)count);
    }
}

/* ---- echo experiment: events from the IRQ into a ring, logged by the task ---- */
static bsp_lin_event_t echo_ring[ECHO_RING_SIZE];
static volatile uint32_t echo_head;   /* written by the IRQ */
static uint32_t echo_tail;            /* read by the task */

static void echo_hook(const bsp_lin_event_t *ev)
{
    if (echo_head - echo_tail < ECHO_RING_SIZE) {
        echo_ring[echo_head % ECHO_RING_SIZE] = *ev;
        echo_head++;
    }
}

static void echo_task(void *arg)
{
    (void)arg;
    static const uint8_t response[] = { 0x4A, 0x55, 0x93, 0xE5, 0x96 };   /* checksum for PID 0x50 */
    bsp_lin_init(LIN_BITRATE, echo_hook);
    bsp_log("echo: sending PID 0x50 + 4A 55 93 E5 96 every %u ms", (unsigned)ECHO_PERIOD_MS);
    TickType_t last_wake = xTaskGetTickCount();
    for (;;) {
        bsp_lin_send_header(0x50u);
        bsp_lin_send(response, (uint8_t)sizeof response);
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(ECHO_PERIOD_MS));
        while (echo_tail != echo_head) {
            const bsp_lin_event_t *ev = &echo_ring[echo_tail % ECHO_RING_SIZE];
            if (ev->kind == BSP_LIN_EV_BREAK) {
                bsp_log("ev break t=%lu", (unsigned long)ev->time_us);
            } else {
                bsp_log("ev byte 0x%02x fe=%d t=%lu", ev->byte, ev->framing_error ? 1 : 0, (unsigned long)ev->time_us);
            }
            echo_tail++;
        }
    }
}

void tasks_start(void)
{
    static StaticTask_t alive_tcb;
    static StackType_t  alive_stack[ALIVE_STACK_WORDS];
    (void)xTaskCreateStatic(alive_task, "alive", ALIVE_STACK_WORDS, NULL, ALIVE_PRIORITY, alive_stack, &alive_tcb);
    if (LIN_ECHO_DEMO) {
        static StaticTask_t echo_tcb;
        static StackType_t  echo_stack[ECHO_STACK_WORDS];
        (void)xTaskCreateStatic(echo_task, "echo", ECHO_STACK_WORDS, NULL, ECHO_PRIORITY, echo_stack, &echo_tcb);
    }
    vTaskStartScheduler();
    for (;;) {
    }
}
