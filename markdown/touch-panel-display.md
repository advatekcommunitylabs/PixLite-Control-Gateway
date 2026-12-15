# Display and access

## Brightness and sleep

Open **Admin settings > Display** on the panel. Dragging brightness previews
the change immediately. **Save** stores it; **Back** restores the saved value.

Choose the idle/sleep settings for the venue. The first touch on the wake screen
only wakes it and must not trigger the cue beneath it. Screen lock is separate
from sleep and uses its own code.

## Screensaver

On the touchscreen, go to **Admin settings > Sleep screen**. Choose **Labs
default** for the Labs icon, **Blank** for a black screen, or **Custom image**
to use your uploaded artwork. Select **Save screensaver**.

Upload, preview or remove artwork in **Display > Screensaver** in the web
interface. Use a static PNG, JPEG or WebP, up to **256 KiB** and **2048 × 2048
pixels**. The image is centred in a black 480 × 480 frame. Select **Save
screensaver** when the preview is ready.

Factory reset keeps the selected screensaver and stored image. To clear the
image, select **Remove image** and save. Removing the active custom image
switches to Blank.

## Accent colour

In web **Display > Global interface accent**, choose a colour, then use
**Draft preview** to review it. **Save changes** applies it to the web interface
and touchscreen. The panel's **Admin settings > Accent colour** also offers
presets, including Blue; **Save display settings** applies the choice.

Fixed cue colours and lighting colour values stay unchanged. **Restore Advatek
orange**, then save, returns the default accent. The setting is included in
configuration backups and returns to orange after factory reset.

This is an uninstalled candidate. Non-default accents require compatible
recovery firmware as well as the new application firmware.

## Custom logo

In web **Display**, upload a static PNG or WebP no larger than **240 × 64 pixels**
and **32 KiB**. Transparent backgrounds usually fit best. The converted image
must also fit **16 KiB**; simplify detailed artwork if it is rejected.

Review the logo, then select **Save logo**. It appears above web sign-in and
in the touchscreen Cues header. Other screens keep Advatek branding.
**Restore Advatek logo**, then **Save logo**, removes it. Logo changes save
separately from settings. Keep the original image; configuration backups exclude it.

This feature is an uninstalled firmware candidate pending physical acceptance.

## Access codes

| Code | Purpose |
| --- | --- |
| Local admin, factory **000000** | Touchscreen administration |
| Hardware-specific web access code | Web configuration |
| Optional screen-lock code | Unlock everyday controls |

Read the factory web code using **Web access code** or **Configure in browser**.
It is based on the Ethernet MAC. Custom codes are not revealed.
Changing firmware does not reset a saved custom code.

## Language

The web header offers **English (US)**, **Français (Beta)** and **Español (Beta)**.
On candidate 88, open touchscreen **Admin settings > Language**, select one
language and press **Save**. **Cancel** keeps the current language. The browser
header preference stays independent; the panel preview follows the saved panel
language. Controller names and cue labels keep the text you enter.

This candidate is uninstalled. Non-default languages require compatible
recovery firmware; physical layout and keyboard checks remain pending.

Next: [Maintenance](maintenance.md).
