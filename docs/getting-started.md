# Get started with PixLite® Control Gateway

Check the full model name and board profile on the label. If Gateway is already running, you can change cues without reinstalling.

![The SONOFF Dongle-M uses an EFR32MG24 radio and the Portworld YC-SM43P uses the 395HSD profile. The compact Waveshare ESP32-S3-ETH has direct GPIO inputs. The ESP32-S3-ETH-8DI-8RO has eight isolated inputs.](assets/hardware-guide.png)

## Installation routes

Only the **SONOFF Dongle-M with EFR32MG24** has a browser installer. Keep the existing firmware on other boards while their browser installers are pending.

### Zigbee and OSC gateway

[Install on a Dongle-M](https://advatekcommunitylabs.github.io/PixLite-Control-Gateway/install/?board=sonoff-dongle-m-mg24#flash) in desktop Chrome or Edge. The browser [saves a recovery copy](dongle-m.md#save-a-recovery-copy) before it installs the firmware. Installation replaces ESP32 settings and can clear pairings. For an existing Gateway, [configure over USB](https://advatekcommunitylabs.github.io/PixLite-Control-Gateway/install/setup.html) without reinstalling.

### Touch Panel

Check for **Portworld YC-SM43P, 395HSD**. A signed update requires a supported Advatek installation. For an installed panel, use **More > Admin settings > Network settings** on the touchscreen to set the IP address.

[Touch Panel installation and recovery](../targets/panel/docs/guide/installation.md) · [Connect and configure the panel](../targets/panel/docs/guide/setup.md)

### Contact Trigger

The Waveshare boards use different inputs. Match the Arduino package to the full model name, including the corresponding PoE variant.

- [Compact ESP32-S3-ETH Arduino download](https://github.com/advatekcommunitylabs/PixLite-Mk3-Contact-Trigger/releases/download/v1.0.0-beta.6/AdvatekTrigger-Waveshare-ESP32-S3-ETH.zip)
- [Industrial ESP32-S3-ETH-8DI-8RO Arduino download](https://github.com/advatekcommunitylabs/PixLite-Mk3-Contact-Trigger/releases/download/v1.0.0-beta.6/AdvatekTrigger-Waveshare-ESP32-S3-ETH-8DI-8RO.zip)

[Illustrated Arduino upload guide](https://advatekcommunitylabs.github.io/PixLite-Mk3-Contact-Trigger/flashing-with-arduino.html) · [Configure an installed Contact Trigger](https://advatekcommunitylabs.github.io/PixLite-Mk3-Contact-Trigger/user-guide.html)

## Try one input

1. Start a scene from the PixLite® Mk3 to check the file plays.
2. Assign that file to one button, contact or tile. For OSC on the Dongle-M or Touch Panel, allow the sender and assign `/pixlite/cue/1`.
3. Trigger the cue and check playback on the controller. Use **Return to Live** to hand control back to a lighting desk or **Blank outputs** for darkness.

## Back up a configured device

Export settings before updating. Keep credentials and original firmware separately. [Check what the backup includes](configuration-backups.md).

- [Dongle-M](dongle-m.md#back-up-and-restore) and [Touch Panel](../targets/panel/docs/guide/maintenance.md) use **Backup > Export configuration**. Review the imported draft before saving.
- [Contact Trigger](https://advatekcommunitylabs.github.io/PixLite-Mk3-Contact-Trigger/user-guide.html#back-up-the-setup) uses **Backup and recovery > Export redacted backup**. Restore to the matching board.

## If the first cue does not run

- **USB unavailable.** Use a data cable and desktop Chrome or Edge. Close other serial tools. For Windows Code 28 on `10C4:EA60`, install the [Silicon Labs CP210x driver](https://www.silabs.com/software-and-tools/usb-to-uart-bridge-vcp-drivers).
- **Waiting for site time.** Check that the Dongle-M can reach its NTP server after a restart.
- **Playback fails.** Check the assigned input, controller and filename. Dongle-M requires Operator authentication enabled on the PixLite and the matching password in setup.
- **Save unconfirmed.** Reconnect and read back the assignment before retrying.
- **Panel requests recovery firmware.** Both boot slots must be ready. Ask the maintainer to [check recovery](../targets/panel/docs/guide/installation.md) before saving again.
