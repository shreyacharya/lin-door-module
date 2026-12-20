/**
 * @file lin_task.h
 * @brief The Lin task: UART events -> frame engine, commander schedule, statistics.
 *
 * The Lin task never logs (a log line takes milliseconds and would make this node miss
 * its response slot): it keeps statistics that a low-priority task prints.
 */
#ifndef LIN_TASK_H
#define LIN_TASK_H

#include "lin_node.h"
#include "lin_schedule.h"

/** Application behind the node; every hook runs in the Lin task. */
typedef struct {
    bool (*fill)(uint8_t id, uint8_t data[LIN_MAX_DATA]);
    void (*received)(uint8_t id, const uint8_t *data, uint8_t len);
    void (*error)(uint8_t id, lin_error_t err);
    void (*tick)(uint32_t now_ms);   /* every Lin task cycle (about 1 ms); may be NULL */
    bool (*corrupt_checksum)(uint8_t id);   /* fault injection: send this response with a bad checksum; may be NULL */
    void (*activity)(uint32_t now_ms);      /* any break or byte on the bus (sleep/wake-up); may be NULL */
} lin_app_t;

typedef struct {
    uint32_t frames_rx;
    uint32_t frames_tx;
    uint32_t errors[LIN_ERR_COUNT];
    uint8_t  last_rx_id;
    uint8_t  last_rx[LIN_MAX_DATA];
    uint8_t  last_rx_len;
    uint8_t  last_tx_id;
    uint8_t  last_tx[LIN_MAX_DATA + 1u];   /* data + checksum */
    uint8_t  last_tx_len;
    uint8_t  last_err_id_per_kind[LIN_ERR_COUNT];   /* frame ID of the latest error of each kind */
} lin_stats_t;

/** Create the Lin task (priority 5). The commander starts the normal schedule. */
void lin_task_start(bool commander, const lin_app_t *app);

/** Copy of the statistics (any task). */
void lin_task_get_stats(lin_stats_t *out);

/* Schedule control for the commander's application: call only from lin_app_t hooks.
 * A new table starts at the next slot boundary; repeat=false sends its headers once. */
void lin_task_run_schedule(const lin_slot_t *slots, uint8_t count, bool repeat);
void lin_task_stop_schedule(void);

#endif /* LIN_TASK_H */
