/**
 * @file switch_node.c
 * @brief Window switch + ambient light (responder). A press counts on its rising edge;
 *        a hold of SW_HOLD_MS steps the fault injection once per hold.
 */
#include "switch_node.h"

#include <string.h>

#define STATUS_PRESSED        0x01u
#define STATUS_RESPONSE_ERROR 0x01u
#define STATUS_FAULT_ACTIVE   0x02u
#define LIGHT_PURPLE          0x01u
#define LIGHT_GREEN           0x02u

void sw_init(switch_node_t *s, const sw_io_t *io, uint32_t now_ms)
{
    memset(s, 0, sizeof *s);
    s->io = io;
    s->press_start_ms = now_ms;
    s->light_mode = SW_LIGHT_OFF;
}

static void step_fault(switch_node_t *s)
{
    switch (s->fault) {
    case SW_FAULT_NONE:         s->fault = SW_FAULT_BAD_CHECKSUM; break;
    case SW_FAULT_BAD_CHECKSUM: s->fault = SW_FAULT_NO_RESPONSE;  break;
    default:                    s->fault = SW_FAULT_NONE;         break;
    }
}

static void update_button(switch_node_t *s, bool button_down, uint32_t now_ms)
{
    if (button_down && !s->pressed) {
        s->press_counter++;
        s->press_start_ms = now_ms;
        s->hold_done = false;
    }
    s->pressed = button_down;
    if (button_down && !s->hold_done && (uint32_t)(now_ms - s->press_start_ms) >= SW_HOLD_MS) {
        step_fault(s);
        s->hold_done = true;
    }
}

static void update_leds(const switch_node_t *s, uint32_t now_ms)
{
    bool purple = (s->light_bits & LIGHT_PURPLE) != 0u;
    bool green = (s->light_bits & LIGHT_GREEN) != 0u;
    switch (s->light_mode) {
    case SW_LIGHT_ON:
    case SW_LIGHT_FOLLOW:
        break;
    case SW_LIGHT_BLINK:
        if ((now_ms / SW_BLINK_HALF_MS) % 2u != 0u) {
            purple = false;
            green = false;
        }
        break;
    default:
        purple = false;
        green = false;
        break;
    }
    s->io->set_leds(purple, green, s->io->ctx);
}

void sw_step(switch_node_t *s, bool button_down, uint32_t now_ms)
{
    update_button(s, button_down, now_ms);
    update_leds(s, now_ms);
}

bool sw_fill_status(switch_node_t *s, uint8_t data[LIN_MAX_DATA])
{
    if (s->fault == SW_FAULT_NO_RESPONSE) {
        return false;
    }
    data[0] = s->pressed ? STATUS_PRESSED : 0u;
    data[1] = s->press_counter;
    data[2] = (uint8_t)((s->response_error ? STATUS_RESPONSE_ERROR : 0u) |
                        (s->fault != SW_FAULT_NONE ? STATUS_FAULT_ACTIVE : 0u));
    data[3] = s->rolling_counter++;
    s->response_error = false;   /* reported once */
    return true;
}

void sw_on_light_cmd(switch_node_t *s, const uint8_t *data, uint8_t len)
{
    if (len < 2u) {
        return;
    }
    s->light_mode = data[0];
    s->light_bits = data[1];
}

void sw_on_error(switch_node_t *s, lin_error_t err)
{
    if (err < LIN_ERR_COUNT) {
        s->errors[err]++;
    }
    s->response_error = true;
}

sw_fault_t sw_fault(const switch_node_t *s)
{
    return s->fault;
}

uint16_t sw_error_count(const switch_node_t *s, lin_error_t err)
{
    return err < LIN_ERR_COUNT ? s->errors[err] : 0u;
}
