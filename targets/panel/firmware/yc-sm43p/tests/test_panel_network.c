#include <assert.h>
#include <stdio.h>
#include "../main/panel_network.h"

static const panel_network_settings_t automatic = {.automatic = true};
static const panel_network_settings_t fixed = {
    .address = 0xc000020a, .mask = 0xffffff00, .gateway = 0xc0000201, .dns = 0xc633640a,
};

typedef struct {
    uint64_t now, read_delay, apply_delay;
    unsigned generation, applies, reads, saves;
    bool apply_fails, restore_fails, read_fails, conflict;
    panel_network_save_t saved;
    panel_network_settings_t active;
} fixture_t;

static uint64_t now_ms(void *context) { return ((fixture_t *)context)->now; }
static bool authorized(void *context, unsigned generation)
{
    return ((fixture_t *)context)->generation == generation;
}
static bool eligible(void *context, const panel_network_settings_t *settings)
{
    return settings->automatic || !((fixture_t *)context)->conflict;
}
static bool apply(void *context, const panel_network_settings_t *settings)
{
    fixture_t *fixture = context;
    ++fixture->applies;
    fixture->now += fixture->apply_delay;
    if (settings->automatic && fixture->restore_fails) return false;
    fixture->active = *settings;
    return settings->automatic || !fixture->apply_fails;
}
static bool matches(void *context, const panel_network_settings_t *settings)
{
    fixture_t *fixture = context;
    ++fixture->reads;
    fixture->now += fixture->read_delay;
    return !fixture->read_fails && fixture->active.automatic == settings->automatic &&
        fixture->active.address == settings->address && fixture->active.mask == settings->mask &&
        fixture->active.gateway == settings->gateway && fixture->active.dns == settings->dns;
}
static panel_network_save_t save(void *context, unsigned generation, uint64_t started_ms,
                                 const panel_network_settings_t *settings)
{
    fixture_t *fixture = context;
    ++fixture->saves;
    assert(authorized(fixture, generation));
    assert(fixture->now >= started_ms && fixture->now - started_ms < PANEL_NETWORK_TRIAL_MS);
    assert(settings->address == fixed.address);
    return fixture->saved;
}

static void validation(void)
{
    uint32_t address = 0;
    assert(panel_network_parse_ipv4("192.0.2.10", &address) && address == fixed.address);
    assert(panel_network_parse_ipv4("255.255.255.255", &address) && address == UINT32_MAX);
    const char *const bad[] = {"", "192.00.2.10", "192.0.2", "256.0.2.10", "192.0.2.10\n",
        "192.0.2.10.1", "192.0..10", " 192.0.2.10", "192.0.2.-1"};
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        assert(!panel_network_parse_ipv4(bad[i], &address) && address == UINT32_MAX);
    }
    assert(panel_network_valid(&automatic));
    assert(!panel_network_valid(&(panel_network_settings_t){.automatic = true, .mask = fixed.mask}));
    assert(panel_network_valid(&fixed));
    panel_network_settings_t candidate = fixed;
    candidate.mask = 0xff00ff00;
    assert(!panel_network_valid(&candidate));
    candidate = fixed;
    candidate.gateway = 0;
    assert(!panel_network_valid(&candidate));
    candidate.dns = 0xc0000202;
    assert(panel_network_valid(&candidate));
    candidate.dns = fixed.address;
    assert(!panel_network_valid(&candidate));
    candidate = (panel_network_settings_t){.address = 0xa9fe0201, .mask = 0xffff0000, .dns = 0xa9fe0202};
    assert(panel_network_valid(&candidate));
    candidate.address = 0xa9fe0001;
    assert(!panel_network_valid(&candidate));
    candidate = (panel_network_settings_t){.address = 0x0a010237, .mask = 0xffffff00};
    assert(panel_network_valid(&candidate));
    const uint32_t rejected[] = {0, 0x7f000001, 0xe0000001, 0xffffffff, 0x0a010200, 0x0a0102ff};
    for (size_t i = 0; i < sizeof(rejected) / sizeof(rejected[0]); ++i) {
        candidate.address = rejected[i];
        assert(!panel_network_valid(&candidate));
    }
}

static void restoring_static(void)
{
    fixture_t fixture = {.now = 100, .generation = 7, .active = automatic, .read_fails = true};
    const panel_network_ops_t ops = {
        .context = &fixture, .now_ms = now_ms, .authorized = authorized, .eligible = eligible,
        .apply = apply, .matches = matches, .save = save,
    };
    panel_network_t state = {.confirmed = fixed, .trial = automatic, .phase = PANEL_NETWORK_TRIAL};
    assert(!panel_network_restore(&state, &ops) && state.phase == PANEL_NETWORK_RESTORING);
    assert(fixture.applies == 1 && !fixture.saves);
    panel_network_poll(&state, &ops);
    assert(state.phase == PANEL_NETWORK_RESTORING && fixture.applies == 1);
    fixture.read_fails = false;
    panel_network_poll(&state, &ops);
    assert(state.phase == PANEL_NETWORK_READY && !fixture.saves);
    fixture.read_fails = true;
    state.phase = PANEL_NETWORK_STORAGE_UNKNOWN_RESTORE_REQUIRED;
    assert(!panel_network_restore(&state, &ops) && state.phase == PANEL_NETWORK_STORAGE_UNKNOWN_RESTORING);
    fixture.read_fails = false;
    panel_network_poll(&state, &ops);
    assert(state.phase == PANEL_NETWORK_STORAGE_UNKNOWN && fixture.applies == 2);
    state.phase = PANEL_NETWORK_STORAGE_UNKNOWN_RESTORE_REQUIRED;
    fixture.read_fails = true;
    assert(!panel_network_restore(&state, &ops));
    fixture.read_fails = false;
    fixture.read_delay = PANEL_NETWORK_TRIAL_MS;
    panel_network_poll(&state, &ops);
    assert(state.phase == PANEL_NETWORK_STORAGE_UNKNOWN_RESTORE_REQUIRED && fixture.applies == 3 && !fixture.saves);
    puts("Static restoration stays pending until ACD/interface readback and preserves storage uncertainty and deadlines.");
}

int main(void)
{
    validation();
    restoring_static();
    fixture_t fixture = {.now = 100, .generation = 7, .active = automatic};
    const panel_network_ops_t ops = {
        .context = &fixture, .now_ms = now_ms, .authorized = authorized, .eligible = eligible,
        .apply = apply, .matches = matches, .save = save,
    };
    panel_network_t state = {.confirmed = automatic};
    assert(!panel_network_begin(&state, &automatic, 7, &ops) && !fixture.applies);
    assert(!panel_network_begin(&state, &fixed, 6, &ops));
    fixture.conflict = true;
    assert(!panel_network_begin(&state, &fixed, 7, &ops) && !fixture.applies);
    fixture.conflict = false;
    assert(panel_network_begin(&state, &fixed, 7, &ops));
    assert(!panel_network_begin(&state, &fixed, 7, &ops));
    fixture.read_fails = true;
    assert(!panel_network_keep(&state, &ops) && !fixture.saves && state.phase == PANEL_NETWORK_TRIAL);
    fixture.read_fails = false;
    fixture.read_delay = PANEL_NETWORK_TRIAL_MS;
    assert(!panel_network_keep(&state, &ops) && !fixture.saves);
    assert(state.phase == PANEL_NETWORK_READY && fixture.active.automatic);
    fixture.read_delay = 0;
    assert(panel_network_begin(&state, &fixed, 7, &ops));
    --fixture.now;
    panel_network_poll(&state, &ops);
    assert(state.phase == PANEL_NETWORK_READY && fixture.active.automatic);
    assert(panel_network_begin(&state, &fixed, 7, &ops));
    fixture.now += PANEL_NETWORK_TRIAL_MS - 1;
    panel_network_poll(&state, &ops);
    assert(state.phase == PANEL_NETWORK_TRIAL);
    ++fixture.now;
    panel_network_poll(&state, &ops);
    assert(state.phase == PANEL_NETWORK_READY && fixture.active.automatic);
    fixture.apply_delay = PANEL_NETWORK_TRIAL_MS;
    assert(!panel_network_begin(&state, &fixed, 7, &ops) && fixture.active.automatic);
    assert(state.phase == PANEL_NETWORK_RESTORE_REQUIRED); /* Late restore is not reported complete. */
    fixture.apply_delay = 0;
    assert(panel_network_restore(&state, &ops) && state.phase == PANEL_NETWORK_READY);
    fixture.apply_fails = fixture.restore_fails = true;
    assert(!panel_network_begin(&state, &fixed, 7, &ops));
    assert(state.phase == PANEL_NETWORK_RESTORE_REQUIRED && !fixture.active.automatic);
    const unsigned before = fixture.applies;
    panel_network_poll(&state, &ops);
    assert(fixture.applies == before);
    fixture.apply_fails = fixture.restore_fails = false;
    assert(panel_network_restore(&state, &ops) && state.phase == PANEL_NETWORK_READY);
    assert(panel_network_begin(&state, &fixed, 7, &ops));
    fixture.generation = 8;
    panel_network_poll(&state, &ops);
    assert(state.phase == PANEL_NETWORK_READY && fixture.active.automatic && !fixture.saves);
    assert(panel_network_begin(&state, &fixed, 8, &ops));
    fixture.conflict = true;
    assert(!panel_network_keep(&state, &ops) && state.phase == PANEL_NETWORK_READY);
    fixture.conflict = false;
    assert(panel_network_begin(&state, &fixed, 8, &ops));
    fixture.saved = PANEL_NETWORK_SAVE_REFUSED;
    assert(!panel_network_keep(&state, &ops) && state.phase == PANEL_NETWORK_READY && fixture.active.automatic);
    assert(panel_network_begin(&state, &fixed, 8, &ops));
    fixture.saved = PANEL_NETWORK_SAVED;
    assert(panel_network_keep(&state, &ops) && state.confirmed.address == fixed.address);
    assert(panel_network_begin(&state, &automatic, 8, &ops));
    assert(panel_network_restore(&state, &ops) && fixture.active.address == fixed.address);
    state.confirmed = automatic;
    fixture.active = automatic;
    assert(panel_network_begin(&state, &fixed, 8, &ops));
    fixture.saved = PANEL_NETWORK_SAVE_UNKNOWN;
    fixture.restore_fails = true;
    assert(!panel_network_keep(&state, &ops) && state.phase == PANEL_NETWORK_STORAGE_UNKNOWN_RESTORE_REQUIRED);
    fixture.restore_fails = false;
    assert(panel_network_restore(&state, &ops) && state.phase == PANEL_NETWORK_STORAGE_UNKNOWN && fixture.active.automatic);
    assert(!panel_network_begin(&state, &fixed, 8, &ops));
    puts("Panel IPv4 validation and authorized trial, readback, expiry, rollback and uncertain storage passed.");
}
