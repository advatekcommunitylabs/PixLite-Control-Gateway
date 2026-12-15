# Planned architecture

No firmware exists in this repository yet. Paths below describe the intended source structure.

## Technology decisions

| Layer | Proposed choice | Reason and condition |
| --- | --- | --- |
| Panel graphics | LVGL 9.x | Embedded widgets and explicit memory/render control; exact version pinned only after supplier SDK evaluation |
| Firmware | C++ with a board support layer | Reuse portable Contact Trigger policy where appropriate; prefer Arduino-ESP32 if it can support the verified board; use ESP-IDF if vendor drivers or display stability require it |
| Web configuration | Vite, TypeScript; evaluate Vue 3 and selected PrimeVue 4 components | Match Toolbox patterns where asset budgets allow; build assets on a development computer and serve compressed output locally; no Node process on the panel |
| Icons and brand | PrimeIcons 7.0.0 subset and Advatek brand tokens | Same icon vocabulary in web and LVGL; build-time conversion for the panel; no full icon pack or private Toolbox package dependency |
| Device transport | Verified PixLite Mk3 HTTPS request/response | Bounded clients with intended identity and trust validation; qualify board memory/trust provisioning; defer WebSocket until a measured need; no implicit plaintext fallback |
| Persistence | Versioned configuration, atomic two-slot storage | Validate before commit; retain prior valid state through failed writes |

The panel cannot run a Vite web application as its LCD renderer. LVGL draws the on-device interface; the browser renders the configuration UI. Both consume the same configuration and status models. The supplier SDK may force a different LVGL major or framework. Record that decision at M0 rather than mixing incompatible APIs. Measure a minimal PrimeVue build before committing to the complete browser stack; shared Toolbox styling does not justify unbounded flash, RAM or download costs. See [brand and icon implementation](BRAND-AND-ICONS.md).

## Runtime ownership

```mermaid
flowchart LR
    Touch[Touch events] --> Intent[Validated action intent]
    Browser[Browser configuration] --> Config[Validated config snapshot]
    Config --> UI[LVGL presentation task]
    Config --> Intent
    Intent --> Scheduler[Per-target queues and fair scheduler]
    Scheduler --> Clients[Bounded PixLite clients]
    Clients --> Cache[State and result cache]
    Cache --> UI
    Cache --> Browser
    Discovery[Explicit ADAR discovery] --> Candidates[Candidate list and MAC/IP reconciliation]
    Candidates --> Browser
```

The graphics task owns LVGL objects. Network workers publish immutable state snapshots or bounded messages, never mutate widgets directly. Touch handling never waits for HTTP. Start with a maximum of two simultaneous device requests and one in flight per target; measure socket, stack and heap costs before increasing this limit.

Separate transport reachability from presentation: pause commands immediately, hold the previous status for three seconds, then show Reconnecting until 15 seconds from first loss and Offline after that; require two stable seconds to recover without discarding setup. Reconcile media only from complete successful reads; never treat a failed, partial or missing-card response as deletion. Hide invalid operator cues while retaining repairable mappings. See [connection and media rules](CONNECTION-AND-MEDIA.md).

One offline controller must not consume every scheduler slot indefinitely. Apply per-target backoff and fair scheduling. Use separate per-target pending storage; Contact Trigger's single global latest-action mailbox must not be copied unchanged because one target could erase another's pending cue.

Proposed module layout:

```text
firmware/
  core/             target identity, config, actions, groups, state policy
  protocol/         ADAR discovery and PixLite request/response adapters
  platform/         HTTP, network, storage, clocks and diagnostics
  boards/           exact display, touch, Ethernet and recovery bindings
  panel/            LVGL screens, widgets and presentation
web/                local configuration application and preview
tests/              portable fixtures, fake devices and failure cases
tools/              reproducible asset and release packaging
```

The protocol layer has separate ADAR client and responder roles. The responder owns UDP 49151 and the device multicast subscription; the client retains separate response reception and a PixLite-family filter. Both bind only to the selected operational interface and update after network apply/rollback. No changes to existing Assistant or sibling ADAR code are assumed. See [ADAR responder](ADAR-RESPONDER.md).

## Boot and release delivery

The ESP-IDF second-stage bootloader owns application slot selection and first-boot rollback. The panel's HTTPS application serves both configuration and authenticated file-based application updates. An update streams into the inactive slot, preserves per-device identity and settings, and switches boot selection only after validating the signed release. The Ethernet discovery responder advertises the active application. The USB service path remains available for initial commissioning and recovery. Both browser-upload updates and panel visibility in ordinary ADAR discovery are release gates. See [firmware updates](FIRMWARE-UPDATES.md) and [ADAR responder](ADAR-RESPONDER.md).

## Multi-controller command policy

- Targets have stable local IDs tied to MAC identity, not an IP alone. DHCP may change addresses. A different identity requires explicit rebinding.
- Build an immutable group dispatch snapshot containing membership, target identity, media bindings and configuration revision. Validate every member before sending anything. Validation failure blocks the entire group dispatch.
- Once dispatch begins, results can diverge. There is no distributed transaction, automatic rollback or synchronisation guarantee.
- Record queued, in-flight, accepted, verified, failed, expired, superseded and unknown states per member. If a readback cannot identify the command's effect, retain Unknown rather than infer success.
- Never automatically retry a write with an uncertain outcome. Retry reads with bounded backoff. A user can explicitly issue a new command.
- Expire unsent actions after 2 seconds. Serialise mode actions per target; the newest unsent mode action supersedes older unsent mode actions for that target. Record supersession in the original group's result.
- Intensity is a separate coalescing lane. Release override cancels unsent intensity values before dispatch, so an older slider event cannot reapply the override.
- Reconnect, discovery, configuration save, boot, recovery and page navigation do not generate output commands.
- Polling reflects external changes from other clients. Do not automatically reassert the panel's preferred state over another operator.

## Proposed configuration model

| Object | Principal fields and invariants |
| --- | --- |
| Root | schemaVersion, revision; migrations validated before atomic save |
| Network | Ethernet only; Wi-Fi and Bluetooth disabled; no wireless profiles or setup AP; DHCP/static IPv4, mask, gateway, DNS and hostname; confirmed/candidate revision and rollback marker; no silent uplink switching |
| Target | stable id, MAC, displayName, host hint, credential reference, supported API/capabilities |
| Group | id, name, unique target IDs; deleting a member reports affected cues |
| Cue | id, label, built-in icon ID, accent, target/group ID, repeat and per-target action/media binding |
| Page | id, title, ordered cue IDs, maximum six visible tiles |
| Display | brightness, idle timeout, home page, local lock; independent of lighting intensity |

Secrets are stored separately from exported configuration. Redacted import on the same panel preserves existing referenced secrets; a different panel requires re-entry. Reject dangling IDs, duplicate identities, unknown icon IDs, unsupported capabilities, excessive lengths and resource-limit violations. No arbitrary HTML, scripts or user-provided URLs in labels or artwork.

The shared web/local administrator passcode authorizes panel IP/subnet edits, apply and confirmation, independently of the touchscreen unlock code. Sessions expire after five minutes of inactivity. The network apply state machine retains the confirmed profile while testing a candidate. An authenticated confirmation through the new connection commits it; timeout, admin-session expiry or failure restores the prior profile. Persist pending state before applying so power loss has a deterministic recovery path. General configuration saves/imports must not activate network drafts. See [network configuration](NETWORK.md) for fields, timing proposals and acceptance cases.

## Web service and security requirements

Local configuration traffic terminates at the panel; browsers do not talk directly to PixLites. Use authenticated configuration routes, bounded sessions, Origin/CSRF checks on mutations, rate limits and escaping for device/media names. Separate read-only preview from explicit output operations. Use device-specific initial setup credentials and a board-qualified wired commissioning/recovery profile. Keep both radio stacks disabled. Verify the actual recovery entry input at M0.

Never log passwords, authentication query strings or password-derived hashes. Treat the PixLite authentication hash as a secret. Prefer validated HTTPS to controllers when its certificate and memory requirements can be supported. Plain HTTP on a trusted local network, if retained, must be an explicit documented choice. Never silently disable certificate validation. Panel web TLS and credential provisioning are decisions to resolve before beta; a local password alone does not encrypt HTTP.

## Resource controls

Bound target/group/page/media collections, response sizes, logs, UI object counts and pending requests. Reject oversized data visibly. Refresh media one target at a time and paginate the presentation from bounded cache. No NVS write for every slider movement. Precompile icons/fonts and bound uploaded artwork decoding against actual display and memory budgets. Test NVS writes and web asset reads while the LCD is active because graphics/network/flash contention may depend on the exact board.
