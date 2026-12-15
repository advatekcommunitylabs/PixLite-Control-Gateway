# Initial backlog

All items are open. These IDs are local planning references, not GitHub issue numbers.

| ID | Work item | Completion criterion | Milestone |
| --- | --- | --- | --- |
| TP-001 | Identify delivered panel and obtain supplier SDK | Hardware checklist records exact revision, power, pin map, memory and recovery | M0 |
| TP-002 | Decide and pin firmware framework/LVGL versions | Supplier example builds; architecture decision records license and version constraints | M0 |
| TP-003 | Implement isolated board display/touch adapter | Colour, orientation, touch-edge, backlight and recovery evidence | M1 |
| TP-004 | Implement shared config and presentation state | Bounds, migration, stable identities and redacted import/export fixtures | M2 |
| TP-005 | Build six-tile LVGL shell with fake state | Cue, device, intensity, offline/partial/unknown and setup screens work on board | M1 |
| TP-006 | Build web wizard and layout editor | Full mock journey and 480 × 480 preview; save/preview generate no output | M2 |
| TP-007 | Review reusable Contact Trigger modules | Record exact source revision, tests, licenses and adaptations; preserve that repository | M3 |
| TP-008 | Implement discovery and read-only PixLite client | ADAR/version/auth/media/status fixtures and bounded bench reads pass | M3 |
| TP-009 | Implement single-target action/result policy | Explicit output actions, protocol-error handling, readback and uncertain outcomes pass | M3 |
| TP-010 | Implement per-target scheduler and group cues | Fair scheduling, preflight, immutable dispatch snapshot, partial and superseded results | M4 |
| TP-011 | Implement persistent setup and security | Atomic storage, device-specific onboarding, authenticated config, recovery and secret redaction | M2 to M5 |
| TP-012 | Qualify two-controller and resource behaviour | Complete failure matrix, timing and 24-hour soak evidence | M4 to M5 |
| TP-013 | Package beta and write illustrated user guides | Reproducible board-specific artifact, checksums and successful fresh-user installation | M5 |
| TP-014 | Implement Advatek styling and shared PrimeIcons pipeline | Pinned SVG manifest, web subset, reproducible LVGL conversion, font/license decision and light/dark contrast review | M1 to M5 |
| TP-015 | Implement editable panel networking | Persistent Network page; Ethernet-only DHCP/static IPv4 and hostname; Wi-Fi/Bluetooth disabled; separate apply/confirmation, timeout rollback, power-loss recovery and tests from NETWORK.md | M2 to M5 |
| TP-016 | Implement discovery-only ADAR responder and qualify Assistant visibility | Allocated identity; existing wire/schema; filter and response fixtures; distinct client/responder sockets; observed normal-mode row in unchanged Assistant; network-change rediscovery | M3 to M5 |
| TP-017 | Assess embedded configuration inside Assistant | Verify production HTTPS 4443/trust requirements, authorised per-device provisioning and `/ver` naming; report separately from discovery, without trust bypass or claimed PixLite API support | Conditional after TP-016 |
| TP-018 | Implement Ethernet web file updates | Exact-board application artifact validation, bounded inactive-slot upload, authenticated administration, boot health confirmation, rollback and wired recovery evidence from FIRMWARE-UPDATES.md | M0 to M5 |

Parallel work can proceed on fake-state web configuration and portable models while hardware information is pending. Output integration must wait for the relevant fixture and hardware gates.
