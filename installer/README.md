# Gateway USB installer

**[Install on a SONOFF Dongle-M](https://advatekcommunitylabs.github.io/PixLite-Control-Gateway/install/?board=sonoff-dongle-m-mg24#flash)** · [Configure an installed Dongle-M](https://advatekcommunitylabs.github.io/PixLite-Control-Gateway/install/setup.html) · [User guide](https://advatekcommunitylabs.github.io/PixLite-Control-Gateway/)

Use desktop Chrome or Edge. The browser saves your recovery copy and loads the firmware. Only the EFR32MG24 model is ready for browser installation.

<details>
<summary>Preview and release the installer</summary>

## Guide site preview

Run from the repository root with Node.js 24, pnpm and Python 3.11 or later.

```powershell
pnpm --dir targets/contact install --frozen-lockfile
node tools/build_gateway_site.mjs .build/gateway-site
python -m http.server 8768 --bind 127.0.0.1 --directory .build/gateway-site
```

Open `http://127.0.0.1:8768/`. For customer pages without bench notes or firmware, run `node tools/build_gateway_site.mjs .build/customer --customer` and serve that directory instead.

## Prepare a Dongle-M candidate

[Build recovery and the application](../targets/sonoff/README.md#build-locally) in a fresh checkout. Record the full Gateway commit as `$sourceRevision` and the SHA-256 values from the prepared Tasmota directory.

| Variable | File |
| --- | --- |
| `$factorySha256` | `.pio/build/tasmota32/firmware.factory.bin` |
| `$recoverySha256` | `build_output/firmware/tasmota32-safeboot.bin` |

```powershell
python tools/package_sonoff_installer.py .build/Tasmota .build/sonoff-browser-candidate --source-revision $sourceRevision --factory-sha256 $factorySha256 --usb-recovery-sha256 $recoverySha256
```

Packaging checks the embedded recovery bytes and starts all six checks as pending. Repeat them for each new factory image. The 4 MiB firmware layout still requires a [16 MiB same-unit stock backup](../docs/dongle-m.md#before-you-install).

| Manifest check | Evidence required on that image |
| --- | --- |
| `boardVerified` | Check the MG24 label and SKU 6920075743227. Record stock ESP32 and radio versions. Keep the backup private. |
| `browserUsb` | Install in desktop Chrome or Edge with whole-chip erase off. Independently verify the written image and normal boot. |
| `restoreVerified` | Enter USB recovery and return to Gateway. Restore stock, compare the full readback and open the vendor interface. |
| `poeBootVerified` | Remove USB and cycle PoE. Check Ethernet, site time and a cue on PoE alone. |
| `mg24Verified` | Record coordinator firmware and EZSP version at startup. Leave the radio unchanged. |
| `zigbeeCuesVerified` | Learn a physical press without triggering playback. Save the assignment and check PixLite status after a PoE-only cold start. |

### Prepare the Dongle-M source download

Set `$inputs` to the private staging directory and `$publicCA` to the public device root certificate used for the build. Use the exact prepared checkout.

```powershell
python tools/package_sonoff_source.py --tasmota .build/Tasmota --cjson .build/cJSON --ca $publicCA --source-revision $sourceRevision --factory-sha256 $factorySha256 --output "$inputs/sonoff-source.zip"
python tools/check_sonoff_source.py "$inputs/sonoff-source.zip" $sourceRevision $factorySha256
Get-FileHash "$inputs/sonoff-source.zip" -Algorithm SHA256
```

Rebuild from the extracted source and review [distribution terms](../THIRD_PARTY_NOTICES.md), dependencies, notices and artwork permissions. Recheck the ZIP digest after any archive change. Supply the matching source alongside the firmware.

## First Gateway release

For the Dongle-M alone, use schema 1 and explicit scope `sonoff-only`. The private input directory should contain only these files.

```text
sonoff-source.zip
sonoff-dongle-m-mg24/
  release.json
  firmware-factory.bin
```

After review, pin `packageVersion`, `sourceRevision` and the board's `catalogSha256` and `sourceSha256` in `installer/release.json`. Keep the previous pins until the replacement passes.

```powershell
node tools/build_gateway_site.mjs .build/release-site --release-dir "$inputs"
node --test tests/gateway-site.test.mjs
```

Serve the staged site locally and run `node installer/tests/shared-flash-browser.mjs <installer-url> --sonoff-only`. This inspects the files without flashing. Check the source download, installation and setup handoff separately. Panel and Waveshare flashing must stay unavailable in this scope.

Only reviewed output goes to the root of `gh-pages`. Building locally does not publish. Exclude credentials, backups, captures and private signing material.

### Combined Dongle-M and Touch Panel release

Keep new panel installations blocked until per-unit identity provisioning works in the hosted browser. A signed update covers existing supported panels only.

Require `npm --prefix targets/panel run release:check`, both controllers, signed app and fallback checks. Pin the factory receipt separately as `factorySha256`. Verify USB, stock backup and restore, unit identity, normal boot and fallback on the exact 395HSD package.

[Full panel packaging requirements and standalone preview](https://github.com/advatekcommunitylabs/PixLite-Control-Gateway/blob/5ea2b778fe9a9e6d2f495f56b9c706a3c87cce82/installer/README.md#combined-dongle-m-and-touch-panel-release)

To check USB parsing and profiles locally, run `node --test installer/tests/sonoff-usb.test.mjs`.

</details>
