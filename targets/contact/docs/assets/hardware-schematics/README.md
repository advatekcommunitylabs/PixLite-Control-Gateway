# Hardware schematic assets

The direct-button diagram is provided in three public formats so community
contributors are not locked to one design application.

| Format | Use |
| --- | --- |
| `.drawio` | Canonical editable source; edit free at [diagrams.net](https://app.diagrams.net/) |
| `.svg` | Preferred scalable image for GitHub and web documentation |
| `.png` | Fallback for applications that cannot render SVG |

GitHub documentation embeds the SVG exports and links to the small, plain-text
`.drawio` masters. This makes diagram changes reviewable without requiring
proprietary software.

The editable diagram shows up to eight direct dry-contact buttons for bench or
same-enclosure testing.

All text, blocks, button symbols, and wiring remain editable in the diagrams.net
masters. Recent PowerPoint versions can also insert SVGs and may offer
conversion to editable shapes.

The public guides deliberately avoid manufacturing schematics and
component-level construction. For field wiring, use a complete documented
module selected using
[Off-the-shelf isolated contact inputs](../../PROTECTED-CONTACT-INPUTS.md).

## Hardware identification drawings

The five SVG illustrations in this directory are original Gateway drawings.
Read the labels on the delivered board before wiring. The input-edge view
faces the connectors. The enclosure view faces the relay outputs.

Checked on 15 December 2026 against Waveshare's
[industrial board documentation](https://docs.waveshare.com/ESP32-S3-ETH-8DI-8RO)
and [PoE model specification](https://www.waveshare.com/esp32-s3-eth-8di-8ro.htm?sku=30838).

| Drawing | Manufacturer reference and scope |
| --- | --- |
| [Enclosure](waveshare.svg) | [Relay edge](https://www.waveshare.com/img/devkit/accBoard/ESP32-S3-ETH-8DI-8RO/ESP32-S3-POE-ETH-8DI-8RO-1.jpg), eight groups of three terminals |
| [Input edge](input-edge.svg) | Same enclosure turned around. Confirm USB-C, BOOT and the isolated input group against the printed labels. |
| [PoE](poe-switch.svg) | [Network example](https://www.waveshare.com/img/devkit/accBoard/ESP32-S3-ETH-8DI-8RO/ESP32-S3-ETH-8DI-8RO-details-14.jpg), PoE variant only |
| [Dry contacts](dry-contact.svg) | [Passive input wiring](https://www.waveshare.com/img/devkit/accBoard/ESP32-S3-ETH-8DI-8RO/ESP32-S3-ETH-8DI-8RO-details-9.jpg), COM unused and DGND shared by DI1 through DI8 |
| [Isolated interface](isolated-module.svg) | Generic separation of input and logic groups. No specific module pinout or voltage is implied. |

These checks cover documentation. Physical qualification remains pending.
