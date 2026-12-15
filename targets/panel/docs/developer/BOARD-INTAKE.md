# Board intake and supplier questions

Blank template, 27 October 2026. This is not a flashing procedure. No value is
inferred from a similar product. Keep serials, order details and raw photographs
in private evidence rather than a public release.

| Item | Verified value | Required evidence |
| --- | --- | --- |
| Delivered model/options and PCB revision | Unknown | Labels, order variant and supplier confirmation |
| Power and PoE standard/pin mode | Unknown | Exact-unit manual and markings |
| ESP32 module/chip revision | Unknown | Marking and documented identification |
| Flash and PSRAM sizes/modes | Unknown | Supplier data and later readback |
| LCD controller/interface/timings/backlight | Unknown | Revision schematic and working example |
| Touch controller/bus/address/reset/interrupt | Unknown | Exact pin map and example |
| Ethernet device/bus/reset/interrupt | Unknown | Exact schematic and example |
| Service connector/voltage/pinout | Unknown | Service drawing |
| Boot/reset/recovery after mounting | Unknown | Supplier method and recorded recovery |
| Factory backup/restore restrictions | Unknown | Supplier procedure before any erase |
| SDK/framework/library versions and licenses | Unknown | Original matching source package |
| Conformity documents for exact variant | Unknown | Manufacturer declaration and matching identification |

## Supplier questionnaire

Draft only; not sent.

1. Please provide the schematic, connector drawing and GPIO map for the exact
   YC-SM43PESP32 revision and fitted options in this order.
2. Please provide the original working source example and build instructions,
   with framework/compiler/display/touch/Ethernet versions and redistribution terms.
3. What flash and PSRAM are fitted, and which operating modes are supported?
4. Which LCD, touch and Ethernet parts are fitted? Please include display
   initialization/timings, backlight control and all reset/interrupt pins.
5. Which service connector and signal levels are used? How are bootloader and
   recovery entered, and is this possible after mounting?
6. Can factory firmware be backed up/restored? Are encryption, secure boot or
   other restrictions relevant to installing a custom application?
7. Please confirm allowed DC inputs and exact PoE standard, mode and power
   requirements for this variant.
8. Are proximity, ambient-light or other sensors fitted and documented?
9. Please provide conformity documents and mounting/thermal requirements for
   the delivered variant.

Record supplier-example build and recovery evidence before choosing the BSP,
framework, buffers or partition map. Missing or mismatched sources are a blocker,
not permission to substitute pins. See [hardware](../HARDWARE.md) and
[installation readiness](INSTALLATION-READINESS.md).
