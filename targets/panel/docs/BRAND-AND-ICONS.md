# Brand and icon direction

Checked 23 October 2026 against Brand Hub, the live Toolbox source and PrimeTek's versioned icon source. This is an implementation direction, not brand approval of a finished product.

## Brand Hub baseline

Advatek Lighting's *External Brand Guidelines*, version 1.2 (2025), specify orange `#F15A2C`, charcoal `#353436`, white `#FFFFFF`, and neutrals `#E8E8E8` and `#F9F9F9`. Use orange for selection and primary emphasis. Use a white approved logo on dark backgrounds and preserve clear space. The offline welcome, splash and keypad screens now use official logo derivatives. Two lossless 240 x 49 WebP variants retain the source proportions and transparent clear space. See [logo provenance and rights](../mock/assets/README.md).

Use **PixLite® Mk3** and **SHOWTime™** in customer-facing prose. Keep repository names, protocol identifiers, exact document titles, filenames and schemas unchanged. Include the necessary glyphs in embedded fonts.

The guide specifies Forma DJR Display with Century Gothic Pro as secondary. Current Toolbox UI code instead prefers Forma DJR Variable/Text/UI, with bundled Inter as its offline fallback. This is a documented difference between the general guide and the implementation, not evidence that the guide was superseded. Use a redistributable, legible fallback for the prototype; resolve the final web and embedded font choices and embedding rights before beta. Do not copy licensed brand fonts into firmware or Git merely because they are available internally.

## What Toolbox actually uses

The remote `JamesAdvatek/advatek-toolbox` main baseline was `d30c69d4917c85df5c9fa550f119e1ddc93c7729` when checked. SHOWTime Studio and Pixel Refresh Rate Lookup declare `primeicons: ^7.0.0` and `primevue: ^4.5.5`. The shared Vue layer uses the public Aura preset with Advatek palette overrides. Its current theme explicitly keeps canonical orange in light and dark modes and uses black primary-control text for contrast.

The Color Tuning Wizard icon audit of 9 July 2026 is now marked archived. It records no direct PrimeIcons usage in that tool at that time and recommends small inline SVGs where appropriate. It is supporting payload history, not current release approval or a reason to claim every Toolbox tool uses the same icons.

## Icon choice

Use **PrimeIcons 7.0.0** as the first pinned visual vocabulary, by PrimeTek, MIT licensed. PrimeVue is the browser component library; PrimeIcons is the icon set. Newer PrimeVue documentation can describe different icon packages, so do not silently replace this baseline with `@primevue/icons` or `@primeicons/vue`.

The repository contains a small, unchanged SVG subset and the upstream license under [assets/primeicons](assets/primeicons/README.md). The panel concept now uses these shapes. It does not bundle a browser UI runtime or a full icon font.

| Interface meaning | PrimeIcons source |
| --- | --- |
| Play scene | `play.svg` |
| Playlist | `list.svg` |
| Blank outputs | `stop.svg`, with the explicit text label |
| Return to Live | `arrow-right.svg`, with the explicit text label |
| Cue pages | `th-large.svg` |
| Devices | `server.svg` |
| Intensity | `sliders-h.svg` |
| Colour page | `palette.svg` |
| Settings / More | `cog.svg` |
| Switch browser theme | `moon.svg` for dark, `sun.svg` for light |

An icon is not a complete command label. In particular, a square symbol must not obscure the difference between Blank outputs and Return to Live. Add distinct text and confirmation behaviour where required.

## Shared browser and embedded assets

1. Maintain one reviewed icon-ID manifest with source version, filename, license and output sizes.
2. In the web interface, use the selected SVGs through icon slots or a small local component. Do not load an entire font pack or depend on a CDN.
3. At build time, convert that same subset into monochrome alpha masks or a small LVGL-compatible glyph subset. Compare 24, 32 and 48 px results for clarity and memory cost.
4. Store only the selected icon ID in user configuration. Generate code and raster assets from pinned sources, with reproducible tooling and hashes.
5. Preserve PrimeTek's MIT notice in source distributions and release notices. Record any modifications; the concept recolours/scales embedded instances without changing source files.

LVGL cannot render a Vue component or a CSS `pi` class. The firmware exporter now converts the pinned SVG subset and approved white logo into LVGL alpha masks at build time, without on-device SVG decoding. The native setup screen uses a separate 192 by 39 logo derivative and imports its address, supporting-text and button colours from the preview CSS. Its existing Montserrat font remains distinct from the browser fallback; licensed brand fonts have not been embedded.

## Consistent component styling

Follow the [visual consistency contract](developer/VISUAL-CONSISTENCY-2026-11-14.md) for native refinements and matching previews: shared typography and spacing, charcoal fields and keyboards, one clear orange primary action, neutral secondary/disabled controls and restrained feedback. Reuse component roles rather than adding independent screen themes. This is a design rule, not physical LCD colour approval.

The [background follow-up](developer/BACKGROUND-AND-AUDIT-FOLLOWUP-2026-11-14.md) confines quiet static brand geometry to default welcome surfaces. Operational pages stay plain; user artwork overrides the default browser decoration. Physical LCD assessment remains separate.

The [release 84 correction](developer/VALIDATION-UI-ALIGNMENT84-2026-11-14.md) retains shared PrimeIcons while using RGB565 plus 8-bit alpha for native icon rendering under clipping. The web preview includes an external black bezel and square LCD boundary; its enclosure proportions remain a visual approximation.

## Before beta

The [13 November native refinement](developer/TOUCHSCREEN-RESTRAINT-AUDIT-2026-11-13.md) applies quieter cue surfaces, a shared 20/18/16/14px hierarchy and shared native button styles. It keeps the current palette, artwork and font assets. Basalte and Rithum inform visual restraint; Pharos remains a navigation reference. This is offline source work, not a new installed or physically colour-qualified release.

- Confirm font redistribution/embedding rights and include the actual fallback license.
- Review light/dark web states and physical-panel contrast, including selected, disabled, offline, partial and unknown states.
- Keep the canonical orange; test suitable foregrounds rather than assuming white text passes on orange.
- Review public naming, original logo assets and clear space separately from firmware qualification.
- Keep internal Brand Hub documents, licensed font files and private Toolbox source out of the eventual public repository.

See [sources](SOURCES.md) for dates and provenance. No private Brand Hub or Toolbox source files were copied into this repository.
