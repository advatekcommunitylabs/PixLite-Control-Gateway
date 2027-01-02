# Build and verify the gateway

For installation, use the [hardware guide](getting-started.md). For a firmware change, start with the host tests, then build the exact board you intend to test.

## Local checks

From the repository root, use CMake, a C/C++ toolchain, Node.js 24 and Python 3.11 or later. Install the locked browser installer dependencies first.

```powershell
pnpm --dir targets/contact install --frozen-lockfile
cmake -S . -B .build/host
cmake --build .build/host --config Release
ctest --test-dir .build/host -C Release --output-on-failure
node --test tests/*.test.mjs installer/tests/sonoff-usb.test.mjs targets/contact/tests/browser-installer.test.mjs
```

### Check shared navigation

The Ethernet workspaces use the same task order where capabilities overlap.
The Touch Panel groups settings under a heading and keeps each destination
directly accessible. On SONOFF, the Inputs heading is the destination for
both the sidebar and the checklist. Existing links to `#inputs` still work.
The two Waveshare profiles use the same embedded page.

Run these after installing the locked dependencies in both targets. The
navigation check uses Edge with intercepted requests. It exercises keyboard
focus, active sections, back and forward navigation, and the legacy Inputs
link on both packaged pages. It rejects unexpected writes.

```powershell
pnpm --dir targets/contact run build
pnpm --dir targets/contact run check:generated
node tests/shared-navigation.mts
npm --prefix targets/panel run test:installed
```

The installed panel simulations and the package builder use the same static
file types in `targets/panel/tools/web-mime.mts`. That table does not grant
permission to upload SVG artwork. Keep the approved wordmark checks and
customer image validation separate.

### Check both cue editors in Edge on Windows

Run these after the Release build, with Edge installed and Python on your path.

```powershell
npm --prefix targets/panel ci
npm --prefix targets/panel run test:gateway:edge
```

For the Dongle-M editor alone, run `node tests/sonoff-ethernet-browser.mjs --edge-only`. These tests use simulated devices. Check the [hardware results](gateway-implementation.md) before deciding what to repeat on the bench.

## Where to make a change

| Change | Start here |
| --- | --- |
| Select hardware | [Board profiles](../core/boards.json) select the target, installer and ordered [modules](../core/modules.json). Keep pin maps, drivers and flash layouts in the target. |
| Change a cue | [Cue definitions](../core/pixlite_cues.h), [storage](../core/pixlite_cue_store.h) and [execution plan](../core/pixlite_cue_plan.h). Preserve stable IDs and reject stale edits. Skip linked intensity if playback fails. |
| Change the setup screens | [Shared cue editor](../installer/cue-editor.mjs) and [styles](../installer/workspace.css). Show the saved controller, named input and assigned action together. |
| Commission a Dongle-M | [Setup](../installer/setup.mjs) and [USB transport](../installer/sonoff-usb.mjs). Keep radio setup on USB. |
| Change the version | [Release header](../core/gateway_release.h). Each board still needs its own package digest, recovery checks and hardware evidence. |

## Build for the right board

- [Dongle-M MG24](../targets/sonoff/README.md#build-locally) uses Tasmota on the ESP32. Build recovery first. Leave the vendor radio firmware in place.
- [Touch Panel](../targets/panel/firmware/yc-sm43p/README.md) uses ESP-IDF for the Portworld YC-SM43P 395HSD. Check the web asset budget and signed update sequence separately from the Gateway version.
- [Contact Trigger](../targets/contact/README.md) has separate Waveshare builds for direct GPIO and isolated inputs. Match the full board name before selecting a sketch.

## OSC routing

Touch Panel and Dongle-M accept `/pixlite/cue/1` through `/pixlite/cue/32`. The panel also accepts `/screen/cue/N`. On Dongle-M, assigned USB actions reserve their corresponding numbers from 1 to 3. The aliases `single`, `double` and `long` only address USB actions.

Check the sender filter and clear queued packets when the profile or interface address changes. Waveshare uses contact inputs.

## Before release

Run the [installer checks](../installer/README.md) locally. Keep credentials, keys, flash backups and device captures outside Git. Only approved installer files go to GitHub Pages.

[Earlier build notes and test procedures](https://github.com/advatekcommunitylabs/PixLite-Control-Gateway/blob/5ea2b778fe9a9e6d2f495f56b9c706a3c87cce82/docs/development.md)
