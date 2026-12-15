# Release 95 USB installation

Release 95 is installed on the identified Portworld YC-SM43P, 395HSD panel.
The user requested USB installation for touchscreen UI review on 16 November
2026. Source commit: `9541f27`. Code SHA-256:
`567200d433bcb7c5d260d82783e9631626c051fcdf799137c3c66285e46ea948`.

## Verified sequence

The prepared signed release 94 was installed first, followed by release 95.
Each image passed local signature, board, chip, profile and storage-layout
preflight. Every USB invocation matched the retained unit identity, chip
revision, flash size, security state and expected application/selection data
before proceeding. No bootloader, partition table or identity write occurred.

Each release booted normally, accepted its trial image and passed a separate
USB readback and second normal boot. The final application selection is valid
release 95 in the first application slot, with valid release 94 in the second.
Both support profile schema 16, retaining the preset write-compatibility guard.

Raw NVS and the saved profile matched the baseline taken before the first
update. The separate application-storage region, bootloader, partition table
and panel identity also matched their retained data. Flash comparisons used
the ROM readback checksum against retained bytes; SHA-256 pins bind the local
signed images and private evidence. Display frame readiness, touch-driver
registration and startup health were observed on both release 95 boots.
The USB helpers completed and closed their serial clients.

## Limits

This establishes installation, normal startup and preservation on this unit.
Physical touch, appearance and usability review remain pending with the user.
Browser setup, controller readback/playback, ADAR, interrupted-update recovery,
LCD calibration and the full publication gates are not qualified by this run.
The helpers made no network or controller-output requests. No Ethernet link-up
was observed in the captured startup logs. Nothing was pushed or published.

Private evidence is retained under `.local/usb-ui95-20261116-2393c2d8`, including
the original baseline, all four invocation results, boot logs, signed images,
source-bound manifests and `closeout-private.json`. Credentials and unit-specific
captures remain untracked.
