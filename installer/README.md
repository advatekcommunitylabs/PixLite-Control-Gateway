# Browser installer migration

## Guide site preview

The gateway guide site includes one flashing page and a separate USB setup page for an installed Dongle-M. The Markdown in this repo supplies the guides. [Contact Trigger guide site](https://advatekcommunitylabs.github.io/PixLite-Mk3-Contact-Trigger/)

Run the local build with Node.js 24, the locked Contact Trigger dependencies and Python 3.11 or later. It produces a static directory with relative links, including when served under a GitHub Pages project path. The normal preview includes no firmware. Both board routes use source in this checkout.

```powershell
pnpm --dir targets/contact install --frozen-lockfile
node tools/build_gateway_site.mjs .build/gateway-site
python -m http.server 8768 --bind 127.0.0.1 --directory .build/gateway-site
```

Open `http://127.0.0.1:8768/`. An existing Contact Trigger checkout with the locked dependencies can be supplied with `--contact-deps path/to/checkout`.

To offer a rebuilt factory Touch Panel kit from the same page, supply its ZIP and reviewed SHA-256 using `--stock-zip` and `--stock-sha256`. The kit must include the launcher, stock installer and pinned Windows wheels so it can run offline.

The [Gateway installer](https://advatekcommunitylabs.github.io/PixLite-Control-Gateway/install/) is published from the root of `gh-pages` in this repository. Build locally and publish only the reviewed site output. Never publish a backup or a working directory. GitHub runs the [Pages deployment](https://docs.github.com/en/pages/getting-started-with-github-pages/configuring-a-publishing-source-for-your-github-pages-site) for the branch. No build workflow is required in the repository.

To check the customer journey, build a second preview with `node tools/build_gateway_site.mjs .build/customer --customer`. This excludes contributor pages, bench records and private preview packages. Firmware stays unavailable. Release builds use the same guide selection.

## First Gateway release

### Dongle-M first

Test new candidates privately on the actual board. Keep the last qualified pins unchanged until all checks pass. A successful app-only update, an earlier stock restore or a simulated USB install cannot qualify a different factory image.

1. [Package the candidate](#prepare-a-dongle-m-candidate) from a recorded source revision. Complete the six checks below on that image. Keep original firmware, settings, serial captures and recovery records outside the site.
2. After review, set the top-level `scope` in `installer/release.json` to `"sonoff-only"`. Keep schema version 1. Set the shared `packageVersion` and full `sourceRevision`. The sole entry in `boards` must be `sonoff-dongle-m-mg24`, with `catalogSha256` set to the digest of the final reviewed catalogue. Leave only `release.json` and `firmware-factory.bin` in that board's package directory.
3. Run `node tools/build_gateway_site.mjs .build/release-site --release-dir <private-input-directory>`. Check the Dongle-M download, flash, completion and setup handoff in a desktop browser. Both panel modes and both Waveshare cards must stay unavailable for browser flashing. Building the site does not publish it.

Both release scopes require the matching firmware source. Before staging, put `sonoff-source.zip` beside the board directories in the private input directory. Add its reviewed SHA-256 as `sourceSha256` next to the Dongle-M `catalogSha256`. Keep the source ZIP out of the development branch. Publish it beside the firmware on gh-pages. Never commit a backup. The build never infers a smaller release from missing files. Without an explicit scope, all requirements below apply.

### Prepare the Dongle-M source download

Read the [distribution notices](../THIRD_PARTY_NOTICES.md) before publication. A notice-only archive revision needs a new reviewed source digest even if the ESP32 bytes stay identical. Keep the firmware revision, catalogue and factory digest tied to the tested build. The generated site includes a local **Licences and credits** page and uses the same original hardware drawings for review and customer builds.

Use the local checkout containing the firmware commit and the exact prepared build directory. Supply the public device root certificate used for that build. Create a new archive for review. If rebuilding from an extracted archive, keep `--tasmota` pointed at the pinned Git checkout and use `--build-dir` for the extracted Tasmota project. The same source comparison runs in either case.

```powershell
python tools/package_sonoff_source.py --tasmota .build/Tasmota --cjson .build/cJSON --ca $publicCA --source-revision $sourceRevision --factory-sha256 $factorySha256 --output "$inputs/sonoff-source.zip"
python tools/check_sonoff_source.py "$inputs/sonoff-source.zip" $sourceRevision $factorySha256
Get-FileHash "$inputs/sonoff-source.zip" -Algorithm SHA256
```

The exporter reads pinned Git objects, applies the overlay and compares the result to the build directory. It omits demo media and executables. Check the editable inputs, modified Tasmota files, build steps, dependencies and distribution notices. Test a clean build from the extracted sources before release. Review the Advatek artwork permissions separately. The [Tasmota licence](https://github.com/arendst/Tasmota/blob/1e4d046ace4081112122f0a7b251c6da1dd24196/LICENSE.txt#L245-L260) describes providing source alongside object code. The site checks archive integrity, required files, firmware revision and factory digest, then links the ZIP on the installer page. These automated checks cannot verify redistribution rights or prove the source builds.

### Check the staged site

To test the release path without hardware, run the following in PowerShell from the repository root. The test creates a temporary copy, builds a site using synthetic firmware, and opens it in Edge under a project subpath. It checks the download, simulates completion and verifies the setup and manual links. It never opens a serial port.

```powershell
$env:GATEWAY_TEST_SONOFF_EDGE = '1'
node --test tests/gateway-site.test.mjs
```

For a reviewed staged package, run `node installer/tests/shared-flash-browser.mjs <installer-url> --sonoff-only` on the same computer. This browser check reads the staged files and leaves the physical install for the operator.

### Combined Dongle-M and Touch Panel release

**Blocked for new panels.** The private Windows kit creates an identity on loopback. Browser installation from the hosted site needs a reviewed way to create that identity on each unit. Signed update verification alone does not cover this. Keep the public route closed until that code and its physical evidence are available.

The factory receipt binds `board`, `version`, `sourceRevision` and `catalogSha256` to the release. Its `parts` object maps each of the three binary filenames to its SHA-256. Under `qualification`, record independent results for `browserUsb`, `stockBackup`, `stockRestore`, `unitIdentity`, `normalBoot` and `fallbackBoot`. A receipt supplies evidence only. The site must build its own first-install route from reviewed source.


Build both firmware targets from one recorded source revision. The common package label comes from `core/gateway_release.h`. A panel's signed boot sequence is a separate increasing integer. Never substitute the Gateway version for that integer.

| Folder under the private input directory | Reviewed inputs |
| --- | --- |
| `portworld-yc-sm43p-395hsd/` | `release.json` and signed `app.bin` for supported Advatek panels. Separate browser factory receipt `factory.json`, `bootloader.bin` and `partitions.bin`. The signed app must match the update. |
| `sonoff-dongle-m-mg24/` | `release.json` and `firmware-factory.bin` with the exact image and all six physical checks below. |

1. Install the locked dependencies in this repo with `npm ci --prefix targets/panel` and `pnpm --dir targets/contact install --frozen-lockfile`.
2. Complete the panel's recorded evidence checks, including browser USB, fallback, recovery and both controllers. Confirm `npm --prefix targets/panel run release:check` and the browser installation gate. Verify the Dongle-M independently, including a real stock restore. Keep same-unit backups, keys and captures outside all packages.
3. After review, pin the exact package version, firmware source commit and SHA-256 of each complete catalogue in `installer/release.json`. The panel catalogue binds the supported starting apps, signing key and target bytes. Pin the reviewed factory receipt separately as `factorySha256`. A Windows archive cannot qualify browser provisioning. A pending build must keep the release pins unset.
4. Run `node tools/build_gateway_site.mjs .build/release-site --release-dir <private-input-directory>`. This command requires both boards and rejects private preview flags. It builds the signed updater from this checkout and applies the existing ESP browser policy to Dongle-M. Only the generated catalogue can enable the Dongle-M. Waveshare stays pending.
5. Review and test the generated site under its intended project path. This command does not upload anything. The Touch Panel source repository can stay private.

Run `node --test tests/*.test.mjs installer/tests/sonoff-usb.test.mjs targets/contact/tests/browser-installer.test.mjs` for the local build contracts. Run `node installer/tests/setup-browser.mjs <staged-install-directory>` for browser fixtures without hardware.

## Standalone installer preview

On the [installer page](index.html), choose the exact board and select **Open USB installer**. The selected board opens its checks and controls in the same workspace. Each board also has a recovery route. To see the chooser without staged firmware, run this command and open `http://127.0.0.1:8765/`.

```powershell
python -m http.server 8765 --bind 127.0.0.1 --directory installer
```

The legacy `--panel-zip` option is confined to private previews with the previously pinned 103 archive. The Gateway release path uses signed app bytes and a reviewed catalogue directly.

The staged page uses the Contact Trigger browser installer for both Waveshare boards and the Dongle-M. The selected route checks its catalogue and matching release before offering a connection. Each Waveshare release must record browser USB, physical board, stock recovery and settings-preservation checks for its exact source revision. Arduino IDE remains available from each applicable route.

After a successful flash, select **Done** to return to the setup step for that board. Open **Troubleshooting** if you need to reconnect for serial logs or recovery.

For a local package with the original ESP Web Tools assets, install the locked Contact Trigger dependencies or use the existing browser-installer checkout with the same dependencies installed.

```powershell
pnpm --dir targets/contact install --frozen-lockfile
node targets/contact/tools/stage-gateway-installer-assets.mjs targets/contact .build/installer-site
node --test targets/contact/tests/browser-installer.test.mjs
```

Only update a board's catalogue entry to `qualified` after collecting its physical evidence. Stage that board's approved `release.json` and firmware files under `usb/releases/<board-id>/`. The page checks the board-specific flash map, file sizes, SHA-256 values and matching board before it offers Connect.

Run the browser flow check against the staged signed preview with `node installer/tests/shared-flash-browser.mjs <installer-url> [stock-kit-directory]`. The optional stock test starts the local companion with `PIXLITE_STOCK_PYTHON` or the Python on your PATH. The test uses fixtures for qualified ESP releases and leaves the hardware gates on disk alone.

The Touch Panel has two choices in the same workspace. **Advatek firmware installed** loads a staged signed updater. **Factory Portworld firmware** uses the stock Windows kit. A stock kit built from this repository launches the same workspace on localhost so the existing identity generator can issue a unique identity and the browser can check the stock image. Previously packaged kits can still be used through their original launcher.

**Why two USB steps?** First install the signed firmware and restart. When **Device setup** appears, continue to step 2 in the same workspace. The installer checks that the panel confirmed the first boot before it offers **Save firmware copy**. This writes the same signed release to the second slot. Restart again and check **Firmware** before configuring cues.

The 395HSD layout reserves two 5 MiB firmware slots. Later updates reuse the inactive slot and keep the last working release available if startup fails. Skipping step 2 cannot free space for settings. Keep the original Portworld image for that specific panel and export the Gateway configuration separately.

## Configure an installed Dongle-M

Open **Set up an installed Dongle-M** from the SONOFF card. Connect USB and Ethernet, set the site time server, and pair or find a Zigbee button. With discovery-enabled firmware, choose the detected PixLite Mk3, enter its Operator password, and load its scenes and playlists. Earlier firmware accepts a manual controller address, MAC and filename. Select **Learn button** and press the remote to jump to its cue assignment. For OSC only, skip pairing and enable OSC input. The page derives the credential locally and clears the password after saving or disconnecting. [Dongle-M commissioning](../targets/sonoff/README.md#bench-commissioning)

In **Map actions**, choose what each press or OSC message does. The action-mapping candidate adds IKEA double taps, playback fades, and pixel intensity presets. One press can change playback and intensity together. The browser shows these options when the connected firmware supports them. [Map intensity and double taps](../targets/sonoff/README.md#map-intensity-and-double-taps)

**Saved setup** shows the saved controller, paired devices and action assignments. The device-learning candidate adds **Set up** and **Learn state** for paired devices. Learn each state once, name it, and choose an action. [Learn a device’s states](../targets/sonoff/README.md#learn-a-devices-states)

**Backup** downloads the saved setup as JSON and can load it into a draft for later use. Export it before a factory flash. Keep the separate same-unit stock image for firmware recovery. [Back up and restore Dongle-M setup](../targets/sonoff/README.md#back-up-and-restore-setup)

Use desktop Chrome or Edge on localhost or HTTPS for USB setup. The page explains how to use the Python fallback if USB is unavailable. [Web Serial API compatibility](https://developer.mozilla.org/en-US/docs/Web/API/Web_Serial_API#browser_compatibility)

Run the connection, reply parsing and profile tests locally with `node --test installer/tests/sonoff-usb.test.mjs`.

## Prepare a Dongle-M candidate

Build the USB recovery and gateway images in the order shown in the [Dongle-M build guide](../targets/sonoff/README.md#build-locally). Record the full source revision and the SHA-256 of both `.pio/build/tasmota32/firmware.factory.bin` and `build_output/firmware/tasmota32-safeboot.bin` from the Tasmota checkout. Packaging verifies the local recovery bytes inside the factory image and creates a pending release with all hardware checks set to false.

```powershell
python tools/package_sonoff_installer.py .build/Tasmota .build/sonoff-browser-candidate --source-revision $sourceRevision --factory-sha256 $factorySha256 --usb-recovery-sha256 $recoverySha256
```

The 4 MiB size in the Dongle-M catalogue describes the firmware layout. The bench unit needs a full 16 MiB ESP32 backup for recovery. Keep its original stock backup separately from any backup of an installed Gateway.

The browser checks the partition sector, both normal boot selection records, blank NVS and a USB recovery marker inside Safeboot. The marker alone cannot identify a particular recovery build. Check the recovery digest during packaging and test the exact factory image, even if its main application has already passed an app-only update.

Record the source revision and factory SHA-256 before starting the bench run. The shared installer requires these results for that exact package. A newer factory image starts with a fresh set of pending checks. [SONOFF firmware and recovery guide](https://dongle.sonoff.tech/guide/dongle-m/running-tasmota-firmware-on-dongle-m/)

| Manifest check | Bench evidence |
| --- | --- |
| `boardVerified` | Confirm the enclosure label identifies the EFR32MG24 Dongle-M, SKU `6920075743227`. Record its original ESP32 and radio versions and keep the same-unit stock backup outside the repository. |
| `browserUsb` | Install from desktop Chrome or Edge over USB, leave the extra whole-chip erase option unchecked and independently verify the written image and normal boot. The factory image replaces ESP32 settings. |
| `restoreVerified` | Verify the installed package can enter USB-only recovery and return to the gateway. Restore the saved stock ESP32 image, verify the full readback and confirm the vendor interface starts. |
| `poeBootVerified` | Unplug USB and cycle PoE. Confirm Ethernet returns and verify a cue while the gateway remains powered only by PoE. |
| `mg24Verified` | Record the physical coordinator’s radio firmware and EZSP version at startup. The ESP32 install leaves radio firmware on its vendor update path. |
| `zigbeeCuesVerified` | With the real paired remote, verify Learn selects the expected action without firing a cue. Save explicit assignments and confirm actual PixLite cue state after a PoE-only cold boot using the site's time server. |

## Browser installation after migration

| Hardware selection | Flash program and release checks |
| --- | --- |
| Portworld YC-SM43P/395HSD | The signed update checks the board, layout, current app and signer before staging the next app. The factory path checks the stock image and uses the kit’s localhost identity service. |
| Waveshare ESP32-S3-ETH and ESP32-S3-ETH-8DI-8RO | Reconcile the upstream ESP Web Tools candidate, then qualify both board-specific manifests and verify each preserves saved configuration. These boards share the ESP32-S3 chip but use different pin maps. Keep Arduino uploads available for both. |
| SONOFF Dongle-M with EFR32MG24 | The shared ESP Web Tools action installs the ESP32 factory image after its own hardware gates pass. The MG24 stays on its separate vendor firmware path. |

Host the qualified packages on the same HTTPS origin as the shared page. Each selected route checks its own package and offers its USB controls after qualification. Confirm the model and back up configuration when the page asks. [Web Serial permissions](https://developer.mozilla.org/en-US/docs/Web/HTTP/Reference/Headers/Permissions-Policy/serial)
