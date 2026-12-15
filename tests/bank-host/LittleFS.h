/* SPDX-License-Identifier: MIT */
#pragma once
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstring>

// Inject a single short read, short write or failed open/seek at a
// deterministic boundary. Reboot retains only the byte arrays.
namespace fixture {
struct Bytes {
    size_t size = 0;
    uint8_t data[65536]{};
};
struct Image { Bytes bank[2], nvs; };
inline Image current;
inline int step, fail_at = -1;
inline bool interrupt() { return step++ == fail_at; }
}

struct File {
    fixture::Bytes *file = nullptr;
    size_t pos = 0;

    explicit operator bool() const { return file != nullptr; }
    size_t size() const { return file->size; }
    size_t position() const { return pos; }
    void close() { file = nullptr; }

    bool seek(size_t offset) {
        if (fixture::interrupt() || offset > file->size) return false;
        pos = offset;
        return true;
    }

    size_t write(const uint8_t *data, size_t length) {
        if (fixture::interrupt()) length /= 2;
        assert(pos + length <= sizeof(file->data));
        memcpy(file->data + pos, data, length);
        pos += length;
        file->size = std::max(file->size, pos);
        return length;
    }

    size_t read(uint8_t *data, size_t length) {
        if (fixture::interrupt()) length /= 2;
        length = std::min(length, file->size - pos);
        memcpy(data, file->data + pos, length);
        pos += length;
        return length;
    }
};

struct TestFS {
    size_t totalBytes() const { return sizeof(fixture::current.bank); }
    fixture::Bytes &bank(const char *path) {
        if (!strcmp(path, "/pg-cues-0.bin")) return fixture::current.bank[0];
        assert(!strcmp(path, "/pg-cues-1.bin"));
        return fixture::current.bank[1];
    }
    File open(const char *path, const char *mode) {
        if (fixture::interrupt()) return {};
        auto &bytes = bank(path);
        if (!strcmp(mode, "w")) bytes.size = 0;
        return {&bytes};
    }
    void remove(const char *path) { bank(path).size = 0; }
};
inline TestFS LittleFS;
