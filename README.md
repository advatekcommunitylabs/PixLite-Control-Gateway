# PixLite Control Gateway

Run PixLite® Mk3 scenes and playlists from a wall touchscreen, Zigbee button or wired switch. Touch Panel and Dongle-M also accept numbered OSC cues over Ethernet. Once configured, the gateway runs locally.

**[Get started without writing code](docs/getting-started.md)** · [Choose your hardware](#choose-your-hardware)

![Three paths to PixLite Mk3. A Portworld touchscreen, a Waveshare contact input, or a SONOFF Zigbee and OSC gateway sends a configured lighting cue over the local network.](docs/assets/gateway-overview.png)

The shared installer is in development. The guides below show which install routes are available today and which are being tested. [Advatek Community Labs](https://www.advateklighting.com/advatek-community-labs)

## Choose your hardware

- **Wall touchscreen.** Use a **Portworld YC-SM43P** with the **395HSD** board profile. [Touch Panel setup and updates](docs/getting-started.md#touch-panel)
- **Wired switch or relay contact.** Use a **Waveshare ESP32-S3-ETH** or **ESP32-S3-ETH-8DI-8RO**. [Contact Trigger setup](targets/contact/README.md)
- **Zigbee button or wired OSC sender.** Use a **SONOFF Dongle-M** with **EFR32MG24**. [Dongle-M bench setup](targets/sonoff/README.md)

The Waveshare boards use different inputs and firmware packages. Match the complete model name, including 8DI-8RO if present.

## Set up your first cue

1. Follow the installation and recovery guide for your exact board.
2. Connect the board and your PixLite® Mk3 to the site network. For a scene or playlist cue, have the file ready on the controller.
3. Assign an input to that cue, then trigger it and check the result on the PixLite® Mk3.

[Installation and troubleshooting](docs/getting-started.md) · [Preview the guide site and installer locally](installer/README.md#guide-site-preview)

## Existing installations

Keep using your board’s current update or recovery route during the migration. The SONOFF Dongle-M is first in line for browser installation. Touch Panel first installs and signed updates need separate approval. Both Waveshare boards have prepared Arduino downloads and illustrated upload instructions. Check availability for your exact model before connecting USB. [See installation routes and status](docs/getting-started.md#installation-routes)

## Development

The board-specific firmware shares PixLite® command and input code. [Build, test and follow the migration notes](docs/development.md)

[How the builds fit together](docs/development.md#how-the-first-two-builds-fit-together) · [First Gateway release](installer/README.md#first-gateway-release)

Advatek Community Labs projects are outside the scope of Advatek Technical Support. [Official PixLite® product support](https://www.advateklighting.com/contact)

## Licences and credits

Original Gateway code uses the [MIT licence](LICENSE) unless marked otherwise. The combined SONOFF ESP32 firmware uses [GPL version 3 only](LICENSES/GPL-3.0-only.txt). Third-party software, fonts and logos have separate terms. See [licences and credits](THIRD_PARTY_NOTICES.md).
