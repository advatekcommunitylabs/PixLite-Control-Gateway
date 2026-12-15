# Setup background colour correction

Date: 11 November 2026. The operator reported that release 54's buttons worked but its setup screen showed green/purple bands. The bands remained after the removable shipping protector was removed. This is a display report, not a touch failure.

The generated palette matches the browser CSS: background `#1f1e1f`, surface `#353436`, orange `#f15a2c`. Native `draw_setup` interpolated vertically between the two dark colours. An unchanged-source LVGL 8.4 host render reproduced the horizontal steps. Sampling an unobstructed background column across all 480 rows found ten distinct RGB values, with a maximum channel spread of eight. RGB565 precision turns this shallow gradient into visibly different green-heavy and near-neutral bands. The photo may exaggerate their appearance; this does not establish measured LCD colour accuracy.

Release 55 removes only the setup surface's two gradient declarations. Its opaque background uses the existing charcoal colour. The before and after optional host frames are retained locally. The corrected frame has one RGB value, `(24, 28, 24)`, across the same background column. The native host suite passes. The new optional setup-frame capture remains in the host harness for visual inspection.

The display driver, RGB order, ST7701 initialization and gamma tables, framebuffer configuration, bounce height, brightness, touch handlers and PSRAM pool are unchanged. No device traffic or output action is introduced. This correction is separate from the final measured colour and brightness gate.

The signed release 55 application is 1,445,888 bytes, SHA-256 `1c81aca9052de1515628cd0cd3a988276406e055e65de3207d5af7322f1d04b7`. ESP-IDF 5.5.1 built it successfully, all 54 staged overlay inputs matched source, and signed-image compatibility preflight passed. The bootloader and partition table remain byte-identical to release 54.

## USB installation

The USB installer matched the authorised device, chip revision, flash size and security state. It retained release 54 in `ota_0`, its valid selection page, the bootloader, partition table and identity. Fresh private NVS/profile snapshots were captured before writing. The release 55 app in `ota_1` matched device readback before its new selection page was published. Both settings partitions matched their snapshots after the writes, and the retained app and filesystem were unchanged.

Release 55 booted at `0x520000`, registered pointer input, started the web service, drew its first frame and explicitly accepted its trial. A separate readback observed VALID state, and another USB reset booted the same app without startup faults. Serial sessions were closed afterward. The operator confirmed that the gradient was gone. This confirms removal of the reported bands; it does not replace the final measured LCD colour/brightness gate or Ethernet qualification. No network or controller test was run.
