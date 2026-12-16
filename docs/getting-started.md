# Get started with PixLite® Control Gateway

Find your device below and check the full model name on its label. The two Waveshare boards use different firmware. For the Touch Panel, check the board profile too. If browser installation is pending for your device, keep its current firmware.

![The SONOFF Dongle-M uses an EFR32MG24 radio and the Portworld YC-SM43P uses the 395HSD profile. The compact Waveshare ESP32-S3-ETH has direct GPIO inputs. The ESP32-S3-ETH-8DI-8RO has eight isolated inputs.](assets/hardware-guide.png)

## Installation routes

Browser installation is open for **SONOFF Dongle-M (EFR32MG24)** only. Read the [backup instructions](dongle-m.md#before-you-install), then choose **Open USB installer** on the [shared flashing page](../installer/index.html). If Gateway is already installed, go straight to [USB setup](../installer/setup.html).

Touch Panel and both Waveshare models are pending browser qualification. Keep your current firmware. The guides below describe the separate routes for each board.

### Touch Panel

Match **Portworld YC-SM43P** and the **395HSD** board profile. The installer shows which packages are available. If your update is pending, keep your current firmware.

- **Already running a supported Advatek release.** Export the configuration under **Backup** and choose **Advatek firmware installed**. Follow the power and USB instructions, then choose **Check panel over USB** and **Install signed update**.
- **Fresh from Portworld.** Choose **Factory Portworld firmware** to check first-install availability. A signed update for an existing panel cannot install a new one.

After the first USB installation, reconnect Ethernet. You can set the panel’s IP address directly on the touchscreen under **More > Admin settings > Network settings**, even before you can reach its web page. Use **PixLites** and **Configure cues** in the same Admin menu for local setup, or open the displayed address in a browser for the full workspace.

[Touch Panel installation and recovery](../targets/panel/docs/guide/installation.md) · [Connect and configure the panel](../targets/panel/docs/guide/setup.md)

### Contact Trigger

Use the prepared download that matches your board. Each package also covers its matching PoE variant.

- [Compact ESP32-S3-ETH Arduino download](https://github.com/advatekcommunitylabs/PixLite-Mk3-Contact-Trigger/releases/download/v1.0.0-beta.6/AdvatekTrigger-Waveshare-ESP32-S3-ETH.zip)
- [Industrial ESP32-S3-ETH-8DI-8RO Arduino download](https://github.com/advatekcommunitylabs/PixLite-Mk3-Contact-Trigger/releases/download/v1.0.0-beta.6/AdvatekTrigger-Waveshare-ESP32-S3-ETH-8DI-8RO.zip)

Open the prepared sketch in Arduino IDE, select the board settings in the illustrated guide and click **Upload**. The guide covers the first-time installation of Arduino IDE and its board package. Browser installation is pending physical qualification for each board. [Illustrated Arduino upload guide](https://advatekcommunitylabs.github.io/PixLite-Mk3-Contact-Trigger/flashing-with-arduino.html) · [Configure an installed Contact Trigger](https://advatekcommunitylabs.github.io/PixLite-Mk3-Contact-Trigger/user-guide.html)

### Zigbee and OSC gateway

Match **SONOFF Dongle-M** with the **EFR32MG24** radio. A factory flash replaces the ESP32 settings. Keep a same-unit stock recovery image and export existing settings first. If installation is pending, leave the firmware in place.

For an installed Gateway, choose **Set up an installed Dongle-M**. Connect USB and Ethernet, select **Connect USB**, then wait for **Dongle-M connected over USB**. Check site time and review **Saved setup** before making changes. [Dongle-M setup](dongle-m.md)

## Try one input

1. Put a known scene or playlist on your PixLite® Mk3 and confirm you can start it from the controller.
2. Use the hardware guide to connect your input and choose that controller and file. On the Dongle-M, set site NTP and choose a paired button and learn its press, or enter the OSC sender’s IP address.
3. Activate the selected input once and check the controller’s playback state. Start with one button, contact or tile before assigning the rest.

For example, map **On** to a scene and **Off** to **Return to Live**. Use **Blank outputs** if you want darkness instead. On both devices, a configured OSC sender can trigger the first numbered cue at `/pixlite/cue/1` over Ethernet. Check the cue assignment on each device first.

## Back up a configured device

Export a JSON file after commissioning and before updating or replacing hardware. Use the restore controls for the same board and keep passwords in your usual secure store. The file identifies the exact board and groups its settings by purpose. [Configuration backup format](configuration-backups.md)

| Device | Export and restore |
| --- | --- |
| Touch Panel | In the signed-in workspace, choose **Backup > Export configuration**. **Import to draft** lets you review the imported settings before saving. [Touch Panel backup guide](../targets/panel/docs/guide/maintenance.md) |
| Waveshare Contact Trigger | In the device web interface, go to **Backup and recovery > Export redacted backup**. Use the same section to restore to the matching Waveshare board. [Contact Trigger backup guide](https://advatekcommunitylabs.github.io/PixLite-Mk3-Contact-Trigger/user-guide.html#back-up-the-setup) |
| SONOFF Dongle-M | Connect USB in the setup page and choose **Backup > Export configuration**. Import to review the saved cues, then apply cues, site time and tags with their respective controls. [Dongle-M backup guide](dongle-m.md#back-up-and-restore) |

## If the first cue does not run

- **Board pending in the shared installer.** Use the available route for your exact model above.
- **Windows sees the Dongle-M without a COM port.** In Device Manager, check whether **SONOFF Dongle Max MG24** reports Code 28. Install the signed Silicon Labs CP210x Virtual COM Port driver for USB ID `10C4:EA60`, then check for a COM port before opening USB setup. [Silicon Labs CP210x drivers](https://www.silabs.com/software-and-tools/usb-to-uart-bridge-vcp-drivers)
- **USB setup cannot open the Dongle-M.** Use a data-capable USB cable and close other serial tools. Use desktop Chrome or Edge. Check **USB port missing?** for driver help.
- **“Waiting for site time.”** Make the configured site NTP server reachable, then trigger the cue again after the gateway syncs. It retries the time server automatically.
- **A scene or playlist fails to start.** Check the selected controller, Operator credential and exact filename on the PixLite® Mk3. Verify the input is assigned to that cue.
- **Touch Panel says compatible recovery firmware is required.** An older installation can start with only one confirmed boot slot. Cue settings stay blocked until both firmware slots are ready. Ask the Touch Panel release maintainer to check the recovery state before retrying the save. [Touch Panel installation and recovery](../targets/panel/docs/guide/installation.md)
- **A Dongle-M cue is rejected on a controller without an Operator password.** The gateway requires Operator authentication. Enable it through the PixLite® Mk3 interface as part of commissioning, then save the matching password through Dongle-M USB setup.
- **Save unconfirmed.** Reconnect USB and check status. Verify the intended cue on your test setup before saving the full profile again.

## Detailed guides

- **Touch Panel.** [Identify and connect hardware](../targets/panel/docs/guide/hardware.md), [arrange cue buttons](../targets/panel/docs/guide/panel-setup.md), [operate the panel](../targets/panel/docs/guide/operation.md), [maintain it](../targets/panel/docs/guide/maintenance.md), or [update the firmware](../targets/panel/docs/guide/updates.md).
- **Contact Trigger.** [Hardware and wiring](https://advatekcommunitylabs.github.io/PixLite-Mk3-Contact-Trigger/hardware.html) and [software user guide](https://advatekcommunitylabs.github.io/PixLite-Mk3-Contact-Trigger/user-guide.html).
- **Zigbee and OSC.** [Dongle-M setup and OSC addresses](dongle-m.md#assign-the-first-cue).
