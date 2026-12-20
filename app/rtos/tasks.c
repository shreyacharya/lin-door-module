/**
 * @file tasks.c
 * @brief RTOS tasks (static allocation). Stage 1: one Alive task proves the board runs.
 */
#include "bsp.h"
#include "FreeRTOS.h"
#include "task.h"
#include "tasks.h"

#define ALIVE_PERIOD_MS   1000u
#define ALIVE_STACK_WORDS 256u
#define ALIVE_PRIORITY    1u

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

void tasks_start(void)
{
    static StaticTask_t alive_tcb;
    static StackType_t  alive_stack[ALIVE_STACK_WORDS];
    (void)xTaskCreateStatic(alive_task, "alive", ALIVE_STACK_WORDS, NULL, ALIVE_PRIORITY, alive_stack, &alive_tcb);
    vTaskStartScheduler();
    for (;;) {
    }
}
