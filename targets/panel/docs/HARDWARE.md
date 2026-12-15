# Hardware qualification

First candidate: **Sunworld YC-SM43PESP32**, ordered from [this Alibaba listing](https://www.alibaba.com/product-detail/ESP32-S3-Smart-Gateway-Central-Control_1601925840388.html). Listing checked 23 October 2026. Supplier claims describe a product family and do not prove the configuration of the delivered unit.

## Bench bring-up, 4 November 2026

One Portworld YC-SM43P ran a wired diagnostic built from the supplier's 395HSD board profile. The delivered PCB marking remains unconfirmed. The installed supplier app's driver identifiers and partition layout matched the SDK used for the diagnostic. [Pinned board pinout and schematics](https://github.com/portworld-solu/YC-SM43P-ESP32-S3/blob/c185ad79636da9c041f95e51bf328103464465b2/docs/BOARD_PINOUT.md)

| Check | Observed result |
| --- | --- |
| USB and memory | Windows enumerated the USB Serial/JTAG interface using the existing driver. The ROM identified an ESP32-S3 rev v0.2, 16 MB quad SPI flash and 8 MB PSRAM. The diagnostic's PSRAM startup test passed. |
| Display | The ST7701S initialized in RGB mode and the 480 × 480 diagnostic rendered. The operator confirmed that the labels appeared upright. |
| Touch | The GT911 identified itself over I2C at `0x5d` and registered as an LVGL pointer. The operator confirmed that each of the four corner targets and the centre target turned green when tapped. The target results are operator observations. |
| Wired Ethernet | The CH390 reported link up and obtained an IPv4 lease by DHCP. The host received 5/5 ICMP replies over Ethernet and matched the neighbour MAC to the diagnostic's Ethernet interface. Wi-Fi and Bluetooth components were excluded from the build. |
| Backup and boot | ROM reported Secure Boot and flash encryption disabled. A full 16 MiB flash read matched the device digest. The diagnostic was written to the erased second app slot and verified. A separate boot selection record selected that slot while preserving the original app, bootloader and partition table. The original app remains available for recovery. A restore rehearsal is pending. |

The original supplier example and the local diagnostic both built with ESP-IDF v5.5.1 and LVGL 8.4.0. The diagnostic used esp_lvgl_port 2.9.0, esp_lcd_st7701 2.0.3, esp_lcd_touch_gt911 1.2.1 and ch390 0.4.1. The tested app image was 688,512 bytes with SHA-256 `50f0f90f425437ca347ddfddc2bc1aa20f1db0958fde433deed1bbe216522039`. The repository records the result and source references. The image, factory dump and raw logs stay local.

This is single-unit evidence for display, touch and Ethernet coexistence. PCB identification, power and PoE qualification, recovery rehearsal, installed web setup, PixLite integration and product firmware qualification remain open.

## What the listing says

| Item | Advertised value | Evidence status |
| --- | --- | --- |
| Model selection | YC-SM43PESP32 | Visible listing selection; order variant not independently checked |
| Processor | ESP32-S3 | Supplier claim |
| Display | 4-inch IPS, 480 × 480, touch | Supplier claim, matches project target |
| Software | FreeRTOS | Listing claim. The later SDK build is recorded above. |
| Network | Wi-Fi, Bluetooth, Ethernet | Listing claim. The bench test covers wired Ethernet. |
| Ports | RJ45, RS485 | Supplier claim |
| Power | Attributes include PoE and DC | Exact supported input, polarity and PoE implementation unverified |
| Mount | In-wall 86 / EU box | Supplier claim; fit not checked |

The page also contains generic AC-power highlight text. That is not sufficient evidence for any mains connection. Use only the documented supply and terminals for the exact delivered unit. Do not infer an electrical interface from a similar-looking panel.

## Required before choosing a board support package

- [ ] Photograph the model/revision label and PCB identifiers; record delivered options.
- [ ] Obtain schematic, connector drawing and board pin map for that revision.
- [ ] Confirm ESP32 module variant, flash size/mode and PSRAM size/mode using manufacturer information and on-device diagnostics.
- [ ] Identify LCD controller, interface (RGB, SPI or other), colour order, initialization commands, timings and backlight control.
- [ ] Identify touch controller, address, bus, interrupt/reset lines, coordinate transform and edge behaviour.
- [ ] Identify Ethernet controller/PHY, bus and reset/interrupt pins; establish coexistence with LCD and touch.
- [ ] Obtain a working supplier example, its exact framework/library versions and redistribution licenses.
- [ ] Confirm USB/UART connector, signal levels, boot/reset method, flash offsets and a repeatable recovery procedure.
- [ ] Establish whether original firmware can be backed up and restored. Record any restrictions before erasing it.
- [ ] Confirm DC ratings, polarity and PoE standard from the actual manual; document supported power method.
- [ ] Confirm accessible recovery input and how users reach it after mounting.

The supplier's 395HSD pin map applies to the diagnostic profile above. Confirm the delivered board revision before using it on another unit.

## Manufacturer-page follow-up, 25 October 2026

Portworld's [YC-SM43P ESP32 product page](https://portworld-solu.com/portfolio-item/yc-sm43p-esp32-4-smart-touch-panel/)
advertises Type-C for power/debugging, 8 MB PSRAM and 16 MB flash. These remain
manufacturer claims about the product family, not delivered-board readbacks.
The inspected page does not provide a board SDK download, service-connector
access drawing, boot/reset sequence or firmware flash map. Its shared FAQ also
describes Android panels, so those generic answers must not select this ESP32
board's configuration. The purchaser has only the product listing, with no
supplier SDK or flashing manual supplied so far.

The [installation readiness notes](developer/INSTALLATION-READINESS.md) document
the conditional installation workflow and missing release values. The
[user guide](guide/installation.md) keeps only the installation overview and
availability. Neither provides an executable write command or assumed offset.
Completing the actual procedure
requires exact-board supplier information, a project firmware image and a
recorded successful flash/recovery test.

## Bring-up sequence

1. Record hardware identity and recovery information before uploading a replacement image.
2. Compile and run the exact supplier example using its documented power and flashing method.
3. Test solid colours, text and orientation with networking disabled.
4. Test touch points at all corners, edges and centre; record transforms and repeatability.
5. Test backlight brightness and a wake touch that does not also trigger a cue.
6. Bring up Ethernet with Wi-Fi and Bluetooth disabled. Check pin sharing, display coexistence and physical radio inactivity.
7. Stress display refresh during web asset loading, NVS writes and network reconnects.
8. Record internal heap, PSRAM, frame buffer allocations and largest free block before selecting final limits.

## Memory planning

RGB565 arithmetic for 480 × 480 is 460,800 bytes per full frame (450 KiB), or 921,600 bytes for two frames. A 48-line drawing buffer is 46,080 bytes. These figures exclude driver buffers, fonts, UI objects, caches, web server, TLS and networking allocations.

LVGL partial rendering does not establish whether the physical LCD driver can avoid a full framebuffer. If the board uses an RGB LCD, its scan-out strategy and memory bandwidth must be verified separately. See [LVGL display setup](https://lvgl.io/docs/open/9.4/details/main-modules/display/setup.html) and [Espressif RGB LCD documentation](https://docs.espressif.com/projects/esp-idf/en/v6.0.2/esp32s3/api-reference/peripherals/lcd/rgb_lcd.html). These references explain general behaviour and are not board compatibility evidence.

## Supported hardware table

| Board | Status | Firmware |
| --- | --- | --- |
| Portworld YC-SM43P, 395HSD diagnostic profile | Single-unit display, touch and Ethernet bring-up passed. PCB marking pending. | Local diagnostic only. Product release pending. |
