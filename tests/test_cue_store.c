/* SPDX-License-Identifier: MIT */
#include "pixlite_cue_pages.h"
#undef NDEBUG
#include <assert.h>

static unsigned calls;
static pg_result_t step(void *ctx, uint32_t rev, unsigned target, const pg_action_t *action)
{
    assert(ctx == NULL && rev == 33 && target < 2);
    ++calls;
    if (action->step == PG_PLAYBACK) return target ? PG_CONFIRMED : PG_UNCERTAIN;
    assert(target == 1 && action->payload == PG_SET);
    return PG_CONFIRMED;
}

static pg_result_t send_row(void *ctx, uint32_t rev, unsigned target, const pg_action_t *action)
{
    const pg_plan_t *plan = ctx;
    const pg_output_t *out = &plan->rows[action->payload];
    assert(rev == plan->revision && (out->targets & (1u << target)));
    calls++;
    if (target == 0) {
        assert(action->step == PG_PLAYBACK && out->playback == PG_CUE_LIVE);
        return PG_UNCERTAIN;
    }
    if (target == 1) {
        assert(out->playback == PG_CUE_FILE && !strcmp(out->file, "Lobby.scn"));
        assert(out->level == PG_SET && out->percent == 40);
    }
    if (target == 2) assert(action->step == PG_INTENSITY && out->level == PG_RELEASE);
    if (target == 3) assert(action->step == PG_PLAYBACK && out->playback == PG_CUE_BLANK);
    return PG_CONFIRMED;
}

static void multi_controller(void)
{
    pg_store_t live = {0}, draft;
    live.version = live.revision = 1;
    live.roster = 15;
    pg_saved_cue_t first = {0};
    first.targets = 1;
    first.playback = PG_CUE_LIVE;
    first.level = PG_SET;
    first.percent = 75;
    memcpy(first.name, "Show", 5);
    first.osc = 32;
    assert(pg_prepare_store(&live,&draft,1,0,&first));
    pg_output_t more[3] = {0};
    more[0].targets = 2;
    more[0].playback = PG_CUE_FILE;
    memcpy(more[0].file,"Lobby.scn",10);
    more[0].level = PG_SET;
    more[0].percent = 40;
    more[1].targets = 4;
    more[1].level = PG_RELEASE;
    more[2].targets = 8;
    more[2].playback = PG_CUE_BLANK;
    pg_extras_t empty = {0}, pool, updated;
    pg_plan_t plan;
    pg_report_t report;
    assert(pg_replace_outputs(&draft,&pool,&empty,2,more,3));
    assert(pg_capture_plan(&draft,&pool,pg_resolve(&draft,PG_OSC,32,0)->id,&plan));
    assert(!pg_dispatch_plan(&plan,1,send_row,&plan,&report));
    assert(!calls);
    assert(pg_dispatch_plan(&plan,2,send_row,&plan,&report));
    assert(calls == 5 && report.intensity[0] == PG_BLOCKED && report.intensity[1] == PG_CONFIRMED);
    assert(report.playback[2] == PG_UNSENT && report.intensity[2] == PG_CONFIRMED);
    assert(report.playback[3] == PG_CONFIRMED && report.intensity[3] == PG_UNSENT);
    calls = 0;
    plan.rows[3].targets = 1;
    assert(!pg_dispatch_plan(&plan,2,send_row,&plan,&report) && !calls);
    more[2].targets = 2;
    assert(!pg_replace_outputs(&draft,&updated,&pool,2,more,3));
    more[2].targets = 16;
    assert(!pg_replace_outputs(&draft,&updated,&pool,2,more,3));
    assert(pg_prepare_store(&draft,&live,2,2,NULL));
    assert(!pg_valid_outputs(&live,&pool));
    assert(pg_replace_outputs(&live,&updated,&pool,2,NULL,0) && updated.count == 0);

    // All 32 cues can each target a second PixLite. Replacing one row
    // is allowed at capacity, overflowing it must keep the live book intact.
    for (unsigned i = 0; i < PG_CUE_LIMIT; ++i) {
        first.osc = (uint8_t)(i+1);
        assert(pg_prepare_store(&live,&draft,live.revision,0,&first));
        assert(pg_replace_outputs(&draft,&pool,&updated,draft.revision,more,1));
        live = draft;
        updated = pool;
    }
    assert(updated.count == PG_EXTRA_LIMIT);
    assert(!pg_replace_outputs(&live,&pool,&updated,live.revision,more,2));
    assert(pg_replace_outputs(&live,&pool,&updated,live.revision,more,1));
    assert(pg_valid_outputs(&live,&updated));
}

typedef struct {
    unsigned play[PG_CUE_TARGETS], adjust[PG_CUE_TARGETS];
} trace_t;

static pg_result_t trace_step(void *ctx, uint32_t revision, unsigned slot, const pg_action_t *action)
{
    trace_t *t = ctx;
    assert(revision == 32 && slot < PG_CUE_TARGETS);
    assert(action->targets == (1u << slot));
    if (action->step == PG_PLAYBACK) {
        assert(!t->play[slot]++);
        return slot == 0 ? PG_UNCERTAIN : PG_CONFIRMED;
    }
    assert(t->play[slot] == 1 && !t->adjust[slot]++);
    return PG_CONFIRMED;
}

static void independent_targets(pg_plan_t *plan)
{
    pg_schedule_t schedule;
    pg_report_t report = {0};
    trace_t trace = {0};
    plan->rows[0].level = PG_SET;
    assert(!pg_schedule_plan(plan,31,&schedule) && !schedule.targets);
    assert(pg_schedule_plan(plan,32,&schedule) && schedule.targets == UINT16_MAX);
    // A slow first target can finish last. Its uncertain playback must
    // suppress only its own level, even with every other slot active.
    for (unsigned i=16;i--;) {
        pg_dispatch_target(plan,&schedule,i,trace_step,&trace,&report);
        assert(trace.play[i] == 1 && trace.adjust[i] == (unsigned)(i!=0));
        assert(report.intensity[i] == (i ? PG_CONFIRMED : PG_BLOCKED));
    }
    plan->rows[15].targets = 1;
    assert(!pg_schedule_plan(plan,32,&schedule) && !schedule.targets);
}

static void full_library(void)
{
    static uint8_t pages[PG_CUE_LIMIT][PG_PAGE_BYTES];
    pg_page_t index[PG_CUE_LIMIT];
    pg_store_t store = {0};
    store.version = 1;
    store.revision = store.count = PG_CUE_LIMIT;
    store.roster = UINT16_MAX;
    pg_output_t rows[PG_CUE_TARGETS-1] = {0};
    pg_plan_t plan;
    for (unsigned i=0; i<PG_CUE_LIMIT; ++i) {
        pg_saved_cue_t *first = store.items + i;
        first->id = i+1;
        first->targets = 1;
        first->playback = PG_CUE_FILE;
        first->name[0] = (char)('A'+i);
        memset(first->file,'a',63);
        first->file[0] = (char)('A'+i);
        memcpy(first->file+59,".scn",5);
        for (unsigned j=0;j<PG_CUE_TARGETS-1;++j) {
            rows[j] = pg_output(first);
            rows[j].targets = (uint16_t)(2u << j);
            rows[j].file[1] = (char)('B'+j);
            rows[j].level = PG_SET;
            rows[j].percent = (uint8_t)i;
            rows[j].level_ms = (uint16_t)(j*1000);
        }
        assert(pg_pack_page(first,store.roster,rows,15,index+i,pages[i],PG_PAGE_BYTES));
        assert(index[i].size == PG_PAGE_BYTES);
    }
    assert(pg_valid_store(&store));
    for (unsigned i=0;i<PG_CUE_LIMIT;++i) {
        assert(pg_unpack_page(store.items+i,store.roster,32,index+i,pages[i],index[i].size,&plan));
        assert(plan.count==16 && plan.id==i+1);
        for (unsigned j=0;j<16;++j) {
            assert(plan.rows[j].targets==(1u<<j));
            assert(plan.rows[j].file[0]=='A'+(int)i);
            if (j) {
                assert(plan.rows[j].file[1]=='A'+(int)j);
                assert(plan.rows[j].percent==i && plan.rows[j].level_ms==(j-1)*1000);
            }
        }
        independent_targets(&plan);
        pages[i][i] ^= 1;
        assert(!pg_unpack_page(store.items+i,store.roster,32,index+i,pages[i],index[i].size,&plan));
        assert(!plan.count && !plan.id);
    }
    pg_saved_cue_t *last = store.items+31;
    assert(!pg_pack_page(last,store.roster,rows,15,index,pages[0],PG_PAGE_BYTES-1));
    for (unsigned i=1;i<15;++i) {
        rows[i]=rows[0];
        rows[i].targets=(uint16_t)(2u<<i);
    }
    assert(pg_pack_page(last,store.roster,rows,15,index,pages[0],PG_PAGE_BYTES));
    assert(index->size==PG_ROW_BYTES && index->targets==0xfffe);
    assert(pg_unpack_page(last,store.roster,32,index,pages[0],index->size,&plan));
    assert(plan.count==2 && plan.rows[1].targets==0xfffe);
    for (size_t n=0;n<index->size;++n)
        assert(!pg_unpack_page(last,store.roster,32,index,pages[0],n,&plan));
    rows[1].level_ms=100;
    assert(pg_pack_page(last,store.roster,rows,15,index,pages[0],PG_PAGE_BYTES));
    assert(pg_unpack_page(last,store.roster,32,index,pages[0],index->size,&plan));
    assert(plan.count==3 && plan.rows[1].targets==0xfffa && plan.rows[2].targets==4);
    rows[1].targets=1;
    assert(!pg_pack_page(last,store.roster,rows,15,index,pages[0],PG_PAGE_BYTES));
}

/* Keep an independent quadratic oracle for the target-overlap rule.
 * Compare the compact mask path against interleaved and sparse stable IDs. */
static bool reference_outputs(const pg_store_t *store, const pg_extras_t *extra)
{
    if (!pg_valid_store(store) || !extra || extra->count > PG_EXTRA_LIMIT) return false;
    for (unsigned i = 0; i < extra->count; ++i) {
        const pg_output_t *a = &extra->rows[i];
        const pg_saved_cue_t *first = pg_resolve(store, PG_WEB, a->id, 0);
        if (!first || !pg_valid_output(a, store->roster) || (first->targets & a->targets)) return false;
        for (unsigned j = 0; j < i; ++j)
            if (a->id == extra->rows[j].id && (a->targets & extra->rows[j].targets)) return false;
    }
    return true;
}

static void compact_validation(void)
{
    pg_store_t store = {.version = 1, .revision = 101, .roster = UINT16_MAX, .count = 4};
    pg_extras_t extra = {.count = PG_EXTRA_LIMIT};
    for (unsigned i = 0; i < store.count; ++i) {
        pg_saved_cue_t *cue = &store.items[i];
        cue->id = 101 - i * 17;
        cue->targets = 1;
        cue->playback = PG_CUE_LIVE;
        cue->name[0] = 'x';
    }
    for (unsigned i = 0; i < extra.count; ++i) {
        pg_output_t *row = &extra.rows[i];
        row->id = store.items[i % store.count].id;
        row->targets = (uint16_t)(2u << (i / store.count));
        row->playback = PG_CUE_BLANK;
    }
    assert(pg_valid_outputs(&store, &extra));
    assert(!pg_valid_output(NULL, store.roster));
    const pg_extras_t original = extra;
    for (unsigned i = 0; i < extra.count; ++i) {
        extra = original;
        for (unsigned j = 0; j < 16; ++j) {
            extra.rows[i].targets = (uint16_t)(1u << j);
            assert(pg_valid_outputs(&store, &extra) == reference_outputs(&store, &extra));
        }
        extra.rows[i].id = 9; /* Unknown stable ID, not an index. */
        assert(!pg_valid_outputs(&store, &extra));
    }
    extra = original;
    extra.rows[0].fade_ms = 60001;
    assert(!pg_valid_outputs(&store, &extra));
    extra = original;
    extra.rows[0].loop = 1;
    assert(!pg_valid_outputs(&store, &extra));
    extra = original;
    extra.rows[0].playback = PG_CUE_NONE;
    assert(!pg_valid_outputs(&store, &extra));
    extra.rows[0].level = PG_SET;
    extra.rows[0].percent = 100;
    extra.rows[0].level_ms = 60000;
    assert(pg_valid_outputs(&store, &extra));
    extra.rows[0].percent = 101;
    assert(!pg_valid_outputs(&store, &extra));
    extra = original;
    extra.rows[0].level = PG_RELEASE;
    extra.rows[0].percent = 1;
    assert(!pg_valid_outputs(&store, &extra));
    extra = original;
    extra.rows[0].playback = PG_CUE_FILE;
    memset(extra.rows[0].file, 'x', sizeof(extra.rows[0].file));
    assert(!pg_valid_outputs(&store, &extra));
    extra.rows[0].file[sizeof(extra.rows[0].file)-1] = 0;
    assert(pg_valid_outputs(&store, &extra));
    extra.count++;
    assert(!pg_valid_outputs(&store, &extra));
}

int main(void)
{
    compact_validation();
    full_library();
    multi_controller();
    pg_store_t a = {0}, b;
    a.version = a.revision = 1;
    a.roster = 3;
    pg_saved_cue_t row = {0};
    row.targets = 3;
    memcpy(row.name, "Front", 6);
    row.playback = PG_CUE_LIVE;
    row.level = PG_SET;
    row.percent = 25;
    row.confirm = 1;
    row.device = 0x1223344556677889ULL;
    assert(!pg_prepare_store(&a, &b, 1, 0, &row)); /* no event */
    row.event = 1;
    assert(!pg_prepare_store(&a, &a, 1, 0, &row));
    for (uint8_t i = 1; i <= PG_CUE_LIMIT; ++i) {
        row.osc = i;
        row.event = i;
        assert(pg_prepare_store(&a, &b, i, 0, &row));
        assert(a.count == i-1 && b.count == i && b.revision == (unsigned)i+1);
        // Simulated loss before publication must leave the previous snapshot runnable.
        assert(!pg_resolve(&a, PG_WEB, b.revision, 0));
        a = b;
    }
    assert(!pg_prepare_store(&a, &b, 33, 0, &row));
    assert(!pg_prepare_store(&a, &b, 32, 33, NULL));
    assert(!pg_prepare_store(&a, &b, 33, 1, NULL));
    assert(!pg_prepare_store(&a, &b, 33, 2, &row)); /* duplicate */
    row.osc = 0;
    assert(!pg_prepare_store(&a, &b, 33, 2, &row)); /* learned collision */
    const pg_saved_cue_t *end = pg_resolve(&a, PG_OSC, 32, 0);
    assert(end && end == pg_resolve(&a, PG_ZIGBEE, 32, row.device));
    assert(!pg_resolve(&a, PG_ZIGBEE, 32, row.device+1));
    assert(end == pg_resolve(&a, PG_TOUCH, 33, 0));
    pg_report_t report;
    assert(pg_run_saved(end, a.roster, a.revision, step, NULL, &report));
    assert(calls == 3 && report.intensity[0] == PG_BLOCKED && report.intensity[1] == PG_CONFIRMED);
    assert(pg_prepare_store(&a, &b, 33, 2, NULL));
    assert(!pg_resolve(&b, PG_OSC, 1, 0));
    assert(pg_resolve(&b, PG_OSC, 32, 0)->id == 33);
    row.event = row.osc = 1;
    assert(pg_prepare_store(&b, &a, 34, 0, &row));
    assert(!pg_resolve(&a, PG_WEB, 2, 0));
    assert(pg_resolve(&a, PG_OSC, 1, 0)->id == 35);
    row.percent = 101;
    assert(!pg_prepare_store(&a, &b, 35, 35, &row));
    row.percent = 0;
    row.targets = 4;
    assert(!pg_prepare_store(&a, &b, 35, 35, &row));
    row.targets = 1;
    row.playback = PG_CUE_FILE;
    assert(!pg_prepare_store(&a, &b, 35, 35, &row));
    memcpy(row.file, "show.scn", 9);
    assert(pg_prepare_store(&a, &b, 35, 35, &row));
    b.items[0].id = b.items[1].id;
    assert(!pg_valid_store(&b));
    /* Near-full snapshots must reject truncated or incompatible flash records. */
    b = a;
    b.count = PG_CUE_LIMIT + 1;
    assert(!pg_valid_store(&b) && !pg_resolve(&b, PG_WEB, 2, 0));
    b = a;
    b.version++;
    assert(!pg_valid_store(&b));
    b = a;
    memset(b.items[1].name, 'a', sizeof(b.items[1].name));
    assert(!pg_valid_store(&b));
    b = a;
    b.items[1].level = PG_RELEASE;
    assert(!pg_valid_store(&b));
    b = a;
    b.items[1].fade_ms = 60001;
    assert(!pg_valid_store(&b));
    b = a;
    b.items[1].playback = PG_CUE_NONE;
    b.items[1].level = PG_KEEP;
    b.items[1].percent = 0;
    assert(!pg_valid_store(&b));
    b = a;
    b.items[1].osc = PG_CUE_LIMIT + 1;
    assert(!pg_valid_store(&b));
    a.revision = UINT32_MAX;
    assert(!pg_prepare_store(&a, &b, UINT32_MAX, 35, NULL));
    return 0;
}
