#include "panel_network_store.h"

#include "nvs.h"
#include "ota_boot.h"

enum { RECORD_BYTES = 24 };
static const char store_name[] = "advatek_net";
static const char settings_key[] = "confirmed";

static uint32_t read_ipv4(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] << 24 | (uint32_t)bytes[1] << 16 | (uint32_t)bytes[2] << 8 | bytes[3];
}

static void write_ipv4(uint8_t *bytes, uint32_t address)
{
    for (unsigned i = 0; i < 4; ++i) bytes[i] = (uint8_t)(address >> (24 - i * 8));
}

static bool equal_settings(const panel_network_settings_t *left, const panel_network_settings_t *right)
{
    return left->automatic == right->automatic && left->address == right->address && left->mask == right->mask &&
        left->gateway == right->gateway && left->dns == right->dns;
}

esp_err_t panel_network_load(panel_network_settings_t *settings)
{
    nvs_handle_t store;
    esp_err_t result = nvs_open(store_name, NVS_READONLY, &store);
    uint8_t record[RECORD_BYTES];
    size_t length = sizeof(record);
    if (result == ESP_OK) {
        result = nvs_get_blob(store, settings_key, record, &length);
        nvs_close(store);
    }
    if (result == ESP_ERR_NVS_NOT_FOUND) {
        *settings = (panel_network_settings_t){.automatic = true};
        return ESP_OK;
    }
    if (result != ESP_OK) return result;
    if (length != sizeof(record) || record[0] != 'N' || record[1] != 'E' ||
        record[2] != 'T' || (record[3] != 1 && record[3] != 2) || record[4] > 1 || record[5] || record[6] || record[7]) {
        return ESP_ERR_INVALID_STATE;
    }
    const panel_network_settings_t saved = {
        .automatic = record[4] == 0,
        .address = read_ipv4(record + 8),
        .mask = read_ipv4(record + 12),
        .gateway = read_ipv4(record + 16),
        .dns = read_ipv4(record + 20),
    };
    if (!panel_network_valid(&saved)) return ESP_ERR_INVALID_STATE;
    *settings = saved;
    return ESP_OK;
}

panel_network_save_t panel_network_store(const panel_network_settings_t *expected,
                                         const panel_network_settings_t *settings)
{
#ifdef CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
    /* A pending image must leave the previous app's network record readable. */
    if (!ota_boot_profile_write_allowed()) return PANEL_NETWORK_SAVE_REFUSED;
#endif
    panel_network_settings_t saved;
    if (panel_network_load(&saved) != ESP_OK || !equal_settings(&saved, expected)) {
        return PANEL_NETWORK_SAVE_UNKNOWN;
    }
    if (!panel_network_valid(settings)) return PANEL_NETWORK_SAVE_REFUSED;
    if (equal_settings(&saved, settings)) return PANEL_NETWORK_SAVED;
    uint8_t record[RECORD_BYTES] = {'N', 'E', 'T', 2, settings->automatic ? 0 : 1};
    write_ipv4(record + 8, settings->address);
    write_ipv4(record + 12, settings->mask);
    write_ipv4(record + 16, settings->gateway);
    write_ipv4(record + 20, settings->dns);

    nvs_handle_t store;
    if (nvs_open(store_name, NVS_READWRITE, &store) != ESP_OK) return PANEL_NETWORK_SAVE_REFUSED;
    esp_err_t result = nvs_set_blob(store, settings_key, record, sizeof(record));
    if (result == ESP_OK) result = nvs_commit(store);
    nvs_close(store);
    if (result != ESP_OK) return PANEL_NETWORK_SAVE_UNKNOWN;
    return panel_network_load(&saved) == ESP_OK && equal_settings(&saved, settings)
        ? PANEL_NETWORK_SAVED : PANEL_NETWORK_SAVE_UNKNOWN;
}
