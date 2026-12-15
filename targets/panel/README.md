# PixLite® Mk3 Touch Panel

Ethernet lighting controls for the **Portworld YC-SM43P**, an **ESP32-S3,
4-inch, 480 × 480 touchscreen panel**. Configure PixLite Mk3 controllers,
pages and cues through its local web interface.

Part of [Advatek Community Labs](https://github.com/advatekcommunitylabs).

> **Private beta candidate.** Use the preview for offline review. Use an
> isolated Ethernet bench for physical evaluation. Public distribution
> depends on exact-board installation and recovery, physical UI checks and
> verified A4-S and E16-S operation and restoration.
> See [installation readiness](docs/developer/INSTALLATION-READINESS.md).

## Start here

| You want to | Read |
| --- | --- |
| Choose hardware and install | [Getting-started guide](docs/guide/index.md) |
| Install on a matching stock Portworld panel | [First install in Edge](docs/guide/installation.md#fresh-from-portworld) |
| Test candidate 103 on release 102 | [USB package and steps](docs/guide/installation.md#candidate-103-colleague-test) |
| Check the exact panel model | [Portworld YC-SM43P hardware](docs/guide/hardware.md) |
| Choose a browser or offline USB update | [Initial installation](docs/guide/installation.md) |
| Connect controllers and build your screen | [Connect and configure](docs/guide/setup.md) |
| Update an existing panel | [Later updates](docs/guide/updates.md) |
| Develop or review the firmware | [Developer documentation](docs/developer/README.md) |

The guide follows Contact Trigger's hardware-first structure: choose the exact
model, install, then configure. It supports printing and Markdown downloads.
The browser USB installer and offline copy use a prebuilt app for an approved
Advatek starting release. First installation on supplier firmware has a
separate recovery and provisioning gate.

## Project scope

- Native cue pages, scenes/playlists, intensity and colour controls, with explicit playback actions.
- Local web configuration with saved/draft panel previews.
- Ethernet-only networking, authenticated settings and signed application-update support.
- Optional A4-S-compatible ADAR visibility, pending physical Assistant acceptance.

Firmware implementation is separate from completed device qualification.
Groups send individual commands and do not guarantee synchronized playback.
Scenes and playlists belong on each **PixLite's microSD card**, not the panel.

## Try it without hardware

Run `npm ci --ignore-scripts`, `npm run build`, then `npm run preview`.
Open `http://127.0.0.1:4173/`. The [offline Simulator](mock/README.md)
uses example devices and does not contact controllers. Building the web assets
does not create a flashable ESP32 image.

Build the guide with `npm run build:guide`. See
[guide build and privacy](docs-site/README.md) before hosting it.
Public beta publication is pending the [readiness gates](docs/developer/PUBLIC-BETA-READINESS.md).
The repository is currently private; no hosted-guide deployment is enabled.

## Development and support

The web application and build tools use [strict TypeScript](docs/TYPESCRIPT.md).
Native firmware uses ESP-IDF; it is not the Contact Trigger Arduino sketch.
See [installation readiness](docs/developer/INSTALLATION-READINESS.md) for the
installer work still needed, and [panel parity](docs/developer/PANEL-PARITY.md)
for implementation and acceptance boundaries.

[Contact Trigger](https://github.com/advatekcommunitylabs/PixLite-Mk3-Contact-Trigger)
is a reference for clear setup documentation and shared PixLite behaviour.
Its board settings and firmware downloads do not apply to this panel.

Third-party hardware and Community Labs projects are outside Advatek Technical
Support's product support scope. Use project issues, keeping credentials and
private captures out of reports.

[MIT license](LICENSE). Included PrimeIcons retain their
[PrimeTek MIT notice](docs/assets/primeicons/LICENSE). Supplier materials,
protocol documents and Advatek branding retain their original ownership.
