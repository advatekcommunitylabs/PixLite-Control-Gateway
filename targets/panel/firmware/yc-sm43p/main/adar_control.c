#include "adar_control.h"
#include <stdatomic.h>
#include <string.h>
#include "adar_policy_store.h"
#include "profile_auth.h"
#include "panel_profile.h"

static atomic_flag lock = ATOMIC_FLAG_INIT;
static atomic_bool saving, quarantined;
static bool available, supported, active, consumed, done;
static adar_policy_t policy;
static adar_command_t command;
static uint32_t sequence;
static uint16_t outcome;
bool adar_control_supported(void) { return supported; }

bool adar_policy_valid(const adar_policy_t *value)
{
    if (!value || !value->name[0]) return false;
    for (unsigned i = 0; i < sizeof(value->name); ++i) {
        const unsigned char byte = (unsigned char)value->name[i];
        if (!byte) return true;
        if (byte < 32 || byte > 126) return false;
    }
    return false;
}

esp_err_t adar_control_start(bool enabled_build)
{
    supported = enabled_build;
    const esp_err_t result = adar_policy_load(&policy);
    available = result == ESP_OK;
    return result;
}

bool adar_policy_read(adar_policy_t *value)
{
    if (!value || atomic_flag_test_and_set(&lock)) return false;
    const bool ready = available && supported && !atomic_load(&quarantined);
    if (ready) *value = policy;
    atomic_flag_clear(&lock);
    return ready;
}

typedef struct { adar_policy_t before, after; bool uncertain; } policy_save_t;
static esp_err_t save_policy(void *context)
{
    policy_save_t *save = context;
    return adar_policy_store(&save->before, &save->after, &save->uncertain);
}

esp_err_t adar_policy_update(unsigned generation, uint32_t epoch, const adar_policy_t *value)
{
    if (!generation || !adar_policy_valid(value) || atomic_exchange(&saving, true)) return ESP_ERR_INVALID_ARG;
    policy_save_t save;
    esp_err_t result = ESP_ERR_INVALID_STATE;
    if (adar_policy_read(&save.before) && save.before.epoch == epoch && epoch != UINT32_MAX) {
        save.after = *value;
        save.after.epoch = epoch + 1;
        save.uncertain = false;
        result = profile_auth_apply(generation, save_policy, &save);
        /* No I/O occurs under this lock. The caller serializes saves through
         * the shared network lease; retrying lock acquisition is unnecessary. */
        if (!atomic_flag_test_and_set(&lock)) {
            if (result == ESP_OK) policy = save.after;
            else if (save.uncertain) atomic_store(&quarantined, true);
            if (active && !done && (result == ESP_OK || save.uncertain)) {
                done = true; outcome = 2; if (!consumed) active = false;
            }
            atomic_flag_clear(&lock);
        } else { atomic_store(&quarantined, true); result = ESP_ERR_INVALID_STATE; }
    }
    atomic_store(&saving, false);
    return result;
}

bool adar_control_offer(const panel_network_settings_t *settings, unsigned generation,
                        uint32_t revision, uint64_t now, uint32_t *ticket)
{
    if (!settings || !ticket || !generation || !revision || !panel_network_valid(settings) ||
        atomic_flag_test_and_set(&lock)) return false;
    const bool accepted = available && supported && policy.enabled && !active && !atomic_load(&quarantined) &&
        sequence != UINT32_MAX && !atomic_load(&saving);
    if (accepted) {
        command = (adar_command_t){.settings = *settings, .generation = generation, .revision = revision,
            .epoch = policy.epoch, .ticket = ++sequence, .offered_ms = now};
        active = true; consumed = done = false;
        *ticket = command.ticket;
    }
    atomic_flag_clear(&lock);
    return accepted;
}

bool adar_control_take(uint64_t now, adar_command_t *value)
{
    if (!value || atomic_flag_test_and_set(&lock)) return false;
    bool ready = active && !done && !consumed;
    if (ready && (now < command.offered_ms || now - command.offered_ms >= 5000)) {
        done = true; outcome = 2; active = false; ready = false;
    }
    if (ready) { *value = command; consumed = true; }
    atomic_flag_clear(&lock);
    return ready;
}

bool adar_control_authorized(uint32_t ticket)
{
    const unsigned generation = profile_auth_generation();
    const uint32_t revision = panel_profile_revision();
    if (atomic_flag_test_and_set(&lock)) return false;
    const bool allowed = available && !atomic_load(&quarantined) && policy.enabled && active && !done && command.ticket == ticket &&
        command.epoch == policy.epoch && command.generation == generation && command.revision == revision;
    atomic_flag_clear(&lock);
    return allowed;
}

bool adar_control_finish(uint32_t ticket, uint16_t result)
{
    if ((result != 0 && result != 1 && result != 2) || atomic_flag_test_and_set(&lock)) return false;
    const bool matches = active && command.ticket == ticket;
    if (matches && !done) { done = true; outcome = result; }
    atomic_flag_clear(&lock);
    return matches;
}

bool adar_control_result(uint32_t ticket, uint16_t *result)
{
    if (!result || atomic_flag_test_and_set(&lock)) return false;
    const bool ready = done && ticket && command.ticket == ticket;
    if (ready) *result = outcome;
    atomic_flag_clear(&lock);
    return ready;
}

bool adar_control_release(uint32_t ticket)
{
    if (atomic_flag_test_and_set(&lock)) return false;
    const bool matches = done && command.ticket == ticket;
    if (matches) active = false;
    atomic_flag_clear(&lock);
    return matches;
}
