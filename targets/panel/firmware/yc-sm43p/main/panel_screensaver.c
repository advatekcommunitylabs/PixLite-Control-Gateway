#include "panel_screensaver.h"
#include "ota_boot.h"
#include "esp_heap_caps.h"
#include "esp_partition.h"
#include "esp_rom_crc.h"
#include "esp_spiffs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs.h"
#include <stdio.h>
#include <string.h>

#define SCREENSAVER_SLOT_NONE 2

typedef struct {
    uint32_t revision, crc;
    uint8_t mode, slot, reserved[2];
} artwork_record_t;

static const char *const paths[] = {"/screensaver/advatek0.rgb", "/screensaver/advatek1.rgb"};
static artwork_record_t artwork = {.slot = SCREENSAVER_SLOT_NONE};
static SemaphoreHandle_t lock;
static bool mounted, writable;

static esp_err_t mount_images(bool initialize)
{
    if (mounted) return ESP_OK;
    esp_vfs_spiffs_conf_t config = {
        .base_path = "/screensaver", .partition_label = "storage", .max_files = 1,
        .format_if_mount_failed = false,
    };
    esp_err_t result = esp_vfs_spiffs_register(&config);
    if (initialize && result == ESP_FAIL) {
        const esp_partition_t *partition = esp_partition_find_first(
            ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, "storage");
        if (!partition || partition->readonly || partition->size != 5 * 1024 * 1024) return result;
        uint8_t block[512];
        for (size_t offset = 0; offset < partition->size; offset += sizeof(block)) {
            if (esp_partition_read(partition, offset, block, sizeof(block)) != ESP_OK) return result;
            for (size_t i = 0; i < sizeof(block); ++i) if (block[i] != 0xff) return result;
        }
        config.format_if_mount_failed = true;
        result = esp_vfs_spiffs_register(&config);
    }
    mounted = result == ESP_OK;
    return result;
}

static esp_err_t check_image(const artwork_record_t *record, uint8_t *pixels, const uint8_t *expected)
{
    if (record->slot >= SCREENSAVER_SLOT_NONE || mount_images(false) != ESP_OK) return ESP_ERR_INVALID_STATE;
    FILE *file = fopen(paths[record->slot], "rb");
    if (!file) return ESP_FAIL;
    uint8_t scratch[1024];
    uint32_t crc = 0;
    esp_err_t result = ESP_OK;
    for (size_t offset = 0; offset < SCREENSAVER_BYTES; offset += sizeof(scratch)) {
        uint8_t *block = pixels ? pixels + offset : scratch;
        if (fread(block, 1, sizeof(scratch), file) != sizeof(scratch) ||
            (expected && memcmp(block, expected + offset, sizeof(scratch)))) {
            result = ESP_FAIL;
            break;
        }
        crc = esp_rom_crc32_le(crc, block, sizeof(scratch));
    }
    if (fgetc(file) != EOF || ferror(file) || crc != record->crc) result = ESP_FAIL;
    fclose(file);
    return result;
}

esp_err_t panel_screensaver_start(void)
{
    lock = xSemaphoreCreateMutex();
    if (!lock) return ESP_ERR_NO_MEM;
    nvs_handle_t handle;
    artwork_record_t saved;
    size_t size = sizeof(saved);
    esp_err_t result = nvs_open_from_partition("panel_cfg", "advatek_sleep", NVS_READONLY, &handle);
    if (result == ESP_OK) {
        result = nvs_get_blob(handle, "artwork", &saved, &size);
        nvs_close(handle);
    }
    if (result == ESP_ERR_NVS_NOT_FOUND) result = ESP_OK;
    else if (result == ESP_OK) {
        if (size != sizeof(saved) || !saved.revision || saved.mode > SCREENSAVER_CUSTOM ||
            saved.slot > SCREENSAVER_SLOT_NONE || saved.reserved[0] || saved.reserved[1] ||
            (saved.slot == SCREENSAVER_SLOT_NONE && (saved.crc || saved.mode == SCREENSAVER_CUSTOM)))
            return ESP_ERR_INVALID_STATE;
        artwork = saved;
    }
    writable = result == ESP_OK;
    return result;
}

screensaver_state_t panel_screensaver_state(void)
{
    if (!lock) return (screensaver_state_t){0};
    xSemaphoreTake(lock, portMAX_DELAY);
    const screensaver_state_t state = {artwork.revision, artwork.mode, artwork.slot < SCREENSAVER_SLOT_NONE};
    xSemaphoreGive(lock);
    return state;
}

uint8_t *panel_screensaver_buffer(void)
{
    return heap_caps_malloc(SCREENSAVER_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}

esp_err_t panel_screensaver_read(uint32_t revision, uint8_t *pixels)
{
    if (!lock || !pixels) return ESP_ERR_INVALID_ARG;
    xSemaphoreTake(lock, portMAX_DELAY);
    const esp_err_t result = revision == artwork.revision ? check_image(&artwork, pixels, NULL) : ESP_ERR_INVALID_VERSION;
    xSemaphoreGive(lock);
    return result;
}

esp_err_t panel_screensaver_save(uint32_t revision, uint8_t mode, uint8_t operation, const uint8_t *pixels)
{
    if (!lock || mode > SCREENSAVER_CUSTOM || operation > SCREENSAVER_REMOVE ||
        (operation == SCREENSAVER_UPLOAD && !pixels)) return ESP_ERR_INVALID_ARG;
#ifndef CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
    return ESP_ERR_INVALID_STATE;
#else
    if (!ota_boot_profile_write_allowed()) return ESP_ERR_INVALID_STATE;
    xSemaphoreTake(lock, portMAX_DELAY);
    esp_err_t result = ESP_ERR_INVALID_STATE;
    if (!writable) goto done;
    if (revision != artwork.revision || revision == UINT32_MAX) {result = ESP_ERR_INVALID_VERSION; goto done;}
    artwork_record_t next = artwork;
    if (operation == SCREENSAVER_UPLOAD) {
        result = mount_images(true);
        if (result != ESP_OK) goto done;
        next.slot = artwork.slot == 0 ? 1 : 0;
        next.crc = esp_rom_crc32_le(0, pixels, SCREENSAVER_BYTES);
        FILE *file = fopen(paths[next.slot], "wb");
        if (!file) {result = ESP_FAIL; goto done;}
        const bool written = fwrite(pixels, 1, SCREENSAVER_BYTES, file) == SCREENSAVER_BYTES;
        const int closed = fclose(file);
        if (!written || closed || check_image(&next, NULL, pixels) != ESP_OK) {result = ESP_FAIL; goto done;}
    } else if (operation == SCREENSAVER_REMOVE) {
        next.slot = SCREENSAVER_SLOT_NONE;
        next.crc = 0;
        if (mode == SCREENSAVER_CUSTOM) mode = SCREENSAVER_BLANK;
    } else if (mode == SCREENSAVER_CUSTOM && check_image(&next, NULL, NULL) != ESP_OK) {
        result = ESP_ERR_INVALID_ARG;
        goto done;
    }
    next.mode = mode;
    ++next.revision;
    nvs_handle_t handle;
    result = nvs_open_from_partition("panel_cfg", "advatek_sleep", NVS_READWRITE, &handle);
    if (result == ESP_OK) {
        result = nvs_set_blob(handle, "artwork", &next, sizeof(next));
        if (result == ESP_OK) result = nvs_commit(handle);
        artwork_record_t readback;
        size_t size = sizeof(readback);
        if (result == ESP_OK) result = nvs_get_blob(handle, "artwork", &readback, &size);
        if (result == ESP_OK && (size != sizeof(readback) || memcmp(&next, &readback, size))) result = ESP_FAIL;
        nvs_close(handle);
        if (result != ESP_OK) writable = false;
    }
    if (result == ESP_OK) {
        artwork = next;
        if (operation == SCREENSAVER_REMOVE && mount_images(false) == ESP_OK) {
            remove(paths[0]);
            remove(paths[1]);
        }
    }
done:
    xSemaphoreGive(lock);
    return result;
#endif
}
