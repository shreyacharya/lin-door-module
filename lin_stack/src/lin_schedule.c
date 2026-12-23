/**
 * @file lin_schedule.c
 * @brief Slot timing: each header is due slot_ms after the previous one; a late call
 *        restarts the timing from now instead of catching up with a burst. Switching
 *        tables keeps the slot boundary, so a frame in progress is never cut.
 */
#include "lin_schedule.h"

void lin_sched_start(lin_schedule_t *s, const lin_slot_t *slots, uint8_t count, uint32_t now_ms)
{
    s->slots = slots;
    s->count = count;
    s->index = 0u;
    s->next_ms = now_ms;
    s->running = count > 0u;
    s->repeat = true;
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
    if (s->index == 0u && !s->repeat) {
        s->running = false;   /* one-shot table: its last header is out */
    }
    return (int16_t)slot->id;
}

void lin_sched_switch(lin_schedule_t *s, const lin_slot_t *slots, uint8_t count, bool repeat, uint32_t now_ms)
{
    bool keep_boundary = s->running;   /* a header is in flight: let its slot finish */
    uint32_t next_ms = s->next_ms;
    lin_sched_start(s, slots, count, now_ms);
    s->repeat = repeat;
    if (keep_boundary) {
        s->next_ms = next_ms;
    }
}

bool lin_sched_running(const lin_schedule_t *s)
{
    return s->running;
}
