# Build and verify the gateway

For board selection and installation, begin with [Get started](getting-started.md).

## Firmware modules and board variants

The build profile for each installer board ID lives in [core/boards.json](../core/boards.json). It names the target, the shared modules in build order and the installer route. [core/modules.json](../core/modules.json) lists each module’s files and prerequisites. List each prerequisite earlier in the board profile. Both SDK selectors validate that order before staging. `commands` encodes PixLite File, Live and Blank requests. `osc` validates packets before the target looks up a cue. `adar` handles packet framing and addressing fields. `pixlite` handles controller JSON, media names and colour values, using `commands`, the ADAR family identifier and cJSON supplied by the target SDK. `zigbee` converts supported Zigbee commands into the same learned event IDs regardless of the radio adapter.

| Image | Shared modules | Target code |
| --- | --- | --- |
| Waveshare ESP32-S3-ETH | `release`, `commands` | Contact Trigger with the compact board's W5500 and direct GPIO profile |
| Waveshare ESP32-S3-ETH-8DI-8RO | `release`, `commands` | Same Contact Trigger application with the industrial board's W5500 and isolated inputs |
| Portworld YC-SM43P/395HSD | `release`, `commands`, `cues`, `osc`, `osc-udp`, `adar`, `pixlite` | ESP-IDF panel application with Portworld display, touch, Ethernet and signed update support |
| SONOFF Dongle-M MG24 | `release`, `commands`, `cues`, `osc`, `osc-udp`, `adar`, `pixlite`, `zigbee` | Tasmota gateway with RMII Ethernet, MG24 Zigbee coordinator, USB setup and the gated Ethernet workspace |

The targets own sockets, network interface selection, authentication, persistence and physical inputs. Contact Trigger also keeps its existing discovery and response handling during migration. The shared codecs open no connections and use no board pin numbers. Panel and Dongle-M preparation copy the selected source into their SDKs so the generated projects can build independently of the checkout layout. The panel overlay also generates its ESP-IDF source list from the same files it stages.

### How the first two builds fit together

| Responsibility | Owner |
| --- | --- |
| Select the target and shared firmware modules | `core/boards.json`, `core/modules.json`, and the Node and Python board readers |
| Build a device image | `targets/panel` for ESP-IDF and the installed workspace, `targets/sonoff` for the Tasmota ESP32 image with the vendor MG24 radio |
| Style browser controls and light/dark themes | `installer/workspace.css` enters the panel Vite build and the installer directly. Native artwork reads its accent from this file. Device layouts remain local. |
| Configure a device | The panel has local touchscreen Admin settings and an authenticated Ethernet workspace. Dongle-M uses `installer/setup.mjs` with `sonoff-usb.mjs` for commissioning. Its gated port 80 workspace uses `targets/sonoff/web`. The USB and panel configuration pages share OSC settings and backup validators. |
| Save and dispatch cues | `core/pixlite_cues.h` and `core/pixlite_cue_store.h` define resolved actions, stable IDs and revision rules. `core/pixlite_cue_plan.h` validates distinct controller rows and dispatches playback before dependent intensity. The Dongle-M stores up to 32 cues with 16 independent controller rows each. `core/pixlite_cue_pages.h` packs rows. `targets/sonoff/src/pixlite_cue_bank.h` verifies the inactive file before committing its selector through `pixlite_record.h`. Panel groups retain their own profile and share the resolved action dispatcher. |
| Edit cues | `installer/cue-editor.mjs` supplies target, action, media and repeat controls to both web builds. The panel passes localised labels through Vite. `tools/prepare_sonoff.py` embeds the same source in the compressed Ethernet page. Keep target capability choices in each adapter. |
| Name a saved PixLite | The SONOFF Ethernet editor identifies the target by MAC and checks its previous name before writing. `targets/sonoff/src/pixlite_target_names.h` keeps the main name separate from the existing USB profile. Additional PixLites retain their USB name field. The host fixture exercises full storage, failed commit, truncation and mismatched readback. |
| Follow a running cue | `targets/sonoff/src/pixlite_cue_receipt.h` holds the latest run of each cue in RAM. The worker publishes completed rows under the profile lock. The `sonoff-receipt` host test covers supersession, late completions and linked intensity. |
| Build the Ethernet editor | `tools/prepare_sonoff.py` combines the editor with `installer/workspace.css` and `installer/progress.mjs`, then embeds the gzip page and its script hash. `pixlite_lan.cpp` owns HTTP access. The worker alone sends PixLite commands. |
| Prepare a private site or a checked two-board build | `tools/build_gateway_site.mjs` composes guides, setup and the chooser. `tools/gateway_release.mjs` consumes reviewed files only for a release build. The signed updater and ESP Web Tools keep separate verification and recovery rules. |

See [first Gateway release](../installer/README.md#first-gateway-release) for the package layout. Use the same settings terms and control states across devices. Keep radio commissioning off the panel and panel preview code out of USB setup.

### First-release setup requirements

Both factory-new devices require USB installation. The intended everyday route for both is an authenticated browser workspace over Ethernet. The Dongle-M prototype requires USB to commission its target, time, inputs and password. Test normal Ethernet operation and retain USB for recovery.

Keep touchscreen Admin settings available independently of browser reachability. An installer must be able to change the panel's IP address on screen, confirm or roll back the change, add a PixLite and configure a cue. Test that the Ethernet workspace then reads back those settings. Keep the local Admin code, web access code and operator screen lock separate. Each network trial must be confirmed through the interface that started it.

### Shared OSC and setup libraries

See the [Gateway implementation checkpoint](gateway-implementation.md) for the current build results, shared cue decisions, configuration format and remaining adapter work.

The `osc` module validates the packet and resolves a numbered binding. The common address is `/pixlite/cue/N`, starting at `1`. Touch Panel accepts up to 32 stored cue IDs and keeps `/screen/cue/N`. Dongle-M accepts 1 to 32 and reserves the first three where the corresponding USB actions are assigned. Its named aliases `single`, `double` and `long` only route to USB actions. The `osc-udp` adapter binds lwIP to the address supplied by each board, filters the configured sender and drops queued packets when the profile or link address changes. Each board chooses its network interface and controls dispatch. Firmware advertises `oscVersion: 1` to setup clients. Waveshare profiles currently expose contacts.

| Layer | Shared now | Target library or adapter |
| --- | --- | --- |
| Commands and input | C command encoders, OSC decoder and binding resolver, Zigbee event IDs where selected | ESP-IDF and Portworld/LVGL on Touch Panel. Arduino-ESP32 and W5500 on Waveshare. Tasmota, RMII Ethernet and MG24/EZSP on Dongle-M. |
| Setup | Browser installer, OSC address formatting and field validation, board IDs and credential-free backup header | Touch Panel and Contact Trigger ship Vite-built workspaces over HTTP. Dongle-M uses Web Serial for commissioning and an embedded page for cue editing. |
| Controller data | PixLite and ADAR codecs in the board profiles that select them | SDK-specific JSON, TLS, catalogue and discovery adapters. Contact Trigger retains its current Arduino stack during migration. |

Use Contact Trigger’s saved-controller and input overview as the shared interaction model. Present a named input, its address or event, its assigned cue and the target together. The common setup areas are PixLites, Inputs, Cues and Backup. Display only the inputs and actions reported by the connected board. Touch Panel’s authenticated Network workspace and Dongle-M’s USB setup share the OSC address format, default port and field validation. On the panel, the saved cue IDs keep their numbers when the sender or port changes. Users can preview a numbering change and explicitly save it.

The Dongle-M uses site Ethernet for DHCP, a commissioned NTP source and verified PixLite HTTPS. It checks target identity and validates file cues against the controller catalogue. It treats an uncertain cue outcome as final for that request.

For a new board, add its installer ID and module list to `core/boards.json`. Reuse the target adapter when the hardware interface matches. Keep pin maps and SDK build settings in the target's board profile. Add an adapter when the SDK or transport differs. Add the board to the installer with its gate pending, then verify its pin map, partition layout, update and recovery route, and compatibility with saved settings.

The Waveshare installer build checks that both generated sketches match their current source before compiling. The Touch Panel release check binds evidence to its board profile and the shared sources staged into ESP-IDF. A shared firmware source change requires fresh code evidence.

## Migration and qualification

- Contact Trigger was imported from [upstream 37b4289](https://github.com/advatekcommunitylabs/PixLite-Mk3-Contact-Trigger/tree/37b428909523bf1570f83423e1d005cb2b6b33bc) with the protected HTTP header registration from the local browser installer branch. Keep each Arduino project and its NVS schema during migration. Regenerate the sketches after changing firmware or the shared encoder.
- Touch Panel was imported from the private Touch Panel project at `e2c39d21231fd4de323a6ff3de00089c2e5bdefa` (PR #9). Complete the upstream review before adopting new heads. Keep the Portworld SDK, pinned ESP-IDF, profile schema, calibration and stock recovery route.
- Qualify each exact board and release using the [installer release checklist](../installer/README.md) and [Dongle-M acceptance checks](../targets/sonoff/README.md#acceptance-before-deployment). Dongle-M commissioning uses USB, with a temporary opt-in for Assistant IP writes. Network-hosted management still needs a device service and trusted HTTPS.
- Production Wi-Fi setup for the touchscreen and contact units, MQTT, Matter, Thread and serving NTP are open work. Wi-Fi needs explicit interface selection for discovery, control and management. MQTT needs a cue adapter with broker identity, topic permissions and retained-message rejection. Thread needs its own radio mode and qualification path.

## Dongle-M candidate check on 15 December 2026

The private `0.1.0-bench.1` candidate for SONOFF Dongle-M EFR32MG24 (SKU 6920075743227) was built from `704ecb6a4ce5a9f35300029845c8de6d051425ab`. Factory SHA-256 is `fb800280ddbf1131fa81cc97b7452581b164ef35330cd1461b53b0ff9b65e290`. PR source mirror `d159918c8fdafddea1566e4d6eca2ecded8077a1` has the same Git tree `fdeb7fef1ce34cf46c466b1a6d5d6fdc16370806`. A different binary needs its own evidence.

| Check | Observed result |
| --- | --- |
| Board and stock image | The operator confirmed the MG24 label and SKU. The verified same-unit stock ESP32 backup contains version `1.0.3` at the firmware version log call. This is an offline identification of the saved image. |
| Installation and recovery | Desktop Edge installed the candidate. The bench verified normal boot, USB recovery and return to Gateway. Two restores matched the full 16 MiB stock image. The operator saw the vendor password page after the second restore. |
| Installed application | Before the PoE test, the bootloader, partition table, recovery, normal selector and 1,223,408 application bytes matched the candidate. The MG24 reported firmware 7.4.5.0 and EZSP 13. |
| Physical Learn | Two E1743 records were present. One rocker produced separate On and Off events. The A4-S remained in Live during Learn. Temporary assignments were saved and read back over USB. |
| Cold start | Both cables were removed. With USB absent and the gateway offline, the A4-S was still in Live. PoE alone brought back the same Ethernet identity. The site NTP service replied after restart. |
| Playback | Direct A4-S Mk3 firmware 4.0.0 status reads confirmed On started looping `QA_A4S_Ember_Tail_32.scn` and Off returned to Live. LED output was not inspected. |
| Cleanup | USB confirmed site time ready and both assignments intact before clearing the temporary profile. Both pairings remained, the workspace was disabled, the Assistant IP change window was closed and the A4-S Operator setting was restored. |

This was a wired, single-controller test. It did not exercise the second rocker, E16-S, Wi-Fi, MQTT, Matter or bridging. Keep the installer catalogue pending until release review.

**Source rebuild hold.** The verified image used an existing USB recovery build from 13 December. The 15 December clean rebuild failed because the application translation unit included LittleFS in the safeboot environment. A hardware pass for the original bytes does not qualify a new combined image. Rebuild both targets from the corrected source, review their digests and repeat the six checks on the new package. Keep the original image and its evidence for comparison only.

## Open the management page inside Advatek Assistant 3

Assistant discovers the device through ADAR and opens the device-hosted management page. The installed Assistant 1.1.4 investigation verified the HTTPS endpoint on TCP 4443 and the use of `/ver` for tab information. The Advatek port guide also documents HTTPS and WSS on 4443. Validate the flow on the Assistant builds intended for release. [Assistant overview](https://advatek.atlassian.net/wiki/spaces/PM1/pages/2022539278/Advatek+Assistant+3+Overview) · [Network ports](https://advatek.atlassian.net/wiki/spaces/PM1/pages/2166587393/Network+Port+Usage) · [Panel discovery investigation](../targets/panel/docs/ADAR-RESPONDER.md)

1. **Provision one Labs device first.** Engineering needs to approve the Labs device identity and certificate profile for Assistant. Production PixLite manufacturing issues a unique certificate per device. Ask for an approved leaf and chain for the actual Labs unit, with a unique device key and the identity required by the intended Assistant trust policy. Keep the key in protected device provisioning and retain it across ordinary updates. Confirm renewal and recovery before distribution. [Manufacturing certificate process](https://advatek.atlassian.net/browse/AFIT-186) · [Assistant certificate policy](https://advatek.atlassian.net/browse/AA3-553)
2. **Start with the Touch Panel.** Serve the existing authenticated workspace through the ESP-IDF HTTPS server on 4443. Reuse the routes and assets. Bind write-origin checks to the actual listener scheme, wired address and port. The current handler recognises HTTP on port 80. Verify the minimal version and identity response Assistant uses for the tab against the approved Labs identity. Add the administrator-controlled Assistant web option, and advertise `hasWebIf` only when it is enabled and the provisioned HTTPS service is ready. Keep IP-change permission independent of opening a web tab. [ESP-IDF HTTPS server](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-reference/protocols/esp_https_server.html)
3. **Then support the Dongle-M.** Reuse the setup workflow and existing validation for targets, pairing and cue profiles. Its current page talks to the device through Web Serial. Embedded management needs an authenticated device-hosted service with the same certificate and discovery contract, plus a reconnect path for loss of network access. Measure available flash, heap and Zigbee responsiveness before committing to that build.

On the provisioned panel, verify **Open** in an unmodified Assistant, administrator sign-in, loading the saved profile, and saving one authorised change. Repeat after DHCP or an approved IP change and a reboot. Check that a missing, expired, untrusted or wrong-device certificate prevents trusted opening, and that disabling the Assistant web option removes the discovery capability. The current builds advertise no Assistant web interface. The Labs certificate issuance route remains unverified.

## Local checks

```powershell
cmake -S . -B .build/host
cmake --build .build/host --config Release
ctest --test-dir .build/host -C Release --output-on-failure
node --test tests/*.test.mjs installer/tests/sonoff-usb.test.mjs targets/contact/tests/browser-installer.test.mjs
```

Run inherited suites from their [Contact Trigger](../targets/contact/README.md) or [Touch Panel firmware](../targets/panel/firmware/yc-sm43p/README.md) directories. Builds and qualification run locally.

### Refresh a Dongle-M recovery backup on the bench

Allow about 30 minutes at 115200 baud. This read-only procedure restarts the ESP32 and interrupts automation. Use it on a known 16 MiB MG24 unit already running the Gateway layout, with stable power and a direct USB data cable. Keep the previous backup, its recorded SHA-256, the ESP32 base MAC from USB identification and the exact application already installed. The Ethernet MAC can differ. This is separate from a stock backup, a portable settings export and the browser installer.

Run `python tests/test_sonoff_backup.py` without hardware first. For the physical check use esptool 5.3.1, close serial terminals, and supply the following arguments from the repository root.

```text
python tools/read_sonoff_backup.py --port <port> --mac <base-mac> --baseline <previous.bin> --baseline-sha256 <recorded-sha256> --installed-app <running-app.bin> --out <new-private-file.bin>
```

The reader uses [Espressif's READ_FLASH protocol](https://docs.espressif.com/projects/esptool/en/latest/esp32/advanced-topics/serial-protocol.html#reading-flash) with one outstanding 512-byte frame. It checks each 64 KiB block, both whole-chip digests, the running application, boot selection, loader, partition table and USB recovery. It permits changed settings. A transport failure stops the run. Recheck USB and normal boot before starting over. Never assemble a backup from different boots.

Keep the new file and its printed SHA-256 outside the repo in restricted storage. The backup can contain credentials. Only accept it after file readback passes. Treat any leftover `.bin.partial` as sensitive and unusable. Choose a new output name for another attempt. On POSIX the output filesystem must support hard links. This check covers the ESP32 flash. It neither backs up the separate MG24 radio firmware nor demonstrates a restore.

### Check both cue editors in Edge on Windows

Build the Release host tests above. Use Node 22.12 or newer, Python on PATH and an installed copy of Edge. From the repository root, install the pinned panel dependencies once and then run the focused suite.

```powershell
npm --prefix targets/panel ci
npm --prefix targets/panel run test:gateway:edge
```

The suite builds the panel in a fresh directory and checks the embedded package. It exercises the overview, per-cue touch confirmation, group membership, OSC numbering, discovery and the Dongle-M editor. The panel intercepts requests. The Dongle-M fixture serves its generated page on loopback. No bench devices are needed.

Keep the sources and host test executable unchanged during the run. The printed `targets/panel/.local/gateway-edge-*` directory contains one log per fixture and a `result.json` with source hashes, exit codes and `hardwareTested: false`. This focused pass covers five programs. Run the full installed panel matrix separately.

For the Dongle-M editor alone, run this from the repository root.

```powershell
node tests/sonoff-ethernet-browser.mjs --edge-only
```

Omit `--edge-only` for Playwright Chromium, Firefox and WebKit with their browser binaries installed. Each engine tests 320, 768 and 1,440 pixel layouts. The fixture serves the generated SONOFF page on loopback and uses the host Digest verifier. It simulates the controllers, queue and storage. No gateway, saved browser session or bench password is needed.

The media check simulates a failed refresh, types a filename outside the catalogue and refreshes again. It checks which filename the picker shows before a save and verifies that another controller keeps its own file.

The automatic receipt check verifies keyboard focus, cancellation during an overlapping Run and rejection of late replies. The **Watch cues** fixture checks an unchanged read, a Zigbee cue with one finished row, a later OSC ticket, a late reply during editing, a reboot and a failed read. At 320 pixels it also checks the 32-cue limit, loss of tab visibility and two minutes of simulated browser time. These checks do not measure radio reception, UDP delivery or ESP32 response time.

The final fixture loads reviewed transfer rows into a simulated device and saves them through the packed editor. It never imports data into a real unit. To test both directions of the version 2 library conversion separately, run `node --test tests/config-transfer.test.mjs tests/sonoff-library.test.mjs`.

For the panel, run `npm run test:installed` in `targets/panel`. Keep the source unchanged during the run. See [implementation evidence](gateway-implementation.md) for the distinction between browser fixtures and device checks.

To check **Last action** on a group in the installed panel preview, run these commands from `targets/panel` in PowerShell. The discovery fixture intercepts network requests. The test uses bundled Chromium by default and accepts `msedge`, `firefox` or `webkit` for a specific engine.

```powershell
./node_modules/.bin/vite.cmd build --mode panel
node --experimental-strip-types tools/package-web-assets.mts --panel
$previousEngine = $env:ADVATEK_DISCOVERY_ENGINE
try {
    $env:ADVATEK_DISCOVERY_ENGINE = 'msedge'
    node --experimental-strip-types tests/check-installed-discovery.mts
} finally {
    $env:ADVATEK_DISCOVERY_ENGINE = $previousEngine
}
```

### Firmware variant build check

- Both Waveshare sketches built with Arduino-ESP32 3.3.10. The linked executables each contained their selected board profile, and all four flash part hashes matched the recorded build. Defining both profiles failed during preprocessing.
- The 395HSD panel built from a freshly prepared Portworld SDK checkout with ESP-IDF 5.5.1. The preparation step included the OSC adapter and its shared parser. The unsigned 2,293,760-byte application fit the 5 MiB slot. The installed web bundle passed its 128 KiB budget at 130,842 bytes.
- The Dongle-M built with the pinned Tasmota SDK. Its 1,145,552-byte application matched bench.14 in size. The local bench.15 package passed the factory layout and recovery image checks with all six hardware qualifications pending.

These checks did not flash any boards. Qualify each exact package on its hardware before publication.

The initial panel browser run stopped after two Firefox timeouts and a disk space warning. On 14 December 2026, all 26 installed fixture programs passed with the expanded group editor. The source digest matched before and after the run. The fixtures use a simulated backend.

## December bench checks

The Touch Panel recovery step was exercised on a YC-SM43P 395HSD running release 103. The touchscreen cues and wheel were checked by the operator on signed 110. Edge then verified the signed 110-to-111 update, and USB readback confirmed 111 active with 110 as fallback. Native touch on 111 and the exact upstream PR builds still need their own checks.

Dongle-M bench.5 and bench.8 installed in Edge over the real USB adapter. Independent loader readback verified each image. Bench.10 passed the PoE-only cold boot and both short IKEA rocker cues. It still needs its own browser factory install and the physical Learn and hold checks. See the [Dongle-M acceptance checks](../targets/sonoff/README.md#acceptance-before-deployment).

The upstream snapshots retain their notices. The common code is MIT licensed. Combined Tasmota firmware is subject to the upstream GPL-3.0 terms.

### Connected bench results

- The Dongle-M Assistant candidate, application SHA-256 `4c4ef643e1627074bae007795285d33f77e5e8c41057b7c90eafa3514c032dac`, played a saved A4-S scene on IKEA E1743 On and sent Blank on Off. Independent PixLite status confirmed both actions. The gateway found both physical PixLites over Ethernet and read the authenticated A4-S media catalogue. The temporary Operator setting and gateway cue profile were restored after the test. The USB recovery boot and return to the same gateway application also passed.
- Assistant 1.1.4 applied a static IP to this candidate and rediscovered the same MAC. The address survived a restart, and IP changes were locked again after the successful change and after restart. Discovery shared tags only when enabled in USB setup. Displaying and grouping tags in a newer Assistant build still needs verification.
- Signed Touch Panel 111 retained its profile and recovery slot. On that release, OSC cues 1 and 2 played the expected scene on each PixLite. The panel’s Colour API produced verified 8-bit and 16-bit readback on both devices. Native taps and wheel gestures on 111 still need an operator check.
- A physical rollback booted the retained signed 110 slot and then returned to signed 111 with the original boot records verified over USB. Both boots retained the saved profile and services. All 100 independent LAN samples found both PixLites in Live during recovery.
- Signed Touch Panel 112 terminates the OSC settings request before JSON parsing. Release 111 intermittently returned HTTP 422 for valid settings. On 112, the workspace saved a cue reorder at 390 px, and the existing OSC numbers still reached their original scenes. Explicit remapping exchanged the assignments and both PixLites confirmed playback. The original profile and OSC settings were restored, with both PixLites in Live. USB matched exact 112 in the active slot and exact 111 in recovery.
- The connected panel booted retained signed 111, then returned to signed 112 after the original OTA records were restored and verified over USB. Both boots retained the profile, OSC mappings and service settings. Both PixLites reported Live at the recovery checkpoints. The continuous monitoring check stopped with a sampling error.
- Read-only USB captures from the physical 112 panel exercised both installer preflights. The signed 111-to-112 updater refused the already-confirmed 112 app. The stock installer refused the installed flash digest before generating an identity or offering a write. The panel returned to confirmed 112 with its settings intact.
- A second recovery run booted the retained signed 111 on the physical panel. With its checked USB layout, boot records and full 111 app, the shared bench package’s signed updater preflight accepted 111 and selected the inactive slot for 112. The original boot records were restored byte-for-byte and 112 confirmed with the same profile and settings. Both PixLites reported Live in 200 independent samples. The preflight ran against recorded USB reads. The native browser write still needs an attended test.
- Signed 112 confirmed both 8-bit and 16-bit Colour commands on both controllers, with independent readback and return to Live. Its temporary Wi-Fi station received a site address and served the panel web page while Ethernet stayed available. The Wi-Fi station was stopped after the test.
- On the physical touchscreen running signed 112, the operator tapped each saved cue and both PixLites confirmed their exact looping scenes. On the E16-S Colour page, the first drag changed the colour, the refresh tap held it steady, and a second drag changed it again. The A4-S held its own scene during the Colour check. Both controllers were returned to Live.
- The operator used Edge and the private shared installer to update the physical 395HSD panel from signed 111 to signed 112. Edge verified the app write and trial boot selector. Independent USB readback matched the complete 112 and 111 app digests and confirmed both boot records, with 112 selected and 111 retained. With Ethernet unplugged, authenticated readback over the verified temporary bench Wi-Fi station matched the saved profile, OSC mappings and service settings. Both PixLites were in Live. The temporary station was stopped after the check.
- The authenticated workspace scan on 111 ran the panel’s wired discovery worker. It found both bench PixLites by address and MAC. Controller verification returned complete scene catalogues with the expected scenes visible, and the saved profile and Live states were preserved. The panel returned HTTP 401 for a profile read without an administrator credential and HTTP 403 for discovery from a different browser origin.
- Signed Touch Panel 111 also associated with the site Wi-Fi, received a DHCP address and served the setup page on its wireless interface. This used the temporary bench station. The station was stopped after the test.
- The Dongle-M setup candidate, application SHA-256 `6f0f8fd60b6ef6c0fa5f0b7ae125ea1de263a0dd34d407d7d1d9806297935c1d`, retained a profile written by the previous build. USB readback omitted the Operator credential. The gateway reused it for media on the saved endpoint, refused reuse at a different address or MAC, and retained the paired remote and site settings when clearing cues and rebooting.
- On the same candidate, the A4-S confirmed OSC File, Blank and Live actions. The gateway blocked playback when it lacked site time, when the sender IPv4 address did not match, and after the cue profile was removed. USB fallback and return to the exact bench.10 app passed with a 60-second coordinator observation. Both controllers finished in Live and the A4-S Operator setting was restored.
- Bench.10 restarted with a saved cue profile while the configured site time server was unavailable. Ethernet and Zigbee started, and an OSC cue left both PixLites in Live. After the server became reachable, the gateway synced automatically in 29.4 seconds. The earlier cue stayed inactive. Fresh OSC inputs started the looping A4-S scene and returned it to Live. The temporary profile, Operator setting and time listener were removed, and the wired address, paired remote and Assistant lock matched their original state. This was a software restart with USB and Ethernet connected.
- The bench.10 Dongle-M booted the vendor firmware from its own 16 MiB ESP32 backup. Independent 1 MiB readbacks matched the entire stock image. A separate HTTP check loaded the vendor web interface at the stock Ethernet MAC after the scripted web check timed out. All 16 blocks also matched the saved bench.10 snapshot after restoration. The gateway returned at its prior address with the paired IKEA remote, site time server and Assistant IP writes locked.
- The bench.10 factory image also booted on the physical Dongle-M in the flash layout produced by applying that image to its verified stock backup. The USB loader verified all 16 MiB before startup. Ethernet came up, the MG24 reported firmware 7.4.5.0 on EZSP 13, the cue profile was empty and Assistant IP writes were locked. All 16 MiB matched the pre-test snapshot after restoration. The original address, saved pairing and site time server were read back, and both PixLites were in Live. The same image still needs its attended desktop browser flash.
- Bench.10 refused a certificate MAC mismatch, a wrong Operator credential and an unknown scene with site time available. Both PixLites stayed in Live. The temporary A4-S Operator setting and cue profile were cleared after the check.
- After a normal bench.10 restart, the physical MG24 reported firmware 7.4.5.0 and negotiated EZSP protocol 13. Ethernet and the coordinator started, and the saved time server, paired IKEA remote and Assistant IP write lock were preserved.
- The same Dongle-M answered multicast and broadcast discovery at its wired MAC. It reported IP writes locked, no API, and no embedded web interface. ADAR reported the numeric runtime version `16.0.0.7`. Use the factory SHA-256 to identify bench.10. The tested Telnet, HTTP, HTTPS and Assistant web ports accepted no TCP connection from the bench PC.
- Assistant 3 version 1.1.4 refused IP changes while bench.10 was locked. With the USB opt-in it applied DHCP and rediscovered the same MAC at the site lease. A second opt-in restored the original static address in Assistant. The lock closed after both changes. Independent USB checks after restart matched the original network settings, paired remote and time server. Both PixLites were in Live.
- On bench.10, Learn cancelled to idle and an unused Learn window expired after 15.2 seconds with the temporary cue assignments intact. Both PixLites stayed in Live during the window, and the A4-S confirmed the configured cue via OSC before and after Learn. The coordinator also closed its normal pairing window after 60.1 seconds and kept the same paired device list. Capturing physical On and Off presses in Learn remains an operator check.
- The physical bench.10 Dongle-M lost network connectivity with USB and Ethernet unplugged. On reconnecting a powered PoE port, the same wired identity returned, the gateway made a fresh site NTP exchange, and Windows confirmed the USB bridge was absent. With USB still disconnected, the paired IKEA E1743 short On press played looping `QA_A4S_Ember_Tail_32.scn` on the A4-S, and short Off sent Blank. Both states were read independently from the PixLite. The first attempt used a non-PoE port and did not power the unit.
- With the physical Dongle-M powered and the host serial session closed without cancellation, Learn remained active on an early reconnect and expired on its normal timer while the port was closed. Both PixLites reported Live across 36 independent samples. The saved profile remained unchanged, and a fresh OSC input played the assigned A4-S scene after expiry. This simulated loss of the host session by closing the serial handle with the cable attached.
- Bench.10 exposed a saved typed tag in ADAR only while tag sharing was enabled over USB. Disabling sharing hid the tag while preserving the saved entry. Assistant IP writes stayed locked throughout, and the temporary tag was removed after the test.
- The Dongle-M setup page listed both physical PixLites and the paired IKEA E1743. Changing controller cleared the previous draft password and scene. The page loaded the A4-S scene catalogue, saved a cue, reloaded it after USB reconnect, reused the stored Operator credential for that controller and removed the profile. This check ran Chromium with a local serial test transport connected to the physical Dongle-M. The native USB picker still needs an attended check. Both PixLites finished in Live and the temporary Operator setting was restored.

### Dongle-M bench.11 action mapping

- An app-only USB update matched the bench.11 package by independent readback. It kept the existing boot layout, Zigbee pairing, wired address, site time server and Assistant IP lock. The new firmware read back a basic cue profile saved by bench.10. A separate advanced profile round-tripped, rejected a legacy overwrite and refused an out-of-range intensity of 101%.
- With OSC as the input, the A4-S reported a 1.5-second fade to 20%, including an intermediate level. The combined action returned it from Blank to Live and set intensity to 65%. A separate action released programmed intensity priority. After a confirmed software restart and fresh site time sync, the advanced profile and pairing were still present and a new OSC fade ran. Both PixLites finished at their original mode and intensity. The temporary Operator setting, cue profile and time service were removed.
- At 390 px, Chromium displayed both discovered PixLites and automatically selected the single paired IKEA remote. Through the local serial test transport connected to COM4, the page saved a scene, a combined Live and 65% action, a double-tap fade to 20% over 1.5 seconds and a double-tap release. After disconnecting and reconnecting, the fields matched the saved values. The page reused the saved Operator credential for media browsing and successfully removed the profile.

Keep the shared installer gates pending until each package’s physical checks are recorded. Bench.11 still needs an attended desktop browser factory flash and recovery, physical IKEA rocker checks, and a PoE-only cold boot.

### Dongle-M bench.12 device setup

- An app-only USB update matched the bench.12 application by independent readback. The device loaded a bench.11 profile with a playback fade and retained its paired IKEA remote, wired address and site settings.
- The physical unit saved a 1,403-byte test profile with four named device records and eight state assignments. A long uninterrupted USB write was rejected. The setup transport now sends large profiles as one command in paced chunks, and the paced write and readback passed. After a software restart the profile, pairing and Assistant write lock matched. The test profile was removed, and both PixLites reported Live.
- The device armed and cancelled event Learn over USB. The browser workflow passed at 320, 390 and 1280 px with simulated events from two devices using the same command. Actual capture and routing of each remote state, PoE-only operation, and the browser factory flash remain pending for this package.

## Compiled footprint

The size of an application image measures what goes in its application slot. A factory package also includes the bootloader, partition metadata and recovery image. The Dongle-M USB setup page is served by the browser installer site and takes no space in the gateway application.

| Build output | Previous size | Current size |
| --- | ---: | ---: |
| Dongle-M ESP32 application | 1,478,880 bytes | 1,144,832 bytes |
| Touch Panel embedded web assets, including manifest | 131,005 bytes | 130,843 bytes |

The smaller Dongle-M build excludes upstream drivers for hardware outside the target. Ethernet, NTP, HTTPS, the Zigbee coordinator and its filesystem support are included. The application takes 38.8% of its 2,949,120-byte slot. The USB recovery image is 213,472 bytes.

The Touch Panel package passes its 131,072-byte embedded web budget with 229 bytes available. The compact and industrial Waveshare app snapshots are 1,264,288 bytes and 1,264,624 bytes respectively. Their Contact Trigger web UI is a 13,307-byte gzip asset.

The smaller Dongle-M application ran on the physical bench as bench.13 after USB readback. It loaded a named bench.12 profile and kept the paired E1743. The A4-S confirmed an OSC fade to 20%, the combined Live and 65% action, and release of the intensity override. After fresh Ethernet and Zigbee startup, a saved OSC action ran again. Both PixLites returned to their original mode and intensity and the temporary bench profile was cleared.

### Dongle-M IP assignment from network tools

On bench.13, an IP write to a locked gateway got no answer. An authorised DHCP write sent to the subnet broadcast address applied but lost its acknowledgement when Ethernet cleared the static address.

The physical bench.14 Dongle-M returned ADAR result 2 for locked requests over multicast, limited broadcast, subnet broadcast and unicast. After the USB opt-in, a separate client confirmed result 0 for saved DHCP and the return to static over all three ADAR multicast and broadcast paths. It rediscovered the same MAC at its DHCP lease and again at its original static address. An exact retry on the original socket recovered the acknowledgement after the permission had closed. An invalid request returned result 1 and a request targeting another MAC was ignored. The original pairing and wired settings were verified over USB.

To retest in a third-party tool, tick **Allow IP changes from network tools** in USB setup and refresh the tool's device list. Assign DHCP to the gateway on a network with a DHCP server, check the result and rediscover the gateway by MAC. Repeat the opt-in before restoring the static address. The Windows tool that reported the disposed cancellation token still needs this end-to-end check. The current Dongle-M SDK lacks AutoIP fallback, and the gateway accepts saved IP changes only.

### Bench.15 and Touch Panel 112 follow-up

- The physical Dongle-M booted the bench.15 application with SHA-256 `46c0bf9fa760c47357670d7c3ce731c8fa575e6c07d7307b20ca2b652448a564`. USB verified the full application write and the original board layout. The earlier bench.14 application sectors were verified as rollback data before the write. The upgrade retained the named test profile, paired IKEA E1743, wired settings and Assistant IP write lock. The test profile was cleared after readback.
- Bench.15 repeated the saved DHCP and static address round trips over ADAR multicast, limited broadcast and subnet broadcast. It returned locked and invalid results and the cached success to exact retries. The unit returned to its original static address with the USB opt-in locked.
- USB saved and read back four device records and eight learned-state assignments in a 1,403-byte test profile. Learn armed and cancelled. The saved profile and the one physically paired remote survived a restart. With OSC on the bench network, the A4-S independently confirmed a timed fade to 20%, combined Live and 65% output, and release of the intensity override. A fresh input worked after restart. The test profile and time listener were removed, the temporary Operator setting was restored, and both PixLites returned to their original mode and intensity.
- The bench.15 boot selector was restored and verified after the unit started USB-only recovery. The initial observer expired before it saw the pairing-closure response. Separate checks verified return to normal operation and confirmed MG24 firmware 7.4.5.0 negotiating EZSP 13, the saved pairing and site settings, and both PixLites in Live.
- Touch Panel USB matched signed 112 in the selected slot, signed 111 in recovery, and both confirmed boot records. The panel did not respond at its last wired address or appear in the bench ADAR scan during this session. The wired workspace and native discovery checks still need an Ethernet connection.
- A subsequent 28-second USB console capture saw the CH390 Ethernet driver initialise, the web service start and the panel UI become ready. It showed no Ethernet link-up or IP address event. Both PixLites answered independently and stayed in Live while the reported Colour wheel problem was checked.
- A USB stock recovery round trip verified the complete 16 MiB bench.15 rollback snapshot before writing. All 16 one-mebibyte readbacks matched the same-unit vendor backup, and the vendor web interface returned HTTP 200 at the recorded stock Ethernet MAC. All 16 blocks also matched the restored bench.15 snapshot. The gateway returned with its original static address, E1743 pairing, NTP server and write lock. Both PixLites remained in Live.

The bench.15 factory package still needs an attended browser install, physical Learn and cue tests, and a PoE-only cold start. The installer release gates remain pending.

Chromium checked the exact 2,063,056-byte bench.15 factory image from the downloaded private 114 kit and handed it to ESP Web Tools at offset 0. Its embedded app matches the physically read-back bench.15 application digest, and its factory NVS range is erased. The browser kept the connection button hidden until the board and backup confirmation was checked. Its manifest requested an erase prompt. Cancelling the simulated chooser opened no USB port. A one-byte change in the factory image blocked confirmation and produced no install button. All six Dongle-M qualification flags were still pending.

The draft PR links a private shared installer containing the signed 112-to-113 Touch Panel updater and bench.15 Dongle-M factory image. The extracted localhost browser checks confirmed both exact bench routes, the USB and backup checks, and the pending Waveshare routes. The uploaded archive was downloaded and matched SHA-256 `466fd8ebf6627eaaccf64260582f598f5ca0e99de629757cc1625964cffdc943`. This check used the installer pages without connecting USB. Signed 113 remains a panel candidate awaiting hardware checks.

### Touch Panel Colour recovery

- The native touch fixture verifies recovery after an Ethernet reconnect and a failed layout read. Holding a finger on the wheel while the read finishes sends no output. A fresh drag sends colour once the selected layout is verified. The full native touch host suite passed.
- The local ESP32-S3 build with release number 114 passed the partition size check. The unsigned app is 2,293,760 bytes, SHA-256 `e980097486028742b65895f2e8ffd82410b8f1f3ee90fd998f52238358407714`. The build used thin LVGL and app archives and omitted link debug data and the map to fit on the bench PC. The image checksum and validation hash passed. The signer verified the retained signed 112 app, then signed and verified 114 for the same chip revision, profile schema and storage contract. The signed 114 app is 2,297,856 bytes, SHA-256 `6ee42b47029b89b85f3df342091190e84da8bdf2101b56a1dea8fd272c375857`.
- The local private shared installer for 114 and bench.15 has SHA-256 `0b17fea1bcbf7ac7090535c281a1ecd38c6b6001fe4cab25c4d37bbf190ea72d`. Only the Touch Panel app, its manifest and the corresponding instructions changed from the 113 kit. Chromium displayed the signed 112-to-114 route at four viewport widths, with installation locked until the USB checks. The Dongle-M bench.15 route still opened and both Waveshare routes remained gated. These browser checks used no USB device.
- An offline replay used the recorded ESP32-S3 bootloader, partition table, OTA records and slot headers from the physical panel, with the matching signed 111 and 112 app files. It accepted exact 112 and staged the packaged 114 image in the inactive slot, verified its readback and selected it for trial boot in memory. Both the confirmed 112 app and its boot record stayed byte-for-byte intact in the successful run and in interruptions injected at each write. A simulated partial app write left 112 eligible for preflight. Partial OTA records made preflight require recovery. The replay did not open USB or boot either app.
- At the next bench session, confirm Ethernet and the running release. After installing the signed candidate, test an E16-S drag and verify controller readback while the A4-S stays unchanged. Repeat with both layouts verified under **All Controllers**. After Ethernet reconnects, a tap should only refresh the layout. The following drag should confirm colour. Finish by returning both PixLites to Live and verifying their state.

#### Physical 114 update and All Controllers test

- USB initially verified signed 112 active, signed 111 in recovery and a private configuration backup. A separate Edge tab still served the 111-to-112 updater. The panel remained on confirmed 112 after that browser check. The updater source now keeps the signed release path visible and corrects the encoding in its progress and wrong-release messages.
- The physical panel accepted exact signed 114 over its wired updater and selected a trial boot. Before rebooting, independent USB reads matched signed 114 in the target slot and exact 112 in the retained slot. After reboot, the wired API reported confirmed 114 with recovery ready. The saved profile, OSC assignments and network services matched the pre-update snapshot.
- The operator exercised the physical Colour wheel with **All Controllers** selected. The A4-S and E16-S both changed from Live to Colour playback and independently confirmed matching 8-bit values after two drags. The operator clarified that both drags used All Controllers. The E16-S-only, reconnect and stale-readback checks on 114 remain open, as does the attended browser USB write.
- The native LVGL host test now selects the second saved controller from All Controllers and checks the exact destination MAC and IP for every Colour write. It also verifies the same destination after readback expiry, an Ethernet reconnect and a failed refresh. The full native host suite passed. Its controller transport is simulated.
- The PixLites went offline before the return to Live could be verified. Their last observed state was Colour playback. Check and restore Live at the next authorised bench session.

#### Shared installer interface preview

The local interface preview includes the updated chooser, Touch Panel updater styling and mobile Dongle-M setup navigation. It retains the signed 114 app, upgrade policy and updater JavaScript from the private v2 kit, as well as the exact bench.15 factory image and manifest. The preview ZIP has SHA-256 `cf520e810281d656b5f97fb3f9a810abd74c951c1dd2b79d8334b1119eb5cd79`.

Chromium opened the extracted preview at four screen widths. It showed the signed 112 to 114 upgrade path and kept both Waveshare browser routes gated. The Dongle-M browser fixture handed the matching bench.15 image to a simulated USB picker. A modified image exposed no picker. The signed panel replay used the saved bench layout in memory, verified candidate readback, and retained signed 112 during simulated interruptions. These checks used no physical USB, controller or radio. The attended checks above and the bench.15 Learn and PoE checks remain pending.

#### Learn while other inputs stay active

The Dongle-M previously muted other Zigbee devices while Learn was armed. The updated code applies the Learn window only to the selected sender. Existing rocker taps for a different sender stay queued, and retry detection keeps that sender's own history. A host regression reproduced the rejected press before the fix. The corrected suite passed, including the other sender's fresh press and duplicate handling. The 67 installer and USB tests also passed.

On the reconnected bench, USB readback matched signed Touch Panel 114, retained signed 112 and both confirmed boot records. Wired readback after the reset matched the saved profile, OSC mappings and services. Dongle-M USB readback matched the installed bench.15 application, partition map and USB recovery. The radio listed one paired IKEA TRÅDFRI on/off switch. The Dongle-M reported its site clock ready after the temporary bench time server answered at the saved address. Neither expected PixLite responded at its recorded IPv4 address or to a discovery request for its MAC from the bench adapter. Physical Learn with two mapped senders, controller output, and return to Live still need bench verification.

The new Dongle-M app built at 1,145,568 bytes, 16 bytes larger than bench.15. Its SHA-256 is `6d563a3e51c7f1b99779e65e5140666855a45781a9b2a870e4e8a150d1e8717a`. The factory image matched bench.15 before the app offset, including the partition map and recovery image. The bench update backed up every affected sector, wrote the app only, and verified the complete written range and recovery readback. After reboot, the original IKEA pairing, site clock and empty cue profile matched. The Dongle-M answered discovery on the original Ethernet address. The rollback app stays in the private bench backup. The attended browser flash, two-sender physical Learn and PoE-only cue tests remain open.

The installed app armed Learn for the paired IKEA E1743, cancelled back to idle and expired after 15.1 seconds on a second run. The profile stayed unconfigured. The shared setup page, running in Chromium with a read-only test transport to physical COM4, showed USB connection, listed the E1743 and offered **Learn state** even with no reachable PixLites. The page disconnected cleanly. These checks cover the Learn window and setup display. Capturing and dispatching real presses still needs the two-remote cue test.

The setup page previously showed a blank connection status while it waited for the browser's USB picker. It now asks the user to choose the Dongle-M. Edge showed the instruction with its native Web Serial API. A browser fixture verified that cancelling reports the outcome and makes Connect USB available again. The headless check did not complete the physical USB chooser. The attended desktop flash remains open.

#### Two physical IKEA switches

The Dongle-M reported two paired E1743s with distinct IEEE addresses. Learn captured On and Off on endpoint 1 for each address while the cue profile was empty. Both PixLites stayed in Live during capture.

With four temporary mappings, the original switch started `QA_A4S_Ember_Tail_32.scn` and returned the A4-S to Live while Learn was armed for the replacement switch. The replacement switched the A4-S to Blank and started `Amber-Arch-Wash.scn` from Blank. Both the gateway and independent controller readback confirmed all four mapped actions. The E16-S stayed in Live. The replacement Off check passed after the gateway re-synced with its saved site time server. The first repeat was run without a live time service and expired before that Off result was confirmed.

After the two-switch test, the gateway profile was empty, A4-S Operator authentication was back at its pre-test setting and both PixLites independently reported Live. This test used the already installed Learn-scope application over Ethernet with USB connected.

The cold-start follow-up verified the saved original-switch On assignment over USB before disconnecting both power paths. The identified Dongle-M went offline. It returned at the same Ethernet MAC with only powered Ethernet attached, and the saved site time address received a fresh NTP request. With USB still absent, a short On press started `QA_A4S_Ember_Tail_32.scn` looping on the A4-S. The E16-S stayed in Live. This is PoE and Zigbee evidence for the installed application. The exact factory package still needs its attended browser installation and readback before the installer gate can open.

Post-test USB digests matched the Learn-scope application `6d563a3e51c7f1b99779e65e5140666855a45781a9b2a870e4e8a150d1e8717a`, bootloader, partition layout and recovery slot from factory package `9b885dda948207d9a43c891b4fb4e32b10aaa1c2c1a207eb7a29dd3327e01545`. Normal boot retained both pairings, the saved site time address and the Assistant IP write lock. The temporary profile and time listener were removed. Both controllers returned to Live with their original Operator authentication settings.

#### Bench.16 browser and Touch Panel preflight

The private loopback installer handed the recorded 2,063,072-byte factory image to ESP Web Tools at offset 0. Its optional whole-chip erase prompt remained available. The page required the board and backup acknowledgement, rejected a one-byte modification and left the shared release checks pending. A 16 MiB backup of the attached Dongle-M matched the device's full-flash digest before browser installation. The backup includes the saved ESP32 settings and both Zigbee device records.

The operator ran bench.16 from Edge over COM4 and reported completion. Independent USB readback matched the factory bootloader, partition table, boot selection, recovery and application regions. The saved ESP32 settings and Zigbee device filesystem were restored and verified. After a separate USB recovery boot, the restored normal boot selector led to the same Ethernet address and MAC. The site clock synced, both IKEA pairings reappeared, the cue profile was empty and Assistant IP writes stayed locked.

The bench.16 stock round trip verified the full 16 MiB vendor ESP32 image and the SONOFF web interface. For recovery after the virtual-light test, the MG24 booted vendor EZSP 7.4.5 and its restored network matched the same coordinator identity and both saved device records. The restored ESP32 snapshot matched the full USB readback. The gateway returned with both E1743 pairings, the original network and time server settings, and Assistant IP writes locked. Both PixLites reported Live. The shared installer retains its release gates. [Zigbee virtual-light bench notes](../targets/sonoff/experiments/virtual-light/README.md)

The Touch Panel's USB digests confirmed signed 114 in the active slot, signed 112 in the fallback slot and the expected layout and boot records. After Ethernet was connected, the wired API reported release 114 ready with recovery available. The saved profile, OSC mappings and network services matched the baseline. With only the E16-S selected, the operator dragged the native Colour wheel. The E16-S reported Colour playback while the A4-S stayed in Live throughout the observation. Both PixLites independently reported Live after the test.

## Shared Gateway firmware version

Set the Gateway version and candidate suffix in [the shared release header](../core/gateway_release.h). Every board profile includes that header. The Touch Panel and Dongle-M advertise the same numeric `fwVer` in ADAR. Gateway-built Waveshare Contact Trigger images show that number in their device interface and diagnostics. Their current ADAR implementation discovers downstream PixLites.

The shared installer can show the candidate suffix, such as `0.1.0-bench.1`. Each board retains its own image, source and package digests, upgrade rules and physical qualification record. On the Touch Panel, the signed OTA sequence still selects allowed upgrades and recovery. On Dongle-M, Tasmota and the MG24 radio report their own versions for diagnostics. Previously built images retain the versions compiled into them.

The running bench Dongle-M reported `16.0.0.7` on multicast, subnet broadcast and limited broadcast ADAR discovery. The local `0.1.0` build passed PlatformIO, and both Waveshare apps compiled with Arduino-ESP32 3.3.10. The ESP32-S3 compiler built the Touch Panel ADAR responder with the same version. The new version still needs discovery readback after a hardware update.

The local Dongle-M `0.1.0-bench.1` package is 2,063,040 bytes with factory SHA-256 `4025957d33b828eb6867cea37b11dbf326a4a8f1ca307c70dda5616f64d63916`. Its bytes before the application slot match bench.16, including the USB recovery image and flash layout. The installer accepted the exact candidate bytes for inspection, rejected a one-byte modification and blocked installation because the hardware checks are pending. The bench unit still runs bench.16, which has a separate recovery record.

Browser fixtures checked backup export and restore for the Touch Panel, both Waveshare profiles and the Dongle-M. The installed Dongle-M also supplied the saved settings used by the new export. The shared installer fixture exercised **Done** after ESP Web Tools completion, the device-specific next step and the collapsed troubleshooting controls.

### Exact firmware evidence for the installer

The shared installer gates use the package digest and current source evidence. The December bench results apply to the images below.

| Image | Physical evidence | Open checks |
| --- | --- | --- |
| Touch Panel 395HSD, signed 114, SHA-256 `6ee42b47029b89b85f3df342091190e84da8bdf2101b56a1dea8fd272c375857` | USB readback matched active 114, retained 112 and the boot layout. With only the E16-S selected on the native Colour screen, the E16-S changed while the A4-S stayed in Live. Both were back in Live afterward. | Qualify the current shared-source build against the panel release record. Cover the attended installer and recovery path, installed setup and ADAR, and physical playback on both PixLites on the exact candidate. |
| Dongle-M MG24, bench.16, factory SHA-256 `9b885dda948207d9a43c891b4fb4e32b10aaa1c2c1a207eb7a29dd3327e01545` | Edge factory install, independent USB readback, USB recovery, full same-unit stock and gateway restore, two E1743 Learn and cue paths, and a saved cue after PoE-only cold boot. After restore, COM4 reported both pairings, the original empty cue profile, the saved IP and time server, and Assistant writes locked. | Record approved evidence against the installer package before changing any release gate. |
| Dongle-M MG24, `0.1.0-bench.1`, factory SHA-256 `4025957d33b828eb6867cea37b11dbf326a4a8f1ca307c70dda5616f64d63916` | Local package verification. | Run the exact candidate through the attended browser install, independent USB readback, recovery, PoE and real Zigbee cue checks. |

The 12 December readback found both PixLites in Live. Both USB adapters were present and the Dongle-M responded on Ethernet. The Touch Panel's recorded Ethernet address timed out. The current panel source passed type checks, localisation validation and 130 offline tests, including the signed USB updater tests. Its publication verifier still requires evidence bound to the current source. The repository was private with GitHub Actions disabled. The DIRIGERA scene trace is a separate virtual-light experiment awaiting a physical Action-button approval and a live radio capture.

#### Numbered OSC candidates for the next bench run

The local build record for source `9c66cecbe2146e65048245db3692a6848ae19448` pins the compiled OSC inputs and both binaries. The Touch Panel sequence 115 application is unsigned, with SHA-256 `c46cca7963472849c291383fbf7fe2f31eeb3760eaafb0e93bb52f3e52b72a79`. Its ESP32-S3 image checksum and validation hash passed. The Dongle-M `0.1.0-bench.2` factory package is 2,063,824 bytes, with SHA-256 `bec5a4246c7f9dcb913c91943300ba705823a4f17c356b3159db3262f82a7f60`. Packaging reconstructed the image from its component builds. The private loopback preview verified that image and rejected a one-byte change. The shared release is gated.

The native Touch Panel protocol suite verified the compiled sequence 115 descriptor, profile schema and storage layout. Offline signing fixtures used temporary test keys to verify accepted and rejected images. The candidate still needs the approved signer and the attended update.

The USB update replay used the exact 114 and 115 application bodies signed with a temporary fixture key. In both simulated slot orientations, 115 verified in the inactive slot and its boot record selected a trial boot. USB interruptions during each of the three writes preserved the confirmed 114 slot and its record. The Dongle-M bench.2 package matched the previously tested bench.16 package byte for byte before the application offset, including the bootloader, partition map, boot selection and USB recovery.

The first full Touch Panel offline run passed 23 of 24 installed fixture programs. Its save-stability test reproduced a 58 px jump when the cue editor temporarily removed the On/Off page button during catalogue refresh. The fix keeps the button visible and disabled until the selected file is verified. All 48 save and refusal cases then reported zero scroll movement across Chromium, Firefox and WebKit. The commissioning fixtures and the 128 KiB embedded asset check passed.

The refreshed unsigned sequence 115 image from source `7c09172a00d4334877c17644294fe7f3a446ac26` has SHA-256 `721647c4b3edaa7488329583af23076479a6dad505c216ebb911a770f982cd1e`. The full offline repeat passed, including all 24 installed fixture programs. All nine compressed assets from the suite matched the linked app byte for byte. Test-key signing and the USB update replay passed in both slot orientations and all three interrupted-write phases.

The existing Touch Panel bench key signed that exact 115 image. The signed image is 2,297,856 bytes, SHA-256 `8328159819d1f68d43184135a5ae472e38fe72756db08568b9b1223a30f9216e`. The verifier confirmed the same signer, board, chip range and profile storage contract as signed 114. The trusted-signed replay used archived boot records with confirmed 114 and fallback 112. It selected 115 for trial boot and preserved confirmed 114 through each simulated USB interruption. A single private loopback installer exposed the 114 to 115 update and Dongle-M bench.2 at 390 and 1280 px. Both Waveshare routes stayed gated. The attended hardware checks remain open.

On 13 December, the operator reported the signed 114 to 115 USB write and trial boot selection verified. The panel restarted on PoE and its OSC API advertised numbered cues. Independent reads confirmed Colour on the E16-S alone with the A4-S in Live, then matching colour on both controllers under All Controllers after a repeat. The operator reported the first All Controllers attempt did not work. With Cues open, numbered OSC 1 and 2 started the assigned scenes on the A4-S and E16-S, respectively. Each action left the other PixLite as it was. The integer-zero release was ignored, and both controllers were confirmed back in Live. This bench session did not qualify the installer for release.

Before upgrading either device, verify its installed version, same-unit backup and recovery path. After the upgrade, test both OSC address formats with an allowed sender and confirm a different sender and a zero release cause no change. Check a panel cue after reordering and the Dongle-M's three saved slots. Independently read the target and the other PixLite after each action. Also verify native panel Colour, two distinct learned Zigbee remotes, the Dongle-M's PoE-only boot and site time sync, and the agreed final state on both PixLites.

### Unattended Dongle-M setup and action checks

- The setup page showed both real IKEA E1743 remotes and both discovered PixLites through a browser test transport connected to COM4. Each remote received a distinct default name, **Edit actions** opened its own editor, and **Actions** linked to the learned device section. Browser fixtures also verified saving and reconnecting at 320, 390 and 1280 px.
- The same setup page imported previously captured events for both real remotes into a draft and saved different actions for the same On event on each remote. Export read the mappings back from the dongle and excluded the Operator password and token. After clearing the profile, importing the exported file rebuilt the draft while the dongle stayed unconfigured. The original pairings and Assistant write lock were verified separately over USB.
- OSC triggered the installed gateway's action path after the coordinator restore. Independent A4-S readback confirmed an intermediate level during a fade to 20%, Live with 65% intensity, release of the override, looping scene playback, Blank and return to Live. The E16-S held its baseline. A software restart restored the radio and Ethernet and preserved the temporary test mappings. A separate run targeted the E16-S and confirmed looping scene playback, Blank and Live while the A4-S stayed in Live. The tests removed the temporary mappings, Operator and time settings. Both PixLites matched their starting mode and intensity, and the two pairings were preserved. These runs exercised the shared action path with OSC. Physical Zigbee input is recorded in the two-switch bench checks above.

### SHOWTime output and two virtual lights

The Dongle-M setup's **Read output** uses the existing verified controller connection and a read-only status request. It reports playback mode, file, playlist item, pause and pixel intensity priority for the selected PixLite. The action picker groups its files into Scenes and Playlists. Browser fixtures checked that changing controllers clears the previous result, and the physical bench.16 showed its existing setup with the new readback control hidden. The new ESP32 factory image adds 448 bytes and matches the previous candidate before the application offset. Its readback still needs to run on the physical gateway.

The MG24 probe generated two dimmable-light endpoints on one Zigbee radio. The generated On/Off and Current Level attributes use per-endpoint storage, and the unpacked radio package matched the linked 266,000-byte application. Its UART trace includes the destination endpoint. DIRIGERA still needs to show two independently controlled lights, and the gateway must then be tested routing each endpoint to its assigned PixLite. [Virtual-light bench plan](../targets/sonoff/experiments/virtual-light/README.md#one-virtual-light-for-each-pixlite)

The USB setup page now reads the gateway's Zigbee role capabilities. It takes an explicit **Switch mode** action and a confirmed radio readback to change the displayed mode. The browser fixture covered both directions and checked that pairing and profile writes were unavailable in hub mode. On the physical bench.16 gateway, the two paired remotes and two PixLites still appeared through the test transport. The new ESP32 build reports direct coordinator readiness and keeps the switch disabled until a build provides both roles. [Mode switching and recovery checks](../targets/sonoff/experiments/virtual-light/README.md#switching-modes-from-the-gateway-setup-page)
