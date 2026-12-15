# Setup subnet and DHCP handoff, 12 November 2026

Release 61 acquired a DHCP address, then replaced it with AutoIP about 400 milliseconds later. Its retained USB boot log contains both address events. That observation does not establish that fallback started too early. Inspection of the pinned SDK shows that an already running AutoIP address-conflict probe can remain armed after DHCP binds.

Release 62 registers a synchronous callback on the panel's Ethernet interface before starting the driver. It acts only when DHCP supplies the current, non-link-local address and that address equals the offered lease. It stops AutoIP's ACD probe and AutoIP itself. It leaves other interfaces, static addressing, absent or stale leases and ordinary no-DHCP fallback alone. A failed stop is latched and prevents automatic-mode readback from claiming a match. The DHCP timing and fallback policy are unchanged. No vendor SDK source is modified.

Setup now displays the active subnet mask below the address. Both values come from one Ethernet interface snapshot, with a link check before and after the read. A missing link, address or mask hides the old values and shows the waiting instruction. The existing message label carries the mask, avoiding an additional retained LVGL widget. Web/API transport, saved networking and profile formats are unchanged.

## Offline checks

The protocol host suite passes. New cases cover the startup hook, synchronous probe cancellation, unchanged leased address, absent/stale leases, unrelated interfaces, static mode, stop failure and subsequent explicit reconciliation. Active IPv4/mask reads refuse invalid or disconnected observations. Existing static ACD, network ownership, persistence and OTA assertions remain active.

The native host suite passes Setup with DHCP /24 and AutoIP /16 masks, link loss, ready and unavailable-web instructions. Connected fixtures also exercise the demanding Colour editor. With the unchanged 96 KiB pool, Colour has 9,600 free bytes and a 9,496-byte largest block before its frame. The two mode-editor batches retain equal 13,096-byte minima; the two Colour-editor batches retain equal 13,024-byte minima. Host captures do not prove physical layout or timing.

The Ethernet-only release 62 firmware build and signed-image compatibility preflight pass for chip revision 0.2, profile schema 11 and storage layout 2. Signed image SHA-256: `4cee5a850c58ac12c3543811ce63a49aae356c523c69883828fdb600340632ea`.

## Physical verification

USB installation returns exit 0 in 76.546 seconds. The new application matches readback at `0x520000`, accepts its trial boot and starts the frame, pointer input and HTTP service without a startup fault. A second verification returns exit 0 in 52.797 seconds, confirms OTA sequence 14 VALID and repeats normal startup. Release 61 at `0x20000`, sequence 13 VALID, still matches readback. Bootloader, partition table, provisioned identity, raw settings across installation and storage checksum are preserved.

Both boots briefly acquire AutoIP before DHCP. They then log the synchronous AutoIP stop and acquire `192.168.1.103` with mask `255.255.255.0`. Neither retained boot transcript contains a later AutoIP replacement. The authenticated Ethernet readback succeeds at that DHCP address, reports automatic mode and /24 mask, and returns the exact unchanged saved profile. The served workspace matches the packaged device page. These are finite startup checks, not long-term lease-renewal or cable-reconnect qualification. Physical mask placement and the earlier dropdown palette assessment await the operator's readback.

A further authenticated status read at 01:23:50 UTC, 91.129 seconds after the second verification began, still reports the same DHCP address, /24 mask, automatic mode and link up. No lease timing is inferred from that elapsed verification interval.

The operator's saved profile remains revision 7 with 95% brightness and no saved controllers. No controller request, network-settings write or PC adapter change is part of this check. A4-S and E16-S scene/playlist gates remain unrun, the coordinator remains stopped, and GitHub push remains blocked.

Private evidence is retained under `.local/setup-mask62-20261112-011017/` and the external release 62 installation stage. No credentials or raw configuration are committed.
