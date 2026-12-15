# Troubleshooting

| Problem | Check |
| --- | --- |
| No USB port appears | Use a data-capable cable, the documented panel connector and power arrangement. Close other serial tools. Do not install an unrelated driver. |
| Web page will not open | Check Ethernet, the panel's current IP/subnet and a reachable computer address. Use **http://** by default. |
| Address starts with 169.254 | This can be AutoIP on a network without DHCP. Check both devices' addresses and masks. |
| Cannot open local Admin settings | Factory code is **000000**. A saved custom code takes precedence. |
| Cannot sign in to the web interface | Use the panel's **Web access code**, not local Admin or screen-lock code. Custom codes are not shown. |
| Controller verification fails | Check Ethernet, controller identity and Operator access. HTTP needs no clock. For explicitly selected HTTPS, also check trust and the panel clock. Keep the exact error. Never bypass certificate verification. |
| Scenes/playlists are unavailable | Verify the selected controller, its microSD and media visibility. A failed read is not proof of an empty card. |
| Control is disabled | Read the explanation. Access, layout, connectivity or capability may be unavailable. Unknown readings are not healthy values. |
| Update outcome is uncertain | Check the running release and boot status before repeating an update. Keep the original error. |

## The panel can see a PixLite but cannot read its files

Check the controller's identity and Operator access first. Once verification
succeeds, refresh the file list and check that the controller can read its
microSD card. The browser Simulator cannot verify a physical controller.

## Report a problem

Include the panel model, firmware release, page, exact error and steps to
reproduce it. Exclude access codes, credentials and private captures.
Third-party hardware and Community Labs projects are outside Advatek Technical
Support's product support scope.

Next: [Try the preview](preview.md).
