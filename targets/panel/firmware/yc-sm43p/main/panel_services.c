#include "panel_services.h"
#include "pixlite_verify.h"
#include "ota_boot.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs.h"
#include <stdatomic.h>
#include <string.h>

static SemaphoreHandle_t state_lock, write_lock;
static panel_services_t current;
static atomic_bool ready, writable, http_mode;

esp_err_t panel_services_start(void)
{
    state_lock = xSemaphoreCreateMutex(); write_lock = xSemaphoreCreateMutex();
    if (!state_lock || !write_lock) return ESP_ERR_NO_MEM;
    nvs_handle_t store;
    esp_err_t result = nvs_open_from_partition("panel_cfg", "advatek_svc", NVS_READONLY, &store);
    uint8_t record[PANEL_SERVICES_RECORD_BYTES]; size_t size = sizeof(record);
    if (result == ESP_OK) {
        result = nvs_get_blob(store, "settings", record, &size);
        nvs_close(store);
    }
    if (result == ESP_ERR_NVS_NOT_FOUND) {panel_services_defaults(&current);result = ESP_OK;}
    else if (result == ESP_OK && !panel_services_decode(record, size, &current)) result = ESP_ERR_INVALID_STATE;
    atomic_store(&http_mode, result == ESP_OK && current.http);
    atomic_store(&ready, result == ESP_OK); atomic_store(&writable, result == ESP_OK);
    return result;
}
bool panel_services_available(void) { return atomic_load(&ready) && atomic_load(&writable); }
bool panel_services_http(void) { return panel_services_available() && atomic_load(&http_mode); }
bool panel_services_read(panel_services_t *settings)
{
    if (!settings || !panel_services_available()) return false;
    xSemaphoreTake(state_lock, portMAX_DELAY); *settings = current; xSemaphoreGive(state_lock);
    return panel_services_available();
}
esp_err_t panel_services_save(const panel_services_t *settings)
{
    if (!panel_services_valid(settings) || (!settings->http && !pixlite_https_supported())) return ESP_ERR_INVALID_ARG;
#ifdef CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
    if (!ota_boot_profile_write_allowed()) return ESP_ERR_INVALID_STATE;
#else
    return ESP_ERR_INVALID_STATE;
#endif
    if (!panel_services_available() || !xSemaphoreTake(write_lock, 0)) return ESP_ERR_INVALID_STATE;
    panel_services_t before;
    esp_err_t result = ESP_ERR_INVALID_STATE;
    if (!panel_services_read(&before) || before.revision == UINT32_MAX || settings->revision != before.revision ||
        !pixlite_settings_reserve()) goto done;
    panel_services_t next = *settings; ++next.revision;
    uint8_t record[PANEL_SERVICES_RECORD_BYTES], readback[PANEL_SERVICES_RECORD_BYTES];
    panel_services_encode(&next, record);
    nvs_handle_t store;
    result = nvs_open_from_partition("panel_cfg", "advatek_svc", NVS_READWRITE, &store);
    const bool opened = result == ESP_OK;
    if (result == ESP_OK) result = nvs_set_blob(store, "settings", record, sizeof(record));
    if (result == ESP_OK) result = nvs_commit(store);
    size_t actual = sizeof(readback);
    if (result == ESP_OK) result = nvs_get_blob(store, "settings", readback, &actual);
    if (result == ESP_OK && (actual != sizeof(record) || memcmp(record, readback, sizeof(record)))) result = ESP_ERR_INVALID_STATE;
    if (opened) nvs_close(store);
    if (result == ESP_OK) {
        xSemaphoreTake(state_lock, portMAX_DELAY); current = next; xSemaphoreGive(state_lock);
        atomic_store(&http_mode, next.http);
    } else atomic_store(&writable, false);
    pixlite_settings_release();
done:
    xSemaphoreGive(write_lock); return result;
}
