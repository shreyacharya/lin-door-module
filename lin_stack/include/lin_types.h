/**
 * @file lin_types.h
 * @brief Basic LIN constants and types shared by the stack.
 */
#ifndef LIN_TYPES_H
#define LIN_TYPES_H

#include <stdbool.h>
#include <stdint.h>

#define LIN_MAX_DATA 8u
#define LIN_SYNC     0x55u
#define LIN_BITRATE  19200u

typedef enum {
    LIN_CHECKSUM_CLASSIC,    /* data bytes only (LIN 1.x, and 0x3C/0x3D in LIN 2.x) */
    LIN_CHECKSUM_ENHANCED    /* PID + data bytes (LIN 2.x frames 0x00..0x3B) */
} lin_checksum_t;

#endif /* LIN_TYPES_H */
