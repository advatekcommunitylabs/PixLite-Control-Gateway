/* SPDX-License-Identifier: MIT */
#ifndef PIXLITE_TARGET_NAMES_H
#define PIXLITE_TARGET_NAMES_H

#include <ctype.h>
#include <string.h>
#include "pixlite_record.h"

namespace pg_sonoff {

// USB setup uses these same limits for peer names. Reject its command
// delimiters here too so an Ethernet edit remains readable over USB.
inline bool valid_target_name(const char *name)
{
    if (!name || !*name || *name == ' ') return false;
    size_t n = 0;
    for (; n < 25 && name[n]; ++n) {
        const unsigned char c = name[n];
        if (c < 32 || c == 127 || strchr("[]{}", c)) return false;
    }
    return n < 25 && name[n-1] != ' ';
}

// Keep the original USB profile layout readable by recovery firmware.
// The display name follows the primary controller, never its DHCP address.
struct PrimaryName {
    char mac[13];
    char name[25];

    bool matches(const char *target) const
    {
        if (!target || mac[12] || strlen(target) != 12) return false;
        for (unsigned i = 0; i < 12; ++i) {
            const unsigned char a = mac[i], b = target[i];
            if (!isxdigit(a) || toupper(a) != toupper(b)) return false;
        }
        return valid_target_name(name);
    }
};

constexpr const char *kPrimaryKey = "primary-name";

inline PrimaryName load_primary_name(nvs_handle_t nvs, const char *target)
{
    PrimaryName value{};
    size_t size = sizeof(value);
    if (nvs_get_blob(nvs, kPrimaryKey, &value, &size) != ESP_OK ||
        size != sizeof(value) || !value.matches(target)) return {};
    return value;
}

} // namespace pg_sonoff
#endif
