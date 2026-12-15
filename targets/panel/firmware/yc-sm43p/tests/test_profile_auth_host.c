#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "esp_err.h"
#include "profile-host/freertos/semphr.h"

typedef int nvs_handle_t;
enum { NVS_READWRITE, MBEDTLS_MD_SHA256 };
static unsigned char persisted[64], pending[64];
static size_t persisted_size, pending_size;
static unsigned char legacy_admin[64];
static size_t legacy_admin_size;
typedef int esp_netif_t;
static esp_netif_t wired;
static unsigned char fixture_mac[6] = {0x02, 0xab, 0xcd, 0xef, 0x12, 0x34};
static bool fixture_mac_available = true;
static esp_netif_t *esp_netif_get_handle_from_ifkey(const char *key)
{ assert(strcmp(key, "ETH_DEF") == 0); return fixture_mac_available ? &wired : NULL; }
static esp_err_t esp_netif_get_mac(esp_netif_t *interface, unsigned char *mac)
{ assert(interface == &wired); memcpy(mac, fixture_mac, 6); return ESP_OK; }
static unsigned char persisted_operator[64], pending_operator[64];
static size_t persisted_operator_size, pending_operator_size;
static uint8_t persisted_retry, pending_retry;
static unsigned retry_writes;
static bool retry_exists, retry_pending, refuse_retry_write;
static bool refuse_commit;
static bool entropy;
static unsigned char entropy_counter;
static int mutex;
static int64_t fixture_now;

SemaphoreHandle_t xSemaphoreCreateMutex(void) { return &mutex; }
void xSemaphoreTake(SemaphoreHandle_t lock, int timeout) { (void)timeout; assert((*lock)++ == 0); }
void xSemaphoreGive(SemaphoreHandle_t lock) { assert((*lock)-- == 1); }
static int64_t esp_timer_get_time(void) { return fixture_now; }

static esp_err_t nvs_open(const char *name, int mode, nvs_handle_t *handle)
{
    assert(strcmp(name, "advatek_auth") == 0 && mode == NVS_READWRITE);
    *handle = 1;
    return ESP_OK;
}

static void nvs_close(nvs_handle_t handle) { assert(handle == 1); }

static esp_err_t nvs_get_blob(nvs_handle_t handle, const char *key, void *value, size_t *length)
{
    const bool is_operator = strcmp(key, "operator") == 0;
    const bool legacy = strcmp(key, "admin") == 0;
    assert(handle == 1 && (is_operator || legacy || strcmp(key, "web") == 0));
    const size_t size = is_operator ? persisted_operator_size : legacy ? legacy_admin_size : persisted_size;
    assert(size <= *length);
    if (!size) return ESP_ERR_NVS_NOT_FOUND;
    memcpy(value, is_operator ? persisted_operator : legacy ? legacy_admin : persisted, size);
    *length = size;
    return ESP_OK;
}

static esp_err_t nvs_set_blob(nvs_handle_t handle, const char *key, const void *value, size_t length)
{
    const bool is_operator = strcmp(key, "operator") == 0;
    assert(handle == 1 && (is_operator || strcmp(key, "web") == 0) && length <= sizeof(pending));
    memcpy(is_operator ? pending_operator : pending, value, length);
    if (is_operator) pending_operator_size = length;
    else pending_size = length;
    return ESP_OK;
}

static esp_err_t nvs_get_u8(nvs_handle_t handle, const char *key, uint8_t *value)
{
    assert(handle == 1 && strcmp(key, "admin_retry") == 0);
    if (!retry_exists) return ESP_ERR_NVS_NOT_FOUND;
    *value = persisted_retry;
    return ESP_OK;
}

static esp_err_t nvs_set_u8(nvs_handle_t handle, const char *key, uint8_t value)
{
    assert(handle == 1 && strcmp(key, "admin_retry") == 0 && value <= 1);
    ++retry_writes;
    if (refuse_retry_write) return ESP_FAIL;
    pending_retry = value;
    retry_pending = true;
    return ESP_OK;
}

static esp_err_t nvs_commit(nvs_handle_t handle)
{
    assert(handle == 1);
    if (!refuse_commit) {
        if (retry_pending) {
            persisted_retry = pending_retry;
            retry_exists = true;
        }
        if (pending_size) {
            memcpy(persisted, pending, pending_size);
            persisted_size = pending_size;
        }
        if (pending_operator_size) {
            memcpy(persisted_operator, pending_operator, pending_operator_size);
            persisted_operator_size = pending_operator_size;
        }
    }
    pending_size = 0;
    pending_operator_size = 0;
    retry_pending = false;
    return refuse_commit ? ESP_FAIL : ESP_OK;
}

static void bootloader_random_enable(void) { assert(!entropy); entropy = true; }
static void bootloader_random_disable(void) { assert(entropy); entropy = false; }
static void esp_fill_random(void *output, size_t length)
{
    assert(entropy);
    memset(output, ++entropy_counter, length);
}

static void mbedtls_platform_zeroize(void *buffer, size_t length) { memset(buffer, 0, length); }

/* Deterministic fixture for exercising persistence and authentication state only. */
static int mbedtls_pkcs5_pbkdf2_hmac_ext(int algorithm, const unsigned char *code, size_t code_length,
                                        const unsigned char *salt, size_t salt_length, unsigned iterations,
                                        size_t length, unsigned char *output)
{
    assert(algorithm == MBEDTLS_MD_SHA256 && salt_length == 16 && iterations == 100000 && length == 32);
    for (size_t i = 0; i < length; ++i) output[i] = code[i % code_length] ^ salt[i % salt_length] ^ 0xa5;
    return 0;
}

#include "../main/profile_identity.c"
#include "../main/profile_auth.c"

static profile_auth_result_t attempt(const char *code)
{
    return profile_auth_attempt((const unsigned char *)code, strlen(code), NULL);
}

static bool accepts(const char *code)
{
    return attempt(code) == PROFILE_AUTH_ACCEPTED;
}

static bool local_accepts(const char *code)
{
    return profile_local_auth_attempt((const unsigned char *)code, strlen(code), NULL) == PROFILE_AUTH_ACCEPTED;
}

static esp_err_t reboot_auth(void)
{
    ready = false;
    fixture_now = 0;
    memset(&current, 0, sizeof(current));
    return profile_auth_start();
}

static profile_auth_result_t unlock(const char *code)
{
    return profile_operator_attempt((const unsigned char *)code, strlen(code), NULL);
}

static esp_err_t configure_operator(bool enabled, unsigned seconds, const char *code)
{
    return profile_operator_configure(profile_auth_generation(), profile_operator_policy().generation,
        enabled, seconds, (const unsigned char *)code, code ? strlen(code) : 0);
}

static esp_err_t guarded_action(void *context)
{
    assert(mutex == 1);
    ++*(unsigned *)context;
    return ESP_OK;
}

static esp_err_t reset_preparation_failure(void *context)
{
    assert(!ready && profile_initial_code() == NULL);
    ++*(unsigned *)context;
    return ESP_FAIL;
}

int main(void)
{
    assert(!accepts("000000") && profile_initial_code() == NULL);
    retry_exists = true;
    persisted_retry = 1;
    fixture_mac_available = false;
    assert(profile_auth_start() == ESP_ERR_INVALID_STATE && !local_accepts("000000"));
    fixture_mac_available = true;
    assert(profile_auth_start() == ESP_OK && strcmp(profile_initial_code(), "02ABCDEF1234") == 0);
    assert(verify_admin((const unsigned char *)"314159", 6) == PROFILE_AUTH_REFUSED);
    assert(accepts("02ABCDEF1234") && accepts("02abcdef1234") && !accepts("000000") && !accepts("02ABCDEF1234\n"));
    assert(local_accepts("000000") && !local_accepts("02ABCDEF1234"));
    assert(!accepts("02:AB:CD:EF:12:34") && !accepts("02ABCDEF1235"));
    fixture_mac[5] = 0x35;
    assert(reboot_auth() == ESP_OK && accepts("02ABCDEF1235") && !accepts("02ABCDEF1234"));
    fixture_mac[5] = 0x34;
    assert(reboot_auth() == ESP_OK);
    for (unsigned i = 0; i < 10; ++i) assert(attempt("999999") == PROFILE_AUTH_REFUSED);
    unsigned session = 5;
    assert(profile_auth_attempt((const unsigned char *)"02ABCDEF1234", 12, &session) == PROFILE_AUTH_ACCEPTED);
    assert(session == profile_auth_generation());
    assert(fixture_now == 0 && persisted_retry == 1 && retry_writes == 0);
    unsigned calls = 0;
    assert(profile_auth_apply(session, guarded_action, &calls) == ESP_OK && calls == 1);
    assert(profile_auth_change(0, "27182818", 8) == ESP_ERR_INVALID_STATE);
    assert(profile_auth_change(session, "000000", 6) == ESP_ERR_INVALID_ARG);
    assert(profile_auth_change(session, "1x2345", 6) == ESP_ERR_INVALID_ARG);
    refuse_commit = true;
    assert(profile_auth_change(session, "27182818", 8) == ESP_FAIL);
    assert(profile_auth_generation() == session && persisted_size == 0);
    refuse_commit = false;
    assert(!accepts("27182818") && accepts("02ABCDEF1234"));
    assert(profile_auth_change(session, "27182818", 8) == ESP_OK);
    assert(session != profile_auth_generation());
    assert(profile_auth_change(session, "123456", 6) == ESP_ERR_INVALID_STATE);
    assert(profile_auth_apply(session, guarded_action, &calls) == ESP_ERR_INVALID_STATE && calls == 1);
    assert(!accepts("000000") && accepts("27182818") && profile_initial_code() == NULL);
    assert(local_accepts("000000") && !local_accepts("27182818"));
    assert(persisted_size == sizeof(auth_record_t));
    for (size_t i = 0; i + 8 <= persisted_size; ++i) assert(memcmp(persisted + i, "27182818", 8));
    assert(reboot_auth() == ESP_OK && accepts("27182818") && !accepts("000000"));
    assert(local_accepts("000000") && !local_accepts("27182818") && !accepts("02ABCDEF1234"));
    for (unsigned i = 0; i < 10; ++i) assert(attempt("000000") == PROFILE_AUTH_REFUSED);
    assert(accepts("27182818") && retry_writes == 0);
    assert(reboot_auth() == ESP_OK && accepts("27182818"));

    assert(!profile_operator_policy().enabled && unlock("246810") == PROFILE_AUTH_UNAVAILABLE);
    assert(configure_operator(true, 31, "246810") == ESP_ERR_INVALID_ARG);
    assert(configure_operator(true, 30, NULL) == ESP_ERR_INVALID_ARG);
    assert(configure_operator(true, 30, "000000") == ESP_ERR_INVALID_ARG);
    assert(configure_operator(true, 30, "27182818") == ESP_ERR_INVALID_ARG);
    assert(configure_operator(true, 30, "246810") == ESP_OK);
    profile_operator_policy_t policy = profile_operator_policy();
    assert(policy.enabled && policy.auto_lock_seconds == 30 && unlock("246810") == PROFILE_AUTH_ACCEPTED);
    assert(profile_operator_configure(profile_auth_generation(), policy.generation - 1, false, 0, NULL, 0) == ESP_ERR_INVALID_STATE);
    assert(profile_auth_change(profile_auth_generation(), "246810", 6) == ESP_ERR_INVALID_ARG);
    assert(attempt("246810") == PROFILE_AUTH_REFUSED && accepts("27182818"));
    for (int i = 0; i < 5; ++i) assert(unlock("27182818") == PROFILE_AUTH_REFUSED);
    assert(unlock("246810") == PROFILE_AUTH_COOLDOWN && accepts("27182818"));
    assert(reboot_auth() == ESP_OK && profile_operator_policy().auto_lock_seconds == 30);
    assert(unlock("246810") == PROFILE_AUTH_ACCEPTED);
    assert(configure_operator(true, 120, NULL) == ESP_OK && unlock("246810") == PROFILE_AUTH_ACCEPTED);
    refuse_commit = true;
    assert(configure_operator(true, 60, "9876") == ESP_FAIL);
    refuse_commit = false;
    assert(profile_operator_policy().auto_lock_seconds == 120 && unlock("246810") == PROFILE_AUTH_ACCEPTED);
    assert(configure_operator(true, 0, "9876") == ESP_OK && unlock("9876") == PROFILE_AUTH_ACCEPTED);
    assert(unlock("246810") == PROFILE_AUTH_REFUSED);
    persisted_operator[0] = 0;
    assert(reboot_auth() == ESP_OK && profile_operator_policy().enabled);
    assert(unlock("9876") == PROFILE_AUTH_UNAVAILABLE && accepts("27182818"));
    assert(configure_operator(false, 0, NULL) == ESP_OK);
    assert(reboot_auth() == ESP_OK && !profile_operator_policy().enabled);

    refuse_retry_write = true;
    assert(attempt("27182817") == PROFILE_AUTH_REFUSED);
    assert(accepts("27182818"));
    refuse_retry_write = false;
    assert(reboot_auth() == ESP_OK);
    assert(attempt("27182817") == PROFILE_AUTH_REFUSED && persisted_retry == 1);
    refuse_commit = true;
    assert(accepts("27182818") && persisted_retry == 1);
    assert(retry_writes == 0);
    refuse_commit = false;
    persisted_retry = 2;
    assert(reboot_auth() == ESP_OK && accepts("27182818"));
    persisted_retry = 0;
    auth_record_t legacy;
    assert(make_record((const unsigned char *)"135790", 6, &legacy) == ESP_OK);
    memcpy(legacy_admin, &legacy, sizeof(legacy));
    legacy_admin_size = sizeof(legacy);
    assert(reboot_auth() == ESP_OK && local_accepts("135790") && !local_accepts("000000") && accepts("27182818"));
    assert(profile_auth_change(profile_auth_generation(), "135790", 6) == ESP_ERR_INVALID_ARG);
    assert(configure_operator(true, 30, "135790") == ESP_ERR_INVALID_ARG);
    /* Legacy shared custom credentials remain accepted on both surfaces until web rotation. */
    persisted_size = 0;
    assert(reboot_auth() == ESP_OK && accepts("135790") && local_accepts("135790") && profile_initial_code() == NULL);
    assert(profile_auth_change(profile_auth_generation(), "27182818", 8) == ESP_OK);
    assert(reboot_auth() == ESP_OK && accepts("27182818") && !accepts("135790") && local_accepts("135790"));
    const unsigned before_reset = profile_auth_generation();
    unsigned reset_calls = 0;
    assert(profile_auth_quiesce(before_reset + 1, reset_preparation_failure, &reset_calls) == ESP_ERR_INVALID_STATE);
    assert(!reset_calls && accepts("27182818"));
    assert(profile_auth_quiesce(before_reset, reset_preparation_failure, &reset_calls) == ESP_FAIL && reset_calls == 1);
    assert(profile_auth_generation() != before_reset && !accepts("27182818") && !local_accepts("135790"));
    assert(profile_auth_apply(before_reset, reset_preparation_failure, &reset_calls) == ESP_ERR_INVALID_STATE && reset_calls == 1);
    assert(reboot_auth() == ESP_OK && accepts("27182818") && local_accepts("135790"));
    legacy_admin[0] = 0;
    assert(reboot_auth() == ESP_ERR_INVALID_VERSION && !local_accepts("000000"));
    legacy_admin[0] = RECORD_VERSION;
    persisted[0] = 0;
    assert(reboot_auth() == ESP_ERR_INVALID_VERSION && !accepts("000000") && !accepts("27182818"));
    puts("Passcode fixtures passed: hardware-MAC web default, separate local default, custom migration and rotation, ignored legacy markers, operator isolation/cooldown and malformed-record refusal.");
}
