#include "ota_slot.h"

#include <stdlib.h>
#include <string.h>
#include "esp_image_format.h"
#include "esp_ota_ops.h"
#include "esp_secure_boot.h"
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#endif
#include "mbedtls/sha256.h"

typedef struct {
    void *input;
    bool (*authorized)(void *input);
    const uint8_t *bytes;
    size_t offset;
    const esp_partition_t *partition;
    size_t size;
    esp_ota_handle_t handle;
    uint8_t sha256[32];
} ota_slot_t;

static esp_err_t flash_digest(const esp_partition_t *partition, size_t size, void *context,
                              bool (*authorized)(void *context), uint8_t digest[32])
{
    enum { CHUNK_BYTES = 1024 };
    uint8_t *buffer = malloc(CHUNK_BYTES);
    if (buffer == NULL) return ESP_ERR_NO_MEM;
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    esp_err_t result = mbedtls_sha256_starts(&sha, 0) == 0 ? ESP_OK : ESP_FAIL;
    for (size_t offset = 0; result == ESP_OK && offset < size;) {
        if (!authorized(context)) {
            result = ESP_ERR_INVALID_STATE;
            break;
        }
        const size_t count = size - offset < CHUNK_BYTES ? size - offset : CHUNK_BYTES;
        result = esp_partition_read(partition, offset, buffer, count);
        if (result == ESP_OK && mbedtls_sha256_update(&sha, buffer, count) != 0) result = ESP_FAIL;
        offset += count;
    }
    if (result == ESP_OK && mbedtls_sha256_finish(&sha, digest) != 0) result = ESP_FAIL;
    mbedtls_sha256_free(&sha);
    free(buffer);
    return result;
}

static bool slot_authorized(void *context)
{
    ota_slot_t *slot = context;
    return slot->authorized(slot->input);
}

static int slot_read(void *context, uint8_t *data, size_t capacity)
{
    ota_slot_t *slot = context;
    if (capacity > slot->size - slot->offset) return -1;
    memcpy(data, slot->bytes + slot->offset, capacity);
    slot->offset += capacity;
    return (int)capacity;
}

static bool slot_begin(void *context, const ota_release_plan_t *plan, size_t size)
{
    ota_slot_t *slot = context;
    slot->partition = plan->partition;
    slot->size = size;
    /* The stream writes whole sectors in order. Erase only as each arrives. */
    return esp_ota_begin(slot->partition, OTA_WITH_SEQUENTIAL_WRITES, &slot->handle) == ESP_OK;
}

static bool slot_write(void *context, const uint8_t *data, size_t size)
{
    ota_slot_t *slot = context;
    return esp_ota_write(slot->handle, data, size) == ESP_OK;
}

static void slot_abort(void *context)
{
    ota_slot_t *slot = context;
    esp_ota_abort(slot->handle);
}

static bool slot_verify(void *context)
{
    ota_slot_t *slot = context;
    const esp_partition_pos_t body = {.offset = slot->partition->address, .size = slot->size};
    esp_image_metadata_t metadata;
    const size_t trailer = slot->size - OTA_RELEASE_SECTOR_BYTES;
    /* The pinned SDK reports the image length through the appended digest.
     * Rounding it up must land on the uploaded signature sector. */
    if (esp_image_get_metadata(&body, &metadata) != ESP_OK || metadata.image_len > trailer ||
        metadata.image_len <= trailer - OTA_RELEASE_SECTOR_BYTES || !slot_authorized(slot)) {
        slot_abort(slot);
        return false;
    }
    /* This signed-update SDK build verifies the app against the running app's key. */
    return esp_ota_end(slot->handle) == ESP_OK &&
        flash_digest(slot->partition, slot->size, slot->input, slot->authorized, slot->sha256) == ESP_OK;
}

static bool memory_digest(const uint8_t *bytes, size_t size, void *context,
                          bool (*authorized)(void *context), uint8_t digest[32])
{
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    bool ok = mbedtls_sha256_starts(&sha, 0) == 0;
    for (size_t offset = 0; ok && offset < size; offset += OTA_RELEASE_SECTOR_BYTES) {
        ok = authorized(context) &&
            mbedtls_sha256_update(&sha, bytes + offset, OTA_RELEASE_SECTOR_BYTES) == 0;
    }
    ok = ok && mbedtls_sha256_finish(&sha, digest) == 0 && authorized(context);
    mbedtls_sha256_free(&sha);
    return ok;
}

void ota_slot_discard(ota_slot_image_t *staged)
{
    free(staged->bytes);
    *staged = (ota_slot_image_t){0};
}

ota_stream_result_t ota_slot_stage(size_t size, void *context,
                                  bool (*authorized)(void *context),
                                  int (*read)(void *context, uint8_t *data, size_t capacity),
                                  ota_slot_image_t *staged)
{
    if (staged == NULL) return OTA_STREAM_INVALID_INPUT;
    *staged = (ota_slot_image_t){0};
    if (!authorized || !read || !ota_release_size_valid(size)) return OTA_STREAM_INVALID_INPUT;
    if (!authorized(context)) return OTA_STREAM_UNAUTHORIZED;

    uint8_t prefix[OTA_RELEASE_PREFIX_BYTES];
    for (size_t offset = 0; offset < sizeof(prefix);) {
        if (!authorized(context)) return OTA_STREAM_UNAUTHORIZED;
        const size_t remaining = sizeof(prefix) - offset;
        const int count = read(context, prefix + offset, remaining);
        if (count <= 0 || (size_t)count > remaining) return OTA_STREAM_READ;
        offset += (size_t)count;
    }
    ota_release_plan_t plan;
    if (ota_release_plan(prefix, sizeof(prefix), size, &plan) != OTA_RELEASE_OK) return OTA_STREAM_PREFLIGHT;
#ifdef ESP_PLATFORM
    uint8_t *bytes = heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#else
    uint8_t *bytes = malloc(size);
#endif
    if (bytes == NULL) return OTA_STREAM_NO_MEMORY;
    memcpy(bytes, prefix, sizeof(prefix));

    ota_stream_result_t result;
    for (size_t offset = sizeof(prefix); offset < size;) {
        result = OTA_STREAM_UNAUTHORIZED;
        if (!authorized(context)) goto failed;
        const size_t remaining = size - offset;
        const size_t capacity = remaining < OTA_RELEASE_SECTOR_BYTES ? remaining : OTA_RELEASE_SECTOR_BYTES;
        const int count = read(context, bytes + offset, capacity);
        result = OTA_STREAM_READ;
        if (count <= 0 || (size_t)count > capacity) goto failed;
        offset += (size_t)count;
    }
    const size_t payload_size = size - OTA_RELEASE_SECTOR_BYTES;
    const uint8_t *signature = bytes + payload_size;
    result = OTA_STREAM_TRAILER;
    if (!ota_stream_signature_sector(signature)) goto failed;
    uint8_t payload_digest[32], whole_digest[32];
    result = OTA_STREAM_VERIFY;
    if (!memory_digest(bytes, payload_size, context, authorized, payload_digest) ||
        esp_secure_boot_verify_sbv2_signature_block((const ets_secure_boot_signature_t *)signature,
            payload_digest, NULL) != ESP_OK ||
        !memory_digest(bytes, size, context, authorized, whole_digest)) goto failed;

    ota_release_plan_t current;
    result = OTA_STREAM_SLOT_CHANGED;
    if (ota_release_plan(prefix, sizeof(prefix), size, &current) != OTA_RELEASE_OK ||
        current.partition != plan.partition || current.release != plan.release) goto failed;
    result = OTA_STREAM_UNAUTHORIZED;
    if (!authorized(context)) goto failed;
    *staged = (ota_slot_image_t){.bytes = bytes, .size = size,
        .address = plan.partition->address, .release = plan.release};
    memcpy(staged->sha256, whole_digest, sizeof(staged->sha256));
    return OTA_STREAM_OK;

failed:
    free(bytes);
    return result;
}

esp_err_t ota_slot_activate(const ota_slot_image_t *staged, void *context,
                            bool (*authorized)(void *context))
{
    if (staged == NULL || staged->bytes == NULL || authorized == NULL ||
        !ota_release_size_valid(staged->size) || !staged->release) return ESP_ERR_INVALID_ARG;
    if (!authorized(context)) return ESP_ERR_INVALID_STATE;

    ota_release_plan_t plan;
    if (ota_release_plan(staged->bytes, OTA_RELEASE_PREFIX_BYTES, staged->size, &plan) != OTA_RELEASE_OK ||
        plan.partition->address != staged->address || plan.release != staged->release) return ESP_ERR_INVALID_STATE;
    uint8_t digest[sizeof(staged->sha256)];
    if (!memory_digest(staged->bytes, staged->size, context, authorized, digest)) return ESP_ERR_INVALID_STATE;
    if (memcmp(digest, staged->sha256, sizeof(digest)) != 0) return ESP_ERR_OTA_VALIDATE_FAILED;

    /* This is the first operation that can invalidate the old fallback. The
     * current boot selection remains intact until all flash checks pass. */
    ota_slot_t slot = {.input = context, .authorized = authorized, .bytes = staged->bytes, .size = staged->size};
    const ota_stream_io_t io = {
        .context = &slot, .authorized = slot_authorized, .read = slot_read,
        .begin = slot_begin, .write = slot_write, .verify = slot_verify, .abort = slot_abort,
    };
    ota_release_plan_t written;
    const ota_stream_result_t result = ota_stream_stage(&io, staged->size, &written);
    if (!authorized(context) || result == OTA_STREAM_SLOT_CHANGED) return ESP_ERR_INVALID_STATE;
    if (result != OTA_STREAM_OK || memcmp(slot.sha256, staged->sha256, sizeof(slot.sha256)) != 0) {
        return ESP_ERR_OTA_VALIDATE_FAILED;
    }
    if (written.partition != plan.partition || written.release != plan.release) return ESP_ERR_INVALID_STATE;
    return esp_ota_set_boot_partition(written.partition);
}
