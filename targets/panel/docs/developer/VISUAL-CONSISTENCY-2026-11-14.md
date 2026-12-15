# Visual consistency, 14 November 2026

Offline successor to `93844fa`. The direction is restrained Advatek styling, shared with the existing browser preview. Hardware testing, flashing and push remain on hold.

## Rules for subsequent work

- Retain the approved logo, Advatek orange and current charcoal palette. Keep the existing licensed font and PrimeIcons subset. Background/black-level changes still need separate physical assessment.
- Keep the shared 20/18/16/14-pixel native hierarchy and the spacing contract from the [button audit](BUTTON-SPACING-AUDIT-2026-11-14.md). A screen should read as a heading, content and a clear action row.
- Use one prominent primary action per sheet. Save, Apply, Use and the final confirmation use orange with dark text. Back, Cancel, Refresh, secondary navigation and compact row controls remain neutral. Destructive actions retain explicit wording and confirmation.
- Disabled actions use muted text and neutral surfaces. They must not retain active orange or look like healthy controller readback. Disabled appearance never replaces a dispatch guard.
- Fields, dropdowns and keyboards share charcoal surfaces, readable text and restrained rounding. Use orange for focus, an active selection or a pressed key. LVGL keyboard control keys are marked checked internally, so that flag does not make every control key a primary action.
- Keep existing motion, stationary navigation, swipe cancellation, wake-only first touch and reduced-motion behavior. Avoid additional gradients, imagery, shadows or decorative motion without a concrete usability need.
- Use shared component roles instead of adding screen-specific colour overrides. The native `panel_primary` role must retain the more specific disabled state. The Colour view receives that role through its private view adapter, including selection-only cue editing.

## Implemented refinement

Native Save/Apply/Use and confirmation controls now share one primary style. Existing per-widget primary overrides were removed, so disabled states consistently take precedence. Secondary controls retain their shared neutral style. Dropdowns, text fields and keyboard keys use the same neutral visual vocabulary; the earlier purple field/key surfaces are removed. Pressed keys retain orange feedback while resting keyboard control keys remain neutral.

The browser interface, public API, saved profiles, credentials, output policies, request encoding and protocol implementation are unchanged. No new font, icon, artwork or on-device image buffer is introduced. The private Colour view adapter gains a visual-role callback only; it does not dispatch an action.

## Verification

Evidence is referenced by `.local/current-visual-consistency.txt`. Existing images and evidence are preserved. All 15 native host scenarios pass and produce 57 actual 480 by 480 LVGL frames. Two additional frames show enabled and pressed primary controls. Assertions cover enabled/disabled primary colours, neutral field/key surfaces and the existing cancellation, persistence, identity, confirmation, channel and networking behavior.

The LVGL pool remains 96 KiB and the wheel buffer remains 97,200 bytes. The maximum-catalogue fixture reports 15,832 free bytes and an 11,840-byte largest free block. Mode-editor minima are 17,816/17,816 bytes; Colour-editor minima are 17,600/17,624 bytes across repeated batches. These are host observations, not physical ESP measurements.

Strict TypeScript, all 101 Node tests and catalog checks pass. Fresh isolated web builds and asset guards pass. Their web files are byte-compared with the preceding accepted build; browser application source is unchanged. Its three-browser interaction, spacing and translation checks retain their original scope and were not rerun for these native-only style changes. Asset limits are unchanged: 429,939 raw bytes and 128,923 stored bytes including manifest.

The comparison report includes before/after fields, keyboards, cue editing, confirmation and disabled Colour controls, plus all 57 current native frames. Physical LCD colours, touch behavior, hardware readback, flashing, recovery and the controller release gates remain separate.
