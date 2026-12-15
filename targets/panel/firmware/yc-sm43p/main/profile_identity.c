#include "profile_identity.h"

#include <stddef.h>

#ifdef ADVATEK_PROVISIONED_IDENTITY
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "esp_partition.h"
#include "mbedtls/platform_util.h"
#include "nvs_flash.h"
#include "panel_network.h"

enum { IDENTITY_VERSION = 1 };
static char cert[2048], key[1024], origin[24], code[7];
static const profile_identity_t identity = {cert, key, origin, code};
static const profile_identity_t *active;

static esp_err_t read_text(nvs_handle_t store, const char *name, char *out, size_t capacity)
{
    size_t length = capacity;
    const esp_err_t result = nvs_get_str(store, name, out, &length);
    if (result != ESP_OK) return result;
    return length > 1 && length <= capacity && out[length - 1] == '\0' &&
        memchr(out, '\0', length - 1) == NULL ? ESP_OK : ESP_ERR_INVALID_ARG;
}

static bool valid_origin(const char *value)
{
    uint32_t address;
    return strncmp(value, "https://", 8) == 0 && panel_network_parse_ipv4(value + 8, &address);
}

esp_err_t profile_identity_start(void)
{
    if (active != NULL) return ESP_OK;
    const esp_partition_t *partition = esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
        ESP_PARTITION_SUBTYPE_DATA_NVS, "panel_id");
    if (partition == NULL) return ESP_ERR_NOT_FOUND;
    if (!partition->readonly || partition->size != 0x4000) return ESP_ERR_INVALID_STATE;
    esp_err_t result = nvs_flash_init_partition("panel_id");
    if (result != ESP_OK) return result;
    nvs_handle_t store;
    result = nvs_open_from_partition("panel_id", "advatek_id", NVS_READONLY, &store);
    if (result != ESP_OK) return result;

    uint8_t version;
    result = nvs_get_u8(store, "version", &version);
    if (result == ESP_OK && version != IDENTITY_VERSION) result = ESP_ERR_INVALID_VERSION;
    if (result == ESP_OK) result = read_text(store, "cert", cert, sizeof(cert));
    if (result == ESP_OK) result = read_text(store, "key", key, sizeof(key));
    if (result == ESP_OK) result = read_text(store, "origin", origin, sizeof(origin));
    if (result == ESP_OK) result = read_text(store, "code", code, sizeof(code));
    nvs_close(store);
    if (result == ESP_OK &&
        (!valid_origin(origin) || strspn(code, "0123456789") != 6 ||
         strncmp(cert, "-----BEGIN CERTIFICATE-----\n", 28) != 0 ||
         strncmp(key, "-----BEGIN PRIVATE KEY-----\n", 28) != 0)) result = ESP_ERR_INVALID_ARG;
    if (result == ESP_OK) active = &identity;
    else {
        mbedtls_platform_zeroize(key, sizeof(key));
        mbedtls_platform_zeroize(code, sizeof(code));
    }
    return result;
}

const profile_identity_t *profile_identity_get(void) { return active; }
#else
#include "profile_credentials.h"

static const profile_identity_t identity = {profile_cert, profile_key, profile_origin, profile_code};
esp_err_t profile_identity_start(void) { return ESP_OK; }
const profile_identity_t *profile_identity_get(void) { return &identity; }
#endif
