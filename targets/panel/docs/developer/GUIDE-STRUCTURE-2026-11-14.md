# Guide structure review, 14 November 2026

The eleven-page guide now identifies the Portworld YC-SM43P, ESP32-S3,
4-inch 480 by 480 Ethernet panel. Its order is hardware, initial installation,
connection/verification, cue setup, display/access, operation and maintenance.
The README uses the same hardware-specific listing and current prototype status.

The canonical Contact Closure Trigger README and Arduino guide at local commit
`614dc5c` informed the hardware-first steps. Their firmware and board settings
were not reused. The agreed panel route is a browser USB installer with an
offline fallback, using prebuilt ESP-IDF firmware. Its provisioning, backup,
distribution and recovery work remains specified, not implemented.

The guide corrects historical claims that firmware does not exist, that web
and local admin share a default code, and that native localization is complete.
Release 84 installation is separated from unresolved live catalogue verification,
physical UI acceptance and A4-S/E16-S output/restoration gates. Existing guide
images remain illustrative Simulator/supplier fixtures, not current LCD captures.

## Verification

- Strict TypeScript checks and `git diff --check` pass.
- All eleven generated pages pass local link checks.
- Chromium, Firefox and WebKit each pass 132 page/theme/size combinations and
  eight interaction flows, totalling 396 combinations and 24 flows.
- Checks cover six viewport sizes, both themes, images, contents anchors,
  notices, navigation, printing, Markdown download, offline preview sign-in,
  zero preview output after setup, storage denial and browser errors.
- Desktop/phone home captures were reviewed in Chromium, and the phone capture
  was also reviewed in WebKit. The existing functional CSP remains enforced;
  only WebKit's separate screenshot context uses the existing CSP bypass.

The initial combined run completed Chromium, then timed out clicking Firefox's
theme toggle. A diagnostic repeat added failure-context logging only and
completed Firefox and WebKit without site changes. The timeout's cause is
unconfirmed; it is not omitted from the result.

Private evidence is referenced by `.local/current-guide-structure.txt`.
Build/test adapters changed only the repository root, fresh guide/report output
paths and the accepted offline preview path. The preview came from the release
83 normal build, shared with release 84. Fixed build outputs and installed
hardware were untouched. No installer, firmware, controller test, upload,
GitHub push or publication is part of this work.
