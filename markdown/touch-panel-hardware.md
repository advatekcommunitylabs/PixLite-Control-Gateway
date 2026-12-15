# Hardware and ordering

This guide covers the **Portworld YC-SM43P**, an **ESP32-S3 panel
with a 4-inch, 480 × 480 touchscreen and Ethernet**. Firmware uses the supplier's
**395HSD SDK profile**, with 16 MiB flash and 8 MiB PSRAM. The delivered PCB
revision has not been independently confirmed. One tested unit does not qualify
every similarly named panel or supplier variant.

## Hardware views

![Portworld YC-SM43P front with four cue tiles and rear Ethernet socket](../assets/guide/portworld.svg)

The cue tiles illustrate Gateway after installation. Check the label and
Ethernet socket on your own unit. The sketch does not specify mounting
dimensions, terminal locations or power polarity.

## Where to order

[Manufacturer's Portworld YC-SM43P listing](https://portworld-solu.com/portfolio-item/yc-sm43p-esp32-4-smart-touch-panel/).

Ask for the exact model above and confirm the power supply and mounting
accessories you need before ordering. Check current price and availability
with the supplier. For a new panel, start with [Fresh from Portworld](installation.md#fresh-from-portworld). Use the exact variant and stock firmware listed in the first-install guide.

## What else you need

- One or more PixLite Mk3 controllers with your pixels already set up.
- An Ethernet switch and network cables.
- The specified power supply for each device, or compatible PoE for the panel.
- A computer with a browser for setup.
- A USB data cable for initial installation and recovery.
- Scenes and playlists on each PixLite's microSD card, if you want to play them.

Follow Advatek's [recommended microSD guidance](https://www.advateklighting.com/blog/guides/recommended-microsd-cards-for-showtime).
The card belongs in the PixLite.

## Basic network connection

Connect the panel and your PixLites to the same Ethernet switch. You can then
configure individual controllers and group cues in the web interface.

<div class="network-diagram">
<div class="network-wide">

![Connection overview: touch panel connected by Ethernet and conditional PoE to a network switch, with separate Ethernet data branches to multiple PixLite Mk3 controllers.](../assets/guide/panel-poe-pixlites.svg)

</div>

<div class="network-tall">

![Touch panel connected to a PoE switch, which branches to controller 1, controller 2 and further PixLite Mk3 controllers. PoE requires a compatible panel.](../assets/guide/panel-poe-pixlites-mobile.svg)

</div>
</div>

Use PoE only with a compatible panel. Otherwise, use the panel's specified
power supply and Ethernet for data. Power each PixLite as described in its own manual.

Next: [Initial installation](installation.md).
