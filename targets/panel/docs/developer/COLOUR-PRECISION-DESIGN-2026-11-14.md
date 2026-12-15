# Colour precision and slider mapping, 14 November 2026

Status: API review and implementation design. Full 16-bit editing and saved-cue support are not implemented by this UI pass. Current Fine tune explicitly identifies its 8-bit 0-255 values; it now exposes all verified RGB/RGBW/RGBWX channels.

## Verified API contract

Advatek Lighting, *PixLite Mk3 API v1.9*, document V20260617 (17 June 2026), Table 46 on page 79 was visually checked against the shared versioned PDF, not only its text extract.

- `modePlayback`, `op: "Color"`, accepts `colorRes: "8Bit"` or `"16Bit"`.
- `color` still contains three, four or five logical values for RGB, RGBW or RGBWX. Each value is 0-255 for 8-bit or 0-65535 for 16-bit. W is the fourth logical value and X the fifth.
- Do not turn a five-channel colour into ten API array elements or manually split each API value into coarse/fine bytes.
- `config:pix.inFormat` describes incoming DMX channel data (page 27). It is distinct from the playback request's `colorRes`. Do not infer playback precision or W/X roles from a pixel-type name or an input byte-order selection. A physical fixture's effective precision still depends on its reported capability and wiring.

The reference originals remain in the shared `references/advatek/protocols/` collection and were not copied into this repository. The review caused no device traffic.

## Slider mapping

A LUT with one entry per usable slider position is possible, but a linear integer mapping produces the same result without storing a table. Let `travel` be the actual thumb travel, not the entire widget width, and clamp the pointer position `p` to 0 through `travel`:

```text
maximum = 255 or 65535
value = (p * maximum + travel / 2) / travel
thumb = (value * travel + maximum / 2) / maximum
```

Use integer division with a sufficiently wide intermediate. Refuse zero or invalid travel. This maps both endpoints exactly, remains monotonic and adapts to width changes. A few hundred physical slider positions cannot select every 16-bit integer. Full precision therefore needs numeric entry with step 1, or an equivalent fine adjustment, alongside the coarse slider. Display the actual value and selected bit depth. Do not silently quantize a supposedly 16-bit fine control to 8 bits.

The wheel and RGB level should operate on normalized RGB values and then scale to the selected maximum. They must continue to leave W/X unchanged. Precision changes are preview edits: 8-to-16 conversion is `value * 257`; conversion back to 8 bits rounds explicitly and can lose detail. Nothing is saved or dispatched merely by moving a slider, changing precision, typing a value or returning from Fine tune.

## Required successor work

1. Add an explicit colour resolution to the UI's captured selection and request. Keep existing 8-bit cues as 8-bit without changing their visible or output values. Verify controller support and any preference derived from reported fixture capabilities; do not use names as capability proof.
2. Extend the saved-cue format and native persisted storage with resolution and values wide enough for 65535. Current native cues contain five `uint8_t` values, and browser validators reject values above 255. A label-only or request-only change would be incomplete. Version and test migration of existing profiles, preserve credentials and neighbouring/group bindings, and define downgrade/recovery behavior before deployment.
3. Extend native and browser dispatch validators, exact status matching, imports/backups and per-member group projection together. Readback must match the captured resolution as well as all channel values. Unknown support, mismatched resolution or changed layout blocks confirmation of a successful output. Preserve the existing explicit Apply, captured confirmation, authorization and no-retry behavior.
4. Provide bounded numeric entry for all exposed channels, with 0-255 or 0-65535 validation. Keep five channels within 480 by 480, retain touch areas, the 96 KiB LVGL pool and the existing wheel buffer. A screen-sized LUT is not a substitute for numeric fine entry.
5. Test 0, 1, 255, 256, 32768, 65534 and 65535; reversed W/X roles; independent W/X; 8/16 conversion; changed layouts; malformed data; saved-cue migration; cancellation; exact readback and zero output from editing. Input byte order and logical playback values need separate cases. Native renders and browser tests precede any separately authorized hardware validation.

Hardware testing, flashing and pushing remain on hold. This design is not a claim of 16-bit hardware or persisted-profile qualification.
