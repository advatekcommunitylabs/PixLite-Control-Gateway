# Implementation plan

Planning baseline: 23 October 2026. Every feature below is unimplemented unless a later evidence record says otherwise.

Offline prototype checkpoint: [mock/](../mock/README.md) implements browser-only cue screens, configuration drafts, simulated device/group outcomes, intensity and network confirmation/rollback. This is partial interaction evidence for M1/M2, not completion of their firmware/hardware gates. See [OFFLINE-MOCK.md](OFFLINE-MOCK.md).

## Product boundary

The panel is the everyday control surface. The browser is the configuration surface. A user should not need to edit firmware to add a PixLite, rename a cue or change a layout after installation.

The first release targets PixLite Mk3 only. It operates media stored on each controller. It does not stream pixels, record or upload shows, configure PixLite networking, run ADAR recovery, or implement RDM, DMX, Art-Net or sACN output. RS485, relays, Bluetooth, voice control and physical trigger inputs are outside the first release.

### First release scope

| Area | Planned behaviour |
| --- | --- |
| Controllers | Stable saved IDs associated with MAC addresses; discovery plus manual IP entry; explicit adoption and credentials per controller |
| Panel discovery | Respond to existing ADAR Discovery Requests under a distinct allocated identity; qualify list visibility in unmodified Assistant 3; embedded configuration is a separate conditional target |
| Playback | Select a recorded scene or playlist; Play once or Loop; Blank outputs; Return to Live |
| Colour | Optional dedicated panel page with a wheel and 8-bit RGB/RGBW/RGBWX sliders; explicit RGBCCT warm/cool mapping; compatible groups only; no command while selecting a colour; offline mock implemented, real configuration readback and 16-bit support remain unverified |
| Monitoring | Read-only powered A-Series output current, voltage and fuse states where reported; distinguish electronic/physical fuse faults, unavailable values and stale data; derived watts only with valid output voltage/current |
| Intensity | Absolute level and release of programmed intensity for Pixels or a supported Aux output; clearly identify affected output |
| Cues | Hide operator cues with confirmed missing or unassigned files; retain mappings for repair; label, built-in icon, accent colour, target device or group, per-device media binding and repeat choice |
| Groups | Named membership; resolve and validate every member before dispatch; report each result and partial failure |
| Protected actions | Optional command, per-scene/per-playlist and cue prompts with editable messages, single-use expiry and dispatch revalidation; group Blank always requires confirmation; offline mock implemented |
| Touchscreen | Fixed venue control screens; Devices only for multiple configured controllers; automatic single target; named selections for group commands; list scrolling only; long content paged; discovery/setup on web with passcode-gated More Admin settings for cues and More Network settings |
| Web setup | First-use address instruction with empty controller configuration; factory reset; Network, discovery, target credentials, media selection, groups, cue/page editor, preview, backup/import and diagnostics |
| Editable networking | Shared web/local admin code, generated on first use or factory reset, and five-minute idle session for web and More network settings; automatic DHCP/AutoIP default, static IP/mask and optional routing; hostname on web; Wi-Fi and Bluetooth disabled; separate apply, confirmation and rollback |
| Visual system | Advatek orange by default and after factory reset; bounded JSON palette upload with draft preview and fixed/theme cue accents; PrimeIcons 7.0.0 subset shared between browser and embedded assets; font embedding reviewed before beta |
| Splash, wake and lock | Readiness-based branded startup with background local resource preparation and a subtle progress bar; uploaded raster splash/wake artwork, editable full-screen wake prompt, optional panel passcode and independent inactivity auto-lock; offline interaction mock implemented, embedded resources and recovery remain unqualified |
| Firmware updates | Application image selected in the local web interface over Ethernet; board/image validation, inactive-slot update and boot confirmation/rollback; initial install and emergency wired service remain board-dependent |
| Recovery | Time-limited local setup access and documented physical entry method, subject to board verification |
| Installation | Board-specific release download and illustrated guide, with a reproducible contributor build |

Design ceilings are 16 saved controllers, 8 groups, 8 pages with 6 cue tiles per page, and 128 cached media entries per controller. These are resource budgets to test, not advertised supported capacities. Cache overflow must be visible and must never truncate filenames into another valid selection. Initial hardware acceptance requires two PixLites; larger capacity remains experimental until measured.

The web mock now has a pinned Vite production build, minified assets, verified gzip packaging and a 128 KiB repository growth guard including all three interface languages. These prepare web files for storage; the actual board partition, embedded server and native LCD implementation remain unqualified. See [web asset build](WEB-ASSETS.md).

### Deferred scope

Arbitrary fonts, free-form widget placement, animations, scheduling, remote/cloud control, test patterns requiring Administrator access, and multiple panels coordinating shared ownership. Uploaded splash/wake artwork and browser playback controls now have offline prototypes; firmware and hardware support remain unimplemented. No browser output test is hidden inside Save or Preview.

## Milestones and dependencies

| Milestone | Deliverable | Exit evidence | Depends on |
| --- | --- | --- | --- |
| M0: board identification | Exact revision, schematic, SDK, pin map, memory and recovery record | Vendor example compiles; recoverable upload path documented; display and touch IDs confirmed | Physical panel and supplier information |
| M1: graphics prototype | Board display/touch adapter and six-tile screen using fake device state | Correct 480 × 480 orientation; all touch edges work; dim/wake behaviour; UI survives save/network stress | M0 |
| M2: configuration prototype | Local browser wizard, fake discovery/media, cue editor and panel preview | Full offline journey; invalid config rejected; atomic storage and redacted export/import demonstrated | Portable config model; can overlap M0/M1 |
| M3: single PixLite | Read-only discovery, identity/version/authentication, file list and status; then explicit controls | Fixture tests pass; authorised bench readback distinguishes accepted, verified, failed and unknown outcomes | M0, transport contract |
| M4: multiple PixLites | Two independent targets, per-device queues, groups and failure UI | Two-device test; one offline target does not block another; mixed results visible; no reconnect replay | M1 to M3 |
| M5: community beta | Matching firmware package, guides, recovery, diagnostics and validation report | Full acceptance matrix; fresh-user installation; licenses and bundle contents checked | M4 |

M0 blocks any claim that the ordered panel is supported. M1 and M2 can use synthetic state before device integration. Avoid calendar promises until the vendor SDK and board revision are known. Track work in the [backlog](BACKLOG.md).

Network configuration is a continuing user function, not a first-boot-only wizard. M2 covers its draft/validation interface; M5 requires verified apply, timed confirmation, rollback, power-interruption handling and physical recovery. See the [network requirements](NETWORK.md).

The panel's ADAR responder is an additional required role alongside its PixLite discovery client. M3 includes protocol fixtures and identity allocation; M5 includes observed list visibility in an unchanged, identified production Assistant build. Do not change the ADAR wire protocol or Assistant discovery code to achieve this. Embedded configuration has separate HTTPS/trust gates and is not inferred from a device row. See the [responder investigation](ADAR-RESPONDER.md).

## Acceptance targets

These are proposed engineering targets, not measured performance:

- Local touch feedback within 100 ms at the 95th percentile under the specified acceptance workload.
- At least 20 UI updates per second during interaction on the main cue page, with no sustained tearing or display drift.
- Connection loss pauses target commands immediately; hold the previous status for three seconds, then show Reconnecting until 15 seconds from first loss and Offline after that; require two stable seconds to recover while retaining setup and cached media. Confirm deletion only through a successful complete file list. See [connection and media rules](CONNECTION-AND-MEDIA.md).
- Visible-target status polling around 1 second; background devices around 5 seconds, with adaptive backoff and explicit age.
- Proposed command expiry of 2 seconds before dispatch; transport timeout and readback deadline measured separately.
- Response bodies capped at 64 KiB pending fixture review; over-limit responses produce a clear error without heap exhaustion.
- A 24-hour two-controller soak with repeated page changes, polling, intensity adjustments and configuration saves. Record free internal heap, largest free block, PSRAM usage, reconnects and resets.

Measure actual packet-to-status latency separately from touch feedback. An immediate pressed animation is not proof that a PixLite changed state.

## Definition of a supported release

Only publish firmware as supported for a named board revision after [validation](VALIDATION.md) passes. The last gate is [physical LCD colour calibration and configurable brightness](VALIDATION.md#final-release-gate-physical-lcd-colour-and-brightness) on the final image and supported display revision. Include pinned toolchain/library versions, build instructions, checksums, board metadata, known limitations and measured device capacity. A desktop preview or compile result alone does not satisfy this requirement.
