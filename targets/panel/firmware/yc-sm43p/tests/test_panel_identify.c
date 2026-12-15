#include <assert.h>
#include <stdio.h>
#include "../main/panel_identify.h"

int main(void)
{
    uint32_t elapsed = 99;
    assert(!panel_identify_offer(1, 7, 0));
    panel_identify_ready();
    assert(!panel_identify_offer(0, 7, 0));
    assert(!panel_identify_offer(1, 0, 0));
    assert(panel_identify_offer(1, 7, 0));
    assert(panel_identify_tick(1, 7, &elapsed) == PANEL_IDENTIFY_IDLE);
    assert(!panel_identify_commit(2, true, 1));
    assert(panel_identify_commit(1, false, 1) == false);
    assert(panel_identify_tick(2, 7, &elapsed) == PANEL_IDENTIFY_IDLE);
    assert(panel_identify_offer(2, 7, 10));
    assert(panel_identify_commit(2, true, 11));
    assert(panel_identify_tick(12, 8, &elapsed) == PANEL_IDENTIFY_IDLE);
    assert(panel_identify_offer(3, 8, 20));
    assert(!panel_identify_commit(3, true, 5020));
    assert(panel_identify_tick(5021, 8, &elapsed) == PANEL_IDENTIFY_IDLE);
    assert(panel_identify_offer(4, 8, 6000));
    assert(panel_identify_commit(4, true, 6001));
    assert(panel_identify_tick(6002, 8, &elapsed) == PANEL_IDENTIFY_ACTIVE && elapsed == 0);
    assert(!panel_identify_offer(5, 9, 7000));
    assert(panel_identify_tick(14001, 9, &elapsed) == PANEL_IDENTIFY_ACTIVE && elapsed == 7999);
    assert(panel_identify_tick(14002, 9, &elapsed) == PANEL_IDENTIFY_IDLE);
    assert(panel_identify_offer(6, 9, 15000));
    assert(panel_identify_commit(6, true, 15001));
    assert(panel_identify_tick(15002, 9, &elapsed) == PANEL_IDENTIFY_ACTIVE);
    assert(panel_identify_tick(15001, 9, &elapsed) == PANEL_IDENTIFY_IDLE);
    assert(panel_identify_offer(7, 9, 16000));
    assert(!panel_identify_commit(7, true, 15999));
    assert(panel_identify_tick(16001, 9, &elapsed) == PANEL_IDENTIFY_IDLE);
    puts("Identify mailbox: response gating, credentials, busy, expiry, clock rollback and no extension passed.");
}
