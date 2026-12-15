#include "panel_logo.h"
#include "panel_memory.h"
#include "ota_boot.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs_flash.h"
#include <string.h>

static SemaphoreHandle_t state_lock, write_lock;
static uint8_t *current;
static size_t current_size;
static bool ready, writable;

esp_err_t panel_logo_start(void)
{
    if (ready) return ESP_OK;
    state_lock = xSemaphoreCreateMutex(); write_lock = xSemaphoreCreateMutex();
    current = panel_memory_allocate(PANEL_LOGO_BYTES);
    if (!state_lock || !write_lock || !current) return ESP_ERR_NO_MEM;
    nvs_handle_t store;
    esp_err_t result = nvs_open_from_partition("panel_cfg", "advatek_logo", NVS_READONLY, &store);
    current_size = PANEL_LOGO_BYTES;
    if (result == ESP_OK) {
        result = nvs_get_blob(store, "image", current, &current_size);
        nvs_close(store);
    }
    if (result == ESP_ERR_NVS_NOT_FOUND) {
        memset(current, 0, 16); memcpy(current, "PLG\1", 4); current_size = 16; result = ESP_OK;
    } else if (result == ESP_OK && (!panel_logo_valid(current, current_size) || !panel_logo_record_revision(current)))
        result = ESP_ERR_INVALID_STATE;
    ready = writable = result == ESP_OK;
    return result;
}

esp_err_t panel_logo_version(uint32_t *revision)
{
    if (!state_lock || !revision) return ESP_ERR_INVALID_STATE;
    xSemaphoreTake(state_lock, portMAX_DELAY);
    const esp_err_t result = ready && writable ? ESP_OK : ESP_ERR_INVALID_STATE;
    if (result == ESP_OK) *revision = panel_logo_record_revision(current);
    xSemaphoreGive(state_lock);
    return result;
}

esp_err_t panel_logo_read(uint8_t *record, size_t *size)
{
    if (!state_lock || !record || !size) return ESP_ERR_INVALID_ARG;
    xSemaphoreTake(state_lock, portMAX_DELAY);
    const esp_err_t result = ready && writable && *size >= current_size ? ESP_OK : ESP_ERR_INVALID_STATE;
    if (result == ESP_OK) {memcpy(record, current, current_size); *size = current_size;}
    xSemaphoreGive(state_lock);
    return result;
}

esp_err_t panel_logo_save(const uint8_t *record, size_t size)
{
    if (!panel_logo_valid(record, size) || !write_lock) return ESP_ERR_INVALID_ARG;
#ifdef CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
    if (!ota_boot_profile_write_allowed()) return ESP_ERR_INVALID_STATE;
#else
    return ESP_ERR_INVALID_STATE;
#endif
    xSemaphoreTake(write_lock, portMAX_DELAY);
    uint32_t revision;
    esp_err_t result = panel_logo_version(&revision);
    if (result != ESP_OK) goto done;
    if (revision == UINT32_MAX || panel_logo_record_revision(record) != revision) {
        result = ESP_ERR_INVALID_VERSION; goto done;
    }
    uint8_t *candidate = panel_memory_allocate(size), *readback = panel_memory_allocate(size);
    if (!candidate || !readback) {free(candidate);free(readback);result = ESP_ERR_NO_MEM;goto done;}
    memcpy(candidate, record, size);
    ++revision;
    for (unsigned i = 0; i < 4; ++i) candidate[4+i] = (uint8_t)(revision >> (8*i));
    nvs_handle_t store;
    result = nvs_open_from_partition("panel_cfg", "advatek_logo", NVS_READWRITE, &store);
    const bool opened = result == ESP_OK;
    if (result == ESP_OK) result = nvs_set_blob(store, "image", candidate, size);
    if (result == ESP_OK) result = nvs_commit(store);
    size_t actual = size;
    if (result == ESP_OK) result = nvs_get_blob(store, "image", readback, &actual);
    if (result == ESP_OK && (actual != size || memcmp(candidate, readback, size))) result = ESP_ERR_INVALID_STATE;
    if (opened) nvs_close(store);
    xSemaphoreTake(state_lock, portMAX_DELAY);
    if (result == ESP_OK) {memcpy(current, candidate, size); current_size = size;}
    else writable = false; /* An uncertain write cannot be retried in this boot. */
    xSemaphoreGive(state_lock);
    free(candidate); free(readback);
done:
    xSemaphoreGive(write_lock);
    return result;
}
