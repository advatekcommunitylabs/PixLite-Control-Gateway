# Gateway verification record

Use the [release manifest](../installer/release.json) to identify the installer package. Several Dongle-M builds share the same version label. Match the factory SHA-256 before using a test result.

## Dongle-M MG24

The 15 December 2026 checks below apply to this 2,140,912-byte image. Use the matching source download for a rebuild. The original firmware revision predates the public repository import.

| Item | Identity |
| --- | --- |
| Firmware version | `0.1.0-bench.1` |
| Original firmware revision | `29529c451741967fe83155ff58912b5288a73002` |
| Factory SHA-256 | `09464f14d6f13ead6ff5c1c9e8552767ee27af192e6b437da5523a7548d6e438` |
| Source ZIP SHA-256 | `e5018371e148d561b2b45ff23dd20590ebcfbcc2b62184352138ee93df185844` |

| Physical check | Result |
| --- | --- |
| Installation | Edge installed the ESP32 image twice. Independent readback confirmed the bootloader, partitions, recovery image, application and boot selection. |
| Recovery | USB recovery started. The restored 16 MiB image matched the original and the SONOFF login page opened. Gateway settings required a separate restore. |
| Radio and playback | The unchanged MG24 reported 7.4.5.0 and EZSP 13. One IKEA E1743 learned On and Off. After a PoE-only restart and time sync, the A4-S reported Ember Tail looping, then Live. The second remote was not exercised. |
| Ethernet setup | The operator enabled access over USB and signed in. Unauthenticated requests received a Digest challenge. |

## Other bench results

- **Two controllers.** An earlier [application-only build](https://github.com/advatekcommunitylabs/PixLite-Control-Gateway/blob/5ea2b778fe9a9e6d2f495f56b9c706a3c87cce82/docs/gateway-implementation.md#two-physical-pixlites-14-december-2026) ran different scenes on an A4-S and E16-S. Missing E16-S media skipped its linked intensity while the A4-S completed. An unexplained E16-S configuration change stopped testing. Check the configuration before reusing that bench.
- **Touch Panel 395HSD.** Signed build 120 and fallback 119 matched after a PoE restart. OSC cue 1 started playback on the A4-S. The screen showed **Playing** and cleared it on Live. Group status was checked in host tests only. Build 120 had 14 bytes left in its web package.
- **Waveshare.** Both variants compiled. Each still needs its own physical installer checks.

## What to verify next

1. Run one cue on two controllers from each editor. Disconnect one target and check both results. On the panel, verify touch confirmation and OSC while locked.
2. Test password recovery, configuration restore and the supported fields in a cross-board transfer. Check [backup limits](configuration-backups.md) first.
3. Check discovery, IP changes and standalone access without Advatek Assistant. Embedded Assistant access still needs an approved identity and certificate.
4. Repeat installation, fallback, recovery, input and cold-start checks for each [new package](../installer/README.md). Keep simulations separate from hardware results.

[Full December bench record](https://github.com/advatekcommunitylabs/PixLite-Control-Gateway/blob/5ea2b778fe9a9e6d2f495f56b9c706a3c87cce82/docs/gateway-implementation.md)
