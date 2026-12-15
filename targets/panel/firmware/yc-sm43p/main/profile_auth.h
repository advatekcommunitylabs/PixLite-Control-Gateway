#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

esp_err_t profile_auth_start(void);
const char *profile_initial_code(void);
typedef enum {
    PROFILE_AUTH_ACCEPTED,
    PROFILE_AUTH_REFUSED,
    PROFILE_AUTH_COOLDOWN,
    PROFILE_AUTH_UNAVAILABLE,
} profile_auth_result_t;

profile_auth_result_t profile_auth_attempt(const unsigned char *code, size_t length, unsigned *generation);
/* Physical administrator entry point. Its factory code is independent of web access. */
profile_auth_result_t profile_local_auth_attempt(const unsigned char *code, size_t length, unsigned *generation);
unsigned profile_auth_generation(void);
esp_err_t profile_auth_apply(unsigned generation, esp_err_t (*action)(void *), void *context);
/* Local reset preparation: invalidate every admin session before persisting
 * intent under the credential lock. Remain unavailable even if the write fails. */
esp_err_t profile_auth_quiesce(unsigned generation, esp_err_t (*action)(void *), void *context);
esp_err_t profile_auth_change(unsigned generation, const char *code, size_t length);

typedef struct {
    unsigned generation;
    unsigned auto_lock_seconds;
    bool enabled;
} profile_operator_policy_t;

profile_operator_policy_t profile_operator_policy(void);
profile_auth_result_t profile_operator_attempt(const unsigned char *code, size_t length, unsigned *generation);
esp_err_t profile_operator_configure(unsigned admin_generation, unsigned expected_generation, bool enabled,
                                     unsigned auto_lock_seconds, const unsigned char *code, size_t length);
