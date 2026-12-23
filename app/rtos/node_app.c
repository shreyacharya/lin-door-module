/**
 * @file node_app.c
 * @brief lin_app_t for the door controller (commander) and the window switch (responder).
 */
#include "node_app.h"

#include "bsp.h"
#include "bsp_lin.h"
#include "lin_cluster.h"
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
        lin_task_run_schedule(slots, count);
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
    return id == LIN_ID_LIGHT_CMD && door_fill_light_cmd(&app_ctx.door, data);
}

static void door_received(uint8_t id, const uint8_t *data, uint8_t len)
{
    if (id == LIN_ID_SWITCH_STATUS) {
        door_on_switch_status(&app_ctx.door, data, len);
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
        lin_task_run_schedule(sleep_schedule, 1u);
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
    return id == LIN_ID_SWITCH_STATUS && sw_fill_status(&app_ctx.sw, data);
}

static void switch_received(uint8_t id, const uint8_t *data, uint8_t len)
{
    if (id == LIN_ID_LIGHT_CMD) {
        sw_on_light_cmd(&app_ctx.sw, data, len);
    } else if (lin_is_go_to_sleep(id, data, len)) {
        do_power_action(lin_power_on_go_to_sleep(&app_ctx.power, bsp_millis()));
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
        return &door_app;
    }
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
