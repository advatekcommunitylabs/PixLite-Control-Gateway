# PixLite® Control Gateway

Recall a scene or playlist on a PixLite® Mk3 pixel controller from a Zigbee button, wall touchscreen or wired switch. The gateway sends the cue over your local network. The controller plays the content from its microSD card, so you can disconnect the setup computer.

For example, staff can press a button to start a lobby lighting sequence, then use **Return to Live** to hand control back to the lighting desk.

![A Zigbee button with a SONOFF Dongle-M, a Portworld touchscreen or a wired switch with a Waveshare board sends a cue over the local network to a PixLite® A4-S Mk3.](docs/assets/gateway-overview.png)

**Browser installation is available for the SONOFF Dongle-M with EFR32MG24 only.** Use Chrome or Edge on a computer. [Save a recovery copy](docs/dongle-m.md#before-you-install) first. A factory installation replaces ESP32 settings and can clear pairings.

**[Install on a Dongle-M](https://advatekcommunitylabs.github.io/PixLite-Control-Gateway/install/?board=sonoff-dongle-m-mg24#flash)** · [Configure an installed Dongle-M](https://advatekcommunitylabs.github.io/PixLite-Control-Gateway/install/setup.html) · [Compare hardware](docs/getting-started.md)

## Choose your hardware

| To trigger a cue from | Choose | Setup guide |
| --- | --- | --- |
| A Zigbee button | SONOFF Dongle-M with EFR32MG24 | [Dongle-M](docs/dongle-m.md) |
| A wall touchscreen | Portworld YC-SM43P with the 395HSD board profile | [Touch Panel](docs/getting-started.md#touch-panel) |
| A wired switch or relay contact | Waveshare ESP32-S3-ETH or ESP32-S3-ETH-8DI-8RO | [Contact Trigger](targets/contact/README.md) |

If you already use OSC, the Dongle-M and Touch Panel can receive [numbered cues over Ethernet](docs/getting-started.md#try-one-input).

The Waveshare boards use different inputs and firmware packages. Match the complete model name, including 8DI-8RO if present.

## Set up your first cue

1. Follow the installation and recovery guide for your exact board.
2. Connect the board and your PixLite® Mk3 to the site network. For a scene or playlist cue, have the file ready on the controller.
3. Assign an input to that cue, then trigger it and check the result on the PixLite® Mk3.

[Installation and troubleshooting](docs/getting-started.md) · [Preview the guide site and installer locally](installer/README.md#guide-site-preview)

## Existing installations

Change cues and network settings in setup without reinstalling. Touch Panel and both Waveshare USB installers remain pending. [See installation routes and status](docs/getting-started.md#installation-routes)

## Development

The board-specific firmware shares PixLite® command and input code. [Build, test and follow the migration notes](docs/development.md)

[How the builds fit together](docs/development.md#how-the-first-two-builds-fit-together) · [First Gateway release](installer/README.md#first-gateway-release)

[Advatek Community Labs](https://www.advateklighting.com/advatek-community-labs) projects are outside the scope of Advatek Technical Support. [Official PixLite® product support](https://www.advateklighting.com/contact)

## Licences and credits

Original Gateway code uses the [MIT licence](LICENSE) unless marked otherwise. The combined SONOFF ESP32 firmware uses [GPL version 3 only](LICENSES/GPL-3.0-only.txt). Third-party software, fonts and logos have separate terms. See [licences and credits](THIRD_PARTY_NOTICES.md).
