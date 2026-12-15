/* SPDX-License-Identifier: MIT */
#pragma once
#include <LittleFS.h>
#include <memory>
#include <new>
#include "pixlite_cue_pages.h"
#include "pixlite_media.h"
#include "pixlite_record.h"

// Board storage adapter. The shared cue codec has no filesystem or NVS
// dependency. The HTTP writer supplies the immutable, last verified library.
namespace pg_sonoff {
// Slot zero is the primary USB profile. Additional credentials are stored
// separately. Each referenced slot is also pinned to its MAC in the cue blob.
struct Extensions {
    char mac[PG_CUE_TARGETS - 1][16];
    pg_extras_t extra;
};
struct Library {
    char mac[16];
    pg_store_t store;
    pg_page_t pages[PG_CUE_LIMIT];
    uint8_t paged, bank;
    Extensions tail;
    uint32_t changed;
};
static_assert(sizeof(pg_output_t) == 80);
static_assert(sizeof(pg_saved_cue_t) == 120 && offsetof(Library, store) == 16);

inline size_t base_bytes(const Library &book)
{
    return offsetof(Library, store) + offsetof(pg_store_t, items) + book.store.count * sizeof(pg_saved_cue_t);
}

// Older four-controller images packed their three MAC slots immediately
// after the last used record, even inside the unused portion of store.
inline bool unpack(Library &book, size_t bytes)
{
    if (book.store.count > PG_CUE_LIMIT || bytes < base_bytes(book)) return false;
    const size_t length = bytes - base_bytes(book);
    constexpr size_t old_macs = 3 * 16;
    const auto *source = reinterpret_cast<const uint8_t *>(&book) + base_bytes(book);
    if (length) {
        if (book.store.reserved[0] != 1 || length > old_macs + sizeof(pg_extras_t) ||
            length < old_macs + offsetof(pg_extras_t,rows)) return false;
        memmove(&book.tail.extra,source+old_macs,length-old_macs);
        memmove(book.tail.mac,source,old_macs);
        if (book.tail.extra.count > PG_EXTRA_LIMIT || length != old_macs +
            offsetof(pg_extras_t,rows) + book.tail.extra.count*sizeof(pg_output_t)) return false;
    } else if (book.store.roster != 1 || book.store.reserved[0]) return false;
    memset(book.pages,0,sizeof(book.pages));
    book.paged = book.bank = 0;
    memset(book.tail.mac+3,0,sizeof(book.tail.mac)-old_macs);
    memset(book.store.items+book.store.count,0,(PG_CUE_LIMIT-book.store.count)*sizeof(pg_saved_cue_t));
    return true;
}

inline uint16_t referenced(const Library &book)
{
    uint16_t used = 1;
    for (unsigned i = 0; i < book.store.count; ++i) used |= book.store.items[i].targets | book.pages[i].targets;
    for (unsigned i = 0; i < book.tail.extra.count; ++i) used |= book.tail.extra.rows[i].targets;
    return used;
}

// Only the HTTP writer touches the inactive bank. The NVS selector is
// committed last. Until then a reset can only see the previous complete file.
struct BankSelector {
    uint32_t magic, revision, size, checksum;
    uint8_t bank;
    uint8_t padding[3];
};
constexpr uint32_t kCueMagic = 0x31434750; // PGC1
inline const char *bank_name(unsigned bank) { return bank ? "/pg-cues-1.bin" : "/pg-cues-0.bin"; }
struct PageScratch {
    pg_plan_t plan;
    uint8_t bytes[PG_PAGE_BYTES];
};

inline bool read_page(const Library &book, unsigned i, PageScratch &work, File &file)
{
    if (i >= book.store.count) return false;
    const auto &item = book.store.items[i];
    if (!book.paged)
        return pg_capture_plan(&book.store, &book.tail.extra, item.id, &work.plan);
    const auto &entry = book.pages[i];
    if (entry.size > sizeof(work.bytes)) return false;
    if (entry.size && (!file || (file.position() != entry.offset && !file.seek(entry.offset)) ||
        file.read(work.bytes, entry.size) != entry.size)) return false;
    if (!pg_unpack_page(&item, book.store.roster, book.store.revision, &entry,
                        work.bytes, entry.size, &work.plan)) return false;
    for (unsigned j = 1; j < work.plan.count; ++j) {
        const auto &r = work.plan.rows[j];
        if (r.playback == PG_CUE_FILE && !pixlite_valid_media_name(r.file)) return false;
    }
    return true;
}

inline bool capture(const Library &book, uint32_t id, pg_plan_t &plan)
{
    if (!book.paged) return pg_capture_plan(&book.store, &book.tail.extra, id, &plan);
    const auto *item = pg_resolve(&book.store, PG_WEB, id, 0);
    if (!item) return false;
    const unsigned i = item - book.store.items;
    std::unique_ptr<PageScratch> work(new (std::nothrow) PageScratch);
    if (!work) return false;
    File file;
    if (book.pages[i].size) file = LittleFS.open(bank_name(book.bank), "r");
    if (!read_page(book, i, *work, file)) return false;
    plan = work->plan;
    return true;
}

// The fixed index contains no credentials. It can be checked and loaded
// without allocating space for all 480 additional actions at boot.
constexpr size_t index_size = offsetof(Library, tail) + offsetof(Extensions, extra);
inline bool load_bank(const BankSelector &root, Library &out)
{
    if (root.magic != kCueMagic || root.bank > 1 || root.size < index_size ||
        root.size > index_size + size_t(PG_CUE_LIMIT) * PG_PAGE_BYTES) return false;
    File file = LittleFS.open(bank_name(root.bank), "r");
    if (!file || file.size() != root.size || file.read((uint8_t *)&out, index_size) != index_size ||
        pg_page_crc(&out,index_size) != root.checksum || !out.paged || out.bank != root.bank ||
        out.store.revision != root.revision || !pg_valid_store(&out.store)) return false;
    std::unique_ptr<PageScratch> work(new (std::nothrow) PageScratch);
    if (!work) return false;
    size_t end = index_size;
    for (unsigned i=0; i<out.store.count; ++i) {
        if (out.pages[i].offset != end || !read_page(out,i,*work,file)) return false;
        end += out.pages[i].size;
    }
    return end == root.size;
}

inline bool persist_library(const char *store, const Library &library,
                            Library &draft, Library &check, bool &full)
{
    if (!draft.store.count) {
        // Preserve the revision across a clear without requiring a page
        // reader. Retire the old files only after NVS readback succeeds.
        draft.store.roster = 1;
        memset(draft.store.reserved, 0, sizeof(draft.store.reserved));
        memset(draft.mac, 0, sizeof(draft.mac));
        if (!pg_sonoff::persist_record(store, "cues", draft, check, full, base_bytes(draft)))
            return false;
        if (library.paged) {
            LittleFS.remove(bank_name(0));
            LittleFS.remove(bank_name(1));
        }
        return true;
    }
    // The writer owns its draft. Unchanged pages are copied one at a
    // time from the immutable current bank. No filesystem format or
    // partition changes, even when storage is exhausted.
    std::unique_ptr<PageScratch> work(new (std::nothrow) PageScratch);
    if (!work || !LittleFS.totalBytes()) return false;
    File input;
    if (library.paged) {
        input = LittleFS.open(bank_name(library.bank), "r");
        if (!input) return false;
    }
    draft.bank = library.paged ? 1 - library.bank : 0;
    draft.paged = 1;
    File output = LittleFS.open(bank_name(draft.bank), "w");
    if (!output) { full = true; return false; }
    if (output.write((const uint8_t *)&draft, index_size) != index_size) { full = true; return false; }
    for (unsigned i=0; i<draft.store.count; ++i) {
        const auto &item = draft.store.items[i];
        const pg_output_t *rows = draft.tail.extra.rows;
        unsigned count = draft.tail.extra.count;
        if (item.id != draft.changed) {
            const auto *old = pg_resolve(&library.store, PG_WEB, item.id, 0);
            if (!old || !read_page(library,old-library.store.items,*work,input)) return false;
            rows = work->plan.rows+1;
            count = work->plan.count-1;
        }
        auto &entry = draft.pages[i];
        if (!pg_pack_page(&item, draft.store.roster, rows, count, &entry,
                          work->bytes, sizeof(work->bytes))) return false;
        entry.offset = output.position();
        if (entry.size && output.write(work->bytes,entry.size) != entry.size) { full = true; return false; }
    }
    input.close();
    work.reset();
    draft.tail.extra.count = 0;
    draft.store.roster = referenced(draft);
    const BankSelector root{kCueMagic, draft.store.revision, (uint32_t)output.position(),
                            pg_page_crc(&draft,index_size), draft.bank, {}};
    if (!output.seek(0) || output.write((const uint8_t *)&draft,index_size) != index_size) {
        full = true;
        return false;
    }
    output.close();
    if (!load_bank(root,check) || memcmp(&check,&draft,index_size)) return false;
    BankSelector verified{};
    return pg_sonoff::persist_record(store, "cues", root, verified, full);
}
} // namespace pg_sonoff
