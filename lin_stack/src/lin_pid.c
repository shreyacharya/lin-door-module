/**
 * @file lin_pid.c
 * @brief P0 = ID0^ID1^ID2^ID4, P1 = !(ID1^ID3^ID4^ID5), sent as bits 6 and 7.
 */
#include "lin_pid.h"

static uint8_t bit(uint8_t value, uint8_t n)
{
    return (uint8_t)((value >> n) & 1u);
}

uint8_t lin_pid(uint8_t id)
{
    id &= LIN_ID_MAX;
    uint8_t p0 = bit(id, 0) ^ bit(id, 1) ^ bit(id, 2) ^ bit(id, 4);
    uint8_t p1 = (uint8_t)(1u ^ bit(id, 1) ^ bit(id, 3) ^ bit(id, 4) ^ bit(id, 5));
    return (uint8_t)(id | (uint8_t)(p0 << 6) | (uint8_t)(p1 << 7));
}

bool lin_pid_check(uint8_t pid, uint8_t *id)
{
    uint8_t candidate = pid & LIN_ID_MAX;
    if (lin_pid(candidate) != pid) {
        return false;
    }
    *id = candidate;
    return true;
}
