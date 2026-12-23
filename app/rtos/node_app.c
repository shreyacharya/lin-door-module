/**
 * @file node_app.c
 * @brief lin_app_t for the door controller (commander) and the window switch (responder).
 */
#include "node_app.h"

#include "bsp.h"
#include "lin_cluster.h"
#include "FreeRTOS.h"
#include "task.h"

typedef struct {
    door_ctrl_t   door;
    switch_node_t sw;
    uint32_t      next_step_ms;
    bool          started;
    /* handed to the Monitor task */
    door_view_t   view;
    bool          view_changed;
    sw_fault_t    fault;
    bool          fault_changed;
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

static void door_tick(uint32_t now_ms)
{
    if (step_due(now_ms)) {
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
    if (!step_due(now_ms)) {
        return;
    }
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

static const lin_app_t door_app = { door_fill, door_received, door_error, door_tick, NULL };
static const lin_app_t switch_app = { switch_fill, switch_received, switch_error, switch_tick, switch_corrupt };

const lin_app_t *node_app(bool commander)
{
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
