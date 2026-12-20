/**
 * @file lin_checksum.c
 * @brief Sum with carry (a sum above 0xFF wraps by subtracting 0xFF), then inverted.
 */
#include "lin_checksum.h"

#define LIN_ID_DIAG_REQUEST  0x3Cu
#define LIN_ID_DIAG_RESPONSE 0x3Du

uint8_t lin_checksum(lin_checksum_t type, uint8_t pid, const uint8_t *data, uint8_t len)
{
    uint16_t sum = (type == LIN_CHECKSUM_ENHANCED) ? pid : 0u;
    for (uint8_t i = 0u; i < len; i++) {
        sum = (uint16_t)(sum + data[i]);
        if (sum > 0xFFu) {
            sum = (uint16_t)(sum - 0xFFu);
        }
    }
    return (uint8_t)~sum;
}

lin_checksum_t lin_checksum_type_for(uint8_t id)
{
    if (id == LIN_ID_DIAG_REQUEST || id == LIN_ID_DIAG_RESPONSE) {
        return LIN_CHECKSUM_CLASSIC;
    }
    return LIN_CHECKSUM_ENHANCED;
}
