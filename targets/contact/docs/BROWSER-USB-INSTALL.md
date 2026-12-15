# Install through your browser

**Browser USB installation is in preparation.** The current page has no enabled
Connect or Install action because the prebuilt packages still need USB
qualification. [Arduino IDE remains the working fallback](FLASHING-WITH-ARDUINO.md).

Choose the exact hardware before connecting:

- Waveshare ESP32-S3-ETH or ESP32-S3-POE-ETH development board.
- Waveshare ESP32-S3-ETH-8DI-8RO or ESP32-S3-POE-ETH-8DI-8RO industrial board.

Both families use ESP32-S3, so detecting the chip cannot select the correct
pin map. PoE is a power option within each family, not a different download.

When the matching package is qualified, the page will let you confirm the board,
check the downloads, and choose **Connect and install**. Use a USB data cable,
keep power stable and close Arduino Serial Monitor first. Disconnect field
contacts and controller Ethernet for installation. Export a redacted backup
first if the device is already configured; it omits passwords, which must be
recorded privately. Do not select an erase option unless resetting settings is
intentional. After installation, verify the booted version and web interface.

An HTTPS page and browser USB serial support are required. Use the Arduino
fallback if the browser, USB bridge or port cannot be used. A download checksum
confirms file bytes, not successful boot or hardware compatibility.

The installer uses locally hosted [ESP Web Tools](https://esphome.github.io/esp-web-tools/)
10.5.2. No CDN or Wi-Fi provisioning is required for this route. The Arduino
sketch downloads, core version and illustrated upload guide remain available.

For the Portworld YC-SM43P touchscreen, choose Touch Panel on the
[shared installer page](../../../installer/README.md) to reach its signed
update and stock recovery packages.
