# Background graphics and audit follow-up, 14 November 2026

Offline successor to `d23776f`. Hardware testing, flashing and pushing remain on hold.

## Implemented changes

| Audit finding | Disposition |
| --- | --- |
| Setup had an established diagonal motif, but the native wake screen was visually unrelated. | Reuse the same two quiet corner facets on the default native wake screen. The logo and prompt retain their positions. Cue, Colour, Intensity and monitoring screens remain plain. |
| Default browser wake put a large logo at the top, while the native screen centres a smaller logo above its prompt. | Match the installed preview's 144 by 29 logo and 20px prompt to the native composition. The browser configuration workspace is unchanged. |
| Browser setup used drifting gradients that did not match the native solid facets. | Use static, solid corner shapes for default setup, startup and wake backgrounds. Remove the old setup drift animation and orange radial wash. Interaction fades, readiness behavior and reduced-motion handling remain in place. |
| An unverified catalogue could look like a confirmed empty catalogue. | Use the existing translated Unverified label until the catalogue is verified. A complete empty catalogue uses No visible files or the native scene/playlist-specific label. Keep detailed failure guidance, cached names, disabled playback and all existing dispatch checks. |

Uploaded artwork continues to replace the default decorative background in the browser mock. Failed or absent artwork uses the default motif. This is not new native support for arbitrary uploaded images. Default graphics are hidden from assistive technology and cannot intercept pointer or keyboard input.

The native implementation shares the existing setup draw routine. It issues two bounded polygon draws into the existing LVGL draw buffer. It adds no image asset, framebuffer, native image widget or idle animation. The existing base palette, dimming, wake-only first touch, lock and swipe rules are preserved. This is not a burn-in prevention claim or a measured rendering-performance claim.

## Visual rationale and limits

Background decoration is confined to low-information welcome surfaces. Operational values, cue names and confirmations retain quiet backgrounds. This is a design choice to protect hierarchy and legibility, not a finding that decorative artwork is universally unusable.

The W3C's [Understanding SC 1.4.3, Contrast Minimum](https://www.w3.org/WAI/WCAG22/Understanding/contrast-minimum.html), accessed 14 November 2026, requires sufficient foreground/background contrast for web text. Its nominal normal-text threshold is 4.5:1. This supports checking text against the brightest background region; it does not certify the physical panel or settle its black level. The [official LVGL 8 drawing overview](https://lvgl.io/docs/open/8.4/overview/drawing), accessed on the same date, explains primitive rendering through draw buffers. The actual implementation and host checks, rather than that general documentation, establish this change's bounded source and observed memory use.

Black versus charcoal, LCD colour balance, brightness, viewing angles and physical touch smoothness still require the agreed hardware assessment. More elaborate wallpaper is lower priority than exact numeric Colour entry and the separately designed 16-bit saved-cue/dispatch work. The [precision design](COLOUR-PRECISION-DESIGN-2026-11-14.md) remains unimplemented by this pass.

## Verification and evidence

Private evidence is referenced by `.local/current-background-refinement.txt`. Earlier images, outputs and failed attempts are preserved. All 15 native host scenarios pass with 57 actual 480 by 480 frames. Assertions check the wake corner and clear central background, plus the existing dimming, first-touch consumption, locks, gesture refusal, confirmation and zero implicit-output behavior.

Native Cue, Colour, Intensity and setup reference frames are byte-identical to the previous pass. The wake frame changes as intended. The maximum-catalogue fixture reports 15,808 free bytes and an 11,816-byte largest free block in the unchanged 96 KiB LVGL pool. The wheel buffer remains 97,200 bytes. Host measurements do not establish installed ESP performance.

Strict TypeScript, all 101 Node tests and catalog checks pass. The installed browser matrix covers 12 layouts across three engines, including static decorative layers, native-sized wake branding, first-touch wake and unverified catalogue wording. Focused checks include normal/reduced wake motion, uploaded artwork, reload, boot readiness, workspace reveal, protection and existing Colour/navigation behavior. The focused suite passes 753 checks in 54 records, including 12 workspace-reveal cases. Localization passes 432 route records across three languages and three engines. Final source hashes are retained in the private result record. Screenshots in the comparison matrix are from Chromium; all three engines perform the geometry and interaction checks.

Installed assets are 429,644 / 430,080 raw bytes and 128,801 / 131,072 stored bytes including manifest. This is 295 raw bytes and 122 stored bytes smaller than the previous pass despite the added welcome graphics. No asset limits were raised. No firmware image was built or installed and no controller or ADAR traffic was performed.
