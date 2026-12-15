#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../main/adar_control.h"

typedef int nvs_handle_t;
enum { NVS_READONLY, NVS_READWRITE };
static unsigned generation = 7, revision = 15, commits;
static bool present, boot_writable = true, fail_commit;
static uint8_t stored[44];
static esp_err_t nvs_open(const char *name, int mode, nvs_handle_t *handle)
{ assert(!strcmp(name, "advatek_adar")); *handle = 1; return mode == NVS_READONLY && !present ? ESP_ERR_NVS_NOT_FOUND : ESP_OK; }
static void nvs_close(nvs_handle_t handle) { assert(handle == 1); }
static esp_err_t nvs_get_blob(nvs_handle_t handle, const char *key, void *bytes, size_t *length)
{ assert(handle == 1 && !strcmp(key, "policy") && *length == sizeof(stored)); memcpy(bytes, stored, sizeof(stored)); return ESP_OK; }
static esp_err_t nvs_set_blob(nvs_handle_t handle, const char *key, const void *bytes, size_t length)
{ assert(handle == 1 && !strcmp(key, "policy") && length == sizeof(stored)); memcpy(stored, bytes, length); return ESP_OK; }
static esp_err_t nvs_commit(nvs_handle_t handle)
{ assert(handle == 1); ++commits; if (fail_commit) return ESP_FAIL; present = true; return ESP_OK; }
bool ota_boot_profile_write_allowed(void) { return boot_writable; }
unsigned profile_auth_generation(void) { return generation; }
uint32_t panel_profile_revision(void) { return revision; }
esp_err_t profile_auth_apply(unsigned expected, esp_err_t (*action)(void *), void *context)
{ return expected == generation ? action(context) : ESP_ERR_INVALID_STATE; }

#define CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE 1
#include "../main/adar_control.c"
#include "../main/adar_policy_store.c"

int main(void)
{
    assert(adar_control_start(true) == ESP_OK);
    adar_policy_t current, changed = {.enabled = true, .name = "Lobby panel"};
    assert(adar_policy_read(&current) && current.enabled && current.epoch == 1 && !commits);
    assert(!strcmp(current.name, "Advatek Touch Panel"));
    panel_network_settings_t settings = {.address = 0xc0000237, .mask = 0xffffff00};
    uint32_t ticket, other;
    assert(adar_control_offer(&settings, generation, revision, 100, &ticket));
    assert(adar_control_finish(ticket, 2) && adar_control_release(ticket));
    assert(adar_policy_update(generation + 1, 1, &changed) != ESP_OK && !commits);
    assert(adar_policy_update(generation, 2, &changed) != ESP_OK && !commits);
    assert(adar_policy_update(generation, 1, &changed) == ESP_OK && commits == 1);
    assert(adar_policy_read(&current) && current.enabled && current.epoch == 2 && !strcmp(current.name, "Lobby panel"));
    /* A fresh load uses the durable counter, not a reset runtime counter. */
    adar_policy_t loaded;
    assert(adar_policy_load(&loaded) == ESP_OK && loaded.epoch == 2 && loaded.enabled);
    stored[43] = 1; assert(adar_policy_load(&loaded) != ESP_OK); stored[43] = 0;
    assert(adar_control_offer(&settings, generation, revision, 100, &ticket));
    assert(!adar_control_offer(&settings, generation, revision, 101, &other));
    adar_command_t command;
    assert(adar_control_take(102, &command) && command.ticket == ticket && command.epoch == 2);
    assert(!adar_control_take(103, &command) && adar_control_authorized(ticket));
    ++revision; assert(!adar_control_authorized(ticket)); --revision;
    ++generation; assert(!adar_control_authorized(ticket)); --generation;
    assert(adar_control_authorized(ticket));
    assert(adar_control_finish(ticket, 0));
    uint16_t result;
    assert(adar_control_result(ticket, &result) && result == 0);
    assert(!adar_control_offer(&settings, generation, revision, 104, &other));
    assert(adar_control_release(ticket));
    assert(adar_control_offer(&settings, generation, revision, 105, &ticket));
    assert(!adar_control_take(5105, &command));
    assert(adar_control_result(ticket, &result) && result == 2);
    assert(adar_control_offer(&settings, generation, revision, 5200, &ticket));
    assert(!adar_control_take(5199, &command));
    assert(adar_control_result(ticket, &result) && result == 2);
    boot_writable = false;
    assert(adar_policy_update(generation, 2, &changed) != ESP_OK && commits == 1);
    assert(adar_policy_read(&current) && current.enabled);
    boot_writable = true; changed.enabled = false;
    assert(adar_policy_update(generation, 2, &changed) == ESP_OK && commits == 2);
    assert(adar_policy_read(&current) && !current.enabled && current.epoch == 3);
    assert(adar_policy_load(&loaded) == ESP_OK && !loaded.enabled && loaded.epoch == 3 && !strcmp(loaded.name, "Lobby panel"));
    assert(adar_control_start(true) == ESP_OK);
    assert(adar_policy_read(&current) && !current.enabled && current.epoch == 3 && commits == 2);
    assert(!adar_control_offer(&settings, generation, revision, 6000, &ticket));
    fail_commit = true;
    assert(adar_policy_update(generation, 3, &changed) != ESP_OK && commits == 3);
    assert(!adar_policy_read(&current) && !adar_control_offer(&settings, generation, revision, 6001, &ticket));
    puts("ADAR control passed default-on without storage writes, saved opt-out across restart, persistent policy/counter, admin and pending-boot guards, one owner, stale/revoked commands, expiry and uncertain-store quarantine.");
}
