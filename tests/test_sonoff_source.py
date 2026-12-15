"""Source checks run offline and never open a serial port."""

from io import BytesIO
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_sonoff_source import check_source
from audit_sonoff_sdk import linked
from package_sonoff_source import add_tls_notice, build_input


class SourceTests(unittest.TestCase):
    revision = "a" * 40
    digest = "b" * 64

    def archive(self, omit="", extra="", logo="test"):
        stream = BytesIO()
        with ZipFile(stream, "w") as archive:
            archive.writestr("BUILD.txt", f"Gateway {self.revision}\nFactory SHA-256 {self.digest}\n")
            for name in ("Gateway/LICENSE", "Gateway/tools/prepare_sonoff.py",
                         "FIRMWARE-NOTICES.txt", "LICENSES/Apache-2.0.txt", "LICENSES/LGPL-2.1.txt",
                         "SDK-NOTICES.txt", "LICENSES/picolibc.txt",
                         "Gateway/installer/brand-notice.txt", "cJSON/LICENSE", "Tasmota/LICENSE.txt",
                         "Tasmota/tools/unishox/compress-html-uncompressed.py", "Tasmota/tools/unishox/unishox.py",
                         "Tasmota/lib/libesp32_lvgl/lvgl/include/lvgl/debugging/test/lv_test.h",
                         "Tasmota/tasmota/pixlite_workspace.h", "Tasmota/tasmota/user_config_override.h", extra):
                if name and name != omit:
                    archive.writestr(name, logo if name.endswith("brand-notice.txt") else "test")
            for ext in ("cpp", "h"):
                name = "Tasmota/lib/lib_ssl/tls_mini/src/WiFiClientSecureLightBearSSL." + ext
                if name != omit:
                    archive.writestr(name, "/* Modified by Advatek Community Labs on 2026-12-15 */")
        return stream

    def test_factory_and_revision_are_independent(self):
        check_source(self.archive(), self.revision, self.digest)
        for revision, digest in [(self.revision, "c" * 64), ("d" * 40, self.digest)]:
            with self.assertRaisesRegex(ValueError, "does not match"):
                check_source(self.archive(), revision, digest)

    def test_sdk_inventory_only_counts_allocated_archive_members(self):
        sample = r"""
 .text 0x40080000 0x8 discarded.a(example.o)
Linker script and memory map
 LOAD ignored.a
 .text 0x40080000 0x8 C:\ESP Tools\libcore.a(example.o)
 .rodata 0x3f400030 0x12 /opt/esp/lib/libpp.a(regular.o)
 .xtensa.info 0x00000000 0x8 /sdk/libmesh.a(debug.o)
 .data 0x3ffb0000 0x0 /sdk/libempty.a(empty.o)
Cross Reference Table
 .text 0x40080000 0x8 /sdk/libother.a(other.o)
"""
        self.assertEqual(linked(sample), {"C:/ESP Tools/libcore.a", "/opt/esp/lib/libpp.a"})
        for invalid in ("", "Linker script and memory map\nLOAD /sdk/libexample.a"):
            with self.assertRaises(ValueError):
                linked(invalid)

    def test_build_dependency_and_notices(self):
        with self.assertRaisesRegex(ValueError, "Superseded"):
            check_source(self.archive(logo="private prototype"), self.revision, self.digest)
        for name in ("Tasmota/tools/unishox/compress-html-uncompressed.py", "Tasmota/LICENSE.txt",
                     "FIRMWARE-NOTICES.txt", "LICENSES/Apache-2.0.txt", "LICENSES/LGPL-2.1.txt",
                     "SDK-NOTICES.txt", "LICENSES/picolibc.txt",
                     "Tasmota/lib/lib_ssl/tls_mini/src/WiFiClientSecureLightBearSSL.h",
                     "Tasmota/lib/libesp32_lvgl/lvgl/include/lvgl/debugging/test/lv_test.h",
                     "Gateway/installer/brand-notice.txt", "cJSON/LICENSE"):
            with self.subTest(name=name), self.assertRaisesRegex(ValueError, "Missing"):
                check_source(self.archive(omit=name), self.revision, self.digest)

    def test_tls_rebuild_accepts_only_the_exact_packaging_change(self):
        with TemporaryDirectory() as folder:
            source, built = Path(folder) / "source", Path(folder) / "built"
            body = b"/*\nUpstream copyright */\nint flags;\n"
            source.write_bytes(body)
            built.write_bytes(body)
            add_tls_notice(source, built, "2026-12-15")
            marked = source.read_bytes()
            self.assertIn(b"2026-12-15", marked)
            self.assertTrue(marked.endswith(body[2:]))
            built.write_bytes(marked)
            source.write_bytes(body)
            add_tls_notice(source, built, "2026-12-15")
            self.assertEqual(source.read_bytes(), marked)
            for changed in (marked + b"int extra;", marked.replace(b"2026", b"2025")):
                built.write_bytes(changed)
                source.write_bytes(body)
                with self.assertRaisesRegex(ValueError, "Different build input"):
                    add_tls_notice(source, built, "2026-12-15")

    def test_unexpected_payload(self):
        with self.assertRaisesRegex(ValueError, "Unexpected"):
            check_source(self.archive(extra="lib/Fonts/Tiny3x3a2pt7b.h"), self.revision, self.digest)
        self.assertFalse(build_input("lib/Fonts/Tiny3x3a2pt7b.h"))
        for name in ("stock.bin", "serial.log", "device.key", "other.zip", "../escape", "C:/path", r"..\file"):
            with self.subTest(name=name), self.assertRaisesRegex(ValueError, "Unexpected"):
                check_source(self.archive(extra=name), self.revision, self.digest)

    def test_sdk_filter_preserves_licences_and_build_inputs(self):
        for name in ("examples/LICENSE", "lib/test/COPYING.txt", "tools/unishox/unishox.py",
                     "lib/libesp32_lvgl/lvgl/include/lvgl/debugging/test/lv_test.h", "tasmota/tasmota.ino"):
            self.assertTrue(build_input(name))
        for name in ("lib/examples/viola.h", "tests/sample.mp3", "doc/output.gif", "lib/berry.exe"):
            self.assertFalse(build_input(name))


if __name__ == "__main__":
    unittest.main()
