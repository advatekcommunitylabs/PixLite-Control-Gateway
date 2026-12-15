/* SPDX-License-Identifier: MIT */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdio>
#include "pixlite_cue_bank.h"

using namespace pg_sonoff;
using namespace fixture;

// The selector is atomic in this model. A failed readback can follow a
// successful commit, so lack of a receipt does not imply the old state.
static Bytes pending;
int nvs_open(const char *, int, nvs_handle_t *handle)
{
    *handle = 1;
    return interrupt() ? NVS_ERROR : ESP_OK;
}
int nvs_set_blob(nvs_handle_t, const char *key, const void *data, size_t size)
{
    assert(!strcmp(key, "cues") && size <= sizeof(pending.data));
    if (interrupt()) return ESP_ERR_NVS_NOT_ENOUGH_SPACE;
    pending.size = size;
    memcpy(pending.data, data, size);
    return ESP_OK;
}
int nvs_commit(nvs_handle_t)
{
    if (interrupt()) return NVS_ERROR;
    current.nvs = pending;
    return ESP_OK;
}
int nvs_get_blob(nvs_handle_t, const char *, void *out, size_t *size)
{
    if (interrupt() || *size < current.nvs.size) return NVS_ERROR;
    *size = current.nvs.size;
    memcpy(out, current.nvs.data, *size);
    return ESP_OK;
}
void nvs_close(nvs_handle_t) {}

static Library live, draft, check, boot;
static Image baseline;

static void prepare(unsigned id, unsigned level, bool remove = false)
{
    draft = {};
    check = {};
    pg_saved_cue_t item{};
    item.targets = 1;
    item.playback = PG_CUE_FILE;
    memcpy(item.name, "Test", 5);
    memcpy(item.file, "Scene.scn", 10);
    assert(pg_prepare_store(&live.store, &draft.store, live.store.revision, id, remove ? nullptr : &item));
    draft.changed = id ? id : draft.store.revision;
    if (remove) return;
    item.id = draft.changed;
    draft.tail.extra.count = PG_CUE_TARGETS - 1;
    for (unsigned i = 0; i < draft.tail.extra.count; ++i) {
        auto &row = draft.tail.extra.rows[i];
        row = pg_output(&item);
        row.targets = uint16_t(2u << i);
        row.level = PG_SET;
        row.percent = uint8_t(level);
        memset(row.file, 'a', 59);
        memcpy(row.file + 59, ".scn", 5);
        row.file[0] = char('A' + i);
    }
}

static void restart()
{
    fail_at = -1;
    boot = {};
    if (current.nvs.size == sizeof(BankSelector)) {
        BankSelector selector{};
        memcpy(&selector, current.nvs.data, sizeof(selector));
        assert(load_bank(selector, boot));
    } else {
        assert(current.nvs.size <= sizeof(boot));
        memcpy(&boot, current.nvs.data, current.nvs.size);
        assert(unpack(boot, current.nvs.size));
    }
    assert(pg_valid_store(&boot.store));
}

static void commit()
{
    bool full = false;
    assert(persist_library("test", live, draft, check, full));
    restart();
    assert(boot.store.revision == draft.store.revision);
    live = boot;
    live.store.roster = UINT16_MAX;
}

static void interrupted_change(bool remove)
{
    // Revision 1 is the empty library. Row 13 has stable cue ID 14.
    const unsigned edited = 14;
    current = baseline;
    prepare(edited, 87, remove);
    bool full = false;
    step = 0;
    assert(persist_library("test", live, draft, check, full));
    const int operations = step;
    for (int i = 0; i <= operations; ++i) {
        current = baseline;
        prepare(edited, 87, remove);
        step = 0;
        fail_at = i;
        const bool saved = persist_library("test", live, draft, check, full);
        restart();
        const bool changed = boot.store.revision == live.store.revision + 1;
        assert(changed || boot.store.revision == live.store.revision);
        assert(saved == (i == operations));
        assert(changed == (i >= operations - 1)); // commit followed by readback
        assert(boot.store.count == PG_CUE_LIMIT - (remove && changed));
        for (unsigned id = 2; id <= PG_CUE_LIMIT + 1; ++id) {
            pg_plan_t plan{};
            const bool found = capture(boot, id, plan);
            if (id == edited && remove && changed) { assert(!found); continue; }
            assert(found && plan.count == PG_CUE_TARGETS);
            for (unsigned r = 1; r < plan.count; ++r) {
                assert(plan.rows[r].percent == (id == edited && changed ? 87 : id - 1));
                assert(plan.rows[r].targets == (1u << r));
                assert(plan.rows[r].file[0] == 'A' + r - 1);
            }
        }
    }
    printf("%s passed at %d interruption points\n", remove ? "Delete" : "Update", operations);
}

static void damaged_bank()
{
    current = baseline;
    BankSelector root{};
    assert(current.nvs.size == sizeof(root));
    memcpy(&root, current.nvs.data, sizeof(root));
    auto &bank = current.bank[root.bank];
    assert(load_bank(root, boot));
    for (const size_t offset : {size_t(0), index_size - 1, index_size, bank.size - 1}) {
        bank.data[offset] ^= 1;
        boot = {};
        assert(!load_bank(root, boot));
        bank.data[offset] ^= 1;
    }
    --bank.size;
    assert(!load_bank(root, boot));
    ++bank.size;
    ++root.revision;
    assert(!load_bank(root, boot));
    --root.revision;
    root.bank = 2;
    assert(!load_bank(root, boot));
}

static void interrupted_clear()
{
    // Deleting the last cue uses a compact empty record in NVS. A
    // failed readback must leave both files available for inspection.
    assert(live.store.count == 1);
    baseline = current;
    for (int i = 0; i <= 4; ++i) {
        current = baseline;
        prepare(live.store.items[0].id, 0, true);
        step = 0;
        fail_at = i;
        bool full = false;
        const bool saved = persist_library("test", live, draft, check, full);
        restart();
        assert(saved == (i == 4));
        assert(boot.store.count == (i < 3 ? 1 : 0));
        for (size_t slot = 0; slot < 2; ++slot) {
            assert(current.bank[slot].size == (saved ? 0 : baseline.bank[slot].size));
        }
    }
    live = boot;
    live.store.roster = UINT16_MAX;
}

int main()
{
    live.store.version = live.store.revision = 1;
    live.store.roster = UINT16_MAX;
    for (unsigned level = 1; level <= PG_CUE_LIMIT; ++level) {
        prepare(0, level);
        commit();
    }
    baseline = current;
    interrupted_change(false);
    interrupted_change(true);
    damaged_bank();
    current = baseline;
    while (live.store.count > 1) {
        prepare(live.store.items[0].id, 0, true);
        commit();
    }
    interrupted_clear();
    assert(!current.bank[0].size && !current.bank[1].size);
    prepare(0, 55);
    commit();
}
