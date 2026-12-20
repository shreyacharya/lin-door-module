/**
 * @file lin_node.c
 * @brief Header -> (publish + echo check | subscribe + checksum check), with a frame-max timeout.
 *
 * A break always starts a new frame: whatever was in progress is dropped without an
 * error, because the commander only sends the next break once the previous slot is over.
 */
#include "lin_node.h"

#include <stddef.h>

#include "lin_checksum.h"
#include "lin_pid.h"
#include "lin_timing.h"

static void go_idle(lin_node_t *n)
{
    n->state = LIN_NODE_IDLE;
    n->frame = NULL;
    n->pos = 0u;
}

static void report(lin_node_t *n, uint8_t id, lin_error_t err)
{
    if (n->io->error != NULL) {
        n->io->error(id, err, n->io->ctx);
    }
    go_idle(n);
}

static const lin_frame_def_t *find_frame(const lin_node_t *n, uint8_t id)
{
    for (uint8_t i = 0u; i < n->count; i++) {
        if (n->table[i].id == id) {
            return &n->table[i];
        }
    }
    return NULL;
}

static uint8_t response_checksum(const lin_node_t *n, const uint8_t *data)
{
    return lin_checksum(lin_checksum_type_for(n->frame->id), n->pid, data, n->frame->len);
}

static void start_response(lin_node_t *n)
{
    n->deadline_us = n->break_us + lin_frame_max_us(n->frame->len, n->bitrate);
    n->pos = 0u;
    if (n->frame->dir == LIN_DIR_SUBSCRIBE) {
        n->state = LIN_NODE_RECEIVING;
        return;
    }
    uint8_t data[LIN_MAX_DATA] = {0};
    if (!n->io->fill(n->frame->id, data, n->io->ctx)) {
        go_idle(n);
        return;
    }
    for (uint8_t i = 0u; i < n->frame->len; i++) {
        n->buf[i] = data[i];
    }
    n->buf[n->frame->len] = response_checksum(n, data);
    n->state = LIN_NODE_ECHO;
    n->io->send(n->buf, (uint8_t)(n->frame->len + 1u), n->io->ctx);
}

static void on_pid(lin_node_t *n, uint8_t pid)
{
    uint8_t id;
    if (!lin_pid_check(pid, &id)) {
        report(n, LIN_ID_UNKNOWN, LIN_ERR_PARITY);
        return;
    }
    n->frame = find_frame(n, id);
    if (n->frame == NULL) {
        go_idle(n);   /* another node's frame, or one this cluster does not use */
        return;
    }
    n->pid = pid;
    start_response(n);
}

static void on_response_byte(lin_node_t *n, uint8_t byte)
{
    uint8_t total = (uint8_t)(n->frame->len + 1u);
    n->buf[n->pos++] = byte;
    if (n->pos < total) {
        return;
    }
    uint8_t id = n->frame->id;
    if (n->buf[n->frame->len] != response_checksum(n, n->buf)) {
        report(n, id, LIN_ERR_CHECKSUM);
        return;
    }
    if (n->io->received != NULL) {
        n->io->received(id, n->buf, n->frame->len, n->io->ctx);
    }
    go_idle(n);
}

static void on_echo_byte(lin_node_t *n, uint8_t byte, bool framing_error)
{
    if (framing_error || byte != n->buf[n->pos]) {
        report(n, n->frame->id, LIN_ERR_BIT);
        return;
    }
    n->pos++;
    if (n->pos == n->frame->len + 1u) {
        go_idle(n);
    }
}

void lin_node_init(lin_node_t *n, const lin_frame_def_t *table, uint8_t count, const lin_node_io_t *io, uint32_t bitrate)
{
    n->table = table;
    n->count = count;
    n->io = io;
    n->bitrate = bitrate;
    n->break_us = 0u;
    n->deadline_us = 0u;
    n->pid = 0u;
    go_idle(n);
}

bool lin_node_on_break(lin_node_t *n, uint32_t now_us)
{
    bool cut = n->state == LIN_NODE_ECHO;   /* our response was still going out */
    go_idle(n);
    n->state = LIN_NODE_WAIT_SYNC;
    n->break_us = now_us;
    /* Until the ID is known, allow the longest frame. */
    n->deadline_us = now_us + lin_frame_max_us(LIN_MAX_DATA, n->bitrate);
    return cut;
}

void lin_node_on_byte(lin_node_t *n, uint8_t byte, bool framing_error, uint32_t now_us)
{
    (void)now_us;   /* timing is checked by lin_node_poll against the frame max */
    switch (n->state) {
    case LIN_NODE_IDLE:
        break;
    case LIN_NODE_WAIT_SYNC:
        if (framing_error || byte != LIN_SYNC) {
            report(n, LIN_ID_UNKNOWN, LIN_ERR_SYNC);
        } else {
            n->state = LIN_NODE_WAIT_PID;
        }
        break;
    case LIN_NODE_WAIT_PID:
        if (framing_error) {
            report(n, LIN_ID_UNKNOWN, LIN_ERR_FRAMING);
        } else {
            on_pid(n, byte);
        }
        break;
    case LIN_NODE_RECEIVING:
        if (framing_error) {
            report(n, n->frame->id, LIN_ERR_FRAMING);
        } else {
            on_response_byte(n, byte);
        }
        break;
    case LIN_NODE_ECHO:
        on_echo_byte(n, byte, framing_error);
        break;
    }
}

void lin_node_poll(lin_node_t *n, uint32_t now_us)
{
    if (n->state == LIN_NODE_IDLE || (int32_t)(now_us - n->deadline_us) < 0) {
        return;
    }
    switch (n->state) {
    case LIN_NODE_RECEIVING:
        report(n, n->frame->id, n->pos == 0u ? LIN_ERR_NO_RESPONSE : LIN_ERR_INCOMPLETE);
        break;
    case LIN_NODE_ECHO:
        report(n, n->frame->id, LIN_ERR_BIT);   /* our own bytes never came back */
        break;
    default:
        go_idle(n);   /* header never completed: nothing to report */
        break;
    }
}

bool lin_node_idle(const lin_node_t *n)
{
    return n->state == LIN_NODE_IDLE;
}
