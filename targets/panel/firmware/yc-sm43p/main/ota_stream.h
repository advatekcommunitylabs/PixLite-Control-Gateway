#pragma once

#include <stdbool.h>
#include "ota_release.h"

typedef enum {
    OTA_STREAM_OK,
    OTA_STREAM_INVALID_INPUT,
    OTA_STREAM_NO_MEMORY,
    OTA_STREAM_UNAUTHORIZED,
    OTA_STREAM_READ,
    OTA_STREAM_PREFLIGHT,
    OTA_STREAM_BEGIN,
    OTA_STREAM_WRITE,
    OTA_STREAM_TRAILER,
    OTA_STREAM_VERIFY,
    OTA_STREAM_SLOT_CHANGED,
} ota_stream_result_t;

/* Check the single RSA signature block envelope before cryptographic verification. */
bool ota_stream_signature_sector(const uint8_t *sector);

typedef struct {
    void *context;
    bool (*authorized)(void *context);
    int (*read)(void *context, uint8_t *data, size_t capacity);
    bool (*begin)(void *context, const ota_release_plan_t *plan, size_t size);
    bool (*write)(void *context, const uint8_t *data, size_t size);
    bool (*verify)(void *context);
    void (*abort)(void *context);
} ota_stream_io_t;

/* Caller must serialize all OTA operations, enforce the exact transport body
 * length, and bound blocking I/O. Read returns bytes received, zero at EOF,
 * or a negative error. Begin acquires a handle only on success. Verify
 * consumes it on all outcomes and checks the trusted signature and the
 * exact image length, including the signature sector at its canonical offset.
 * Abort consumes an open handle. No callback may select a boot target.
 * A successful result describes an inactive image. Activation needs a fresh
 * authorization and verification of that same image and the boot state.
 */
ota_stream_result_t ota_stream_stage(const ota_stream_io_t *io, size_t size, ota_release_plan_t *staged);
