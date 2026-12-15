# Initial installation

**Portworld YC-SM43P, hardware profile 395HSD, ESP32-S3, 4-inch 480 × 480.**
Check the model and variant on the hardware before choosing a package.

| Your panel | Installation path |
| --- | --- |
| Fresh from Portworld | [Check first-install availability](#fresh-from-portworld) before connecting USB. |
| Running a supported Advatek release | [Check for a browser USB update](#browser-usb-update) or review [Ethernet updates](updates.md). |
| Unable to start a confirmed release | Ask the release maintainer for exact-board recovery. Keep the original backup and the last reported status. |

## Fresh from Portworld

Choose **Factory Portworld firmware** in the Gateway installer. If first installation is pending, leave the original firmware installed. The signed updater requires a panel already running Advatek firmware.

First installation needs a backup of this panel and a unique device identity. Never use another panel's backup or identity.

The panel reserves two 5 MiB slots for firmware. The first installation puts the same signed version in both. Future updates reuse one slot and keep the working version in the other in case the update fails to start. Export cues and settings separately from **Backup**.

If verification fails, keep the last status and stop. If the panel reports missing recovery firmware, ask the release maintainer to check both boot slots before saving cues.

## Browser USB update

Use desktop Chrome or Edge with an approved package. The package must match the
bootloader, layout, application signing key and confirmed Advatek release
already on the panel. If the Gateway installer does not offer a matching release, keep the installed firmware.

1. Export the configuration in **Backup**. Keep the panel model and running release.
2. Unplug Ethernet and connect the panel directly to the computer with a USB data cable.
3. In the Gateway installer choose **Advatek firmware installed**, then **Check panel over USB**. Select the native USB serial port.
4. Choose **Install signed update** after the installer identifies the current release.
   Keep power and USB connected while it writes and reads back the inactive app.
5. Reconnect power. Check the running release, touchscreen and saved configuration.
   Continue with [Connect and configure](setup.md).

## After an update

If installation is interrupted, check the running release before trying
again. This updater retains the current confirmed app, identity and
configuration. Installing replaces the previous fallback app.

Keep the original firmware backup for this panel and its configuration export until you have
confirmed the running release, saved cues and network settings after restart.

Touch Panel uses ESP-IDF. Contact Trigger’s Arduino firmware and USB bundles
are for different hardware.
