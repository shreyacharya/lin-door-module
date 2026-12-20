/**
 * @file diag_client.c
 * @brief One request at a time: REQUEST slots until the request is out, then RESPONSE
 *        slots until the answer is complete or DIAG_RESPONSE_TIMEOUT_MS pass.
 */
#include "diag_client.h"

#include <stdio.h>
#include <string.h>

typedef struct {
    uint8_t bytes[6];
    uint8_t len;
} diag_request_t;

static const diag_request_t requests[DIAG_ITEM_COUNT] = {
    [DIAG_ITEM_PRODUCT_ID] = { { 0xB2, 0x00, 0xFF, 0x7F, 0xFF, 0xFF }, 6 },
    [DIAG_ITEM_SW_VERSION] = { { 0x22, 0xF1, 0x95 }, 3 },
    [DIAG_ITEM_SERIAL]     = { { 0x22, 0xF1, 0x8C }, 3 },
    [DIAG_ITEM_ERRORS]     = { { 0x22, 0x01, 0x00 }, 3 },
};

static bool due(uint32_t now_ms, uint32_t deadline_ms)
{
    return (int32_t)(now_ms - deadline_ms) >= 0;
}

static void start_item(diag_client_t *c)
{
    const diag_request_t *r = &requests[c->item];
    c->waiting = false;
    (void)lin_tp_send(&c->tp, DIAG_RESPONDER_NAD, r->bytes, r->len);
}

static void next_item(diag_client_t *c)
{
    c->item = (diag_item_t)(c->item + 1);
    if (c->item >= DIAG_ITEM_COUNT) {
        c->in_round = false;
        c->waiting = false;
        c->next_round_ms = c->round_start_ms + DIAG_ROUND_PERIOD_MS;
        return;
    }
    start_item(c);
}

void diag_client_init(diag_client_t *c, const diag_client_io_t *io, uint32_t now_ms)
{
    memset(c, 0, sizeof *c);
    c->io = io;
    lin_tp_init(&c->tp, DIAG_CLIENT_NAD);
    c->next_round_ms = now_ms + DIAG_FIRST_ROUND_MS;
}

diag_sched_t diag_client_poll(diag_client_t *c, uint32_t now_ms)
{
    if (!c->in_round) {
        if (!due(now_ms, c->next_round_ms)) {
            return DIAG_SCHED_NORMAL;
        }
        c->in_round = true;
        c->round_start_ms = now_ms;
        c->item = DIAG_ITEM_PRODUCT_ID;
        start_item(c);
    }
    if (c->waiting && due(now_ms, c->deadline_ms)) {
        c->io->timeout(c->item, c->io->ctx);
        lin_tp_abort(&c->tp);
        next_item(c);
        if (!c->in_round) {
            return DIAG_SCHED_NORMAL;
        }
    }
    if (!c->waiting) {
        if (c->tp.tx_active) {
            return DIAG_SCHED_REQUEST;
        }
        c->waiting = true;   /* request is out: wait for the answer */
        c->deadline_ms = now_ms + DIAG_RESPONSE_TIMEOUT_MS;
    }
    return DIAG_SCHED_RESPONSE;
}

bool diag_client_fill_master_req(diag_client_t *c, uint8_t data[LIN_TP_FRAME_LEN])
{
    return c->in_round && !c->waiting && lin_tp_next_frame(&c->tp, data);
}

void diag_client_on_slave_resp(diag_client_t *c, const uint8_t *data, uint8_t len, uint32_t now_ms)
{
    (void)now_ms;
    if (!c->waiting || len < LIN_TP_FRAME_LEN || !lin_tp_on_frame(&c->tp, data, true)) {
        return;
    }
    uint8_t resp[LIN_TP_MAX_MSG];
    uint8_t nad;
    size_t n = lin_tp_take(&c->tp, &nad, resp, sizeof resp);
    c->io->report(c->item, resp, n, c->io->ctx);
    next_item(c);
}

static uint16_t be16(const uint8_t *p)
{
    return (uint16_t)((p[0] << 8) | p[1]);
}

size_t diag_describe(diag_item_t item, const uint8_t *resp, size_t len, char *out, size_t capacity)
{
    int n;
    if (len >= 3u && resp[0] == 0x7Fu) {
        n = snprintf(out, capacity, "negative response 0x%02X to service 0x%02X", resp[2], resp[1]);
    } else if (item == DIAG_ITEM_PRODUCT_ID && len >= 6u && resp[0] == 0xF2u) {
        n = snprintf(out, capacity, "product supplier=0x%04X function=0x%04X variant=%u",
                     (unsigned)(resp[1] | (resp[2] << 8)), (unsigned)(resp[3] | (resp[4] << 8)), resp[5]);
    } else if ((item == DIAG_ITEM_SW_VERSION || item == DIAG_ITEM_SERIAL) && len > 3u && resp[0] == 0x62u) {
        n = snprintf(out, capacity, "%s=%.*s", item == DIAG_ITEM_SW_VERSION ? "sw" : "serial",
                     (int)(len - 3u), (const char *)&resp[3]);
    } else if (item == DIAG_ITEM_ERRORS && len >= 11u && resp[0] == 0x62u) {
        n = snprintf(out, capacity, "errors nores=%u cks=%u bit=%u fe=%u", be16(&resp[3]), be16(&resp[5]),
                     be16(&resp[7]), be16(&resp[9]));
    } else {
        n = snprintf(out, capacity, "unexpected response (%u bytes)", (unsigned)len);
    }
    return n < 0 ? 0u : (size_t)n;
}
