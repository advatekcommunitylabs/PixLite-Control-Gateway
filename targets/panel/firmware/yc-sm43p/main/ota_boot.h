#pragma once

#include <stdbool.h>
#include "esp_err.h"

/* Complete a pending first boot. Ordinary boots leave OTA metadata untouched. */
esp_err_t ota_boot_finish(bool healthy);

/* A trial image must pass local health before it can replace the shared profile. */
bool ota_boot_profile_write_allowed(void);
