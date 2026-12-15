"""Host tests for the read-only Dongle-M backup procedure. No serial port."""
import hashlib
import io
import struct
from pathlib import Path
import sys
import tempfile
import unittest
from contextlib import nullcontext, redirect_stdout
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import read_sonoff_backup as backup


class BackupTest(unittest.TestCase):
    def setUp(self):
        self.rom = Mock(CHIP_NAME="ESP32")
        self.rom.read_mac.return_value = (2, 1, 2, 3, 4, 5)
        self.unit = Mock(IS_STUB=True)
        self.tool = Mock()
        self.tool.__version__ = "5.3.1"
        self.tool.detect_chip.return_value = nullcontext(self.rom)
        self.tool.run_stub.return_value = self.unit
        self.tool.detect_flash_size.return_value = "16MB"
        self.flash = bytearray(backup.SIZE)
        self.baseline = bytes(self.flash)
        self.flash[0x9000] = 5  # mutable NVS
        self.flash[backup.APP_OFFSET] = 0xe9
        self.unit.ESP_CMDS = {"READ_FLASH": 0xd2}
        self.unit.check_command.side_effect = self.begin_block
        self.unit.read = self.receive
        self.unit.write = self.ack
        self.offset = self.received = self.acknowledged = 0
        self.digest = hashlib.md5(self.flash, usedforsecurity=False).hexdigest()
        self.unit.flash_md5sum.return_value = self.digest

    def begin_block(self, name, command, params):
        self.assertEqual((name, command), ("read flash", 0xd2))
        offset, size, frame, window = struct.unpack("<IIII", params)
        self.assertEqual((offset, size, frame, window), (self.offset, 65536, 512, 1))
        self.received = self.acknowledged = 0

    def receive(self):
        self.assertEqual(self.received, self.acknowledged)
        if self.received == backup.BLOCK:
            start = self.offset
            self.offset += backup.BLOCK
            return hashlib.md5(self.flash[start:self.offset], usedforsecurity=False).digest()
        start = self.offset + self.received
        self.received += backup.FRAME
        return self.flash[start:start + backup.FRAME]

    def ack(self, value):
        self.acknowledged, = struct.unpack("<I", value)
        self.assertEqual(self.acknowledged, self.received)

    def read(self, *, compare=False):
        try:
            with redirect_stdout(io.StringIO()):
                return backup.read_unit(self.tool, "mock", "020102030405", self.baseline, b"\xe9", compare=compare)
        finally:
            self.tool.reset_chip.assert_called_once_with(self.rom)

    def test_verified_read(self):
        self.assertEqual(self.read(), self.flash)
        self.tool.detect_chip.assert_called_once_with(port="mock", baud=115200, connect_attempts=3)
        self.unit.change_baud.assert_not_called()
        self.assertEqual(self.unit.flash_md5sum.call_count, 2)
        self.assertEqual(self.unit.check_command.call_count, backup.SIZE // backup.BLOCK)

    def range_digest(self, start, size):
        return hashlib.md5(self.flash[start:start + size], usedforsecurity=False).hexdigest()

    def enable_range_reads(self):
        self.unit.flash_md5sum.side_effect = self.range_digest

        def select_block(name, command, params):
            self.offset = struct.unpack("<IIII", params)[0]
            self.begin_block(name, command, params)

        self.unit.check_command.side_effect = select_block

    def test_compare_reads_changed_settings_and_tail(self):
        self.flash[-1] = 7
        self.enable_range_reads()
        self.assertEqual(self.read(compare=True), self.flash)
        self.assertEqual(self.unit.check_command.call_count, 2)

    def test_compare_requires_expected_recovery(self):
        self.flash[backup.APP_OFFSET - 1] = 1
        self.enable_range_reads()
        with self.assertRaisesRegex(ValueError, "USB recovery"):
            self.read(compare=True)

    def test_compare_requires_expected_app(self):
        self.flash[backup.APP_OFFSET] = 0
        self.enable_range_reads()
        with self.assertRaisesRegex(ValueError, "expected installed application"):
            self.read(compare=True)

    def test_compare_unchanged_unit_needs_no_transfer(self):
        self.flash[0x9000] = 0
        self.enable_range_reads()
        self.assertEqual(self.read(compare=True), self.flash)
        self.unit.check_command.assert_not_called()
        self.assertEqual(self.unit.flash_md5sum.call_count, 18)  # 16 regions and two whole-chip checks

    def test_compare_never_reuses_a_short_read(self):
        self.unit.flash_md5sum.side_effect = self.range_digest
        self.unit.read = lambda: bytes(511)
        with self.assertRaisesRegex(RuntimeError, "Expected 512 bytes"):
            self.read(compare=True)

    def test_compare_rejects_false_region_match(self):
        def wrong_region(start, size):
            if start == 0 and size == 1024 * 1024:
                known = bytearray(self.baseline[:size])
                known[backup.APP_OFFSET] = 0xe9
                return hashlib.md5(known, usedforsecurity=False).hexdigest()
            return self.range_digest(start, size)
        self.unit.flash_md5sum.side_effect = wrong_region
        with self.assertRaisesRegex(ValueError, "Full flash digest mismatch"):
            self.read(compare=True)

    def test_lost_byte(self):
        self.unit.read = lambda: bytes(511)
        with self.assertRaisesRegex(RuntimeError, "Expected 512 bytes, got 511"):
            self.read()
        self.assertEqual(self.acknowledged, 0)
        self.unit.check_command.assert_called_once()

    def test_block_digest(self):
        self.unit.read = lambda: bytes(16) if self.received == backup.BLOCK else self.receive()
        with self.assertRaisesRegex(RuntimeError, "USB block digest mismatch"):
            self.read()
        self.unit.check_command.assert_called_once()

    def test_corrupt_frame_reports_transaction_and_stops(self):
        def fail_after_one():
            if self.offset:
                raise OSError("0xfff")
            return self.receive()
        self.unit.read = fail_after_one
        with self.assertRaisesRegex(RuntimeError, "0x10000.*0xfff"):
            self.read()
        self.assertEqual(self.unit.check_command.call_count, 2)

    def test_wrong_unit(self):
        self.rom.read_mac.return_value = (2, 1, 2, 3, 4, 6)
        with self.assertRaisesRegex(ValueError, "MAC"):
            self.read()
        self.tool.run_stub.assert_not_called()

    def test_wrong_capacity(self):
        self.tool.detect_flash_size.return_value = "4MB"
        with self.assertRaisesRegex(ValueError, "16 MiB"):
            self.read()
        self.unit.check_command.assert_not_called()

    def test_untrusted_reference(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "prior.bin"
            path.write_bytes(self.baseline)
            with self.assertRaisesRegex(ValueError, "SHA-256"):
                backup.reference(path, "0" * 64)
            with self.assertRaisesRegex(ValueError, "partition table"):
                backup.reference(path, backup.sha(self.baseline))

    def test_app_prefix_rejected(self):
        image = bytearray(4096)
        image[0], image[23] = 0xe9, 1
        image[-32:] = hashlib.sha256(image[:-32]).digest()
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "app.bin"
            path.write_bytes(image)
            self.assertEqual(backup.installed_image(path), image)
            path.write_bytes(image[:-1])
            with self.assertRaisesRegex(ValueError, "complete installed"):
                backup.installed_image(path)

    def test_changed_recovery(self):
        self.flash[0x10000] = 1
        with self.assertRaisesRegex(ValueError, "recovery"):
            self.read()

    def test_changed_boot_selection(self):
        self.flash[0xe000] = 1
        with self.assertRaisesRegex(ValueError, "boot selection"):
            self.read()

    def test_same_size_corruption(self):
        self.flash[-1] = 42
        with self.assertRaisesRegex(ValueError, "digest"):
            self.read()

    def test_changed_digest(self):
        self.unit.flash_md5sum.side_effect = [self.digest, "0" * 32]
        with self.assertRaisesRegex(ValueError, "digest"):
            self.read()

    def test_wrong_app(self):
        self.flash[backup.APP_OFFSET] = 1
        self.unit.flash_md5sum.return_value = hashlib.md5(self.flash, usedforsecurity=False).hexdigest()
        with self.assertRaisesRegex(ValueError, "application"):
            self.read()

    def test_existing_file_and_repository_are_protected(self):
        with self.assertRaises(ValueError):
            backup.destination(backup.ROOT / "unit.bin")
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "unit.bin"
            self.assertEqual(backup.save(path, self.flash), backup.sha(self.flash))
            with self.assertRaises(FileExistsError):
                backup.save(path, self.baseline)
            self.assertEqual(path.read_bytes(), self.flash)
            self.assertFalse(path.with_suffix(".bin.partial").exists())

    def test_other_worktree_is_protected(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            (root / ".git").touch()
            with self.assertRaisesRegex(ValueError, "Git checkouts"):
                backup.destination(root / "device.bin")

    def test_bad_disk_readback_does_not_publish(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "unit.bin"
            with patch.object(backup, "read_image", return_value=b"short"):
                with self.assertRaisesRegex(ValueError, "readback"):
                    backup.save(path, self.flash)
            self.assertFalse(path.exists())
            with self.assertRaises(FileExistsError):
                backup.save(path, self.flash)

    def test_late_conflict_preserves_other_backup(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "unit.bin"
            def concurrent_save(partial, size):
                path.write_bytes(b"other")
                return partial.read_bytes()
            with patch.object(backup, "read_image", side_effect=concurrent_save):
                with self.assertRaises(FileExistsError):
                    backup.save(path, self.flash)
            self.assertEqual(path.read_bytes(), b"other")

    def test_multi_block_app_checks_the_last_byte(self):
        expected = b"\xe9" + bytes(backup.BLOCK - 1) + b"\x01"
        with self.assertRaisesRegex(ValueError, "application"):
            backup.capture(self.unit, self.baseline, expected)
        self.assertEqual(self.offset, backup.APP_OFFSET + 2 * backup.BLOCK)


if __name__ == "__main__":
    unittest.main()
