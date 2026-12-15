# Startup preparation

Offline browser checkpoint, 23 October 2026. This implements the loading interaction and local browser preparation. It does not measure ESP32 boot duration, Ethernet acquisition, flash access, LVGL rendering or PixLite connection time.

The panel starts with a branded splash and a thin progress bar. Static HTML supplies an indeterminate splash before the application module runs. The application then reports five local preparation milestones: settings validation, image decoding, font readiness, saved-screen layout preparation and ready-to-operate handover. The bar represents completed work, not elapsed time or a measured firmware percentage. There is no Continue button to bypass the readiness gate.

The saved operator/setup screen is built under the splash. Both official WebP logo variants and assigned splash/wake artwork are decoded ahead of use; fonts settle before the saved layout is exposed. Existing image sizing limits still apply. Current screen layout and two browser frames are settled before handover; hidden tabs use a bounded frame fallback. This prepares the current browser view, not a measured native-panel cache or all possible future screens.

The default Advatek splash is used even without uploaded artwork. Artwork assigned to startup or both uses its existing cover/contain setting. Black or white text and the correct logo variant are selected from their actual startup background regions. A local backing protects contrast on mixed imagery. Reduced-motion preferences disable the fade and progress animation.

The mock uses a minimum 650 ms branded presentation to avoid a flash on very fast local loads, followed by a 180 ms fade. These are presentation choices, not boot-time estimates. Slower preparation holds the gate for actual completion. Optional image decoding has a 2.5-second deadline per resource, in parallel; font readiness has a 1.5-second deadline. Missing or timed-out optional assets use a fallback and a notice. Critical preparation failure keeps the gate closed and exposes Try again. Reset invalidates stale startup callbacks.

Output actions, underlying touch controls and web editing remain blocked until ready. Startup does not change playback, colour, programmed intensity, controller setup, passcodes or network configuration. Pending output/update/network work prevents a startup preview. A configured touch lock remains locked after handover. An empty factory profile hands over to the IP setup instruction. Idle time starts again at handover.

The offline mock performs no controller I/O. Display > Preview startup replays local preparation with the selected Saved panel or Draft preview settings. Preview artwork remains a separate still-image inspection with Continue. Neither preview reboots or flashes hardware.

## Firmware requirements

- Show the splash as soon as the verified display driver can draw, then prepare configuration, input, memory pools, assets and the saved operator layout in the background.
- Use readiness milestones from actual subsystem completion. Allocate and validate resources before enabling touch dispatch. Keep UI work bounded so the progress display stays responsive.
- Start Ethernet and controller readback independently. Do not wait indefinitely for DHCP, AutoIP or every saved PixLite before making local setup, diagnostics and offline states usable. Show address acquisition explicitly when no usable address is available.
- Treat controller playback as unknown until readback. Boot must never send Blank, Live, colour, intensity or replay commands, and must not reconnect by replaying uncertain writes.
- Keep native boot failure and recovery accessible; distinguish optional artwork failure from configuration/resource failures. Preserve the separate administrator and touch-lock boundaries.
- Measure cold/warm startup to first visible frame, touch feedback, local-ready state, usable Ethernet address and first confirmed controller state separately. Record board revision, firmware, artwork, saved controller count, heap/PSRAM peaks and degraded/offline cases before setting performance targets.

## Verification

The [startup browser suite](../tests/mock-boot-evaluate.js) adds 15 checks for delayed and hung assets, bounded fallback, fixed layout, readiness gating, output invariants, cancellation, offline controllers, touch lock and first-use handover. Display and reload suites also exercise custom artwork and the locked startup path. Browser preparation does not qualify the delivered panel's boot time or prove an end-to-end latency improvement.
