#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_partition.h"

enum {
    OTA_RELEASE_PREFIX_BYTES = 320,
    OTA_RELEASE_SECTOR_BYTES = 4096,
    OTA_RELEASE_SLOT_BYTES = 5 * 1024 * 1024,
};

static inline bool ota_release_size_valid(size_t size)
{
    return size >= 2 * OTA_RELEASE_SECTOR_BYTES && size <= OTA_RELEASE_SLOT_BYTES &&
        size % OTA_RELEASE_SECTOR_BYTES == 0;
}

typedef enum {
    OTA_RELEASE_OK,
    OTA_RELEASE_INVALID_INPUT,
    OTA_RELEASE_BOOT_STATE,
    OTA_RELEASE_SLOT,
    OTA_RELEASE_SIZE,
    OTA_RELEASE_IMAGE,
    OTA_RELEASE_CHIP,
    OTA_RELEASE_BOARD,
    OTA_RELEASE_PROFILE,
    OTA_RELEASE_SEQUENCE,
} ota_release_result_t;

typedef struct {
    const esp_partition_t *partition;
    uint32_t release;
} ota_release_plan_t;

/* Checks untrusted prefix and current device state without opening an OTA handle.
 * A successful plan is neither signature validation nor authority to write.
 */
ota_release_result_t ota_release_plan(const uint8_t *prefix, size_t prefix_size, size_t signed_size,
                                      ota_release_plan_t *plan);

/* Highest profile encoding readable by the running app and its VALID recovery slot.
 * Zero refuses persistence. This inspects local flash, never promotes an image. */
unsigned ota_release_profile_ceiling(void);
