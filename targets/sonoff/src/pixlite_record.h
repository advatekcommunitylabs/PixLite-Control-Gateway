/* SPDX-License-Identifier: MIT */
#pragma once
#include <string.h>
#include "nvs.h"

namespace pg_sonoff {
// Publish only the bytes read back from flash. A full store is a definite
// refusal. Failed commit or readback leaves the actual state uncertain.
template<class T>
bool persist_record(const char *store, const char *key, const T &draft, T &check, bool &full,
                    size_t bytes = sizeof(T))
{
    full = false;
    if (!bytes || bytes > sizeof(T) || &draft == &check) return false;
    nvs_handle_t nvs;
    if (nvs_open(store, NVS_READWRITE, &nvs) != ESP_OK) return false;
    // A shorter record must never publish old bytes in an unused slot.
    memset(&check, 0, sizeof(check));
    size_t size = bytes;
    const auto write = nvs_set_blob(nvs, key, &draft, size);
    full = write == ESP_ERR_NVS_NOT_ENOUGH_SPACE;
    const bool saved = write == ESP_OK && nvs_commit(nvs) == ESP_OK &&
        nvs_get_blob(nvs, key, &check, &size) == ESP_OK &&
        size == bytes && !memcmp(&draft, &check, size);
    nvs_close(nvs);
    return saved;
}
} // namespace pg_sonoff
