/**
 * @file lin_cluster.h
 * @brief The cluster of this project (spec §5): frames, directions and schedules.
 */
#ifndef LIN_CLUSTER_H
#define LIN_CLUSTER_H

#include "lin_node.h"
#include "lin_schedule.h"

#define LIN_ID_SWITCH_STATUS 0x10u   /* responder -> commander, 4 bytes */
#define LIN_ID_LIGHT_CMD     0x11u   /* commander -> responder, 2 bytes */
#define LIN_ID_MASTER_REQ    0x3Cu   /* diagnostics / go-to-sleep, 8 bytes */
#define LIN_ID_SLAVE_RESP    0x3Du   /* diagnostic response, 8 bytes */
#define LIN_SLOT_MS          10u

#define LIN_LEN_SWITCH_STATUS 4u
#define LIN_LEN_LIGHT_CMD     2u
#define LIN_LEN_DIAG          8u

/** Frame table as seen from this node (directions depend on the role). */
const lin_frame_def_t *lin_cluster_frames(bool commander, uint8_t *count);

/** Normal schedule: SWITCH_STATUS, LIGHT_CMD (20 ms cycle). */
const lin_slot_t *lin_cluster_normal_schedule(uint8_t *count);

/** Diagnostic schedule: MASTER_REQ, SLAVE_RESP. */
const lin_slot_t *lin_cluster_diag_schedule(uint8_t *count);

#endif /* LIN_CLUSTER_H */
