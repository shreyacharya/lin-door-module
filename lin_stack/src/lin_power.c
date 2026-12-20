/**
 * @file lin_power.c
 * @brief Power states: AWAKE -> SLEEP (go-to-sleep or 4 s idle) -> WAKING -> AWAKE.
 *
 * Commander in WAKING: resumes the schedule 100 ms after the wake-up (its own or seen).
 * Responder in WAKING: pulses every 150 ms until a header arrives, 3 pulses per burst,
 * 1.5 s between bursts. Activity within 10 ms of our own pulse is that pulse's echo.
 */
#include "lin_power.h"

#define LIN_ID_MASTER_REQ 0x3Cu
#define GO_TO_SLEEP_CMD   0x00u

static bool due(uint32_t now_ms, uint32_t deadline_ms)
{
    return (int32_t)(now_ms - deadline_ms) >= 0;
}

static lin_power_action_t send_pulse(lin_power_t *p, uint32_t now_ms)
{
    p->pulse_ms = now_ms;
    p->pulse_sent = true;
    p->pulses++;
    p->deadline_ms = now_ms + LIN_PWR_RETRY_MS;
    return LIN_PWR_ACT_SEND_WAKEUP;
}

static void wake_commander(lin_power_t *p, uint32_t now_ms)
{
    p->state = LIN_PWR_WAKING;
    p->deadline_ms = now_ms + LIN_PWR_RESUME_DELAY_MS;
}

void lin_power_init(lin_power_t *p, bool commander, uint32_t now_ms)
{
    p->commander = commander;
    p->state = LIN_PWR_AWAKE;
    p->last_activity_ms = now_ms;
    p->deadline_ms = now_ms;
    p->pulse_ms = now_ms;
    p->pulse_sent = false;
    p->pulses = 0u;
}

lin_power_action_t lin_power_on_activity(lin_power_t *p, uint32_t now_ms)
{
    if (p->pulse_sent && (uint32_t)(now_ms - p->pulse_ms) < LIN_PWR_ECHO_IGNORE_MS) {
        return LIN_PWR_ACT_NONE;   /* the echo of our own wake-up pulse */
    }
    p->last_activity_ms = now_ms;
    switch (p->state) {
    case LIN_PWR_SLEEP:
        if (p->commander) {
            wake_commander(p, now_ms);   /* a responder sent a wake-up */
        } else {
            p->state = LIN_PWR_AWAKE;    /* the commander woke the bus */
        }
        break;
    case LIN_PWR_WAKING:
        if (!p->commander) {
            p->state = LIN_PWR_AWAKE;    /* a header: our wake-up worked */
            p->pulses = 0u;
        }
        break;
    default:
        break;
    }
    return LIN_PWR_ACT_NONE;
}

lin_power_action_t lin_power_on_go_to_sleep(lin_power_t *p, uint32_t now_ms)
{
    (void)now_ms;
    p->state = LIN_PWR_SLEEP;
    p->pulses = 0u;
    return LIN_PWR_ACT_ENTER_SLEEP;
}

lin_power_action_t lin_power_request_wakeup(lin_power_t *p, uint32_t now_ms)
{
    if (p->state != LIN_PWR_SLEEP) {
        return LIN_PWR_ACT_NONE;
    }
    p->pulses = 0u;
    if (p->commander) {
        wake_commander(p, now_ms);
        p->pulse_ms = now_ms;
        p->pulse_sent = true;
        return LIN_PWR_ACT_SEND_WAKEUP;
    }
    p->state = LIN_PWR_WAKING;
    return send_pulse(p, now_ms);
}

lin_power_action_t lin_power_poll(lin_power_t *p, uint32_t now_ms)
{
    switch (p->state) {
    case LIN_PWR_AWAKE:
        if (!p->commander && due(now_ms, p->last_activity_ms + LIN_PWR_IDLE_SLEEP_MS)) {
            p->state = LIN_PWR_SLEEP;
            return LIN_PWR_ACT_ENTER_SLEEP;
        }
        return LIN_PWR_ACT_NONE;
    case LIN_PWR_WAKING:
        if (!due(now_ms, p->deadline_ms)) {
            return LIN_PWR_ACT_NONE;
        }
        if (p->commander) {
            p->state = LIN_PWR_AWAKE;
            p->last_activity_ms = now_ms;
            return LIN_PWR_ACT_RESUME_SCHEDULE;
        }
        if (p->pulses < LIN_PWR_PULSES_PER_BURST) {
            return send_pulse(p, now_ms);
        }
        p->pulses = 0u;   /* burst over: pause, then start the next one */
        p->deadline_ms = now_ms + LIN_PWR_BURST_PAUSE_MS;
        return LIN_PWR_ACT_NONE;
    default:
        return LIN_PWR_ACT_NONE;
    }
}

lin_power_state_t lin_power_state(const lin_power_t *p)
{
    return p->state;
}

bool lin_is_go_to_sleep(uint8_t id, const uint8_t *data, uint8_t len)
{
    return id == LIN_ID_MASTER_REQ && len >= 1u && data[0] == GO_TO_SLEEP_CMD;
}
