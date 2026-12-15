# Screensaver artwork assessment, 14 November 2026

This is feasibility assessment, not implemented full-screen image or video upload.
No decoder, filesystem, partition or network-source change has been made.

## Existing upload

Candidate 86 and later provide web Display logo upload: static PNG or WebP,
maximum 240 by 64 pixels and 32 KiB source. A separate 16 KiB limit applies to
the converted record. Authenticated Save logo places it above web sign-in and
in the native Cues header. Animated WebP is not accepted. Other screens retain
Advatek branding. These changes are still uninstalled on the panel in this chat.

The screensaver currently uses the Advatek logo and saved wake message. It has
no user-image, GIF, video or remote streaming path. The current SDK configuration
disables LVGL GIF and PNG decoders; uploaded static logos are converted by the
browser into the bounded native record instead.

## Recommended sequence

1. Add a separate screensaver image in web Display. Recommend 480 by 480 output,
   with a browser crop/fit preview, static PNG/WebP input and explicit Save/Remove.
   Keep the sign-in/Cues logo independent. Proposed initial source cap: 256 KiB.
   This is a design limit, not an accepted implementation contract.
2. Add an optional native motion treatment for the saved logo or artwork, such
   as slow positional drift or a restrained accent shape. Use existing colours
   and preserve automatic dimming, the configured timeout, immediate cancellation
   on wake, lock behavior and wake-only first touch. Animation must not dispatch
   controller output or keep the backlight at its daytime brightness.
3. Separately qualify uploaded animation. Prefer a short, bounded local animation
   over arbitrary video or remote URLs. Frame count, duration, decoded dimensions,
   decoder memory, storage and CPU need explicit limits. Video should remain a
   later capability, not an implicit extension of static WebP acceptance.

The user selected screensaver-only on 14 November 2026. Keep the existing
web sign-in and Cues-header logo independent. Cue-button backgrounds are outside
this upload scope.

## Resource and storage boundary

The current partition map has a 5 MiB storage partition, but existence of that
partition does not establish free space, a mounted filesystem, an upload endpoint
or power-loss-safe asset replacement. Do not put a large image into the 256 KiB
profile partition or silently expand the existing logo record. Preserve the OTA
slots and exact current assets. New media should use a separately reviewed slot,
write-new staging, validation before activation, and the previous asset on failure.

A 480 by 480 RGB565 frame is 460,800 bytes. LVGL 8.4 documents GIF decoding at
16-bit colour as four bytes per pixel, or 921,600 bytes for that resolution.
That exceeds the entire current 98,304-byte LVGL pool, before any UI objects.
A bounded allocation/decoder design outside that pool would be necessary; a
small compressed file does not imply a small decoded working set.

Espressif documents H.264 and MJPEG software decoding on ESP32-S3. Its current
ESP Player examples report 320 by 240 benchmarks, not 480 by 480 qualification
on this board with simultaneous display, web and controller traffic. These
figures support feasibility investigation, not a promised frame rate here.

## Acceptance for future implementation

Validate signatures and decoded dimensions, not only extensions or MIME claims.
Reject oversized, malformed, animated-when-static and partially uploaded input.
Keep upload authenticated and generation/revision bound. Preserve assets on
failed writes, full storage, reset and interrupted activation. Check exact cleanup
and restoration semantics before integration.

Match browser preview and native display. Measure PSRAM, internal DMA heap,
largest free block, rendering, wake latency and sustained controller/web activity
on the exact board. Retain dimming and a plain fallback screen if media is invalid.
Host rendering cannot establish LCD appearance or physical smoothness.

## Primary references

- [LVGL 8.4 GIF decoder](https://lvgl.io/docs/open/8.4/libs/gif.html), LVGL project,
  publication date unavailable, checked 14 November 2026. Gives decoder enablement
  and decoded-memory formulas.
- [LVGL 8.4 styles](https://lvgl.io/docs/open/8.4/overview/style.html), LVGL project,
  publication date unavailable, checked 14 November 2026. Describes group opacity
  and intermediate layers versus individual drawing properties.
- [Espressif ESP Player](https://github.com/espressif/esp-gmf/blob/main/packages/esp_player/README.md),
  Espressif, publication date unavailable, checked 14 November 2026. Describes
  software video decoding and its own test environment. Not a pinned dependency
  of the current panel application.
