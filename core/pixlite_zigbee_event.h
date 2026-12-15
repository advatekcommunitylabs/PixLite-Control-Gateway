/* SPDX-License-Identifier: MIT */
#pragma once

#include <stdbool.h>
#include <stdint.h>

/* The radio adapter must verify a direct client-to-server ZCL frame first.
 * These event IDs are saved in profiles independently of the radio used. */
static inline uint32_t pg_zigbee_event(uint8_t endpoint, uint16_t cluster, uint8_t command,
                                       unsigned length, uint8_t mode)
{
    if (!endpoint || endpoint > 240) return 0;
    if (cluster == 6 && command <= 2 && !length)
        return (uint32_t)endpoint << 24 | UINT32_C(6) << 16 | (uint32_t)command << 8;
    if (cluster == 8) {
        const bool move = (command == 1 || command == 5) && (length == 2 || length == 4) && mode <= 1;
        const bool stop = (command == 3 || command == 7) && (length == 0 || length == 2);
        if (move || stop)
            return (uint32_t)endpoint << 24 | UINT32_C(8) << 16 | (uint32_t)command << 8 | (move ? mode : 0);
    }
    return 0;
}

static inline bool pg_zigbee_valid_event(uint32_t event)
{
    const uint8_t cluster = (uint8_t)(event >> 16), command = (uint8_t)(event >> 8);
    const unsigned length = cluster == 8 && (command == 1 || command == 5) ? 2 : 0;
    return event && event == pg_zigbee_event((uint8_t)(event >> 24), cluster, command, length, (uint8_t)event);
}
