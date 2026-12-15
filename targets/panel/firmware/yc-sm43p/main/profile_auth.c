#include "profile_auth.h"

#include <limits.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "bootloader_random.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_netif.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "mbedtls/pkcs5.h"
#include "mbedtls/platform_util.h"
#include "nvs.h"
#include "profile_identity.h"

enum { CODE_MIN = 6, CODE_MAX = 8, INITIAL_CODE_LENGTH = 12, ITERATIONS = 100000, RECORD_VERSION = 1,
       ATTEMPT_LIMIT = 5, COOLDOWN_US = 30000000 };

typedef struct {
    uint32_t version;
    unsigned char salt[16];
    unsigned char verifier[32];
} auth_record_t;

typedef struct {
    auth_record_t credential;
    uint32_t enabled;
    uint32_t auto_lock_seconds;
    uint32_t generation;
} operator_record_t;

/* One atomic snapshot keeps policy reads from waiting on PBKDF2 or flash.
 * Ten bits hold the longest supported timeout (900 seconds). */
enum { OPERATOR_TIMEOUT_MASK = 1023, OPERATOR_ENABLED = 1024, OPERATOR_GENERATION_SHIFT = 11 };
static atomic_uint operator_policy = OPERATOR_ENABLED;
static operator_record_t operator_record;
static unsigned operator_failures;
static int64_t operator_blocked_until;
static bool operator_fault;

static nvs_handle_t storage;
static SemaphoreHandle_t auth_lock;
static bool ready;
static bool custom;
static char initial_code[INITIAL_CODE_LENGTH + 1];
static bool local_custom;
static auth_record_t local_current;
static atomic_bool reveal_initial;
static atomic_uint auth_generation;
static auth_record_t current;

static bool valid_timeout(unsigned seconds)
{
    return seconds == 0 || seconds == 30 || seconds == 60 || seconds == 120 || seconds == 300 || seconds == 900;
}

static void publish_operator_policy(unsigned generation)
{
    atomic_store(&operator_policy, (generation << OPERATOR_GENERATION_SHIFT) |
        (operator_fault || operator_record.enabled ? OPERATOR_ENABLED : 0) |
        (operator_fault ? 0 : operator_record.auto_lock_seconds));
}

profile_operator_policy_t profile_operator_policy(void)
{
    const unsigned state = atomic_load(&operator_policy);
    return (profile_operator_policy_t){.generation = state >> OPERATOR_GENERATION_SHIFT,
        .enabled = (state & OPERATOR_ENABLED) != 0, .auto_lock_seconds = state & OPERATOR_TIMEOUT_MASK};
}

static void load_operator(void)
{
    operator_record_t saved = {0};
    size_t length = sizeof(saved);
    const esp_err_t result = nvs_get_blob(storage, "operator", &saved, &length);
    operator_fault = result != ESP_ERR_NVS_NOT_FOUND &&
        (result != ESP_OK || length != sizeof(saved) || saved.credential.version != RECORD_VERSION ||
         saved.enabled > 1 || !valid_timeout(saved.auto_lock_seconds) || (!saved.enabled && saved.auto_lock_seconds) ||
         saved.generation == 0 || saved.generation > (UINT_MAX >> OPERATOR_GENERATION_SHIFT));
    operator_record = result == ESP_OK && !operator_fault ? saved : (operator_record_t){0};
    mbedtls_platform_zeroize(&saved, sizeof(saved));
    operator_failures = 0;
    operator_blocked_until = 0;
    publish_operator_policy(operator_record.generation ? operator_record.generation : 1);
}

/* Startup runs before either authentication entry point is available. */
esp_err_t profile_auth_start(void)
{
    if (ready) return ESP_OK;
    esp_err_t result = profile_identity_start();
    if (result != ESP_OK) return result;
    unsigned char mac[6];
    esp_netif_t *interface = esp_netif_get_handle_from_ifkey("ETH_DEF");
    if (!interface || esp_netif_get_mac(interface, mac) != ESP_OK || (mac[0] & 1) ||
        !(mac[0] | mac[1] | mac[2] | mac[3] | mac[4] | mac[5])) return ESP_ERR_INVALID_STATE;
    snprintf(initial_code, sizeof(initial_code), "%02X%02X%02X%02X%02X%02X",
        mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    if (auth_lock == NULL) auth_lock = xSemaphoreCreateMutex();
    if (auth_lock == NULL) return ESP_ERR_NO_MEM;
    result = nvs_open("advatek_auth", NVS_READWRITE, &storage);
    if (result != ESP_OK) return result;
    load_operator();
    size_t length = sizeof(current);
    result = nvs_get_blob(storage, "admin", &current, &length);
    if (result == ESP_OK && (length != sizeof(current) || current.version != RECORD_VERSION)) {
        result = ESP_ERR_INVALID_VERSION;
    }
    if (result != ESP_OK && result != ESP_ERR_NVS_NOT_FOUND) {
        nvs_close(storage);
        return result;
    }
    custom = result == ESP_OK;
    /* Preserve the legacy shared custom code for local access. New web rotations
       use a separate key, so reboot cannot silently replace the local credential. */
    local_custom = custom;
    local_current = current;
    length = sizeof(current);
    result = nvs_get_blob(storage, "web", &current, &length);
    if (result == ESP_OK && (length != sizeof(current) || current.version != RECORD_VERSION))
        result = ESP_ERR_INVALID_VERSION;
    if (result != ESP_OK && result != ESP_ERR_NVS_NOT_FOUND) {
        nvs_close(storage);
        return result;
    }
    if (result == ESP_OK) custom = true;
    else current = local_current;
    /* Legacy admin_retry markers do not delay administrator access. */
    ready = true;
    atomic_store(&auth_generation, 1);
    atomic_store(&reveal_initial, !custom);
    return ESP_OK;
}

const char *profile_initial_code(void)
{
    return atomic_load(&reveal_initial) ? initial_code : NULL;
}

static bool valid_digits(const unsigned char *code, size_t length, size_t minimum)
{
    if (code == NULL || length < minimum || length > CODE_MAX) return false;
    for (size_t i = 0; i < length; ++i) if (code[i] < '0' || code[i] > '9') return false;
    return true;
}

static bool equal(const unsigned char *left, const unsigned char *right, size_t length)
{
    unsigned char difference = 0;
    for (size_t i = 0; i < length; ++i) difference |= left[i] ^ right[i];
    return difference == 0;
}

static int derive(const unsigned char *code, size_t length, const auth_record_t *record,
                  unsigned char verifier[sizeof(current.verifier)])
{
    return mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA256, code, length,
        record->salt, sizeof(record->salt), ITERATIONS, sizeof(record->verifier), verifier);
}

static profile_auth_result_t verify_record(const unsigned char *code, size_t length, const auth_record_t *record)
{
    unsigned char verifier[sizeof(record->verifier)] = {0};
    const int derived = derive(code, length, record, verifier);
    const bool matched = derived == 0 && equal(verifier, record->verifier, sizeof(verifier));
    mbedtls_platform_zeroize(verifier, sizeof(verifier));
    return derived != 0 ? PROFILE_AUTH_UNAVAILABLE : matched ? PROFILE_AUTH_ACCEPTED : PROFILE_AUTH_REFUSED;
}

static bool initial_matches(const unsigned char *code, size_t length)
{
    if (!code || length != INITIAL_CODE_LENGTH) return false;
    unsigned char difference = 0;
    for (size_t i = 0; i < length; ++i) {
        const unsigned char value = code[i] >= 'a' && code[i] <= 'f' ? code[i] - ('a' - 'A') : code[i];
        difference |= value ^ (unsigned char)initial_code[i];
    }
    return difference == 0;
}

static profile_auth_result_t verify_admin(const unsigned char *code, size_t length)
{
    if (custom) return valid_digits(code, length, CODE_MIN) ? verify_record(code, length, &current) : PROFILE_AUTH_REFUSED;
    return initial_matches(code, length) ? PROFILE_AUTH_ACCEPTED : PROFILE_AUTH_REFUSED;
}

static profile_auth_result_t verify_local(const unsigned char *code, size_t length)
{
    if (!valid_digits(code, length, CODE_MIN)) return PROFILE_AUTH_REFUSED;
    if (local_custom) return verify_record(code, length, &local_current);
    return length == 6 && equal(code, (const unsigned char *)"000000", 6) ? PROFILE_AUTH_ACCEPTED : PROFILE_AUTH_REFUSED;
}

static esp_err_t make_record(const unsigned char *code, size_t length, auth_record_t *record)
{
    record->version = RECORD_VERSION;
    /* This wired board profile uses neither ADC nor radio peripherals. */
    bootloader_random_enable();
    esp_fill_random(record->salt, sizeof(record->salt));
    bootloader_random_disable();
    return derive(code, length, record, record->verifier) == 0 ? ESP_OK : ESP_FAIL;
}

unsigned profile_auth_generation(void)
{
    return atomic_load(&auth_generation);
}

esp_err_t profile_auth_apply(unsigned generation, esp_err_t (*action)(void *), void *context)
{
    if (auth_lock == NULL || generation == 0 || action == NULL) return ESP_ERR_INVALID_STATE;
    xSemaphoreTake(auth_lock, portMAX_DELAY);
    /* Authorize and apply under the same lock as credential rotation. */
    const esp_err_t result = ready && generation == profile_auth_generation()
        ? action(context) : ESP_ERR_INVALID_STATE;
    xSemaphoreGive(auth_lock);
    return result;
}

esp_err_t profile_auth_quiesce(unsigned generation, esp_err_t (*action)(void *), void *context)
{
    if (!auth_lock || !generation || !action) return ESP_ERR_INVALID_STATE;
    xSemaphoreTake(auth_lock, portMAX_DELAY);
    esp_err_t result = ESP_ERR_INVALID_STATE;
    if (ready && generation == profile_auth_generation()) {
        ready = false;
        atomic_store(&reveal_initial, false);
        atomic_store(&auth_generation, generation == UINT_MAX ? 1 : generation + 1);
        result = action(context);
    }
    xSemaphoreGive(auth_lock);
    return result;
}

static profile_auth_result_t attempt_code(const unsigned char *code, size_t length, unsigned *generation, bool local)
{
    if (generation != NULL) *generation = 0;
    if (auth_lock == NULL) return PROFILE_AUTH_UNAVAILABLE;
    xSemaphoreTake(auth_lock, portMAX_DELAY);
    profile_auth_result_t result = PROFILE_AUTH_UNAVAILABLE;
    if (ready) {
        result = local ? verify_local(code, length) : verify_admin(code, length);
        if (result == PROFILE_AUTH_ACCEPTED && generation != NULL)
            *generation = profile_auth_generation();
    }
    xSemaphoreGive(auth_lock);
    return result;
}

profile_auth_result_t profile_auth_attempt(const unsigned char *code, size_t length, unsigned *generation)
{
    return attempt_code(code, length, generation, false);
}

profile_auth_result_t profile_local_auth_attempt(const unsigned char *code, size_t length, unsigned *generation)
{
    return attempt_code(code, length, generation, true);
}

esp_err_t profile_auth_change(unsigned generation, const char *code, size_t length)
{
    const unsigned char *bytes = (const unsigned char *)code;
    if (auth_lock == NULL) return ESP_ERR_INVALID_STATE;
    xSemaphoreTake(auth_lock, portMAX_DELAY);
    if (!ready || generation == 0 || generation != profile_auth_generation()) {
        xSemaphoreGive(auth_lock);
        return ESP_ERR_INVALID_STATE;
    }
    if (!valid_digits(bytes, length, CODE_MIN) || initial_matches(bytes, length)) {
        xSemaphoreGive(auth_lock);
        return ESP_ERR_INVALID_ARG;
    }
    const profile_auth_result_t admin_match = verify_admin(bytes, length);
    const profile_auth_result_t local_match = verify_local(bytes, length);
    const profile_auth_result_t operator_match = operator_record.enabled
        ? verify_record(bytes, length, &operator_record.credential) : PROFILE_AUTH_REFUSED;
    if (admin_match != PROFILE_AUTH_REFUSED || local_match != PROFILE_AUTH_REFUSED || operator_match != PROFILE_AUTH_REFUSED) {
        xSemaphoreGive(auth_lock);
        return admin_match == PROFILE_AUTH_UNAVAILABLE || local_match == PROFILE_AUTH_UNAVAILABLE || operator_match == PROFILE_AUTH_UNAVAILABLE
            ? ESP_FAIL : ESP_ERR_INVALID_ARG;
    }
    auth_record_t candidate = {0};
    esp_err_t result = make_record(bytes, length, &candidate);
    if (result == ESP_OK) result = nvs_set_blob(storage, "web", &candidate, sizeof(candidate));
    if (result == ESP_OK) result = nvs_commit(storage);
    if (result == ESP_OK) {
        current = candidate;
        custom = true;
        atomic_store(&reveal_initial, false);
        atomic_fetch_add(&auth_generation, 1);
    }
    mbedtls_platform_zeroize(&candidate, sizeof(candidate));
    xSemaphoreGive(auth_lock);
    return result;
}

esp_err_t profile_operator_configure(unsigned admin_generation, unsigned expected_generation, bool enabled,
                                     unsigned auto_lock_seconds, const unsigned char *code, size_t length)
{
    if (auth_lock == NULL) return ESP_ERR_INVALID_STATE;
    if (!valid_timeout(auto_lock_seconds) || (!enabled && (auto_lock_seconds || length)) ||
        (length && !valid_digits(code, length, 4))) return ESP_ERR_INVALID_ARG;
    xSemaphoreTake(auth_lock, portMAX_DELAY);
    const unsigned generation = profile_operator_policy().generation;
    esp_err_t result = ESP_ERR_INVALID_STATE;
    if (!ready || admin_generation == 0 || admin_generation != profile_auth_generation() ||
        expected_generation != generation || generation == (UINT_MAX >> OPERATOR_GENERATION_SHIFT)) goto done;
    result = ESP_ERR_INVALID_ARG;
    if (enabled && !length && (operator_fault || !operator_record.enabled)) goto done;
    if (enabled && length) {
        if (initial_matches(code, length)) goto done;
        const profile_auth_result_t match = verify_admin(code, length);
        const profile_auth_result_t local_match = verify_local(code, length);
        if (match != PROFILE_AUTH_REFUSED || local_match != PROFILE_AUTH_REFUSED) {
            result = match == PROFILE_AUTH_UNAVAILABLE || local_match == PROFILE_AUTH_UNAVAILABLE ? ESP_FAIL : ESP_ERR_INVALID_ARG;
            goto done;
        }
    }

    operator_record_t candidate = {.credential = {.version = RECORD_VERSION},
        .enabled = enabled, .auto_lock_seconds = auto_lock_seconds, .generation = generation + 1};
    result = ESP_OK;
    if (enabled) {
        if (length) result = make_record(code, length, &candidate.credential);
        else candidate.credential = operator_record.credential;
    }
    if (result == ESP_OK && !operator_fault && !length &&
        candidate.enabled == operator_record.enabled && auto_lock_seconds == operator_record.auto_lock_seconds) {
        mbedtls_platform_zeroize(&candidate, sizeof(candidate));
        goto done;
    }
    if (result == ESP_OK) result = nvs_set_blob(storage, "operator", &candidate, sizeof(candidate));
    if (result == ESP_OK) result = nvs_commit(storage);
    if (result == ESP_OK) {
        operator_record = candidate;
        operator_fault = false;
        operator_failures = 0;
        operator_blocked_until = 0;
        publish_operator_policy(operator_record.generation);
    }
    mbedtls_platform_zeroize(&candidate, sizeof(candidate));
done:
    xSemaphoreGive(auth_lock);
    return result;
}

profile_auth_result_t profile_operator_attempt(const unsigned char *code, size_t length, unsigned *generation)
{
    if (generation) *generation = 0;
    if (auth_lock == NULL) return PROFILE_AUTH_UNAVAILABLE;
    xSemaphoreTake(auth_lock, portMAX_DELAY);
    profile_auth_result_t result = PROFILE_AUTH_UNAVAILABLE;
    if (ready && !operator_fault && operator_record.enabled) {
        if (esp_timer_get_time() < operator_blocked_until) {
            result = PROFILE_AUTH_COOLDOWN;
        } else {
            result = valid_digits(code, length, 4) ? verify_record(code, length, &operator_record.credential)
                : PROFILE_AUTH_REFUSED;
            if (result == PROFILE_AUTH_ACCEPTED) {
                operator_failures = 0;
                if (generation) *generation = profile_operator_policy().generation;
            } else if (result == PROFILE_AUTH_REFUSED && ++operator_failures == ATTEMPT_LIMIT) {
                operator_failures = 0;
                operator_blocked_until = esp_timer_get_time() + COOLDOWN_US;
            }
        }
    }
    xSemaphoreGive(auth_lock);
    return result;
}
