# Native dropdown palette, 12 November 2026

The operator reports white and blue dropdowns on the physical touchscreen. The starting release 60 host popup already renders a dark field and orange selection, so that report was not reproduced by the host image. The physical cause is not established. Release 61 makes the requested palette explicit for every native dropdown and popup, including selectors created later by Network, cue editing, scene browsing, intensity and Colour.

Two shared styles set the field/list surface to the existing panel grey, text to the existing panel text colour, and selected/pressed rows to the existing orange with dark text. A small child theme extends the existing dark theme. It preserves the library's widget geometry, focus, disabled state, scrolling and input behavior. No per-screen factory or extra widget callback is required. Brightness remains preview-only until Save, and Save remains at the far right.

## Host validation

The native suite passes with the unchanged 96 KiB pool. The final captures include an open Home page list. The demanding Colour editor has 9,720 free bytes before its frame, with a 9,616-byte largest block. All existing cue, network, protection, swipe/wake and fake-transport assertions remain active.

Earlier style variants were rejected before flashing. One exceeded the render-memory limit. Others triggered the old per-cycle free-byte assertion. A separately labelled, non-qualifying diagnostic showed stable live-allocation counts and repeating free-byte variations during object destruction/recreation, rather than monotonically growing allocation counts. Its skipped assertions are not qualification evidence, and that temporary test source was restored.

The final retention checks keep the original 20 mode-editor cycles and 12 Colour-editor cycles. They reject growth in live allocations on every cycle, and require the minimum free memory in the second equal batch to be at least the first batch's minimum. There is no byte allowance or raised heap cap. Both final comparisons are exactly 13,096 against 13,096 bytes. All functional save/cancel/revocation assertions remain unchanged.

## Firmware and publication

Release 61 builds and passes signed-image preflight for chip revision 0.2, profile schema 11 and storage layout 2. Signed SHA-256: `e1760c0db0e010adb010272eb9d06b306ac265aff3b970c06e23a7dceaecf212`.

The USB installation returns exit 0 in 76.766 seconds, passes application readback and accepts startup at `0x20000`. The second verification returns exit 0 in 52.750 seconds and confirms OTA sequence 13 VALID, frame ready, pointer registration and HTTP startup without a startup fault. Release 60 at `0x520000`, sequence 12, remains VALID and matches readback. Bootloader, partition table, provisioned identity, sampled settings bytes and storage checksum are preserved. The second boot reports profile revision 7 and brightness 95%. No controller request or fixture operation is performed.

The verification boot logs a DHCP address followed by an AutoIP address. The web closeout refuses the changed final address before sending a request. A separate bounded read at the known DHCP address times out. This is an unresolved Ethernet readback issue, not a successful served-workspace check for release 61. No Ethernet setting, PC route, driver source or controller configuration was changed to work around it. The palette change is confined to rendering; the physical cause of the address handoff is not established by these events alone.

The subsequent [release 62 handoff fix](VALIDATION-SETUP-MASK-DHCP-2026-11-12.md) stops the pending AutoIP probe after DHCP binds and restores authenticated Ethernet readback. It preserves the release 61 palette styles. This later result does not change the failed release 61 web closeout or establish physical palette acceptance.

The operator was asked to check the physical closed field and open list after the update. That assessment is pending. Host images and USB startup do not substitute for physical palette confirmation or measured LCD colour calibration.

Private evidence: `.local/dropdowns-20261112-004221/` and the separately retained external release 61 stage. GitHub push is still blocked by the unrun A4-S and E16-S gates. The coordinator remains stopped under the operator's instruction.
