# Native navigation and colour UI successor, 12 November 2026

Status: offline checks passed after corrections. This is a source successor to exact candidate 80. No successor ESP firmware image was built, no hardware was accessed and nothing was flashed or pushed.

The subsequent [separate firmware 81 build](VALIDATION-UI-SUCCESSOR81-2026-11-12.md) records later image preparation without changing this offline scope's evidence.

## Authorization and preserved candidates

The user explicitly authorized running offline native render, TypeScript and browser checks directly in this chat, fixing failures and comparing renders. The user also removed the requirement to contact the coordinator for this offline work. Hardware testing and flashing remain on hold until the controller-test handoff. The earlier pending clarification and coordinator-only offline launch restriction are superseded by that direct instruction.

The media-only proposal at `.local/native-media-ui-20261112-163150` was withdrawn without execution. The later navigation/colour source proposal was checked before the new run and retained as historical input. Subsequent fixes were validated on the current source under the direct user instruction. Earlier proposal pins do not describe the final source.

Exact candidate 80 remains unchanged: signed SHA-256 `ff4aa8f909a1995f08affd74963fd30f1eacdb8c11319c07df2429922d4bbf99`, 1,445,888 bytes. All 55 native source inputs were checked against both its archive and the prepared SDK. The SDK and its signed image remain candidate 80. This successor has 56 application source inputs including `panel_display_name.h` and must be built and identified separately.

## Implemented behavior

A stationary 60px bar uses licensed 24px PrimeIcons and 14px labels for Cues, optional Devices, Controls, optional Colour and More. Devices depends on the saved controller count, including disconnected controllers. Confirmations, local authentication, wake, lock and editing sheets hide or block navigation, with handler-level refusal retained. The bar sits outside animated page roots. Duplicate operator shortcuts have been removed from the native panel and installed panel preview; historical Simulator journeys retain their own home shortcuts.

The 180px wheel owns one bounded 97,200-byte PSRAM buffer and releases it on close. Hue/saturation and RGB level affect RGB only. W/X remain independent, with Warm/Cool labels only for explicit saved assignments. Fine tune changes RGB preview values without dispatching. Apply requires current verified layout/access and a separately captured, revalidated confirmation. Selection-only Use colour edits the cue without output.

Scenes/playlists has compact tabs, six-row bounded pages, a separate status area and one orange primary Play action. Output controls and Repeat remain secondary. Cached rows stay visible after a failed refresh but cannot play. Loading, empty, incomplete and unavailable states remain distinct. Disabled native Play/Apply controls use a neutral grey treatment.

Operator selectors show names with the shortest unique MAC suffix for duplicate names. Addresses remain in configuration, transport, setup, Network and explicit device information. They are omitted from routine operator pages and confirmations. Read failures distinguish clock, credentials, Operator access, identity, transport and protocol causes without presenting unavailable values as healthy zeroes.

The installed panel preview follows the native geometry. Browser configuration styling is retained. New labels have English, French and Spanish entries. Full native LCD localization remains a separate acceptance gate.

## Failures found and corrected

- Modal navigation could remain visible until the next timer tick. Modal opening now hides it immediately and closing reconciles its state.
- Persistent navigation labels and covered cue widgets exhausted the fixed LVGL pool. Navigation captions/icons are drawn in the five buttons; covered cue widgets are released while Colour is open and rebuilt on return.
- A one-pixel footer overflow caused focus to scroll the fixed browser panel. An inset separator replaces the extra border height.
- Periodic installed-preview synchronization replaced unchanged controls during pointer input. Identical markup is retained and slider values update in place. Real pointer regression checks retain and verify the original control node.
- Expired readback could leave misleading preview feedback. Both ordinary Colour and Fine tune now show the expiry explanation and block Apply.
- WebKit skip navigation focused its destination without bringing it into view. The destination is now explicitly scrolled into view.
- Native disabled primary actions lacked a visible disabled treatment. Existing colour properties are reused for grey disabled styling, preserving the 96 KiB pool. Fine tune status text also has explicit readable contrast.
- Broader Simulator and network tests exposed stale navigation assumptions. Historical Simulator shortcuts were restored, and the network journey opens Configure in browser before expecting its address.

Intermediate failure logs and the pre-run source snapshot were retained. No test expectations for dispatch, stale reads, identity, credentials or the memory/asset limits were weakened.

## Offline evidence

Private evidence root: `.local/offline-successor-20261112-205506`, referenced by `.local/current-offline-successor.txt`. Source snapshots, compiler output, test logs, manifests and screenshots remain untracked.

| Scope | Result and boundary |
| --- | --- |
| Strict TypeScript, catalog checks and Node units | Passed on final source: 97 tests, 1,269 messages in each of three catalogs. |
| Actual native LVGL fixture | All 15 scenarios passed using actual `main.c`, Colour UI and LVGL with fake board/transport callbacks. Forty 480 x 480 frames captured. `LV_MEM_SIZE=98304` retained. |
| Native behavior | Maximum roster/catalogue, long names, navigation combinations, wake/lock/swipe cancellation, unavailable/cached reads, confirmations, selection-only editing, RGB/W/X independence and both explicit white mappings passed. No real output was generated. |
| Native memory | Final editor batch minima: mode 13,352 bytes; Colour 13,272 then 13,320 bytes. These are sampled fixture values, not a global hardware high-water measurement. |
| Broad mock/browser suite | Passed: 153 evaluator records, 3,132 checks across Chromium, Firefox and WebKit. Real pointer suite passed 36 swipe drags and six deliberate taps at two viewport sizes. |
| Responsive suite | Passed 4,752 layouts plus 99 Simulator layouts and 366 interaction checks across three engines, host/device builds and three languages. |
| Guide suite | Passed 396 layouts and 24 flows. The existing WebKit report records a screenshot-only CSP bypass; this is not production CSP qualification. |
| Installed Colour and intensity | Passed six engine/viewport combinations each, including explicit reads, malformed/disabled readback, expiry, captured confirmation, drag isolation, unknown outcomes and sign-out cancellation. Intensity retains control identity across unchanged preview updates. |
| Installed cue Colour | Passed six combinations: selection, exact semantic channels, save/reload and cue isolation without output. |
| Installed workspace and usability | Discovery/setup fixture passed. Usability passed 18 contexts and 432 route/theme checks, including keyboard bypass/focus, contrast and sign-out. All API responses were supplied locally. |
| Installed localization | Passed 12 contexts: three engines, two widths, configured/unconfigured, three languages and 12 routes. No profile mutations. |
| Final installed preview | Passed 12 layouts covering one/two controllers and Colour enabled/disabled. Fixed footer bounds, duplicate names, address omission and zero output checked. |
| Installed assets | Passed unchanged guards: 430,010 raw bytes of 430,080 allowed, 125,092 gzip bytes, 128,378 stored bytes including manifest of 131,072 allowed. Only 70 raw bytes of margin remain. |

The broad mock suite ran before the final installed-only render-cache/status styling adjustments. Those installed changes received final strict checking and focused installed browser reruns. Native disabled styling received a complete 15-scenario rerun. These scopes must not be described as one monolithic final-source hardware qualification.

Installed packaging used a private copy of the existing packager with only its project root pointed at a fresh sandbox. The same output layout, path guards, raw/storage caps and verification remained intact. The original packager was not edited. Earlier assets and the old human-assessment build were preserved before normal builds.

## Render comparison and remaining gates

The self-contained private comparison displays actual 480 x 480 native LVGL frames beside installed-preview captures normalized to the same logical size. Colour, Fine tune, media, navigation and unavailable states were inspected. Footer bounds, silver handles, grey controls and primary-action placement agree. Native Montserrat versus browser font rendering and RGB565 dark-colour differences remain visible. The comparison is not a pixel-equality claim or physical LCD colour calibration.

Hardware readback diagnosis is still open. Styling and fake transport tests do not establish its cause or prove physical touch latency, smoothness, Ethernet/ADAR behavior, PSRAM performance or LCD accuracy. Full native localization and the final colour/brightness calibration gate remain open.

The retained installation sequence is: controller tests finish and release resources, diagnose missing readback, flash exact candidate 80, verify Assistant/ADAR visibility, then separately build and qualify this UI successor. A4-S/E16-S live gates, restoration and cleanup remain prerequisites for the requested GitHub push. No coordinator contact, hardware probe, USB access, device write, flash or GitHub publication occurred in this offline scope.
