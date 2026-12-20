/**
 * @file lin_pid.h
 * @brief LIN protected identifier (PID): 6-bit frame ID plus two parity bits.
 */
#ifndef LIN_PID_H
#define LIN_PID_H

#include <stdbool.h>
#include <stdint.h>

#define LIN_ID_MAX 0x3Fu

/** Protected identifier of a frame ID (0..0x3F; higher bits are ignored). */
uint8_t lin_pid(uint8_t id);

/** Check the parity bits of a received PID; on success write the 6-bit ID. */
bool lin_pid_check(uint8_t pid, uint8_t *id);

#endif /* LIN_PID_H */
