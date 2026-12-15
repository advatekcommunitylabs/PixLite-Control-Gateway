#include "ota_boot.h"

#include <stddef.h>
#include "esp_log.h"
#include "esp_ota_ops.h"

bool ota_boot_profile_write_allowed(void)
{
    const esp_partition_t *running = esp_ota_get_running_partition();
    esp_ota_img_states_t state;
    return running && esp_ota_get_state_partition(running, &state) == ESP_OK && state == ESP_OTA_IMG_VALID;
}

esp_err_t ota_boot_finish(bool healthy)
{
    const esp_partition_t *running = esp_ota_get_running_partition();
    if (running == NULL) return ESP_ERR_INVALID_STATE;
    esp_ota_img_states_t state;
    const esp_err_t result = esp_ota_get_state_partition(running, &state);
    if (result == ESP_ERR_NOT_FOUND || result == ESP_ERR_NOT_SUPPORTED) return ESP_OK;
    if (result != ESP_OK) return result;

    /* NEW should have been advanced by the rollback-enabled bootloader. */
    if (state == ESP_OTA_IMG_NEW) return ESP_ERR_INVALID_STATE;
    if (state != ESP_OTA_IMG_PENDING_VERIFY) return ESP_OK;
    ESP_LOGI("advatek_ota", "%s trial image in %s", healthy ? "Accepting" : "Rejecting", running->label);
    return healthy ? esp_ota_mark_app_valid_cancel_rollback() : esp_ota_mark_app_invalid_rollback_and_reboot();
}
