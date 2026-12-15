# Later updates

Routine updates are intended to use the panel's web interface over Ethernet,
without a USB cable or compiler. They update the **Touch Panel**, not the PixLites.

> **Release qualification pending.** Signed application staging is implemented
> in the development firmware. Physical update and recovery checks are
> required before distribution.

## Intended update steps

1. Export your configuration in **Backup**. Record the current release and
   keep access codes separately; they are excluded from the backup.
2. Obtain the signed **application update** for the exact panel model and
   supported starting version. A bootloader or full-flash image is a different file.
3. Sign in with the **web access code** and open **Firmware update**.
4. Choose **Check firmware status**, then **Choose .bin file** and
   **Stage signed app**. Staging checks the file and keeps it in memory. Clear discards it.
5. Choose **Select for next boot** to write the verified app to the inactive
   slot. This replaces the previous fallback app. Keep power stable, then
   follow the release’s restart instructions.
6. Reconnect and check the actual running release and confirmed boot.
   This browser tab remembers the expected release and slot across a reconnect.
   Check display, touch, networking and saved settings before returning to service.

A finished upload or selected boot slot does not prove the new firmware is
running. Keep power stable. If the result is uncertain, read firmware status
before attempting another update.

## Recovery

If the old version returns, retain the reported error and release number.
If programming is interrupted, the current confirmed app can remain available
while recovery firmware is missing and profile saves are paused. Check firmware
status, then install a compatible update to restore the fallback. If web access
is unavailable, use the matching [USB installation path](installation.md).

The Simulator's firmware demonstration does not write a physical panel.

Next: [Troubleshooting](troubleshooting.md).
