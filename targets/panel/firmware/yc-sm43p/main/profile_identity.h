#pragma once

#include "esp_err.h"

typedef struct {
    const char *cert;
    const char *key;
    const char *origin;
    const char *code;
} profile_identity_t;

esp_err_t profile_identity_start(void);
const profile_identity_t *profile_identity_get(void);
