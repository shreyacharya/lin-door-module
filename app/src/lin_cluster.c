/**
 * @file lin_cluster.c
 * @brief Spec §5 frame table, from both points of view, and the two schedules.
 */
#include "lin_cluster.h"

static const lin_frame_def_t commander_frames[] = {
    { LIN_ID_SWITCH_STATUS, LIN_LEN_SWITCH_STATUS, LIN_DIR_SUBSCRIBE },
    { LIN_ID_LIGHT_CMD,     LIN_LEN_LIGHT_CMD,     LIN_DIR_PUBLISH },
    { LIN_ID_MASTER_REQ,    LIN_LEN_DIAG,          LIN_DIR_PUBLISH },
    { LIN_ID_SLAVE_RESP,    LIN_LEN_DIAG,          LIN_DIR_SUBSCRIBE },
};

static const lin_frame_def_t responder_frames[] = {
    { LIN_ID_SWITCH_STATUS, LIN_LEN_SWITCH_STATUS, LIN_DIR_PUBLISH },
    { LIN_ID_LIGHT_CMD,     LIN_LEN_LIGHT_CMD,     LIN_DIR_SUBSCRIBE },
    { LIN_ID_MASTER_REQ,    LIN_LEN_DIAG,          LIN_DIR_SUBSCRIBE },
    { LIN_ID_SLAVE_RESP,    LIN_LEN_DIAG,          LIN_DIR_PUBLISH },
};

static const lin_slot_t normal_schedule[] = {
    { LIN_ID_SWITCH_STATUS, LIN_SLOT_MS },
    { LIN_ID_LIGHT_CMD,     LIN_SLOT_MS },
};

static const lin_slot_t diag_schedule[] = {
    { LIN_ID_MASTER_REQ, LIN_SLOT_MS },
    { LIN_ID_SLAVE_RESP, LIN_SLOT_MS },
};

#define COUNT(a) ((uint8_t)(sizeof(a) / sizeof((a)[0])))

const lin_frame_def_t *lin_cluster_frames(bool commander, uint8_t *count)
{
    *count = commander ? COUNT(commander_frames) : COUNT(responder_frames);
    return commander ? commander_frames : responder_frames;
}

const lin_slot_t *lin_cluster_normal_schedule(uint8_t *count)
{
    *count = COUNT(normal_schedule);
    return normal_schedule;
}

const lin_slot_t *lin_cluster_diag_schedule(uint8_t *count)
{
    *count = COUNT(diag_schedule);
    return diag_schedule;
}
