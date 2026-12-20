/**
 * @file lin_power.h
 * @brief Sleep and wake-up timing (LIN 2.x): go-to-sleep, bus-idle sleep, wake-up pulses.
 *
 * The caller feeds bus activity and its own requests and carries out the returned action
 * (send a wake-up pulse, enter sleep, resume the schedule).
 */
#ifndef LIN_POWER_H
#define LIN_POWER_H

#include "lin_types.h"

#define LIN_PWR_IDLE_SLEEP_MS     4000u   /* responder: no bus activity for this long -> sleep */
#define LIN_PWR_RESUME_DELAY_MS   100u    /* commander: wake-up seen -> first header */
#define LIN_PWR_RETRY_MS          150u    /* responder: no header after a pulse -> pulse again */
#define LIN_PWR_PULSES_PER_BURST  3u
#define LIN_PWR_BURST_PAUSE_MS    1500u
#define LIN_PWR_ECHO_IGNORE_MS    10u     /* our own pulse comes back through the echo; headers come >= 100 ms later */

typedef enum { LIN_PWR_AWAKE, LIN_PWR_SLEEP, LIN_PWR_WAKING } lin_power_state_t;

typedef enum {
    LIN_PWR_ACT_NONE,
    LIN_PWR_ACT_SEND_WAKEUP,
    LIN_PWR_ACT_ENTER_SLEEP,
    LIN_PWR_ACT_RESUME_SCHEDULE
} lin_power_action_t;

typedef struct {
    bool              commander;
    lin_power_state_t state;
    uint32_t          last_activity_ms;
    uint32_t          deadline_ms;    /* WAKING: next pulse (responder) or resume (commander) */
    uint32_t          pulse_ms;       /* time of our latest wake-up pulse */
    bool              pulse_sent;
    uint8_t           pulses;         /* pulses in the current burst */
} lin_power_t;

void lin_power_init(lin_power_t *p, bool commander, uint32_t now_ms);
/** Any break, byte or framing error seen on the bus. */
lin_power_action_t lin_power_on_activity(lin_power_t *p, uint32_t now_ms);
/** A go-to-sleep command was received (responder) or has been sent (commander). */
lin_power_action_t lin_power_on_go_to_sleep(lin_power_t *p, uint32_t now_ms);
/** Local wake-up request (SW3 while asleep). */
lin_power_action_t lin_power_request_wakeup(lin_power_t *p, uint32_t now_ms);
lin_power_action_t lin_power_poll(lin_power_t *p, uint32_t now_ms);
lin_power_state_t lin_power_state(const lin_power_t *p);

/** MASTER_REQ (0x3C) whose first data byte is 0x00. */
bool lin_is_go_to_sleep(uint8_t id, const uint8_t *data, uint8_t len);

#endif /* LIN_POWER_H */
