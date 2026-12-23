/**
 * @file diag_client.h
 * @brief Commander diagnostic client: reads four items from the responder, one round
 *        1 s after boot and then every 30 s, and tells the Lin task which schedule to run.
 */
#ifndef DIAG_CLIENT_H
#define DIAG_CLIENT_H

#include <stddef.h>

#include "lin_tp.h"

#define DIAG_FIRST_ROUND_MS      1000u
#define DIAG_ROUND_PERIOD_MS     30000u
#define DIAG_RESPONSE_TIMEOUT_MS 1000u
#define DIAG_RESPONDER_NAD       0x02u
#define DIAG_CLIENT_NAD          0x00u   /* the commander has no NAD of its own */

typedef enum { DIAG_ITEM_PRODUCT_ID, DIAG_ITEM_SW_VERSION, DIAG_ITEM_SERIAL, DIAG_ITEM_ERRORS, DIAG_ITEM_COUNT } diag_item_t;

/** Which schedule the commander should run now. */
typedef enum {
    DIAG_SCHED_NORMAL,     /* no diagnostics: SWITCH_STATUS / LIGHT_CMD */
    DIAG_SCHED_REQUEST,    /* MASTER_REQ slots: request frames to send */
    DIAG_SCHED_RESPONSE    /* SLAVE_RESP slots: waiting for the answer */
} diag_sched_t;

typedef struct {
    void (*report)(diag_item_t item, const uint8_t *resp, size_t len, void *ctx);
    void (*timeout)(diag_item_t item, void *ctx);
    void *ctx;
} diag_client_io_t;

typedef struct {
    const diag_client_io_t *io;
    lin_tp_t    tp;
    diag_item_t item;
    bool        in_round;
    bool        waiting;          /* request sent, answer not complete yet */
    uint32_t    round_start_ms;
    uint32_t    next_round_ms;
    uint32_t    deadline_ms;
} diag_client_t;

void diag_client_init(diag_client_t *c, const diag_client_io_t *io, uint32_t now_ms);
diag_sched_t diag_client_poll(diag_client_t *c, uint32_t now_ms);
/** MASTER_REQ data; false when no request frame is due. */
bool diag_client_fill_master_req(diag_client_t *c, uint8_t data[LIN_TP_FRAME_LEN]);
void diag_client_on_slave_resp(diag_client_t *c, const uint8_t *data, uint8_t len, uint32_t now_ms);

/** Human-readable text for a response, for the log. Returns the text length. */
size_t diag_describe(diag_item_t item, const uint8_t *resp, size_t len, char *out, size_t capacity);

#endif /* DIAG_CLIENT_H */
