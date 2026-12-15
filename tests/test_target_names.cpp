/* SPDX-License-Identifier: MIT */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <initializer_list>
#include "pixlite_target_names.h"

using namespace pg_sonoff;

static unsigned char saved[320];
static size_t size;
static bool opened;
static enum { Ok, Full, CommitError, Corrupt, Truncated } scenario;

int nvs_open(const char *, int, nvs_handle_t *nvs)
{
    assert(!opened);
    opened = true;
    *nvs = 1;
    return ESP_OK;
}
int nvs_commit(nvs_handle_t) { return scenario == CommitError ? NVS_ERROR : ESP_OK; }
void nvs_close(nvs_handle_t) { assert(opened); opened = false; }
int nvs_get_blob(nvs_handle_t, const char *, void *target, size_t *length)
{
    if (!size || size > *length) return NVS_ERROR;
    *length = size - (scenario == Truncated);
    memcpy(target, saved, *length);
    if (scenario == Corrupt) static_cast<unsigned char *>(target)[0] ^= 1;
    return ESP_OK;
}
int nvs_set_blob(nvs_handle_t, const char *, const void *source, size_t length)
{
    assert(opened && length <= sizeof(saved));
    if (scenario == Full) return ESP_ERR_NVS_NOT_ENOUGH_SPACE;
    size = length;
    memcpy(saved, source, size);
    return ESP_OK;
}

int main()
{
    const PrimaryName lobby{"02ABCDEF0001", "Lobby"};
    assert(!load_primary_name(1, lobby.mac).name[0]);
    assert(lobby.matches("02abcdef0001"));
    assert(!lobby.matches("02abcdef0002"));
    assert(!lobby.matches(""));
    assert(valid_target_name("Front <1>"));
    assert(valid_target_name("123456789012345678901234"));
    const char *invalid[] = {nullptr, "", " Room", "Room ", "\nRoom", "[Left]", "Left}", "1234567890123456789012345"};
    for (const char *label : invalid) assert(!valid_target_name(label));
    PrimaryName bad = lobby;
    memset(bad.name, 'x', sizeof(bad.name));
    assert(!bad.matches(lobby.mac));

    PrimaryName check{};
    bool full = false;
    assert(persist_record("test", kPrimaryKey, lobby, check, full));
    assert(!opened && !full && !strcmp(check.name, "Lobby"));
    assert(!strcmp(load_primary_name(1, "02abcdef0001").name, "Lobby"));
    assert(!load_primary_name(1, "02abcdef0002").name[0]);
    const PrimaryName stage{"02ABCDEF0001", "Stage"};
    scenario = Full;
    assert(!persist_record("test", kPrimaryKey, stage, check, full) && full);
    assert(!strcmp(load_primary_name(1, stage.mac).name, "Lobby"));
    for (auto failure : {CommitError, Corrupt, Truncated}) {
        scenario = failure;
        assert(!persist_record("test", kPrimaryKey, stage, check, full));
        assert(!opened && !full);
    }
    assert(!load_primary_name(1, stage.mac).name[0]);

    // The peer record is a fixed array, not a pointer-sized value.
    scenario = Ok;
    unsigned char peers[3][98]{}, copy[3][98]{};
    peers[2][97] = 42;
    assert(persist_record("test", "peers", peers, copy, full));
    assert(size == sizeof(peers) && !memcmp(copy, peers, sizeof(copy)));
    unsigned char large[15][98]{}, restored[15][98]{};
    memcpy(large, peers, sizeof(peers));
    memset(restored, 42, sizeof(restored));
    assert(persist_record("test", "peers", large, restored, full, sizeof(peers)));
    assert(size == sizeof(peers) && !memcmp(large, restored, sizeof(large)));
    assert(!persist_record("test", "peers", large, restored, full, 0));
    assert(!persist_record("test", "peers", large, restored, full, sizeof(large)+1));
}
