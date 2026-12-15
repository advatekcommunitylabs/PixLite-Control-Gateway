# Touchscreen refinement validation, 13 November 2026

Status: source and offline render/browser work. No ESP image was built, signed, installed or pushed. The user reports hardware offline. The [audit and design disposition](TOUCHSCREEN-RESTRAINT-AUDIT-2026-11-13.md) records the changes and remaining acceptance gates.

## Evidence and checks

Private evidence is referenced by `.local/current-restraint.txt`. Final native frames are in `native-source-final`; final operator-preview captures are in `preview-final-review`. The standalone `review-delivery/index.html` contains 44 before/after pairs and nine native/preview comparisons. The contact sheet contains 47 actual native LVGL frames, including added long-cue, three-row catalogue and next-page views.

| Check | Result and boundary |
| --- | --- |
| Strict TypeScript, catalogs and Node units | Passed. 1,269 catalog messages and 98 Node tests. No catalog strings, public interfaces or saved-profile schema were added. |
| Actual LVGL host suite | Passed all 15 scenarios with the existing 96 KiB pool. Covers setup, maximum catalogues/rosters, editing, Colour layouts, captured confirmations, failure states, swipe isolation, wake, lock and synthetic per-member group behavior. |
| Native capacity | Maximum-catalogue frame retained 19,376 free bytes, largest block 12,104. Roster-to-power transition retained 11,968 free bytes. The 180px wheel still uses one bounded PSRAM allocation and releases it on close. These are host fixture measurements, not ESP heap or timing measurements. |
| Repeated visits | Eight Devices-to-Colour visits return exactly to the same free-size baseline after each two-visit cycle. The allocator alternates 16 bytes between intervening visits without a cumulative loss. Existing multi-cycle editor and sleep tests also pass. |
| Final installed-preview matrix | Passed 12 layouts across Chromium, Firefox and WebKit. Covers three/four/five navigation entries, long names, three-row 48px pages, next/previous paging, caption bounds, fixed 60px footer and zero output from navigation/selection. |
| Installed Colour and mixed groups | Passed six contexts each across three engines and two widths. Preserves explicit layout reads, RGB/W/X independence, captured white mapping, stale/unknown refusal and preview-only interaction. All responses are synthetic. |
| Installed intensity | Passed six contexts covering explicit reads, captured Apply/Release, preview geometry, drag isolation, malformed/unavailable reads, expiry, unknown outcomes and sign-out. |
| Localization/layout | Passed 12 configured/unconfigured and viewport contexts across three engines, each exercising three languages and 12 workspace routes. Native LCD translation remains separate. |
| Workspace usability | Passed 18 contexts and 432 route/theme checks, keyboard sign-in, bypass, focus, control contrast and sign-out. |
| Motion/protection | Passed 33 focused evaluator records and 522 checks across three engines, including normal/reduced menu, wake and surface motion, Colour/protection and media-protection reload. Native swipe, wake and stationary navigation checks passed separately in the current native suite. |
| Standalone comparison | Passed an offline Chromium check of the 44 before/after pairs, nine comparison pairs and report navigation. No external resources are needed. |
| Asset packaging | Passed unchanged guards. Installed package: 429,552 / 430,080 raw bytes; 125,141 gzip bytes; 128,427 / 131,072 stored bytes including manifest. Raw headroom is 528 bytes. Ordinary embedded mock package: 323,255 raw and 99,954 stored bytes. |

Pinned Vite production, embedded and installed-panel builds used fresh private output directories. Packaging used the existing packager with only its root redirected to those staging directories, with the same license copies, quotas and verification. Existing fixed `dist` outputs and earlier release evidence were preserved.

The functional Colour, group, intensity, localization, usability and motion run binds the bundle before the final media-caption span and two-line clamp. The final 12-layout preview matrix, strict/unit checks and packaging cover that last installed-preview-only change. No transport, session, dispatch or catalog validation logic changed with it. These records must not be presented as one monolithic final-source hardware qualification.

## Corrections found during validation

- Per-button disabled styles exceeded the pool in a maximum-size fixture. Shared base/pressed/disabled styles fixed the exhaustion without increasing memory limits. Cue tiles explicitly omit the shared pressed style until a completed tap.
- A catalogue label could be dotted before its flex geometry was resolved. Fixed-size two-line geometry is settled before setting its text. Full raw filenames and dispatch bindings remain unchanged.
- Disabled whole-button opacity made labels too dark. Muted text on a neutral surface now distinguishes disabled actions without obscuring their labels. The preview applies the same treatment.
- The previous-page native chevron was missing from rendered frames. It now uses the existing prerendered left-chevron asset rather than rotating the right-chevron alpha mask.
- Tests now target actual control bounds after the Display layout change. They retain brightness cancellation/save assertions and output guards. Installed preview tests use stable action attributes because production CSS classes are compacted.

An initial run with a different host compiler exited before rendering; accepted native evidence uses the established Tiny C host compiler and LVGL 8.4 source. Earlier browser attempts had authorization/reveal timeouts; subsequent serial usability and preview matrices passed without changing authentication, expiry or startup behavior. Failed logs are retained alongside accepted runs. A passing rerun does not identify the cause of those earlier timeouts.

## Preservation and remaining gates

The archived signed release 82 image still hashes to `f2abfdb7cab34c8b7694d43b704b10546edcc588600e1a09eb15f59011cb7bc1`. No prepared SDK or earlier signed image was modified. This record does not establish a fresh device-state readback.

Hardware traffic and flashing remained on hold. Physical wheel response, transition smoothness, black versus charcoal, LCD colour/backlight calibration, installation/recovery and live A4-S/E16-S qualification remain open. Font rendering and RGB565 differences prevent a pixel-equivalence claim. Native administration frames are reviewed separately where the browser preview does not expose an equivalent administration screen. GitHub push remains gated by the agreed controller validation, restoration and cleanup.
