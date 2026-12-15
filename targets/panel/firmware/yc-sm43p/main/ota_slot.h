#pragma once

#include "ota_stream.h"
#include "esp_err.h"

typedef struct {
    uint8_t *bytes;
    size_t size;
    uint32_t address;
    uint32_t release;
    uint8_t sha256[32];
} ota_slot_image_t;

/* Validate an exact signed app in PSRAM without touching either slot. The caller must serialize
 * OTA operations, bound transport reads, and provide revocable authority. */
ota_stream_result_t ota_slot_stage(size_t size, void *context,
                                  bool (*authorized)(void *context),
                                  int (*read)(void *context, uint8_t *data, size_t capacity),
                                  ota_slot_image_t *staged);

void ota_slot_discard(ota_slot_image_t *staged);

/* The staged record is server-owned. Serialize against other OTA and profile
 * mutations and keep credential authority stable through SDK boot selection.
 * The SDK verifies the signature before selecting the image. An SDK error
 * requires reading boot state before another attempt. This does not reboot. */
esp_err_t ota_slot_activate(const ota_slot_image_t *staged, void *context,
                            bool (*authorized)(void *context));
