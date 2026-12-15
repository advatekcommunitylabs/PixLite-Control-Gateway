# Work before the panel arrives

Planning checkpoint: 27 October 2026. No firmware or supported board package
exists yet. Browser tests and separate PixLite checks do not qualify the panel.

| Priority | Deliverable | Acceptance before board bring-up |
| --- | --- | --- |
| 1 | Operator interaction contract | Familiar venue-state labels, predictable tap/drag/back behaviour and novice task checks; see [interaction review](RITHUM-INTERACTION-REVIEW.md) |
| 2 | Firmware boundary | Separate settings drafts, command intents and observed state; see [boundary contract](FIRMWARE-BOUNDARY.md) |
| 3 | Portable policy fixtures | Reuse existing model/type/browser cases as examples; identify native acceptance checks |
| 4 | Installation inputs | Obtain exact-revision evidence using the [board intake record](BOARD-INTAKE.md) |
| 5 | Maintenance and recovery | Retain application-only upload, image verification, atomic settings and rollback requirements without inventing an image or offsets |

Avoid implementing a second configuration validator merely for a new language.
Start from the existing strict types and runtime model, then use shared input /
expected-result fixtures to test an eventual firmware port. Type checking alone
does not validate imported JSON or network responses.

## Host examples to carry into firmware work

| Behaviour | Existing examples | Native acceptance later |
| --- | --- | --- |
| Colour and capabilities | `tests/mock-model.test.cjs`, `tests/type-contracts.ts` | Exact RGB/W/X values and explicit white mapping; incompatible groups blocked |
| Authorization and protection | `tests/mock-admin-evaluate.js`, `tests/mock-protection-palette-evaluate.js` | Recheck authorization at actual commit/dispatch, including expiry during I/O |
| Network validation and rollback | `tests/mock-network-validation-evaluate.js`, `tests/mock-panel-network-evaluate.js` | Actual saved/active/pending states, interrupted power and timed rollback |
| Media and connection loss | `tests/mock-scene-list-evaluate.js`, `tests/mock-connection-stability-evaluate.js` | Failed/partial reads do not prove deletion; no reconnect replay |
| Startup and lock | `tests/mock-boot-evaluate.js`, `tests/mock-display-evaluate.js` | Native readiness, consumed wake touch and no queued command through lock/reboot |
| Updates | `tests/mock-firmware-evaluate.js` | Real image verification, inactive-slot write, first-boot health and rollback |
| Layout and language | `tools/check-responsive.cts`, `tools/check-mock.cts` | Physical touch edges, orientation, legibility and glyph coverage |

These are references to existing tests, not new test results. Preserve the
evidence distinctions in [validation](../VALIDATION.md).

## First board session

Complete the intake record before selecting a BSP or erasing factory firmware.
Establish wired recovery, then run the matching supplier example. Bring up
display, touch and Ethernet separately before combining them. Both radios stay
disabled, including setup and recovery modes.

Measure first-frame and ready-to-touch time separately from DHCP and first
controller readback. Stress graphics, Ethernet/TLS, web-asset reads and settings
writes together before deciding capacity or animations. The web asset budget
does not establish flash partition sizes.

At 480 x 480, one RGB565 frame is 460,800 bytes; two total 921,600 bytes, excluding
drivers, decoder buffers, UI objects, fonts, TLS and networking. Espressif
documents shared memory/bus constraints for RGB displays; interface and buffer
strategy remain board-specific. Source: Espressif Systems,
[ESP-IDF v6.0.2 RGB LCD documentation](https://docs.espressif.com/projects/esp-idf/en/v6.0.2/esp32s3/api-reference/peripherals/lcd/rgb_lcd.html),
publication date unavailable, checked 27 October 2026. This does not select a
framework or qualify the candidate board.

GPIOs, display/touch/Ethernet drivers, timings, partitions, OTA limits and a
supported binary require exact-board evidence. ADAR additionally needs a
legitimate identity allocation. See [hardware](../HARDWARE.md),
[installation](INSTALLATION-READINESS.md) and [ADAR](../ADAR-RESPONDER.md).
