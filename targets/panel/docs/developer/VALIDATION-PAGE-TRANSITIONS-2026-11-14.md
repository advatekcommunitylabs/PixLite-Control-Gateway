# Native page transition correction, 14 November 2026

Source successor to candidate 88. Hardware testing, flashing and push remain on hold.

## Reproduced cause

More, Devices and Controls are sibling overlays above the persistent Cues page.
Their opaque background colour did not prevent transparency: the entry animation
changed the whole page's `opa` from 60 percent to full opacity. That also blended
its background, exposing the Cues logo, buttons and page title underneath.

A native LVGL pixel comparison hides and reveals only the underlying Cues logo
without advancing time. Before correction, 1,117 pixels in the header region
changed in the first More frame. This reproduces the reported visual symptom
in the current source; it does not establish the exact image installed on hardware.

## Correction

Keep incoming page backgrounds fully opaque. Use a short heading text-opacity
fade without fading the parent page, allocating a new framebuffer, or shifting
controls. Cue swipes, list feedback and intentional wake entry/exit keep their
existing behavior. Navigation remains stationary. The shared entry helper also
covers Web access, cue editing, Sleep settings, ADAR settings and action sheets.

A trial of moving all page children was rejected after the existing 96 KiB host
heap fixture failed. It is not in the final source. The final heading-only
feedback keeps all control bounds fixed and passes the original heap assertions.

## Verification

Private evidence pointer: `.local/current-page-transitions.txt`.

All 24 native scenarios pass. The new regression checks More, Devices and
Controls at 0, 40 and 80 milliseconds, finding zero exposed logo pixels in every
sample. It also checks rapid repeated navigation, the fixed navigation bounds,
return to Cues and zero output. Existing lock, wake-only first touch, swipe
cancellation, keyboard, saved language, catalogue and confirmed-action fixtures
retain their coverage.

Before/after images and transient frames are saved beside the logs. Existing
candidate-88 artifacts are preserved. The maximum catalogue fixture retains
9,584 free bytes and an 8,872-byte largest block in the unchanged 96 KiB LVGL
pool. These are host observations, not physical timing measurements.

The browser application, asset package, saved-profile schema and controller
protocol are unchanged. Browser and protocol suites were not repeated for
this native presentation correction. Physical smoothness and the installed
panel's exact behavior remain acceptance checks.

## Build result

Unsigned candidate 89 builds with the pinned ESP-IDF 5.5.1 SDK. Application size:
1,703,936 bytes. SHA-256:
`aa1adacfe81241b5a7ffa8d041c419f8746c2b74054f8cc6e75f023745befe4f`.
The accepted host run produces 86 native frames. The existing unused-function,
SDK configuration and deprecated dependency warnings remain unchanged. No
warning suppression, signing, USB access, flash or push was performed.
