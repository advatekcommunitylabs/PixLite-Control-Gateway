#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../main/panel_network_web.h"

int main(void)
{
    panel_network_web_command_t command = {
        .operation = PANEL_WEB_APPLY, .generation = 3, .revision = 7,
        .settings = {.automatic = true}, .token = "0123456789abcdef0123456789abcdef",
    }, next;
    panel_network_web_snapshot_t snapshot;
    assert(!panel_network_web_available() && !panel_network_web_offer(&command, 100));
    panel_network_web_start();
    assert(panel_network_web_offer(&command, 100));
    assert(!panel_network_web_offer(&command, 100));
    assert(!panel_network_web_take(101, &next)); /* Response has not completed. */
    assert(!panel_network_web_commit("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", true, 101));
    assert(panel_network_web_commit(command.token, true, 102));
    assert(panel_network_web_take(103, &next) && !memcmp(&command, &next, sizeof(command)));
    assert(!panel_network_web_take(103, &next));
    assert(panel_network_web_publish(command.token, PANEL_WEB_TRIAL, 103));
    assert(!panel_network_web_read(4, 104, &snapshot));
    assert(panel_network_web_read(3, 104, &snapshot) && snapshot.remaining_ms == 119999);
    command.operation = PANEL_WEB_KEEP;
    command.revision = 8;
    assert(!panel_network_web_offer(&command, 104));
    command.revision = 7;
    command.generation = 4;
    assert(!panel_network_web_offer(&command, 104));
    command.generation = 3;
    assert(panel_network_web_offer(&command, 104));
    assert(!panel_network_web_commit(command.token, false, 105));
    assert(!panel_network_web_take(105, &next));
    assert(panel_network_web_read(3, 105, &snapshot) && snapshot.phase == PANEL_WEB_TRIAL);
    assert(panel_network_web_offer(&command, 106));
    assert(!panel_network_web_commit(command.token, true, 5106));
    assert(!panel_network_web_take(5106, &next));
    assert(panel_network_web_offer(&command, 5107));
    assert(panel_network_web_commit(command.token, true, 5108));
    assert(panel_network_web_take(5109, &next) && next.operation == PANEL_WEB_KEEP);
    assert(panel_network_web_publish(command.token, PANEL_WEB_KEPT, 103));
    assert(panel_network_web_read(4, 5110, &snapshot) && snapshot.phase == PANEL_WEB_NONE && !snapshot.trial.token[0]);
    command.operation = PANEL_WEB_APPLY;
    command.token[0] = 'g';
    assert(!panel_network_web_offer(&command, 5200));
    command.token[0] = '0';
    assert(panel_network_web_offer(&command, 5200));
    assert(!panel_network_web_commit(command.token, true, 5199)); /* Backward clock refuses dispatch. */
    assert(!panel_network_web_take(5200, &next));
    assert(panel_network_web_read(3, 5200, &snapshot) && snapshot.phase == PANEL_WEB_REFUSED);
    assert(panel_network_web_offer(&command, 5300));
    assert(panel_network_web_commit(command.token, true, 5301));
    assert(panel_network_web_take(5302, &next));
    assert(panel_network_web_publish(command.token, PANEL_WEB_RECOVERY, 5302));
    assert(!panel_network_web_offer(&command, 5303));
    command.operation = PANEL_WEB_RESTORE;
    assert(panel_network_web_offer(&command, 5303));
    assert(panel_network_web_commit(command.token, true, 5304));
    assert(panel_network_web_take(5305, &next) && next.operation == PANEL_WEB_RESTORE);
    assert(panel_network_web_publish(command.token, PANEL_WEB_RESTORED, 5302));
    puts("Web network mailbox passed response fencing, one-shot dispatch, tokens, generation/revision binding, expiry, cancellation and recovery.");
}
