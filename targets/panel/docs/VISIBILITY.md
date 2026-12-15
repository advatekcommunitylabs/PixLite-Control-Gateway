# Operator visibility

Offline mock checkpoint, 23 October 2026. Open Visibility in the web configuration. Checked items are visible. Changes stay in a draft until Save to panel; Draft preview shows the proposed panel with output actions disabled.

## What can be hidden

- Command types: scenes, playlists, colour, Pixel intensity, Aux intensity, Blank outputs and Return to Live.
- Individual cue buttons, independently of their configured command. The same toggle is available in the cue editor.
- Individual scene and playlist files for each controller.

These settings apply to panel operation and web Output controls. Configuration lists retain every item so users can restore it. Hiding a cue or file does not delete its configuration, media binding or underlying controller file. Hidden cues still count toward the six-cue page limit. Hiding commands is a presentation preference, not authentication or an access-control mechanism.

## How the rules combine

A cue appears only when its own toggle is on, its command type is visible, and every bound media file is visible for the relevant controller. For example, hiding `Evening.pl` on Facade removes it from Facade and group file selections and hides a group cue bound to that file. It remains available when selecting Garden alone unless hidden there too. A checked cue can therefore show a Hidden status if a command or file rule suppresses it.

Command toggles also remove the corresponding panel tabs, device shortcuts and web controls. If all commands or all cues on a page are hidden, an empty-state message points to web Visibility settings. Panel navigation and web configuration remain available. Intensity visibility continues to respect Aux output configuration; enabling its visibility does not make an input port eligible.

Save, draft preview, import, hiding and restoring never dispatch output actions. Hiding does not stop current playback or cancel an already dispatched simulated action. File selections made unavailable by visibility are cleared before playback; restoring visibility does not replay anything. Missing microSD errors remain separate from an empty list caused by hidden files.

## Saved data and compatibility

The optional `visibility` object contains explicit command booleans and per-device lists of hidden scene/playlist filenames. Cue `visible` defaults to true. Older backups without these fields retain all existing controls. Browser persistence and redacted backup/import preserve visibility; import still updates a draft only.

Validation rejects invalid command keys, non-boolean switches, unknown devices, malformed or overlong filenames, and duplicate hidden-file entries. Valid controller-provided names need not belong to the built-in sample inventory. Export whitelists known fields and does not include credentials. No controller `fileAttr` request, discovery change or firmware operation is implemented. These preferences belong to this offline panel mock and do not change visibility on a PixLite or in Assistant.

## Catalogue lists and long names

Output controls > Choose visible media opens this page. Uncheck individual scene or playlist files. **Show all scenes** and **Show all playlists** clear that controller's exclusions in the draft and enable the corresponding command type. Save applies the choice; nothing plays. New files from subsequent complete catalogue reads join the list automatically unless excluded. Cue-specific visibility remains independent.

A complete successful read removes deleted files from selections automatically. Failed, malformed, partial or disconnected reads must retain the last complete cache. The browser mock supplies local catalogue snapshots only; no live polling client is implemented. Hidden-file preferences and cue bindings remain for repair or restoration and do not delete files.

Use raw filenames as identities and hide their extensions in labels. The API bounds a filename to 63 UTF-8 octets, including its extension (Advatek Lighting, PixLite Mk3 API v1.9, V20260617, sections 7.7 and 7.9.5). Web labels wrap, including long words. Panel rows show up to two lines. Selecting a file exposes its full friendly name in the paged notice before Play, so similarly prefixed names can be distinguished. Visible labels are never used as truncated playback identifiers.

The 24 October audit passes 17 catalogue/visibility interaction checks and seven additional narrow-layout checks at 390 pixels, including two distinct 63-byte names. These are browser fixture checks, not live-controller polling evidence.
