# PixLite® Control Gateway

**[Open the USB installer](https://advatekcommunitylabs.github.io/PixLite-Control-Gateway/install/)** · [Configure an installed Dongle-M](https://advatekcommunitylabs.github.io/PixLite-Control-Gateway/install/setup.html) · [User guide](https://advatekcommunitylabs.github.io/PixLite-Control-Gateway/)

Use desktop Chrome or Edge with a USB data cable. The installer saves a recovery copy to your computer and fetches the firmware automatically. Allow 10 to 15 minutes for the backup and a few more for installation. A factory install replaces ESP32 settings and can clear pairings.

Trigger a scene or playlist on a PixLite® Mk3 from a Zigbee button, touchscreen or wired switch. The gateway sends cues over your local network. The controller plays the files from its microSD card, so the setup computer can disconnect.

<picture>
  <source media="(max-width: 700px) and (prefers-reduced-motion: no-preference)" srcset="docs/assets/gateway-overview-mobile.gif">
  <source media="(max-width: 700px)" srcset="docs/assets/gateway-overview-mobile.png">
  <source media="(prefers-reduced-motion: no-preference)" srcset="docs/assets/gateway-overview.gif">
  <img src="docs/assets/gateway-overview.png" alt="A Zigbee button via SONOFF Dongle-M, a Portworld touchscreen or a wired switch via Waveshare sends a cue over the local network. The PixLite® A4-S Mk3 plays a scene or playlist.">
</picture>

## Choose your hardware

| Input | Manufacturer's product page | Browser installation |
| --- | --- | --- |
| Zigbee button or OSC | [SONOFF Dongle-M](https://sonoff.tech/products/sonoff-dongle-max-zigbee-thread-poe-dongle-dongle-m) · EFR32MG24, SKU 6920075743227 | **[Install now](https://advatekcommunitylabs.github.io/PixLite-Control-Gateway/install/?board=sonoff-dongle-m-mg24#flash)** |
| Touchscreen or OSC | [Portworld YC-SM43P](https://portworld-solu.com/portfolio-item/yc-sm43p-esp32-4-smart-touch-panel/) · confirm 395HSD before ordering | Pending |
| Wired switch | [Waveshare ESP32-S3-ETH](https://www.waveshare.com/product/esp32-s3-eth.htm) | Pending |
| Isolated wired inputs | [Waveshare ESP32-S3-ETH-8DI-8RO](https://www.waveshare.com/product/iot-communication/esp32-s3-eth-8di-8ro.htm) | Pending |

Product links open independent manufacturers' sites. Advatek is not responsible for their content, availability or sales.

[Compare models](https://advatekcommunitylabs.github.io/PixLite-Control-Gateway/get-started.html#installation-routes) · [Set up your first cue](https://advatekcommunitylabs.github.io/PixLite-Control-Gateway/get-started.html#try-one-input) · [Troubleshoot playback](https://advatekcommunitylabs.github.io/PixLite-Control-Gateway/get-started.html#if-the-first-cue-does-not-run)

## Development

[Contributor map](CONTRIBUTING.md) · [Hardware and usability test plan](docs/commissioning-test-plan.md)

[Build and test](docs/development.md) · [Hardware results](docs/gateway-implementation.md) · [Preview and release the installer](installer/README.md)

[Advatek Community Labs](https://www.advateklighting.com/advatek-community-labs) projects are outside the scope of Advatek Technical Support. [Official PixLite® product support](https://www.advateklighting.com/contact)

## Licences and credits

Original Gateway code uses the [MIT licence](LICENSE) unless marked otherwise. The combined SONOFF ESP32 firmware uses [GPL version 3 only](LICENSES/GPL-3.0-only.txt). Third-party software, fonts and logos have separate terms. See [licences and credits](THIRD_PARTY_NOTICES.md).
