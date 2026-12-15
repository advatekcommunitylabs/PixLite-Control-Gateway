# Separate web and device Admin access, 12 November 2026

Release 63 implements the operator's revised credential policy. With no custom credential, the factory web code is the complete Ethernet MAC as twelve hexadecimal characters without separators, accepting either case. The device Admin default is 000000. Native Admin verification has its own entry point; the web routes continue to use the web verifier. The local default cannot authenticate a web request, and the MAC default cannot authenticate local Admin.

The MAC is read from the initialized Ethernet interface. Authentication refuses missing, zero or multicast identities rather than inventing a code. Ethernet link or DHCP is not required to read the hardware address. The MAC is publicly observable and therefore predictable. It provides a hardware-specific factory identifier, not a secret. Custom web replacements remain six to eight digits; HTTP does not encrypt credentials.

The legacy custom administrator record is preserved for local access. If no separate web record exists, that legacy custom code also remains the web credential until explicitly changed. A web rotation writes its own record and revokes existing administrator generations without replacing local access. Both records retain strict version/length checks and PBKDF2 verifiers. Malformed records never enable a default fallback. The separate operator unlock policy, its cooldown, network authorization and output confirmation guards remain active. No credential is added to backups or the configuration profile.

The physical Web access code button still reveals only the factory web code for up to 30 seconds. The footer displays the twelve characters directly so they fit within its existing button. A new bounds assertion caught clipping with the earlier prefixed caption; the corrected native fixture passes without enlarging the button or display heap. Custom web codes remain hidden. Installed web sign-in accepts the complete MAC and explains the separate credentials. The offline Simulator retains its historical shared-code fixture and is not evidence for the installed policy.

## Offline validation

The protocol host suite passes hardware-specific MAC defaults, case handling, wrong hardware codes, separator/truncation refusal, local/web isolation, failed persistence, custom rotation across reboot, legacy custom migration, operator-code isolation and malformed-record refusal. These use deterministic crypto/storage fixtures, not a claim of new cryptographic qualification.

The full native host suite passes with the unchanged 96 KiB LVGL pool. Repeated mode-editor and Colour-editor batches retain equal free-memory minima. The footer code fits its bounds, and existing cue, network, wake, cancellation and fake-output checks remain active. Native rendering is separate from physical assessment.

The initial 89 Node tests, strict TypeScript checking and locale validation pass. The installed workspace browser fixture passes MAC sign-in, custom web rotation and its existing setup, output, preview, signed-update-action and backup guards with intercepted requests only. Release 63 builds and passes signed-image preflight for chip revision 0.2, profile schema 11 and storage layout 2. Its signed image SHA-256 is `288970036ef319029901ed078548b256a3fd6c1fd061d6ae14eec6d2f6c65bec`.

Final review finds a client-only custom-code validation edge: JavaScript's end anchor can accept a final newline. The device verifier rejects it, so no malformed credential can be stored. Release 64 tightens both client checks using the existing whole-string validator and the numeric length bound. A new regression requires a MAC or newline replacement to fail before any request. All 90 Node tests pass. The 54 native source files are byte-identical to release 63. Release 64 builds and passes signed-image preflight; its signed image SHA-256 is `214bf95628c44703c9d151997d9ce61d4ed23a60d53982154dfb19f5812aa688`.

The final installed workspace contains 418,672 raw bytes, 123,838 gzip bytes and 127,123 bytes including its manifest, within the unchanged 128 KiB storage guard. Host-only coordination and Simulator tools are excluded. Earlier release 63 assets and evidence are retained separately.

## Hardware and release limits

Release 63 installs with readback, accepted startup and exit 0 in 76.563 seconds. Its second verification exits 0 in 52.828 seconds, confirms sequence 15 VALID and repeats normal frame, pointer and HTTP startup. The hardware web server refuses 000000 and a different MAC with 401, then accepts this panel's MAC immediately. The profile matches the pre-install bytes: revision 7, brightness 95%, no saved controllers. The served index and installed JavaScript match the packaged sources. Raw settings, storage checksum, provisioned identity, bootloader and partition map are preserved.

Release 64 installation exits 0 in 76.641 seconds, with application readback, accepted trial startup, frame, pointer registration and HTTP startup. A second verification exits 0 in 52.797 seconds, confirms sequence 16 VALID and repeats normal startup without a startup fault. Release 63 remains VALID at sequence 15 and matches readback. It has the same native two-credential policy. Older release 62 follows its historical shared-default policy and is not evidence for credential separation.

The final hardware web check again refuses the local default and a different MAC with 401, then accepts the panel's MAC. Its entry page and installed JavaScript match the final bundle. The saved profile is byte-identical to the pre-install readback, with revision 7 and 95% brightness. DHCP remains at the acquired address with a /24 mask. No credential, profile or network settings are written during these read-only checks.

One surrounding browser check is interrupted when a build replaces the generated directory it is reading. That ENOENT result is retained. The affected mode-cue check and the remaining checks are rerun against the finished bundle, with no further generated-file changes during the run. No application assertion or timeout is relaxed.

Final-bundle discovery/access, mode-cue, network and observation browser fixtures pass. Colour, saved Colour cues, cue appearance and intensity fixtures pass before the final custom-code boundary tightening. They are surrounding-flow evidence, not a claim that the complete browser matrix was repeated on release 64. Final MAC sign-in and web code rotation are checked against the exact final bundle. All fixture traffic is intercepted and no controller is contacted.

No controller request or fixture operation is authorized by this update. The A4-S and E16-S scene/playlist gates remain unrun, the coordinator remains stopped, and GitHub push remains blocked. Physical local Admin acceptance requires the operator's check. Private logs and images are retained under `.local/split-access63-20261112-012745/` and the external signed installation stage.
