#include "ota_stream.h"

#include <stdlib.h>
#include <string.h>

static ota_stream_result_t read_sector(const ota_stream_io_t *io, uint8_t *sector)
{
    size_t offset = 0;
    while (offset < OTA_RELEASE_SECTOR_BYTES) {
        if (!io->authorized(io->context)) return OTA_STREAM_UNAUTHORIZED;
        size_t remaining = OTA_RELEASE_SECTOR_BYTES - offset;
        int count = io->read(io->context, sector + offset, remaining);
        if (count <= 0 || (size_t)count > remaining) return OTA_STREAM_READ;
        offset += (size_t)count;
    }
    return OTA_STREAM_OK;
}

bool ota_stream_signature_sector(const uint8_t *sector)
{
    enum { RSA_SIGNATURE_BLOCK_BYTES = 1216 };
    if (sector[0] != 0xe7 || sector[1] != 0x02) return false;
    for (size_t i = RSA_SIGNATURE_BLOCK_BYTES; i < OTA_RELEASE_SECTOR_BYTES; ++i) {
        if (sector[i] != 0xff) return false;
    }
    return true;
}

ota_stream_result_t ota_stream_stage(const ota_stream_io_t *io, size_t size, ota_release_plan_t *staged)
{
    if (staged == NULL) return OTA_STREAM_INVALID_INPUT;
    *staged = (ota_release_plan_t){0};
    if (io == NULL || !io->authorized || !io->read || !io->begin || !io->write ||
        !io->verify || !io->abort || !ota_release_size_valid(size)) return OTA_STREAM_INVALID_INPUT;
    if (!io->authorized(io->context)) return OTA_STREAM_UNAUTHORIZED;

    uint8_t *sector = malloc(OTA_RELEASE_SECTOR_BYTES);
    if (sector == NULL) return OTA_STREAM_NO_MEMORY;
    uint8_t prefix[OTA_RELEASE_PREFIX_BYTES];
    ota_release_plan_t plan;
    bool opened = false;
    ota_stream_result_t result = read_sector(io, sector);
    if (result != OTA_STREAM_OK) goto done;
    memcpy(prefix, sector, sizeof(prefix));
    result = OTA_STREAM_PREFLIGHT;
    if (ota_release_plan(prefix, sizeof(prefix), size, &plan) != OTA_RELEASE_OK) goto done;
    result = OTA_STREAM_UNAUTHORIZED;
    if (!io->authorized(io->context)) goto done;
    result = OTA_STREAM_BEGIN;
    if (!io->begin(io->context, &plan, size)) goto done;
    opened = true;

    for (size_t offset = 0; offset < size; offset += OTA_RELEASE_SECTOR_BYTES) {
        if (offset != 0) {
            result = read_sector(io, sector);
            if (result != OTA_STREAM_OK) goto done;
        }
        result = OTA_STREAM_TRAILER;
        if (size - offset == OTA_RELEASE_SECTOR_BYTES && !ota_stream_signature_sector(sector)) goto done;
        result = OTA_STREAM_UNAUTHORIZED;
        if (!io->authorized(io->context)) goto done;
        result = OTA_STREAM_WRITE;
        if (!io->write(io->context, sector, OTA_RELEASE_SECTOR_BYTES)) goto done;
    }
    result = OTA_STREAM_UNAUTHORIZED;
    if (!io->authorized(io->context)) goto done;
    opened = false;
    result = OTA_STREAM_VERIFY;
    if (!io->verify(io->context)) goto done;
    ota_release_plan_t current;
    result = OTA_STREAM_SLOT_CHANGED;
    if (ota_release_plan(prefix, sizeof(prefix), size, &current) != OTA_RELEASE_OK ||
        current.partition != plan.partition || current.release != plan.release) goto done;
    result = OTA_STREAM_UNAUTHORIZED;
    if (!io->authorized(io->context)) goto done;
    *staged = current;
    result = OTA_STREAM_OK;

done:
    if (opened) io->abort(io->context);
    free(sector);
    return result;
}
