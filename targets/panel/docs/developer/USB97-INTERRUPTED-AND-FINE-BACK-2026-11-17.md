# Interrupted USB update and Fine tune Back review

17 November 2026. Hardware work is stopped because the user disconnected the
panel. No further USB operation, controller request or automatic retry followed.

## Observed USB state

The user confirmed USB-only isolation. Exact signed releases 96 and 97 passed
local signature, board, chip, profile and storage-layout preflight. The helpers
checked the retained unit identity and security state before writing.

Release 96 passed installation, trial acceptance, a separate USB readback and
a second normal boot. Its selection is sequence 30 in the second application
slot, marked VALID. Frame readiness, touch-driver registration and the web
service startup were observed. Raw NVS, saved profile, application storage,
bootloader, partition table and identity matched their retained data.

The release 97 invocation wrote and verified its application bytes in the
first slot and the sequence-31 selection page. It also verified the retained
96 application and selection page, plus saved profile and NVS before boot.
The host then reported `Packet content transfer stopped (received 0 bytes)`
during the final checks, following the user-reported disconnection. Native
exit was 1 and the retained result is `complete: false`. No release-97 normal
boot, trial acceptance or post-boot preservation is established. Release 96
is the last fully verified boot. The live selection needs read-only
reconciliation when hardware returns, before any new write.

No bootloader, partition table, identity or configuration write was issued.
The helpers made no network or controller-output request. Serial clients and
the native invocation have closed. Raw attempts, images, manifests, backups
and the interrupted result remain private and unchanged. The earlier offline
build result remains separate from this installation evidence.

## Reported display blackout

The user reported that the touchscreen went black after pressing Back from
Fine tune. The USB loader was active when the report arrived. A flash reset
is therefore a possible explanation; the report does not establish causation
or exclude a separate physical display fault. No runtime crash was captured
for that action, and release 97 startup verification is incomplete.

The native regression now uses actual pointer taps for twelve Fine tune Back
cycles across 8-bit and 16-bit modes. Alternating cycles open the numeric
keypad, render its first frame, cancel it, then tap Back. Checks retain the
picker's wheel pixels, unchanged backlight and zero output. The first fixture
attempt tapped before the keyboard's first layout frame and was corrected;
its failed output was retained. The corrected core run and all 25 native
scenarios pass. No product-code fix was applied without a reproduced defect.

Next physical checks require a steady application boot and serial capture
while reproducing the Back action. Offline rendering does not settle LCD,
DMA, power or touch behavior. Hardware release gates remain open.

## Source

Firmware implementation remains commit `e88bf27`, code SHA-256
`32e877ce8a42701c17c86bf3a7edaa5aef73434af4bf09262a6e02558030a58e`.
This follow-up adds a regression and evidence only. Prepared application
sources and signed images were not modified or rebuilt.
