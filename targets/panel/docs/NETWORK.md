# Editable Ethernet networking

The successor to release 93 uses four separate octet fields on the native
touchscreen and its host preview. Each accepts decimal values from 0 to 255.
Incomplete addresses and leading zeros are rejected. IP, subnet mask, gateway
and DNS retain their field-specific and complete-profile validation, including
subnet, broadcast, routing and saved-controller conflicts. Entry changes only
the draft; Apply and Keep remain explicit. See the
[candidate 95 checks](developer/VALIDATION-PRESETS-NETWORK-ADMIN-2026-11-15.md).

Policy confirmed 23 October 2026: Ethernet is the only operational connection. Wi-Fi and Bluetooth must remain disabled during normal operation, first-time setup, update, rollback and recovery. There is no wireless setup AP, BLE provisioning, scan or fallback.

Default panel access is `http://<active-ip>/` on port 80, as requested on 5 November 2026. The current candidate does not redirect the browser to HTTPS. The panel follows its actual Ethernet address, including AutoIP, rather than requiring a certificate-bound setup address. Admin passcodes and local API traffic are not encrypted over HTTP. Authentication, numeric Host/Origin checks, generation checks and explicit output confirmations remain enforced. Candidate 91 also defaults controller API traffic to HTTP port 80, with optional explicit verified HTTPS port 4443. NTP is off. Previously installed firmware retains its previous behaviour until a verified update.

For candidate 91, browser **Network > Network services > Refresh** reads the saved controller transport and NTP settings. On the panel, use **Admin settings > Network settings > Services**. Edits apply only with Save and survive reboot independently of the cue profile. Optional NTP accepts a bounded IPv4 address or DNS hostname and starts only when wired networking is ready. Disabled NTP starts no client. A settings conflict or uncertain write blocks further saves until reconciled. See [candidate validation](developer/VALIDATION-IDENTIFY-SERVICES91-2026-11-14.md).

Release 62 adds the active subnet mask to the native first-use screen, from the same interface snapshot as its address. It also stops a pending AutoIP probe when a matching DHCP lease binds, preserving automatic fallback when DHCP is unavailable. It does not change fallback timing or save a static address. See the [Setup and DHCP validation](developer/VALIDATION-SETUP-MASK-DHCP-2026-11-12.md) for the current test and hardware limits.

These settings configure the panel itself, not a PixLite. Networking defaults to automatic Ethernet addressing and is editable in the web interface or through More > Admin settings > Network settings on the touchscreen, using the credential for that entry point. Installed release 63 uses the hardware-specific web code in the browser and the separate device Admin code on the touchscreen. The browser mock simulates apply and rollback; it changes no network interface on a computer or device.

In the installed workspace, **Network > Read Ethernet status** reads the panel's actual link, current address, mask, gateway and confirmed startup settings. A down link clears the previous active address. The response binds a fresh saved-profile revision, and changing state during the read returns a conflict. The legacy certificate-origin diagnostic appears only in an older HTTPS workspace. Earlier firmware can remain read-only; the new editor appears only when the panel advertises support.

The installed candidate now edits automatic/static mode, IPv4 address, subnet mask, gateway and DNS. Edits remain local until **Apply network settings**. A bounded mailbox hands the authenticated request to the same native network owner used by the touchscreen. The HTTP response must finish successfully within its preparation window before the owner can consume the command. Acceptance is not a claim that an address was applied or saved. The owner independently checks the credential generation, profile revision, local activity, saved controller conflicts and exclusive network lease before starting the original 120-second trial.

After Apply, use the address shown on the touchscreen. A static candidate provides an explicit new-window link without credentials. Sign in again, open Network and read status there. Keep is enabled only for a matching active address, mode, trial token and current profile revision, with time remaining. The native owner repeats authorization and interface readback before the durable save. Roll back restores the prior confirmed policy. Read status after either command to learn the actual result. An unknown result blocks further mutation until a successful fresh read; the browser does not retry Apply, Keep or Roll back. Browser session expiry clears its unconfirmed draft. A local sign-out does not cancel a separate browser-owned trial, which retains its original deadline and server-side credential-generation checks.

The native editor uses that same core and confirmed store. Automatic-to-static drafts use a valid current interface observation when available; they do not infer a subnet from the retained certificate. Static apply stops DHCP and AutoIP and uses the pinned lwIP ACD client before binding. Probing, defense, reconnect checks, transmit-error refusal and bounded static restoration are described in the [ACD validation](developer/VALIDATION-STATIC-ACD-2026-11-05.md). NET versions 1 and 2 remain readable; a changed explicit Save writes version 2 and verifies a fresh read after commit. Pending rollback trial firmware cannot write settings. Storage contract 2 remains unchanged.

The installed browser's hostname editor and network-backup import are still open. This candidate has not been flashed. Physical changes, conflict probing, readback, power-cycle persistence, signed updates and recovery still require the isolated bench. See [installed network validation](developer/VALIDATION-INSTALLED-NETWORK-2026-11-05.md).

On first use or after factory reset, a panel without saved controllers displays its current numeric address with web setup instructions. More retains admin-gated networking access. See [first-use behaviour](FIRST-USE.md). Disconnecting a saved PixLite does not return to this screen.

## Settings

| Setting | Required behaviour |
| --- | --- |
| Connection | Ethernet only; Wi-Fi and Bluetooth disabled, with no radio setup controls |
| IPv4 assignment | Automatic by default: DHCP preferred, AutoIP fallback; optional static IPv4 |
| Static profile | Address, contiguous subnet mask, gateway and DNS |
| Hostname | Editable hostname; .local where supported; numeric address always available |
| Current connection | Active Ethernet address, link state and confirmed/candidate status |
| Recovery | Board-specific physical entry into a documented wired setup profile; no radio access point |

The firmware must omit wireless initialization and disable radio components where supported by the chosen SDK. Exact configuration options must be established against the selected version. Verify radio inactivity on the physical board; the mock's disabled labels are policy, not RF measurements.

## Administrator access

On installed release 63, the browser Network page requires the web access code, while local Network settings requires the device Admin code. Neither the web MAC default nor the local default grants access through the other entry point. Editing DHCP/static mode, IP address, subnet mask, gateway, DNS or hostname still requires the corresponding administrator session. The touchscreen unlock code does not grant this permission. The active address and subnet remain visible while settings are locked.

The following shared-code description remains the offline Simulator policy. Installed release 63 follows the separate defaults and legacy-custom migration described in [administrator access](ADMIN-AND-CUES.md). Fresh Simulator profiles and factory resets use the shared default admin code 000000, as requested on 11 November 2026. It is shown only on the unlocked local panel during setup, or for 30 seconds after choosing Show setup code under More > Configure in browser. The device web SPA and local Admin/Network settings accept the same credential. Existing custom credentials and legacy initial 0000 profiles are preserved until changed or reset. An authenticated administrator can change the shared code on this page. Sign-out and reload end the session; the five-minute idle timeout remains independent of the optional touchscreen unlock code. See [shared admin access](ADMIN-AND-CUES.md).

Both Apply and Keep settings check the admin session when invoked. Logout or expiry discards unapplied edits and rolls back any unconfirmed candidate. Rollback itself remains available without sign-in. Import can populate a network draft, but cannot authorize or apply it. Incorrect administrator codes are rejected without a timed lockout.

Custom codes persist as a random 16-byte salt and PBKDF2-HMAC-SHA-256 verifier (100,000 iterations). The initial provisioning code is also retained locally until changed so the simulated physical panel can show it after reload. All credential material and sessions are excluded from backups, logs, snapshots and BroadcastChannel payloads. Factory reset restores the default code 000000. Load example venue remains a host-only 0000 fixture. The separate touchscreen lock keeps its own cooldown.

This is a browser interaction gate, not production web authentication. Browser storage and scripts can be altered locally. Firmware must enforce authorization at every network mutation and confirmation route, implement the specified initial code and explicit credential change/recovery paths, and use bounded sessions, durable attempt limits and request protections. Resolve transport protection and session continuity across an IP change before hardware integration; a passcode does not encrypt HTTP. The mock provides no ADAR Change IP bypass, physical recovery implementation or server authentication.

## Change the address on the touchscreen

1. Open **More > Admin settings**, enter the shared admin code, then choose **Network settings**. A fresh panel's setup-screen **Admin settings** button opens the same authenticated settings. The admin code is separate from the optional touchscreen unlock code.
2. Choose **Automatic** or **Static IP**. Automatic uses DHCP with AutoIP fallback. For Static, tap IP address and subnet mask and use the fixed numeric keypad. Gateway and DNS are optional fields on the same fixed screen, with a separate numeric editor for each field. Hostname and other setup remain in the web UI.
3. Press **Apply network**. Input validation and the same administrator/busy/update guards apply on both surfaces. Selection and keypad edits alone send nothing.
4. The panel shows the candidate address and a 120-second countdown. Choose **Keep settings** or **Roll back**. Timeout or an expired admin session restores the confirmed profile. No browser popup is needed for a panel-originated apply.
5. Cancel/close, navigation away from the local network screen, local locking or sleep ends this admin session and discards unconfirmed network edits. Closing a single field editor discards that field edit only. Within one mock browser context, local preview and web settings share a session. Separate SPA and Simulator tabs require separate sign-ins with the same credential.

The keypad and settings/confirmation screens fit 480 × 480 without scrolling. Change the initial admin code from the web Network page when desired. Code changes take effect on both surfaces; they never change the touchscreen unlock code.

## Input validation

The shared model validates the complete static profile before Apply and again before Keep, and rejects invalid imported profiles. The touchscreen also validates each field at Done. Invalid input stays in its editor with an accessible error and does not replace the previous draft field. Cross-field checks run at Apply so the address and mask can be edited in either order. The web interface uses the same complete-profile checks.

- Use exactly four decimal octets from 0 to 255, without whitespace, leading zeros, extra dots, CIDR suffixes or alternate numeric notation.
- The static address must be unicast and usable under its mask. Reject unspecified/0-prefix, loopback, multicast, reserved high ranges, subnet and broadcast addresses. A final octet of 0 or 255 is not rejected when it is a usable host under a wider mask.
- Masks must be contiguous with a supported prefix of /1 to /30. /31 and /32 are unsupported for this panel's Ethernet setup, rather than universally invalid masks.
- A nonblank gateway must be a different usable unicast host in the same subnet. DNS may be blank; otherwise it must be unicast, distinct from this panel and local network/broadcast endpoints. Off-subnet DNS needs a gateway. Valid public DNS remains supported.
- Static link-local compatibility requires mask 255.255.0.0, a blank gateway and excludes the reserved first/last /24 ranges. Automatic addressing is preferred for link-local operation. Link-local DNS is accepted only with a link-local panel address.
- A static panel address cannot match a saved PixLite address. This catches known conflicts only. It does not prove that an unknown device is not using the address or that a gateway/DNS service is reachable.

The address rules draw on R. Braden (editor), [RFC 1122, section 3.2.1.3](https://www.rfc-editor.org/rfc/rfc1122#section-3.2.1.3), October 1989. Link-local restrictions draw on S. Cheshire, B. Aboba and E. Guttman, [RFC 3927](https://www.rfc-editor.org/rfc/rfc3927), May 2005. Its recommendation is to use automatic link-local addressing; retaining bounded manual compatibility here is a product decision, not a claim that static assignment is recommended by the RFC.

Firmware must repeat validation at its mutation endpoints and perform [RFC 5227 address conflict detection](https://www.rfc-editor.org/rfc/rfc5227), S. Cheshire, July 2008, before claiming a new address. The native candidate now uses the pinned lwIP RFC 5227 ACD implementation as well as the saved-controller check. Its three probes, two announcements, timed defense and repeated-conflict withdrawal are exercised with synthetic ARP packets. ACD callbacks do not retry a conflicting trial candidate. The network owner may re-probe the confirmed profile during restoration; an ongoing conflict on that confirmed address stays latched for local recovery. Link reconnects re-probe a previously valid static address. The wrapper blocks static binding on ARP transmit failure, and a 15-second logical probe deadline refuses late completion. The initial 120-second administrator trial is not extended by probing. Returning to a confirmed static profile holds the network lease until readback succeeds; restoration has its own bounded verification window and does not save settings. Physical wire and conflict qualification remain open. A conflict must abort the candidate, retain the previous confirmed profile and present an error. The browser mock does not send ARP or implement a real conflict probe. A syntactically valid address can still be wrong for the attached network; the 120-second confirmation rollback remains necessary.

On 24 October 2026 the validation revision passed 48 model tests and 107 browser checks: 28 targeted validation, 31 panel networking/reload, 28 web administrator/reload and 20 setup/reload. The [targeted validation suite](../tests/mock-network-validation-evaluate.js) reproduces repeated dots, out-of-range octets, ambiguous leading zeros, mask errors, invalid gateway/DNS, known conflicts, correction and rollback. It runs in a disposable profile only.

## Automatic address fixtures and firmware contract

The mock uses a simulated DHCP lease at `192.0.2.10/24`, or `169.254.42.10/16` when the web Network fixture is set to **DHCP unavailable: AutoIP**. Static profile fields and observed automatic addresses are separate. Switching back to Automatic never presents an old manual address as a DHCP lease. The fixture source resets on reload and is not backed up. No lease requests, address probes, ARP, device sockets or host network changes occur.

For real firmware, AutoIP must implement IPv4 link-local selection, conflict detection and defense, rather than adopt the mock address. Link-local addresses serve the same link and are not routable substitutes for a static/routed installation. Reference: S. Cheshire, B. Aboba and E. Guttman, [RFC 3927, Dynamic Configuration of IPv4 Link-Local Addresses](https://www.rfc-editor.org/rfc/rfc3927), May 2005. DHCP/AutoIP transitions and Ethernet recovery remain hardware qualification work.

## Apply and recovery

1. Sign in with the admin passcode, then edit an Ethernet draft while showing the current confirmed address.
2. Validate hostname, IPv4 syntax, usable host address, contiguous mask and gateway consistency. This does not prove address availability or reachability.
3. Choose Apply network settings separately from layout Save or import. Retain the previous confirmed profile and a pending marker.
4. Apply the candidate, show the actual resulting address on the panel, and reconnect over Ethernet.
5. Confirm Keep these settings through the new connection within the proposed 120-second window, with an authenticated admin session on the new connection.
6. On timeout or failure, restore the prior profile. Persist enough state for power-interruption recovery without a restart loop.

For first boot, connect Ethernet and use Automatic. Prefer DHCP and use IPv4 link-local AutoIP if no DHCP address is available, displaying the actual active address. Separately, if the installed network is unavailable, a board-specific wired recovery profile and physical entry method must provide direct-laptop access. Choose and document the actual recovery address and laptop configuration after board qualification. Do not invent an address or substitute a Wi-Fi AP. USB/UART remains an emergency option if the application itself cannot boot.

Network changes, rollback and recovery never send PixLite output or network writes. Expire unsent output requests and never replay past actions after reconnecting. ADAR must rebind and advertise the actual active Ethernet interface values. Assistant discovery visibility does not grant Assistant Change IP support.

Legacy mock backups may contain wireless profiles. Import preserves layouts and the saved Ethernet profile while dropping Wi-Fi settings and forcing Ethernet in the network draft. Import never applies networking. Persistence and export contain no wireless profile or credential.

![Offline panel networking with Automatic selected](assets/mock-panel-network.png)

## Required evidence

The offline admin entry screen uses a rounded translucent card, soft key highlights and a borderless masked entry. Backdrop blur is a browser enhancement with an opaque fallback; no image or font asset is added. Touch targets remain at least 48 pixels high and the screen stays fixed without scrolling. This presentation passed the 26 panel network checks and five reload checks on 24 October 2026. Blur cost on the physical panel is unmeasured and the final embedded renderer may need the opaque treatment.

- Admin setup, wrong/correct code, independent touch/admin permissions, passcode change, idle expiry, logout, credential exclusion and locked reload.
- DHCP/static/hostname edits, authenticated confirmation, timeout/session-expiry rollback and confirmed persistence.
- Invalid address rejection before disconnecting, power-loss recovery and direct-wired recovery without reflashing.
- No radio activation during setup, operation, link failure, update or recovery.
- ADAR rediscovery after Ethernet address changes and no implicit PixLite actions.
- [Web file updates](FIRMWARE-UPDATES.md) over Ethernet, without requiring a flashing cable for normal maintenance.

Hardware verification remains outstanding. The offline mock covers input validation, policy migration and the admin interaction and confirmation/rollback flows only. The two [panel network checks](../tests/mock-panel-network-evaluate.js) and [reload checks](../tests/mock-panel-network-reload-evaluate.js) add 26 and five checks, bringing the browser total to 324. Two automatic-address model tests bring the model total to 39. Run [admin checks](../tests/mock-admin-evaluate.js), reload the disposable page, then run [admin reload checks](../tests/mock-admin-reload-evaluate.js).
