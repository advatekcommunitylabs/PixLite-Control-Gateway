# Browser installer release preparation

The shared gateway browser route uses ESP Web Tools 10.5.2. Arduino IDE and
the existing sketch ZIPs remain available while the Waveshare boards are pending.
[Shared installer staging](../../../installer/README.md)

## Build without connecting hardware

Use Node 24, pnpm and Arduino CLI with Arduino-ESP32 **3.3.10** installed.
Generate and review both sketches, commit a clean source tree, then run:

```text
pnpm compile:installer <arduino-cli-executable> <new-build-directory>
pnpm build:installer <new-build-directory>/builds.json <new-package-directory>
```

The compiler uses both board profiles from `boards/manifest.json`, checks the
core version and records the source revision and output hashes. It does not
enumerate ports, upload or open a serial connection. The packager checks those
hashes, the ESP32-S3 image headers, partition ranges and four split images.
It refuses an existing destination. Partial results remain available for review.

Never substitute an older build or stamp a different revision into its receipt.
The source receipt is an audit record, not a cryptographic attestation of the
compiler or an independent publisher signature.

## Preserve settings and board identity

Use the emitted split map: bootloader at `0x0`, partition table at `0x8000`,
boot selection at `0xe000`, application at `0x10000`. The supported Arduino
partition scheme must retain NVS at `0x9000`. Writes must not intersect NVS,
filesystem or other persistent-data partitions, including sector rounding.
Do not publish the Arduino core's full-flash merged image, whose padding would
overwrite these areas. The bootloader header must already contain DIO, 80 MHz,
16 MB settings because this browser path retains the image headers.

The manifest prompts before erasure, and disables Improv Wi-Fi detection.
Preservation applies only if the user leaves erase unchecked and the installed
partition layout is compatible. It is not a guarantee for arbitrary supplier
firmware. Export a redacted configuration backup and record passwords privately.
The browser cannot identify the physical pin map from ESP32-S3 chip detection.
Users must select and check the exact board label.

## Qualification and publication

Generated `release.json` files have all qualification flags false. The tracked
`docs-site/installer/catalog.json` also keeps both boards pending. Do not set
these flags from offline unit or browser-fixture results.

Before enabling one board, retain actual evidence for that exact source and
artifact tuple: correct board and power arrangement, first install, version and
web sign-in, compatible upgrade without losing settings, explicit reset,
occupied port, denied permission, interrupted install and recovery. Keep field
contacts and controller Ethernet disconnected during USB installation.

After those checks pass, review the versioned release directory, its four
firmware files, hashes and qualification record. Stage it under
`usb/releases/<board-id>/` in the shared site and change only that board's source
catalogue status to `qualified`. The page verifies every file before creating its Connect
action. Keep Arduino visible as the fallback. Publish the static site separately
under the project's existing release process, over HTTPS. This change does not
create, enable or modify a deployment workflow.

The downloaded hashes detect changed bytes. They rely on the integrity of the
same hosted release metadata and do not independently authenticate the publisher.
Successful browser transfer is separate from a booted-version check and device
acceptance. No current candidate packages have passed those hardware checks.

## Offline checks

```text
pnpm test:installer
pnpm typecheck
pnpm test
pnpm check:docs
pnpm check:generated
```

Stage the shared installer on loopback to check card selection and pending status.
Test a browser manifest with fixture firmware before connecting a board. Actual
USB transfer, boot readback and recovery remain separate hardware checks.

## References and notices

- ESPHome, [ESP Web Tools](https://esphome.github.io/esp-web-tools/), accessed
  14 November 2026. HTTPS, manifest, erase prompt and optional Improv behaviour.
- Espressif Systems, [Arduino-ESP32 3.3.10 build recipes](https://github.com/espressif/arduino-esp32/blob/3.3.10/platform.txt),
  accessed 14 November 2026. The actual build's `flash_args` controls packaging.
- Google LLC, [Lit BSD license at the shim's 1.6.0 tag](https://github.com/lit/lit/blob/%40lit-labs/ssr-dom-shim%401.6.0/LICENSE),
  retained under `docs-site/installer/notices/lit-LICENSE` because that npm tarball
  omits its repository license. Other runtime dependency notices are copied from
  the pinned dependency tree to the generated installer `licenses/` directory.

The Portworld YC-SM43P entry uses its own verified ESP-IDF update and recovery
flow in the shared installer.
