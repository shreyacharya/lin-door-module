/**
 * @file node_app.h
 * @brief Glue between the Lin task and this board's application (door or switch).
 *
 * Both applications run inside the Lin task (stepped every 10 ms from its tick hook), so
 * their state is never shared between tasks. What the Monitor task logs is handed over
 * as copies under a critical section.
 */
#ifndef NODE_APP_H
#define NODE_APP_H

#include "diag_client.h"
#include "door_ctrl.h"
#include "lin_power.h"
#include "lin_task.h"
#include "switch_node.h"

#define NODE_APP_STEP_MS 10u

/** The lin_app_t for this role. */
const lin_app_t *node_app(bool commander);

/** Commander: the latest door view, true if it changed since the last call. */
bool node_app_take_view(door_view_t *out);

/** Responder: the current fault injection mode, true if it changed since the last call. */
bool node_app_take_fault(sw_fault_t *out);

/** Both roles: the power state, true if it changed since the last call. */
bool node_app_take_power(lin_power_state_t *out);

#define NODE_APP_DIAG_TEXT_MAX 80u

/** Commander: the next decoded diagnostic answer (or timeout) for the log; false if none. */
bool node_app_take_diag_text(char out[NODE_APP_DIAG_TEXT_MAX]);

#endif /* NODE_APP_H */
