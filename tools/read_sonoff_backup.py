#!/usr/bin/env python3
"""Refresh a known 16 MiB Dongle-M ESP32 backup. No erase or flash writes."""

import argparse
import hashlib
import os
import struct
from pathlib import Path

from package_sonoff_installer import (
    APP_OFFSET, BOOT_SELECTION_SHA256, FILESYSTEM_OFFSET, RECOVERY_MARKER,
    check_partitions, installed_image, read_image, sha,
)

SIZE = 16 * 1024 * 1024
BLOCK = 64 * 1024
FRAME = 512
ROOT = Path(__file__).resolve().parents[1]


def reference(path, expected):
    data = read_image(path, SIZE)
    if len(data) != SIZE or sha(data) != expected.lower():
        raise ValueError("Same-unit backup size or SHA-256 mismatch")
    check_partitions(data[0x8000:0x9000])
    if (sha(data[0xe000:0x10000]) != BOOT_SELECTION_SHA256
            or RECOVERY_MARKER not in data[0x10000:APP_OFFSET]):
        raise ValueError("Expected the normal boot selection and Gateway USB recovery")
    return data


def read_block(esp, offset):
    # READ_FLASH accepts packet length and the maximum unacknowledged
    # packet count. A single small packet applies backpressure to the USB
    # bridge. Acknowledge cumulative bytes, never an incomplete packet.
    params = struct.pack("<IIII", offset, BLOCK, FRAME, 1)
    esp.check_command("read flash", esp.ESP_CMDS["READ_FLASH"], params)
    data = bytearray()
    while len(data) < BLOCK:
        frame = esp.read()
        if len(frame) != FRAME:
            raise ValueError(f"Expected {FRAME} bytes, got {len(frame)} at +{len(data):#x}")
        data.extend(frame)
        esp.write(struct.pack("<I", len(data)))
    if esp.read() != hashlib.md5(data, usedforsecurity=False).digest():
        raise ValueError("USB block digest mismatch")
    return data


def current_blocks(esp, baseline, app):
    """Reuse only ranges independently matched by the connected chip."""
    known = bytearray(baseline)
    known[APP_OFFSET:APP_OFFSET + len(app)] = app
    # Compare large unchanged regions first. For a changed region narrow
    # down to the same 64 KiB paced reads as a full transfer.
    span = 1024 * 1024
    for start in range(0, SIZE, span):
        region = known[start:start + span]
        unchanged = esp.flash_md5sum(start, span) == hashlib.md5(region, usedforsecurity=False).hexdigest()
        for offset in range(start, start + span, BLOCK):
            block = known[offset:offset + BLOCK]
            if unchanged or esp.flash_md5sum(offset, BLOCK) == hashlib.md5(block, usedforsecurity=False).hexdigest():
                yield offset, block
            else:
                yield offset, None


def capture(esp, baseline, app, *, compare=False):
    # The stub's MD5 is an independent transport check. SHA-256 identifies
    # the saved artifact. Never fill a short response or join different boots.
    before = esp.flash_md5sum(0, SIZE)
    data = bytearray()
    blocks = current_blocks(esp, baseline, app) if compare else ((i, None) for i in range(0, SIZE, BLOCK))
    for offset, known in blocks:
        try:
            block = read_block(esp, offset) if known is None else known
        except Exception as exc:
            # Report the transaction range, not a guessed failing byte.
            raise RuntimeError(f"USB read failed in block starting at {offset:#x}: {exc}") from exc
        data.extend(block)
        if offset == 0:
            # NVS settings can change between backups. The loader, partition
            # table and boot selector must still belong to the known layout.
            if data[:0x9000] != baseline[:0x9000] or data[0xe000:] != baseline[0xe000:0x10000]:
                raise ValueError("Bootloader, partition table or boot selection changed")
        if len(data) == APP_OFFSET and data[0x10000:] != baseline[0x10000:APP_OFFSET]:
            raise ValueError("USB recovery differs from the same-unit backup")
        # An unexpected installed app makes this the wrong recovery plan.
        # Stop when its last block arrives, before reading the unused tail.
        if offset < APP_OFFSET + len(app) <= len(data) and not data.startswith(app, APP_OFFSET):
            raise ValueError("Readback differs from the expected installed application")
        if len(data) % (1024 * 1024) == 0:
            print(f"Checked {len(data) // (1024 * 1024)} of 16 MiB", flush=True)
    after = esp.flash_md5sum(0, SIZE)
    if before != after or before != hashlib.md5(data, usedforsecurity=False).hexdigest():
        raise ValueError("Full flash digest mismatch. Discarding this read.")
    return data


def read_unit(tool, port, mac, baseline, app, *, compare=False):
    # Specify the tested stub protocol. A failed transfer must not join
    # blocks from another boot, even if the base MAC is unchanged.
    if tool.__version__ != "5.3.1":
        raise ValueError("Use esptool 5.3.1 for this bench reader")
    # Keep the initial baud rate. A direct CP210x link still produced
    # a block checksum error after several MiB at 460800 baud.
    with tool.detect_chip(port=port, baud=115200, connect_attempts=3) as rom:
        try:
            if rom.CHIP_NAME != "ESP32" or bytes(rom.read_mac()).hex() != mac:
                raise ValueError("Wrong ESP32 model or base MAC")
            esp = tool.run_stub(rom)
            if not esp.IS_STUB:
                raise ValueError("The RAM reader is unavailable")
            tool.attach_flash(esp)
            if tool.detect_flash_size(esp) != "16MB":
                raise ValueError("Expected a 16 MiB flash chip")
            esp.flash_set_parameters(SIZE)
            return capture(esp, baseline, app, compare=compare)
        finally:
            tool.reset_chip(rom)


def destination(path):
    path = path.resolve()
    # A sibling checkout can have its own .git directory or a worktree file.
    if (path.is_relative_to(ROOT) or any((folder / ".git").exists() for folder in path.parents)
            or path.suffix.lower() != ".bin" or not path.parent.is_dir()):
        raise ValueError("Choose a private .bin path in an existing folder outside Git checkouts")
    if path.exists():
        raise FileExistsError("Choose a new file. Existing backups are never replaced.")
    return path


def save(path, data):
    # The file contains private settings. Create it only after all reads
    # pass, exclusively, even if another process created it during capture.
    if len(data) != SIZE:
        raise ValueError("Incomplete backup")
    # Publish only after disk readback. A full disk or a power cut can
    # leave a .partial file, never an apparently usable recovery image.
    if path.exists():
        raise FileExistsError("Existing backups are never replaced.")
    partial = path.with_suffix(".bin.partial")
    with open(partial, "xb", opener=lambda name, flags: os.open(name, flags, 0o600)) as output:
        output.write(data)
        output.flush()
        os.fsync(output.fileno())
    digest = sha(data)
    if sha(read_image(partial, SIZE)) != digest:
        raise ValueError("Saved file failed readback. Do not use it for recovery.")
    # A late conflict must not overwrite someone else's backup. Windows
    # rename refuses existing files. On POSIX, use an exclusive hard link.
    if os.name == "nt":
        partial.rename(path)
    else:
        os.link(partial, path)
        partial.unlink()
    return digest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True)
    parser.add_argument("--mac", required=True, help="Expected ESP32 base MAC from this unit's USB identification")
    parser.add_argument("--baseline", type=Path, required=True, help="Previous verified same-unit 16 MiB backup")
    parser.add_argument("--baseline-sha256", required=True)
    parser.add_argument("--installed-app", type=Path, required=True, help="Exact application already on the unit")
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--compare", action="store_true",
                        help="Match known ranges on-chip and transfer changed blocks only. Still verify all 16 MiB.")
    args = parser.parse_args()
    path = destination(args.out)
    baseline = reference(args.baseline, args.baseline_sha256)
    app = installed_image(args.installed_app)
    mac = bytes.fromhex(args.mac.replace(":", "")).hex()
    if len(mac) != 12:
        parser.error("Expected six MAC bytes")
    import esptool
    from serial.tools.list_ports import comports
    ports = [p.device for p in comports() if (p.vid, p.pid) == (0x10c4, 0xea60)]
    if args.port not in ports:
        parser.error("Expected a present local CP210x port")
    data = read_unit(esptool, args.port, mac, baseline, app, compare=args.compare)
    print("Verified 16 MiB backup SHA-256", save(path, data))


if __name__ == "__main__":
    main()
