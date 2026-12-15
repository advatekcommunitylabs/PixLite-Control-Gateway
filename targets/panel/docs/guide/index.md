# PixLite® Mk3 Touch Panel guide

For the **Portworld YC-SM43P**, an **ESP32-S3, 4-inch, 480 × 480 Ethernet
touchscreen**. Use its local web interface to arrange lighting controls.

> **Community beta candidate guide.** Candidate 103 is available for colleague testing on a supported bench panel.
> Live controller verification and hardware acceptance are pending. Example images show simulated devices.

## Start here

| Step | Read |
| --- | --- |
| 1. Confirm the exact hardware | [Hardware and ordering](hardware.md) |
| 2. Connect by USB | [Fresh from Portworld](installation.md#fresh-from-portworld) for first install, or [Browser USB update](installation.md#browser-usb-update) for an existing Advatek panel |
| 3. Open web setup and verify controllers | [Connect and configure](setup.md) |
| 4. Create your own pages and cues | [Arrange pages and cues](panel-setup.md) |
| 5. Set brightness and access | [Display and access](display.md) |
| 6. Use the panel | [Everyday operation](operation.md) |

For later changes, see [Maintenance](maintenance.md),
[Later updates](updates.md) and [Troubleshooting](troubleshooting.md).
You can [try the preview](preview.md) without hardware.

## Before commissioning

Prepare scenes and playlists on each **PixLite's microSD card** using SHOWTime.
Verify each saved controller before assigning its media. A failed read is not
an empty catalogue.

Start with no example cues. Add only the controls the venue needs, preview them,
then save. Saving or browsing must not play lighting. Group commands are sent
separately and do not guarantee synchronized playback.

![Example touchscreen with simulated venue cue buttons.](../assets/guide/panel-cues.png)

Choose **Print / Save PDF** or **Download Markdown** to keep a copy of any page.
