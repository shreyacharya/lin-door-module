/**
 * @file lin_checksum.h
 * @brief LIN checksum: inverted 8-bit sum with carry.
 */
#ifndef LIN_CHECKSUM_H
#define LIN_CHECKSUM_H

#include "lin_types.h"

/** Checksum of a response; pid is used only for the enhanced type. */
uint8_t lin_checksum(lin_checksum_t type, uint8_t pid, const uint8_t *data, uint8_t len);

/** Classic for the diagnostic frames 0x3C/0x3D, enhanced for every other frame ID. */
lin_checksum_t lin_checksum_type_for(uint8_t id);

#endif /* LIN_CHECKSUM_H */
