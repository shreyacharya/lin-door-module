/**
 * @file node_app.c
 * @brief lin_app_t for the door controller (commander) and the window switch (responder).
 */
#include "node_app.h"

#include <stdio.h>
#include <string.h>

#include "bsp.h"
#include "bsp_lin.h"
#include "lin_cluster.h"
#include "lin_diag.h"
#include "lin_tp.h"
#include "FreeRTOS.h"
#include "task.h"

typedef struct {
    door_ctrl_t   door;
    switch_node_t sw;
    uint32_t      next_step_ms;
    bool          started;
    lin_power_t   power;
    bool          button_was_down;   /* SW3 edge detection for sleep / wake-up */
    bool          sleep_pending;     /* commander: go-to-sleep requested, not yet sent */
    bool          sleep_sent;
    uint32_t      sleep_sent_ms;
    /* handed to the Monitor task */
    door_view_t   view;
    bool          view_changed;
    sw_fault_t    fault;
    bool          fault_changed;
    lin_power_state_t power_state;
    bool          power_changed;
    /* diagnostics */
    diag_client_t client;            /* commander */
    diag_sched_t  diag_sched;        /* schedule currently running for the client */
    lin_tp_t      tp;                /* responder */
    char          diag_text[4][NODE_APP_DIAG_TEXT_MAX];   /* handed to the Monitor task */
    uint32_t      diag_text_head;
    uint32_t      diag_text_tail;
} node_app_ctx_t;

static node_app_ctx_t app_ctx;

/* ---- io of the two applications (Lin task) ---- */
static void door_report(const door_view_t *view, void *arg)
{
    (void)arg;
    taskENTER_CRITICAL();
    app_ctx.view = *view;
    app_ctx.view_changed = true;
    taskEXIT_CRITICAL();
}

static void door_lost_led(bool on, void *arg)
{
    (void)arg;
    bsp_led_set(BSP_LED_GREEN, on);
}

static void switch_leds(bool purple, bool green, void *arg)
{
    (void)arg;
    bsp_led_set(BSP_LED_PURPLE, purple);
    bsp_led_set(BSP_LED_GREEN, green);
}

static const door_io_t door_io = { door_report, door_lost_led, NULL };
static const sw_io_t   switch_io = { switch_leds, NULL };

#define DIAG_TEXT_SLOTS 4u

static const lin_slot_t diag_request_schedule[] = { { LIN_ID_MASTER_REQ, LIN_SLOT_MS } };
static const lin_slot_t diag_response_schedule[] = { { LIN_ID_SLAVE_RESP, LIN_SLOT_MS } };

static void push_diag_text(diag_item_t item, const uint8_t *resp, size_t len, bool timed_out)
{
    static const char *const item_names[DIAG_ITEM_COUNT] = { "product", "sw", "serial", "errors" };
    char text[NODE_APP_DIAG_TEXT_MAX];
    if (timed_out) {
        (void)snprintf(text, sizeof text, "%s: no answer within %u ms", item_names[item],
                       (unsigned)DIAG_RESPONSE_TIMEOUT_MS);
    } else {
        (void)diag_describe(item, resp, len, text, sizeof text);
    }
    taskENTER_CRITICAL();
    if (app_ctx.diag_text_head - app_ctx.diag_text_tail < DIAG_TEXT_SLOTS) {
        memcpy(app_ctx.diag_text[app_ctx.diag_text_head % DIAG_TEXT_SLOTS], text, sizeof text);
        app_ctx.diag_text_head++;
    }
    taskEXIT_CRITICAL();
}

static void client_report(diag_item_t item, const uint8_t *resp, size_t len, void *arg)
{
    (void)arg;
    push_diag_text(item, resp, len, false);
}

static void client_timeout(diag_item_t item, void *arg)
{
    (void)arg;
    push_diag_text(item, NULL, 0u, true);
}

static const diag_client_io_t client_io = { client_report, client_timeout, NULL };

/* Commander: run the schedule the diagnostic client asks for. */
static void apply_diag_schedule(uint32_t now_ms)
{
    diag_sched_t wanted = diag_client_poll(&app_ctx.client, now_ms);
    if (wanted == app_ctx.diag_sched) {
        return;
    }
    app_ctx.diag_sched = wanted;
    if (wanted == DIAG_SCHED_REQUEST) {
        lin_task_run_schedule(diag_request_schedule, 1u, true);
    } else if (wanted == DIAG_SCHED_RESPONSE) {
        lin_task_run_schedule(diag_response_schedule, 1u, true);
    } else {
        uint8_t count;
        const lin_slot_t *slots = lin_cluster_normal_schedule(&count);
        lin_task_run_schedule(slots, count, true);
    }
}

static const uint8_t go_to_sleep_frame[LIN_MAX_DATA] = { 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
static const lin_slot_t sleep_schedule[] = { { LIN_ID_MASTER_REQ, LIN_SLOT_MS } };

static void publish_power_state(void)
{
    lin_power_state_t state = lin_power_state(&app_ctx.power);
    taskENTER_CRITICAL();
    if (state != app_ctx.power_state) {
        app_ctx.power_state = state;
        app_ctx.power_changed = true;
    }
    taskEXIT_CRITICAL();
}

static bool button_pressed_edge(void)
{
    bool down = bsp_button_pressed();
    bool edge = down && !app_ctx.button_was_down;
    app_ctx.button_was_down = down;
    return edge;
}

static bool awake(void)
{
    return lin_power_state(&app_ctx.power) == LIN_PWR_AWAKE;
}

static void power_activity(uint32_t now_ms)
{
    (void)lin_power_on_activity(&app_ctx.power, now_ms);
    publish_power_state();
}

/* Carry out what lin_power asks for. */
static void do_power_action(lin_power_action_t action)
{
    switch (action) {
    case LIN_PWR_ACT_SEND_WAKEUP:
        bsp_lin_send_wakeup();
        break;
    case LIN_PWR_ACT_ENTER_SLEEP:
        bsp_led_set(BSP_LED_PURPLE, false);
        bsp_led_set(BSP_LED_GREEN, false);
        break;
    case LIN_PWR_ACT_RESUME_SCHEDULE: {
        uint8_t count;
        const lin_slot_t *slots = lin_cluster_normal_schedule(&count);
        lin_task_run_schedule(slots, count, true);
        app_ctx.diag_sched = DIAG_SCHED_NORMAL;
        break;
    }
    default:
        break;
    }
    publish_power_state();
}

/* Runs the 10 ms step; the first call initialises the application. */
static bool step_due(uint32_t now_ms)
{
    if (!app_ctx.started) {
        app_ctx.started = true;
        app_ctx.next_step_ms = now_ms;
    }
    if ((int32_t)(now_ms - app_ctx.next_step_ms) < 0) {
        return false;
    }
    app_ctx.next_step_ms = now_ms + NODE_APP_STEP_MS;
    return true;
}

/* ---- commander ---- */
static bool door_fill(uint8_t id, uint8_t data[LIN_MAX_DATA])
{
    if (id == LIN_ID_MASTER_REQ && app_ctx.sleep_pending && !app_ctx.sleep_sent) {
        for (uint8_t i = 0u; i < LIN_MAX_DATA; i++) {
            data[i] = go_to_sleep_frame[i];
        }
        app_ctx.sleep_sent = true;
        app_ctx.sleep_sent_ms = bsp_millis();
        return true;
    }
    if (id == LIN_ID_MASTER_REQ) {
        return diag_client_fill_master_req(&app_ctx.client, data);
    }
    return id == LIN_ID_LIGHT_CMD && door_fill_light_cmd(&app_ctx.door, data);
}

static void door_received(uint8_t id, const uint8_t *data, uint8_t len)
{
    if (id == LIN_ID_SWITCH_STATUS) {
        door_on_switch_status(&app_ctx.door, data, len);
    } else if (id == LIN_ID_SLAVE_RESP) {
        diag_client_on_slave_resp(&app_ctx.client, data, len, bsp_millis());
    }
}

static void door_error(uint8_t id, lin_error_t err)
{
    door_on_error(&app_ctx.door, id, err);
}

/* SW3 on the commander: awake -> send go-to-sleep once; asleep -> wake the bus. */
static void door_button(uint32_t now_ms)
{
    if (!button_pressed_edge()) {
        return;
    }
    if (awake() && !app_ctx.sleep_pending) {
        app_ctx.sleep_pending = true;
        app_ctx.sleep_sent = false;
        lin_task_run_schedule(sleep_schedule, 1u, false);   /* one go-to-sleep header, then silence */
    } else if (lin_power_state(&app_ctx.power) == LIN_PWR_SLEEP) {
        do_power_action(lin_power_request_wakeup(&app_ctx.power, now_ms));
    }
}

static void door_tick(uint32_t now_ms)
{
    if (app_ctx.sleep_pending && app_ctx.sleep_sent && (uint32_t)(now_ms - app_ctx.sleep_sent_ms) >= LIN_SLOT_MS) {
        app_ctx.sleep_pending = false;   /* the go-to-sleep frame is out */
        lin_task_stop_schedule();
        do_power_action(lin_power_on_go_to_sleep(&app_ctx.power, now_ms));
    }
    do_power_action(lin_power_poll(&app_ctx.power, now_ms));
    if (awake() && !app_ctx.sleep_pending) {
        apply_diag_schedule(now_ms);
    }
    if (!step_due(now_ms)) {
        return;
    }
    door_button(now_ms);
    if (awake()) {
        door_step(&app_ctx.door, now_ms);
    }
}

/* ---- responder ---- */
static bool switch_fill(uint8_t id, uint8_t data[LIN_MAX_DATA])
{
    if (id == LIN_ID_SLAVE_RESP) {
        return lin_tp_next_frame(&app_ctx.tp, data);   /* silent when no answer is queued */
    }
    return id == LIN_ID_SWITCH_STATUS && sw_fill_status(&app_ctx.sw, data);
}

static uint16_t switch_error_count(lin_error_t err, void *arg)
{
    (void)arg;
    return sw_error_count(&app_ctx.sw, err);
}

static const lin_diag_io_t diag_io = { switch_error_count, NULL };

/* Responder: MASTER_REQ frames -> transport layer -> diagnostic server -> SLAVE_RESP. */
static void switch_diag_request(const uint8_t *data, uint8_t len)
{
    if (len < LIN_TP_FRAME_LEN || !lin_tp_on_frame(&app_ctx.tp, data, false)) {
        return;
    }
    uint8_t req[LIN_TP_MAX_MSG];
    uint8_t resp[LIN_TP_MAX_MSG];
    uint8_t nad;
    size_t n = lin_tp_take(&app_ctx.tp, &nad, req, sizeof req);
    size_t r = lin_diag_handle(&diag_io, req, n, resp, sizeof resp);
    if (r > 0u) {
        (void)lin_tp_send(&app_ctx.tp, LIN_DIAG_NAD, resp, r);
    }
}

static void switch_received(uint8_t id, const uint8_t *data, uint8_t len)
{
    if (id == LIN_ID_LIGHT_CMD) {
        sw_on_light_cmd(&app_ctx.sw, data, len);
    } else if (lin_is_go_to_sleep(id, data, len)) {
        do_power_action(lin_power_on_go_to_sleep(&app_ctx.power, bsp_millis()));
    } else if (id == LIN_ID_MASTER_REQ) {
        switch_diag_request(data, len);
    }
}

static void switch_error(uint8_t id, lin_error_t err)
{
    (void)id;
    sw_on_error(&app_ctx.sw, err);
}

static bool switch_corrupt(uint8_t id)
{
    return id == LIN_ID_SWITCH_STATUS && sw_fault(&app_ctx.sw) == SW_FAULT_BAD_CHECKSUM;
}

static void switch_tick(uint32_t now_ms)
{
    do_power_action(lin_power_poll(&app_ctx.power, now_ms));
    if (!step_due(now_ms)) {
        return;
    }
    if (!awake()) {
        /* asleep: LEDs stay off; SW3 wakes the bus */
        if (button_pressed_edge() && lin_power_state(&app_ctx.power) == LIN_PWR_SLEEP) {
            do_power_action(lin_power_request_wakeup(&app_ctx.power, now_ms));
        }
        return;
    }
    app_ctx.button_was_down = bsp_button_pressed();
    sw_fault_t before = sw_fault(&app_ctx.sw);
    sw_step(&app_ctx.sw, bsp_button_pressed(), now_ms);
    sw_fault_t after = sw_fault(&app_ctx.sw);
    if (after != before) {
        taskENTER_CRITICAL();
        app_ctx.fault = after;
        app_ctx.fault_changed = true;
        taskEXIT_CRITICAL();
    }
}

static const lin_app_t door_app = { door_fill, door_received, door_error, door_tick, NULL, power_activity };
static const lin_app_t switch_app = { switch_fill, switch_received, switch_error, switch_tick, switch_corrupt,
                                      power_activity };

const lin_app_t *node_app(bool commander)
{
    lin_power_init(&app_ctx.power, commander, bsp_millis());
    app_ctx.power_state = LIN_PWR_AWAKE;
    if (commander) {
        door_init(&app_ctx.door, &door_io);
        diag_client_init(&app_ctx.client, &client_io, bsp_millis());
        app_ctx.diag_sched = DIAG_SCHED_NORMAL;
        return &door_app;
    }
    lin_tp_init(&app_ctx.tp, LIN_DIAG_NAD);
    sw_init(&app_ctx.sw, &switch_io, bsp_millis());
    return &switch_app;
}

bool node_app_take_view(door_view_t *out)
{
    taskENTER_CRITICAL();
    bool changed = app_ctx.view_changed;
    *out = app_ctx.view;
    app_ctx.view_changed = false;
    taskEXIT_CRITICAL();
    return changed;
}

bool node_app_take_fault(sw_fault_t *out)
{
    taskENTER_CRITICAL();
    bool changed = app_ctx.fault_changed;
    *out = app_ctx.fault;
    app_ctx.fault_changed = false;
    taskEXIT_CRITICAL();
    return changed;
}

bool node_app_take_power(lin_power_state_t *out)
{
    taskENTER_CRITICAL();
    bool changed = app_ctx.power_changed;
    *out = app_ctx.power_state;
    app_ctx.power_changed = false;
    taskEXIT_CRITICAL();
    return changed;
}

bool node_app_take_diag_text(char out[NODE_APP_DIAG_TEXT_MAX])
{
    taskENTER_CRITICAL();
    bool available = app_ctx.diag_text_tail != app_ctx.diag_text_head;
    if (available) {
        memcpy(out, app_ctx.diag_text[app_ctx.diag_text_tail % DIAG_TEXT_SLOTS], NODE_APP_DIAG_TEXT_MAX);
        app_ctx.diag_text_tail++;
    }
    taskEXIT_CRITICAL();
    return available;
}
