#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../main/panel_network_eth.h"
#include "esp_err.h"

#define LWIP_AUTOIP 1
#define LWIP_IPV4 1
#define LWIP_ACD 1
#define LWIP_DHCP 1
#define LWIP_NETIF_EXT_STATUS_CALLBACK 1
#define ERR_OK 0
#define ESP_LOGI(...) ((void)0)
typedef int err_t;
#define ESP_IPADDR_TYPE_V4 0
#define ESP_IP_IS_ANY(value) ((value).type == ESP_IPADDR_TYPE_V4 && !(value).u_addr.ip4.addr)
enum { ESP_ERR_ESP_NETIF_DHCP_ALREADY_STARTED = 0x5001, ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED };
typedef enum { ESP_NETIF_DHCP_INIT, ESP_NETIF_DHCP_STARTED, ESP_NETIF_DHCP_STOPPED } esp_netif_dhcp_status_t;
typedef struct { uint32_t addr; } ipv4_t;
typedef struct { ipv4_t ip, netmask, gw; } esp_netif_ip_info_t;
typedef struct { struct { unsigned type; union { ipv4_t ip4; } u_addr; } ip; } esp_netif_dns_info_t;
typedef struct netif { int unused; } esp_netif_t;
typedef ipv4_t ip4_addr_t;
typedef unsigned netif_nsc_reason_t;
typedef struct { unsigned unused; } netif_ext_callback_args_t;
typedef struct { unsigned unused; } netif_ext_callback_t;
enum { LWIP_NSC_IPV4_ADDR_VALID = 1 };
struct dhcp { bool supplied; ip4_addr_t offered_ip_addr; };
static struct dhcp lease;
static bool lease_present = true, automatic_probe_armed;
static unsigned automatic_registrations;
static void (*address_handler)(struct netif *, netif_nsc_reason_t, const netif_ext_callback_args_t *);
#define ip4_addr_isany_val(value) (!(value).addr)
#define ip4_addr_islinklocal(value) (((value)->addr & 0xffffu) == 0xfea9u)
#define ip4_addr_cmp(a,b) ((a)->addr == (b)->addr)
static const ip4_addr_t zero_ip;
#define IP4_ADDR_ANY4 (&zero_ip)
typedef enum { ACD_IP_OK, ACD_RESTART_CLIENT, ACD_DECLINE } acd_callback_enum_t;
typedef void (*acd_conflict_callback_t)(struct netif *, acd_callback_enum_t);
struct acd { unsigned num_conflicts; };
#define MAX_CONFLICTS 10
#define RATE_LIMIT_INTERVAL 60
struct autoip { struct acd acd; };
typedef void *esp_eth_handle_t;
typedef const char *esp_event_base_t;
typedef void *esp_event_handler_instance_t;
static const char eth_event_base[] = "ETH";
#define ETH_EVENT eth_event_base
enum { ESP_EVENT_ANY_ID = -1, ETHERNET_EVENT_CONNECTED, ETHERNET_EVENT_DISCONNECTED, ETHERNET_EVENT_STOP };
enum { ESP_NETIF_DNS_MAIN };

static esp_netif_t wired;
static struct autoip automatic_ip;
static esp_netif_dhcp_status_t dhcp_mode = ESP_NETIF_DHCP_STARTED;
static esp_netif_ip_info_t active;
static esp_netif_dns_info_t active_dns;
static bool link_up = true, available = true, has_autoip = true, fail_acd, fail_dns, tcpip;
static bool fail_registration, fail_add, fail_start, fail_ip, fail_arp;
static int64_t now = 100;
static unsigned probes, bindings, registrations;
static struct acd *attached;
static acd_conflict_callback_t conflict;
static void (*link_handler)(void *, esp_event_base_t, int32_t, void *);
static void *link_context;
static char operations[256];
static size_t used;
static void record(char action) { assert(used + 1 < sizeof(operations)); operations[used++] = action; operations[used] = 0; }
static void expect(const char *order) { assert(strcmp(order, operations) == 0); used = 0; operations[0] = 0; }
static esp_netif_t *esp_netif_get_handle_from_ifkey(const char *name)
{ assert(strcmp(name, "ETH_DEF") == 0); return available ? &wired : NULL; }
static bool board_ethernet_ch390_link_up(void) { return link_up; }
static void *esp_netif_get_netif_impl(esp_netif_t *handle) { assert(handle == &wired && tcpip); return handle; }
static struct autoip *netif_autoip_data(struct netif *handle) { assert(handle == &wired && tcpip); return has_autoip ? &automatic_ip : NULL; }
static struct dhcp *netif_dhcp_data(struct netif *handle) { assert(handle == &wired && tcpip); return lease_present ? &lease : NULL; }
static bool dhcp_supplied_address(struct netif *handle) { assert(handle == &wired && tcpip); return lease.supplied; }
static const ip4_addr_t *netif_ip4_addr(struct netif *handle) { assert(handle == &wired && tcpip); return &active.ip; }
static void netif_add_ext_callback(netif_ext_callback_t *callback,
    void (*handler)(struct netif *, netif_nsc_reason_t, const netif_ext_callback_args_t *))
{ assert(tcpip && callback && !address_handler); ++automatic_registrations; address_handler = handler; }
static int acd_stop(struct acd *acd) {
    assert(tcpip);
    if (acd == &automatic_ip.acd) { record('C'); if (fail_acd) return ESP_FAIL; automatic_probe_armed = false; return ERR_OK; }
    assert(acd == attached); record('X'); return ERR_OK;
}
static int acd_add(struct netif *netif, struct acd *client, acd_conflict_callback_t callback) {
    assert(tcpip && netif == &wired && !attached);
    if (fail_add) return ESP_FAIL;
    attached = client; conflict = callback; return ERR_OK;
}
static void acd_remove(struct netif *netif, struct acd *client) {
    assert(tcpip && netif == &wired && attached == client);
    attached = NULL; record('R');
}
static int acd_start(struct netif *netif, struct acd *client, ip4_addr_t ip) {
    assert(tcpip && netif == &wired && attached == client && ip.addr);
    ++probes; record('P'); return fail_start ? ESP_FAIL : ERR_OK;
}
static bool netif_is_link_up(struct netif *netif) { assert(tcpip && netif == &wired); return link_up; }
static int64_t esp_timer_get_time(void) { assert(tcpip); return now; }
static void *esp_netif_get_io_driver(esp_netif_t *interface) { assert(interface == &wired); return (void *)1234; }
static esp_err_t esp_event_handler_instance_register(esp_event_base_t base, int32_t id,
    void (*handler)(void *, esp_event_base_t, int32_t, void *), void *context, esp_event_handler_instance_t *instance) {
    assert(base == ETH_EVENT && id == ESP_EVENT_ANY_ID);
    ++registrations; record('E');
    if (fail_registration) return ESP_FAIL;
    link_handler = handler; link_context = context; *instance = (void *)1; return ESP_OK;
}
static void netif_set_addr(struct netif *netif, const ip4_addr_t *ip, const ip4_addr_t *mask, const ip4_addr_t *gw) {
    assert(tcpip && netif == &wired && !ip->addr && !mask->addr && !gw->addr);
    active = (esp_netif_ip_info_t){0}; record('Z');
}
err_t __real_etharp_acd_probe(struct netif *netif, const ip4_addr_t *ip) {
    assert(tcpip && netif == &wired && ip->addr);
    return fail_arp ? ESP_FAIL : ERR_OK;
}
err_t __real_etharp_acd_announce(struct netif *netif, const ip4_addr_t *ip) {
    return __real_etharp_acd_probe(netif, ip);
}
static void emit_conflict(acd_callback_enum_t state) {
    assert(attached && !tcpip);
    tcpip = true;
    if (state == ACD_DECLINE) ++attached->num_conflicts;
    conflict(&wired, state); tcpip = false;
}
static void emit_link(bool connected, bool own_driver) {
    link_up = connected;
    esp_eth_handle_t driver = own_driver ? (void *)1234 : (void *)5678;
    link_handler(link_context, ETH_EVENT, connected ? ETHERNET_EVENT_CONNECTED : ETHERNET_EVENT_DISCONNECTED, &driver);
}
static int autoip_stop(struct netif *handle) { assert(handle == &wired && tcpip); record('L'); return ERR_OK; }
static void emit_address(struct netif *netif, netif_nsc_reason_t reason)
{
    assert(!tcpip && address_handler);
    tcpip = true;
    address_handler(netif, reason, NULL);
    tcpip = false;
}
static esp_err_t esp_netif_tcpip_exec(esp_err_t (*action)(void *), void *context)
{ assert(!tcpip); tcpip = true; const esp_err_t result = action(context); tcpip = false; return result; }
static esp_err_t esp_netif_dhcpc_stop(esp_netif_t *handle)
{
    assert(handle == &wired);
    record('S');
    if (dhcp_mode == ESP_NETIF_DHCP_STOPPED) return ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED;
    dhcp_mode = ESP_NETIF_DHCP_STOPPED;
    return ESP_OK;
}
static esp_err_t esp_netif_dhcpc_start(esp_netif_t *handle)
{
    assert(handle == &wired);
    record('A');
    if (dhcp_mode == ESP_NETIF_DHCP_STARTED) return ESP_ERR_ESP_NETIF_DHCP_ALREADY_STARTED;
    dhcp_mode = ESP_NETIF_DHCP_STARTED;
    active = (esp_netif_ip_info_t){0};
    return ESP_OK;
}
static uint32_t esp_netif_htonl(uint32_t value)
{ return value << 24 | (value & 0xff00) << 8 | (value >> 8 & 0xff00) | value >> 24; }
static esp_err_t esp_netif_set_ip_info(esp_netif_t *handle, const esp_netif_ip_info_t *ip)
{
    assert(handle == &wired && dhcp_mode == ESP_NETIF_DHCP_STOPPED);
    record('I');
    if (fail_ip) return ESP_FAIL;
    if (ip->ip.addr) ++bindings;
    active = *ip;
    active_dns = (esp_netif_dns_info_t){0};
    return ESP_OK;
}
static esp_err_t esp_netif_set_dns_info(esp_netif_t *handle, unsigned which, esp_netif_dns_info_t *dns)
{
    assert(handle == &wired && which == ESP_NETIF_DNS_MAIN && dns->ip.u_addr.ip4.addr);
    record('D');
    if (fail_dns) return ESP_FAIL;
    active_dns = *dns;
    return ESP_OK;
}
static esp_err_t esp_netif_dhcpc_get_status(esp_netif_t *handle, esp_netif_dhcp_status_t *mode)
{ assert(handle == &wired); *mode = dhcp_mode; return ESP_OK; }
static esp_err_t esp_netif_get_ip_info(esp_netif_t *handle, esp_netif_ip_info_t *ip)
{ assert(handle == &wired); *ip = active; return ESP_OK; }
static esp_err_t esp_netif_get_dns_info(esp_netif_t *handle, unsigned which, esp_netif_dns_info_t *dns)
{ assert(handle == &wired && which == ESP_NETIF_DNS_MAIN); *dns = active_dns; return ESP_OK; }

#include "../main/panel_network_eth.c"

int main(void)
{
    const panel_network_settings_t automatic = {.automatic = true};
    panel_network_settings_t fixed = {
        .address = 0xc000020a, .mask = 0xffffff00, .gateway = 0xc0000201, .dns = 0xc6336401,
    };
    panel_network_settings_t draft = fixed;
    available = false;
    assert(!panel_network_eth_start());
    assert(!panel_network_eth_read(&draft) && draft.address == fixed.address);
    assert(!panel_network_eth_apply(&fixed) && !panel_network_eth_matches(&fixed));
    expect("");
    available = true;
    assert(panel_network_eth_start() && automatic_registrations == 1);
    fail_registration = true;
    assert(!panel_network_eth_apply(&fixed) && !probes && !bindings);
    expect("E");
    fail_registration = false;
    fail_acd = true;
    assert(!panel_network_eth_apply(&fixed) && !probes && !bindings);
    expect("ESC");
    fail_acd = false;
    assert(panel_network_eth_apply(&fixed) && !active.ip.addr && !bindings);
    assert(panel_network_eth_acd_state() == PANEL_NETWORK_ACD_PROBING && !panel_network_eth_matches(&fixed));
    expect("SCLIP");
    fail_dns = true;
    emit_conflict(ACD_IP_OK);
    assert(panel_network_eth_acd_state() == PANEL_NETWORK_ACD_FAILED && !active.ip.addr);
    expect("IDXI");
    fail_dns = false;
    assert(panel_network_eth_apply(&fixed));
    emit_conflict(ACD_IP_OK);
    assert(panel_network_eth_matches(&fixed) && panel_network_eth_acd_state() == PANEL_NETWORK_ACD_READY);
    expect("XRSCLIPID");
    assert(active.ip.addr == 0x0a0200c0 && active_dns.ip.u_addr.ip4.addr == 0x016433c6);
    draft = (panel_network_settings_t){0};
    assert(panel_network_eth_read(&draft) && !draft.automatic && draft.address == fixed.address &&
        draft.mask == fixed.mask && draft.gateway == fixed.gateway && draft.dns == fixed.dns);
    expect("");
    const unsigned before_conflict = probes;
    emit_conflict(ACD_DECLINE);
    emit_conflict(ACD_RESTART_CLIENT);
    assert(!active.ip.addr && !panel_network_eth_matches(&fixed));
    assert(panel_network_eth_acd_state() == PANEL_NETWORK_ACD_CONFLICT && probes == before_conflict);
    expect("XI");
    emit_link(false, true);
    emit_link(true, true);
    assert(probes == before_conflict && panel_network_eth_acd_state() == PANEL_NETWORK_ACD_CONFLICT);
    expect("XI"); /* A conflicting address is latched, not retried on reconnect. */
    assert(panel_network_eth_apply(&fixed));
    expect("XRSCLIP");
    emit_conflict(ACD_IP_OK);
    expect("ID");
    emit_link(false, false);
    assert(panel_network_eth_acd_state() == PANEL_NETWORK_ACD_READY); /* Other interfaces do not own this guard. */
    expect("");
    emit_link(false, true);
    assert(!active.ip.addr && panel_network_eth_acd_state() == PANEL_NETWORK_ACD_WAIT_LINK);
    expect("XI");
    emit_link(true, true);
    assert(!active.ip.addr && panel_network_eth_acd_state() == PANEL_NETWORK_ACD_PROBING);
    expect("P");
    emit_conflict(ACD_IP_OK);
    assert(panel_network_eth_matches(&fixed));
    expect("ID");
    assert(panel_network_eth_apply(&fixed));
    expect("XRSCLIP");
    now += PROBE_TIMEOUT_US;
    assert(panel_network_eth_acd_state() == PANEL_NETWORK_ACD_FAILED && !active.ip.addr);
    emit_conflict(ACD_IP_OK);
    expect("XIX"); /* A late successful callback cannot bind or leave ACD ongoing. */
    assert(panel_network_eth_apply(&automatic));
    expect("XRA");
    assert(!attached && panel_network_eth_acd_state() == PANEL_NETWORK_ACD_OFF);
    assert(!panel_network_eth_matches(&automatic));
    active.ip.addr = 0x0701fea9;
    assert(panel_network_eth_matches(&automatic));
    fixed.dns = 0;
    link_up = false;
    assert(panel_network_eth_apply(&fixed) && panel_network_eth_acd_state() == PANEL_NETWORK_ACD_WAIT_LINK);
    assert(!active.ip.addr);
    expect("SCLI");
    emit_link(true, true);
    expect("P");
    emit_conflict(ACD_IP_OK);
    assert(panel_network_eth_matches(&fixed));
    expect("I");
    assert(panel_network_eth_apply(&automatic));
    expect("XRA");
    fail_add = true;
    assert(!panel_network_eth_apply(&fixed) && !attached && !active.ip.addr);
    expect("SCLI");
    fail_add = false;
    fail_start = true;
    assert(!panel_network_eth_apply(&fixed) && !active.ip.addr &&
        panel_network_eth_acd_state() == PANEL_NETWORK_ACD_FAILED);
    expect("SCLIPXI");
    fail_start = false;
    assert(panel_network_eth_apply(&fixed));
    expect("XRSCLIP");
    fail_ip = true;
    emit_conflict(ACD_IP_OK);
    assert(panel_network_eth_acd_state() == PANEL_NETWORK_ACD_FAILED && !active.ip.addr);
    expect("IXIZ");
    fail_ip = false;
    assert(panel_network_eth_apply(&automatic));
    expect("XRA");
    assert(panel_network_eth_apply(&fixed));
    expect("SCLIP");
    attached->num_conflicts = MAX_CONFLICTS - 1;
    emit_conflict(ACD_DECLINE);
    expect("XI");
    const unsigned rate_limited_probes = probes;
    assert(!panel_network_eth_apply(&fixed) && probes == rate_limited_probes && !active.ip.addr);
    expect("XRSCLI");
    now += (int64_t)RATE_LIMIT_INTERVAL * 1000000;
    assert(panel_network_eth_apply(&fixed) && probes == rate_limited_probes + 1);
    expect("XRSCLIP");
    assert(panel_network_eth_apply(&automatic));
    expect("XRA");
    now += (int64_t)RATE_LIMIT_INTERVAL * 1000000;
    assert(panel_network_eth_apply(&fixed));
    expect("SCLIP");
    ip4_addr_t candidate = {.addr = esp_netif_htonl(fixed.address)};
    fail_arp = true;
    tcpip = true;
    assert(__wrap_etharp_acd_probe(&wired, &candidate) != ERR_OK);
    tcpip = false;
    assert(!active.ip.addr && panel_network_eth_acd_state() == PANEL_NETWORK_ACD_FAILED);
    emit_conflict(ACD_IP_OK);
    expect("XIX");
    fail_arp = false;
    assert(panel_network_eth_apply(&fixed));
    expect("XRSCLIP");
    emit_conflict(ACD_IP_OK);
    expect("I");
    fail_arp = true;
    tcpip = true;
    assert(__wrap_etharp_acd_announce(&wired, &candidate) != ERR_OK);
    tcpip = false;
    assert(!active.ip.addr && panel_network_eth_acd_state() == PANEL_NETWORK_ACD_FAILED);
    expect("XI");
    fail_arp = false;
    assert(panel_network_eth_apply(&automatic));
    expect("XRA");
    assert(registrations == 2); /* The successful app-lifetime handler is registered once. */
    assert(automatic_registrations == 1);
    active = (esp_netif_ip_info_t){.ip.addr = 0x6701a8c0, .netmask.addr = 0x00ffffff, .gw.addr = 0x0101a8c0};
    lease.offered_ip_addr = active.ip;
    lease.supplied = false;
    automatic_probe_armed = true;
    emit_address(&wired, LWIP_NSC_IPV4_ADDR_VALID);
    expect(""); /* No DHCP lease: AutoIP must remain available. */
    assert(automatic_probe_armed);
    lease.supplied = true;
    const esp_netif_ip_info_t leased = active;
    struct netif other = {0};
    emit_address(&other, LWIP_NSC_IPV4_ADDR_VALID);
    emit_address(&wired, 0);
    lease_present = false;
    emit_address(&wired, LWIP_NSC_IPV4_ADDR_VALID);
    lease_present = true;
    expect("");
    active.ip.addr = 0x7f8efea9;
    emit_address(&wired, LWIP_NSC_IPV4_ADDR_VALID);
    assert(active.ip.addr == 0x7f8efea9 && automatic_probe_armed);
    active = leased;
    guard.attached = true;
    emit_address(&wired, LWIP_NSC_IPV4_ADDR_VALID);
    guard.attached = false;
    expect("");
    emit_address(&wired, LWIP_NSC_IPV4_ADDR_VALID);
    expect("CL"); /* Stop the pending probe before leaving DHCP's address callback. */
    assert(!automatic_probe_armed && memcmp(&active, &leased, sizeof(active)) == 0);
    if (automatic_probe_armed) active.ip.addr = 0x7f8efea9;
    assert(active.ip.addr == leased.ip.addr && panel_network_eth_matches(&automatic));
    uint32_t address = 123, mask = 456;
    assert(panel_network_eth_ipv4(&address, &mask) && address == 0xc0a80167 && mask == 0xffffff00);
    link_up = false;
    assert(!panel_network_eth_ipv4(&address, &mask) && address == 0xc0a80167 && mask == 0xffffff00);
    link_up = true;
    active.netmask.addr = 0;
    assert(!panel_network_eth_ipv4(&address, &mask));
    active = leased;
    fail_acd = true;
    automatic_probe_armed = true;
    emit_address(&wired, LWIP_NSC_IPV4_ADDR_VALID);
    expect("C");
    assert(automatic_probe_armed && !panel_network_eth_matches(&automatic));
    fail_acd = false;
    assert(panel_network_eth_apply(&automatic));
    expect("CLA");
    assert(!automatic_probe_armed && automatic_registrations == 1 && panel_network_eth_matches(&automatic));
    puts("Static ACD, active IPv4/mask reads and synchronous DHCP/AutoIP handoff passed, including absent/stale leases, other interfaces, failure latching and unchanged DHCP address.");
}
