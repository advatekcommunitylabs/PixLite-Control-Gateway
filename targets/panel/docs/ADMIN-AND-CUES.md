# Web access, device Admin and cue setup

## Touchscreen Admin navigation

Signing in opens the Admin settings menu. Sections appear in this order:

| Section | Settings and actions |
| --- | --- |
| PixLites | Find PixLite controllers over wired ADAR, add a controller, or open scenes and playlists for a saved controller. |
| Configure cues | Create, edit, reorder and remove cues. Available after a controller is saved. |
| Network settings | Manage this panel's Ethernet address and services. Panel discovery controls this panel's name and visibility in Advatek Assistant. |
| Display settings | Adjust brightness, choose the home page and set the interface accent. |
| Sleep screen | Enable automatic sleep, choose the idle timeout and select the screensaver artwork. |
| Language | Choose the local interface language. |
| Factory reset | Clear the panel configuration after acknowledgement and confirmation. |

Back from a section returns to the menu in the current session. Back from
the menu exits Admin. Display and Sleep screen save independently. Back
from Network settings cancels an unconfirmed change started on the touchscreen.

## Screensaver artwork

On the panel, open **Admin settings > Sleep screen**. Select **Labs default**, **Blank** or **Custom image** and press **Save screensaver**. Labs default shows the Advatek Community Labs icon. Blank shows a black screen. The first touch still wakes the screen.

In the web interface, sign in and open **Display > Screensaver** to upload or remove an image. The panel accepts one static PNG, JPEG or WebP up to 256 KiB and 2048 pixels on either side. Images are centred on a black 480 × 480 frame. Check the preview before saving.

You can switch back to Labs or Blank and keep your uploaded image for later. Removing a selected custom image switches to Blank. Factory reset preserves the selection and uploaded image. Configuration backups exclude artwork, so keep the original image file.

## Add a PixLite from the touchscreen

On a fresh panel, tap **Find PixLites** on the setup screen and sign in with
the device Admin code. On a configured panel, use **More > Admin settings >
PixLites > Scan Ethernet**. Discovered controllers remain visible when they
are already saved. A single result is selected automatically. If several
appear, choose a controller by model and address. Tap **Add PixLite** to save
a new controller, or **Scenes & playlists** to browse a saved controller.
An address conflict stays visible and blocks adoption.

For a passwordless controller in HTTP mode, native status and catalogue reads
verify the saved MAC and fetch the data over the same port 80 WebSocket
session. This accommodates controllers that close their HTTP connections
after each reply. Adoption saves only the panel profile and sends no playback
command. Catalogue or authentication failures remain visible.

## Use a web cue on several PixLites

Edit a cue in **Panel pages**. For a file, Live or Blank, use **Add PixLite**
to select another saved controller. **All remaining** includes every other
saved controller. It appears when at least two remain and the entire group
fits. Check the names and addresses before saving.

The editor reuses a group with exactly those members or creates a new group.
Existing groups stay unchanged. You can have eight groups with up to 16
members each. If the group is new, you can also tick members individually.
For file playback, choose a file on each added controller. The same filename
can refer to different media on another controller. Save to apply the draft.

## See which cues are playing

In Gateway panel build 120, open **Cues**. An accent border and a **Playing**
label show which saved scene or playlist matches the latest PixLite status.
The saved web preview highlights the same tiles. A draft or demo is separate.

- A group lights up only when every member reports its assigned file.
- Multiple tiles can match, including two cues with the same settings.
- Pausing, switching files or returning to Live clears the highlight on the
  next read. The panel also clears it if a read fails or reaches ten seconds
  old. With many controllers, slow responses can leave a tile unmarked.

The indicator shows matching playback, regardless of what started it.
Check **Last action** for the result of an earlier command.

## Release 95 touchscreen settings

In release 95, on-device Admin opened a focused Display settings page. More settings opened
the aligned menu for cue setup, Sleep screen, Network settings, Language and
Factory reset. Accent changes preview on the controls and Save button; Back
restores the saved theme. Language changes preserve unsaved display edits.
Refused display saves leave the fields editable. Credentials are unchanged.
See the [offline checks and remaining gates](developer/VALIDATION-PRESETS-NETWORK-ADMIN-2026-11-15.md).
Release 95 was [installed over USB on 16 November](developer/VALIDATION-USB95-2026-11-16.md);
physical UI review remains pending.

## Installed credentials, 12 November 2026

Release 63 separates the two administrator entry points. With no custom credential, web access uses the panel's full Ethernet MAC as twelve hexadecimal characters without separators. Uppercase and lowercase are accepted for this factory code. The on-device Admin code is 000000. Neither default is accepted by the other entry point. A MAC is visible on the network, so the factory web code is predictable; it is not a secret. The web interface can replace it with a custom six to eight digit code. HTTP does not encrypt that code.

Saved custom credentials survive an ordinary upgrade. A legacy shared custom code remains available on both surfaces until the web code is explicitly changed. The legacy record is retained for local access, and web rotations use a separate record. Web rotation invalidates existing administrator generations but does not change the local credential. The optional touchscreen unlock code stays separate from both. Malformed credential records refuse access rather than falling back to a default.

The current source reveals the factory web code for up to two minutes after pressing Web access code. It clears sooner when the view closes, the panel locks or sleeps, or the factory code is replaced. Custom codes are not displayed. This longer display is not yet installed on the physical panel. Backups continue to exclude credentials. See [release 63 validation](developer/VALIDATION-SEPARATE-ACCESS-2026-11-12.md) for the earlier physical evidence.

## Installed groups and group cues

Groups are saved on the panel with the controller roster. Create a group in Groups, select its adopted members and use Save changes. In Panel pages, choose that group as the playback target. Scene and playlist cues keep separate files for each member. Verify controllers in PixLites to list their files. A missing mapping remains editable and keeps the cue hidden from operators. Removing a referenced group is refused.

In the Gateway candidate, choose a file on one controller and use **Copy to others** to select destinations. Only a single match with the same filename and type can replace a selection. Check skipped rows, then save the draft. Copying does not start playback.

Group Live, Blank and Colour cues use the same explicit profile Save. **Confirm touchscreen taps** applies per saved cue, including Blank. It does not delay OSC. Playback skips unavailable members and missing files and shows each result separately. Up to two available members can run concurrently. Timing may vary. Uncertain writes are never retried. Colour still requires compatible layouts for every member.

Only the web editor configures group membership and mappings. Native label, appearance and reorder edits preserve them; selecting a replacement single-controller action deliberately replaces the group binding. Direct native Areas/group browsing, group intensity and mixed playback modes are still tracked as open work. See [group cue validation](developer/VALIDATION-GROUP-CUES-2026-11-12.md).

## Native factory reset candidate, 14 November 2026

The native Admin settings screen adds Factory reset beside Configure cues.
Local Admin authentication, an acknowledgement and a fresh 30-second
confirmation are required. Revision/credential changes cancel the intent;
busy output, networking, saves, reads and pending trial firmware block entry
or execution. Cancel and expiry change no settings or controller output.

Confirmation reserves the shared mutation owner, invalidates administrator
sessions and writes a reset journal. It restarts only after that request is
confirmed. Settings are cleared at boot, before profile, Ethernet, authentication
or web startup. Only application-owned profile (current and legacy), credential,
network, ADAR and custom-logo namespaces are cleared. Firmware, OTA selection, device
identity, filesystem and unrelated NVS namespaces are preserved. Local Admin
returns to 000000 and web access to the Ethernet-MAC default; the optional
operator lock is cleared. No controller command is part of reset.

An interrupted reset resumes the same retained request. Storage/intent errors
keep services stopped rather than loading a partial or migrated stale profile.
An uncertain request holds the running panel until restart for reconciliation;
it cannot be submitted again. Recovery firmware must understand the retained
journal; do not downgrade or erase partitions to bypass a pending reset.

Host storage and native LVGL tests qualify this source only. No physical reset
has been performed and this candidate is not installed.

## Offline browser prototype

The sections below describe the historical shared-code Simulator fixture, starting 24 October 2026. That offline fixture has not yet been migrated to the installed two-credential policy and is not server authentication evidence.

## Initial access and factory reset

Following the 11 November 2026 request, fresh profiles and confirmed factory resets use the shared default admin passcode 000000. The unlocked first-use panel displays it below the configuration address. From 14 November, saving the first controller hides the setup code and its reveal control throughout the browser, including the authenticated web preview and Simulator. More > Configure in browser retains the address. An empty unsaved draft or a disconnected controller does not restore code visibility. Locked, sleeping and startup screens do not reveal it. This browser change does not alter the separate physical-panel retrieval policy or stored credentials.

Use that same passcode for the device web SPA, More > Admin settings and More > Admin settings > Network settings. The web interface starts at a sign-in screen. Normal operator controls use their separate optional touchscreen lock code; that code does not grant admin access.

An authenticated administrator can change the shared code on the web Network page. Changing it invalidates the previous credential and removes the recoverable initial-code display. Custom codes are never displayed. Factory reset clears settings and old credentials, restores the default code 000000, and ends existing sessions. Existing custom credentials survive an ordinary upgrade. Legacy initial 0000 profiles are preserved until changed or reset. Load example venue is a deliberate host-only fixture and uses 0000 for repeatable tests.

Sessions belong to each browser context. Sharing a credential does not broadcast a session grant. Reload, sign-out, expiry and credential changes end access as appropriate. Incorrect administrator codes are rejected without a timed lockout, following the 11 November 2026 request. The separate touchscreen lock keeps its own cooldown. Network Apply and Keep still revalidate authorization and preserve the 120-second rollback flow.

## Backups and local reset

More > Admin settings > Backups & reset points to web Backup > Export configuration. Backups exclude credentials and output state. The authenticated local reset requires acknowledgement and a single-use 30-second confirmation tied to the current admin session and saved revision. Expiry, cancellation or a changed session invalidates it. It clears panel configuration, artwork, networking and credentials, restores the default setup code 000000, and preserves external simulated controller playback and catalogues. It is blocked during an active output request, update, save or network candidate. No PixLite reset or media deletion is dispatched. Forgotten-code recovery remains a separate unimplemented physical-board requirement.

## Scenes and playlists

Web Output controls shows Scenes and Playlists in separate lists. Panel Controls > Play has separate Scenes and Playlists tabs with scrollable media lists. Choosing an item highlights it; explicit Play starts playback. Repeat remains configurable. Missing microSD greys and disables the lists with an error. Connection loss, visibility rules and confirmed deletion retain their existing distinctions.

Displayed names omit .pl and .scn suffixes. Raw filenames remain unchanged in controller requests, bindings, visibility keys and backups. The supplied Advatek Lighting PixLite Mk3 API v1.9, document V20260617 (17 June 2026), explicitly specifies .pl playlists and .scn scenes. Removing those suffixes from protocol identifiers would break compatibility. See [sources](SOURCES.md).

## Cues on the local screen

1. Open More > Admin settings and enter the shared admin passcode.
2. Choose Configure cues, then an existing cue or Add cue on a page with room.
3. Set its label, action and controller or saved group. Choose Next.
4. For Scene or Playlist, choose a file for each selected controller. For Colour, choose the RGB colour and any supported white channels using the wheel and sliders.
5. Save cue. Saving changes configuration without operating an output. Use Done / sign out when finished.

The local editor supports scene, playlist, colour, Live and Blank cues. Cue and media lists may scroll; forms remain fixed at 480 x 480. The browser mock uses native text input for labels. A native touchscreen keyboard still needs firmware implementation and testing.

The web Panel pages editor manages the same cues, including colour values, page layout, icons, visibility, bindings and confirmation wording. A local save updates the web profile. If the web editor has unsaved changes, it retains them and asks the administrator to resolve the saved-profile conflict. Reauthentication must not restore an older committed profile over a remote reset.

## Stored colour cues

A colour cue stores its RGB value, two bounded white values and the pixel type/white-role metadata under `colour`. Unused white values do not become RGB channels. RGBW and RGBWX preserve independent white channels; RGBCCT still requires explicit warm/cool assignment per controller. Incompatible groups and unknown layouts are blocked.

Cue execution uses the existing command guards, optional confirmation policy, captured request values and per-controller outcomes. A layout change requires editing the colour cue before it can run. Saving, browsing, reconnecting, signing in and resetting never send an output command. Existing intensity overrides remain independent of colour playback.

## Evidence and implementation limits

The host mock retains the initial provisioning code in local browser storage so the simulated physical panel can display it after reload. After a custom code change, only its salted verifier is retained. Initial codes, verifiers and sessions are excluded from backups, diagnostic snapshots and BroadcastChannel payloads. Browser storage is not a production secret store or authentication boundary.

Firmware must enforce shared-credential authorization on every configuration endpoint, keep remote and local sessions distinct, implement protected credential storage, and control physical-only provisioning-code display. The current mock does not qualify any of those firmware or server properties.

The revision is covered by existing model/browser regressions plus `tests/mock-admin-cues-evaluate.js` and `tests/mock-embedded-spa-evaluate.js`. The latter runs against the actual compacted embedded build without host snapshot APIs or Simulator code. Run all evaluators in disposable local contexts only; generated test credentials must not be logged.

## Installed cue-editor catalogue loading

Opening a file cue in Panel pages, changing its saved controller, or selecting a saved group automatically requests missing catalogues through the existing authenticated controller-verification endpoint. Reads are serialized and bounded by that endpoint. Only saved MAC/address pairs are eligible; unsaved controller edits cannot redirect a read. There is no background polling or automatic retry after a failure.

The editor shares the MAC/address/profile-revision catalogue cache across individual and group bindings. Loading, failed transport, missing microSD and incomplete responses retain existing files and mappings. A complete empty catalogue removes available choices but preserves the saved mapping for repair. Hidden controller files are excluded. Late results cannot fill another controller's list or cross an administrator session boundary.

Operator password and Refresh are available beside the cue's media controls. Passwords are cleared after use, do not enter the draft, and do not arm temporary native credentials. Choosing media edits the draft only. Save remains explicit, and playback still requires its existing checks and confirmation. See [12 November catalogue validation](developer/VALIDATION-CUE-MEDIA-2026-11-12.md).
