#include "panel_network.h"
#include <stdatomic.h>

static atomic_flag network_lease = ATOMIC_FLAG_INIT;
static atomic_uint ethernet_observation;
static atomic_uint demo_state;

unsigned panel_demo_state(void) { return atomic_load(&demo_state); }

void panel_demo_set(bool enabled)
{
    const unsigned previous = panel_demo_state();
    if (((previous & 1u) != 0) != enabled)
        atomic_store(&demo_state, ((previous + 2u) & ~1u) | (enabled ? 1u : 0u));
}

void panel_ethernet_publish(panel_ethernet_report_t phase)
{
    const unsigned previous = atomic_load(&ethernet_observation);
    atomic_store(&ethernet_observation, ((previous + 8u) & ~7u) | (unsigned)phase);
}

panel_ethernet_observation_t panel_ethernet_observe(void)
{
    const unsigned value = atomic_load(&ethernet_observation);
    return (panel_ethernet_observation_t){.version = value >> 3, .phase = value & 7u};
}

bool panel_network_reserve(void)
{
    return !atomic_flag_test_and_set(&network_lease);
}

void panel_network_release(void)
{
    atomic_flag_clear(&network_lease);
}

bool panel_network_parse_ipv4(const char *text, uint32_t *address)
{
    uint32_t parsed = 0;
    for (unsigned part = 0; part < 4; ++part) {
        if (*text < '0' || *text > '9') return false;
        if (*text == '0' && text[1] >= '0' && text[1] <= '9') return false;
        unsigned value = 0;
        do {
            value = value * 10 + (unsigned)(*text++ - '0');
            if (value > 255) return false;
        } while (*text >= '0' && *text <= '9');
        if (*text != (part == 3 ? '\0' : '.')) return false;
        if (part < 3) ++text;
        parsed = (parsed << 8) | value;
    }
    *address = parsed;
    return true;
}

static bool unicast(uint32_t address)
{
    const unsigned first = address >> 24;
    return first > 0 && first < 224 && first != 127;
}

static bool link_local(uint32_t address)
{
    return (address >> 16) == 0xa9fe;
}

static bool usable_host(uint32_t address)
{
    const unsigned third = (address >> 8) & 255;
    return unicast(address) && (!link_local(address) || (third != 0 && third != 255));
}

bool panel_network_valid_field(unsigned field,uint32_t value)
{
    if(field==1){const uint32_t host_mask=~value;return value && host_mask>=3 && !(host_mask & (host_mask+1));}
    if(field==2)return unicast(value) && !link_local(value);
    return (field==0 || field==3) && usable_host(value);
}

bool panel_network_valid(const panel_network_settings_t *settings)
{
    if (settings->automatic) {
        return !settings->address && !settings->mask && !settings->gateway && !settings->dns;
    }
    const uint32_t address = settings->address, mask = settings->mask, host_mask = ~mask;
    if (!panel_network_valid_field(0,address) || !panel_network_valid_field(1,mask)) return false;
    const uint32_t subnet = address & mask, broadcast = subnet | host_mask;
    if (address == subnet || address == broadcast) return false;
    const uint32_t gateway = settings->gateway, dns = settings->dns;
    if (link_local(address) && (mask != 0xffff0000 || gateway)) return false;
    if (gateway && (!unicast(gateway) || link_local(gateway) || (gateway & mask) != subnet || gateway == address ||
                    gateway == subnet || gateway == broadcast)) return false;
    return !dns || (usable_host(dns) && (!link_local(dns) || link_local(address)) &&
                    dns != address && dns != subnet && dns != broadcast &&
                    ((dns & mask) == subnet || gateway));
}

static bool trial_authorized(const panel_network_t *state, const panel_network_ops_t *ops)
{
    if (!ops->eligible(ops->context, &state->trial) || !ops->authorized(ops->context, state->generation)) return false;
    const uint64_t now = ops->now_ms(ops->context);
    return now >= state->started_ms && now - state->started_ms < PANEL_NETWORK_TRIAL_MS;
}

bool panel_network_restore(panel_network_t *state, const panel_network_ops_t *ops)
{
    if (state->phase == PANEL_NETWORK_READY || state->phase == PANEL_NETWORK_STORAGE_UNKNOWN) return false;
    const bool uncertain = state->phase == PANEL_NETWORK_STORAGE_UNKNOWN_RESTORE_REQUIRED ||
        state->phase == PANEL_NETWORK_STORAGE_UNKNOWN_RESTORING;
    state->restore_started_ms = ops->now_ms(ops->context);
    if (!ops->apply(ops->context, &state->confirmed)) {
        state->phase = uncertain ? PANEL_NETWORK_STORAGE_UNKNOWN_RESTORE_REQUIRED : PANEL_NETWORK_RESTORE_REQUIRED;
        return false;
    }
    /* Automatic policy is restored when its client restarts. A fixed address
     * must finish ACD and match the real interface before restoration is done. */
    const bool restored = state->confirmed.automatic || ops->matches(ops->context, &state->confirmed);
    const uint64_t now = ops->now_ms(ops->context);
    if (now < state->restore_started_ms || now - state->restore_started_ms >= PANEL_NETWORK_TRIAL_MS) {
        state->phase = uncertain ? PANEL_NETWORK_STORAGE_UNKNOWN_RESTORE_REQUIRED : PANEL_NETWORK_RESTORE_REQUIRED;
        return false;
    }
    state->phase = restored ? (uncertain ? PANEL_NETWORK_STORAGE_UNKNOWN : PANEL_NETWORK_READY) :
        (uncertain ? PANEL_NETWORK_STORAGE_UNKNOWN_RESTORING : PANEL_NETWORK_RESTORING);
    return restored;
}

bool panel_network_begin(panel_network_t *state, const panel_network_settings_t *settings,
                         unsigned generation, const panel_network_ops_t *ops)
{
    const panel_network_settings_t *confirmed = &state->confirmed;
    if (state->phase != PANEL_NETWORK_READY || !generation || !panel_network_valid(settings) ||
        (settings->automatic == confirmed->automatic && settings->address == confirmed->address &&
         settings->mask == confirmed->mask && settings->gateway == confirmed->gateway &&
         settings->dns == confirmed->dns) ||
        !ops->eligible(ops->context, settings) || !ops->authorized(ops->context, generation)) return false;
    state->trial = *settings;
    state->generation = generation;
    state->started_ms = ops->now_ms(ops->context);
    state->phase = PANEL_NETWORK_TRIAL;
    if (ops->apply(ops->context, &state->trial) && trial_authorized(state, ops)) return true;
    panel_network_restore(state, ops);
    return false;
}

bool panel_network_keep(panel_network_t *state, const panel_network_ops_t *ops)
{
    if (state->phase != PANEL_NETWORK_TRIAL) return false;
    if (!trial_authorized(state, ops)) {
        panel_network_restore(state, ops);
        return false;
    }
    const bool matches = ops->matches(ops->context, &state->trial);
    if (!trial_authorized(state, ops)) {
        panel_network_restore(state, ops);
        return false;
    }
    if (!matches) return false;
    switch (ops->save(ops->context, state->generation, state->started_ms, &state->trial)) {
    case PANEL_NETWORK_SAVED:
        state->confirmed = state->trial;
        state->phase = PANEL_NETWORK_READY;
        return true;
    case PANEL_NETWORK_SAVE_REFUSED:
        break;
    case PANEL_NETWORK_SAVE_UNKNOWN:
        state->phase = PANEL_NETWORK_STORAGE_UNKNOWN_RESTORE_REQUIRED;
        break;
    }
    panel_network_restore(state, ops);
    return false;
}

void panel_network_poll(panel_network_t *state, const panel_network_ops_t *ops)
{
    if (state->phase == PANEL_NETWORK_TRIAL && !trial_authorized(state, ops)) panel_network_restore(state, ops);
    if (state->phase != PANEL_NETWORK_RESTORING && state->phase != PANEL_NETWORK_STORAGE_UNKNOWN_RESTORING) return;
    const bool uncertain = state->phase == PANEL_NETWORK_STORAGE_UNKNOWN_RESTORING;
    const bool matches = ops->matches(ops->context, &state->confirmed);
    const uint64_t now = ops->now_ms(ops->context);
    if (now < state->restore_started_ms || now - state->restore_started_ms >= PANEL_NETWORK_TRIAL_MS)
        state->phase = uncertain ? PANEL_NETWORK_STORAGE_UNKNOWN_RESTORE_REQUIRED : PANEL_NETWORK_RESTORE_REQUIRED;
    else if (matches) state->phase = uncertain ? PANEL_NETWORK_STORAGE_UNKNOWN : PANEL_NETWORK_READY;
}
