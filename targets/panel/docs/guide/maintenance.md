# Maintenance

## Network settings

Use **Network** in web configuration or **Admin settings > Network settings**
on the touchscreen. Web and local administration use different codes.

1. Choose automatic addressing or enter the intended static IP and subnet.
2. Choose **Apply**.
3. Reconnect at the address shown on the panel within **120 seconds**.
4. In the web editor, choose **Read Ethernet status**, check the candidate,
   then **Keep settings** and read status again.

If you cannot reconnect and confirm, the previous confirmed settings return.
If the outcome is uncertain, read status before another Apply.

![Network editor with illustrative Ethernet settings.](../assets/guide/web-network.png)

## Advatek Assistant discovery

Signed development builds without an allocated ADAR identity enable A4-S
compatibility by default. In **Network**, read Ethernet status and use
**Advatek Assistant discovery** to change visibility or the advertised name.

Compatibility mode advertises the panel's own MAC as an A4-S and permits
unauthenticated ADAR IP changes on its Ethernet network. It does not make the
panel a PixLite or enable PixLite firmware recovery. Disable it where unsuitable.
Actual Assistant discovery and IP-change acceptance remain pending.
The discovery policy is not included in cue-profile exports.

## Backup and recovery

Use **Backup > Export configuration** before major changes. Credentials and
the separate custom logo are excluded. Keep the original logo file. Import a backup, review it, then save; apply network changes separately.

The next firmware candidate adds **Admin settings > Factory reset** on the
touchscreen. Sign in, read the warning, tick the acknowledgement and confirm
within 30 seconds. Cancel leaves settings unchanged.

Reset clears saved controllers, groups, cues, display/network preferences, custom logo and
panel access codes, then restarts in setup. Local Admin returns to **000000**;
web access returns to the hardware-specific default. Firmware and device
identity stay intact. PixLite playback and files are not changed.

This native flow has offline verification only and is not yet installed or
physically accepted. Export a backup first. Forgotten-code recovery still
needs a separate release-specific procedure.

Use [Later updates](updates.md) for signed application updates and
[Initial installation](installation.md) for the proposed USB installer.

Next: [Later updates](updates.md).
