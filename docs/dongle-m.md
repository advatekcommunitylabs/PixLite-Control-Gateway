# Set up a Dongle-M

Match **SONOFF Dongle-M with EFR32MG24**, SKU 6920075743227. Open the [Gateway installer](https://advatekcommunitylabs.github.io/PixLite-Control-Gateway/install/?board=sonoff-dongle-m-mg24#flash) in desktop Chrome or Edge.

**Gateway already installed?** Open [USB setup](https://advatekcommunitylabs.github.io/PixLite-Control-Gateway/install/setup.html) to change cues without reinstalling.

## Before you install

The factory install replaces ESP32 settings and can clear pairings. It leaves the MG24 radio firmware in place. Check the radio is running Zigbee Coordinator NCP using the [SONOFF guide](https://dongle.sonoff.tech/guide/dongle-m/running-tasmota-firmware-on-dongle-m/). Stop if the model or radio mode differs.

## Save a recovery copy

**Allow 10 to 15 minutes for the backup and a few more minutes for installation.** Keep the tab visible and your computer awake. The estimate adjusts to the USB speed after the first MiB. A full progress bar means the read has finished. Wait for the final check, then choose **Save backup**.

You can do this in desktop Chrome or Edge. No software installation or command line is needed. The copy contains the ESP32 firmware and private settings, which may include passwords. It does not include the separate MG24 radio firmware. A settings export alone cannot restore the original firmware.

1. Open the [Gateway installer](https://advatekcommunitylabs.github.io/PixLite-Control-Gateway/install/?board=sonoff-dongle-m-mg24#flash).
2. Unplug Ethernet (PoE) from the Dongle-M and connect a USB data cable directly to your computer. Close any other serial tools or USB setup tabs.
3. Check the MG24 label, tick the box and choose **Connect and back up**. Select **Silicon Labs CP210x**. The dongle will restart. Keep USB connected while the browser reads and checks the entire 16 MiB.
4. Choose **Save backup**. Keep the suggested filename and save in a private folder on this computer. Wait for **Saved and verified 16 MiB**. The browser reads the saved file back before offering installation. The installer never uploads the backup.

A file labelled **sonoff** captures the supported SONOFF firmware on this unit. A **gateway** file captures an already installed Gateway. Keep the original SONOFF copy separately. Only use recovery files with the unit they came from.

If saving is cancelled, choose **Save backup** again. If USB disconnects, reconnect and start a fresh backup. If the hardware or firmware is unrecognised, leave the current firmware in place. If no local file picker is available, open the page in a full desktop Chrome or Edge tab.

## Install Gateway

1. Keep the same USB cable connected and Ethernet unplugged. Confirm you have the original backup and understand that installation replaces settings.
2. Choose **Install Gateway**. Leave optional whole-chip erase unchecked. Keep USB connected until installation completes.
3. Select **Done**, then **Continue to Dongle-M setup**.

## Connect your PixLite

1. Connect Ethernet to the PixLite® Mk3 network. Keep USB connected to this computer.
2. In [Dongle-M setup](https://advatekcommunitylabs.github.io/PixLite-Control-Gateway/install/setup.html), select **Connect USB**. Wait for **Dongle-M connected over USB** and check **Saved setup**.
3. Under **Site time**, save a reachable NTP server. Wait for the clock to sync.
4. Under **PixLites**, choose the controller by name and address. Enter its Operator password and select **Load scenes and playlists**.

## Open the Ethernet workspace

Ethernet access is optional and off by default. Use it only on a trusted network. The dashboard uses HTTP, so network traffic is unencrypted.

1. Leave USB connected. In **Ethernet workspace**, enter a unique admin password twice. Use 15 to 96 printable ASCII characters. Several unrelated words with spaces work well. Keep your PixLite Operator password separate.
2. Choose **Enable Ethernet access**. Once the Dongle-M has an address, open the IP link and sign in as **admin**. Bookmark the address for later access without USB. Advatek Assistant is optional.
3. When the dashboard opens, return to the setup tab and choose **Disconnect USB**. This frees the serial port. Keep USB power connected unless the Ethernet port supplies PoE.

If you forget the password, reconnect USB and use **Change password**. You can also disable Ethernet access here.

If the link is missing, check Ethernet and the assigned IP address. If the workspace option is unavailable, continue in USB setup. If another tab cannot open the USB port, choose **Disconnect USB** in the original setup tab and close any serial monitors.

## Assign the first cue

For a paired button, select **Find paired buttons**. For a new one, select **Pair a device**, follow its pairing instructions, then choose **Finish pairing**. Use **Set up** and **Learn a press** where supported. Give each press a name and choose an action. A learned press with **No action** does not run a cue.

For OSC, enable **OSC input** and enter the sender address and UDP port. Send `/pixlite/cue/1` for the first assignment. Confirm the address shown for each action. Zigbee pairing is optional for OSC.

Select **Save to Dongle-M**. Review the device names, assignments and target in **Saved setup**. Try a single press or message and check the result on the PixLite. A paired device can still be asleep or out of range.

## Check operation without USB

If you plan to use PoE, run this check while it is safe to change the lights. Save your settings and wait for any installation to finish.

1. Choose **Disconnect USB** and unplug USB. Unplug the Dongle-M's Ethernet cable, then reconnect it to a powered PoE port on the PixLite network.
2. Allow the gateway to start and synchronise its clock. Press the mapped button once. Check the expected scene or playlist on the PixLite.
3. If you assigned another button to **Return to Live**, press it and check that playback stops.

If nothing happens, reconnect USB and check **Saved setup**, the Ethernet address and **Site time**. Make sure the time server stays available when the setup computer is off. Check the controller's Operator password before pairing the button again.

## Back up and restore

In USB setup, choose **Backup > Export configuration** to save a **JSON file** with the main PixLite mappings, site time and supported Assistant tags. Record extra PixLites and Ethernet workspace cues separately before reinstalling. The export also excludes passwords, network settings and Zigbee pairings. Import the file as a draft and review it before saving. Save site time and tags separately.

Keep the original **16 MiB SONOFF recovery file (.bin)** private and with the same unit. USB setup cannot restore firmware from a .bin file. A backup made after installing Gateway contains Gateway firmware.
