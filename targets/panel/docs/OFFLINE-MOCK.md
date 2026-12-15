# Offline mock checkpoint

23 October 2026. The implementation is under [mock/](../mock/README.md). It is a self-contained browser prototype, with no firmware, LVGL runtime, ADAR service or device communication.

25 October workspace revision: the device-facing SPA has an Overview, hash navigation, a global configuration save bar and an optional embedded panel preview. Example-device creation, test controls and engineering notes live only in Simulator. The SPA retains a short preview notice. The host review build shares local preview state between those tabs; the embedded build excludes Simulator and its coordination code. See [web workspace](WEB-WORKSPACE.md).

The shared-admin and cue revision adds authenticated SPA access, a shared web/local credential, generated reset codes shown only on the unlocked panel, separate friendly media lists and local scene/colour cue setup. See [admin access and cues](ADMIN-AND-CUES.md). That shared-admin checkpoint recorded 499 browser checks and 50 model tests. Later audit results below supersede those totals.

## Implemented interactions

- A logical 480 × 480 panel with cue pages, device detail, Pixel/Aux intensity, colour picker/presets, explicit Live mode, member results, Ethernet network address, dim/wake and local touch lock.
- Direct scene/playlist browsing on the panel and web interface, with explicit Play and once/loop repeat. Groups list shared filenames. Pixels and output-configured Aux 1 have independent manual intensity controls on both surfaces.
- Missing microSD disables and greys scene/playlist controls with an explicit error. Cached media cues are also blocked; removal during dispatch fails the affected member without retry, and reinsertion never replays. Card state is a runtime fixture.
- Optional dedicated Colour page with a wheel, hex entry and three to five channel sliders, explicit RGBCCT mapping and compatible-group checks.
- Web Output controls for colour/Live with RGB sliders and group member mode readback. Choosing a colour does not dispatch it; Apply is explicit and Draft preview disables output actions.
- Read-only A-Series power/fuse views on both surfaces, gated by immutable fixture capabilities. Electronic trips, physical blown fuses, absent bank power, stale/offline readings and unavailable telemetry are distinct. Watts require valid output voltage/current. See [COLOUR-AND-MONITORING.md](COLOUR-AND-MONITORING.md).
- Web editing of cue labels, the pinned PrimeIcons subset, target/media bindings, repeat, accent, ordering, page names, device names, groups and display settings.
- Draft/saved visibility for command types, individual cue buttons and per-controller scene/playlist files. Hidden items remain restorable in configuration; no output is changed. Empty states and backup compatibility are covered. See [VISIBILITY.md](VISIBILITY.md).
- Separate saved configuration and draft preview. Save/preview/import do not trigger simulated output actions.
- Fixture discovery/adoption, availability changes, preflight block, partial dispatch and uncertain outcomes without retry.
- Per-controller Reconnecting/Offline states with a three-second quiet debounce, 15-second total outage deadline, two-second stable recovery and 240 ms status crossfade, retained setup and immediate target command blocking. Confirmed media deletions hide invalid operator cues and files while retaining editable mappings; reconnect refreshes cached media without replay. See [connection and media](CONNECTION-AND-MEDIA.md).
- Independent panel networking draft, validation, candidate apply, 120-second confirmation or explicit rollback. No actual network settings are changed.
- Redacted mock backup/import and local persistence of non-secret settings plus separate salted passcode verifiers. Import does not apply networking.
- Optional command/cue confirmation prompts with editable messages, captured requests, 30-second single-use expiry and dispatch revalidation. Group Blank remains mandatory.
- JSON palette upload with draft preview, theme/fixed cue colours, readable custom accent text and restore-to-orange defaults. Palettes and policies persist in backups. See [protected actions and palettes](PROTECTED-ACTIONS-AND-PALETTES.md).
- Light/dark configuration views and proportional panel scaling at narrow widths.

- Display image upload, startup splash, single editable full-screen wake prompt with automatic text contrast and official logo, optional passcode keypad and independent inactivity auto-lock. Images and non-secret options persist; passcodes are excluded from backups. See [DISPLAY-AND-LOCK.md](DISPLAY-AND-LOCK.md).

- Separate network admin passcode setup/sign-in, five-minute idle expiry, passcode change, cooldown and locked reload. Expiry or logout rolls back pending network changes. This is an interaction gate without a server authentication boundary.
- Ethernet-only network configuration and legacy-backup migration discard retired Wi-Fi profiles. Wi-Fi and Bluetooth are disabled by policy.
- Local firmware-file selection and SHA-256 fingerprinting with simulated update/restart, health check, failure and rollback. No image compatibility verification or flashing occurs.

## Checks and limits

The workspace revision passes all 414 existing browser checks, 34 new SPA/cross-tab checks and 48 Node model tests. Eighteen additional direct checks against the actual embedded build confirm startup, all 13 routes, the optional preview, local resources and absent host tools. Both preview states fit the tested 390-pixel-wide SPA without horizontal overflow. Existing panel suites run on the Simulator entry; the new workspace suite exercises the actual device interface and separate Simulator. These remain browser and model evidence only.

- Thirty-nine Node model tests cover group/media identity, input validation, resource bounds, credential redaction, RGB parsing, capability gates, fuse types, missing samples and valid wattage calculations.
- Eighty-nine browser interaction checks pass for the main flows, including output invariants on save/network changes/import, partial/unknown outcomes, intensity release, wake, discovery and group mapping. Additional checks cover explicit colour application, per-device/group colour, Live preserving overrides, monitoring faults, stale/offline readings and unsupported E-Series telemetry. Confirmation expiry is exercised with controlled timer ticks.
- An additional 22 display/lock checks and four reload checks pass, for 115 display/control browser checks. These cover image normalization, passcode verifier storage, first-touch consumption, wrong/correct entry, auto-lock, import re-enrolment, cooldown and protected reload.
- Fifteen firmware/network-policy browser checks also pass, giving 130 browser checks before the administrator additions.
- Twenty-four admin checks and four admin reload checks also pass, giving 158 browser checks before the availability additions.
- Twenty-four connection/media browser checks also pass, giving 182 browser checks before status stability additions. Clock-controlled interruption tests include more than ten seconds and a simulated one-hour disconnect. This is browser evidence, not a hardware soak. The administrator checks cover edit/apply gates, IP/subnet persistence, expiry rollback, independent touchscreen permissions, credential exclusion and reset.
- Twelve status stability checks also pass, giving 194 browser checks before protected actions and palettes, including controlled flapping, two-second recovery, a running crossfade, stable notice geometry and reduced-motion handling.
- Thirty-one protected-action/palette checks and five reload checks also pass, giving 230 checks before the Colour page additions. They cover custom wording, cancellation, expiry, captured targets/levels, changed media/connectivity/Aux gates, palette validation, fixed accents, readable custom themes, backup persistence and orange reset defaults.
- Twenty-nine Colour page checks also pass, giving 259 before venue-operation additions. They cover RGBW/RGBCCT arrays, W/X order, mixed/unknown layout gates, preview-only inputs, optional navigation, captured white levels and full-size slider targets. See [Colour page](COLOUR-PAGE.md).
- Thirty-four venue-operation checks pass, giving 293 total, including fixed screens, conditional Devices, saved target presets, setup separation and paged long content. See [venue operation](VENUE-OPERATION.md).
- Twenty-six local-network checks and five reload checks pass, giving 324 total, including initial code 0000, custom code preservation, AutoIP fixtures, fixed keypad entry, static apply/rollback and authorization expiry.
- The previous full 324-check checkpoint passed against the Vite production build. The wake revision passes 89 main and 28 display/reload checks; the suite now contains 326 checks, with unrelated suites not rerun for this revision. Resource observation shows one local minified JavaScript bundle and one local CSS file. CSP sets `connect-src 'none'`.
- Responsive checks at 1440 px and 390 px found no horizontal overflow; panel controls retain at least 48 × 48 logical-pixel targets. The logical panel remains 480 × 480 and scales to 336 px on the tested narrow view.
- JavaScript syntax and documentation-link checks pass. Browser console checks showed no application errors.

Browser checks use loopback HTTP. Vite supplies the build-time surface flags, so direct-file opening and the legacy source server are not supported assessment routes. Vite is a pinned build-time dependency; no development client or runtime external dependency is shipped. No public hosting was used. See [web asset packaging](WEB-ASSETS.md) for the measured 64.0 KiB gzip package, growth guards and hardware limits.

Browser evaluation source: [mock-browser-evaluate.js](../tests/mock-browser-evaluate.js). It is a Playwright `page.evaluate` function for a disposable browser context, and resets that context's demo state. Model tests: [mock-model.test.cjs](../tests/mock-model.test.cjs).

These checks do not establish native touchscreen responsiveness, LCD memory/performance, live protocol correctness, real network recovery, real controller results, or Assistant compatibility. No arbitrary-layout editor, web authentication backend, or production packaging is implemented. Uploaded splash/wake artwork and a local passcode touch lock are implemented in the browser only. Fonts use available system fallbacks; brand/font approval remains open.

The mock can be assessed through the loopback-only Vite production preview or inspected through the optional source server. No public hosting, cloud service or hardware slot is required.

First-use checkpoint: empty factory profiles show the current panel IP and web setup instructions. The new 20 setup/reload checks and 89 main checks pass; 40 model tests pass. The browser suite now contains 346 checks. See [FIRST-USE.md](FIRST-USE.md).

Startup checkpoint: a static branded splash covers module loading, then five local readiness milestones prepare assets and the saved screen before an automatic fade. The startup suite adds 15 checks, bringing the full suite to 361. This revision passes 152 selected browser checks and 40 model tests. See [STARTUP.md](STARTUP.md) for timing and hardware evidence limits.

Applicability revision: 195 targeted browser checks and all 50 model tests pass. Protected-action/visibility settings explain missing capability, media or controllers, preserve saved values and reject unavailable edits. Core output guards remain in force. The broader previous checkpoint is historical; unrelated browser suites were not rerun.

Individual scenes and playlists support controller-specific confirmation messages under Protected actions. Rules apply through direct playback and mapped cues, including groups. They do not inspect playlist transitions or external commands. See [protected actions](PROTECTED-ACTIONS-AND-PALETTES.md).

## Code audit and scene-list revision, 24 October 2026

All 61 Node tests and 590 browser checks pass, including 31 on the actual embedded build and seven narrow-layout checks at 390 pixels. Fixed defects, reproduction coverage and remaining boundaries are in [the audit record](CODE-AUDIT-2026-10-24.md). Scene lists support individual hiding, draft-first Show all actions and automatic reconciliation after complete catalogue updates, with readable maximum-length names. No live PixLite polling was added.

The host PixLites page temporarily supports creating mock devices. The module and import carry RELEASE removal comments, and packaging rejects any leaked creator. See [creation and release removal](MOCK-DEVICE-CREATION.md).

The current interface adds shared offline English (US), French Beta and Spanish Beta, with header and local admin language selection. See [localization](LOCALIZATION.md). The redundant SPA power view is replaced by read-only controller statistics and confirmed simulated restart under [Diagnostics](DIAGNOSTICS.md).

Earlier localization and diagnostics checkpoint: 64 Node tests, 635 browser checks and 809 catalog messages. See [validation](LOCALIZATION-VALIDATION-2026-10-24.md). Earlier totals in this document describe their dated checkpoints.

The AV terminology update passes 65 Node tests, 349 targeted browser checks and 837-message catalog checks. It refines French and Spanish product terminology and localizes generated system warnings without changing saved custom messages. See [glossary](TRANSLATION-GLOSSARY.md).
