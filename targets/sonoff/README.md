# SONOFF Dongle-M gateway

Bench target for the ESP32 and EFR32MG24 Dongle-M, SKU 6920075743227. On `0.1.0-bench.1`, one IKEA TRÅDFRI E1743 passed physical Learn and short On and Off playback checks on an A4-S Mk3 after a PoE-only cold start. See the [candidate evidence](../../docs/development.md#dongle-m-candidate-check-on-15-december-2026). Hold and release behaviour and the SONOFF SNZB-01P remain unverified.

The SONOFF hardware guide describes PoE and the vendor lists CE and FCC for the stock product. The custom firmware requires its own review of radio settings and applicability before distribution. [Hardware specification](https://dongle.sonoff.tech/guide/dongle-m/hardware-specification-dongle-m/) · [SONOFF product page](https://sonoff.tech/en-us/products/sonoff-dongle-max-zigbee-thread-poe-dongle-dongle-m)

The ESP32 runs a pinned Tasmota development build for embedded coordination, using the MG24's stock Zigbee NCP mode at 115200 baud. The upstream pin includes EZSP v13 support. The overlay uses the vendor Ethernet and UART pinout and adds the PixLite adapter at the Zigbee HA command handler. [Pinned Tasmota source](https://github.com/arendst/Tasmota/tree/1e4d046ace4081112122f0a7b251c6da1dd24196) · [SONOFF firmware and GPIO guide](https://dongle.sonoff.tech/guide/dongle-m/running-tasmota-firmware-on-dongle-m/) · [SNZB-01P supported actions](https://www.zigbee2mqtt.io/devices/SNZB-01P.html)

## Build locally

Use Python 3 and PlatformIO Core. Prepare a disposable upstream checkout. The preparation script verifies the exact source revisions and Advatek public root fingerprint. Set `--ca` to the Advatek device root certificate from the existing PixLite Node-RED checkout or an approved local copy.

```powershell
New-Item -ItemType Directory -Force .build/Tasmota | Out-Null
git -C .build/Tasmota init
git -C .build/Tasmota fetch --depth 1 https://github.com/arendst/Tasmota.git 1e4d046ace4081112122f0a7b251c6da1dd24196
git -C .build/Tasmota checkout --detach FETCH_HEAD
git clone --depth 1 --branch v1.7.19 https://github.com/DaveGamble/cJSON.git .build/cJSON
python tools/prepare_sonoff.py --tasmota .build/Tasmota --cjson .build/cJSON --ca ../PixLite-Mk3-Node-RED/lib/certs/advatek-device-root-ca-1.pem
pio run --project-dir .build/Tasmota -e tasmota32-safeboot
pio run --project-dir .build/Tasmota -e tasmota32
```

Keep the USB recovery build independent of the gateway application. The safeboot target omits LittleFS, so `pixlite_gateway_target.cpp` excludes the application and its cue store under `FIRMWARE_SAFEBOOT`. Build both targets from a fresh directory. An older recovery file left under `build_output/firmware` can otherwise mask a broken recovery build. Stop if either command fails.

Retain the exact checkout, generated source and upstream licensing with any firmware prepared for distribution. See the [Tasmota license](https://github.com/arendst/Tasmota/blob/1e4d046ace4081112122f0a7b251c6da1dd24196/LICENSE.txt) and [cJSON license](https://github.com/DaveGamble/cJSON/blob/c859b25da02955fef659d658b8f324b5cde87be3/LICENSE).

Build the local recovery image first. It prints `PixLite Gateway USB recovery` on the serial console at 115200 and waits with network services and the Zigbee radio idle. To reinstall a working image, enter the ESP32 ROM downloader through the USB bridge using the board's USB flashing procedure. Keep the stock backup available. Test a forced fallback and the subsequent USB restore on the isolated bench before staging firmware for users.

See the [shared browser installer](../../installer/README.md#prepare-a-dongle-m-candidate) to package a completed factory build for USB qualification. The browser route replaces ESP32 settings and requires confirmation of the MG24 model and a stock recovery backup. MG24 radio firmware remains on the vendor's separate update path.

## Bench commissioning


On Windows, the Dongle-M's Silicon Labs USB bridge appears as USB ID `10C4:EA60`. If Device Manager shows the dongle with Code 28 and no COM port, install the signed CP210x Virtual COM Port driver first. The Portworld panel uses a different USB interface and its COM port belongs to the panel. [Silicon Labs CP210x drivers](https://www.silabs.com/software-and-tools/usb-to-uart-bridge-vcp-drivers)

The PixLite target needs an enabled Operator account with authentication required. Check the target’s existing access settings before changing them. The gateway declines cues if controller version information reports that Operator authentication is off.

1. Confirm the MG24 variant and record the stock versions and recovery details. Keep the ESP32 stock backup outside the repository. Use the SONOFF guide to verify the radio runs the supported Zigbee Coordinator NCP. New factory images are for isolated bench testing until qualified. [SONOFF flashing guide](https://dongle.sonoff.tech/guide/dongle-m/firmware-flashing-guide/)
2. Connect the dongle and PixLite to the site Ethernet segment. Use a USB data cable and open **Set up an installed Dongle-M** on the Dongle-M card. Connect USB and save a local NTP server. The gateway needs site time again after a cold boot. [Shared installer preview](../../installer/README.md#configure-an-installed-dongle-m)
3. For Zigbee, open pairing for 60 seconds and follow the instructions for your button below. Select **Finish pairing**, then choose the recognized button. For IKEA, try **Learn button** for On and Off. If Learn misses either press, wake the remote with a short On press, select **Link IKEA On and Off**, and try again. For OSC only, skip pairing and enable **OSC input**.
4. Choose the controller from **Detected PixLite Mk3** and enter its Operator password. Select **Load scenes and playlists**. File actions then offer that controller’s visible scenes and playlists. If discovery is unavailable, use **Enter controller address manually**. Older firmware can still be commissioned with a manual address and filename.
5. Under **Map actions**, choose what each press does. **Learn button** opens the assignment for the press it captures. Review the mappings and select **Save to Dongle-M**.
6. Press each configured button and verify the PixLite response. Disconnect USB, cycle PoE and repeat the checks with the site time server reachable.

Learn opens a 15-second window for the selected paired remote. The setup page closes the window after a capture or when you select **Cancel learning**. A captured press selects the assignment without running its cue. If the USB session closes before cancellation, let the 15-second window finish before using the remote again. **Save to Dongle-M** applies the profile. The Zigbee coordinator runs on the dongle and handles supported remotes directly.

Reconnect USB to load the saved cues, selected PixLite and site time server. The saved Operator credential stays on the dongle. Leave the password field empty to use it with the same PixLite address and MAC, or enter a new password to replace it. Use **Remove saved cue setup** to clear the cue assignments and credential while retaining paired devices and site settings.

### Ethernet workspace (private engineering build)

1. In USB setup, save the target PixLite, site time and either a learned device or OSC sender. Leave any press or OSC number you want to use in the workspace unassigned. Existing USB actions keep their assignments.
2. For more controllers, open **Additional PixLites** in USB setup. Choose a detected PixLite or enter its IPv4 and MAC addresses. Give it a name, enter its Operator password and select **Save PixLite**. The current bench build accepts up to 15 additional PixLites. Older builds may show a limit of three. USB verifies the saved details. Test each controller separately to check access.
3. Under **Ethernet workspace**, set a unique password and select **Enable Ethernet access**. The USB page confirms the saved preference. The web server starts once Ethernet has an IP address. Open the IP link and sign in as `admin`. Advatek Assistant is optional. Refresh after changing controllers over USB.
4. Under **Saved PixLites**, check each address. Choose **Rename** to give a PixLite a local name such as **Lobby**. Verify the MAC, then select **Save name**. The name appears in the editor, saved cues and linked inputs. It does not rename the controller on the network or send an action.
5. Choose **New cue**. Select the playback target and action. For a scene or playlist, choose **Find scenes and playlists** to load that PixLite's files. Set an optional intensity or release its override.
6. Under **Add PixLite**, choose a saved controller by name and IP address. Choose **All remaining** to add the rest when space allows. Each new row starts with the first row's playback, fade and intensity. Choose files separately for each PixLite. Changing a row leaves the others alone.
   - To reuse settings, choose **Copy to others** on the source row. Select playback, intensity or fade times and the destination rows. Choose **Apply to rows**. Review the changes before saving.
   - Scenes and playlists must match by full filename and type. If a match is missing or unclear, the destination keeps its playback choice. Other compatible settings can still copy.
7. Choose a free OSC number (1 to 32), a learned press, both or neither. **Save cue** stores the settings. **Run** sends the saved cue immediately. Check the source and each PixLite's result. A queued request still needs controller confirmation.
8. Choose **Watch cues**, then press a linked button or send an OSC cue. The banner shows the latest saved cue, its source and progress. Check each PixLite's result in the cue list. Watching stops after two minutes or when you leave the tab, edit or run a cue. Automations keep running. Choose **Refresh** for a one-off check.

**Inputs** lists the OSC addresses and learned presses for each cue. **Seen since restart** indicates a matching Zigbee press since the last restart or USB profile save. It cannot tell you whether a remote is currently in range. The checklist hides once a PixLite, a cue and an input are configured.

For example, create an **Open doors** cue that loops a welcome scene at 75% on the first PixLite and returns the stage PixLite to Live with its intensity override released. Bind the cue to one switch press or `/pixlite/cue/1` if that number is free.

The gateway checks each pair of PixLites over HTTPS before opening their control connections. It sets up one connection at a time. When memory permits, two verified controllers can run their actions in parallel. A slow controller can delay its partner. Playback must be confirmed before its dependent intensity step. An unavailable PixLite does not stop the others. An accepted fade may still be in progress. Check actual output before relying on timing.

This bench build stores 32 cues with up to 16 different PixLites in each cue. The storage test used 512 distinct rows. Playback has been checked on two physical controllers. Actual capacity depends on free device storage. USB mappings remain separate and use the main PixLite. Remove dependent actions before removing a controller. Use USB to change the workspace password or disable web access. Local automation continues with web access disabled.

**Use an isolated, trusted LAN.** The port 80 workspace is off by default. HTTP Digest with SHA-256 and `qop=auth` does not encrypt settings, authenticate the page or protect command bodies from an attacker on the network. Do not forward the port. The USB installer sends a password-equivalent digest to the device. Protect physical USB access and flash backups. See [RFC 7616, section 5, Shekh-Yusef et al., September 2015](https://www.rfc-editor.org/rfc/rfc7616.html#section-5).

### Back up and restore setup

**The USB export omits additional PixLites, their credentials, Ethernet cues and the workspace password.** Keep a separate record of those cues during bench testing.

Connect USB and choose **Backup > Export configuration**. The JSON file records the saved PixLite target, Zigbee device names and learned mappings, OSC sender and actions, site time server, and tags on firmware that supports them. The file excludes credentials, gateway network settings, Zigbee network keys, pairing records and PixLite media files.

1. Connect the destination Dongle-M with compatible firmware. Pair the original Zigbee devices again if the coordinator was replaced or reset.
2. Under **Restore from a backup**, select the JSON file and choose **Import to draft**. Verify the target, OSC sender and actions. Enter the PixLite Operator password if the destination has no matching saved credential.
3. Select **Save to Dongle-M** to apply the cues and **Save time server** to apply the time setting. For Assistant tags, **Replace tags and sharing** applies the saved list and discovery setting to the destination. An interrupted tag restore may leave only part of the list applied. Review the current tags before retrying.
4. Verify each mapped input. A configuration export is separate from the same-unit firmware recovery backup.

### Learn a device’s states

On the device-learning candidate, **Saved setup** shows the target PixLite, which Zigbee devices are paired, and what each saved action does. A PixLite is marked as found after an Ethernet scan. A battery-powered remote can remain paired while asleep.

1. Open **Zigbee devices** and select **Pair a device** if the device is new. Follow its pairing instructions and select **Finish pairing**.
2. Select **Set up** next to the paired device and give it a name you recognise, such as **Lobby switch**. Devices of the same model start with the last four digits of their Zigbee address in the name. To return to a device later, select **Edit actions**.
3. Select **Learn state**, then make the press, hold or release you want to use as a trigger. To learn a release, hold the rocker before starting Learn and release it when prompted. The selected device's captured event does not run its assigned action. Other paired devices remain active.
4. Name the learned state, choose what it does, and repeat for the remaining states. Select **Save to Dongle-M** and check **Saved setup** before trying the inputs.

For a two-button remote, a simple starting point is **On → Play Welcome** and **Off → Return to live control**. Select the PixLite first and load its scenes and playlists to choose the file by name. Each assignment can also set or release pixel intensity. These USB assignments target the main PixLite. Use the Ethernet workspace to link an unassigned press to multiple controllers.

On firmware that exposes **Read output**, select a PixLite and read its SHOWTime mode, current file and live and programmed pixel intensity. The browser clears the readback when the selected PixLite changes. Scenes and playlists appear in separate groups in the action picker. [SHOWTime Dashboard](https://www.advateklighting.com/en-us/software/showtime)

Learn can recognise direct standard On, Off, Toggle, and Level Control hold or release commands from the selected paired device. It has no model list for these events. Device-specific messages, sensor reports, and group-only commands require separate support. A single profile can include up to four learned devices and eight states, all targeting the selected PixLite. Older button assignments are available under **Original button setup**. Use one setup method per Zigbee device. [Zigbee Cluster Library specification](https://csa-iot.org/wp-content/uploads/2019/12/07-5123-06-zigbee-cluster-library-specification.pdf#page=159)

### Zigbee mode

Choose **Pair Zigbee devices directly** to learn presses from remotes paired to the Dongle-M. **Expose lights to a smart-home hub** is the other role under test. That role presents a virtual light for each selected PixLite. The setup page enables **Switch mode** when the connected firmware offers both roles. It confirms the new running mode from the dongle before changing the setup controls. The current Gateway firmware provides direct Zigbee pairing. [Hub mode bench work](experiments/virtual-light/README.md#switching-modes-from-the-gateway-setup-page)

### Map intensity and double taps

On the action-mapping candidate, choose **Adjust pixel intensity**, then **Set a level**. For example, set the IKEA **Off · double tap** to **20%** with a **1.5-second** fade. A 0-second fade applies the level immediately. The programmed level overrides incoming live intensity. To hand priority back, map **Release intensity override** to another press.

To combine playback and intensity, choose **Play scene / playlist**, **Black out** or **Return to live control** and add a pixel intensity action in the same assignment. An optional playback fade controls the mode transition. The gateway sends the intensity command only after the PixLite acknowledges playback. An accepted fade still needs a later controller read to check that it reached its target.

In **Original button setup**, an assigned IKEA double tap uses two short presses of the same rocker within 350 ms. The single tap on that rocker waits for this window. The other rocker responds immediately if it has no double tap assigned. **Learn button** identifies the rocker. Select its single or double tap in **Map actions**. Use **Device actions** to learn supported hold and release events.

Bench.10 supports basic playback assignments. The browser shows the additional options only when the connected firmware advertises them. Basic profiles retain their previous format. Profiles containing new actions require the candidate firmware, so record the mappings before a rollback.

### Advatek Assistant 3

Connect the Dongle-M by Ethernet and open its browser setup over USB. The gateway appears in Assistant on the same wired subnet under its own product name and MAC address.

- To change its IP in Assistant or another ADAR client, tick **Allow IP changes from network tools** over USB, refresh discovery, then change the gateway’s IP. ADAR uses this permission in place of a password. It closes after the first verified change, after five minutes, when unticked, or at reboot. Use saved static parameters or DHCP with a reachable site DHCP server. The current Dongle-M SDK build lacks the AutoIP fallback for DHCP mode. Assistant 1.1.4 requires a router address in the same subnet when applying a static IP. For a direct Ethernet cable with no router, use the USB Ethernet settings.
- Under **Device tags**, add a tag name and an optional type. For example, use **Zone** as the type and **Lobby** as the name. Tick **Show tags in Advatek Assistant** to include saved tags in discovery replies. Turn it off to hide the tags while retaining them on the dongle. Edit them through USB setup. The Assistant 1.1.4 parser does not consume the newer tag field. Verify filtering and grouping with the intended newer build before deployment.
- The USB setup page and the standalone Ethernet workspace are separate. An embedded Assistant tab still requires HTTPS on port 4443 with a certificate Assistant trusts. This target does not advertise a web interface in Assistant.

For a bench qualification, confirm that a change is refused before opt-in, then change to a spare static address in the existing wired subnet. Confirm the same MAC appears at the new address, check the setting survives restart, and verify that the checkbox returns to off. Check DHCP on a network with a server. For tags, confirm the discovery reply exposes the saved labels only while sharing is enabled, then check their display in the intended Assistant build.

### Advatek Assistant discovery

The bench firmware answers ADAR Discovery on Ethernet as **SONOFF Dongle-M MG24**, with the dongle’s own MAC and current IPv4 settings. It uses the provisional Community Labs family code `0x504C4757` and OEM `0`. Commission over USB. Assistant can write IP settings only while the USB opt-in is active. Before release, verify the identity allocation and confirm how the intended Assistant version displays the firmware version and tags.

The USB setup asks the dongle to scan the wired network for PixLite Mk3 controllers. The dongle verifies the selected controller over HTTPS with its configured site time, the Advatek device trust root and the expected MAC before it reads the media list. Loading a list does not save a profile or execute a cue. [Advatek developer documentation](https://www.advateklighting.com/en-us/downloads/developer-documentation)

### IKEA TRÅDFRI E1743

Check for `E1743` under the rear cover. With pairing open on the dongle, press the remote’s small pairing button four times within five seconds. This resets its existing pairing. Look for the red LED to pulse, then turn off after joining. Use a CR2032 battery if the remote needs a replacement. [IKEA manual](https://www.ikea.com/us/en/manuals/tradfri-wireless-dimmer__AA-2173011-1_pub.pdf) · [E1743 pairing reference](https://www.zigbee2mqtt.io/devices/E1743.html)

Map short On and short Off to their own actions. The page requires firmware that confirms E1743 support. For terminal commissioning, `ZbBind {"Device":"0x1234","Endpoint":1,"Cluster":6}` requests a direct binding to the coordinator. Replace `0x1234` with the paired short address and wait for `Status: 0`. For the first bench, record the remote firmware version. Versions below 2.3.075 are documented as group-binding only and require separate compatibility work. The gateway deliberately accepts direct On/Off frames from the configured IEEE address. [Tasmota binding commands](https://tasmota.github.io/docs/Commands/#zigbee) · [E1743 binding notes](https://www.zigbee2mqtt.io/devices/E1743.html#binding)

### SONOFF SNZB-01P

Hold the recessed pairing button for five seconds until its red LED flashes slowly. The LED stays on briefly after successful pairing. If the LED stays dark, check the battery and its insulation tab. Assign single, double and long presses to the three cue slots. [SONOFF SNZB-01P manual](https://support.sonoff.tech/snzb-01p-usermanual/)

Unmapped gestures are inert. `file` cues use exact stored names and an optional `loop` boolean. A block accepts at most 16 KiB of controller catalogue JSON. For OSC only, skip pairing and leave the button address empty. The `osc` object selects one IPv4 sender and UDP port on the wired interface. Firmware that reports `oscVersion: 1` accepts `/pixlite/cue/1`, `/pixlite/cue/2` and `/pixlite/cue/3` for the existing `single`, `double` and `long` bindings. The matching `/pixlite/cue/single`, `/pixlite/cue/double` and `/pixlite/cue/long` addresses continue to work. Send an empty argument list or one integer or float `1`. Add an ingress ACL for the OSC sender and keep the port off untrusted segments. OSC/UDP has no sender authentication beyond the source address filter.

### Python USB setup

On USB serial at 115200 baud, set `NtpServer1 <site hostname or IPv4 address>`. For Zigbee use `ZbPermitJoin 1`, pair the remote, then send `ZbPermitJoin 0`. Use `ZbStatus` to find the button's short address, then `ZbStatus2 0x1234` with that address to get its full IEEE address. Close the terminal before opening the Python tool.

Install `pyserial` in a local Python environment. Copy [`profile.example.json`](profile.example.json) into `private/` and fill in the gateway profile without credentials. Run the first command below to save, using your device's USB serial port. Enter the PixLite Operator password at the prompt. Run the second command to read status.

```powershell
python tools/configure_sonoff.py --port COM8 --profile private/gateway.json
python tools/configure_sonoff.py --port COM8
```

## Overlapping cues

The Dongle-M starts one saved cue at a time. A saved cue from the web, OSC or Zigbee can wait up to 15 seconds to start. This limit covers the queue only. A newer accepted playback request replaces waiting playback for the same controller. The older row shows **Superseded** and skips its linked intensity. An active transaction finishes its checks. Independent intensity rows and other controllers still run. Legacy USB assignments retain the 2.5 second wait.

For a cue with several PixLites, the editor shows each result as it arrives. **1 of 2 results** means one PixLite has finished. Check the message beside its name to see whether it succeeded. When playback and intensity are linked, the row waits for both steps or shows why it stopped. The source label follows the latest run of that cue.

Two different saved OSC numbers can arrive less than 250 ms apart. Repeating one number or using a legacy USB mapping still requires at least 250 ms. The gateway allows two mapped requests in any 500 ms, including requests rejected by a full queue. UDP does not confirm delivery. Use **Watch cues** to check the outcome. To trigger several PixLites with one request, put their actions in a single cue. Start times can differ.

The queue holds four waiting jobs. A full queue can reject a request. **Cue expired** means a job missed its deadline or became stale. The wait does not increase for a slow multi-controller cue. Check each controller result before trying again.

### Rehearse the bench check without hardware

From the repository root run `node tests/sonoff-a4-loopback.mjs` with Python, the panel Playwright dependency and Edge installed. This optional rehearsal needs port 80 free on both `127.0.0.1` and `127.0.0.2`. It binds only to loopback, supplies synthetic credentials and accepts no hardware addresses. If either address is unavailable it stops before opening Edge.

The rehearsal checks a late playback response, invalid timings, a missed scene, loss of the Live packet, a controller still playing after confirmation, a gateway reboot and an incorrect OSC assignment. Passing these cases checks the runner. Physical qualification still needs the separate test below.

### Isolated A4-S bench check

This test changes real playback. Use a dedicated A4-S Mk3 in Live with no show running, API v1.9, local Administrator read access and a configured Operator account. Enable the Dongle-M Ethernet workspace and check site time. Save only two cues, each targeting just the primary A4-S, with no peers, fades or intensity changes.

* **A4 Ember** loops the selected scene file.
* **A4 Live** returns to Live. For the optional mixed test, assign OSC 2 and allow the bench computer as the OSC sender.

With the panel Playwright dependency and Edge installed, run the following from the repository root. Supply the gateway workspace password on standard input from a private source. Use the 12 uppercase hexadecimal digits of the controller MAC.

```text
node tests/sonoff-a4-bench.mjs --run-isolated-a4 <gateway-ip> <controller-ip> <mac> <scene.scn> [--osc-live] [--rapid]
node tests/sonoff-a4-bench.mjs --run-isolated-a4 <gateway-ip> <controller-ip> <mac> <scene.scn> --osc-pair
```

The first command starts the scene in Edge, then requests Live three seconds later. Add `--osc-live` to request Live over OSC or `--rapid` for a half-second gap. Those two options can be combined.

For the second command, assign **A4 Ember** to OSC 1 and **A4 Live** to OSC 2. Run `--osc-pair` alone. It sends both numbers from the configured sender about 100 ms apart. A host interval of 250 ms or more fails this check. The interval runs from the first send request through the second send callback on the host. Packet arrival times at the Dongle-M are unknown.

Both short tests require two queued tickets. Every run also requires the correct input source, confirmed results and independent Live, scene and Live readings. A superseded scene does not qualify. The runner finishes any pending controller read before its final Live check. If both tickets and Live are confirmed, a missed scene or invalid timing still fails the test without repeating Live.

If Live is unconfirmed, the runner attempts recovery only while it can verify the original gateway session, configuration and cue assignments. Recovery requires a fresh Web ticket, a confirmed controller result and an independent Live reading. If that fails, verify Live manually. Remove temporary settings after testing. Repeat with the physical remote for Zigbee qualification.

When supported, the script also prints **Gateway ms** per completed ticket. The gateway starts its own timer at input receipt and stops after processing the cue. **Wait** covers time before the worker starts, **version** covers the HTTPS version request, and **socket** covers opening the authenticated WebSocket. The remainder includes controller checks, actions, readback and worker overhead. A reused connection can have zero connection costs. Timings are summed across controllers, kept in RAM and omitted for incomplete, invalid or out-of-range samples (65,535 ms or longer). They cannot establish physical light output or replace the separate A4-S samples.

## Acceptance before deployment

- Record ESP32 browser flash and stock restore, radio EZSP negotiation, join expiry, each assigned button input and the actual Ethernet/IP101 link and PoE-only boot. For E1743, confirm independent short On and Off cues, including after cold boot. Check that holding and releasing each button does not trigger a Zigbee cue.
- For the action-mapping candidate, check that a double tap fires only its assigned action and that alternating the rockers keeps press order. Verify a 20% timed fade, a combined Live and intensity change, and release of the intensity override in the PixLite status. Reconnect USB to check the saved actions, then repeat after a PoE-only cold boot.
- For device learning, pair two remotes. Learn the same command from each, give them different actions, and check each remote only runs its own action. Try hold and release on a remote with a direct Level Control binding. Verify a Learn capture and any radio retry leave playback unchanged, then save, reconnect USB and check the names and actions shown under Saved setup.
- Verify Learn with an existing cue assignment. Press each E1743 button during separate learning windows and confirm its action field is selected while the PixLite stays in its current mode. Verify cancellation and resume normal triggering after the window closes.
- Verify command acceptance and readback for File, Blank and Live, plus rejection of an unlisted sender, unassigned button, unknown file, certificate mismatch, wrong Operator password and an unavailable NTP server.
- Interrupt power during a profile change. Verify retained pairings and complete recovery. Confirm that an action with a lost reply is not repeated and older queued cues expire.
- Verify the closed network surface on the hardware. The bench image configures over USB and stores the Operator credential in ESP32 NVS. Physical access to the device and flash is within the bench trust boundary. Release qualification must decide flash encryption, recovery and browser provisioning together.
