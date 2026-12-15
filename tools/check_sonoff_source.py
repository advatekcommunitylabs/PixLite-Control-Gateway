"""Check the reviewed source ZIP in place, without executing or extracting its contents."""

from pathlib import PurePosixPath
import sys
from zipfile import ZipFile


def check_source(path, revision, digest):
    with ZipFile(path) as archive:
        entries = archive.infolist()
        names = {entry.filename for entry in entries}
        if len(names) != len(entries) or sum(entry.file_size for entry in entries) > 512 * 1024**2:
            raise ValueError("Duplicate or oversized source archive")
        for name in names:
            file = PurePosixPath(name)
            if (file.is_absolute() or ".." in file.parts or "\\" in name or ":" in name
                    or file.name == "Tiny3x3a2pt7b.h"
                    or file.suffix.lower() in {".bin", ".exe", ".key", ".pfx", ".log", ".zip"}):
                raise ValueError("Unexpected source archive member")
        for name in ("BUILD.txt", "Gateway/LICENSE", "Gateway/tools/prepare_sonoff.py",
                     "FIRMWARE-NOTICES.txt", "LICENSES/Apache-2.0.txt", "LICENSES/LGPL-2.1.txt",
                     "SDK-NOTICES.txt", "LICENSES/picolibc.txt",
                     "Tasmota/tools/unishox/compress-html-uncompressed.py", "Tasmota/tools/unishox/unishox.py",
                     "Tasmota/lib/libesp32_lvgl/lvgl/include/lvgl/debugging/test/lv_test.h",
                     "Gateway/installer/brand-notice.txt", "cJSON/LICENSE", "Tasmota/LICENSE.txt",
                     "Tasmota/tasmota/pixlite_workspace.h", "Tasmota/tasmota/user_config_override.h"):
            if name not in names or archive.getinfo(name).file_size == 0:
                raise ValueError(f"Missing firmware source or notice {name}")
        if b"private prototype" in archive.read("Gateway/installer/brand-notice.txt"):
            raise ValueError("Superseded private logo notice")
        if archive.getinfo("BUILD.txt").file_size > 16384:
            raise ValueError("Oversized firmware source description")
        lines = archive.read("BUILD.txt").decode("utf-8").splitlines()
        if f"Gateway {revision}" not in lines or f"Factory SHA-256 {digest}" not in lines:
            raise ValueError("Firmware source does not match the selected revision and factory image")
        for ext in ("h", "cpp"):
            tls = "Tasmota/lib/lib_ssl/tls_mini/src/WiFiClientSecureLightBearSSL." + ext
            if tls not in names or not archive.read(tls).startswith(b"/* Modified by Advatek Community Labs on "):
                raise ValueError("Missing TLS modification notice")
        if archive.testzip() is not None:
            raise ValueError("Corrupt source archive")


if __name__ == "__main__":
    check_source(*sys.argv[1:])
