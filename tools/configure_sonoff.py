#!/usr/bin/env python3
"""Provision a gateway over its local USB serial port without storing secrets."""

import argparse
import base64
from getpass import getpass
import hashlib
import json
from pathlib import Path
import re
import time


STATUS_REPLIES = {
    b"Unconfigured", b"Configured", b"Queued", b"Waiting for site time", b"Wired HTTPS unavailable",
    b"Identity, media or action rejected", b"Cue expired", b"Busy", b"Outcome unknown",
    b"Accepted, confirmation unavailable", b"PixLite status confirmed",
    b"Playback accepted, intensity unconfirmed",
}
REPLY_LINE = re.compile(rb"(?:\d{2}:\d{2}:\d{2}(?:\.\d{3})?(?:-\d+(?:/\d+)?)? )?PixLite(Status|Config) ([^\r\n]+)\r?\n")


def read_profile(path):
    profile = json.loads(path.read_text(encoding="utf-8-sig"))
    if not isinstance(profile, dict) or "token" in profile:
        raise SystemExit("Use a profile JSON object without a token field")
    password = getpass("PixLite Operator password: ")
    if not password:
        raise SystemExit("Enter a nonempty Operator password")
    digest = hashlib.sha256(password.encode("utf-8")).digest()
    profile["token"] = base64.urlsafe_b64encode(digest).decode("ascii").rstrip("=")
    # The upstream console accepts printable ASCII. JSON escapes preserve Unicode filenames.
    payload = json.dumps(profile, ensure_ascii=True, separators=(",", ":")).encode("ascii")
    if len(payload) > 480:
        raise SystemExit("The encoded profile exceeds 480 bytes")
    return b"PixLiteConfig " + payload


def exchange(port, command, verb, accepted):
    port.write(command + b"\n")
    deadline = time.monotonic() + 4
    line = bytearray()
    too_long = False
    while time.monotonic() < deadline:
        # A serial timeout can return half a line. Keep it until the newline arrives.
        fragment = port.readline(2048)
        too_long = too_long or len(line) + len(fragment) > 2048
        if not too_long:
            line.extend(fragment)
        if fragment.endswith(b"\n"):
            match = None if too_long else REPLY_LINE.fullmatch(line)
            if match and match[1] == verb and match[2] in accepted:
                return match[2]
            line.clear()
            too_long = False
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True, help="Local USB serial port, for example COM8")
    parser.add_argument("--profile", type=Path, help="Local JSON file without credentials. Omit for status.")
    args = parser.parse_args()
    try:
        import serial
    except ImportError:
        raise SystemExit("Install pyserial to use the USB commissioning tool") from None
    command = read_profile(args.profile) if args.profile else None
    with serial.Serial(port=None, baudrate=115200, timeout=0.2, write_timeout=2) as port:
        # Keep bootloader control lines inactive on USB bridges that expose them.
        port.dtr = False
        port.rts = False
        port.port = args.port
        port.open()
        port.reset_input_buffer()
        reply = exchange(port, b"PixLiteStatus", b"Status", STATUS_REPLIES)
        if reply is None:
            raise SystemExit("No gateway reply. Check the installed firmware and the USB port.")
        if command is not None:
            reply = exchange(port, command, b"Config", {b"saved", b"rejected"})
            if reply is None:
                raise SystemExit("Save could not be confirmed. Verify the profile before retrying.")
        # Only print a known acknowledgement. Never repeat an echo, token or runtime log.
        print(reply.decode("ascii"))
        raise SystemExit(int(reply == b"rejected"))


if __name__ == "__main__":
    main()
