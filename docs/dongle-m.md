# Set up a Dongle-M

Match **SONOFF Dongle-M with EFR32MG24**, SKU 6920075743227. Open the [Gateway installer](../installer/index.html#sonoff-dongle-m-mg24) in desktop Chrome or Edge.

- **Gateway already installed**. Choose **Set up an installed Dongle-M**. You can change cues without flashing.
- **First installation**. Keep a restorable copy of this unit's original ESP32 firmware. A factory install replaces settings and can clear the paired device list, even with extra whole-chip erase off. Have your switches ready to pair again. Disconnect PoE, connect a USB data cable and choose **Open USB installer**. If installation is unavailable, keep the existing firmware. Check the label and backup, select the CP210x serial adapter and leave the extra whole-chip erase unchecked. Keep USB connected until installation completes. Choose **Done** and continue to setup.

The Gateway installer updates the ESP32. For the separate radio and recovery steps use the [SONOFF guide](https://dongle.sonoff.tech/guide/dongle-m/running-tasmota-firmware-on-dongle-m/).

## Connect your PixLite

1. Connect Ethernet to the PixLite® Mk3 network. Keep USB connected to this computer.
2. In [Dongle-M setup](../installer/setup.html), select **Connect USB**. Wait for **Dongle-M connected over USB** and check **Saved setup**.
3. Under **Site time**, save a reachable NTP server. Wait for the clock to sync.
4. Under **PixLites**, choose the controller by name and address. Enter its Operator password and select **Load scenes and playlists**.

## Open the Ethernet workspace

On supported builds, leave USB connected for initial setup. In **Ethernet workspace**, enter and repeat a unique password, then select **Enable Ethernet access**. Once the Dongle-M has an address, open the IP link from a computer on the same trusted network. Sign in as **admin** with that password. Bookmark the address for later access without USB. Advatek Assistant is optional.

When the dashboard opens, return to the setup tab and choose **Disconnect USB**. This frees the serial port. Keep USB power connected unless the Ethernet port supplies PoE.

If the link is missing, check Ethernet and the assigned IP address. If the workspace option is unavailable, continue in USB setup. If another tab cannot open the USB port, choose **Disconnect USB** in the original setup tab and close any serial monitors.

## Assign the first cue

For a paired button, select **Find paired buttons**. For a new one, select **Pair a device**, follow its pairing instructions, then choose **Finish pairing**. Use **Set up** and **Learn state** where supported. Name each press, then choose its action.

For OSC, enable **OSC input** and enter the sender address and UDP port. Send `/pixlite/cue/1` for the first assignment. Confirm the address shown for each action. Zigbee pairing is optional for OSC.

Select **Save to Dongle-M**. Review the device names, assignments and target in **Saved setup**. Try a single press or message and check the result on the PixLite. A paired device can still be asleep or out of range.

## Check operation without USB

If you plan to use PoE, run this check while it is safe to change the lights. Save your settings and wait for any installation to finish.

1. Choose **Disconnect USB** and unplug USB. Unplug the Dongle-M's Ethernet cable, then reconnect it to a powered PoE port on the PixLite network.
2. Allow the gateway to start and synchronise its clock. Press the mapped button once. Check the expected scene or playlist on the PixLite.
3. If you assigned another button to **Return to Live**, press it and check that playback stops.

If nothing happens, reconnect USB and check **Saved setup**, the Ethernet address and **Site time**. Make sure the time server stays available when the setup computer is off. Check the controller's Operator password before pairing the button again.

## Back up and restore

Use **Backup** to export configuration before changing firmware. Keep the recovery image separately. Import settings as a draft, check the target and credentials, then save. Verify site time and tags separately. A configuration export cannot recreate radio pairing.
