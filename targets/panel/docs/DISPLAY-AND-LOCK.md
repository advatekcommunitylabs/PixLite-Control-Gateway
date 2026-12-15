# Splash, wake screen and passcode

Offline browser checkpoint, 23 October 2026. Open Display in the web interface. Changes use the existing draft, preview and Save flow. No panel firmware or device transport is implemented.

## Images and wake controls

Upload PNG, JPEG or WebP artwork up to 2 MiB and 4096 × 4096 source pixels. The browser decodes it locally, scales it proportionally to fit within 480 × 480, and re-encodes it as WebP where supported. The normalized data URL is bounded to 700,000 characters. SVG, remote image URLs, corrupt images and over-limit files are rejected. No external image service is used. Re-encoding removes the source file's metadata.

Assign the image to the startup splash, wake screen or both. Choose Fill / crop or Fit whole image. Startup shows a subtle progress bar while local assets and the saved screen are prepared; it hands over automatically when ready. There is no Continue bypass during startup. Preview artwork is a separate still-image view with Continue; Preview startup replays the preparation gate. Remove image clears the draft artwork only until saved. See [startup behaviour and timing limits](STARTUP.md).

The wake screen has an enable switch and one editable prompt. The whole screen wakes on touch, Enter or Space; there is no duplicate wake button or secondary instruction. The first activation consumes the action and never triggers a control beneath the overlay. Earlier button settings remain readable for backup compatibility but no longer affect the screen.

Text uses pure black or white according to sampled artwork luminance, with cover/contain geometry and transparent pixels composited over the panel background. Sampling is cached for at most two image/fit combinations. A local backing is added over mixed imagery when the sampled contrast is insufficient. This is browser sampling, not physical display contrast qualification. The official Advatek logo uses the white or standard variant according to its own background region. Both assets are lossless 240 x 49 WebP files, totalling 5,984 bytes before packaging. See [logo provenance and rights](../mock/assets/README.md).

Idle / wake timeout is Never, 1, 5 or 15 minutes. Auto-lock is a separate timer. A screen can sleep before the lock deadline; waking requests a passcode only if it is locked. Enabling the wake screen does not shorten the chosen auto-lock period. Display brightness remains independent of lighting intensity.

Artwork and non-secret settings persist in browser storage and in exported backups. Backups may now be up to 1 MiB to accommodate normalized artwork. Save, preview, upload, remove, splash, waking and locking do not dispatch output actions.

## Optional passcode

Enable Require a passcode, enter matching 4 to 8 digit values, choose auto-lock and save. A configured passcode can be retained by leaving the fields empty. Changing it requires both new fields to match. Disabling it and saving removes its verifier. Auto-lock options are Never, 30 seconds, 1, 2, 5 or 15 minutes. Inactivity is measured from panel interaction, independently of web configuration. The saved timeout preview advances the panel's idle state through the same check used by the timer.

The panel starts locked when passcode protection is enabled. Manual Lock panel now is also available. The keypad accepts touch buttons and physical digit/backspace/Enter keys. Incorrect codes clear the entry and keep the panel locked. Five failures impose a 30-second in-memory cooldown. Correct unlock resets attempts and changes no output state. Already dispatched lighting actions can finish while the screen is locked.

The browser stores a random 16-byte salt and a PBKDF2-HMAC-SHA-256 verifier with 100,000 iterations, separately from exported configuration. Plaintext passcodes are not stored, logged or exposed through the read-only snapshot. Web Crypto support is required to set a verifier; there is no plaintext fallback. Typed setup values remain transient and are cleared after Save, Discard or import.

Backups exclude the verifier and passcode. Importing protected settings requires a new passcode before saving, even if this browser already has one. Reset demo clears local settings and the verifier. The cooldown is not durable across reloads.

This is a local touchscreen interaction mock, not a production authentication boundary. Web configuration and local Admin settings share an [administrator interaction gate](ADMIN-AND-CUES.md), separate from the operator unlock code; the touchscreen code cannot authorize network changes. Someone with browser access can reset or alter local state. Firmware storage, recovery, durable attempt limits and server-side web authentication remain unimplemented. Physical board memory, image decoding and touch performance are unqualified.

## Verification

The 24 checks in [mock-display-evaluate.js](../tests/mock-display-evaluate.js) use generated test artwork and fake passcodes in a disposable browser context. They cover light/dark artwork, actual logo dimensions, full-screen wake, output invariants and passcode behaviour. Reload that context, then run the four checks in [mock-display-reload-evaluate.js](../tests/mock-display-reload-evaluate.js) to exercise readiness-based startup, protected reload and recovery. The reload check waits for preparation completion and resets the disposable context afterwards. All 28 pass against the production build. Auto-lock boundary decisions are covered by model tests; the browser timeout preview exercises the shared transition without waiting the full configured period.
