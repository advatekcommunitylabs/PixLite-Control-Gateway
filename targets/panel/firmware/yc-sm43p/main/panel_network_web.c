#include "panel_network_web.h"
#include <stdatomic.h>
#include <string.h>

static atomic_bool available;
static atomic_flag lock = ATOMIC_FLAG_INIT;
static struct {
    panel_network_web_command_t command;
    panel_network_web_snapshot_t snapshot;
    uint64_t offered_ms, started_ms;
    bool pending, committed;
} mailbox;

static bool token_valid(const char *token)
{
    for (unsigned i = 0; i < 32; ++i)
        if (!((token[i] >= '0' && token[i] <= '9') || (token[i] >= 'a' && token[i] <= 'f'))) return false;
    return token[32] == '\0';
}

static bool terminal(panel_network_web_phase_t phase)
{
    return phase == PANEL_WEB_NONE || phase == PANEL_WEB_KEPT ||
        phase == PANEL_WEB_RESTORED || phase == PANEL_WEB_REFUSED;
}

static void discard(void)
{
    if (mailbox.command.operation == PANEL_WEB_APPLY) mailbox.snapshot.phase = PANEL_WEB_REFUSED;
    mailbox.pending = mailbox.committed = false;
}

static void expire(uint64_t now)
{
    if (mailbox.pending && (now < mailbox.offered_ms || now - mailbox.offered_ms >= PANEL_NETWORK_WEB_COMMAND_MS))
        discard();
}

void panel_network_web_start(void) { atomic_store(&available, true); }
bool panel_network_web_available(void) { return atomic_load(&available); }

bool panel_network_web_offer(const panel_network_web_command_t *command, uint64_t now)
{
    if (!panel_network_web_available() || !command->generation || !command->revision || !token_valid(command->token) ||
        (command->operation < PANEL_WEB_APPLY || command->operation > PANEL_WEB_RESTORE) || atomic_flag_test_and_set(&lock)) return false;
    expire(now);
    bool accepted = !mailbox.pending;
    if (command->operation == PANEL_WEB_APPLY) {
        accepted = accepted && terminal(mailbox.snapshot.phase) && panel_network_valid(&command->settings);
    } else {
        accepted = accepted && !strcmp(command->token, mailbox.snapshot.trial.token) &&
            command->generation == mailbox.snapshot.trial.generation &&
            command->revision == mailbox.snapshot.trial.revision &&
            (mailbox.snapshot.phase == PANEL_WEB_TRIAL ||
             (command->operation == PANEL_WEB_RESTORE && mailbox.snapshot.phase == PANEL_WEB_RECOVERY));
    }
    if (accepted) {
        mailbox.command = *command;
        mailbox.offered_ms = now;
        mailbox.pending = true;
        mailbox.committed = false;
        if (command->operation == PANEL_WEB_APPLY) {
            mailbox.snapshot = (panel_network_web_snapshot_t){.phase = PANEL_WEB_QUEUED, .trial = *command};
            mailbox.started_ms = 0;
        }
    }
    atomic_flag_clear(&lock);
    return accepted;
}

bool panel_network_web_commit(const char *token, bool delivered, uint64_t now)
{
    if (!token_valid(token) || atomic_flag_test_and_set(&lock)) return false;
    expire(now);
    const bool matches = mailbox.pending && !strcmp(token, mailbox.command.token);
    if (matches) {
        if (delivered) mailbox.committed = true;
        else discard();
    }
    atomic_flag_clear(&lock);
    return matches && delivered;
}

bool panel_network_web_take(uint64_t now, panel_network_web_command_t *command)
{
    if (atomic_flag_test_and_set(&lock)) return false;
    expire(now);
    const bool ready = mailbox.pending && mailbox.committed;
    if (ready) {
        *command = mailbox.command;
        mailbox.pending = mailbox.committed = false;
    }
    atomic_flag_clear(&lock);
    return ready;
}

bool panel_network_web_publish(const char *token, panel_network_web_phase_t phase, uint64_t started)
{
    if (!token_valid(token) || phase <= PANEL_WEB_NONE || phase > PANEL_WEB_RECOVERY ||
        atomic_flag_test_and_set(&lock)) return false;
    const bool matches = !strcmp(token, mailbox.snapshot.trial.token);
    if (matches) {
        mailbox.snapshot.phase = phase;
        mailbox.started_ms = started;
    }
    atomic_flag_clear(&lock);
    return matches;
}

bool panel_network_web_read(unsigned generation, uint64_t now, panel_network_web_snapshot_t *snapshot)
{
    if (!generation || atomic_flag_test_and_set(&lock)) return false;
    expire(now);
    const bool same_generation = generation == mailbox.snapshot.trial.generation;
    const bool allowed = same_generation || terminal(mailbox.snapshot.phase);
    if (allowed) {
        /* New credentials can use an idle service without inheriting an old
         * session's token or candidate. Active old sessions still refuse. */
        *snapshot = same_generation ? mailbox.snapshot : (panel_network_web_snapshot_t){0};
        snapshot->remaining_ms = snapshot->phase == PANEL_WEB_TRIAL && now >= mailbox.started_ms &&
            now - mailbox.started_ms < PANEL_NETWORK_TRIAL_MS ?
            (uint32_t)(PANEL_NETWORK_TRIAL_MS - (now - mailbox.started_ms)) : 0;
    }
    atomic_flag_clear(&lock);
    return allowed;
}
