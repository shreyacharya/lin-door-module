/**
 * @file switch_node.h
 * @brief Responder application: window switch (SW3) and ambient light (two LEDs).
 *
 * SWITCH_STATUS (0x10): b0 bit0 pressed; b1 press counter; b2 bit0 response_error,
 * bit1 fault injection active; b3 rolling counter (+1 per response).
 * LIGHT_CMD (0x11): b0 mode (0 off, 1 on, 2 blink 2 Hz, 3 follow switch); b1 bit0 purple,
 * bit1 green. Holding SW3 for 2 s cycles the fault: none -> bad checksum -> no response.
 */
#ifndef SWITCH_NODE_H
#define SWITCH_NODE_H

#include "lin_node.h"

#define SW_HOLD_MS      2000u
#define SW_BLINK_HALF_MS 250u   /* 2 Hz */

typedef enum { SW_FAULT_NONE, SW_FAULT_BAD_CHECKSUM, SW_FAULT_NO_RESPONSE } sw_fault_t;

typedef enum { SW_LIGHT_OFF = 0, SW_LIGHT_ON = 1, SW_LIGHT_BLINK = 2, SW_LIGHT_FOLLOW = 3 } sw_light_mode_t;

typedef struct {
    void (*set_leds)(bool purple, bool green, void *ctx);
    void *ctx;
} sw_io_t;

typedef struct {
    const sw_io_t *io;
    bool       pressed;
    bool       hold_done;        /* the current hold already cycled the fault */
    uint32_t   press_start_ms;
    uint8_t    press_counter;
    uint8_t    rolling_counter;
    bool       response_error;
    sw_fault_t fault;
    uint8_t    light_mode;
    uint8_t    light_bits;
    uint16_t   errors[LIN_ERR_COUNT];
} switch_node_t;

void sw_init(switch_node_t *s, const sw_io_t *io, uint32_t now_ms);
/** Every 10 ms: button state and LED output. */
void sw_step(switch_node_t *s, bool button_down, uint32_t now_ms);
/** SWITCH_STATUS response; false = stay silent (no-response fault). */
bool sw_fill_status(switch_node_t *s, uint8_t data[LIN_MAX_DATA]);
void sw_on_light_cmd(switch_node_t *s, const uint8_t *data, uint8_t len);
/** A LIN error seen by this node: counted, and reported once as response_error. */
void sw_on_error(switch_node_t *s, lin_error_t err);
sw_fault_t sw_fault(const switch_node_t *s);
uint16_t sw_error_count(const switch_node_t *s, lin_error_t err);

#endif /* SWITCH_NODE_H */
