/**
 * @file lin_node.h
 * @brief Frame engine shared by commander and responder.
 *
 * Fed with the bus as the UART sees it: break events, received bytes (including the
 * echo of everything this node sends) and microsecond timestamps. The commander's own
 * header comes back through the transceiver echo, so both roles parse every header the
 * same way and answer it when the frame table says they publish it.
 */
#ifndef LIN_NODE_H
#define LIN_NODE_H

#include "lin_types.h"

#define LIN_ID_UNKNOWN 0xFFu   /* error() id when the header gave no valid ID */

typedef enum { LIN_DIR_PUBLISH, LIN_DIR_SUBSCRIBE } lin_dir_t;

typedef struct {
    uint8_t   id;
    uint8_t   len;    /* 1..8 data bytes */
    lin_dir_t dir;    /* seen from this node */
} lin_frame_def_t;

typedef enum {
    LIN_ERR_NO_RESPONSE,  /* subscribed frame: nothing after the PID within the frame max */
    LIN_ERR_INCOMPLETE,   /* some response bytes, but not all, within the frame max */
    LIN_ERR_CHECKSUM,
    LIN_ERR_BIT,          /* published byte read back differently (echo mismatch) */
    LIN_ERR_FRAMING,
    LIN_ERR_SYNC,
    LIN_ERR_PARITY,
    LIN_ERR_COUNT
} lin_error_t;

typedef struct {
    bool (*fill)(uint8_t id, uint8_t data[LIN_MAX_DATA], void *ctx);       /* publisher: false = stay silent */
    void (*received)(uint8_t id, const uint8_t *data, uint8_t len, void *ctx);
    void (*error)(uint8_t id, lin_error_t err, void *ctx);                /* id LIN_ID_UNKNOWN if unknown */
    void (*send)(const uint8_t *bytes, uint8_t len, void *ctx);           /* data + checksum */
    void *ctx;
} lin_node_io_t;

typedef enum {
    LIN_NODE_IDLE,
    LIN_NODE_WAIT_SYNC,
    LIN_NODE_WAIT_PID,
    LIN_NODE_RECEIVING,   /* subscribed response */
    LIN_NODE_ECHO         /* our own response coming back */
} lin_node_state_t;

typedef struct {
    const lin_frame_def_t *table;
    uint8_t                count;
    const lin_node_io_t   *io;
    uint32_t               bitrate;
    lin_node_state_t       state;
    const lin_frame_def_t *frame;          /* frame of the current header */
    uint8_t                pid;
    uint8_t                buf[LIN_MAX_DATA + 1u];   /* response: data + checksum */
    uint8_t                pos;            /* bytes received / echoed so far */
    uint32_t               break_us;       /* start of the current frame */
    uint32_t               deadline_us;    /* break + frame max */
} lin_node_t;

void lin_node_init(lin_node_t *n, const lin_frame_def_t *table, uint8_t count, const lin_node_io_t *io, uint32_t bitrate);
/** A break always restarts header parsing. Returns true when it cut off our own
 *  response: the caller must drop the bytes still queued for sending. */
bool lin_node_on_break(lin_node_t *n, uint32_t now_us);
void lin_node_on_byte(lin_node_t *n, uint8_t byte, bool framing_error, uint32_t now_us);
/** Frame-max timeout; call at least every millisecond. */
void lin_node_poll(lin_node_t *n, uint32_t now_us);
bool lin_node_idle(const lin_node_t *n);

#endif /* LIN_NODE_H */
