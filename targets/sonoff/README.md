# SONOFF Dongle-M engineering guide

For normal setup, use the [Dongle-M guide](../../docs/dongle-m.md). This target requires the ESP32 and EFR32MG24 variant, SKU 6920075743227. Keep the MG24 in Zigbee Coordinator NCP mode at 115200 baud.

[Hardware specification](https://dongle.sonoff.tech/guide/dongle-m/hardware-specification-dongle-m/) · [SONOFF pinout and firmware](https://dongle.sonoff.tech/guide/dongle-m/running-tasmota-firmware-on-dongle-m/) · [Tested builds](../../docs/gateway-implementation.md)

## Build locally

Use Python 3 and PlatformIO Core from the repository root. Start with fresh Tasmota and cJSON directories. Replace the example certificate path with your approved Advatek public device root if needed. The preparation script checks the revisions and certificate fingerprint.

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

Stop on any failure. An old recovery binary can hide a failed Safeboot build. The recovery image excludes LittleFS and the cue store. At 115200 baud it prints `PixLite Gateway USB recovery` and leaves networking and Zigbee idle.

Retain the prepared source, licences and build inputs. Review radio compliance for the modified unit before distribution. Follow the [installer checklist](../../installer/README.md#prepare-a-dongle-m-candidate) to package and verify both images.

## Bench commissioning

1. Keep a [verified stock backup](../../docs/dongle-m.md#before-you-install). Connect USB and site Ethernet. Save a reachable NTP server and wait for time sync.
2. Select the PixLite by name and address, confirm its MAC, enter the Operator password and load its media.
3. Assign one Zigbee press or allow one OSC sender and map `/pixlite/cue/1`. Check **Saved setup**, trigger the input and confirm the result on the controller.

### Learn a device's states

Choose **Pair a device** or **Find paired buttons**. Under **Set up**, name the device, select **Learn state** and make one press. For a release, hold the rocker before starting Learn. Assign the action, save and check it against the correct device.

A USB profile supports four learned devices and eight states for one PixLite. Use one setup method per device. Group-only messages and sensor reports need separate support.

- [IKEA E1743](https://www.ikea.com/us/en/manuals/tradfri-wireless-dimmer__AA-2173011-1_pub.pdf) resets its pairing with four pairing-button presses in five seconds. Test short On and Off separately.
- [SONOFF SNZB-01P](https://support.sonoff.tech/snzb-01p-usermanual/) enters pairing when you hold the recessed button for five seconds. Verify each gesture before use.

### Map intensity and double taps

In **Original button setup**, an assigned IKEA double tap delays the single tap for 350 ms. Test both. Linked intensity follows acknowledged playback. Verify fades after they finish. **Return to Live** changes playback, while **Release intensity override** restores live intensity control.

### Ethernet workspace

Use a trusted, isolated LAN. Access is off by default. Set a unique password over USB. HTTP Digest on port 80 leaves traffic unencrypted. Never forward the port.

Add controllers under **Additional PixLites**. Create a cue with one action per controller. Check each result under **Watch cues**. A completed row can report a failure.

**Allow IP changes from network tools** opens a permission window without password authentication. It closes on the first verified change, after five minutes, at reboot or when cleared.

### Back up and restore setup

USB export omits additional PixLites, Ethernet cues, workspace password and credentials. Record those separately. [Import to draft](../../docs/dongle-m.md#back-up-and-restore), check the target and re-enter credentials. Save the cues, site time and tags separately. Re-pair devices after a coordinator reset.

### Python USB setup

On USB serial at 115200 baud, set `NtpServer1 <site hostname or IPv4 address>`. For Zigbee use `ZbPermitJoin 1`, pair the remote, then send `ZbPermitJoin 0`. Use `ZbStatus` to find the button's short address, then `ZbStatus2 0x1234` with that address to get its full IEEE address. Close the terminal before opening the Python tool.

Install `pyserial` in a local Python environment. Copy [`profile.example.json`](profile.example.json) into `private/` and fill in the gateway profile without credentials. Run the first command below to save, using your device's USB serial port. Enter the PixLite Operator password at the prompt. Run the second command to read status.

```powershell
python tools/configure_sonoff.py --port COM8 --profile private/gateway.json
python tools/configure_sonoff.py --port COM8
```

## Overlapping cues

The gateway runs one saved cue at a time, with four waiting slots and a 15-second start deadline. New playback can supersede waiting playback for the same controller and skip its linked intensity. Check each target before retrying.

Allow 250 ms between repeats of the same OSC number and at most two mapped requests per 500 ms. Use one cue for several controllers. Start times may differ.

## Isolated A4-S bench check

Rehearse with `node tests/sonoff-a4-loopback.mjs` first. Use Python, Edge and the panel Playwright dependency.

**These commands change real playback.** Use an authorised, isolated A4-S Mk3 with API v1.9, in Live with no show running. Check site time, workspace access, local Administrator read access and Operator credentials. Save only **A4 Ember** (loop the test scene) and **A4 Live** (return to Live) on the primary controller. Omit fades, intensity and peers.

Supply the workspace password on standard input and the MAC as 12 uppercase hex digits. For OSC, allow the test sender and assign Ember to 1 and Live to 2.

```text
node tests/sonoff-a4-bench.mjs --run-isolated-a4 <gateway-ip> <controller-ip> <mac> <scene.scn> [--osc-live] [--rapid]
node tests/sonoff-a4-bench.mjs --run-isolated-a4 <gateway-ip> <controller-ip> <mac> <scene.scn> --osc-pair
```

Confirm playback and the return to Live independently. If recovery fails, verify Live manually. Remove temporary assignments.

## Acceptance before deployment

- Verify pairing expiry, independent remotes, cancellation and Learn without unintended playback. Repeat after a PoE cold start.
- Test File, Blank, Live, fades and intensity release. Reject unknown media, unauthorised senders, certificate mismatches and invalid credentials.
- Check time loss, power interruption, stale requests and lost replies. Confirm no repeated actions.
- Complete the [six installer checks](../../installer/README.md#prepare-a-dongle-m-candidate). Review physical access, credential storage and recovery before distribution.

[Detailed bench procedures and earlier firmware behaviour](https://github.com/advatekcommunitylabs/PixLite-Control-Gateway/blob/5ea2b778fe9a9e6d2f495f56b9c706a3c87cce82/targets/sonoff/README.md)
