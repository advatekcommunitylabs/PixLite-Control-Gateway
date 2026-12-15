#pragma once

#include "panel_network.h"

typedef enum {
    PANEL_NETWORK_ACD_OFF,
    PANEL_NETWORK_ACD_WAIT_LINK,
    PANEL_NETWORK_ACD_PROBING,
    PANEL_NETWORK_ACD_READY,
    PANEL_NETWORK_ACD_CONFLICT,
    PANEL_NETWORK_ACD_FAILED,
} panel_network_acd_state_t;

panel_network_acd_state_t panel_network_eth_acd_state(void);

/* The serialized network owner supplies already validated settings. Apply can
 * leave partial effects on failure. Static mode probes asynchronously before binding.
 * Automatic mode can reacquire asynchronously. */
bool panel_network_eth_apply(const panel_network_settings_t *settings);
/* Install the DHCP/AutoIP handoff before starting the Ethernet driver. */
bool panel_network_eth_start(void);
bool panel_network_eth_matches(const panel_network_settings_t *settings);

/* Draft prefill only, never permission to apply or persist an address. */
bool panel_network_eth_read(panel_network_settings_t *settings);

/* Active address and mask from one interface snapshot, independent of DNS. */
bool panel_network_eth_ipv4(uint32_t *address, uint32_t *mask);
