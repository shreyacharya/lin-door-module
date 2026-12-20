/**
 * @file lin_tp.c
 * @brief Segmentation and reassembly of diagnostic messages over 8-byte frames.
 */
#include "lin_tp.h"

#include <string.h>

#define PCI_SF       0x0u
#define PCI_FF       0x1u
#define PCI_CF       0x2u
#define SF_MAX_DATA  6u
#define FF_DATA      5u
#define CF_DATA      6u
#define PAD          0xFFu

void lin_tp_init(lin_tp_t *tp, uint8_t own_nad)
{
    memset(tp, 0, sizeof *tp);
    tp->own_nad = own_nad;
}

static void rx_complete(lin_tp_t *tp)
{
    tp->rx_active = false;
    tp->rx_ready = true;
}

bool lin_tp_on_frame(lin_tp_t *tp, const uint8_t frame[LIN_TP_FRAME_LEN], bool accept_any_nad)
{
    uint8_t nad = frame[0];
    if (!accept_any_nad && nad != tp->own_nad && nad != LIN_NAD_BROADCAST) {
        return false;
    }
    uint8_t type = (uint8_t)(frame[1] >> 4);
    uint8_t low = (uint8_t)(frame[1] & 0x0Fu);
    if (type == PCI_SF || type == PCI_FF) {
        tp->tx_active = false;   /* a new message for us: any answer still queued is stale */
    }

    if (type == PCI_SF) {
        if (low == 0u || low > SF_MAX_DATA) {
            return false;
        }
        memcpy(tp->rx_buf, &frame[2], low);
        tp->rx_len = low;
        tp->rx_nad = nad;
        rx_complete(tp);
        return true;
    }
    if (type == PCI_FF) {
        size_t len = ((size_t)low << 8) | frame[2];
        tp->rx_active = false;
        if (len <= SF_MAX_DATA || len > LIN_TP_MAX_MSG) {
            return false;
        }
        memcpy(tp->rx_buf, &frame[3], FF_DATA);
        tp->rx_expected = len;
        tp->rx_len = FF_DATA;
        tp->rx_nad = nad;
        tp->rx_next_sn = 1u;
        tp->rx_active = true;
        return false;
    }
    if (type == PCI_CF && tp->rx_active) {
        if (low != tp->rx_next_sn) {
            tp->rx_active = false;   /* lost a frame: drop the whole message */
            return false;
        }
        size_t take = tp->rx_expected - tp->rx_len;
        if (take > CF_DATA) {
            take = CF_DATA;
        }
        memcpy(&tp->rx_buf[tp->rx_len], &frame[2], take);
        tp->rx_len += take;
        tp->rx_next_sn = (uint8_t)((tp->rx_next_sn + 1u) & 0x0Fu);
        if (tp->rx_len == tp->rx_expected) {
            rx_complete(tp);
            return true;
        }
    }
    return false;
}

size_t lin_tp_take(lin_tp_t *tp, uint8_t *nad, uint8_t *msg, size_t capacity)
{
    if (!tp->rx_ready) {
        return 0u;
    }
    tp->rx_ready = false;
    if (tp->rx_len > capacity) {
        return 0u;
    }
    *nad = tp->rx_nad;
    memcpy(msg, tp->rx_buf, tp->rx_len);
    return tp->rx_len;
}

bool lin_tp_send(lin_tp_t *tp, uint8_t nad, const uint8_t *msg, size_t len)
{
    if (len == 0u || len > LIN_TP_MAX_MSG) {
        return false;
    }
    memcpy(tp->tx_buf, msg, len);
    tp->tx_len = len;
    tp->tx_offset = 0u;
    tp->tx_nad = nad;
    tp->tx_next_sn = 1u;
    tp->tx_active = true;
    return true;
}

bool lin_tp_next_frame(lin_tp_t *tp, uint8_t frame[LIN_TP_FRAME_LEN])
{
    if (!tp->tx_active) {
        return false;
    }
    memset(frame, PAD, LIN_TP_FRAME_LEN);
    frame[0] = tp->tx_nad;
    if (tp->tx_offset == 0u && tp->tx_len <= SF_MAX_DATA) {
        frame[1] = (uint8_t)((PCI_SF << 4) | tp->tx_len);
        memcpy(&frame[2], tp->tx_buf, tp->tx_len);
        tp->tx_active = false;
        return true;
    }
    if (tp->tx_offset == 0u) {
        frame[1] = (uint8_t)((PCI_FF << 4) | (tp->tx_len >> 8));
        frame[2] = (uint8_t)(tp->tx_len & 0xFFu);
        memcpy(&frame[3], tp->tx_buf, FF_DATA);
        tp->tx_offset = FF_DATA;
        return true;
    }
    size_t take = tp->tx_len - tp->tx_offset;
    if (take > CF_DATA) {
        take = CF_DATA;
    }
    frame[1] = (uint8_t)((PCI_CF << 4) | tp->tx_next_sn);
    memcpy(&frame[2], &tp->tx_buf[tp->tx_offset], take);
    tp->tx_offset += take;
    tp->tx_next_sn = (uint8_t)((tp->tx_next_sn + 1u) & 0x0Fu);
    if (tp->tx_offset >= tp->tx_len) {
        tp->tx_active = false;
    }
    return true;
}

void lin_tp_abort(lin_tp_t *tp)
{
    tp->tx_active = false;
    tp->rx_active = false;
}
