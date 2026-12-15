#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../main/panel_network_store.h"

typedef unsigned nvs_handle_t;
enum { NVS_READONLY, NVS_READWRITE };
static unsigned opened_read, opened_write, set_calls, commits, closed;
static bool absent = true, fail_open_write, fail_set, fail_commit, wrong_readback;
static uint8_t storage[24];
static size_t stored_length = sizeof(storage);

static esp_err_t nvs_open(const char *name, unsigned mode, nvs_handle_t *handle)
{
    assert(strcmp(name, "advatek_net") == 0);
    if (mode == NVS_READONLY) {
        ++opened_read;
        if (absent) return ESP_ERR_NVS_NOT_FOUND;
    } else {
        ++opened_write;
        if (fail_open_write) return ESP_FAIL;
    }
    *handle = mode + 1;
    return ESP_OK;
}

static esp_err_t nvs_get_blob(nvs_handle_t handle, const char *key, void *out, size_t *length)
{
    assert(handle == NVS_READONLY + 1 && strcmp(key, "confirmed") == 0 && *length >= stored_length);
    memcpy(out, storage, stored_length);
    *length = stored_length;
    return ESP_OK;
}

static esp_err_t nvs_set_blob(nvs_handle_t handle, const char *key, const void *data, size_t length)
{
    assert(handle == NVS_READWRITE + 1 && strcmp(key, "confirmed") == 0 && length == sizeof(storage));
    ++set_calls;
    memcpy(storage, data, length);
    stored_length = length;
    absent = false;
    return fail_set ? ESP_FAIL : ESP_OK;
}

static esp_err_t nvs_commit(nvs_handle_t handle)
{
    assert(handle == NVS_READWRITE + 1);
    ++commits;
    if (wrong_readback) storage[5] = 1;
    return fail_commit ? ESP_FAIL : ESP_OK;
}

static void nvs_close(nvs_handle_t handle)
{
    assert(handle == NVS_READONLY + 1 || handle == NVS_READWRITE + 1);
    ++closed;
}

#define CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE 1
static bool boot_accepted = true;
bool ota_boot_profile_write_allowed(void) { return boot_accepted; }
#include "../main/panel_network_store.c"

int main(void)
{
    const panel_network_settings_t automatic = {.automatic = true};
    const panel_network_settings_t fixed = {
        .address = 0xc000020a, .mask = 0xffffff00, .gateway = 0xc0000201, .dns = 0xc0000201,
    };
    panel_network_settings_t saved = fixed;
    assert(panel_network_load(&saved) == ESP_OK && saved.automatic && !saved.address);
    assert(opened_read == 1 && !opened_write && !set_calls);
    assert(panel_network_store(&fixed, &automatic) == PANEL_NETWORK_SAVE_UNKNOWN);
    assert(!opened_write && !set_calls);
    const panel_network_settings_t invalid = {.address = 0xc0000200, .mask = 0xffffff00};
    assert(panel_network_store(&automatic, &invalid) == PANEL_NETWORK_SAVE_REFUSED);
    boot_accepted = false;
    assert(panel_network_store(&automatic, &fixed) == PANEL_NETWORK_SAVE_REFUSED);
    boot_accepted = true;
    assert(!opened_write && !set_calls);
    fail_open_write = true;
    assert(panel_network_store(&automatic, &fixed) == PANEL_NETWORK_SAVE_REFUSED && !set_calls);
    fail_open_write = false;
    assert(panel_network_store(&automatic, &fixed) == PANEL_NETWORK_SAVED);
    assert(set_calls == 1 && commits == 1);
    const uint8_t expected[] = {'N','E','T',2,1,0,0,0,192,0,2,10,255,255,255,0,192,0,2,1,192,0,2,1};
    assert(memcmp(storage, expected, sizeof(expected)) == 0);
    assert(panel_network_load(&saved) == ESP_OK && equal_settings(&saved, &fixed));
    storage[3] = 1; /* Old records remain readable without certificate coupling. */
    assert(panel_network_load(&saved) == ESP_OK && equal_settings(&saved, &fixed));
    boot_accepted = false;
    const unsigned reads_before_trial = opened_read;
    assert(panel_network_store(&fixed, &automatic) == PANEL_NETWORK_SAVE_REFUSED);
    assert(storage[3] == 1 && set_calls == 1 && opened_read == reads_before_trial);
    boot_accepted = true;
    assert(panel_network_store(&fixed, &fixed) == PANEL_NETWORK_SAVED && set_calls == 1);
    --stored_length;
    assert(panel_network_load(&saved) != ESP_OK && equal_settings(&saved, &fixed));
    assert(panel_network_store(&fixed, &automatic) == PANEL_NETWORK_SAVE_UNKNOWN && set_calls == 1);
    ++stored_length;
    storage[3] = 3;
    assert(panel_network_load(&saved) != ESP_OK);
    storage[3] = 1;
    fail_set = true;
    assert(panel_network_store(&fixed, &automatic) == PANEL_NETWORK_SAVE_UNKNOWN && commits == 1);
    fail_set = false;
    fail_commit = true;
    assert(panel_network_store(&automatic, &fixed) == PANEL_NETWORK_SAVE_UNKNOWN && commits == 2);
    fail_commit = false;
    wrong_readback = true;
    const unsigned before = opened_read;
    assert(panel_network_store(&fixed, &automatic) == PANEL_NETWORK_SAVE_UNKNOWN && commits == 3);
    assert(opened_read == before + 2);
    assert(closed > 0);
    puts("Ethernet NET v1 reads, NET v2 writes, trial-boot refusal, readback and uncertain-write closure passed.");
}
