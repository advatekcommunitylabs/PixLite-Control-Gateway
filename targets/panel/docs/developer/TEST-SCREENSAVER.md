# Screensaver hardware test

Use a YC-SM43P with a signed test build that includes [the screensaver change](https://github.com/advatekcommunitylabs/PixLite-Mk3-Touch-Panel/commit/526f9d95591ff981a10430bd315c39af567b16a0). Check the installed firmware version before starting. The stock installer for release 103 predates this feature.

Use a bench panel that can be factory reset. Export any configuration you need to keep and retain the original artwork file separately. Allow automatic sleep or open **More > Sleep screen** to check each saved selection.

- [ ] Select **Labs default** in **Admin settings > Sleep screen** and save. Check that the standalone Labs icon is centred on a black screen. The first touch should wake the screen without activating a control.
- [ ] Select **Blank** and save. Check that no artwork is shown and that touch still wakes the panel.
- [ ] Sign in to the web interface and open **Display > Screensaver**. Upload a static PNG, JPEG or WebP within the stated limits, check the preview and save. Confirm the panel shows the image with its proportions preserved.
- [ ] Switch from **Custom image** to **Blank** and back. Check that the uploaded image is still available without uploading it again.
- [ ] Restart with **Custom image** saved. Confirm the selection and artwork survive reboot.
- [ ] Factory reset the bench panel. After setup, confirm **Custom image** is still selected and the same artwork is shown.
- [ ] Remove the active custom image in the web interface and save. Confirm the panel switches to **Blank** and the removed image is no longer selectable.

Record the panel model, firmware version and result for each step in the testing pull request. Include a photo if the LCD differs visibly from the browser preview.

## First-use commissioning

- [ ] From the panel, open **Admin settings > PixLites**, scan Ethernet and add the T8. Confirm it is listed as saved and remains saved after reboot. If Add fails, record the exact message and installed firmware version.
- [ ] With no saved controllers, create and label a cue in web **Panel pages**. Confirm it is visible but inactive in **Draft preview**. Keep the tab open, save a PixLite, then bind the draft cue and save it. Confirm the bound cue survives reload.
