/**
 * @file lin_schedule.h
 * @brief Commander schedule table: which header is due in which slot.
 */
#ifndef LIN_SCHEDULE_H
#define LIN_SCHEDULE_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t  id;
    uint16_t slot_ms;   /* time from this header to the next one */
} lin_slot_t;

typedef struct {
    const lin_slot_t *slots;
    uint8_t           count;
    uint8_t           index;     /* slot whose header is due next */
    uint32_t          next_ms;
    bool              running;
} lin_schedule_t;

/** Start at the first slot; its header is due at now_ms. */
void lin_sched_start(lin_schedule_t *s, const lin_slot_t *slots, uint8_t count, uint32_t now_ms);
void lin_sched_stop(lin_schedule_t *s);

/** Frame ID whose header is due now, or -1. A late call returns one ID, never a burst. */
int16_t lin_sched_tick(lin_schedule_t *s, uint32_t now_ms);

#endif /* LIN_SCHEDULE_H */
