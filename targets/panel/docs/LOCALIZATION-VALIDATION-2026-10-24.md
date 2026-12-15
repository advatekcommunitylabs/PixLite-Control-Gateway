# Localization and diagnostics validation, 24 October 2026

Scope: offline browser SPA, virtual 480 × 480 touchscreen, read-only diagnostics fixtures and confirmed restart simulation. No physical device, ADAR responder, device API transport or embedded authentication was operated or qualified.

## Results

- 64 Node tests passed, including language and power-page migration, redacted backups, invalid locale rejection, signed temperatures, invalid/missing statistics, fallback, placeholder substitution, HTML literal escaping and decimal formatting.
- All three catalogs pass key, nonempty-value and placeholder parity checks for 809 messages.
- 635 browser checks passed across 31 evaluator files. These include the existing control, admin, networking, firmware, media, connection, boot, display and palette suites, with obsolete web power-page expectations replaced by touchscreen monitoring and read-only diagnostics checks.
- The localization evaluator passes 27 checks; reload adds one. It checks passcode gating, SVG flags and autonyms, Beta labels, a scrollable radio list, one ticked choice, French 480-square fit, shared persistence, Spanish headings for all twelve SPA routes, unchanged custom labels and output state, signed-out switching, and admin expiry during asynchronous language loading.
- The workspace evaluator passes 35 checks, including preserving a queued external profile and unrelated draft while changing the view language.
- The embedded SPA evaluator passes 35 checks, including local French module loading, persisted shared language, compacted list styling, flags, accessibility labels and a single selected choice. Separate readback confirmed local Spanish module loading and the header selection.
- The diagnostics evaluator passes 16 checks, including power-page visibility, unsupported-power models, missing/stale data, admin restart gating, warning/cancel, stable recovery, no lighting replay and navigation cancellation.
- The seven narrow scene-layout checks pass at a 390-pixel viewport. An additional French header readback showed document and header widths of 390 pixels without horizontal overflow.
- Production Vite build and package verification passed. Ten assets total 369,255 raw bytes, 109,265 gzip bytes and 112,550 bytes including manifest (109.9 KiB). Guards are 384 KiB raw and 128 KiB stored. Those are repository growth limits, not measured board partitions.

Run `npm test`, `npm run build` and `npm run check:assets`. Browser evaluators must run in disposable loopback profiles. Reload evaluators depend on their preceding base evaluator. Start the actual device build on a separate port, and use its accessible/data attributes because presentation IDs are compacted. A new navigation query can force a fresh document when a same-URL browser navigation retains a page.

## Remaining qualification

French and Spanish are Beta translations pending native-speaker and venue terminology review. User/controller content intentionally retains its original language. Physical font rendering, touch behavior, flash partitions, heap, HTTP authentication, PixLite roles, protocol replies and actual restart/playback behavior remain unverified. A simulated restart does not prove that a real controller will preserve physical lighting output.

## AV terminology revision

Subsequent review refined 124 existing French entries and 93 existing Spanish entries, added 28 complete message keys to all three catalogs, and clarified two English help messages about fixed-color playback and intensity priority. Total coverage is now 837 messages per locale. The [glossary](TRANSLATION-GLOSSARY.md) records the product meanings, short labels, source references and editorial choices. Beta status is unchanged; this is not native-speaker approval.

65 Node tests passed, including explicit provenance for generated versus custom confirmation text. A custom message equal to the English default remains custom and is not translated.

349 targeted browser checks passed:

| Evaluator | Checks |
| --- | ---: |
| Technical localization, French and Spanish | 70 |
| Shared localization and reload | 28 |
| Main controls and media | 86 |
| Protected actions and palettes | 31 |
| Per-file media protection | 23 |
| Color page and channel mapping | 30 |
| Power and load bars | 24 |
| Startup readiness | 15 |
| Narrow scene layout | 7 |
| Actual embedded SPA | 35 |

The technical evaluator checks all twelve SPA routes in both languages, timer choices, periodic reconnect labels, decimal measurements versus dotted IP addresses, current/stale statistics, electrical current versus lighting level, eFuse wording, generated blackout warnings, unchanged custom messages, RGBCCT W/X assignments, five retained color channels, and intensity priority across Return to Live and release. It also checks that a signed-out view-only language change refreshes Simulator labels without changing saved language or output state.

Both locales also passed additional 390-pixel no-horizontal-overflow readbacks. Native browser screenshot inspection confirmed the French A-Series monitoring layout, decimal commas, supply voltage label and 0 to 7 A load bars at 480 × 480.

Vite build and package verification passed: 373,811 raw bytes, 110,899 gzip bytes, 114,184 bytes including manifest (111.5 KiB). Storage guards remain 384 KiB raw and 128 KiB stored. No device transport, output write, physical restart, firmware flash, publication or repository push was performed. Unrelated browser evaluators from the earlier full checkpoint were not rerun.
