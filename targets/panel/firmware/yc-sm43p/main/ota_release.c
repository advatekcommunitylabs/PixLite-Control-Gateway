#include "ota_release.h"

#include <stdbool.h>
#include <string.h>

#include "esp_app_desc.h"
#include "esp_app_format.h"
#include "esp_chip_info.h"
#include "esp_ota_ops.h"
#include "panel_profile.h"

/* ESP-IDF places this immediately after esp_app_desc_t in the app image. */
typedef struct {
    char board[24];
    uint32_t release;
    uint8_t format;
    uint8_t profile_min;
    uint8_t profile_max;
    uint8_t reserved;
} ota_release_descriptor_t;

enum {
    APP_DESCRIPTOR_OFFSET = sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t),
    RELEASE_DESCRIPTOR_OFFSET = APP_DESCRIPTOR_OFFSET + sizeof(esp_app_desc_t),
    OTA_0_ADDRESS = 0x20000,
};
_Static_assert(sizeof(ota_release_descriptor_t) == 32, "Unexpected OTA descriptor size");
_Static_assert(RELEASE_DESCRIPTOR_OFFSET + sizeof(ota_release_descriptor_t) == OTA_RELEASE_PREFIX_BYTES,
    "Unexpected OTA release prefix size");
_Static_assert(PROFILE_SCHEMA_VERSION <= UINT8_MAX, "Profile schema must fit in the OTA descriptor");

const ota_release_descriptor_t advatek_ota_release __attribute__((section(".rodata_custom_desc"))) = {
    .board = "YC-SM43P/395HSD",
    .release = ADVATEK_OTA_RELEASE,
    .format = 2,
    .profile_min = 1,
    .profile_max = PROFILE_SCHEMA_VERSION,
    .reserved = 2, /* Dedicated profile partition and address-independent NET v2 settings. */
};

static bool valid_slot(const esp_partition_t *slot)
{
    if (slot == NULL || slot->type != ESP_PARTITION_TYPE_APP ||
        slot->size != OTA_RELEASE_SLOT_BYTES || slot->readonly) return false;
    if (slot->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_0) return slot->address == OTA_0_ADDRESS;
    return slot->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_1 && slot->address == OTA_0_ADDRESS + OTA_RELEASE_SLOT_BYTES;
}

unsigned ota_release_profile_ceiling(void)
{
    const esp_partition_t *running = esp_ota_get_running_partition();
    const esp_partition_t *boot = esp_ota_get_boot_partition();
    esp_ota_img_states_t state;
    if (!valid_slot(running) || !valid_slot(boot) || running->address != boot->address ||
        esp_ota_get_state_partition(running, &state) != ESP_OK || state != ESP_OTA_IMG_VALID) return 0;
    const esp_partition_t *recovery = esp_ota_get_next_update_partition(running);
    if (!valid_slot(recovery) || recovery->address == running->address ||
        esp_ota_get_state_partition(recovery, &state) != ESP_OK || state != ESP_OTA_IMG_VALID) return 0;
    ota_release_descriptor_t descriptor;
    if (esp_partition_read(recovery, RELEASE_DESCRIPTOR_OFFSET, &descriptor, sizeof(descriptor)) != ESP_OK ||
        memcmp(descriptor.board, advatek_ota_release.board, sizeof(descriptor.board)) ||
        descriptor.format != advatek_ota_release.format || descriptor.reserved != advatek_ota_release.reserved ||
        !descriptor.profile_min || descriptor.profile_min > descriptor.profile_max) return 0;
    const unsigned ceiling = descriptor.profile_max < PROFILE_SCHEMA_VERSION ? descriptor.profile_max : PROFILE_SCHEMA_VERSION;
    return descriptor.profile_min <= ceiling && advatek_ota_release.profile_min <= ceiling ? ceiling : 0;
}

ota_release_result_t ota_release_plan(const uint8_t *prefix, size_t prefix_size, size_t signed_size,
                                      ota_release_plan_t *plan)
{
    if (plan == NULL) return OTA_RELEASE_INVALID_INPUT;
    *plan = (ota_release_plan_t){0};
    if (prefix == NULL || prefix_size < OTA_RELEASE_PREFIX_BYTES) return OTA_RELEASE_INVALID_INPUT;
    if (!ota_release_size_valid(signed_size)) return OTA_RELEASE_SIZE;

    esp_image_header_t header;
    memcpy(&header, prefix, sizeof(header));
    if (header.magic != ESP_IMAGE_HEADER_MAGIC || header.segment_count < 1 ||
        header.segment_count > ESP_IMAGE_MAX_SEGMENTS || header.hash_appended != 1) return OTA_RELEASE_IMAGE;

    esp_chip_info_t chip;
    esp_chip_info(&chip);
    if (chip.model != CHIP_ESP32S3 || header.chip_id != ESP_CHIP_ID_ESP32S3 ||
        chip.revision < header.min_chip_rev_full || chip.revision > header.max_chip_rev_full) return OTA_RELEASE_CHIP;

    esp_image_segment_header_t segment;
    uint32_t magic;
    memcpy(&segment, prefix + sizeof(header), sizeof(segment));
    memcpy(&magic, prefix + APP_DESCRIPTOR_OFFSET, sizeof(magic));
    if (magic != ESP_APP_DESC_MAGIC_WORD || segment.data_len < sizeof(esp_app_desc_t) + sizeof(ota_release_descriptor_t) ||
        segment.data_len > signed_size - OTA_RELEASE_SECTOR_BYTES - APP_DESCRIPTOR_OFFSET) return OTA_RELEASE_IMAGE;

    ota_release_descriptor_t candidate;
    memcpy(&candidate, prefix + RELEASE_DESCRIPTOR_OFFSET, sizeof(candidate));
    if (memcmp(candidate.board, advatek_ota_release.board, sizeof(candidate.board)) ||
        candidate.format != advatek_ota_release.format || candidate.reserved != advatek_ota_release.reserved) return OTA_RELEASE_BOARD;
    if (candidate.profile_min == 0 || candidate.profile_min > PROFILE_SCHEMA_VERSION ||
        candidate.profile_max < PROFILE_SCHEMA_VERSION) return OTA_RELEASE_PROFILE;
    if (candidate.release <= advatek_ota_release.release) return OTA_RELEASE_SEQUENCE;

    const esp_partition_t *running = esp_ota_get_running_partition();
    const esp_partition_t *boot = esp_ota_get_boot_partition();
    esp_ota_img_states_t state;
    if (!valid_slot(running) || !valid_slot(boot) || running->address != boot->address ||
        esp_ota_get_state_partition(running, &state) != ESP_OK || state != ESP_OTA_IMG_VALID) return OTA_RELEASE_BOOT_STATE;

    const esp_partition_t *inactive = esp_ota_get_next_update_partition(running);
    if (!valid_slot(inactive) || inactive->address == running->address) return OTA_RELEASE_SLOT;
    *plan = (ota_release_plan_t){.partition = inactive, .release = candidate.release};
    return OTA_RELEASE_OK;
}
