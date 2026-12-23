/**
 * @file door_ctrl.h
 * @brief Commander application: the door controller.
 *
 * Reads SWITCH_STATUS, drives the responder's light through LIGHT_CMD (mode 3, purple =
 * switch held, green toggled on every new press) and declares the responder lost after
 * three missed SWITCH_STATUS responses in a row.
 */
#ifndef DOOR_CTRL_H
#define DOOR_CTRL_H

#include "lin_node.h"

#define DOOR_LOST_AFTER_MISSES 3u
#define DOOR_BLINK_HALF_MS     250u

typedef struct {
    uint8_t pressed;
    uint8_t press_counter;
    uint8_t response_error;
    bool    responder_lost;
} door_view_t;

typedef struct {
    void (*report)(const door_view_t *view, void *ctx);   /* on every change of the view */
    void (*set_lost_led)(bool on, void *ctx);
    void *ctx;
} door_io_t;

typedef struct {
    const door_io_t *io;
    door_view_t view;
    bool        have_status;
    bool        green;
    uint8_t     misses;
    bool        lost_led_on;
    uint16_t    errors[LIN_ERR_COUNT];
} door_ctrl_t;

void door_init(door_ctrl_t *d, const door_io_t *io);
void door_on_switch_status(door_ctrl_t *d, const uint8_t *data, uint8_t len);
void door_on_error(door_ctrl_t *d, uint8_t id, lin_error_t err);
/** LIGHT_CMD response; always sent, also while the responder is lost. */
bool door_fill_light_cmd(door_ctrl_t *d, uint8_t data[LIN_MAX_DATA]);
/** Every 10 ms: blinks the lost LED at 2 Hz while the responder is lost. */
void door_step(door_ctrl_t *d, uint32_t now_ms);
uint16_t door_error_count(const door_ctrl_t *d, lin_error_t err);

#endif /* DOOR_CTRL_H */
