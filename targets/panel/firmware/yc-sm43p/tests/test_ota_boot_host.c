#include <assert.h>
#include <stdio.h>
#include "esp_err.h"

typedef struct { const char *label; } esp_partition_t;
typedef enum {
    ESP_OTA_IMG_NEW, ESP_OTA_IMG_PENDING_VERIFY, ESP_OTA_IMG_VALID,
    ESP_OTA_IMG_INVALID, ESP_OTA_IMG_ABORTED, ESP_OTA_IMG_UNDEFINED
} esp_ota_img_states_t;

static const esp_partition_t slot = {.label = "ota_1"};
static const esp_partition_t *running = &slot;
static esp_ota_img_states_t state;
static esp_err_t state_result, decision_result;
static unsigned approvals, rollbacks;

static const esp_partition_t *esp_ota_get_running_partition(void) { return running; }
static esp_err_t esp_ota_get_state_partition(const esp_partition_t *partition, esp_ota_img_states_t *output)
{
    assert(partition == running);
    if (state_result == ESP_OK) *output = state;
    return state_result;
}
static esp_err_t esp_ota_mark_app_valid_cancel_rollback(void) { ++approvals; return decision_result; }
static esp_err_t esp_ota_mark_app_invalid_rollback_and_reboot(void) { ++rollbacks; return decision_result; }
#define ESP_LOGI(...) ((void)0)

#include "../main/ota_boot.c"

int main(void)
{
    running = NULL;
    assert(ota_boot_finish(true) == ESP_ERR_INVALID_STATE);
    assert(!ota_boot_profile_write_allowed());
    running = &slot;
    state_result = ESP_ERR_NOT_FOUND;
    assert(!ota_boot_profile_write_allowed());
    assert(ota_boot_finish(false) == ESP_OK);
    state_result = ESP_ERR_NOT_SUPPORTED;
    assert(!ota_boot_profile_write_allowed());
    assert(ota_boot_finish(true) == ESP_OK);
    state_result = ESP_FAIL;
    assert(!ota_boot_profile_write_allowed());
    assert(ota_boot_finish(true) == ESP_FAIL);
    state_result = ESP_OK;
    for (state = ESP_OTA_IMG_NEW; state <= ESP_OTA_IMG_UNDEFINED; ++state) {
        assert(ota_boot_profile_write_allowed() == (state == ESP_OTA_IMG_VALID));
    }
    state = ESP_OTA_IMG_NEW;
    assert(ota_boot_finish(true) == ESP_ERR_INVALID_STATE);
    for (state = ESP_OTA_IMG_VALID; state <= ESP_OTA_IMG_UNDEFINED; ++state) {
        assert(ota_boot_finish(false) == ESP_OK);
    }
    assert(approvals == 0 && rollbacks == 0);

    state = ESP_OTA_IMG_PENDING_VERIFY;
    assert(ota_boot_finish(true) == ESP_OK && approvals == 1 && rollbacks == 0);
    decision_result = ESP_FAIL;
    assert(ota_boot_finish(false) == ESP_FAIL && approvals == 1 && rollbacks == 1);
    assert(ota_boot_finish(true) == ESP_FAIL && approvals == 2 && rollbacks == 1);
    puts("OTA boot fixtures passed: ordinary boot, mismatch, pending confirmation and rollback failure.");
}
