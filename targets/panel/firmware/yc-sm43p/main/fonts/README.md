# Native Latin supplements

Generated from the Montserrat Medium TTF bundled with LVGL v8.4.0, using
`lv_font_conv` 1.5.3. Source SHA-256:
`421f26b23e2be6b98373d32acd3cb2897b154d4bf0a77d26534ce476e4cbed53`.

Copyright 2011 The Montserrat Project Authors. Distributed under the SIL Open
Font License 1.1; retain OFL.txt with the generated fonts and firmware distribution.
These are additions to the existing Montserrat font, not a new typeface.

Rebuild each size 12, 14, 16, 18, 20 and 26 with:

```text
lv_font_conv --font <LVGL>/scripts/built_in_font/Montserrat-Medium.ttf --size <size> --bpp 4 --format lvgl --range 0xA0-0xFF,0x152-0x153,0x2018-0x2019,0x2026 --no-compress --no-kerning --lv-font-name panel_latin_<size> -o panel_latin_<size>.c
```

Use the portable `lvgl.h` include and remove local paths from generated comments.
`panel_font` preserves the six existing font sizes and adds these fallback glyphs.
No new image buffer or LVGL heap allocation is introduced by the font data.
