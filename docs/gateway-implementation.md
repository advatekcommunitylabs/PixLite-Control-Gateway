# Gateway implementation checkpoint

## First release goal

Deliver a first release that lets an integrator install, configure and run the Portworld YC-SM43P 395HSD Touch Panel or SONOFF Dongle-M MG24 without writing code or needing an automation host. Use one online USB installer, one responsive Advatek dashboard and one 32-cue engine. Keep board-specific hardware, flashing and recovery behind explicit board profiles.

**First priority** is to give the Touch Panel the same independent per-controller cue rows as the Dongle-M. Prove one saved cue can run different actions on two physical PixLites, continue when one is unavailable and report each result.

### Release criteria

- Show named controllers, connection and pairing status, mappings and results on the dashboard. Guide new users through setup. Share the editor for scenes, playlists, Live, Blank and supported intensity and colour actions.
- Run saved cues immediately. Only physical touchscreen taps may request confirmation, configured per cue. Automation continues while locked. OSC takes priority and selects the relevant cue page without unlocking the panel.
- Support direct Zigbee pairing and Learn on the Dongle-M while unrelated inputs stay live. Keep virtual light mode in beta, separate from direct pairing. Verify mode changes and recovery with a real hub before offering the beta.
- Cover factory USB installation and updates for both boards in the browser. Let users set and recover a management password. Keep standalone Ethernet management on port 80 and local panel network settings. Offer AA3 access during setup, enabled by default, with HTTPS reserved for AA3. Preserve the panel's A4-S discovery identity and opt-out. Test discovery, IP changes and opening both web interfaces in AA3. AA3 failure must leave standalone operation available.
- Copy whole configurations on request. Preview compatible replacements, warn about OSC mappings and make network settings and both password categories independently optional. Encrypt exported credentials and keep other settings readable. Exclude legacy migration.
- Qualify each exact build separately. Keep the repository private, Actions disabled and releases gated pending hardware evidence and approval. After approval, host the guide and installer on GitHub Pages from the main Gateway repository. Defer Waveshare qualification until hardware is available.

## Bench checkpoint

15 December 2026. Local engineering branch `codex/gateway-v1`. Both installed devices answered ADAR. The Touch Panel reported PixLite A4-S Mk3 for Assistant compatibility. The Dongle-M reported SONOFF Dongle-M MG24. Neither advertised embedded web access. The Dongle-M received an ESP32 application update over USB. The MG24 radio firmware was left unchanged. The Touch Panel completed signed updates through 120. USB verified 120 and fallback 119. See the [playing cue check](#playing-cue-indicator-15-december-2026). On PoE alone the Dongle-M ran the same two cues from Zigbee and OSC. See the [attended checks](#attended-hardware-checks-14-december-2026). Every public installation route remains closed.

### SONOFF installer candidate, 15 December 2026

The tested Dongle-M MG24 factory image is 2,140,912 bytes. Use the complete
digest to distinguish it from the earlier build with the same display version.
The archived revision identifies the firmware inputs before the clean history
import. Use the matching source archive for the build, not a checkout of a
different commit with the same version.

| Item | Identity |
| --- | --- |
| Firmware version | `0.1.0-bench.1` |
| Original firmware revision | `29529c451741967fe83155ff58912b5288a73002` |
| Factory SHA-256 | `09464f14d6f13ead6ff5c1c9e8552767ee27af192e6b437da5523a7548d6e438` |
| Source ZIP SHA-256 | `e5018371e148d561b2b45ff23dd20590ebcfbcc2b62184352138ee93df185844` |

- On one labelled MG24 unit, Edge installed the image over USB. Readback verified the bootloader, layout, recovery, application and boot selection. **Done** returned to setup without a second picker.
- USB recovery started. The 16 MiB stock restore matched in all 16 blocks and as a whole. The operator saw the SONOFF login page. A second Edge install from stock passed readback.
- Restoring this unit's settings separately over USB recovered both IKEA E1743 records. The browser installer itself replaces ESP32 settings. The MG24 reported 7.4.5.0 and EZSP 13. Its firmware was unchanged.
- One E1743 learned Off and On independently. After a cold start on PoE alone, the site time service replied. The A4-S reported looping Ember Tail after On and Live after Off. USB readback verified both mappings before cleanup. The second remote was not pressed.
- The operator enabled Ethernet access over USB and signed into the dashboard. An unauthenticated HTTP request received a Digest challenge. Temporary cue mappings and Operator credentials were removed.
- A separate Edge rehearsal of the updated guide site used the same firmware and source bytes with simulated USB completion. It did not flash the device again.

This evidence does not enable public downloads. Review the [distribution
notes](../THIRD_PARTY_NOTICES.md#esp32-binary-review) before publication.

### Dongle-M browser install and recovery, 15 December 2026

Private candidate `704ecb6a4ce5a9f35300029845c8de6d051425ab`, version `0.1.0-bench.1`, 2,140,912 bytes. Factory SHA-256 `fb800280ddbf1131fa81cc97b7452581b164ef35330cd1461b53b0ff9b65e290`. Keep all public routes closed. Results from earlier firmware do not qualify this image.

| Check | Evidence |
| --- | --- |
| Recovery files | Verified the full 16 MiB Gateway capture against the chip and disk before installation. Kept this unit's original SONOFF backup separately. |
| Browser install | The private loopback installer completed on physical USB in the in-app browser and then in desktop Edge from restored SONOFF firmware. Both reached setup instructions and a manual link. In Edge an extra port prompt appeared after success. Cancelling it returned to setup. No second write was needed. |
| Independent check | The loader, partition sector, USB recovery, application and normal boot records matched the candidate. The fresh gateway reported no assignments, Ethernet management off and zero saved remotes. |
| Radio | Direct mode reached ready. The MG24 reported 7.4.5.0, EZSP 13. No radio firmware update was performed. |
| Fallback | With the ESP32 boot selection cleared, USB recovery printed its marker without starting Gateway or Zigbee. Restoring both boot records returned to direct mode. |
| Stock restore | Both restores matched the full 16 MiB same-unit vendor image, including independent checks of all 16 blocks. On the second restore the bench operator joined the dongle's Wi-Fi hotspot and confirmed the SONOFF web password page. No sign-in or password change was needed. |
| Return to Gateway | The first serial reinstall matched all 2,140,912 bytes before boot. Following the second stock restore, the Edge install passed the independent loader, partition, recovery, application and boot selection checks. Both times, restoring this unit's Gateway settings and filesystem over USB brought back both distinct IKEA E1743 records, the static address and the site time server. Assistant IP changes remained locked. The browser does not perform that settings restore. |
| Physical Learn | After a verified post-install backup and restart, one of the two saved E1743 switches sent a short On press. Learn on that switch captured Off (`0x01060000`) then On (`0x01060100`) separately. Learn returned to idle with no cue assigned. The second switch was listed but not pressed. |

The A4-S subsequently confirmed **Ember Tail** and **Live** after a PoE-only cold start. [Read the candidate evidence](development.md#dongle-m-candidate-check-on-15-december-2026). The public catalogue remains pending.

## What can be tested now

| Path | Behaviour | Remaining limit |
| --- | --- | --- |
| Touch Panel | Overview links to PixLites and cue editing. New saved tiles can run immediately. **Confirm touchscreen taps** applies to one selected tile. | Requires a recovery slot that understands profile schema 18 to save immediate taps. Existing zero-valued records retain their review behaviour. |
| OSC | On the panel, numbers 1 to 32 resolve to saved cue IDs. A valid event supersedes pending touch or colour edits. Locked automation leaves the local lock in place. | Dongle-M supports explicit numeric bindings 1 to 32. The first three remain reserved where USB actions are assigned. Verify concurrent OSC and Zigbee on hardware. |
| Group playback | A missing group file or offline member can be skipped while independent targets continue. Last action retains individual results. | A stale authorisation stops dispatch. Incompatible group colour layouts still block the colour change. |
| Dongle-M | USB setup shows saved progress, can change the gateway nickname and verifies the write. ADAR uses the committed name. Dependent intensity waits for confirmed playback. | Verify cold boot and rescan in Assistant. The AA3 Open route remains disabled. |
| Dongle-M Ethernet | USB provisions or disables HTTP Digest. The embedded page lists inputs and edits, removes and runs named cues. Latest results identify the source. | The current candidate stores up to 16 USB-commissioned controllers and 32 cues. Two real controllers passed playback with independent intensities. A full physical roster and interrupted write recovery remain open. |
| Shared USB chooser | Gated routes are tested independently from synthetic successful flash dialogs. Factory receipt checks reject mismatched builds and missing proof. | The private Windows helper provisions the stock panel. A hosted browser cannot use that helper. The hosted factory builder and unit identity flow remain outstanding. |

## Implementation boundaries

- `core/boards.json` selects the shared `cues` module for the two Gateway targets. The portable dispatcher validates a 32-entry cue book and resolved target masks. A verified controller roster supplies the meaning of each bit for one revision. The panel calls the resolved group path. `core/pixlite_cue_store.h` adds bounded records, monotonic IDs, revision checks and explicit numeric and learned bindings. `core/pixlite_cue_plan.h` captures the saved rows for one cue and validates all targets before dispatch. Dongle-M stores a compact cue blob with a MAC for every referenced slot. USB stores up to 15 additional controllers separately from the primary profile. Read the device's `peerLimit` before adding rows on an older build. Each controller gets a separate deadline and one playback and intensity pair. USB, web and trigger activity share revision checks. Unconfirmed playback blocks its dependent intensity while other controllers continue.
- `installer/cue-editor.mjs` supplies the target, action, media and repeat controls. Both editors retain a saved filename if the catalogue is empty or incomplete. The panel keeps its own profile, groups, colour and touch confirmation. Independent mixed action rows are only available in the Dongle-M editor so far.
- On the panel, use **Add PixLite** for a single controller or a saved group running a file, Live or Blank. The editor selects a group with exactly those controllers or creates a new one. Choose **All remaining** to include every saved controller when at least two more fit and the full group is available. A panel supports eight groups of up to 16 members. Choose a file for each new controller and save. Existing groups stay unchanged. Both targets use controller MACs for selection and display names and IP addresses. The Dongle-M also accepts an exact filename when the catalogue is unavailable.
- The authenticated workspaces report their running build separately from discovery. The panel includes the release counter even when network updates are disabled. Release 117 keeps A4-S compatibility enabled by default and respects a saved opt-out. Check the Assistant device list after flashing.
- `installer/progress.mjs` renders the same checklist for the installed panel and Dongle-M USB workspace. Only read-back settings count. A last status message does not identify a particular verified cue.
- `installer/config-transfer.mjs` is a tested version 2 draft and transaction library. The shipping adapters still use their board-specific version 1 exports. The prototype accepts readable controller, group, cue and OSC settings. It keeps network settings and the two credential categories optional. It never copies radio pairing keys. Missing bindings go to review. The settings transaction must compare unit, board and revision atomically and read back the saved state. A stale or ambiguous result gets no automatic retry.
- The prototype protects selected credential values separately with AES-GCM. Authentication data binds the file salt, source board, credential type or controller MAC and version. The public JSON is editable and is **not authenticated**. Validate it again on the receiving device. Key derivation uses PBKDF2-HMAC-SHA-256 with 600,000 iterations and a fresh 16-byte salt. See the [W3C Web Cryptography API](https://www.w3.org/TR/WebCryptoAPI/#aes-gcm) and [OWASP Password Storage Cheat Sheet](https://cheatsheetseries.owasp.org/cheatsheets/Password_Storage_Cheat_Sheet.html#pbkdf2). Require a secure browser context for protected transfers. Do not send a plaintext backup password to a gateway over HTTP.
- A production transfer still needs capability checks for each action and storage limit, secure credential acquisition, separate confirmation of credential and network changes, and interrupted-write tests on both stores. Do not expose a restore button based on these library tests alone.

## Local evidence

The first physical Ethernet test found malformed JSON on the Dongle-M. Session numbers above 2,147,483,647 made the embedded formatter emit `*float*`. The corrected firmware writes unsigned counters as decimal digits. Browser tests use a session of 4,294,967,295 and cross the signed boundary on the first save. A second failure occurred on restart with a saved web password. The boot trace showed `httpd_start` calling lwIP before its TCP/IP mailbox existed. Repeated resets selected USB recovery. The fix loads the saved preference during startup and waits for Ethernet and its address before starting HTTP.

On 14 December the corrected ESP32 app (SHA-256 `aa43867a39de0368bf9f043e70fb9d0a8e79a646486df7927f76deba0da095f1`) booted with the retained cue after restoring the original boot selection. An unauthenticated API read returned 401. A separate Chromium test saved a new cue with two test addresses, restarted the device normally and signed back in with the same password. The first row retained a scene and a two-second fade to 55%. The second retained Live and release of the intensity override. OSC 32 remained assigned. At 390 pixels the editor had no horizontal overflow. The test removed the cue, both test targets and the temporary password. Port 80 stopped accepting connections. USB confirmed direct mode ready and two Zigbee entries.

These checks covered storage and management on the physical Dongle-M. They did not send playback commands, prove a PoE cold start, test an IKEA press, open the embedded AA3 browser or qualify a public installer. Site time was unsynchronised.

| Earlier bench build | Measured result |
| --- | --- |
| Portworld YC-SM43P 395HSD | Unsigned app 2,293,760 bytes in a 5,242,880-byte slot. Installed assets including manifest 130,910 of 131,072 bytes. |
| SONOFF Dongle-M MG24 | Normal build reports 1,195,574 bytes of flash and 78,988 bytes of static RAM including the workspace (9,688 gzip bytes). The existing USB recovery was reused. It uses 200,645 bytes of flash and 32,636 bytes of static RAM. |
| Waveshare ESP32-S3-ETH | 1,264,739 bytes of program storage. |
| Waveshare ESP32-S3-ETH-8DI-8RO | 1,265,075 bytes of program storage. |

These are engineering build measurements across development commits. Rebuild every release artifact from a single reviewed revision. Static RAM figures do not establish runtime heap or stack headroom.

- Seven root CTest suites, 82 Gateway and installer tests, 131 panel tests, native touch and protocol hosts passed. Transfer tests include all eight choices in each direction, wrong passwords, tampering, conflicting actions, stale revisions and lost readback.
- Run `node --experimental-strip-types tests/check-installed-gateway.mts` in `targets/panel` after building the installed UI. Chromium, Firefox and WebKit exercised Overview and a single settings write at 320, 768 and 1440 CSS pixels.
- The USB setup fixture exercised renaming, adding and removing an additional PixLite, and saved progress at five widths. Mapping, address change and stale-device tests passed at 390 and 1440 pixels across three engines. Use `node installer/tests/shared-flash-browser.mjs <local-installer-url> --gated` for a build without approved packages.
- The retained release 115 fixture lacked its signed `app.bin` and the updater refused it. For a positive test, the private PR 1 release 114 archive matched its published SHA-256. Only its panel catalogue and app were used. The updater built from this checkout accepted that signed fixture at all four widths. Neither case opened a serial port. No candidate was signed or flashed.

## Ethernet bench checks

After building USB recovery and then the normal app, run `python tools/check_sonoff_workspace.py .build/tasmota/build_output/firmware`. It compares both embedded factory slots with the separate binaries and checks that the compressed editor, script policy and provisioning command are present only in the normal app. Use the same Python and zlib as the build. This check passed, as did the package verifier for partition layout, boot selection and padding. These checks do not verify real boot behaviour.

Run `node tests/sonoff-ethernet-browser.mjs` from the repository root after building the Release host tests under `.build/host` on Windows. The test server uses the generated gzip page, its script policy and the firmware Digest verifier with host SHA-256. Chromium, Firefox and WebKit exercised create, separate media lists, four targets, run, edit, storage full, conflicts, delete and lost confirmation at 320, 768 and 1440 pixels. HTTP transport, flash, Zigbee and PixLite responses are simulated. The USB fixture also tested password mismatch, enable, address link, disabling and disconnect.

A local adapter test using the pinned cJSON implementation and simulated NVS, queues and locks filled all 32 entries (3,872 bytes of record storage before NVS overhead). With all 32 additional rows in use, the payload reached 6,484 bytes. After a simulated reload, OSC 1 selected four controllers. The first was offline and the other three completed playback and intensity in order. The fixture also checked capacity refusal, row reuse, serial mapping conflicts, controller changes, duplicate events, other inputs during Learn, late job completion and readback failure. This does not measure real NVS free space or prove power-loss recovery.

1. Verify port 80 is unavailable before USB setup. Provision access, check bad credentials, then open the Ethernet IP as admin. Confirm generic Tasmota management is unavailable. With a saved password and a multi-controller cue, restart the Dongle-M and sign in again. Confirm the same cue and inputs return. Repeat with Ethernet disconnected at boot, then reconnect it. Verify access after IP change, password rotation and disabling.
2. Save 32 cues, including a scene followed by intensity. Try conflicts, stale tabs and saving with limited NVS space. Power-cycle on PoE and verify IDs, assignments, time and no unsolicited playback. Interrupt a write and compare the previous and new snapshots before sending anything.
3. Trigger cue 32 by OSC and a different cue by learned press. Confirm the source, queue and readback against the actual PixLite. Check that identity mismatch, missing media or unconfirmed playback prevents dependent intensity. Check USB assignments still work.
4. Save a cue with different files and intensity settings on two PixLites. Verify both after reboot by web, OSC and a learned press. Disconnect the first PixLite and repeat. Expect no dependent intensity on the missing device and both actions on the second. Verify the individual results, then reconnect. Try reassigning the same IP to a different MAC and confirm the gateway refuses to send.
5. Exercise browsing, saving and repeated triggers together. Record latency, missed events, resets and the authenticated state fields `heapFree`, `heapLargest`, `webStackFree` and `workerStackFree`. The worker reports zero until its first job. Static build figures cannot establish these margins.

### A4-S overlapping cue test, 14 December 2026

The physical Dongle-M and A4-S Mk3 (4.0.0) ran the [isolated Edge check](../targets/sonoff/README.md#isolated-a4-s-bench-check). The original application accepted a scene and Live three seconds apart. At 8.882 seconds the scene was confirmed and the queued Live request had expired. The old queue allowed 2.5 seconds for a wait behind a verified transaction.

The replacement ESP32 application had SHA-256 `f307e929956eee8cec37c4f851a9a9881f09a19ed798e1ea1fec0c71d3bf26ae`. Flash readback matched. Boot selection, recovery, settings and filesystem regions matched the same-unit backup after writing. The radio firmware was unchanged.

| Input order | Scene observed | Live observed | Both confirmed |
| --- | ---: | ---: | ---: |
| Edge scene, Edge Live after 3 s | 7.16 s | 14.70 s | 17.21 s |
| Edge scene, OSC 2 after 3 s | 7.41 s | 14.93 s | 16.80 s |
| Edge scene, Blank, Live within 3 s | 7.66 s | 15.00 s | 16.95 s |

Times are samples from the first Run, including polling. The A4-S reported the expected looping scene file and then Live. Each run produced distinct gateway receipts. In the third run the pending Blank receipt changed to **Superseded** at 9.09 seconds. This resolves the observed dropped Live request. The delay is still substantial. Measure connection and readback costs before qualifying live interaction.

The A4-S ended in Live with its original Operator setting. Temporary web access, credentials, mappings and the test profile were cleared. Direct Zigbee reported ready with two stored devices. Physical rocker timing, LED output, multi-controller overlap and PoE restart remain unverified on this application.

### Secure WebSocket timing, 14 December 2026

On this A4-S, HTTPS returned `Connection: close` even when the client requested reuse. The Dongle-M now reads `/ver` over HTTPS and opens an authenticated WebSocket on the same pinned controller for identity, file visibility, commands and readback. PixLite Mk3 API v1.9 (Advatek Lighting, 17 June 2026), sections 4 and 5, describes the two transports. The SDK masks outgoing text and verifies the upgrade response. The pinned SDK's SHA-1 helper returned unsupported, so the normal ESP32 build links the existing BearSSL digest for that operation. After changing SDKs, verify that the upgrade still validates the response and repeat the physical catalogue check.

The first candidate failed catalogue retrieval. The corrected application `284c6b562ac591b0f15e919b5eb8b13ec866c1079741fdda26a05de05eee8f73` passed application-only write verification, catalogue selection, save and reload. The Edge test sampled the A4-S independently of the gateway. Seconds below are relative to the first Run. Timing includes polling and browser overhead.

| Live source | Live requested | Scene observed | Live observed | Both confirmed |
| --- | ---: | ---: | ---: | ---: |
| Edge | 3.15 | 4.02 | 8.34 | 8.64 |
| OSC 2 | 3.13 | 4.55 | 8.42 | 8.71 |
| Edge, rapid | 0.69 | 4.38 | 8.44 | 8.74 |
| OSC 2, rapid | 0.64 | 4.04 | 7.87 | 8.17 |

A separate Ember, Blank, Live burst reported Blank as superseded and confirmed Live at 8.39 s. The controller finished in Live. The bench Operator setting was restored, the temporary profile and cues removed, and the gateway reported direct mode, two radio entries and web access off. No LED output or physical remote timing was tested. The nominal three-second gap still left about five seconds of delay after requesting Live.

### Consecutive actions, 14 December 2026

The next application `ec9e4536e796942fc67cca51687586381f96897ac1d7b98c1eac5b33de32998d` reuses a confirmed connection only while draining queued work for the same controller. Reuse requires the same host, MAC, wired address and configuration revision. The worker drops the connection on an empty queue and renegotiates when its age reaches five seconds. Each action still checks controller identity and media. The application is 1,201,888 bytes, 384 bytes larger than the previous candidate.

All 12 Edge runs passed on the SONOFF and A4-S. Each run had distinct receipts and an independent Live, Ember Tail, Live sequence on the controller. The test sampled controller status in a separate loop at 45 ms intervals plus request time. The table shows medians of three runs per combination, in seconds. It measures controller status, without inspecting LEDs.

| Live request | Gap after scene acceptance | First Run to scene | First Run to Live | Live request to Live |
| --- | ---: | ---: | ---: | ---: |
| Edge | 3 s | 4.06 | 4.53 | 1.36 |
| OSC 2 | 3 s | 4.07 | 4.72 | 1.58 |
| Edge | 0.5 s | 4.27 | 4.79 | 4.13 |
| OSC 2 | 0.5 s | 4.28 | 4.80 | 4.15 |

The first scene still takes roughly four seconds. A rapid Live request can leave the scene active for less than a second. These tests do not establish show-critical timing.

A separate two-target cue used a bench laptop without a PixLite service as the unavailable primary and the A4-S named **Studio A4-S** as the second target. Edge displayed **Wired HTTPS unavailable** for the primary and **PixLite status confirmed** for the A4-S. The A4-S reported the selected scene, then Live after a separate cue. Two live physical controllers, physical rocker presses and PoE cold start remain outstanding on this exact image.

The USB readback matched the app. Boot, settings, recovery and filesystem regions matched the pre-write backup. After testing the A4-S reported Live with its original Operator setting. The SONOFF reported direct mode, two radio entries, web disabled, zero cues and no profile or peers.

### Editing controller assignments, 14 December 2026

Both editors use the saved MAC to identify a PixLite. A change of IP or displayed name leaves that identity intact.

- On the Touch Panel, switching between overlapping groups retains each matching controller's own file and repeat choice. A new member starts with no file. A matching group can still be selected at the eight-group limit. Colour requires a fresh layout check when targets change. The current panel profile still has one playback kind per group.
- On the SONOFF, a missing controller stays visible with its MAC. Choose a saved controller or remove the row before saving. Choosing another controller clears the old filename. Removing an action moves keyboard focus to a remaining controller.

Browser fixtures covered these edits in Edge, Firefox and WebKit with simulated controllers. They did not write to physical devices.

The panel now imports named helpers from `mock/model-policy.ts` so the bundler can omit simulated observations. Both offline previews keep their fixture API. The generated firmware layout remained byte-identical. The revised group fixture saved a four-controller cue and preserved the original groups in Edge, Firefox and WebKit at 390 and 1,440 pixels. With the expanded group editor, the installed assets use 130,271 bytes including the manifest, leaving 801 bytes under the 128 KiB limit. All 26 installed fixture programs passed on this revision with matching source digests before and after the run.

### Touch Panel group results, 14 December 2026

A missing file on one controller could hide the entire result in the browser. The firmware reported **Media missing** or **Scene missing from playlist** and the browser rejected both. The regression test reproduced this failure before the fix.

**Last action** now keeps each member's identity, selected action, media title and outcome together. The summary opens first in the browser preview. Use **Next page** to review individual results. On the touchscreen, use **Next member**. Paging does not repeat any command.

The native worker builds a fresh request for each captured MAC and file. The current profile still requires the same playback kind across the group. The worker rejects a different kind and keeps the existing group colour preflight. No saved data format changed.

- The LVGL 8.4 host harness ran the native panel code with simulated devices. One missing file left 15 requests for 16 members. The skipped controller stayed in position two, between an unknown outcome and a confirmed readback. OSC priority, authority expiry and group colour checks also passed.
- The installed discovery fixture passed on Edge 159, Firefox 153 and WebKit 26.5. Moving between member pages issued no extra requests. WebKit did not expose the simulated update file in its intercepted request, so that fixture also compares the original file at the browser fetch call. It does not prove USB or network flashing.
- The installed group editor fixture passed at 390 and 1440 pixels on Edge, Firefox and WebKit. Adding all remaining controllers preserved the original file and left new file selections empty. At the eight-group limit the editor reused an exact match. This test runs with the optional panel preview closed so its polling cannot interrupt a reload.
- All 136 panel tests passed, including the regression for both media errors. The installed package used 130,487 bytes with the manifest, leaving 585 bytes within the 128 KiB limit.
- The unsigned release 117 application built with ESP-IDF 5.5.1 and passed the protocol harness and release metadata check. Its size is 2,293,760 bytes (SHA-256 `025fb74a22f82489ed6672d628ada6d654f5d112dc57921a8e116a5d2f685a8d`). All seven compressed web assets matched the built binary byte for byte. It has not been signed or flashed. The on-device result display and physical multi-controller behaviour remain unverified.

### SONOFF cue results, 14 December 2026

A later local build keeps a pending run tied to the gateway session and configuration that accepted it. If the gateway restarts or the configuration changes, select **Refresh** before continuing. If the gateway rejects a second run while busy, the first result still updates. A later OSC trigger on the same configuration can replace the displayed result. The source label identifies which input ran most recently.

The Edge fixture reproduced two failures before the fixes. A reboot allowed an unrelated receipt to appear, and a slow rejection stopped polling for the earlier run. The updated fixture passed in Edge 159, Firefox and WebKit at 320, 768 and 1,440 pixels, including a stale media request and recovery through Refresh. The fixture uses a local HTTP server and simulated controller results.

The app file is 1,201,472 bytes (SHA-256 `a5f7a5536e0d683e3f81573cc1c339ed664c9084a0671af210b9495b6b719718`). The build verified its workspace and both factory slots. Removing standalone development comments and indentation from eligible modules reduced the gzip page from 10,261 to 9,331 bytes. The build hashes the actual embedded script for its content security policy. This image has not been flashed.

### Per-controller progress, 14 December 2026

Previously, the editor withheld every result until the last controller finished. The worker now publishes each completed row against its own run ticket. **1 of 2 results** counts finished rows, including failures. Linked intensity waits for confirmed playback. A late completion cannot overwrite a newer run. The change improves feedback while a controller is slow. It does not shorten the PixLite transaction itself.

All nine host tests passed, including a four-target dispatch with superseded playback, independent intensity, partial completion and a late reply. A loopback fixture showed the first confirmed result while the second was pending, then reported the unavailable PixLite without resending the cue. Edge 159, Firefox 153 and WebKit 26.5 passed at 320, 768 and 1,440 pixels. The separate `--edge-only` check passed at all three widths.

The ESP32 application is 1,201,552 bytes (SHA-256 `a0082aff209a159790db7e23f9a873dac93ea8c642663586d8c1d87584a6275d`). PlatformIO reported 79,052 bytes of static RAM and 1,201,026 bytes of flash. The workspace check verified the 9,381-byte gzip page, script policy, USB commands and both factory slots. This build has not been flashed.

For the remaining first-cue delay, a separate read-only HTTPS check on the A4-S returned `Connection: close` for `GET /ver` with HTTP 200. The client must therefore use a separate connection for the authenticated WebSocket on this path.

### SONOFF controller names, 14 December 2026

Use **Rename** beside a saved PixLite to change its name on this gateway. A name follows its MAC through an IP change. Removing or replacing the main controller clears its label. The main label lives in a separate local record and is outside the current USB setup backup. A second editor must refresh if the name changed. Renaming keeps cue IDs, queue order, receipts and controller credentials intact.

The dashboard shows each controller's address and which press or OSC number calls each cue. A received press is evidence of input activity only. The Ethernet snapshot excludes stored credentials. The USB profile excludes transient activity.

The local ESP32 application is 1,203,184 bytes (SHA-256 `6706fd269723069d645cb83f8826434f52f4928ace361fb33ad5cd343df0c3f0`). PlatformIO reported 79,092 bytes of static RAM and 1,202,978 bytes of flash. The build verified 10,016 gzip bytes, the script policy, USB commands and both factory slots. All 10 host tests and 83 JavaScript tests passed. The loopback browser fixture passed at 320, 768 and 1,440 pixels in Edge 159, Firefox 153 and WebKit 26.5. It covered two controller renames during cue monitoring, a stale name, an unconfirmed save, reload and unchanged cue bindings. Verify persistence across a real restart separately.

### Watching external cues, 14 December 2026

**Watch cues** reads the latest saved cue results over Ethernet for up to two minutes. An authenticated GET carries a change token for this boot, configuration, cue revision, activity counter and status flags. An unchanged reply contains only `{"same":true}`. A changed reply omits the file catalogue. Reads are spaced 1.5 seconds apart with one outstanding request. The latest ticket identifies the cue. Several presses between reads can appear as one update. This view is unsuitable for measuring latency or counting presses.

Watching preserves focus and sends no command. Hiding the page, entering the editor, running a cue or refreshing ends the watch. A stale session or failed read requires a refresh. A pending cue still gets its normal result checks when the page is visible. After the firmware has consumed an OSC packet or a Zigbee frame, the input task now allows one scheduler tick to acquire the profile lock. A longer lock can still drop that input.

The local application is 1,204,624 bytes (SHA-256 `35af8c01f1acff9db5b29831e1d3929591483a2650f5d487113f3b7b36cabd3d`). PlatformIO reported 79,100 bytes of static RAM and 1,204,102 bytes of flash. The workspace is 10,749 gzip bytes. The build checked both factory slots, the workspace, script policy and USB commands. All 10 host tests and 83 JavaScript tests passed.

All nine loopback combinations passed in Edge 159, Firefox 153 and WebKit 26.5 at 320, 768 and 1,440 pixels. The fixture verified that the banner moved from a partially completed Zigbee cue to the next OSC ticket without submitting a command or moving keyboard focus. At 320 pixels it also verified automatic stop, the full 32-cue limit and recovery from a storage fault.

**Hardware check pending.** The USB backup refresh encountered short reads at both attempted speeds. The new image was not flashed. Before testing, verify reliable USB transfer and preserve the same-unit backup. On a dedicated bench, watch a linked Zigbee press, then send a second OSC cue while the first is pending. Check each receipt against independent controller status. Check for lost inputs under load, including a full library and a slow or unreachable target.

### Learned Zigbee events, 14 December 2026

The event ID packs the endpoint into the top byte. Endpoints 128 to 240 therefore produce unsigned IDs above INT32_MAX. A Windows probe using the pinned cJSON source showed that the old profile writer chose floating-point formatting at endpoints 128 and 240. The gateway build omits that formatter. USB profile and Ethernet overview reads now use the same unsigned decimal writer as cue tickets.

The probe re-read exact event IDs at endpoints 1, 127, 128 and 240 with zero floating-point conversions. The USB and backup fixture also round-tripped 127, 128 and 240. All 10 host tests and 84 JavaScript tests passed. The checked application is 1,204,608 bytes (SHA-256 `aa9911bc50ef3603e7c93d4fcc9ec985abbceb7fea7b9583f89eb644232b7096`), with 79,100 bytes of static RAM, 1,204,086 bytes of flash and the unchanged 10,749-byte gzip workspace. The candidate has not been installed. A physical high-endpoint Zigbee device remains untested.

### Transferring Dongle-M cue rows, 14 December 2026

The version 2 prototype can now read a Dongle-M Ethernet cue library with `sonoffCueLibrary(state)` in [sonoff-library.mjs](../installer/sonoff-library.mjs). Pass its output as the settings for `exportGateway`. The shared exporter checks controller references, action conflicts and label limits. The adapter keeps local PixLite names and addresses, file names, repeat mode, fades, OSC numbers and linked Zigbee gestures. A gesture follows the remote's IEEE address and event code when the input list changes order. Live status, tickets, tokens and passwords stay out.

Playback and intensity remain separate actions on the same controller. A portable `intensity-release` clears the override without a percentage or fade. Setting intensity to zero is a different action. Tests cover both directions of the draft transfer, reordered remotes, 32 OSC numbers, missing media and conflicting levels. All 88 JavaScript tests passed.

This adapter covers the Ethernet library portion only. It still needs USB setup data including learned device names, a consistent read across both sources, destination capability checks and a verified restore transaction. The existing USB export is unchanged. The panel has no installed importer for this draft.

### Choosing multiple PixLites, 14 December 2026

Both editors use the **Add PixLite** selector with saved names and addresses. The Dongle-M offers only unused MACs. **All remaining** appears when at least two controllers remain and the entire addition fits. Each new target copies the first row's settings except its filename. Users must select media on the new controller. A missing controller must be fixed or removed before adding another. Save and Cancel remain visible on long forms, with full scrolling on short landscape displays.

Edge 159, Firefox 153 and WebKit 26.5 passed at 320, 768 and 1,440 pixels in the loopback fixture. The four-controller test added the last controller first, changed its action independently, then added two more with zero intensity and separate fades. Tests covered incomplete media, invalid fade, insufficient capacity, stale targets, blocked saves, keyboard focus and a 568 by 320 landscape check. These tests used simulated controllers.

The local ESP32 application is 1,205,120 bytes (SHA-256 `aeece71fd4b5edd93014424cf75db3e41cd482657b324774dbafc0f202fe32dd`). PlatformIO reported 79,100 bytes of static RAM and 1,204,598 bytes of flash. The checked workspace is 11,248 gzip bytes, 499 bytes larger than the previous draft. The application has not been flashed.

### Reviewing a replacement library on Dongle-M, 14 December 2026

The read-only `previewSonoffLibrary` adapter expands each portable group into controller rows in the destination's dispatch order. It pairs playback with its optional intensity step by MAC. It looks up a learned press by the remote address and event, even when the destination stores that press at a different index. The review returns the local controller names and addresses. The source cannot overwrite those values.

Review `hasConflicts`, the global and per-cue issues, warnings and unresolved triggers. A missing saved MAC, a known address mismatch, an invalid fade, a USB input conflict or an oversized library needs attention. A controller missing from a single scan stays mapped with a warning. The review keeps conflicting OSC numbers and press IDs visible. It does not choose one silently.

The 95 JavaScript tests include a 32-cue library with 32 additional controller rows, all 32 OSC numbers and reordered switches. A loopback fixture supplied reviewed rows to the actual editor in Edge, Firefox and WebKit at three widths. Saving into the simulator preserved the local labels, file, fades, zero intensity, release operation and both trigger assignments. No firmware write, USB restore, live playback or credential transfer was involved. This is a developer preview. A real import still needs an atomic storage transaction and readback.

### Touch Panel to Dongle-M cue review

A host test now takes a schema 18 panel profile and a separate OSC response from the same profile revision, then checks the resulting version 2 draft against a simulated Dongle-M. Run `npm test` in `targets/panel`. The test uses two controllers in reverse order. Each keeps its own file, and the OSC numbers follow the saved bindings even when the panel pages move. Touch confirmation stays specific to the panel.

The review warns about hidden cues. Missing OSC data, a stale revision, an unassigned action, a missing group file, an unsupported colour layout or a dangling OSC slot blocks the whole draft. A panel backup alone does not contain the OSC response. This tool cannot apply settings, transfer credentials or restore a device. Neither installed exporter has changed format.

### Dongle-M to Touch Panel cue review

Use [previewPanelLibrary](../targets/panel/tools/preview-panel-library.mts) with a version 2 file, destination unit ID and matching schema 18 profile and OSC reads. It returns a replacement preview only when every cue fits. The review preserves the receiving panel's controller names, addresses and display preferences. New cue IDs keep old triggers from accidentally addressing imported actions. No network settings, passwords or Zigbee pairings transfer.

The panel rebuilds OSC from page order. The preview sorts by OSC number and requires one consecutive number per cue when OSC is enabled. A gap, unmapped cue or duplicate assignment blocks replacement. The review also blocks mixed playback types or repeat settings within a group, unsupported fades or intensity actions, missing controllers and group overflow. Immediate taps need explicit evidence that both firmware slots support them. Leave that capability unset on the current bench panel.

Run `npm test` in `targets/panel` for the bidirectional host fixtures. The 32-cue test uses six pages and a shared group. The browser fixture supplied a projected group as a simulated profile to the panel editor and verified both catalogue requests and per-controller file selections at 320, 768 and 1,440 pixels in Edge, Chromium, Firefox and WebKit. All seven editor assets matched signed 118. This remains a host review. Neither a device restore nor an atomic profile and OSC update is implemented.

### Measuring queued cues on the next A4-S run

Completed saved cues can now include `timingMs` on their Ethernet receipt. The isolated A4-S script prints the worker wait, HTTPS version request, WebSocket opening, remaining work and total in milliseconds for each ticket. Use the independent controller samples to establish which scene ran. These device timings help separate queue delay from connection costs. They do not measure LED output. No new timing results have been collected on hardware.

The host tests covered time arithmetic across a 32-bit microsecond wrap, overflow, repeated connections, late replies and queue rejection. Ten CTest programs and 95 JavaScript tests passed. The five-program Edge 159 suite passed against isolated builds with unchanged source hashes. Simulated timings stayed out of saved edits and exported settings. The hardware script passed a syntax check only.

The local Dongle-M app is 1,205,824 bytes (SHA-256 `d5aeb7ddfd24bfe6e0c692600dc0f9eb8e64cb98e3a92deb2d5878971da1f2e0`). PlatformIO reported 79,356 bytes of static RAM and 1,205,298 bytes of flash. The per-cue timings use 256 bytes of static RAM across 32 receipts. The 11,248-byte compressed workspace, script policy, USB commands and both image slots passed the package checks. This app has not been installed.

### Following a cue without blocking another Run

An Edge test reproduced lost keyboard focus as soon as the first controller reported progress. The queued result check disabled the buttons and rebuilt the list. It now updates the current rows in place and shares the cancellable GET used by **Watch cues**. A gateway with a change token can answer an unchanged request without sending the whole cue list. Older builds still return the full status. Run, Edit and Refresh cancel an outstanding background read. A rejected second run resumes checks on the earlier one.

Edge 159, Chromium 151, Firefox 153 and WebKit 26.5 passed at 320, 768 and 1,440 pixels. The loopback test held a Zigbee result open while Run submitted a new cue. Releasing the delayed reply left the newer Web result intact. The fixture then showed the OSC result and counted one Run request. This verifies browser behaviour with simulated input, not radio or network timing.

The packaged editor uses 11,316 gzip bytes. The local 1,205,888-byte ESP32 app passed script, USB command and factory slot checks. This build has not been flashed.

### Consecutive OSC numbers on the Dongle-M

The previous 250 ms guard suppressed even a different OSC cue. The candidate now allows two distinct saved numbers in quick succession. A repeated number or a legacy assignment still needs 250 ms. Any half-second window admits at most two mapped attempts, including a busy queue. The authorised sender, UDP parser, queue size, playback ownership and expiry rules remain unchanged. Controller commands still run in sequence.

The C host test parsed OSC numbers 1 and 32, applied them 100 ms apart and confirmed that the second displaced only the overlapping playback destination. Ten CTest programs passed. A separate local harness compiled the queue functions with simulated locks and a four-entry queue. It exercised OSC 1 then 2, repeated numbers, a stale revision, queue rejection, late results, USB aliases and expiry. Neither test measures UDP delivery on the device.

The new local app uses 1,206,032 bytes (SHA-256 `6e8db0d5b5ce84334a9b70d43665363321174d697d3b506bf225af551d98aadb`), 79,372 bytes of static RAM and 1,205,502 bytes of flash. Its compressed workspace, script policy, USB commands and factory slot checks passed. It has not been installed. On an isolated A4-S, test mapped OSC 1 then 2 at a 100 ms gap, compare the two receipts with independent controller readings, then verify repeat suppression separately. Watch can miss intermediate states.

The isolated A4-S runner now accepts `--osc-pair`. A local rehearsal used the packed workspace in Edge and two loopback HTTP endpoints with simulated controller and gateway responses. The OSC pair sent one datagram per cue, 111 ms apart on the host. Web to OSC and Web to Web also passed. A wrong OSC assignment stopped before any command. A dropped Live datagram triggered a separate Web recovery. A simulated reboot stopped recovery on the changed gateway. These checks cover the test runner only.

### Portable cue review after an address change

The version 2 preview resolves all MACs before checking the proposed addresses, so two controllers can exchange DHCP addresses. A partial scan still permits offline review. If a different MAC claims a saved address, review the reported name, address and MACs before continuing. The settings adapter checks the edited draft against the original scan before it contacts a gateway. Duplicate addresses in a file or final draft are rejected.

The Dongle-M cue-only preview checks the address on the receiving unit because copying cues keeps its saved roster. It flags an address claimed by two devices even if the expected MAC also responded. Four regression tests reproduced the earlier omissions. The updated code passed 99 JavaScript tests, 136 panel tests and five Edge fixture programs. This remains a host preview. It does not install a backup on hardware.

### Panel browser regression run

All 26 installed panel fixture programs passed with the same source digest before and after the run. The isolated package contained seven assets and used 130,487 bytes with its manifest. The separate Edge suite covers a smaller set of panel checks plus the Dongle-M. Both runs used simulated device responses.

### Dongle-M file selection, 14 December 2026

Edge reproduced two ways the displayed selection could differ from the next save. A failed catalogue request hid the picker. Typing a filename outside the catalogue and closing manual entry left the picker empty. The editor now keeps the selection visible on failure and labels the one typed file **(manual)**. A successful refresh preserves it. Picking a listed file removes the temporary option. Changing controller clears the old filename.

The packed editor passed at 320, 768 and 1,440 pixels in Edge, Chromium, Firefox and WebKit using simulated controllers. The new ESP32 app is 1,206,112 bytes (SHA-256 `1bc6d19e587dece3da8b7d3eb947d15f9a32479013cda967374f11555f48b83c`). The workspace grew by 83 compressed bytes to 11,399 bytes. PlatformIO reported 79,372 bytes of static RAM and 1,205,582 bytes of flash. The script policy, USB commands and both factory app slots passed the package check. This is the image used in the Dongle-M bench run below.

### A4-S test runner readback, 14 December 2026

A delayed simulated playback reply exposed two simultaneous status requests. The runner could miss a valid final Live sample and issue an extra command. It now waits for the outstanding read and includes the final read in the trace. A measurement failure after verified Live leaves playback alone. Recovery checks the new ticket, the matching row and the controller.

All seven [loopback rehearsal cases](../targets/sonoff/README.md#rehearse-the-bench-check-without-hardware) passed in Edge. The delayed reply produced one status request at a time. A lost Live packet and a simulated controller still playing each required one Web recovery. Neither the firmware nor the earlier physical timing samples changed.

### Touch Panel recovery and OSC, 14 December 2026

USB checks on the Portworld YC-SM43P 395HSD matched the partition layout, both boot records, signed 115 and its signed 114 fallback. After restart the saved configuration matched. With the A4-S in Live, OSC 1 on the installed panel started the selected scene. Direct controller status showed playback after 1.042 s and 1.073 s in two trials. Returning to Live immediately in the first trial prevented panel confirmation. Holding the scene for five seconds in the second allowed confirmation. The A4-S finished in Live. The second panel mapping targets a different controller and was excluded.

**Use private candidate 118 when upgrading signed 115. Skip 117.** In Edge, the physical 115 panel exported two controllers and two cues. Its file matched the saved profile except for the revision counter. Importing it to a draft left the installed settings unchanged. In a separate offline run using the exact embedded files from signed 117, restoring the same file under schema 18 incorrectly switched both cues from review to immediate execution.

The importer now preserves physical tap review for backups that predate per-cue confirmation. New cues still default to immediate execution. Schema 18 backups retain their individual choices. On the same Edge replay with signed 118 assets, the simulated save matched the expected profile in every field. The change adds 37 embedded bytes, bringing the total including manifest to 130,524 of 131,072 bytes.

The 118 bench app is 2,297,856 bytes, SHA-256 `d282af7b074029e7a11c8e07d647ac731e82444c6f043ae8495f57348231df4d`. Both signatures passed preflight for the 115 to 118 kit. Edge loaded that route at 320, 390, 768 and 1,440 pixels with the acknowledgement clear and installation disabled. A memory-only rehearsal used the captured layout, both boot records and matching signed images. It selected the inactive slot for sequence 14. Interruption before each of the three writes left 115 available. Native host checks covered the compiled image, settings compatibility, rollback and rejection of incompatible or damaged images.

All 136 panel tests, five Edge fixtures and 26 installed-interface fixtures passed. The source digest stayed stable during each browser run. All seven packaged assets from both runs matched bytes in signed 118.

The revised browser installer keeps Install disabled after a disconnect during inspection. It reports verification before closing USB and prevents a second write from the finished page. The signed app and release catalogue were byte-identical after repackaging. All 138 panel tests passed. Eight simulated USB cases passed in Edge, including disconnects during checks and writes, failed readback and a stalled port close. These tests used no hardware.

A separate Edge check reproduced a disconnect after inspection that left Install enabled when the transport reported no read error. The installer now listens to the selected serial port as well. All six simulated disconnect checks passed in both Edge and Chromium across update, factory and recovery. The repackaged updater retained the same signed 118 image and catalogue.

See the [physical update checkpoint](#panel-usb-checkpoint-14-december-2026) for the latest result. Until the fallback supports schema 18, keep the storage guard that rejects immediate taps. Neither the update nor factory installation is qualified.

### Dongle-M USB, Ethernet and OSC, 14 December 2026

**Installed on the bench only.** The ESP32-D0WDR2-V3 on the MG24 Dongle-M has 16 MiB of flash. Reads through a hub and at 460800 baud on a replacement direct cable produced invalid checksums. Neither was accepted. On the direct cable at 115200 baud with one outstanding 512-byte frame, the full read took about 28 minutes. All 256 block checks, both whole-chip digests and disk readback agreed. All 19 blocks covering the app matched on a separate read before writing.

Only the 1,206,112-byte app identified above was written, starting at `0xe0000`. The app digest passed. Before reset, digests of everything below that offset and from `0x207000` to the end of flash matched the pre-write values. This preserved the boot selector, USB recovery, NVS and filesystem. The MG24 was left alone. The [backup tool](development.md#refresh-a-dongle-m-recovery-backup-on-the-bench) later gained an earlier app mismatch check and staged file publication. Those changes passed a local replay of the capture and 18 host tests.

Edge 159 created two cues from the wired workspace. Selecting a real catalogue scene cleared the unsaved manual option. No horizontal overflow was observed at 320, 390, 768 or 1,440 CSS pixels. After a USB reset with Ethernet connected, the clock synced again, both switch identities matched and the password, actions and OSC bindings survived. Watch cues showed the OSC path, cue name and confirmed Live result. Both the page and API challenged anonymous requests. Password rotation rejected the old password and accepted the new one.

| First input, then Live | Host gap or requested delay | First Ember Tail sample | First subsequent Live sample |
| --- | ---: | ---: | ---: |
| OSC 1, OSC 2 | 115 ms | 3.850 s | 4.393 s |
| Edge, OSC 2 | 500 ms requested | 4.157 s | 4.687 s |
| Edge, Edge | 500 ms requested | 4.176 s | 4.939 s |
| OSC 1, OSC 2 after restart | 102 ms | 3.943 s | 4.415 s |
| OSC 1, OSC 2 after restart | 114 ms | 4.159 s | 4.697 s |

Both tickets and action rows confirmed in all five runs. The times are independent A4-S status samples from the start of each test. The first request spent 3.05 to 3.38 seconds on version lookup and socket setup combined. Live reused the connection. **Allow about four seconds for the first scene on this bench.** A separate pair of OSC 2 sends 90 ms apart produced one new confirmed Live ticket. A later OSC 2 produced a second. Host sends do not prove UDP arrival times or delivery of every packet.

After cleanup the A4-S was in Live with Operator enabled and authentication off. The gateway had no test profile, peers or cues. Port 80 refused connections. Both paired addresses and the original time server setting matched. The temporary time service was stopped. This run did not test LEDs, physical rocker presses, two live controllers, a PoE cold start, a recovery restore or a browser factory install. Both release gates remain closed.

### Dongle-M factory preflight, 14 December 2026

**Keep factory installation gated.** The private 16 MiB stock file matched the SHA-256 recorded in the original restore check. Its expected ESP32 base MAC matched the identification log. The separate 16 MiB pre-update Gateway capture matched its saved digest. This was a file comparison only.

The 2,123,616-byte factory image has SHA-256 `7dbd2baf281099a55a145896f3511ff60e04ce123fde19b7653b8a192e8b2fb2`. Its app matched the installed build. The bootloader, partition sector and boot selection matched the Gateway capture. The two 213,472-byte USB recovery images differed. Both had valid appended digests.

| Recovery image | SHA-256 |
| --- | --- |
| Preserved during the app-only update | `e46f6022eba414c847cf4f0fda77c9d082467316070fcecb1e4216d170c29e44` |
| Included in this factory image | `142590ab2b86b9e6eb4577e4c836e1b6c3fbdaa0d90d774e67d5b47de8cb8e32` |

Edge 159 checked the merged image with the staged download validator without connecting USB. Five malformed fixtures with matching package digests had previously passed. The browser now rejects changes to the app partition, partition checksum, either boot record or the USB recovery marker. The shared page also passed the gated four-width browser test. Factory installation, forced fallback and a same-unit stock restore still require the exact hardware.

### Dongle-M, USB power only, 14 December 2026

After a power-on reset the identified CP210x adapter reported an ESP32-D0WDR2-V3 with a 16 MiB chip and a 4 MiB application layout. The running Tasmota build reported 16.0.0.7, built 14 December at 06:13:20. No app digest was read in this session. The coordinator reported direct mode ready with both saved E1743 identities and models unchanged.

One physical switch was available. A short On press produced a Zigbee On command on endpoint 1, cluster 6, command 1 from that paired switch. No Off capture was confirmed during the timed Learn windows. Learn was cancelled and read back idle. The gateway name, time server and paired identities still matched, with the test profile, peers and cues empty and web access disabled. This confirms radio reception on USB power only. Mapped playback, Off, hold and release, and PoE boot remain open on this build.

### Follow-up checks on the same bench

- The Dongle-M had Assistant address changes disabled. A direct Set Network Parameters request for its existing static settings returned result 2 (not authorised) in 2.9 ms. USB readback confirmed the original network values, name and tags. This exercises the unicast compatibility path. An authorised IP change in Assistant remains untested on this build.
- Edge replayed 11 read-only USB replies from the installed gateway. The controller scan was simulated empty. Both paired switches appeared. Export and import to draft preserved the time server and tag settings without issuing a write. The profile and cue library were empty. This does not demonstrate a real Web Serial connection, radio restoration or a backup of Ethernet cues.
- A separate desktop TLS 1.2 check against the A4-S with the pinned Advatek root failed certificate purpose validation in Python and OpenSSL. Both issuer signatures verified separately. The leaf listed only extended key usage `2.5.29.37.0`. The installed gateway completed its own verified exchanges. Desktop TLS session reuse was not established. Keep the gateway certificate checks intact.

### Two physical PixLites, 14 December 2026

The Dongle-M MG24 received an ESP32 application-only update. The installed app SHA-256 was `66dc3dcdf14e6a5ed4123f6089892436fdfce6580cdab8a9395f8b5d0b86450b`. The boot and recovery ranges matched before and after the write. The MG24 firmware was untouched.

- **Two independent actions.** The wired editor and OSC cue 1 ran Ember Tail at 60% on the A4-S and a different scene at 30% on the E16-S. OSC cue 2 returned both to Live and released the overrides. Independent controller reads confirmed the modes, files and levels. No LED output was assessed.
- **Timing.** Concurrent TLS setup caused watchdog resets on earlier builds. This build opens the two verified connections in sequence, then overlaps actions when memory permits. Five alternating OSC runs took 8.95 to 9.16 seconds per cue. In a further 21 timed runs both rows completed in 7.93 to 8.70 seconds, with no reset. These are completion times, not a measurement of simultaneous starts.
- **Partial failure.** An E16-S playlist returned error 16. The gateway flagged missing media and skipped its dependent intensity. The A4-S still confirmed its scene and 50% intensity. An earlier candidate also continued with the A4-S when the other address was unavailable.
- **Capacity.** An earlier build on this unit saved 32 cues with 16 independent rows each. All 512 rows survived restart and a single-row edit. Fourteen controller identities were fixtures used only for storage. This does not qualify 16 live outputs.
- **Cleanup.** Both controllers were left in Live with intensity overrides off and their original Operator authentication policy. The E16-S pixel configuration changed during the run for an unknown reason. Testing on it stopped. The newer configuration was left unsaved and untouched, including the inactive intensity value of 77. The gateway restarted with both E1743 pairings intact, no test profile, peers or cues, and Ethernet management disabled as found.

The subsequent software candidate extends progress polling for larger cues, gives each controller its own transaction budget and rechecks both sockets before concurrent dispatch. Those changes and the storage adapter split are outside the installed digest.

The native `sonoff-cue-bank` test runs the firmware reader and writer with in-memory LittleFS and NVS substitutes. At full capacity it interrupts 108 operations during an edit and 106 during deletion. Four further cases interrupt clearing the last cue. Each restart saw the old or new library with no mixed rows. The test also rejects damaged indexes, truncated files, invalid selectors and corrupt pages. This assumes atomic NVS publication and does not simulate flash wear or qualify electrical power loss.

Follow-up Dongle-M candidate SHA-256 `c6b307ceeb64024562bb75e63d305fa35e240864e54e26f57cda8cf68b891be9`. PlatformIO reported 1,212,814 of 2,949,120 app bytes and 90,988 of 327,680 static RAM bytes. The wired editor occupies 12,902 gzip bytes. The package validator checked both factory slots. This is not a browser flash result.

At the time of this run the Touch Panel was on 115. The 119 candidate has only build, host and browser evidence. Verify the signed update and fallback, mixed actions and intensity on the panel, cold starts, power loss during saves, and the full physical roster before opening release gates.

### Follow-up on the installed Dongle-M, 14 December 2026

The ESP32 application with SHA-256 `c6b307ceeb64024562bb75e63d305fa35e240864e54e26f57cda8cf68b891be9` was installed over USB. The chip, flash size, partition map, boot selection, recovery and previous app matched the same-unit evidence. Two paced reads of the 1,216,512-byte app sector range agreed with the on-chip digest and the private backup. After writing, the app digest matched and both surrounding flash ranges were unchanged. No radio firmware was written.

- **Partial playback.** The other target was the bench PC with no controller service. With that target first, the wired API ran Ember Tail at 45% on the A4-S. OSC 2 returned it to Live at 100% and OSC 3 released the override. The API reported an unavailable wired endpoint and a confirmed A4-S result separately. With the controller slots reversed, all three cues survived a software restart. OSC 1 and the wired API repeated the sequence. Independent A4-S reads confirmed mode, file and intensity in both orders. Completion took 6.49 to 6.88 seconds. Only one real controller was involved, so this does not verify the two-socket overlap on this image.
- **Overlapping requests.** OSC 1 and OSC 2 sent 250 ms apart produced two different tickets. The first was superseded. All 15 A4-S samples showed Live. The later ticket finished after 12.5 seconds. The superseded request still cost setup time. This does not guarantee continuous output between samples.
- **Full library.** On the device, all 32 cues held 16 independent rows with 63-byte filenames, intensity and both fades. All 16 identities were fixtures without bindings. No outputs were dispatched. Editing cue 14, row 16, then restarting preserved all 512 rows and their IDs. A 33rd cue returned HTTP 400 with no revision change.
- **Physical Ethernet editor.** Edge 159 loaded the full library in 1.23 seconds on one run. At 320, 390, 768 and 1,440 CSS pixels, neither the page nor the open copy dialog overflowed horizontally. Copying intensity and fades to row 16 wrote nothing before Save. One POST changed those fields only. All 512 filenames and the 511 other rows matched.
- **Restoration.** The A4-S saved configuration and Operator policy matched the starting state, in Live with override off. The E16-S was excluded. After clearing the fixtures and restarting, USB confirmed zero saved cues, no targets, web access disabled and both paired switch identities intact. TCP port 80 refused connections. Zigbee returned to Ready and the time service was stopped after the clock synced.

Still open on this exact app are two responding controllers, a genuinely slow handshake, physical rocker presses, PoE-only cold start, abrupt power loss, factory and recovery paths, and the full live roster. The Touch Panel was reachable by Ethernet with unchanged settings. Its USB connection was absent.

### Superseded OSC requests, 14 December 2026

The previous test showed that a superseded scene could still spend time setting up the second connection. The queue now checks each playback claim before opening a socket and again before starting its transaction. If neither action started, a queued replacement may use the first verified connection within the normal expiry and identity checks. A separate intensity command retains its place. A started write is never replayed.

The installed ESP32 app SHA-256 is `ed1e68ae1ade8a7a7889ad50f3f3b9b17b4cc23c4ab051290a7b5e6e990805dd`. Two USB sector reads matched before the application-only write. The on-chip app digest and both protected ranges passed verification after it. The build uses 1,213,026 of 2,949,120 application bytes, 90,988 bytes of static RAM and 12,902 gzip bytes for the Ethernet editor.

| Hardware check | Result on this image |
| --- | --- |
| OSC 1 followed by OSC 2 after 250 ms, A4-S first and an unavailable PC endpoint second | Four runs took 7.02, 7.20, 7.04 and 7.18 seconds to the second receipt, compared with 12.5 seconds on the preceding app. Each first ticket was superseded. All 36 independent samples showed Live. |
| Independent intensity followed by Live | Both A4-S actions confirmed. Pixel intensity stayed at 40% (102/255) in Live. Only the replaced playback row was superseded. |
| Unavailable endpoint first | OSC 1 ran Ember Tail at 45%. The wired API returned to Live at 100%. OSC 3 released the override. The A4-S confirmed all three. The unavailable endpoint reported a separate failure. |
| Memory after repeated failed connections | Free heap was 101,264 bytes during the sequence. With test mappings cleared it rose from 103,176 to 105,600 bytes over 125 idle seconds. The largest block returned to 102,400 bytes. Longer operation remains untested. |
| Full storage and restart | 32 cues with 16 fixture controllers each. All 512 rows including an edited value and the cue IDs survived restart. Cue 33 was refused with HTTP 400 without advancing the revision. No fixture actions ran. |
| Edge 159 over Ethernet | Full library rendered in 1.27 seconds. No horizontal overflow at 320, 390, 768 or 1,440 CSS pixels. Copying intensity and fades to one destination made no draft writes and one Save request. All 512 filenames and the 511 other rows matched. |

After cleanup and a software restart the Dongle-M had no test profile, cues or peers. Web access was disabled and TCP port 80 refused connections. Both switch identities were unchanged, the radio reported Ready and a fresh time request was recorded. The temporary time service was stopped. The A4-S was in Live with override off, the original Operator policy and the original saved configuration. The E16-S was left alone.

MAC-targeted multicast ADAR returned both gateways at their expected addresses. Both advertised 0.1.0, normal operation and no embedded web interface. The panel retained its A4-S Mk3 identity for Assistant compatibility. The Dongle-M reported its MG24 model. The panel profile, network, operator lock, OSC, services and ADAR snapshots still matched. The panel USB port remained absent.

These are measured completion times on one bench. The unavailable endpoint had no controller service. Two responding PixLites, synchronisation, an intentionally stalled handshake, rocker presses and PoE-only cold start are still unverified on this exact image. Keep release gates closed.

### Local verification, 14 December 2026

- All 11 native CMake tests, 110 JavaScript tests, 18 Python tests and 145 panel unit tests passed. The panel protocol host suite and negative signing fixtures used temporary test keys. The separate bench signing check is recorded below.
- All five Edge programs passed. The full installed panel suite passed 26 of 26 programs with unchanged source and 432 route and theme checks. A Firefox localisation reload timed out on the first attempt. It passed separately and in a fresh full run with the same asset manifest. The installed UI takes 131,004 of 131,072 bytes including its manifest, leaving just 68 bytes.
- The customer site passed the four-width gated installer check. Local links and fragments resolved across 16 pages. No firmware binaries or private kits were staged for customers. The browser checks use fixtures and do not qualify a USB write.

### Slow HTTPS peer, 14 December 2026

One real A4-S and one controlled endpoint shared a cue. The endpoint accepted TCP on the controller port, received the start of a TLS handshake and withheld the server response. The gateway closed it after 5.01 seconds. This simulates a stall before version negotiation. It does not simulate a slow authenticated controller.

The previous gateway opened the first control connection before requesting the second version. The five-second stall exceeded the first connection's five-second reuse limit. When the A4-S came first, its socket setup time doubled from about 1.73 to 3.47 seconds.

The candidate checks both HTTPS versions before opening control sockets. Each target retains its own deadline. Credentials still require the correct route, time, job revision and a trusted TLS connection to the selected MAC. Socket expiry and the final ownership check before dispatch are unchanged.

- **Previous app** `ed1e68ae1ade8a7a7889ad50f3f3b9b17b4cc23c4ab051290a7b5e6e990805dd`.
- **Intermediate app** `1b6668f16f387dcba09ea7c558383c7b7ad72b5960b2f68be6691498d6b71f09`. It removed the repeated socket setup but discarded a completed version check when a second OSC cue arrived during the first probe. With the A4-S as primary and the unavailable row listed first, two overlapping requests took 8.87 and 9.61 seconds to observe the final result. Both stayed in Live. The earlier app took 7.02 to 7.20 seconds over four runs.
- **Installed app** `18b88014f001abb6d13caceae9415eff8dd1e5bec6c216ba34a3998d32caddd7`. When both playback rows are superseded, the gateway can finish the first successful probe for the owner at the head of the queue. It checks the ticket, target, revision and age. It never dispatches the replaced action. A different next owner cannot take the probe.

Each cell below is one gateway receipt in milliseconds. The OSC action ran Ember Tail. The web action returned the A4-S to Live. In every trial the gateway reported the other row as unavailable. Independent A4-S reads matched the requested file or Live.

| Order and action | Previous | Intermediate | Installed |
| --- | ---: | ---: | ---: |
| Stalled endpoint first, OSC | 9,507 | 9,500 | 9,478 |
| Stalled endpoint first, web | 9,027 | 9,297 | 9,282 |
| A4-S first, OSC | 13,001 | 9,513 | 9,480 |
| A4-S first, web | 12,510 | 9,260 | 9,268 |

With the stall removed and the second endpoint unavailable, OSC 1 and 2 were sent 250 ms apart. Keep the A4-S as the primary target and put the unavailable row first in the editor when repeating this comparison. The PC observed completion after 7.17, 7.00, 7.18 and 7.23 seconds. These include polling time. All four earlier tickets showed Superseded. Each replacement recorded zero additional socket setup time. All 36 A4-S samples showed Live. The override reached 100% and OSC 3 released it each time. Separate single-controller checks confirmed the scene over OSC and Live over the web.

Both application-only updates used two matching paced USB reads, a verified rollback copy, the same unit and unchanged loader, partition table, boot selection, recovery and surrounding flash ranges. The final app uses 1,213,886 of 2,949,120 flash bytes and 90,980 static RAM bytes. The Ethernet editor remains 12,902 gzip bytes. All 11 native tests, 110 JavaScript tests, 18 backup tests and five Edge fixture programs passed. The A4-S saved configuration, Operator policy and Live state with override off were restored. USB confirmed no test cues or peers, web access off, both prior switch identities and Zigbee Ready. The time service was stopped.

The E16-S was excluded. Repeat with two responding PixLites, real switches after a PoE-only restart, and a slow authenticated peer. The stall still delays the healthy controller. No test measured LED output or established simultaneous playback.

### Full library and network checks, 14 December 2026

The same installed Dongle-M app (`18b88014f001abb6d13caceae9415eff8dd1e5bec6c216ba34a3998d32caddd7`) passed the following physical storage and Ethernet tests.

- Saved 32 cues with 16 distinct fixture rows each. After changing cue 14, row 16 and restarting, all 512 rows and all cue IDs matched. A 33rd cue returned HTTP 400 without changing the revision or any cue. No fixture actions were triggered.
- Edge 159 displayed all 32 cues in 1.26 seconds on one run. Neither the page nor the copy dialog overflowed horizontally at 320, 390, 768 or 1,440 CSS pixels. Copying intensity and both fades from row 1 to row 16 made no write until Save. One write changed the selected fields. All filenames and the other 511 rows matched before and after a second software restart.
- After removing the fixtures, a third restart confirmed an empty library, no peers, web access off, both original switch identities, Zigbee Ready and a fresh network time request. The temporary time service was stopped.
- Using ADAR Set Network Parameters with the existing static settings, the gateway refused changes before opt-in and acknowledged them after USB opt-in. The first accepted response took 31.2 ms over multicast, 54.2 ms over unicast and 54.0 ms over directed broadcast. Each consumed the permission. An immediate identical retry from the original socket received success. Another multicast socket was refused. Explicit opt-out stopped the retry acknowledgement.
- Discovery showed the temporary gateway name. A typed tag stayed hidden until sharing was enabled, appeared once, then disappeared when sharing was disabled. The original name, empty tag list, network settings and disabled permissions were verified again.

This verifies ADAR replies with an unchanged address. A real address change, DHCP, rediscovery after moving subnets, Assistant UI behaviour and 16 live PixLites remain unverified on this app.

### Touch Panel update rehearsal, 14 December 2026

The rehearsal started from signed 115 without panel USB. This is a private bench path for the YC-SM43P 395HSD only. Skip 117 because its importer changes tap confirmation on older backups.

| Step | Required confirmed app | Signed app to try | Fallback after confirmation |
| --- | --- | --- | --- |
| 1 | 115 | 118 | 115 |
| 2 | 118 | 119 | 118 |

Stop between steps. Restart on normal power, verify the running app, controller list, cue settings and fallback, then export settings again. Do not enable immediate touchscreen cues at step 1. Both slots must support profile schema 18 before the panel can save that change. Release 115 supports through 17. OSC does not require tap confirmation.

- The private signed 119 app is 2,297,856 bytes, SHA-256 `692812c36311742c89f7799f79f503494e3da5c89e16cd48be9f9347b000e473`. Verification passed for profiles 17 and 18 with the same bench key and storage layout. The locally rebuilt bootloader differs in build timestamp and integrity bytes. Both kits require the captured bootloader and partition table. Neither writes them.
- Using the saved boot records, layout and signed apps in memory, the installer selected trial sequences 14 and 15. Six interrupted writes preserved the confirmed app and its record. A skipped first step, pending boot and failed first trial all prevented the second update. Confirmation was simulated. The panel suite passed 146 tests including the two-step regression.
- Edge verified both private installer pages at 320, 390, 768 and 1,280 CSS pixels with serial access withheld. In a separate offline replay, Edge loaded web assets extracted from signed 119 and imported the real 115 backup at 320, 768 and 1,440 pixels. Import made no write. A single simulated save matched the expected profile, including both tap confirmations.

### Panel USB checkpoint, 14 December 2026

- **Physical panel** The operator reported that Edge confirmed the 115 to 118 path, verified the written app and selected the trial boot. A fresh pre-update snapshot matched the two-cue export. The panel started 118 on PoE. The revision stayed at 12. The profile moved from schema 17 to 18 with touch confirmation enabled for both existing cues. Both controllers and all other profile fields, network, lock, OSC, services and ADAR matched. A fresh settings export was verified. The index and four linked assets matched signed 118.
- **USB readback** Both boot records were valid. Sequence 14 selected 118 and sequence 13 retained 115. The first bulk transfer stopped early. A fresh read with one 512-byte frame in flight verified both complete SHA-256 digests, layout and identity. The panel served 118 again after restart. This verifies the stored fallback without forcing rollback.
- **Installer** Rechecking an already confirmed release now opens setup and its manual without offering another write. This only applies after matching the hardware, boot record, app digest and signature. It does not certify the fallback. The write path still refuses an already installed release.
- **Local checks** All 146 panel tests and 36 gateway tests passed. Edge and Chromium each passed 16 simulated USB scenarios, including repeat checks of a confirmed app, pending trial, damaged app and lost connection. In Edge the repackaged 119 update page passed at 320, 390, 768 and 1,280 pixels with serial access withheld. Its signed image and release catalogue were unchanged.
### Attended hardware checks, 14 December 2026

**Touch Panel, signed 119.** Edge verified the second write and trial selection. USB readback confirmed both boot records, the complete signed images for 119 (sequence 15) and 118 (sequence 14), layout and identity. The first Ethernet check timed out. The panel later served 119 at its saved address. Its index and four linked assets matched the signed image. The first readback matched the 118 profile, both touch confirmation flags, network, lock, services, OSC and ADAR. A later brightness change was retained.

With Colour open, OSC 1 started Ember Tail on the A4-S. The operator saw the cue page open without a prompt. The A4-S independently reported playback of the expected file. With touch confirmation enabled, tapping the A4-S cue left the controller in Live. A second OSC 1 then dismissed the pending prompt and the A4-S confirmed Ember Tail again. Only the A4-S was in scope. The E16-S mapping was left untouched.

The panel accepted a temporary change to the A4-S cue only. The profile returned `confirmTouch` values of `false` and `true`, with OSC assignments unchanged. No tap was confirmed during that interval and the A4-S stayed in Live. Immediate physical execution is still unverified. Restoring confirmation returned both flags to `true`. All settings matched the snapshot taken immediately before this check, except the revision counter.

**Dongle-M, installed ESP32 app** `18b88014f001abb6d13caceae9415eff8dd1e5bec6c216ba34a3998d32caddd7`. Learn captured separate On and Off events from one paired IKEA E1743. USB and Ethernet management were both absent before reconnecting PoE alone. A new session, a fresh request to the bench NTP server and the original two saved bindings were verified before triggering.

| Input | A4-S readback | Gateway time to confirmation |
| --- | --- | ---: |
| IKEA On | Ember Tail looping | 4.179 s |
| IKEA Off | Live | 3.921 s |
| OSC 1 | Ember Tail looping | 4.495 s |
| OSC 2 | Live | 3.997 s |

The four independent receipts matched direct controller status. Timings measure gateway work through status confirmation, excluding the physical press or UDP transit. No LED output was measured. Only the runtime last-seen fields changed on the learned inputs. Both IKEA pairings remained. Temporary cues, targets and HTTP access were removed. The original A4-S configuration and Operator policy were verified and playback returned to Live.

All 26 installed-interface fixture programs and five Edge checks passed separately without physical hardware. Forced rollback, interrupted saves, full physical capacity and factory installation remain unqualified. All public routes remain closed.

### Learn capacity, 14 December 2026

The simulated six-key switch sends distinct On, Hold down and Release events per endpoint. The dispatcher distinguishes all 18. USB setup can currently save eight states total across four devices. Six single presses fit. The test does not qualify a specific switch.

| Synthetic states | Named events only | Live on each | Loop Ember Tail on each |
| --- | ---: | ---: | ---: |
| 6 | 417 bytes | 537 bytes | 753 bytes |
| 8 | 519 bytes | 679 bytes | 967 bytes |
| 18 (size projection only) | 923 bytes | 1,283 bytes | 1,931 bytes |

Measured using the ASCII USB profile format, one device named Wall switch, labels such as Key 1 On, a 43-character token and no other bindings. The 1,472-byte USB payload ceiling is independent of the count check. Longer names or escaped characters cost more. The ESP32 compiler measured 124 bytes per fixed input and 1,696 bytes for the eight-input profile. Growing that array alone to 18 would require 2,936 bytes per profile copy. Prefer keeping event identities on the saved cue and storing only labels for learned events. Test a paged transport and interrupted writes before raising the Learn limit. See `tests/sonoff-learn-capacity.test.mjs`.

### Playing cue indicator, 15 December 2026

Edge installed signed Touch Panel build 120 over 119. After a PoE restart and a final USB read, both images matched their signed hashes. The boot records showed confirmed sequences 16 and 15. The panel served build 120 again after the read. Profile revision 15, both confirmation flags, network, lock, OSC, services and ADAR matched the backup. The served index and four linked assets matched the signed build.

On the A4-S, OSC cue 1 started Ember Tail. Independent controller status confirmed playback. The panel observations changed from no matches to cue index 0. Only **A4-S bench scene** showed the accent outline and **Playing** label on the physical screen and in the saved Edge preview. Returning the A4-S to Live cleared both displays automatically. The final read confirmed Live and no matching cues. The E16-S was excluded. An initial profile read timed out before sending OSC. Retrying after closing the preview succeeded. The cause remains unconfirmed.

The indicator uses existing playback reads. It matches saved scene and playlist settings, including the file assigned to each group member. It requires fresh status from every member. Multiple saved cues can match. Group, paused, stale and mismatched playback checks ran in host tests. Physical group behaviour still needs testing. This change covers the Touch Panel and its saved web preview only.

The installed web package uses 131,058 of 131,072 bytes including its manifest, leaving 14 bytes. Keep the size check enabled. More web features will need savings elsewhere in the package. The signed application is 2,297,856 bytes.

## Next integration sequence

1. Connect the panel profile to the shared cue store and editor. Test the same two-controller cue on both devices, including an offline target, touch confirmation and locked OSC. Keep simulation and physical results separate.
2. Complete both browser installation paths, password recovery and configuration transfer. Verify restoration on each board and across boards.
3. Verify Ethernet management, AA3 discovery and IP changes, then test optional AA3 HTTPS against the approved identity and certificate process. Check standalone operation with AA3 unavailable.
4. Repeat installation, recovery, Zigbee, OSC, power loss and PoE cold-start checks on the exact candidates. Review release evidence per board.
