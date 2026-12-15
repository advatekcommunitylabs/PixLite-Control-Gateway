# ADAR responder and Assistant 3 visibility

## Default-on A4-S compatibility, updated 12 November 2026

The user originally requested a switch in both installed editors to advertise the panel as an A4-S for Assistant discovery and IP changes. On 12 November 2026 the user requested discovery by default. A missing policy record now enables this compatibility mode without writing NVS on startup. A saved disabled setting and saved name are preserved across updates and restarts. This is a compatibility identity, not an allocated panel identity. It supersedes the original no-impersonation restriction below only for this mode. Controller discovery continues independently when this switch is off.

The candidate exposes **Network > Read Ethernet status > Advatek Assistant discovery** on the web and **More > Admin settings > Network settings > ADAR** on the touchscreen. Both use the shared administrator code, a versioned persistent setting and the same editable name. Edits do nothing until Save. A fresh read can reconcile an unknown save result. An old policy version cannot overwrite a newer save, including after a settings reload.

When enabled, discovery reports the existing PixLite Mk3 family, OEM 0 and model `PixLite A4-S Mk3`, with the panel's own operational Ethernet MAC, actual address, numeric Gateway version and saved nickname. The installed web editor shows the board and build separately, including the panel release counter. The counter is independent of the ADAR version. No controller MAC, firmware, certificate or credential is copied. The response has an empty `apiVer` list, `inEmergRecovery:false` and `hasWebIf:false`. Assistant's embedded HTTPS management route is not advertised; the panel's authenticated configuration remains directly available on HTTP port 80. The existing firmware-check field is zero and must not be interpreted as PixLite firmware compatibility. No ADAR firmware TCP listener is added.

The installed Assistant 1.1.4 package was read again without execution or modification. Its main-source digest still matches the historical record below. The inspected registry accepts the parsed family/model fields without a family allow-list. Its IP-change UI is disabled by `authenticationRequired`, rather than by an A4-S model-name check. The compatibility discovery response therefore sets `authReqd:false`: the enabled mode, including the new first-use default, permits unauthenticated ADAR network changes on the Ethernet network. HTTP management still requires its administrator code. The administrator can disable the mode in either editor.

The candidate implements Set Network Parameters `0x1203` and response `0x2104` from Advatek Lighting, *Advatek Discovery and Recovery Protocol V1.0*, V20211022 (22 October 2021), section 5.2. The request table on PDF page 7 was visually checked. Requests target the real interface MAC, require valid static or DHCP/AutoIP fields, and must request a persistent change. Temporary-only requests are refused without mutation. The inspected Assistant sends a nonzero Save byte and tries unicast, multicast and then broadcast. The responder supports those routes while keeping the caller's source port.

A bounded handoff uses the existing native network owner and its exclusive lease. Active local editing, competing web mutations, stale authorization or profile revision, known controller-address conflicts, missing link, ACD failure, expired requests and pending-image storage restrictions cannot become a successful reply. Existing DNS is preserved for a static request because ADAR does not carry a DNS field. The owner waits for actual interface readback, attempts one durable Keep and reports success only after the save completes. The original 120-second network deadline and recovery holds remain. Assistant retries coalesce with the same in-flight command or cached result; a reply send failure never repeats an IP write. A subsequent network change invalidates a cached success.

Disabling the mode stops its listener and announcements. The panel's own MAC is excluded from controller scans, and empty-API compatibility responses are not offered for controller adoption. The independent policy record is not part of the cue-profile backup format yet. A failed or uncertain policy write suppresses advertisement until durable state can be reconciled. Profile schema 11 and storage contract 2 are unchanged.

Signed panel builds without an allocated identity now default `ADVATEK_ADAR_A4S_COMPATIBILITY` to `ON`. Explicit build choices remain respected. Unsigned diagnostic builds and builds supplying any allocated family/OEM/check-bit value keep the build default off; explicitly combining compatibility and an allocated identity remains an error. Packet destination information is still required. Host/socket/renderer checks are preparation evidence. Listing, actual IP changes, rediscovery, persistence and unsupported-command silence still require the physical panel and the intended Assistant version. See the [default-on validation record](developer/VALIDATION-ADAR-DEFAULT-2026-11-12.md).

## Historical allocated-identity assessment

Investigation date: 23 October 2026. Requirement: the panel must answer ADAR discovery and should appear in an unchanged Advatek Assistant 3 device list under its own identity.

## Assessment

**An unchanged-protocol discovery responder is feasible in principle. List visibility is supported by static evidence from installed Assistant version 1.1.4, but is not yet demonstrated. Opening the panel's web interface inside Assistant is a separate, stricter compatibility requirement.**

Here, no ADAR changes means no new wire fields or message types and no modifications to Assistant or its existing ADAR code. The panel still needs a responder implementation, either an appropriately licensed existing implementation or new panel-side code conforming to the current protocol. The existing Contact Trigger discovery client is not a responder.

The first required scope is discovery response only. It does not imply support for ADAR Set Network Parameters, firmware upload or emergency recovery. Panel network settings remain editable through its local web interface.

## Evidence

| Source | Observed fact | Limit |
| --- | --- | --- |
| Advatek ADAR V1.0 document, 22 October 2021, sections 3 to 5.1 | Existing discovery envelope and JSON describe identity, network settings, firmware, nickname and web-interface presence | Does not specify Assistant's UI filtering or guarantee third-party compatibility |
| Installed Assistant package, version 1.1.4 | The ordinary discovery request uses all product families (`0xffffffff`) and OEM `0`; all-vendor discovery uses the wildcard OEM | Static inspection of this installed version only; no running discovery test |
| Same package's discovery parser/registry | `prodFamily` is parsed as a number; the parsed response is inserted into a MAC-keyed registry without a family allow-list in that inspected path | Supports list-visibility inference, not proof of end-to-end UI behaviour |
| Same package's renderer | Configuration availability checks web-interface and emergency-recovery flags | Advertising a web interface can expose an action that still fails to open |
| Same package's embedded web connection | Configuration opens `https://<ip>:4443`; a certificate verifier is used; tab naming also requests HTTP `/ver` | Plain HTTP configuration alone is insufficient for this embedded path |
| Internal AA3 records | AA3-111 records historical discovery-schema compatibility problems; AA3-319 describes separation of discovery and registry; AA3-694 records OEM filtering in later development work | Jira/design records are not proof of a currently shipped build |

The installed package's `package.json` reports version 1.1.4. Archive SHA-256: `bb7e1472e8ad3974f46a1602b90031bb56ca917a987d7e682810edb7f9e3ac71`. Inspected member `build/main/app.js` SHA-256: `8e5b2c5eb379b27dab35d4cb132cd5eda86e9060a3a8f4dd52111c34d44e9325`; renderer member `build/renderer/assets/main-DnzoywPN.js` SHA-256: `733f16556b4df3f5fe0aa989ff497967669b4fa92ef151ce8301d086b8aa8e80`. No packaged code, archive or certificates are redistributed here. Inspection did not launch or modify Assistant.

The latest public download version was not established by this investigation. Later AA3.2 design and Jira material must be tested separately; do not extrapolate installed 1.1.4 behaviour to every Assistant release.

## Panel-side discovery contract

**Release requirement.** The touch panel itself must appear as an Advatek ADAR device in ordinary discovery in an unmodified Advatek Assistant. The installed bench discovery client searches for PixLites. It does not announce the panel. The responder is a separate Ethernet service in the panel application, available after the wired interface has a usable address. It advertises the currently running image, including after a successful update or rollback.

Use the [existing ADAR wire contract](PROTOCOL.md). On the selected operational interface, bind UDP port 49151, join the device multicast group `239.255.251.1`, and accept valid multicast and broadcast Discovery Requests (`0x1201`, wire version `0x0101`).

Use Advatek Lighting's [SharePoint ADAR specification, V20211022](https://advateklighting.sharepoint.com/sites/Public/Library/Product/Products/PixLite%20Mk3%20API%20%28Public%29/Advatek%20Discovery%20and%20Recovery%20Protocol_V1.0_20211022.pdf?web=1), sections 5.1.1 and 5.1.2, for discovery framing and response fields. The [PixLite Mk3 API v1.9, V20260617](https://advateklighting.sharepoint.com/sites/Public/Library/Product/Products/PixLite/PixLite%20Mk3/Software%20Documentation/PixLite%20Mk3%20API%20v1.9%20%2820260617%29.pdf?web=1) governs downstream controller commands. The panel's browser upload uses its authenticated HTTP port 80 updater with unchanged signed-image verification. ADAR discovery does not authorize ADAR firmware upload, emergency recovery or a network change.

Validate the complete request before responding: magic, version, message ID, field sizes, family/OEM filter, inclusive MAC range and excluded-MAC list. Respect the protocol's maximum 50 excluded addresses. The panel must remain silent when filters exclude it. Apply the documented random response delay of 0 to 50 ms and rate-limit repeated requests without breaking normal discovery cycles.

Reply with Discovery Response `0x2102` and the current wire version, followed by bounded UTF-8 JSON. For a multicast request, send to `239.255.251.2` at the request's source port. For a broadcast request, use the broadcast address on which it was received, at that source port. Do not assume the client's source port is always 49151 or substitute unicast merely because another device implementation accepts it.

### Identity and capability fields

| Field | Panel policy |
| --- | --- |
| `prodFamily` | A distinct, allocated panel/accessory product-family code; allocation unresolved |
| `oem` | Allocated/authorised OEM value; ordinary 1.1.4 discovery requests OEM `0`, so this is an explicit compatibility gate |
| `prodName` / `prodFamilyName` | Truthful panel model and Community Labs control-panel family; do not identify as a PixLite model |
| `macAddr` | Real MAC of the advertised operational interface, as 12 hexadecimal characters |
| `ipMode`, `ipAddr`, `netmask`, `gateway` | Active runtime settings, including pending candidate settings during a network change; match the actual reachable interface |
| `fwVer`, `nickname` | Actual panel firmware version and saved display name |
| `hasWebIf` | True when the panel has its web interface; separately qualify Assistant's embedded HTTPS opening path |
| `authReqd` | Truthful panel-management authentication state |
| `inEmergRecovery` | False in the normal discovery profile; wired panel recovery is not PixLite emergency recovery |
| `apiVer` | Only APIs actually served by the panel; consuming PixLite API v1.9 does not mean the panel implements it |
| `fwCheckBit`, optional `factIpAddr` | Resolve against the existing schema and panel identity policy; do not invent PixLite firmware compatibility or a nonexistent factory IP |

Outside the explicitly authorized A4-S compatibility mode above, do not use the PixLite Mk3 family code `0x50697833` just to pass a filter. Do not invent an allocated OEM code or claim a PixLite API the panel does not serve. An empty API list is a candidate to test when no management API is advertised, not a proven universal Assistant convention.

There is no web URL or arbitrary HTTP-port field in the supplied discovery schema. Adding a custom URL key would not establish that unchanged Assistant consumes it. Keep the response within the existing schema and test compatibility rather than inventing an extension.

## Three separate integration levels

| Level | Intended outcome | Current assessment |
| --- | --- | --- |
| A: list visibility | Assistant displays the panel's model, name, address and firmware | Recommended required target; promising for 1.1.4, pending identity allocation and bench proof |
| B: embedded configuration | Clicking the panel opens its configuration within Assistant | Conditional; 1.1.4 expects HTTPS 4443 and compatible certificate handling, plus `/ver` naming behaviour |
| C: Assistant management actions | Change IP, identify, restart, firmware and other native actions operate the panel | Not implied by A/B; outside the initial responder scope |

For B, the inspected certificate logic accepts a normally trusted certificate, or checks a custom Advatek trust chain and device identity when normal verification fails. An ordinary self-signed certificate is not a proven solution. No private keys, device certificates or firmware identity may be copied from a PixLite. Do not relax Assistant's certificate checks or require developer trust/debug switches for a customer workflow.

Adding a CA is not, by itself, acceptance evidence. Qualification must check the actual certificate chain, purpose, validity dates and address/device-identity handling in the target Assistant build. Do not infer that a certificate provisioned for a PixLite is valid or appropriate for this panel.

If an authorised per-device certificate/provisioning route is unavailable, retain the direct browser configuration route and report B as unsupported. A small Assistant-side generic accessory/open-browser feature could be considered later without changing ADAR, but would still be an Assistant application change and requires separate approval. Do not describe it as working in an unchanged application.

For C, unsupported commands must leave the panel and controlled PixLites unchanged. Do not acknowledge a successful IP change, firmware upload or recovery operation that was not performed. A discovery-only responder must not bind a firmware-recovery service or reuse PixLite firmware parsing.

## Runtime integration

The overlay includes an Ethernet responder and passes the host packet fixtures. It starts only in a build explicitly configured with an allocated panel family, OEM and firmware check bit. Builds without an allocation keep the responder disabled.

Gateway builds take the numeric ADAR firmware version from `core/gateway_release.h`. The signed descriptor retains its own monotonic update sequence for signed upgrade and rollback checks. The supplier SDK and previously installed images retain their own version reporting.

The panel is both an ADAR client for discovering PixLites and an ADAR device for being discovered. Keep those roles and socket ownership separate. The client uses its own source port/response-group subscription; the responder owns the device port/group. Dispatch by validated message ID and interface so responses never recursively trigger responses.

Use the existing family filter to keep the panel and other panels out of the controllable PixLite list. This must not require changing the sibling Contact Trigger client. Do not proxy one discovery identity per downstream PixLite; the panel advertises itself once for the active operational interface.

Network apply, rollback and link changes must rebind the responder and refresh advertised runtime values. Suspend it while no operational address is usable. No wireless setup AP is permitted; recovery and operational discovery use the qualified wired profile. Discovery must not trigger output commands, credential disclosure or web login bypass.

## Qualification plan

1. Obtain the panel's product-family, OEM and firmware-check allocation and agree the exact identity JSON, including the API fields.
2. Host packet fixtures cover wildcard and exact filters, MAC range boundaries, exclusions, truncated packets, wrong magic/version/IDs, oversized lists and valid multicast/broadcast responses.
3. Run a discovery-only responder on an isolated test network with no PixLites or field outputs attached. Use an unmodified, identified Assistant build. This is a proposed test, not authority to run it now.
4. Verify the device row, model/nickname/address/version, rediscovery without duplicates, offline ageing and no automatic management/output writes. Capture only approved, redacted evidence.
5. Test ordinary discovery with the authorised OEM value. A debug/all-vendor-only result does not pass the normal-user requirement.
6. Repeat on DHCP, AutoIP and static Ethernet, after address confirmation or rollback, and after application update or rollback. Check that the same panel appears once with its actual interface MAC, address and running version.
7. Qualify embedded HTTPS and `/ver` separately using an authorised trust route. Report list-only and embedded success independently.
8. Check unsupported management actions cause no mutation; repeat the matrix on the current production Assistant version and any intended AA3.2 release build.

Release claim: **ADAR discoverable in Assistant <tested version>** only after level A is observed. Claim **configurable inside Assistant** only after B passes. The installed bench firmware includes the ADAR client. Live client discovery, responder operation and Assistant visibility still require Ethernet bench tests.
