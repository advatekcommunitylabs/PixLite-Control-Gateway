/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace pg_digest {
constexpr char realm[] = "PixLite Gateway";
struct Challenge {
    char nonce[33];
    uint32_t last;
    int64_t until;
};

inline bool hex(const char *s, size_t n)
{
    return s && strlen(s) == n && strspn(s, "0123456789abcdef") == n;
}

// Parse only the browser subset of RFC 7616. Reject duplicates, truncation,
// MD5 fallback, auth-less requests and requests for another path or method.
using Hash = bool (*)(const char *, char *);
inline bool verify(char *header, const char *method, const char *path, const char *ha1,
                   Challenge *pool, size_t count, int64_t now, Hash sha256)
{
    if (!header || strncmp(header, "Digest ", 7) || !hex(ha1, 64)) return false;
    const char *names[] = {"username","realm","nonce","uri","algorithm","response","qop","nc","cnonce"};
    const char *v[9] = {};
    char *p = header + 7;
    while (*p) {
        p += strspn(p, " \t");
        char *name = p;
        p += strcspn(p, "= \t,");
        if (*p != '=') return false;
        *p++ = 0;
        unsigned key = 0;
        while (key < 9 && strcmp(names[key], name)) ++key;
        if (key == 9 || v[key]) return false;
        const bool quoted = *p == '"';
        if (quoted) ++p;
        v[key] = p;
        p += strcspn(p, quoted ? "\"\\\r\n" : ", \t\r\n");
        if (v[key] == p || (quoted && *p != '"')) return false;
        char *end = p;
        if (quoted) ++p;
        p += strspn(p, " \t");
        if (*p && *p != ',') return false;
        if (*p) ++p;
        *end = 0;
    }
    for (auto s : v) if (!s) return false;
    if (strcmp(v[0], "admin") || strcmp(v[1], realm) || !hex(v[2], 32) || strcmp(v[3], path) ||
        strcmp(v[4], "SHA-256") || !hex(v[5], 64) || strcmp(v[6], "auth") || !hex(v[7], 8) ||
        strlen(v[8]) > 128 || strchr(v[8], ':')) return false;
    uint32_t nc = 0;
    for (const char *c = v[7]; *c; ++c) nc = nc * 16 + (*c <= '9' ? *c - '0' : *c - 'a' + 10);
    for (size_t i = 0; i < count; ++i) {
        auto &challenge = pool[i];
        if (now >= challenge.until || nc <= challenge.last || strcmp(challenge.nonce, v[2])) continue;
        char data[336], ha2[65], expected[65];
        int size = snprintf(data, sizeof(data), "%s:%s", method, path);
        if (size < 0 || size >= (int)sizeof(data) || !sha256(data, ha2)) return false;
        size = snprintf(data, sizeof(data), "%s:%s:%s:%s:auth:%s", ha1, v[2], v[7], v[8], ha2);
        if (size < 0 || size >= (int)sizeof(data) || !sha256(data, expected)) return false;
        volatile unsigned mismatch = 0;
        for (unsigned j = 0; j < 64; ++j) mismatch = mismatch | (expected[j] ^ v[5][j]);
        if (mismatch) return false;
        challenge.last = nc; // Never consume a counter on a bad proof.
        return true;
    }
    return false;
}
}
