# Optional touchscreen Colour page

## Native operator Colour controls

The wheel, sliders, presets and confirmed numeric edits apply colour to the
selected controller. Drag updates are coalesced while one request is in flight.
Opening the page, switching targets and refreshing the layout only read state.
Live output requires a current layout read. If the read expires or fails, or
Ethernet reconnects, tap the wheel or select **Refresh** to check the layout
again. Once the layout is ready, tap or drag the wheel to apply a colour.
Cue editing keeps **Use colour** and stages the selection for the cue.

With multiple saved controllers, the operator Colour page opens with **All Controllers**
selected. All layouts must be verified before a batch starts. The panel sends
only the channels supported by each controller. Mixed W/X assignments use
the raw White and Extra labels. Adjustments are sent sequentially, and an
unverified result stops the batch and clears any queued adjustment.

To switch back to live input from **Cues**, create a **Return to Live** action in
the cue editor and choose its controller or group. The native Colour page stays
focused on colour adjustments.

23 October 2026 mock reference. The [native candidate and shared-profile progress](developer/PANEL-PARITY.md) are tracked separately. Physical colour calibration remains unverified.

## Current dimmer and precision, 16 November 2026

Installed native/browser controls now retain RGB bases separately from a
normalized RGB dimmer. Fading through zero preserves the selected colour.
W and X remain independent. Fine tune offers 8-bit values (0 to 255) and
16-bit values (0 to 65535), with numeric entry as well as sliders. Precision
is an explicit command setting, not inferred from the Operator palette.

Schema 17 preserves bases, resolution and dimmer in saved Colour cues. New
persistent features require a compatible recovery image. The signed 96/97
pair is prepared offline; it is not installed. See the
[verification record](developer/VALIDATION-COLOUR-DIMMER-2026-11-16.md).
Earlier dated scopes below remain historical; the legacy Simulator is 8-bit.

## Native UI successor, 12 November 2026

The source successor to exact candidate 80 has a stationary 60px navigation bar and a 180px colour wheel. RGB level scales only the three RGB components, with 0 to 255 values. W/X remain independent. Individual RGB sliders are in Fine tune; returning preserves their preview without applying output. The native wheel owns one 97,200-byte PSRAM buffer while open and frees it on close. Unknown layout or unavailable access blocks Apply. W/X labels depend on verified channel count and the explicit saved assignment, never the product name.

The installed panel preview follows that geometry. The browser configuration controls retain their existing layout. New preview labels have English, French and Spanish catalog entries. Full native LCD localization, physical colour calibration and hardware behavior remain separate acceptance gates. Offline native renders, memory checks and focused installed-browser tests have passed for this successor. See the [12 November validation record](developer/VALIDATION-NATIVE-MEDIA-UI-2026-11-12.md) for exact scopes, fixes and limits; historical checks below remain separate.

## Configurable RGB presets, successor to release 93

Display > Colour page offers three colour swatches, defaulting to red, green
and blue. Changes remain in the browser draft until Save. The same saved RGB
presets appear on the native picker and its browser preview, including
selection-only cue editing. Choosing one changes the RGB preview; W and X
remain independent and Apply is still explicit. Black and white are valid
presets. Backups include the three values.

This successor uses profile schema 16. Existing profiles load the factory RGB
presets without a startup write. Custom presets cannot be saved while the
rollback image only supports an older profile format. Older installed firmware
shows the preset settings disabled with an update message. Release 95 and its
compatible release 94 fallback were [installed over USB on 16 November](developer/VALIDATION-USB95-2026-11-16.md).
Physical UI review remains pending.

Candidate 95 also makes Return to Live and Apply colour visibly respond while
pressed. Press feedback is temporary; it does not imply confirmed playback.
The native pressed styles are allocated only while the picker is open and
released on close. See the [candidate validation](developer/VALIDATION-PRESETS-NETWORK-ADMIN-2026-11-15.md).

Offline checks cover the profile migration, persistence, backup round trip,
malformed values, W/X independence and zero output from preset selection.
Native rendering retains the 96 KiB LVGL pool. The installed build omits demo
telemetry generators while host Simulator builds retain them, keeping the
existing asset limits unchanged.

## Operator controls

The touchscreen has an optional **Colour** navigation button. It opens a dedicated page with a target selector, touch colour wheel, three presets, channel sliders, **Apply colour** and **Return to Live**. Hex entry is available in the web interface only. Colour has its own optional navigation button; Controls contains Play, Intensity and Live. All controls fit the logical 480 Ã— 480 panel without scrolling, including five channel sliders with 48-pixel input hit areas.

| Selected target layout | Sliders |
| --- | --- |
| RGB | Red, Green, Blue |
| RGBW | Red, Green, Blue, White |
| RGBWX with unassigned white roles | Red, Green, Blue, White (W), Extra (X) |
| RGBWX with explicit RGBCCT mapping | Red, Green, Blue, Warm white (WW), Cool white (CW) |

Channel values are 8-bit integers from 0 to 255. The wheel changes RGB hue and saturation, preserving the current RGB maximum level, or using full level when starting from black. RGB sliders set each component independently. White channels stay independent of the wheel, hex entry and RGB presets. No automatic white extraction, Kelvin temperature conversion or calibrated CCT blending is implied.

Click or drag the wheel. Keyboard arrows left/right adjust hue; up/down adjust saturation; Home selects zero saturation and End full saturation. The wheel exposes an accessible value description. RGB hex entry describes the first three channels only.

Choosing values changes the preview only. Apply captures all selected channel values and target identities in one simulated request. Existing confirmation policies also cover colour actions. Cancel, expiry, target/layout changes, Save and locking cannot replay a pending request. Return to Live clears colour readback while preserving intensity values and overrides.

## Web setup and fixtures

In **Display**, toggle **Show optional Colour page on the touchscreen**, preview the draft, then Save. The default is enabled. Disabling this page also removes its device-detail shortcut but leaves web colour controls separate. **Visibility > Set colour** remains the global switch for both surfaces.

In **PixLites**, **Simulate pixel colour type** selects RGB, RGB + W, RGB + W + X or Unavailable for each fixture. This represents the future controller configuration readback. It changes no controller and resets to RGB on reload. Product names do not determine pixel colour types.

For RGBWX, set **RGBWX white channel assignment** to either **W warm, X cool** or **W cool, X warm** when the actual pixel arrangement is known. Save applies this non-secret panel mapping. Unassigned roles remain labelled W and X. Changing the assignment clears selected extra-channel levels without changing any output. The assignment and optional page visibility persist in local settings and backups; simulated colour values and fixture pixel types do not.

A group uses the largest known channel set among its selected members: RGB, RGBW or RGBWX. Each member receives only its supported channels. RGB members receive RGB; RGBW members receive RGB plus W; RGBWX members receive all five. When every five-channel member has an explicit white assignment and no RGBW member is included, the picker uses semantic warm/cool controls and maps each five-channel member's physical order. Otherwise it uses generic White (W) and Extra (X) controls in physical channel order, without inferring a temperature for the RGBW white channel. An unknown member layout blocks Apply for the entire group. Captured per-member layouts are revalidated before dispatch. Disconnected targets still follow the existing immediate command block and delayed status presentation.

Web **Output controls** uses the same channel layout, wheel and values. Draft preview disables wheel/sliders and output actions on both surfaces. Preview, Save, backup/import, visibility and profile edits issue no simulated lighting action.

![Offline RGBCCT page with independent warm and cool white sliders](assets/mock-rgbcct-panel.png)

## Protocol reference and limits

Advatek Lighting, *PixLite Mk3 API v1.9*, V20260617, 17 June 2026, section 7.7.3, Table 46, printed page 79, specifies colour playback arrays in R, G, B, W, X order. It allows 3, 4 or 5 values for RGB, RGBW and RGBWX respectively, with 8-bit or 16-bit resolution. The PDF table was visually checked. The API defines W/X channel positions but does not assign their colour temperatures. See the [shared versioned reference](../../references/advatek/protocols/README.md) and [source provenance](SOURCES.md).

The model uses normalized per-target arrays, not a complete wire request. Firmware must verify the actual `config:pix.colorType`, pixel configuration and semantic white mapping before dispatch. This mock implements 8-bit selection only; 16-bit values, physical colour mixing, real readback, touch latency and embedded graphics performance remain unverified.

## Checks

The model tests include layout compatibility, W/X ordering, HSV conversion and backup migration. The 24 October 2026 hex-removal revision passes 30 [colour-page browser checks](../tests/mock-colour-page-evaluate.js) and 89 main interaction checks. Tests explicitly retain web hex entry and validate wheel/sliders without any panel hex field. The complete browser suite contains 406 checks. Pointer click/drag was also checked through the user-facing preview in the initial colour-page revision. Its 390-pixel browser layout check retained all five logical 48-pixel sliders, with the panel scaled proportionally to 336 pixels and no horizontal overflow.
