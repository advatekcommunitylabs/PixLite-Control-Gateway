/* SPDX-License-Identifier: MIT */
#ifndef PIXLITE_GATEWAY_INPUT_H
#define PIXLITE_GATEWAY_INPUT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum { PG_CUE_ALIAS_CAPACITY = 40, PG_OSC_MAX_PACKET = 96 };

static inline bool pg_valid_alias(const char *alias)
{
    if (!alias || !alias[0]) return false;
    for (size_t i = 0; i < PG_CUE_ALIAS_CAPACITY; ++i) {
        const char c = alias[i];
        if (!c) return true;
        if (!(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') &&
            !(c >= '0' && c <= '9') && c != '-' && c != '_') return false;
    }
    return false;
}

/* OSC strings include the NUL and pad to four bytes. Prevalidate both
 * boundaries before allowing the caller to inspect an address or tag. */
static inline size_t pg_osc_string_size(const uint8_t *bytes, size_t available)
{
    const uint8_t *end = (const uint8_t *)memchr(bytes, 0, available);
    if (!end) return 0;
    const size_t length = (size_t)(end - bytes);
    const size_t padded = (length + 4) & ~(size_t)3;
    if (padded > available) return 0;
    for (size_t i = length; i < padded; ++i) if (bytes[i]) return 0;
    return padded;
}

/* Only immediate unicast cue messages belong in this interface. A single
 * int or float 1 is a button press. A release, bundle, wildcard or arbitrary
 * payload cannot replace the configured cue or its PixLite target. */
static inline bool pg_osc_cue_at(const uint8_t *bytes, size_t length, const char *prefix,
                                  char alias[PG_CUE_ALIAS_CAPACITY])
{
    if (!alias) return false;
    alias[0] = 0;
    if (!bytes || !prefix || length < 8 || length > PG_OSC_MAX_PACKET || length % 4) return false;
    const size_t prefix_length = strlen(prefix);
    const size_t address = pg_osc_string_size(bytes, length);
    if (address <= prefix_length + 1 || address >= length ||
        memcmp(bytes, prefix, prefix_length) != 0) return false;
    const char *value = (const char *)bytes + prefix_length;
    if (!pg_valid_alias(value)) return false;
    const uint8_t *tags = bytes + address;
    const size_t tags_size = pg_osc_string_size(tags, length - address);
    if (tags_size != 4 || tags[0] != ',') return false;
    const size_t payload = length - address - tags_size;
    if (tags[1]) {
        static const uint8_t int_one[] = {0, 0, 0, 1};
        static const uint8_t float_one[] = {0x3f, 0x80, 0, 0};
        if (tags[2] || payload != 4) return false;
        const uint8_t *arg = tags + tags_size;
        const bool pressed = (tags[1] == 'i' && memcmp(arg, int_one, 4) == 0) ||
                             (tags[1] == 'f' && memcmp(arg, float_one, 4) == 0);
        if (!pressed) return false;
    } else if (payload != 0) {
        return false;
    }
    memcpy(alias, value, strlen(value) + 1);
    return true;
}

static inline bool pg_osc_cue(const uint8_t *bytes, size_t length,
                               char alias[PG_CUE_ALIAS_CAPACITY])
{
    return pg_osc_cue_at(bytes, length, "/pixlite/cue/", alias);
}

/* Return a 1-based binding, or zero for an unknown or out-of-range alias.
 * The caller owns the saved bindings and can supply its old names in order. */
static inline unsigned pg_osc_slot(const char *alias, unsigned count,
                                   const char *const *legacy_aliases)
{
    if (!alias || !*alias) return 0;
    if (*alias >= '1' && *alias <= '9') {
        unsigned slot = 0;
        for (const char *p = alias; *p; ++p) {
            if (*p < '0' || *p > '9') return 0;
            const unsigned digit = (unsigned)(*p - '0');
            // Check the configured limit before multiplying or adding.
            if (slot > count / 10 || (slot == count / 10 && digit > count % 10)) return 0;
            slot = slot * 10 + digit;
        }
        return slot;
    }
    if (legacy_aliases)
        for (unsigned i = 0; i < count; ++i)
            if (strcmp(alias, legacy_aliases[i]) == 0) return i + 1;
    return 0;
}

#endif
