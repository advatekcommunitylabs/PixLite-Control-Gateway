# ADAR discovery default, 12 November 2026

The user requested that the panel appear in ADAR by default, with Assistant-based network changes to be tested later on this PC. USB and Ethernet were reported connected by the user; this work did not enumerate or contact the panel.

## Change

When no policy record exists, the native policy loader now returns enabled discovery, the name `Advatek Touch Panel` and epoch 1. It performs no startup storage write. Existing saved names, enabled/disabled choices, epochs and malformed-record refusal remain intact. In particular, an explicit saved opt-out is not overwritten by an upgrade.

Signed firmware without an allocated identity defaults the compatibility build option to on. Unsigned diagnostics and builds supplying an allocated identity retain their previous build default. Explicit build choices remain respected, and combining an allocated identity with compatibility still fails configuration.

The existing response uses A4-S compatibility identification, the panel's own Ethernet MAC, active network values, saved name and actual running panel release. It advertises no PixLite API or recovery service. This mode permits standard unauthenticated ADAR network changes; web and touchscreen Network settings retain their explanatory text and administrator-controlled disable switch. No wire format, network owner, retry policy, credential, controller playback or output behavior changes.

## Checks

- The CMake fixture executes the production default/option block. Seven cases pass: signed first-use on, explicit signed off, unsigned default off, explicit unsigned on, and isolated defaults for each allocated identity field.
- The native protocol host suite passes, including default-on without NVS commits, a command handoff from the default policy, saved disable/name/epoch surviving a restart, malformed stored records, authorization/version fencing, uncertain-store quarantine, discovery codecs, responder routing/silence, network-owner readback and rollback guards.
- Strict TypeScript checks pass. The installed asset check passes with 429442 raw bytes and 127876 embedded bytes, including its manifest. An initial ordinary-embedded check correctly rejected the installed bundle's different connection policy; its output is retained alongside the successful `--panel --check` result. No browser assets changed.
- Candidate 80 built, was signed and passed image-contract verification for ESP32-S3 revision 2, profile schema 13 and storage layout 2. Signed size: 1445888 bytes. SHA-256: `ff4aa8f909a1995f08affd74963fd30f1eacdb8c11319c07df2429922d4bbf99`.
- All 55 native overlay inputs match the prepared SDK. Only the policy loader and main CMake source differ from candidate 79. All effective SDK settings and previous custom CMake options remain unchanged apart from release 80. Candidate 79's PSRAM XiP configuration is retained.

Private logs, prior SDK artifacts and package verification are referenced by `.local/current-adar-default-review-path.txt`. Candidate 80 is uninstalled. Automatic approval review previously rejected USB flashing with `blocked by policy`; no retry or alternate installation route was attempted. No USB, ADAR, panel API or controller traffic occurred, and no IP setting was changed. Source and host tests do not establish Assistant list visibility or physical network persistence.

## Later physical test

Use a separately coordinated panel-only test. First record the current running release, actual Ethernet MAC, IP/mask, addressing mode and recovery access. Discover from Assistant on this PC and verify the exact panel identity, distinguishing it from real A4-S/E16-S controllers. Preserve the starting panel network settings, select a conflict-free address reachable from the PC, and issue one deliberate panel IP change. Check actual interface readback, rediscovery under the same MAC and authenticated web access, then test persistence and restore the original settings with independent readback. Keep USB available for recovery. Do not alter the PC adapter or any controller, infer success from a reply alone, or automatically repeat an uncertain write.

This is a pending test plan, not an allocation or schedule. Physical discovery, network changes and any publication gates remain open.
