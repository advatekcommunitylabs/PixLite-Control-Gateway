#include "adar_policy_store.h"
#include <string.h>
#include "nvs.h"
#include "ota_boot.h"

static bool equal(const adar_policy_t *a, const adar_policy_t *b)
{ return a->enabled == b->enabled && a->epoch == b->epoch && !strcmp(a->name, b->name); }

esp_err_t adar_policy_load(adar_policy_t *policy)
{
    nvs_handle_t store;
    uint8_t record[44]; size_t size = sizeof(record);
    esp_err_t result = nvs_open("advatek_adar", NVS_READONLY, &store);
    if (result == ESP_OK) { result = nvs_get_blob(store, "policy", record, &size); nvs_close(store); }
    if (result == ESP_ERR_NVS_NOT_FOUND) {
        *policy = (adar_policy_t){.enabled = true, .name = "Advatek Touch Panel", .epoch = 1}; return ESP_OK;
    }
    if (result != ESP_OK) return result;
    if (size != sizeof(record) || memcmp(record, "ADR\1", 4) || record[4] > 1 ||
        record[42] || record[43]) return ESP_ERR_INVALID_STATE;
    adar_policy_t saved = {.enabled = record[4] != 0};
    memcpy(saved.name, record + 5, sizeof(saved.name));
    saved.epoch = (uint32_t)record[38] << 24 | (uint32_t)record[39] << 16 | (uint32_t)record[40] << 8 | record[41];
    if (!saved.epoch || !adar_policy_valid(&saved)) return ESP_ERR_INVALID_STATE;
    for (size_t i = strlen(saved.name) + 1; i < sizeof(saved.name); ++i)
        if (saved.name[i]) return ESP_ERR_INVALID_STATE;
    *policy = saved; return ESP_OK;
}

esp_err_t adar_policy_store(const adar_policy_t *expected, const adar_policy_t *policy, bool *uncertain)
{
    *uncertain = false;
#ifdef CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
    if (!ota_boot_profile_write_allowed()) return ESP_ERR_INVALID_STATE;
#endif
    if (!adar_policy_valid(policy)) return ESP_ERR_INVALID_ARG;
    adar_policy_t saved;
    if (adar_policy_load(&saved) != ESP_OK || !equal(&saved, expected)) {
        *uncertain = true; return ESP_ERR_INVALID_STATE;
    }
    if (equal(&saved, policy)) return ESP_OK;
    uint8_t record[44] = {'A', 'D', 'R', 1, policy->enabled ? 1 : 0};
    memcpy(record + 5, policy->name, strlen(policy->name));
    for (unsigned i = 0; i < 4; ++i) record[38 + i] = (uint8_t)(policy->epoch >> (24 - 8 * i));
    nvs_handle_t store;
    esp_err_t result = nvs_open("advatek_adar", NVS_READWRITE, &store);
    if (result != ESP_OK) return result;
    *uncertain = true;
    result = nvs_set_blob(store, "policy", record, sizeof(record));
    if (result == ESP_OK) result = nvs_commit(store);
    nvs_close(store);
    if (result != ESP_OK) return result;
    if (adar_policy_load(&saved) != ESP_OK || !equal(&saved, policy)) return ESP_ERR_INVALID_STATE;
    *uncertain = false; return ESP_OK;
}
