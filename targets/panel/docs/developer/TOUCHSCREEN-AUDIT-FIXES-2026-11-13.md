# Touchscreen audit fixes, 13 November 2026

Offline source successor to `f9e808b`. Hardware, flashing, controller traffic, ADAR and GitHub push remain outside this pass. Earlier release images and evidence were preserved. The last recorded installed image is release 82; this is not a fresh device-state verification.

## Implemented

| Finding | Correction | Verification |
| --- | --- | --- |
| A valid 63-character controller name could overlap its Devices status or the Intensity Output label. A trailing MAC suffix could disappear, making duplicate names indistinguishable. | Fixed one-line native Devices, Output controls and Intensity captions, fitted to actual font width with whole UTF-8 characters and an ellipsis. Put the shortest unique MAC suffix before duplicate names in native and installed browser preview labels. Full MACs and names in configuration and transport are unchanged. | Actual LVGL bounds and rendered maximum-length duplicate names; separate long Intensity title fixture; UTF-8 and maximum caption buffer tests; browser duplicate names and bounds in three engines. Existing four- and six-digit collision tests retained. |
| Native Colour and Intensity UI authority did not expire with age while Ethernet stayed connected. Diagnostics could continue displaying old samples. | A shared monotonic predicate rejects samples at 30 seconds, negative timestamps and reversed clocks. Colour and Intensity check freshness again before opening a confirmation. Polling disables expired actions and removes old diagnostic/Intensity readings. Cached Colour layout remains available for preview editing. Refresh remains explicit. | Fake-clock boundary tests, reversal refusal, an expired Apply event before polling, expiry while link remains up, explicit refresh, and independent link-loss invalidation. No new automatic reads, retries or writes. |
| Native Colour failures collapsed several actionable causes into one message. A missing-clock hint could mask a known credential or identity failure. | Shared fixed native guidance distinguishes credentials, Operator access, identity, HTTPS transport, malformed protocol, unsupported API and busy responses. Clock guidance applies to unavailable results only. No controller response body is shown. | Actual Colour UI fixtures exercise each enumerated result and require disabled Apply and no pending action. Existing media failure guidance uses the same mapping. |
| Display settings showed an unexplained percentage and did not explicitly identify unsaved adjustments. | Label it Screen brightness. Moving a setting shows Preview only, with an explicit Save instruction. Returning all values to the saved state disables Save and restores the normal hint. | Existing immediate brightness, Back cancellation and explicit-save persistence fixtures retained; additional label and unsaved-message assertions and frame. |

Readback age starts at the native read's start, not its repaint or successful UI publication. Colour uses its original request anchor; Intensity and diagnostics record the worker's read entry. This is conservative relative to the installed browser's existing 30 seconds from completion. Existing revision, authentication generation, cancellation, link and final dispatch checks remain necessary. Age alone never authorizes output.

## Offline results

- Strict TypeScript, translation consistency (1,269 messages) and 98 Node tests passed.
- All 15 native host scenarios passed using LVGL 8.4 and the established Tiny C compiler. The pool remains 96 KiB. The 180-pixel wheel buffer remains 97,200 bytes and is released on close. The accepted run emitted 52 actual 480 by 480 frames.
- Installed preview matrix passed all 12 controller/navigation combinations across Chromium, Firefox and WebKit, including maximum-length duplicate names and zero output from navigation and selection.
- Installed Colour, group Colour and Intensity checks passed at desktop and mobile widths in all three engines. Localization passed 12 contexts across three languages and 12 routes. Usability passed 18 contexts and 432 route/theme checks. Focused Colour, protection, media reload and motion checks passed in all three engines; exact report counts are retained in the private run.
- The standalone offline comparison passed its image and inventory checks: 52 current native frames and four comparisons. Native administration frames are reviewed separately from the operator preview.
- Installed asset package remains 429,552 / 430,080 raw bytes, 125,141 gzip bytes and 128,427 / 131,072 stored bytes including manifest. Only 528 raw bytes remain. No quota was raised.

Private logs, renders, browser captures, source binding and a standalone comparison are referenced by `.local/current-audit-fixes.txt`. Prior failed attempts are retained: the first host export lacked its output directory; a new boundary assertion initially counted time from a frame capture rather than the sample anchor; the new failure fixtures exposed the clock-hint masking corrected above. Accepted results use the corrected source and tests, without weakening the expiry predicate.

Visual review also caught LVGL's word-wrap-before-ellipsis behavior: a long unbroken name following the MAC prefix could disappear entirely. The bounded caption helper fits the actual font width before display, so the identifier and a useful portion of the name remain visible. The accepted native run includes this correction.

## Remaining work at this checkpoint

The subsequent [browser guidance and Fine tune pass](UI-ERRORS-AND-FINE-TUNE-2026-11-13.md) closes the browser error-guidance and selected-controller context items below, with separate source and evidence. Other deferred gates remain open.

- The installed browser still uses generic read-failure guidance. A bounded typed error contract and translated messages need a separate implementation, with asset space recovered from proven unused code or styles first. Do not expose arbitrary server response text to improve this.
- Fine tune needs stronger persistent selected-controller context. Power graphs need verified rating semantics before traffic-light thresholds can be treated as safe/unsafe guidance. Catalogue search and larger lists remain separate design work.
- Broader module extraction should follow measured coupling and regression coverage. This pass factors only the repeated freshness predicate and native result guidance; it does not rewrite the main UI module.
- Native LCD localization, physical LCD colour/black level, touch smoothness, firmware build/installation/recovery and live A4-S/E16-S readback/playback/restoration remain unqualified for this source. Host frames and browser fixtures cannot establish those results. GitHub push remains gated.
