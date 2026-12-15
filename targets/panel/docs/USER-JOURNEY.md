# Planned user journey

This describes intended behaviour. Panel installation files are not available yet. An offline browser mock demonstrates the interface.

## Set up the panel

1. Match the panel's exact model and revision to a supported release. If there is no match, stop at the hardware checklist.
2. Download the board-specific package and follow its illustrated flashing and recovery instructions. Do not guess Arduino board options from another project.
3. Power the panel using its documented method. On first boot, read the setup address on screen. Use Ethernet with DHCP and read the assigned numeric address; wired recovery remains board-dependent. Wi-Fi and Bluetooth stay disabled.
4. Open the Ethernet setup address using the device-specific administrator credential and open the local browser interface. Set the web administrator credential, panel name and Ethernet profile.
5. Apply networking, reconnect using the numeric address displayed by the panel, and use its local hostname where supported.

## Change the network later

Automatic DHCP with AutoIP fallback is the default. On the touchscreen, open **More > Admin settings > Network settings**, enter the admin code displayed on the unlocked panel (or your configured replacement), select Static IP, and enter IP/subnet using the keypad. Apply, then Keep settings within 120 seconds. Cancel or timeout restores the previous profile. Change the admin code in the web Network page.

Open **Network** in the browser whenever the panel needs to move networks or change address. Enter the admin passcode to unlock these settings, then edit Ethernet DHCP/static IPv4, subnet mask, gateway, DNS or hostname. These settings configure the panel itself. The admin code is independent of the touchscreen unlock code; the network session locks after five minutes of inactivity or on reload.

Choose **Apply network settings**, reconnect using the address displayed on the panel, and choose **Keep these settings**. If the new connection fails or confirmation expires, the planned behaviour is to restore the previous profile. Physical recovery provides another setup route if that network is unavailable. See [network configuration](NETWORK.md) for the complete flow. Reflashing is not required.

## Add PixLites and controls

1. Open PixLites and choose Find devices. Discovery lists candidates; it does not adopt them or alter their network settings.
2. Select each intended PixLite Mk3, assign a useful name and enter its Operator credentials where required. Manual IP entry is available when discovery cannot cross the network topology.
3. Read the controller's status and scene/playlist list. Resolve missing microSD, authentication or media errors before assigning cues.
4. Create cue buttons with a label, icon, colour and target. Choose media already on the target and select Play once or Loop.
5. For a group cue, map an action to each member explicitly. Files with similar names on different devices are not assumed to contain the same show.
6. Arrange up to six cues per page and check the 480 × 480 preview. Save to panel. Saving never triggers a cue.
7. Make an explicit bench test when outputs can be observed. Check the per-device result and readback. A preview cannot verify lighting output.

## Everyday use

Use **Protected actions** to require confirmation for selected commands or scene/playlist files, or enable a custom prompt on an individual cue in **Panel pages**. Operators must confirm within 30 seconds. A cancelled or expired prompt sends nothing. Use **Display > Interface colour palette** to upload a local JSON palette, preview it and save. Factory defaults use Advatek orange. See [protected actions and palettes](PROTECTED-ACTIONS-AND-PALETTES.md).

Tap cues on the panel. Devices appears only when multiple controllers are configured. One controller is selected automatically. For multiple controllers, choose an individual or a web-configured saved selection before operating it. Discovery and most setup stay in the web interface; More > Admin settings and More > Admin settings > Network settings are the admin-gated setup exceptions. Control screens do not scroll; long results, confirmations and monitoring use paging. Use Intensity to adjust Pixels or a supported Aux output. **Release override** returns intensity control according to PixLite's programmed-intensity rules; it is distinct from **Return to Live**, which changes playback mode. **Blank outputs** is another separate action.

When a controller stops responding, hold the last confirmed status for three seconds, then show Reconnecting. If failures continue, show Offline at 15 seconds from first loss. Clear the warning only after two seconds of stable responses. Keep its saved setup and cached media even through a long interruption. Commands to affected targets pause immediately; other controllers remain usable. The display labels last-known observations and age. Work that expires is discarded. Reconnecting never replays a past cue. A group can succeed on some devices and fail on others; open the group result to see which need attention.

When a refreshed file list confirms a scene or playlist was deleted, its cue disappears from the operator grid and the file disappears from media selection. The web editor retains its mapping with a missing-file explanation. Connection errors and missing cards do not count as deletion. See [connection and media behaviour](CONNECTION-AND-MEDIA.md).

## Back up and recover

Export a redacted configuration backup after setup. Backups retain layouts, target identities and mappings, and omit PixLite/web credentials and both admin and touchscreen passcode verifiers; wireless profiles are not retained. Import validates the file before saving; missing secrets require re-entry on another panel.

The physical recovery method and setup timeout will be documented only after the board is verified. Recovery must not send playback or intensity commands. Rebooting or factory resetting the panel must not reset or blank PixLites implicitly.
