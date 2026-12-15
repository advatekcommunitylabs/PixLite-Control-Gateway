#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "esp_err.h"

typedef struct {
    uint8_t magic, segment_count, unused[10];
    uint16_t chip_id;
    uint8_t legacy;
    uint16_t min_chip_rev_full, max_chip_rev_full;
    uint8_t reserved[4], hash_appended;
} __attribute__((packed)) esp_image_header_t;
typedef struct { uint32_t load_addr, data_len; } esp_image_segment_header_t;
typedef struct { uint8_t data[256]; } esp_app_desc_t;
typedef struct { unsigned model; uint16_t revision; } esp_chip_info_t;
typedef struct { unsigned type, subtype, address, size; bool readonly; } esp_partition_t;
enum {
    ESP_IMAGE_HEADER_MAGIC = 0xe9, ESP_IMAGE_MAX_SEGMENTS = 16, CHIP_ESP32S3 = 9, ESP_CHIP_ID_ESP32S3 = 9,
    ESP_PARTITION_TYPE_APP = 0, ESP_PARTITION_SUBTYPE_APP_OTA_0 = 0x10, ESP_PARTITION_SUBTYPE_APP_OTA_1 = 0x11,
    ESP_OTA_IMG_PENDING_VERIFY = 1, ESP_OTA_IMG_VALID = 2,
};
#define ESP_APP_DESC_MAGIC_WORD 0xabcd5432U
typedef unsigned esp_ota_img_states_t;

static esp_partition_t first = {0, 0x10, 0x20000, 0x500000, false};
static esp_partition_t second = {0, 0x11, 0x520000, 0x500000, false};
static const esp_partition_t *running = &first, *boot = &first, *next = &second;
static esp_ota_img_states_t running_state = ESP_OTA_IMG_VALID;
static esp_ota_img_states_t recovery_state = ESP_OTA_IMG_VALID;
static esp_err_t recovery_read = ESP_OK;
static uint8_t recovery_descriptor[32];
static esp_err_t state_result = ESP_OK;
static esp_chip_info_t actual_chip = {CHIP_ESP32S3, 2};

static void esp_chip_info(esp_chip_info_t *out) { *out = actual_chip; }
static const esp_partition_t *esp_ota_get_running_partition(void) { return running; }
static const esp_partition_t *esp_ota_get_boot_partition(void) { return boot; }
static esp_err_t esp_ota_get_state_partition(const esp_partition_t *slot, esp_ota_img_states_t *state)
{
    assert(slot == running || slot == next);
    if (state_result == ESP_OK) *state = slot == running ? running_state : recovery_state;
    return state_result;
}
static esp_err_t esp_partition_read(const esp_partition_t *slot, size_t offset, void *out, size_t bytes)
{
    assert(slot == next && offset == 288 && bytes == sizeof(recovery_descriptor));
    if (recovery_read == ESP_OK) memcpy(out, recovery_descriptor, bytes);
    return recovery_read;
}
static const esp_partition_t *esp_ota_get_next_update_partition(const esp_partition_t *slot)
{
    assert(slot == running);
    return next;
}

#define ADVATEK_OTA_RELEASE 1
#ifdef __TINYC__
#define _Static_assert(condition, message) typedef char ota_release_size_check[(condition) ? 1 : -1]
#endif
#include "../main/ota_release.c"

static const size_t signed_size = 12288;
static uint32_t expected_release = 2;

static void check(const uint8_t *prefix, size_t prefix_size, size_t length, ota_release_result_t expected)
{
    ota_release_plan_t plan = {&first, UINT32_MAX};
    assert(ota_release_plan(prefix, prefix_size, length, &plan) == expected);
    if (expected == OTA_RELEASE_OK) assert(plan.partition == next && plan.release == expected_release);
    else assert(plan.partition == NULL && plan.release == 0);
}

int main(int argc, char **argv)
{
    uint8_t prefix[OTA_RELEASE_PREFIX_BYTES] = {0};
    const esp_image_header_t header = {.magic = 0xe9, .segment_count = 1, .chip_id = 9,
        .min_chip_rev_full = 1, .max_chip_rev_full = 3, .hash_appended = 1};
    const esp_image_segment_header_t segment = {.data_len = 288};
    const uint32_t magic = ESP_APP_DESC_MAGIC_WORD;
    ota_release_descriptor_t candidate = advatek_ota_release;
    candidate.release = 2;
    memcpy(prefix, &header, sizeof(header));
    memcpy(prefix + sizeof(header), &segment, sizeof(segment));
    memcpy(prefix + APP_DESCRIPTOR_OFFSET, &magic, sizeof(magic));
    memcpy(prefix + RELEASE_DESCRIPTOR_OFFSET, &candidate, sizeof(candidate));
    check(prefix, sizeof(prefix), signed_size, OTA_RELEASE_OK);

    memcpy(recovery_descriptor, &advatek_ota_release, sizeof(recovery_descriptor));
    assert(ota_release_profile_ceiling() == PROFILE_SCHEMA_VERSION);
    recovery_descriptor[offsetof(ota_release_descriptor_t, profile_max)] = 11;
    assert(ota_release_profile_ceiling() == 11);
    recovery_descriptor[offsetof(ota_release_descriptor_t, profile_min)] = 12;
    assert(ota_release_profile_ceiling() == 0);
    recovery_descriptor[offsetof(ota_release_descriptor_t, profile_min)] = 1;
    recovery_descriptor[0] ^= 1;
    assert(ota_release_profile_ceiling() == 0);
    recovery_descriptor[0] ^= 1;
    recovery_read = ESP_FAIL;
    assert(ota_release_profile_ceiling() == 0);
    recovery_read = ESP_OK;
    recovery_state = ESP_OTA_IMG_PENDING_VERIFY;
    assert(ota_release_profile_ceiling() == 0);
    recovery_state = ESP_OTA_IMG_VALID;
    check(NULL, 0, signed_size, OTA_RELEASE_INVALID_INPUT);
    check(prefix, sizeof(prefix) - 1, signed_size, OTA_RELEASE_INVALID_INPUT);
    check(prefix, sizeof(prefix), signed_size - 1, OTA_RELEASE_SIZE);
    check(prefix, sizeof(prefix), 0x501000, OTA_RELEASE_SIZE);
    actual_chip.revision = 0;
    check(prefix, sizeof(prefix), signed_size, OTA_RELEASE_CHIP);
    actual_chip.revision = 4;
    check(prefix, sizeof(prefix), signed_size, OTA_RELEASE_CHIP);
    actual_chip.revision = 2;
    prefix[23] = 0;
    check(prefix, sizeof(prefix), signed_size, OTA_RELEASE_IMAGE);
    prefix[23] = 1;
    prefix[28] = 0;
    check(prefix, sizeof(prefix), signed_size, OTA_RELEASE_IMAGE);
    prefix[28] = 32;
    prefix[RELEASE_DESCRIPTOR_OFFSET] ^= 1;
    check(prefix, sizeof(prefix), signed_size, OTA_RELEASE_BOARD);
    prefix[RELEASE_DESCRIPTOR_OFFSET] ^= 1;
    check(prefix, sizeof(prefix), signed_size, OTA_RELEASE_OK);
    prefix[RELEASE_DESCRIPTOR_OFFSET + offsetof(ota_release_descriptor_t, format)] = 1;
    prefix[RELEASE_DESCRIPTOR_OFFSET + offsetof(ota_release_descriptor_t, reserved)] = 0;
    check(prefix, sizeof(prefix), signed_size, OTA_RELEASE_BOARD);
    prefix[RELEASE_DESCRIPTOR_OFFSET + offsetof(ota_release_descriptor_t, format)] = 2;
    check(prefix, sizeof(prefix), signed_size, OTA_RELEASE_BOARD);
    prefix[RELEASE_DESCRIPTOR_OFFSET + offsetof(ota_release_descriptor_t, reserved)] = 1;
    check(prefix, sizeof(prefix), signed_size, OTA_RELEASE_BOARD);
    prefix[RELEASE_DESCRIPTOR_OFFSET + offsetof(ota_release_descriptor_t, reserved)] = 2;
    check(prefix, sizeof(prefix), signed_size, OTA_RELEASE_OK);
    prefix[RELEASE_DESCRIPTOR_OFFSET + offsetof(ota_release_descriptor_t, profile_max)] = PROFILE_SCHEMA_VERSION - 1;
    check(prefix, sizeof(prefix), signed_size, OTA_RELEASE_PROFILE);
    prefix[RELEASE_DESCRIPTOR_OFFSET + offsetof(ota_release_descriptor_t, profile_max)] = PROFILE_SCHEMA_VERSION;
    prefix[RELEASE_DESCRIPTOR_OFFSET + offsetof(ota_release_descriptor_t, release)] = 1;
    check(prefix, sizeof(prefix), signed_size, OTA_RELEASE_SEQUENCE);
    prefix[RELEASE_DESCRIPTOR_OFFSET + offsetof(ota_release_descriptor_t, release)] = 2;

    boot = &second;
    check(prefix, sizeof(prefix), signed_size, OTA_RELEASE_BOOT_STATE);
    boot = &first;
    running_state = ESP_OTA_IMG_PENDING_VERIFY;
    check(prefix, sizeof(prefix), signed_size, OTA_RELEASE_BOOT_STATE);
    running_state = ESP_OTA_IMG_VALID;
    state_result = ESP_ERR_NOT_FOUND;
    check(prefix, sizeof(prefix), signed_size, OTA_RELEASE_BOOT_STATE);
    state_result = ESP_OK;
    next = &first;
    check(prefix, sizeof(prefix), signed_size, OTA_RELEASE_SLOT);
    next = &second;
    second.size -= 4096;
    check(prefix, sizeof(prefix), signed_size, OTA_RELEASE_SLOT);
    second.size += 4096;
    second.readonly = true;
    check(prefix, sizeof(prefix), signed_size, OTA_RELEASE_SLOT);
    second.readonly = false;
    running = boot = &second;
    next = &first;
    check(prefix, sizeof(prefix), signed_size, OTA_RELEASE_OK);

    assert(argc == 1 || argc == 2);
    if (argc == 2) {
        FILE *app = fopen(argv[1], "rb");
        assert(app != NULL && fread(prefix, 1, sizeof(prefix), app) == sizeof(prefix));
        assert(fseek(app, 0, SEEK_END) == 0);
        const long size = ftell(app);
        assert(size > 0 && size % OTA_RELEASE_SECTOR_BYTES == 0);
        fclose(app);
        ota_release_descriptor_t compiled;
        memcpy(&compiled, prefix + RELEASE_DESCRIPTOR_OFFSET, sizeof(compiled));
        expected_release = compiled.release;
        check(prefix, sizeof(prefix), (size_t)size + OTA_RELEASE_SECTOR_BYTES,
            compiled.format != advatek_ota_release.format || compiled.reserved != advatek_ota_release.reserved ? OTA_RELEASE_BOARD :
            compiled.profile_max < PROFILE_SCHEMA_VERSION ? OTA_RELEASE_PROFILE : OTA_RELEASE_OK);
        printf("Compiled release %u checked against the current profile and storage contracts.\n", (unsigned)compiled.release);
    }
    puts("OTA release fixtures passed: compatibility, confirmed running state and exact inactive slot.");
}
