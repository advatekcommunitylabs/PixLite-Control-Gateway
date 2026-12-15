# Connect and configure
Use isolated, trusted Ethernet for this beta. The panel workspace uses HTTP
port 80. Rotate the initial web access code before regular use. Default
Assistant discovery compatibility permits local ADAR address changes without
the web code. Disable it in **Network** if Assistant address changes are unnecessary.


## 1. Check the panel address

After the first USB installation, connect the panel and PixLites to the same
Ethernet network. The setup screen shows the panel's address. If the address
is suitable, leave automatic addressing enabled.

To change the panel's own address without a computer, use the touchscreen.

1. Open **More > Admin settings** and enter the local Admin code.
2. Choose **Network settings**. Select **Automatic (DHCP / AutoIP)** or
   **Static IPv4**. For a static address, enter the IP address and subnet
   mask allocated to the panel, plus gateway and DNS if needed.
3. Tap **Apply network**. Check the new address and tap **Keep settings**
   before the timer expires. Choose **Roll back** to restore the previous
   settings. If you started the change in the browser, confirm it there.

For local setup, use **PixLites** and **Configure cues** under **Admin settings**.
For the full workspace, open the displayed **http://** address on a computer
on the same network. Without DHCP, the panel can use AutoIP. The computer
needs an address on the same subnet to reach it.

## 2. Use the correct code

| Access | Factory default |
| --- | --- |
| Local touchscreen **Admin settings** | **000000**, six zeros |
| Web configuration | Hardware-specific code derived from the Ethernet MAC, shown by **Web access code** |
| Optional screen lock | Separately configured |

The factory web code is the full 12 hexadecimal MAC characters without
separators. It is predictable from the device identity, not a secret random
password. Change it for the installation. Saved custom codes are preserved
across updates and are not displayed.

## 3. Add and verify controllers

1. Open **PixLites**, find the controllers and add the intended ones to the draft.
2. Check their identities and give them useful names, such as **Reception**.
3. Choose **Save changes**.
4. Verify each saved controller with its required Operator credentials.
5. Controller API transport defaults to **HTTP**. It needs no clock setup.
   Use it on a trusted network because traffic is unencrypted.

To change transport or enable time sync, use **Network > Network services >
Refresh**, edit and Save. On the touchscreen, use **Admin settings > Network
settings > Services**. **NTP is off by default**. Enabling it uses your chosen
server after wired networking is ready, including after reboot. DNS names need
working DNS; an isolated installation can use a reachable local time server.

Optional **HTTPS** requires approved controller trust and a valid panel clock.
Use NTP or **Network > Read Ethernet status > Set panel clock from this computer**.
That authenticated clock update can be repeated. HTTPS does not silently fall
back to HTTP after a failure.

Do not disable certificate checks to make verification pass. If verification
fails, keep the error and use [Troubleshooting](troubleshooting.md).

## 4. Arrange and save

Check that media can be read before assigning scenes or playlists. The files
remain on the PixLite's microSD card; saving does not copy them.

Create groups only where the same cue should target several controllers.
Direct native controls select individual controllers.

Use **Draft preview**, then **Save changes**. Neither action plays a cue.
Fresh commissioning should not load a prebuilt example venue.

Next: [Arrange pages and cues](panel-setup.md).
