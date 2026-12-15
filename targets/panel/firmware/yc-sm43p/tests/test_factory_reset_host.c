#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "profile-host/nvs_flash.h"

enum { ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS };
typedef struct {bool readonly; uint32_t address, size;} esp_partition_t;
static esp_partition_t partition = {.address = 0xF24000, .size = 0x40000};
static bool missing_partition, accepted = true, after_effect, wrong_count;
static unsigned operations, fail_at, erases;
enum { FIRST_RETAINED = 9, STORE_COUNT = 11 };
static const char *const partitions[STORE_COUNT] = {"panel_cfg", "panel_cfg", "nvs", "nvs", "nvs", "nvs", "panel_cfg", "panel_cfg", "panel_cfg", "nvs", "panel_cfg"};
static const char *const names[STORE_COUNT] = {"advatek_reset", "advatek_profile", "advatek_profile", "advatek_auth", "advatek_net", "advatek_adar", "advatek_logo", "advatek_svc", "advatek_osc", "unrelated", "advatek_sleep"};
static struct {
    bool exists, open;
    int mode;
    unsigned durable, pending;
    unsigned char blob[8], pending_blob[8];
    size_t length, pending_length;
} stores[STORE_COUNT];

static bool failure(void) { return ++operations == fail_at; }
static const esp_partition_t *esp_partition_find_first(int type, int subtype, const char *label)
{
    assert(type == ESP_PARTITION_TYPE_DATA && subtype == ESP_PARTITION_SUBTYPE_DATA_NVS && !strcmp(label, "panel_cfg"));
    return missing_partition ? NULL : &partition;
}
esp_err_t nvs_flash_init(void) { return failure() ? ESP_FAIL : ESP_OK; }
esp_err_t nvs_flash_init_partition(const char *label)
{ assert(!strcmp(label, "panel_cfg")); return failure() ? ESP_FAIL : ESP_OK; }
esp_err_t nvs_open_from_partition(const char *label, const char *name, int mode, nvs_handle_t *handle)
{
    if (failure()) return ESP_FAIL;
    for (unsigned i = 0; i < STORE_COUNT; ++i) if (!strcmp(label, partitions[i]) && !strcmp(name, names[i])) {
        if (!stores[i].exists && mode == NVS_READONLY) return ESP_ERR_NVS_NOT_FOUND;
        assert(!stores[i].open);
        stores[i].exists = stores[i].open = true;
        stores[i].mode = mode;
        *handle = i + 1;
        return ESP_OK;
    }
    assert(!"Unexpected namespace or partition");
    return ESP_FAIL;
}
void nvs_close(nvs_handle_t handle)
{ assert(handle > 0 && handle <= STORE_COUNT && stores[handle-1].open); stores[handle-1].open = false; }
esp_err_t nvs_get_blob(nvs_handle_t handle, const char *key, void *out, size_t *size)
{
    assert(handle == 1 && stores[0].open && !strcmp(key, "pending"));
    if (failure()) return ESP_FAIL;
    if (!stores[0].length) return ESP_ERR_NVS_NOT_FOUND;
    if (*size < stores[0].length) return ESP_ERR_INVALID_STATE;
    memcpy(out, stores[0].blob, stores[0].length); *size = stores[0].length;
    return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t handle, const char *key, const void *data, size_t size)
{
    assert(handle == 1 && stores[0].open && stores[0].mode == NVS_READWRITE && !strcmp(key, "pending") && size == 4);
    const bool fail = failure();
    if (fail && !after_effect) return ESP_FAIL;
    memcpy(stores[0].pending_blob, data, size); stores[0].pending_length = size;
    if (fail) {memcpy(stores[0].blob, data, size); stores[0].length = size;}
    return fail ? ESP_FAIL : ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t handle)
{
    const unsigned i = handle - 1;
    assert(i < FIRST_RETAINED && stores[i].open && stores[i].mode == NVS_READWRITE);
    const bool fail = failure();
    if (fail && !after_effect) return ESP_FAIL;
    stores[i].durable = stores[i].pending;
    stores[i].length = stores[i].pending_length;
    memcpy(stores[i].blob, stores[i].pending_blob, sizeof(stores[i].blob));
    return fail ? ESP_FAIL : ESP_OK;
}
esp_err_t nvs_erase_all(nvs_handle_t handle)
{
    const unsigned i = handle - 1;
    assert(i >= 1 && i < FIRST_RETAINED && stores[i].open && stores[i].mode == NVS_READWRITE);
    const bool fail = failure();
    if (fail && !after_effect) return ESP_FAIL;
    ++erases; stores[i].pending = 0;
    if (fail) stores[i].durable = 0;
    return fail ? ESP_FAIL : ESP_OK;
}
esp_err_t nvs_get_used_entry_count(nvs_handle_t handle, size_t *count)
{
    assert(handle >= 2 && handle <= FIRST_RETAINED && stores[handle-1].open);
    if (failure()) return ESP_FAIL;
    *count = wrong_count ? 1 : stores[handle-1].durable;
    return ESP_OK;
}
esp_err_t nvs_erase_key(nvs_handle_t handle, const char *key)
{
    assert(handle == 1 && stores[0].open && stores[0].mode == NVS_READWRITE && !strcmp(key, "pending"));
    const bool fail = failure();
    if (fail && !after_effect) return ESP_FAIL;
    stores[0].pending_length = 0;
    if (fail) stores[0].length = 0;
    return fail ? ESP_FAIL : ESP_OK;
}
bool ota_boot_profile_write_allowed(void) { return accepted; }
#define CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE 1
#include "../main/panel_factory_reset.c"

static void fresh(void)
{
    memset(stores, 0, sizeof(stores));
    for (unsigned i = 1; i < STORE_COUNT; ++i) {stores[i].exists = true; stores[i].durable = stores[i].pending = 3;}
    operations = fail_at = erases = 0;
    missing_partition = after_effect = wrong_count = partition.readonly = false;
    partition.address = 0xF24000; partition.size = 0x40000; accepted = true;
}
static void reboot(void)
{
    for (unsigned i = 0; i < STORE_COUNT; ++i) {
        assert(!stores[i].open);
        stores[i].pending = stores[i].durable;
        stores[i].pending_length = stores[i].length;
        memcpy(stores[i].pending_blob, stores[i].blob, sizeof(stores[i].blob));
    }
    operations = fail_at = 0;
}
static void preserved(void)
{
    for (unsigned i = FIRST_RETAINED; i < STORE_COUNT; ++i) assert(stores[i].durable == 3);
    for (unsigned i = 0; i < STORE_COUNT; ++i) assert(!stores[i].open);
}
static void cleared(void)
{
    assert(!stores[0].length);
    for (unsigned i = 1; i < FIRST_RETAINED; ++i) assert(!stores[i].durable);
    preserved();
}
int main(void)
{
    fresh(); assert(panel_factory_reset_resume() == ESP_OK && !erases);
    operations = 0;
    assert(panel_factory_reset_request() == ESP_OK && !erases);
    const unsigned request_steps = operations;
    assert(panel_factory_reset_request() == ESP_ERR_INVALID_STATE && !erases);
    reboot(); assert(panel_factory_reset_resume() == ESP_OK); cleared();
    const unsigned resume_steps = operations, old_erases = erases;
    assert(panel_factory_reset_resume() == ESP_OK && erases == old_erases);
    unsigned failures = 0;
    for (unsigned effect = 0; effect < 2; ++effect) {
        for (unsigned step = 1; step <= request_steps; ++step) {
            fresh(); fail_at = step; after_effect = effect;
            const esp_err_t result = panel_factory_reset_request();
            assert(result != ESP_OK && !erases);
            for (unsigned i = 1; i < FIRST_RETAINED; ++i) assert(stores[i].durable == 3);
            const bool durable_intent = stores[0].length != 0;
            reboot(); assert(panel_factory_reset_resume() == ESP_OK);
            if (durable_intent) cleared(); else {assert(!erases); preserved();}
            ++failures;
        }
        for (unsigned step = 1; step <= resume_steps; ++step) {
            fresh(); assert(panel_factory_reset_request() == ESP_OK);
            reboot(); fail_at = step; after_effect = effect;
            assert(panel_factory_reset_resume() != ESP_OK);
            preserved(); reboot(); assert(panel_factory_reset_resume() == ESP_OK); cleared();
            ++failures;
        }
    }
    fresh(); accepted = false;
    assert(panel_factory_reset_request() == ESP_ERR_INVALID_STATE && !operations && !erases);
    fresh(); assert(panel_factory_reset_request() == ESP_OK); accepted = false;
    assert(panel_factory_reset_resume() == ESP_ERR_INVALID_STATE && !erases && stores[0].length == 4);
    fresh(); assert(panel_factory_reset_request() == ESP_OK); stores[0].blob[3] = 2;
    assert(panel_factory_reset_resume() == ESP_ERR_INVALID_STATE && !erases); preserved();
    fresh(); assert(panel_factory_reset_request() == ESP_OK); wrong_count = true;
    assert(panel_factory_reset_resume() == ESP_ERR_INVALID_STATE && stores[0].length == 4);
    wrong_count = false; reboot(); assert(panel_factory_reset_resume() == ESP_OK); cleared();
    fresh(); partition.readonly = true;
    assert(panel_factory_reset_resume() == ESP_ERR_INVALID_STATE && !operations && !erases);
    fresh(); partition.address++;
    assert(panel_factory_reset_resume() == ESP_ERR_INVALID_STATE && !operations && !erases);
    fresh(); missing_partition = true;
    assert(panel_factory_reset_resume() == ESP_ERR_INVALID_STATE && !operations && !erases);
    printf("Factory reset journal passed: %u injected failures, reboot recovery, exact namespaces, legacy erasure, retained identity/unrelated stores, trial and malformed-intent refusal.\n", failures);
    return 0;
}
