/**
 * @file door_ctrl.c
 * @brief Door controller (commander): switch status in, light command out, lost detection.
 */
#include "door_ctrl.h"

#include <string.h>

#include "lin_cluster.h"

#define LIGHT_MODE_FOLLOW 3u
#define LIGHT_PURPLE      0x01u
#define LIGHT_GREEN       0x02u

static void set_view(door_ctrl_t *d, const door_view_t *next)
{
    if (memcmp(&d->view, next, sizeof *next) == 0) {
        return;
    }
    d->view = *next;
    d->io->report(&d->view, d->io->ctx);
}

void door_init(door_ctrl_t *d, const door_io_t *io)
{
    memset(d, 0, sizeof *d);
    d->io = io;
}

void door_on_switch_status(door_ctrl_t *d, const uint8_t *data, uint8_t len)
{
    if (len < LIN_LEN_SWITCH_STATUS) {
        return;
    }
    door_view_t next = d->view;
    next.pressed = data[0] & 0x01u;
    next.press_counter = data[1];
    next.response_error = data[2] & 0x01u;
    next.responder_lost = false;
    if (d->have_status && next.press_counter != d->view.press_counter) {
        d->green = !d->green;
    }
    d->have_status = true;
    d->misses = 0u;
    set_view(d, &next);
}

void door_on_error(door_ctrl_t *d, uint8_t id, lin_error_t err)
{
    if (err < LIN_ERR_COUNT) {
        d->errors[err]++;
    }
    if (id != LIN_ID_SWITCH_STATUS || err != LIN_ERR_NO_RESPONSE) {
        return;
    }
    if (d->misses < DOOR_LOST_AFTER_MISSES) {
        d->misses++;
    }
    if (d->misses >= DOOR_LOST_AFTER_MISSES) {
        door_view_t next = d->view;
        next.responder_lost = true;
        set_view(d, &next);
    }
}

bool door_fill_light_cmd(door_ctrl_t *d, uint8_t data[LIN_MAX_DATA])
{
    data[0] = LIGHT_MODE_FOLLOW;
    data[1] = (uint8_t)((d->view.pressed != 0u ? LIGHT_PURPLE : 0u) | (d->green ? LIGHT_GREEN : 0u));
    return true;
}

void door_step(door_ctrl_t *d, uint32_t now_ms)
{
    bool on = d->view.responder_lost && (now_ms / DOOR_BLINK_HALF_MS) % 2u == 0u;
    if (on != d->lost_led_on) {
        d->lost_led_on = on;
        d->io->set_lost_led(on, d->io->ctx);
    }
}

uint16_t door_error_count(const door_ctrl_t *d, lin_error_t err)
{
    return err < LIN_ERR_COUNT ? d->errors[err] : 0u;
}
