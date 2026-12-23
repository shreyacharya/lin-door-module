/**
 * @file lin_task.c
 * @brief USART2 IRQ -> queue -> lin_node; 1 ms cycle for timeouts and the schedule.
 */
#include <string.h>

#include "bsp.h"
#include "bsp_lin.h"
#include "bsp_time.h"
#include "lin_cluster.h"
#include "lin_pid.h"
#include "lin_task.h"
#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"

#define LIN_TASK_PRIORITY    5u
#define LIN_TASK_STACK_WORDS 1024u   /* app hooks run here: diagnostics buffers, snprintf */
#define LIN_QUEUE_LENGTH     32u   /* > one whole frame of events */
#define LIN_CYCLE_TICKS      1u

typedef struct {
    bool             commander;
    const lin_app_t *app;
    lin_node_t       node;
    lin_schedule_t   schedule;
    lin_stats_t      stats;         /* written by the Lin task, copied under a critical section */
    QueueHandle_t    events;
} lin_task_ctx_t;

static lin_task_ctx_t ctx;

/* ---- IRQ side ---- */
static void on_uart_event(const bsp_lin_event_t *ev)
{
    BaseType_t woken = pdFALSE;
    (void)xQueueSendFromISR(ctx.events, ev, &woken);
    portYIELD_FROM_ISR(woken);
}

/* ---- node io (Lin task) ---- */
static bool node_fill(uint8_t id, uint8_t data[LIN_MAX_DATA], void *arg)
{
    (void)arg;
    return ctx.app->fill != NULL && ctx.app->fill(id, data);
}

static void node_received(uint8_t id, const uint8_t *data, uint8_t len, void *arg)
{
    (void)arg;
    taskENTER_CRITICAL();
    ctx.stats.frames_rx++;
    ctx.stats.last_rx_id = id;
    memcpy(ctx.stats.last_rx, data, len);
    ctx.stats.last_rx_len = len;
    taskEXIT_CRITICAL();
    if (ctx.app->received != NULL) {
        ctx.app->received(id, data, len);
    }
}

static void node_error(uint8_t id, lin_error_t err, void *arg)
{
    (void)arg;
    if (err == LIN_ERR_BIT) {
        bsp_lin_abort_tx();
    }
    taskENTER_CRITICAL();
    ctx.stats.errors[err]++;
    ctx.stats.last_err_id_per_kind[err] = id;
    taskEXIT_CRITICAL();
    if (ctx.app->error != NULL) {
        ctx.app->error(id, err);
    }
}

static void node_send(const uint8_t *bytes, uint8_t len, void *arg)
{
    (void)arg;
    uint8_t id = ctx.node.frame != NULL ? ctx.node.frame->id : LIN_ID_UNKNOWN;
    if (ctx.app->corrupt_checksum != NULL && ctx.app->corrupt_checksum(id)) {
        /* bytes is the node's own response buffer, which is also its echo reference:
         * corrupting it there keeps the echo check consistent. */
        ctx.node.buf[len - 1u] = (uint8_t)~ctx.node.buf[len - 1u];
    }
    bsp_lin_send(bytes, len);
    taskENTER_CRITICAL();
    ctx.stats.frames_tx++;
    ctx.stats.last_tx_id = id;
    memcpy(ctx.stats.last_tx, bytes, len);
    ctx.stats.last_tx_len = len;
    taskEXIT_CRITICAL();
}

static const lin_node_io_t node_io = { node_fill, node_received, node_error, node_send, NULL };

/* ---- the task ---- */
static void handle_event(const bsp_lin_event_t *ev)
{
    if (ctx.app->activity != NULL) {
        ctx.app->activity(bsp_millis());
    }
    if (ev->kind == BSP_LIN_EV_BREAK) {
        if (lin_node_on_break(&ctx.node, ev->time_us)) {
            bsp_lin_abort_tx();   /* a new frame started: never finish our old response on top of it */
        }
    } else {
        lin_node_on_byte(&ctx.node, ev->byte, ev->framing_error, ev->time_us);
    }
}

static void lin_task(void *arg)
{
    (void)arg;
    bsp_lin_init(LIN_BITRATE, on_uart_event);
    if (ctx.commander) {
        uint8_t count;
        const lin_slot_t *slots = lin_cluster_normal_schedule(&count);
        lin_sched_start(&ctx.schedule, slots, count, bsp_millis());
    }
    for (;;) {
        bsp_lin_event_t ev;
        if (xQueueReceive(ctx.events, &ev, LIN_CYCLE_TICKS) == pdTRUE) {
            do {
                handle_event(&ev);
            } while (xQueueReceive(ctx.events, &ev, 0) == pdTRUE);
        }
        lin_node_poll(&ctx.node, bsp_micros());
        uint32_t now_ms = bsp_millis();
        if (ctx.app->tick != NULL) {
            ctx.app->tick(now_ms);
        }
        if (ctx.commander && lin_node_idle(&ctx.node)) {   /* never break into a frame in progress */
            int16_t id = lin_sched_tick(&ctx.schedule, now_ms);
            if (id >= 0) {
                bsp_lin_send_header(lin_pid((uint8_t)id));
            }
        }
    }
}

void lin_task_start(bool commander, const lin_app_t *app)
{
    static StaticTask_t   tcb;
    static StackType_t    stack[LIN_TASK_STACK_WORDS];
    static StaticQueue_t  queue_ctrl;
    static uint8_t        queue_storage[LIN_QUEUE_LENGTH * sizeof(bsp_lin_event_t)];

    ctx.commander = commander;
    ctx.app = app;
    uint8_t count;
    const lin_frame_def_t *frames = lin_cluster_frames(commander, &count);
    lin_node_init(&ctx.node, frames, count, &node_io, LIN_BITRATE);
    ctx.events = xQueueCreateStatic(LIN_QUEUE_LENGTH, sizeof(bsp_lin_event_t), queue_storage, &queue_ctrl);
    (void)xTaskCreateStatic(lin_task, "lin", LIN_TASK_STACK_WORDS, NULL, LIN_TASK_PRIORITY, stack, &tcb);
}

void lin_task_get_stats(lin_stats_t *out)
{
    taskENTER_CRITICAL();
    *out = ctx.stats;
    taskEXIT_CRITICAL();
}

void lin_task_run_schedule(const lin_slot_t *slots, uint8_t count, bool repeat)
{
    lin_sched_switch(&ctx.schedule, slots, count, repeat, bsp_millis());
}

void lin_task_stop_schedule(void)
{
    lin_sched_stop(&ctx.schedule);
}
