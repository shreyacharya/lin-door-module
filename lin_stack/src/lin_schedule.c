/**
 * @file lin_schedule.c
 * @brief Slot timing: each header is due slot_ms after the previous one; a late call
 *        restarts the timing from now instead of catching up with a burst.
 */
#include "lin_schedule.h"

void lin_sched_start(lin_schedule_t *s, const lin_slot_t *slots, uint8_t count, uint32_t now_ms)
{
    s->slots = slots;
    s->count = count;
    s->index = 0u;
    s->next_ms = now_ms;
    s->running = count > 0u;
}

void lin_sched_stop(lin_schedule_t *s)
{
    s->running = false;
}

int16_t lin_sched_tick(lin_schedule_t *s, uint32_t now_ms)
{
    if (!s->running || (int32_t)(now_ms - s->next_ms) < 0) {
        return -1;
    }
    const lin_slot_t *slot = &s->slots[s->index];
    s->next_ms += slot->slot_ms;
    if ((int32_t)(now_ms - s->next_ms) >= 0) {
        s->next_ms = now_ms + slot->slot_ms;   /* we were late: no burst */
    }
    s->index = (uint8_t)((s->index + 1u) % s->count);
    return (int16_t)slot->id;
}
