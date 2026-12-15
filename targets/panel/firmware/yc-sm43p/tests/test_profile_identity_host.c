#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "nvs_flash.h"

enum { ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS };
typedef struct { size_t size; bool readonly; } esp_partition_t;
static esp_partition_t partition = {0x4000, true};
static bool missing_partition, missing_key, embedded_nul;
static uint8_t version = 1;
static unsigned opens, closes;
static const char *fixture_origin = "https://192.0.2.44";
static const char *fixture_code = "314159";

static const esp_partition_t *esp_partition_find_first(int type, int subtype, const char *label)
{
    assert(type == ESP_PARTITION_TYPE_DATA && subtype == ESP_PARTITION_SUBTYPE_DATA_NVS);
    assert(strcmp(label, "panel_id") == 0);
    return missing_partition ? NULL : &partition;
}
esp_err_t nvs_flash_init_partition(const char *label)
{
    assert(strcmp(label, "panel_id") == 0);
    return ESP_OK;
}
esp_err_t nvs_open_from_partition(const char *label, const char *ns, int mode, nvs_handle_t *out)
{
    assert(strcmp(label, "panel_id") == 0 && strcmp(ns, "advatek_id") == 0 && mode == NVS_READONLY);
    *out = 9;
    ++opens;
    return ESP_OK;
}
static esp_err_t nvs_get_u8(nvs_handle_t handle, const char *name, uint8_t *out)
{
    assert(handle == 9 && strcmp(name, "version") == 0);
    *out = version;
    return ESP_OK;
}
static esp_err_t nvs_get_str(nvs_handle_t handle, const char *name, char *out, size_t *size)
{
    assert(handle == 9);
    const char *value;
    if (strcmp(name, "cert") == 0) value = "-----BEGIN CERTIFICATE-----\nfixture";
    else if (strcmp(name, "key") == 0) {
        if (missing_key) return ESP_ERR_NVS_NOT_FOUND;
        value = "-----BEGIN PRIVATE KEY-----\nfixture";
    } else if (strcmp(name, "origin") == 0) value = fixture_origin;
    else {
        assert(strcmp(name, "code") == 0);
        value = fixture_code;
    }
    const size_t length = strlen(value) + 1;
    if (length > *size) return ESP_ERR_INVALID_ARG;
    memcpy(out, value, length);
    if (embedded_nul && strcmp(name, "key") == 0) out[29] = '\0';
    *size = length;
    return ESP_OK;
}
void nvs_close(nvs_handle_t handle) { assert(handle == 9); ++closes; }
static void mbedtls_platform_zeroize(void *buffer, size_t length) { memset(buffer, 0, length); }

#define ADVATEK_PROVISIONED_IDENTITY 1
#include "../main/profile_identity.c"

int main(void)
{
    assert(profile_identity_get() == NULL);
    missing_partition = true;
    assert(profile_identity_start() == ESP_ERR_NOT_FOUND && opens == 0);
    missing_partition = false;
    partition.readonly = false;
    assert(profile_identity_start() == ESP_ERR_INVALID_STATE && opens == 0);
    partition.readonly = true;
    version = 2;
    assert(profile_identity_start() == ESP_ERR_INVALID_VERSION && closes == 1);
    version = 1;
    missing_key = true;
    assert(profile_identity_start() == ESP_ERR_NVS_NOT_FOUND);
    missing_key = false;
    embedded_nul = true;
    assert(profile_identity_start() == ESP_ERR_INVALID_ARG && key[0] == '\0');
    embedded_nul = false;
    fixture_origin = "https://192.0.02.44";
    assert(profile_identity_start() == ESP_ERR_INVALID_ARG && key[0] == '\0');
    fixture_origin = "https://192.0.2.44";
    fixture_code = "31415x";
    assert(profile_identity_start() == ESP_ERR_INVALID_ARG && code[0] == '\0');
    fixture_code = "314159";
    assert(profile_identity_get() == NULL && opens == closes);
    assert(profile_identity_start() == ESP_OK && opens == 6 && closes == opens);
    const profile_identity_t *result = profile_identity_get();
    assert(strcmp(result->code, fixture_code) == 0 && strcmp(result->origin, fixture_origin) == 0);
    assert(profile_identity_start() == ESP_OK && opens == 6);
    puts("Provisioned identity fixtures passed: read-only load, bounded validation and fail-closed startup.");
}
