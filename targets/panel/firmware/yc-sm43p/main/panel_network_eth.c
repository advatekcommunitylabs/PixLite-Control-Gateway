#include "panel_network_eth.h"

#include "board_ethernet_ch390.h"
#include "esp_netif.h"
#include "esp_netif_net_stack.h"
#include "lwip/autoip.h"
#include "lwip/dhcp.h"
#include "lwip/netif.h"
#include <stdatomic.h>
#include "esp_eth.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "lwip/acd.h"

#if !LWIP_IPV4 || !LWIP_ACD
#error "Static panel Ethernet requires lwIP Address Conflict Detection"
#endif

#if !LWIP_DHCP || !LWIP_AUTOIP || !LWIP_NETIF_EXT_STATUS_CALLBACK
#error "Automatic panel Ethernet requires DHCP, AutoIP and synchronous netif callbacks"
#endif

static esp_err_t stop_autoip(void *context)
{
#if LWIP_AUTOIP
    struct netif *netif = esp_netif_get_netif_impl(context);
    if (netif == NULL) return ESP_ERR_INVALID_STATE;
    struct autoip *autoip = netif_autoip_data(netif);
    // In the pinned lwIP, stopping DHCP can leave the AutoIP ACD callback armed.
    if (autoip && (acd_stop(&autoip->acd) != ERR_OK || autoip_stop(netif) != ERR_OK)) return ESP_FAIL;
#else
    (void)context;
#endif
    return ESP_OK;
}

/* All guard fields and callbacks belong to the TCP/IP context. The registered
 * event handler is application-lifetime and filters the fixed interface driver.
 * No task waits for probing; Keep still requires verified active readback. */
static struct {
    struct acd client;
    struct netif *netif;
    esp_netif_t *interface;
    esp_netif_ip_info_t ip;
    uint32_t dns;
    int64_t started, retry_after;
    panel_network_acd_state_t phase;
    bool attached;
} guard;
static esp_event_handler_instance_t link_events;
static struct netif *automatic_netif;
static netif_ext_callback_t automatic_callback;
static bool automatic_callback_attached;
static atomic_bool automatic_handoff_failed;

static void automatic_address_changed(struct netif *netif, netif_nsc_reason_t reason,
                                      const netif_ext_callback_args_t *arguments)
{
    (void)arguments;
    if (netif != automatic_netif || guard.attached || !(reason & LWIP_NSC_IPV4_ADDR_VALID) ||
        !dhcp_supplied_address(netif)) return;
    struct dhcp *lease = netif_dhcp_data(netif);
    if (!lease || ip4_addr_isany_val(*netif_ip4_addr(netif)) ||
        ip4_addr_islinklocal(netif_ip4_addr(netif)) ||
        !ip4_addr_cmp(netif_ip4_addr(netif), &lease->offered_ip_addr)) return;
    /* dhcp_bind marks BOUND before this synchronous address callback. Stop
       AutoIP's ACD too: autoip_stop alone leaves its pending callback armed. */
    struct autoip *automatic_ip = netif_autoip_data(netif);
    if (automatic_ip) {
        if (acd_stop(&automatic_ip->acd) != ERR_OK || autoip_stop(netif) != ERR_OK)
            atomic_store(&automatic_handoff_failed, true);
        else ESP_LOGI("panel_network_eth", "DHCP lease active; AutoIP stopped");
    }
}

static esp_err_t arm_automatic_handoff(void *context)
{
    automatic_netif = esp_netif_get_netif_impl(context);
    if (!automatic_netif) return ESP_ERR_INVALID_STATE;
    if (!automatic_callback_attached) {
        netif_add_ext_callback(&automatic_callback, automatic_address_changed);
        automatic_callback_attached = true;
    }
    atomic_store(&automatic_handoff_failed, false);
    automatic_address_changed(automatic_netif, LWIP_NSC_IPV4_ADDR_VALID, NULL);
    return atomic_load(&automatic_handoff_failed) ? ESP_FAIL : ESP_OK;
}
enum { PROBE_TIMEOUT_US = 15000000 };

static bool clear_static_address(void)
{
    const esp_netif_ip_info_t empty = {0};
    const bool cleared = esp_netif_set_ip_info(guard.interface, &empty) == ESP_OK;
    if (!cleared) {
        /* Refuse traffic even if the SDK cannot update its cached settings. */
        netif_set_addr(guard.netif, IP4_ADDR_ANY4, IP4_ADDR_ANY4, IP4_ADDR_ANY4);
    }
    return cleared;
}

static void fail_static(panel_network_acd_state_t phase)
{
    acd_stop(&guard.client);
    guard.phase = clear_static_address() ? phase : PANEL_NETWORK_ACD_FAILED;
}

/* The pinned ACD timer ignores ARP transmit return codes. Link wrappers keep
 * that library behavior from granting this static client an unprobed address.
 * Other DHCP/AutoIP clients retain their SDK behavior. */
err_t __real_etharp_acd_probe(struct netif *netif, const ip4_addr_t *address);
err_t __real_etharp_acd_announce(struct netif *netif, const ip4_addr_t *address);

static err_t static_arp_result(struct netif *netif, const ip4_addr_t *address, err_t result)
{
    if (result != ERR_OK && guard.attached && guard.netif == netif &&
        address->addr == guard.ip.ip.addr &&
        (guard.phase == PANEL_NETWORK_ACD_PROBING || guard.phase == PANEL_NETWORK_ACD_READY))
        fail_static(PANEL_NETWORK_ACD_FAILED);
    return result;
}

err_t __wrap_etharp_acd_probe(struct netif *netif, const ip4_addr_t *address)
{
    return static_arp_result(netif, address, __real_etharp_acd_probe(netif, address));
}

err_t __wrap_etharp_acd_announce(struct netif *netif, const ip4_addr_t *address)
{
    return static_arp_result(netif, address, __real_etharp_acd_announce(netif, address));
}

static bool within_probe_budget(void)
{
    const int64_t now = esp_timer_get_time();
    return now >= guard.started && now - guard.started < PROBE_TIMEOUT_US;
}

static void static_conflict(struct netif *netif, acd_callback_enum_t state)
{
    if (!guard.attached || netif != guard.netif || guard.phase == PANEL_NETWORK_ACD_OFF) return;
    if (state == ACD_IP_OK) {
        if (guard.phase != PANEL_NETWORK_ACD_PROBING) {
            acd_stop(&guard.client);
            return;
        }
        if (!netif_is_link_up(netif) || !within_probe_budget() ||
            esp_netif_set_ip_info(guard.interface, &guard.ip) != ESP_OK) {
            fail_static(PANEL_NETWORK_ACD_FAILED);
            return;
        }
        if (guard.dns) {
            esp_netif_dns_info_t dns = {.ip = {
                .type = ESP_IPADDR_TYPE_V4, .u_addr.ip4.addr = guard.dns,
            }};
            if (esp_netif_set_dns_info(guard.interface, ESP_NETIF_DNS_MAIN, &dns) != ESP_OK) {
                fail_static(PANEL_NETWORK_ACD_FAILED);
                return;
            }
        }
        guard.phase = PANEL_NETWORK_ACD_READY;
    } else if (guard.phase == PANEL_NETWORK_ACD_PROBING || guard.phase == PANEL_NETWORK_ACD_READY) {
        /* Preserve lwIP's rate limit across explicit Apply and link changes. */
        if (guard.client.num_conflicts >= MAX_CONFLICTS)
            guard.retry_after = esp_timer_get_time() + (int64_t)RATE_LIMIT_INTERVAL * 1000000;
        /* DECLINE/RESTART never silently retries the conflicting address. */
        fail_static(PANEL_NETWORK_ACD_CONFLICT);
    }
}

static bool start_static_probe(void)
{
    guard.started = esp_timer_get_time();
    if (guard.started < guard.retry_after) {
        guard.phase = PANEL_NETWORK_ACD_CONFLICT;
        return false;
    }
    guard.phase = PANEL_NETWORK_ACD_PROBING;
    ip4_addr_t candidate = {.addr = guard.ip.ip.addr};
    if (acd_start(guard.netif, &guard.client, candidate) == ERR_OK) return true;
    fail_static(PANEL_NETWORK_ACD_FAILED);
    return false;
}

static esp_err_t static_link_changed(void *context)
{
    const int32_t event = *(const int32_t *)context;
    if (!guard.attached) return ESP_OK;
    if (event != ETHERNET_EVENT_CONNECTED) {
        acd_stop(&guard.client);
        const bool fault = guard.phase == PANEL_NETWORK_ACD_CONFLICT || guard.phase == PANEL_NETWORK_ACD_FAILED;
        if (!clear_static_address()) guard.phase = PANEL_NETWORK_ACD_FAILED;
        else if (!fault) guard.phase = PANEL_NETWORK_ACD_WAIT_LINK;
    } else if (guard.phase == PANEL_NETWORK_ACD_WAIT_LINK && netif_is_link_up(guard.netif)) {
        return start_static_probe() ? ESP_OK : ESP_FAIL;
    }
    return ESP_OK;
}

static void static_link_event(void *context, esp_event_base_t base, int32_t event, void *data)
{
    esp_netif_t *interface = context;
    if (base != ETH_EVENT || !data || *(esp_eth_handle_t *)data != esp_netif_get_io_driver(interface) ||
        (event != ETHERNET_EVENT_CONNECTED && event != ETHERNET_EVENT_DISCONNECTED &&
         event != ETHERNET_EVENT_STOP)) return;
    esp_netif_tcpip_exec(static_link_changed, &event);
}

static esp_err_t stop_static(void *context)
{
    (void)context;
    if (guard.attached) {
        if (acd_stop(&guard.client) != ERR_OK) return ESP_FAIL;
        acd_remove(guard.netif, &guard.client);
        guard.attached = false;
    }
    guard.phase = PANEL_NETWORK_ACD_OFF;
    return ESP_OK;
}

typedef struct {
    esp_netif_t *interface;
    const panel_network_settings_t *settings;
} static_apply_t;

static esp_err_t apply_static(void *context)
{
    const static_apply_t *apply = context;
    struct netif *netif = esp_netif_get_netif_impl(apply->interface);
    if (!netif) return ESP_ERR_INVALID_STATE;
    guard.interface = apply->interface;
    guard.netif = netif;
    guard.ip = (esp_netif_ip_info_t){
        .ip.addr = esp_netif_htonl(apply->settings->address),
        .netmask.addr = esp_netif_htonl(apply->settings->mask),
        .gw.addr = esp_netif_htonl(apply->settings->gateway),
    };
    guard.dns = esp_netif_htonl(apply->settings->dns);
    if (!clear_static_address()) return ESP_FAIL;
    if (acd_add(netif, &guard.client, static_conflict) != ERR_OK) return ESP_FAIL;
    guard.attached = true;
    guard.phase = PANEL_NETWORK_ACD_WAIT_LINK;
    return !netif_is_link_up(netif) || start_static_probe() ? ESP_OK : ESP_FAIL;
}

bool panel_network_eth_start(void)
{
    esp_netif_t *interface = esp_netif_get_handle_from_ifkey("ETH_DEF");
    return interface && esp_netif_tcpip_exec(arm_automatic_handoff, interface) == ESP_OK;
}

bool panel_network_eth_apply(const panel_network_settings_t *settings)
{
    esp_netif_t *interface = esp_netif_get_handle_from_ifkey("ETH_DEF");
    if (!interface || !panel_network_valid(settings)) return false;
    if (!settings->automatic && !link_events &&
        esp_event_handler_instance_register(ETH_EVENT, ESP_EVENT_ANY_ID, static_link_event, interface,
                                             &link_events) != ESP_OK) return false;
    if (esp_netif_tcpip_exec(stop_static, NULL) != ESP_OK) return false;
    if (settings->automatic) {
        if (esp_netif_tcpip_exec(arm_automatic_handoff, interface) != ESP_OK) return false;
        const esp_err_t result = esp_netif_dhcpc_start(interface);
        return result == ESP_OK || result == ESP_ERR_ESP_NETIF_DHCP_ALREADY_STARTED;
    }
    const esp_err_t stopped = esp_netif_dhcpc_stop(interface);
    if (stopped != ESP_OK && stopped != ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED) return false;
    if (esp_netif_tcpip_exec(stop_autoip, interface) != ESP_OK) return false;
    const static_apply_t apply = {.interface = interface, .settings = settings};
    return esp_netif_tcpip_exec(apply_static, (void *)&apply) == ESP_OK;
}

static esp_err_t read_static_state(void *context)
{
    if (guard.attached && guard.phase == PANEL_NETWORK_ACD_PROBING && !within_probe_budget()) {
        fail_static(PANEL_NETWORK_ACD_FAILED);
    }
    *(panel_network_acd_state_t *)context = guard.phase;
    return ESP_OK;
}

panel_network_acd_state_t panel_network_eth_acd_state(void)
{
    panel_network_acd_state_t phase = PANEL_NETWORK_ACD_FAILED;
    esp_netif_tcpip_exec(read_static_state, &phase);
    return phase;
}

bool panel_network_eth_matches(const panel_network_settings_t *settings)
{
    esp_netif_t *interface = esp_netif_get_handle_from_ifkey("ETH_DEF");
    if (interface == NULL || !board_ethernet_ch390_link_up()) return false;
    esp_netif_dhcp_status_t mode;
    esp_netif_ip_info_t ip;
    if (esp_netif_dhcpc_get_status(interface, &mode) != ESP_OK ||
        esp_netif_get_ip_info(interface, &ip) != ESP_OK || !ip.ip.addr) return false;
    if (settings->automatic) return !atomic_load(&automatic_handoff_failed) &&
        mode == ESP_NETIF_DHCP_STARTED && board_ethernet_ch390_link_up();
    if (panel_network_eth_acd_state() != PANEL_NETWORK_ACD_READY ||
        mode != ESP_NETIF_DHCP_STOPPED || ip.ip.addr != esp_netif_htonl(settings->address) ||
        ip.netmask.addr != esp_netif_htonl(settings->mask) || ip.gw.addr != esp_netif_htonl(settings->gateway)) {
        return false;
    }
    esp_netif_dns_info_t dns;
    if (esp_netif_get_dns_info(interface, ESP_NETIF_DNS_MAIN, &dns) != ESP_OK ||
        !board_ethernet_ch390_link_up()) return false;
    const bool dns_matches = settings->dns ?
        dns.ip.type == ESP_IPADDR_TYPE_V4 && dns.ip.u_addr.ip4.addr == esp_netif_htonl(settings->dns) : ESP_IP_IS_ANY(dns.ip);
    return dns_matches && panel_network_eth_acd_state() == PANEL_NETWORK_ACD_READY && board_ethernet_ch390_link_up();
}

bool panel_network_eth_ipv4(uint32_t *address, uint32_t *mask)
{
    esp_netif_t *interface = esp_netif_get_handle_from_ifkey("ETH_DEF");
    esp_netif_ip_info_t ip;
    if (!address || !mask || !interface || !board_ethernet_ch390_link_up() ||
        esp_netif_get_ip_info(interface, &ip) != ESP_OK || !ip.ip.addr || !ip.netmask.addr ||
        !board_ethernet_ch390_link_up()) return false;
    *address = esp_netif_htonl(ip.ip.addr);
    *mask = esp_netif_htonl(ip.netmask.addr);
    return true;
}

bool panel_network_eth_read(panel_network_settings_t *settings)
{
    esp_netif_t *interface = esp_netif_get_handle_from_ifkey("ETH_DEF");
    esp_netif_ip_info_t ip;
    esp_netif_dns_info_t dns;
    if (!interface || !board_ethernet_ch390_link_up() ||
        esp_netif_get_ip_info(interface, &ip) != ESP_OK ||
        esp_netif_get_dns_info(interface, ESP_NETIF_DNS_MAIN, &dns) != ESP_OK ||
        dns.ip.type != ESP_IPADDR_TYPE_V4 || !board_ethernet_ch390_link_up()) return false;
    const panel_network_settings_t current = {
        .address = esp_netif_htonl(ip.ip.addr), .mask = esp_netif_htonl(ip.netmask.addr),
        .gateway = esp_netif_htonl(ip.gw.addr), .dns = esp_netif_htonl(dns.ip.u_addr.ip4.addr),
    };
    if (!panel_network_valid(&current)) return false;
    *settings = current;
    return true;
}
