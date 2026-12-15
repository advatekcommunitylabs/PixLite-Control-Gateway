# Native touchscreen refinement, 13 November 2026

This is an offline source successor to release 82. Release 82 remains the last USB-installed image. No new ESP image, hardware operation, controller request, ADAR traffic or GitHub push is part of this work.

## Direction

Use architectural restraint: clear labels and values, quiet surfaces, consistent spacing and a deliberate primary action. Retain Advatek orange, the approved logo and the pinned MIT-licensed PrimeIcons. Keep the browser configuration workspace unchanged. Its installed panel preview follows the revised operator layouts.

Manufacturer references reviewed on 13 November 2026 were [Basalte Ellie](https://www.basalte.be/en/product/ellie), [Rithum's scene and level controls](https://rithumhome.com/how-it-works/) and [Pharos TPS](https://www.pharoscontrols.com/designer/hardware/tps/). Basalte and Rithum inform restraint and focused operator choices; Pharos informs navigation rather than the visual theme. No proprietary artwork, fonts or code were copied. These are references, not comparative usability measurements.

## Prioritized findings and disposition

| Priority | Finding | Change and acceptance |
| --- | --- | --- |
| P1 | Footer actions competed with navigation and wrapped into small columns. | Display settings puts Back in the header, Configure cues above secondary Sleep/Network controls, and Save at the bottom right. Save remains explicit; Back restores unsaved brightness. |
| P1 | Disabled primary actions needed a consistent visual state. | Shared native disabled styling, retained handler guards and existing unavailable/cached refusal. A disabled appearance is not the dispatch authority. |
| P1 | Styling consumed scarce LVGL memory. | Base, pressed and disabled button styles are shared. The 96 KiB pool and bounded wheel allocation are unchanged. Repeated visits and maximum roster/catalogue fixtures must pass before acceptance. |
| P1 | Swipe and first-touch wake must never become output shortcuts. | Cue tiles omit pressed selection styling until a completed tap. Existing gesture cancellation, wake consumption, lock, captured confirmations and revalidation are retained. |
| P2 | Equal-weight grey boxes obscured hierarchy. | Quieter cue surfaces and outlines; More uses secondary rows rather than another set of prominent cards. Orange remains selection and primary-action emphasis. |
| P2 | Headers and labels were inconsistent. | Existing fonts only: 20px headings, 18px cue labels, 16px controls and 14px secondary labels. Header alignment is consistent across operator and editing sheets. Setup retains its existing larger address and small eyebrow. |
| P2 | Six catalogue entries competed for a short list viewport. | Three fixed 48px rows per page, a separate 48px status region and 48px action row above stationary navigation. Long names wrap within a bounded two-line label. The previous-page button uses the existing prerendered left chevron instead of rotating its alpha mask. Raw bindings and confirmation text remain intact. |
| P2 | Colour values and preview information lacked alignment. | Right-aligned numeric columns and a quieter preview legend. Existing 180px wheel, RGB/RGBW/RGBWX adaptation, independent W/X and Fine tune behavior are retained. |
| P2 | Rendered black cannot establish the LCD's black appearance. | Background palette is unchanged. Native generated palette constants and preview surface tokens remain the adjustment points for later physical comparison. |

## Verification

The subsequent [audit fixes](TOUCHSCREEN-AUDIT-FIXES-2026-11-13.md) correct long controller labels and stale native readback authority, add specific native failure guidance, and clarify screen brightness previews. Its source and evidence are separate from the refinement results below.

See [the validation record](VALIDATION-TOUCHSCREEN-RESTRAINT-2026-11-13.md) for actual results and scope. Private source-bound evidence and before/after images are referenced by `.local/current-restraint.txt`. Do not treat historical release 82 tests as qualification of this successor.

Native LVGL renders and browser-preview captures use independent synthetic fixtures. Compare geometry and hierarchy, not exact values or pixel equality. Native Montserrat and browser fallback fonts still differ, as do RGB565 and browser colour rendering. Operator preview controls do not imply that every native administration screen has a matching browser interaction model; native administration, keypad and network frames are reviewed separately.

## Remaining acceptance

The physical panel is offline. Physical touch latency, transition smoothness, contrast at different viewing angles, LCD colour accuracy, black versus charcoal, dimming, firmware installation and recovery remain unverified for this source. Evaluate black and neutral charcoal later on the actual LCD at low, normal and high brightness under recorded ambient conditions. Do not select a new background from host screenshots alone.

Native LCD localization remains a separate gate. Browser English, French and Spanish catalog and layout checks do not establish translated native firmware. Live A4-S/E16-S behavior, exact restoration and cleanup remain prerequisites for the requested GitHub push. No new transport, public API or saved-profile schema is introduced here.
