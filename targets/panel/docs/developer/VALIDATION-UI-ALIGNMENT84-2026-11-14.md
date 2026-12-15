# Alignment, hardware preview and clipped icons, 14 November 2026

## UI and build corrections

Refresh and Back share one aligned header row. Refresh has a 44 by 44 touch target and a neutral 24-pixel icon; Back remains labelled. Controller captions and selectors use the full 448-pixel content width below the header. Scenes, Playlists and paging controls share 48-pixel heights and 8-pixel gaps, including matching 164-pixel native/browser tabs. Existing primary actions remain at the right.

The web preview now has a flat black bezel around a square active LCD. The bezel sits outside the 480 by 480 coordinate space and retains responsive scaling. Its proportions follow the supplied panel photographs; physical enclosure dimensions have not been measured. The [Portworld product reference](https://portworld-solu.com/portfolio-item/yc-sm43p-esp32-4-smart-touch-panel/) confirms the model's square 480 by 480 display. No sensor functionality is inferred from its enclosure.

A fresh ESP build found four project headers missing from `prepare_sdk.py`: caption, read-failure, readback and spacing helpers. The overlay now includes them. A regression checks that every copied file's project-local header dependency is included, preventing incremental SDK copies from concealing this omission.

## Chevron corruption

The user observed vertical stripes on the physical Cues and Devices right arrows while the Controls arrow remained readable. All three already referenced the same `art_chevron_right` asset through the same image helper. The release 82 and release 83 chevron masks were byte-identical and had the expected dimensions.

The pinned LVGL 8.4 renderer has an optimized A8 path when no mask is active. With a mask active it enters the general conversion path, whose `convert_cb` has no A8 branch. A focused test reproduces the resulting corruption by drawing the actual chevron under a clipping mask beside an independently expanded RGB565-plus-alpha reference. The unmasked control has zero pixel differences; the clipped A8 image has 290 differences. The failing frame and exact source are retained privately.

The artwork exporter now emits shared icons as white RGB565 plus the original 8-bit alpha. Existing recolouring and licensed SVG artwork are retained. The supported colour-plus-alpha conversion path handles clipped rendering correctly. Full-screen logos retain their compact masks. A generated compile guard requires the existing native RGB565 colour order. The LVGL dependency itself is unchanged.

With the correction, both masked and unmasked chevrons have zero pixel differences against the reference. All 16 native host scenarios pass, producing 58 actual LVGL frames with the existing 96 KiB pool and bounded colour wheel. This regression establishes the clipping fix offline; physical confirmation of the affected arrows remains required after installation.

## Evidence and delivery

Private build, signed-image, USB and comparison records are referenced by `.local/current-release83.txt` and `.local/current-release84.txt`. Release 83 was installed and separately read back valid, retaining the release 82 fallback, profile, NVS, storage, identity, bootloader and partition table. It is the intermediate alignment/bezel image, before the icon-format correction.

Strict TypeScript, catalog validation and all 102 Node tests pass. The final web assets pass the unchanged raw and stored-size limits. Twelve intercepted browser layouts pass across Chromium, Firefox and WebKit, covering header alignment, icon geometry, long names, square LCD bounds, external bezel, navigation combinations and zero implicit output. The final web assets are shared by releases 83 and 84; the latter changes only generated native icon representation.

No controller playback, controller configuration mutation or GitHub push is part of this check. Playlist discovery/readback and physical icon acceptance are recorded separately from the offline results. The A4-S/E16-S output and restoration release gates remain open.

## USB installation

Release 84 was signed and verified for the existing 395HSD board, silicon revision, profile schema and storage layout. Its 1,445,888-byte signed image has SHA-256 `27488833d7877773328e82a3bc49b8674e6a8a22b77fcad37b6e1bf5b74638ae`. All 60 overlay files match the build inputs, the generated web header matches the verified final asset package, and the effective hardware/signing configuration and board support match release 82.

The USB installation wrote only the inactive application slot and its 4 KiB selection page. Application readback matched before selection. Boot reported its display frame, touch pointer and web server ready and accepted the trial. A separate USB verification found release 84 valid in `ota_1` at sequence 26, retained release 83 in `ota_0`, and passed a second boot. Profile, NVS, storage, identity, bootloader and partition bytes were preserved. Release 82 and earlier signed images remain archived privately. Both USB helpers exited normally and closed their serial handles.

The fresh SDK build initially exposed the missing overlay headers above. A later compiler process crashed internally while compiling the unchanged vendor LCD driver; the subsequent build completed without changing that driver or compiler configuration. Failed build logs, failed masked-icon frames and the corrected source/results are retained. Neither failure caused a device-write retry.

Installed physical arrow appearance remains subject to the user's check of Main cues and Devices. The offline clipping regression does not establish physical display behaviour by itself.

## Installed catalogue checks

The release 84 workspace was opened in Edge and signed in. Ethernet status was read and the panel clock set through its existing UI for this boot's certificate checks. The saved profile remains revision 14 with two controllers. One explicit verification was attempted for each saved E16-S and A4-S. Both returned `Controller identity or Operator read could not be verified`. Their saved numeric addresses responded to ICMP and their neighbour MACs matched the saved identities, establishing reachability only.

The preview's Playlists tab remains Unverified and requests controller verification; it does not claim an empty catalogue or allow playback. A separate PC-side HTTPS diagnosis using the approved CA and MAC certificate name failed during certificate-purpose verification on both controllers, before any HTTP request. This finding does not establish the cause of the panel's separate identity/Operator-read failure. No certificate checks were bypassed, credentials guessed, controller settings changed or playback attempted.

Playlist loading is therefore not qualified. Its remaining blocker is the controller verification path, not the completed USB update. The final browser state and read-only diagnostic records are retained privately, with Edge left open for review.
