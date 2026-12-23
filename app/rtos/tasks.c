/**
 * @file tasks.c
 * @brief RTOS tasks (static allocation).
 *
 * Lin (prio 5): the LIN node and this board's application (node_app.c).
 * Monitor (prio 1): logs statistics once per second; on the commander it also toggles
 * the purple LED (on the responder both LEDs belong to the ambient light).
 * Built with -DLIN_ECHO_DEMO=ON, the Echo task (prio 2) sends one frame every 100 ms and
 * logs every event the UART reports: with 12 V on J10 the transceiver echoes it all back.
 */
#include "bsp.h"
#include "bsp_lin.h"
#include "lin_cluster.h"
#include "lin_task.h"
#include "node_app.h"
#include "lin_types.h"
#include "FreeRTOS.h"
#include "task.h"
#include "tasks.h"

#define MONITOR_PERIOD_MS   1000u
#define MONITOR_STACK_WORDS 512u
#define MONITOR_PRIORITY    1u
#define SUMMARY_EVERY       10u    /* monitor periods between two summary lines (10 s) */

#define ECHO_PERIOD_MS    100u
#define ECHO_STACK_WORDS  512u
#define ECHO_PRIORITY     2u
#define ECHO_RING_SIZE    32u   /* events of one frame: break + 7 bytes, with room to spare */

/* ---- monitor: one summary per second ---- */
static const char *const error_names[LIN_ERR_COUNT] = {
    "no-response", "incomplete", "checksum", "bit", "framing", "sync", "parity"
};

static void log_bytes(const char *what, uint8_t id, const uint8_t *data, uint8_t len)
{
    char text[3u * (LIN_MAX_DATA + 1u) + 1u];
    size_t pos = 0u;
    for (uint8_t i = 0u; i < len && i <= LIN_MAX_DATA; i++) {
        static const char hex[] = "0123456789abcdef";
        text[pos++] = ' ';
        text[pos++] = hex[data[i] >> 4];
        text[pos++] = hex[data[i] & 0x0Fu];
    }
    text[pos] = '\0';
    bsp_log("%s 0x%02x%s", what, id, text);
}

static const char *const fault_names[] = { "none", "bad-checksum", "no-response" };

static void log_summary(const lin_stats_t *s)
{
    bsp_log("lin: rx=%lu tx=%lu nores=%lu inc=%lu cks=%lu bit=%lu fe=%lu sync=%lu par=%lu",
            (unsigned long)s->frames_rx, (unsigned long)s->frames_tx,
            (unsigned long)s->errors[LIN_ERR_NO_RESPONSE], (unsigned long)s->errors[LIN_ERR_INCOMPLETE],
            (unsigned long)s->errors[LIN_ERR_CHECKSUM], (unsigned long)s->errors[LIN_ERR_BIT],
            (unsigned long)s->errors[LIN_ERR_FRAMING], (unsigned long)s->errors[LIN_ERR_SYNC],
            (unsigned long)s->errors[LIN_ERR_PARITY]);
}

static void monitor_task(void *arg)
{
    (void)arg;
    lin_stats_t prev = {0};
    uint32_t periods = 0u;
    bool led_on = false;
    TickType_t last_wake = xTaskGetTickCount();
    for (;;) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(MONITOR_PERIOD_MS));
        static const char *const power_names[] = { "awake", "sleep", "waking" };
        lin_power_state_t power;
        if (node_app_take_power(&power)) {
            bsp_log("power: %s", power_names[power]);
        }
        if (LIN_ROLE_COMMANDER) {
            led_on = !led_on && power == LIN_PWR_AWAKE;   /* heartbeat off while asleep */
            bsp_led_set(BSP_LED_PURPLE, led_on);
            char diag_text[NODE_APP_DIAG_TEXT_MAX];
            while (node_app_take_diag_text(diag_text)) {
                bsp_log("diag: %s", diag_text);
            }
            door_view_t view;
            if (node_app_take_view(&view)) {
                bsp_log("door: switch pressed=%u count=%u response_error=%u lost=%u", view.pressed,
                        view.press_counter, view.response_error, view.responder_lost ? 1u : 0u);
            }
        } else {
            sw_fault_t fault;
            if (node_app_take_fault(&fault)) {
                bsp_log("switch: fault=%s", fault_names[fault]);
            }
        }
        lin_stats_t now;
        lin_task_get_stats(&now);
        if (now.frames_rx != prev.frames_rx) {
            log_bytes("rx", now.last_rx_id, now.last_rx, now.last_rx_len);
        }
        if (now.frames_tx != prev.frames_tx) {
            log_bytes("tx", now.last_tx_id, now.last_tx, now.last_tx_len);
        }
        /* One line per error kind per second, with the count of the last second. */
        for (int e = 0; e < (int)LIN_ERR_COUNT; e++) {
            uint32_t delta = now.errors[e] - prev.errors[e];
            if (delta != 0u) {
                uint8_t id = now.last_err_id_per_kind[e];
                bsp_log("err 0x%02x %s x%lu", id, error_names[e], (unsigned long)delta);
            }
        }
        if (++periods % SUMMARY_EVERY == 0u) {
            log_summary(&now);
        }
        prev = now;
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
    if (LIN_ECHO_DEMO) {
        static StaticTask_t echo_tcb;
        static StackType_t  echo_stack[ECHO_STACK_WORDS];
        (void)xTaskCreateStatic(echo_task, "echo", ECHO_STACK_WORDS, NULL, ECHO_PRIORITY, echo_stack, &echo_tcb);
    } else {
        lin_task_start(LIN_ROLE_COMMANDER != 0, node_app(LIN_ROLE_COMMANDER != 0));
        static StaticTask_t monitor_tcb;
        static StackType_t  monitor_stack[MONITOR_STACK_WORDS];
        (void)xTaskCreateStatic(monitor_task, "monitor", MONITOR_STACK_WORDS, NULL, MONITOR_PRIORITY, monitor_stack,
                                &monitor_tcb);
    }
    vTaskStartScheduler();
    for (;;) {
    }
}
