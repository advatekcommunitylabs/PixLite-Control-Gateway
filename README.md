# PixLite® Control Gateway

Trigger a scene or playlist on a PixLite® Mk3 from a Zigbee button, touchscreen or wired switch. The gateway sends cues over your local network. The controller plays the files from its microSD card, so the setup computer can disconnect.

<picture>
  <source media="(max-width: 700px) and (prefers-reduced-motion: no-preference)" srcset="docs/assets/gateway-overview-mobile.gif">
  <source media="(max-width: 700px)" srcset="docs/assets/gateway-overview-mobile.png">
  <source media="(prefers-reduced-motion: no-preference)" srcset="docs/assets/gateway-overview.gif">
  <img src="docs/assets/gateway-overview.png" alt="A Zigbee button via SONOFF Dongle-M, a Portworld touchscreen or a wired switch via Waveshare sends a cue over the local network. The PixLite® A4-S Mk3 plays a scene or playlist.">
</picture>

**Browser installation is available for the SONOFF Dongle-M with EFR32MG24 only.** Use Chrome or Edge on a computer. [Save a recovery copy](docs/dongle-m.md#before-you-install) first. A factory installation replaces ESP32 settings and can clear pairings.

**[Install on a Dongle-M](https://advatekcommunitylabs.github.io/PixLite-Control-Gateway/install/?board=sonoff-dongle-m-mg24#flash)** · [Configure an installed Dongle-M](https://advatekcommunitylabs.github.io/PixLite-Control-Gateway/install/setup.html) · [Compare hardware](docs/getting-started.md)

## Choose your hardware

| To trigger a cue from | Choose | Setup guide |
| --- | --- | --- |
| A Zigbee button | SONOFF Dongle-M with EFR32MG24 | [Dongle-M](docs/dongle-m.md) |
| A wall touchscreen | Portworld YC-SM43P with the 395HSD board profile | [Touch Panel](docs/getting-started.md#touch-panel) |
| A wired switch or relay contact | Waveshare ESP32-S3-ETH or ESP32-S3-ETH-8DI-8RO | [Contact Trigger](targets/contact/README.md) |

The Dongle-M and Touch Panel also accept [OSC cues](docs/getting-started.md#try-one-input). Browser installation for the panel and both Waveshare boards is pending. [Check the installation route for your model](docs/getting-started.md#installation-routes).

[Set up your first cue](docs/getting-started.md#try-one-input) · [Back up settings](docs/getting-started.md#back-up-a-configured-device) · [Troubleshoot playback](docs/getting-started.md#if-the-first-cue-does-not-run)

## Development

[Build and test](docs/development.md) · [Hardware results](docs/gateway-implementation.md) · [Preview and release the installer](installer/README.md)

[Advatek Community Labs](https://www.advateklighting.com/advatek-community-labs) projects are outside the scope of Advatek Technical Support. [Official PixLite® product support](https://www.advateklighting.com/contact)

## Licences and credits

Original Gateway code uses the [MIT licence](LICENSE) unless marked otherwise. The combined SONOFF ESP32 firmware uses [GPL version 3 only](LICENSES/GPL-3.0-only.txt). Third-party software, fonts and logos have separate terms. See [licences and credits](THIRD_PARTY_NOTICES.md).
