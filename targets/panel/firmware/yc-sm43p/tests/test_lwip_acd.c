#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "lwip/acd.h"

struct netif *netif_list;
static unsigned probes, announcements, ready, declined, restarted;
static bool transmit_fails;
static struct netif wired;
static struct acd client;
static ip4_addr_t address;

err_t etharp_acd_probe(struct netif *netif, const ip4_addr_t *ip)
{
    assert(netif == &wired && ip4_addr_eq(ip, &address));
    ++probes;
    return transmit_fails ? ERR_MEM : ERR_OK;
}

err_t etharp_acd_announce(struct netif *netif, const ip4_addr_t *ip)
{
    assert(netif == &wired && ip4_addr_eq(ip, &address));
    ++announcements;
    return transmit_fails ? ERR_MEM : ERR_OK;
}

static void result(struct netif *netif, acd_callback_enum_t state)
{
    assert(netif == &wired);
    if (state == ACD_IP_OK) ++ready;
    else if (state == ACD_DECLINE) ++declined;
    else { assert(state == ACD_RESTART_CLIENT); ++restarted; }
}

static void ticks(unsigned count) { while (count--) acd_tmr(); }

static void arp(bool own, bool probing)
{
    struct etharp_hdr packet = {0};
    ip4_addr_t source = probing ? (ip4_addr_t){0} : address;
    IPADDR_WORDALIGNED_COPY_FROM_IP4_ADDR_T(&packet.sipaddr, &source);
    IPADDR_WORDALIGNED_COPY_FROM_IP4_ADDR_T(&packet.dipaddr, &address);
    memcpy(packet.shwaddr.addr, wired.hwaddr, sizeof(packet.shwaddr.addr));
    if (!own) packet.shwaddr.addr[5] ^= 1;
    acd_arp_reply(&wired, &packet);
}

int main(void)
{
    netif_list = &wired;
    wired.hwaddr_len = 6;
    wired.hwaddr[0] = 2;
    IP4_ADDR(&address, 192, 0, 2, 55);
    assert(acd_add(&wired, &client, result) == ERR_OK);
    assert(acd_start(&wired, &client, address) == ERR_OK);
    arp(true, true);
    assert(!declined && !restarted); /* Reflected own probes are not competing hosts. */
    arp(false, true);
    assert(declined == 1 && restarted == 1 && client.state == ACD_STATE_OFF);
    assert(!probes && !announcements && !ready);
    assert(acd_start(&wired, &client, address) == ERR_OK);
    ticks(100);
    assert(probes == PROBE_NUM && announcements == ANNOUNCE_NUM && ready == 1);
    assert(client.state == ACD_STATE_ONGOING && !client.num_conflicts);
    arp(true, false);
    assert(announcements == ANNOUNCE_NUM && declined == 1);
    arp(false, false);
    assert(announcements == ANNOUNCE_NUM + 1 && declined == 1);
    arp(false, false);
    assert(declined == 2 && restarted == 2 && client.state == ACD_STATE_OFF);
    assert(acd_start(&wired, &client, address) == ERR_OK);
    ticks(100);
    acd_network_changed_link_down(&wired);
    assert(client.state == ACD_STATE_OFF);
    assert(acd_start(&wired, &client, address) == ERR_OK);
    ticks(100);
    assert(ready == 3);
    arp(false, false);
    const unsigned before = declined;
    ticks(DEFEND_INTERVAL * 1000 / ACD_TMR_INTERVAL);
    arp(false, false);
    assert(declined == before); /* A spaced conflict is defended again. */
    acd_stop(&client);
    memset(&client, 0, sizeof(client));
    wired.acd_list = NULL;
    assert(acd_add(&wired, &client, result) == ERR_OK);
    for (unsigned i = 0; i < MAX_CONFLICTS; ++i) {
        assert(acd_start(&wired, &client, address) == ERR_OK);
        arp(false, true);
    }
    assert(client.state == ACD_STATE_RATE_LIMIT && client.num_conflicts == MAX_CONFLICTS);
    const unsigned before_restart = restarted, before_probe = probes;
    ticks(RATE_LIMIT_INTERVAL * 1000 / ACD_TMR_INTERVAL - 1);
    assert(restarted == before_restart && probes == before_probe);
    ticks(1);
    assert(restarted == before_restart + 1 && client.state == ACD_STATE_OFF);
    /* Preserve evidence for the SDK behavior that the production link
     * wrappers close: this timer still reports IP_OK when transmission fails. */
    transmit_fails = true;
    const unsigned ready_before_failed_tx = ready;
    assert(acd_start(&wired, &client, address) == ERR_OK);
    ticks(100);
    assert(ready == ready_before_failed_tx + 1);
    acd_remove(&wired, &client);
    assert(!wired.acd_list);
    puts("Pinned lwIP ACD passed competing probes, 3 probes/2 announcements, self-MAC, timed defense, retreat, link stop and rate limiting.");
}
