/* SPDX-License-Identifier: MIT */
#include "pixlite_digest.h"
#undef NDEBUG
#include <cassert>
#include <string>
#include <iostream>
#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#endif

static const char ha1[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
static const char nonce[] = "0123456789abcdef0123456789abcdef";
static const char response[] = "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb";

// Exercise the parser, hash inputs and nonce lifecycle without a host SDK.
static bool fixture(const char *data, char *out)
{
    if (!strcmp(data, "POST:/api")) memcpy(out, ha1, sizeof(ha1));
    else if (std::string(data) == std::string(ha1) + ":" + nonce + ":00000001:abc:auth:" + ha1)
        memcpy(out, response, sizeof(response));
    else return false;
    return true;
}

#ifdef _WIN32
// Host bridge for real browser-generated authorization headers.
static bool sha256(const char *data, char *out)
{
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    unsigned char digest[32];
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0)) return false;
    const auto status = BCryptHash(algorithm, nullptr, 0, (PUCHAR)data, (ULONG)strlen(data), digest, sizeof(digest));
    BCryptCloseAlgorithmProvider(algorithm, 0);
    if (status) return false;
    for (unsigned i = 0; i < sizeof(digest); ++i) snprintf(out+i*2, 3, "%02x", digest[i]);
    return true;
}
#endif

int main(int argc, char **argv)
{
    pg_digest::Challenge challenge{};
    memcpy(challenge.nonce, nonce, sizeof(nonce));
    challenge.until = 100;
#ifdef _WIN32
    if (argc == 5) {
        if (!pg_digest::hex(argv[4], 32)) return 1;
        memcpy(challenge.nonce, argv[4], sizeof(challenge.nonce));
        std::string header;
        std::getline(std::cin, header);
        return pg_digest::verify(header.data(), argv[1], argv[2], argv[3], &challenge, 1, 1, sha256) ? 0 : 1;
    }
#else
    (void)argc; (void)argv;
#endif
    const std::string valid = std::string("Digest username=\"admin\", realm=\"PixLite Gateway\", nonce=\"") +
        nonce + "\", uri=\"/api\", algorithm=SHA-256, qop=auth, nc=00000001, cnonce=\"abc\", response=\"" + response + "\"";
    auto verify = [&](std::string text) {
        return pg_digest::verify(text.data(), "POST", "/api", ha1, &challenge, 1, 99, fixture);
    };
    assert(!verify("Basic test"));
    assert(!verify(valid + ", nc=00000001"));
    assert(!verify(valid.substr(0, valid.size()-1)));
    assert(!verify(std::string(valid).replace(valid.find("SHA-256"), 7, "MD5")));
    assert(!verify(std::string(valid).replace(valid.find("/api"), 4, "/")));
    assert(!verify(std::string(valid).replace(valid.find("auth"), 4, "auth-int")));
    assert(!verify(std::string(valid).replace(valid.find(response), 64, ha1)));
    assert(!verify(std::string(valid).replace(valid.find(nonce), 1, "f")));
    assert(verify(valid));
    assert(!verify(valid));
    challenge.last = 0;
    challenge.until = 99;
    assert(!verify(valid));
}
