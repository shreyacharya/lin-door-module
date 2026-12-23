/**
 * @file bsp_lin.h
 * @brief USART2 in LIN mode on the TLIN1029 transceiver: break send/detect, bytes, wake-up.
 *
 * Every byte on the bus is reported, including the echo of what this node sends
 * (the transceiver feeds TXD back to RXD). The UART's own break character (0x00 with
 * a framing error) is dropped here, so the frame engine sees one BREAK event per frame.
 */
#ifndef BSP_LIN_H
#define BSP_LIN_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { BSP_LIN_EV_BREAK, BSP_LIN_EV_BYTE } bsp_lin_event_kind_t;

typedef struct {
    bsp_lin_event_kind_t kind;
    uint8_t              byte;
    bool                 framing_error;
    uint32_t             time_us;
} bsp_lin_event_t;

/** Called from the USART2 interrupt: keep it short (queue the event). */
typedef void (*bsp_lin_event_hook_t)(const bsp_lin_event_t *ev);

void bsp_lin_init(uint32_t bitrate, bsp_lin_event_hook_t hook);

/** Commander: break (13 bits, SBKRQ), then 0x55 and the PID. Returns at once. */
void bsp_lin_send_header(uint8_t pid);

/** Queue response bytes (data + checksum); sent by interrupt, returns at once. */
void bsp_lin_send(const uint8_t *bytes, uint8_t len);

/** Drop whatever is still queued (after a bit error). */
void bsp_lin_abort_tx(void);

/** Wake-up: hold the bus dominant for 1 ms (TX pin as GPIO), then back to the UART. */
void bsp_lin_send_wakeup(void);

#endif /* BSP_LIN_H */
