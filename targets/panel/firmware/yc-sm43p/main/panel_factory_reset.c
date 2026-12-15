#include "panel_factory_reset.h"

#include <string.h>
#include "esp_partition.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "ota_boot.h"

static const unsigned char intent[] = {'R', 'S', 'T', 1};

static bool writes_allowed(void)
{
#ifdef CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
    return ota_boot_profile_write_allowed();
#else
    return false;
#endif
}

static esp_err_t initialize(void)
{
    const esp_partition_t *partition = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, "panel_cfg");
    if (!partition || partition->readonly || partition->address != 0xF24000 ||
        partition->size != 0x40000) return ESP_ERR_INVALID_STATE;
    esp_err_t result = nvs_flash_init();
    if (result == ESP_OK) result = nvs_flash_init_partition("panel_cfg");
    return result; /* Never erase a partition to recover an initialization error. */
}

static esp_err_t read_intent(void)
{
    nvs_handle_t handle;
    esp_err_t result = nvs_open_from_partition("panel_cfg", "advatek_reset", NVS_READONLY, &handle);
    if (result != ESP_OK) return result;
    unsigned char value[sizeof(intent)];
    size_t size = sizeof(value);
    result = nvs_get_blob(handle, "pending", value, &size);
    nvs_close(handle);
    if (result == ESP_OK && (size != sizeof(intent) || memcmp(value, intent, size)))
        return ESP_ERR_INVALID_STATE;
    return result;
}

esp_err_t panel_factory_reset_request(void)
{
    if (!writes_allowed()) return ESP_ERR_INVALID_STATE;
    esp_err_t result = initialize();
    if (result != ESP_OK) return result;
    result = read_intent();
    if (result != ESP_ERR_NVS_NOT_FOUND) return result == ESP_OK ? ESP_ERR_INVALID_STATE : result;
    nvs_handle_t handle;
    result = nvs_open_from_partition("panel_cfg", "advatek_reset", NVS_READWRITE, &handle);
    if (result != ESP_OK) return result;
    result = nvs_set_blob(handle, "pending", intent, sizeof(intent));
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
    return result == ESP_OK ? read_intent() : result;
}

static esp_err_t clear_namespace(const char *partition, const char *name)
{
    nvs_handle_t handle;
    esp_err_t result = nvs_open_from_partition(partition, name, NVS_READONLY, &handle);
    if (result == ESP_ERR_NVS_NOT_FOUND) return ESP_OK;
    if (result != ESP_OK) return result;
    nvs_close(handle);
    result = nvs_open_from_partition(partition, name, NVS_READWRITE, &handle);
    if (result != ESP_OK) return result;
    result = nvs_erase_all(handle);
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
    if (result != ESP_OK) return result;
    result = nvs_open_from_partition(partition, name, NVS_READONLY, &handle);
    if (result == ESP_ERR_NVS_NOT_FOUND) return ESP_OK;
    if (result != ESP_OK) return result;
    size_t count = 1;
    result = nvs_get_used_entry_count(handle, &count);
    nvs_close(handle);
    return result == ESP_OK && count ? ESP_ERR_INVALID_STATE : result;
}

esp_err_t panel_factory_reset_resume(void)
{
    esp_err_t result = initialize();
    if (result != ESP_OK) return result;
    result = read_intent();
    if (result == ESP_ERR_NVS_NOT_FOUND) return ESP_OK;
    if (result != ESP_OK) return result;
    if (!writes_allowed()) return ESP_ERR_INVALID_STATE;
    /* Exact application-owned namespaces only. Identity, firmware, PHY,
     * filesystem and all unrelated NVS namespaces remain untouched. Clear
     * legacy layouts too, so migration cannot resurrect a commissioned profile. */
    /* Screensaver artwork in advatek_sleep and storage is retained. */
    static const struct {const char *partition, *name;} targets[] = {
        {"panel_cfg", "advatek_profile"}, {"nvs", "advatek_profile"},
        {"nvs", "advatek_auth"}, {"nvs", "advatek_net"}, {"nvs", "advatek_adar"},
        {"panel_cfg", "advatek_logo"},
        {"panel_cfg", "advatek_svc"},
        {"panel_cfg", "advatek_osc"},
    };
    for (size_t i = 0; i < sizeof(targets) / sizeof(targets[0]); ++i) {
        result = clear_namespace(targets[i].partition, targets[i].name);
        if (result != ESP_OK) return result; /* Retain intent, keep services stopped. */
    }
    nvs_handle_t handle;
    result = nvs_open_from_partition("panel_cfg", "advatek_reset", NVS_READWRITE, &handle);
    if (result != ESP_OK) return result;
    result = nvs_erase_key(handle, "pending");
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
    if (result != ESP_OK) return result;
    result = read_intent();
    return result == ESP_ERR_NVS_NOT_FOUND ? ESP_OK : result == ESP_OK ? ESP_ERR_INVALID_STATE : result;
}
