/**
 * @file lin_tp.h
 * @brief LIN transport layer (ISO 17987-2) for the diagnostic frames 0x3C / 0x3D.
 *
 * Frame layout: byte 0 NAD; SF `0L` + L data bytes (L 1..6); FF `1H LL` (12-bit length
 * 7..64 here) + 5 data bytes; CF `2N` + 6 data bytes, N = 1..15, 0, 1 ...; unused bytes 0xFF.
 */
#ifndef LIN_TP_H
#define LIN_TP_H

#include <stddef.h>

#include "lin_types.h"

#define LIN_TP_MAX_MSG    64u
#define LIN_NAD_BROADCAST 0x7Fu
#define LIN_TP_FRAME_LEN  8u

typedef struct {
    uint8_t own_nad;
    /* receive */
    uint8_t rx_buf[LIN_TP_MAX_MSG];
    size_t  rx_expected;
    size_t  rx_len;
    uint8_t rx_nad;
    uint8_t rx_next_sn;
    bool    rx_active;      /* multi-frame message in progress */
    bool    rx_ready;       /* a whole message waits for lin_tp_take */
    /* send */
    uint8_t tx_buf[LIN_TP_MAX_MSG];
    size_t  tx_len;
    size_t  tx_offset;
    uint8_t tx_nad;
    uint8_t tx_next_sn;
    bool    tx_active;
} lin_tp_t;

void lin_tp_init(lin_tp_t *tp, uint8_t own_nad);
/** One received diagnostic frame; true when a whole message is ready.
 *  A single or first frame for this node also drops any message still queued for sending. */
bool lin_tp_on_frame(lin_tp_t *tp, const uint8_t frame[LIN_TP_FRAME_LEN], bool accept_any_nad);
/** Take the ready message; returns its length (0 if none or it does not fit). */
size_t lin_tp_take(lin_tp_t *tp, uint8_t *nad, uint8_t *msg, size_t capacity);
/** Queue a message for sending; false if empty or longer than LIN_TP_MAX_MSG. */
bool lin_tp_send(lin_tp_t *tp, uint8_t nad, const uint8_t *msg, size_t len);
/** Next frame to publish; false when nothing is queued. */
bool lin_tp_next_frame(lin_tp_t *tp, uint8_t frame[LIN_TP_FRAME_LEN]);
/** Drop the message being sent and the one being received. */
void lin_tp_abort(lin_tp_t *tp);

#endif /* LIN_TP_H */
