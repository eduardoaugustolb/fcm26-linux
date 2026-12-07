#!/usr/bin/env python3
"""Negative controls for the quality harness."""

from pathlib import Path
import os
import struct
import subprocess
from tempfile import TemporaryDirectory
import unittest

from quality_smoke import bitmap


class CaptureTest(unittest.TestCase):
    def test_rejects_missing_bogus_and_truncated_bitmap(self):
        with TemporaryDirectory() as directory:
            path = Path(directory) / "capture.bmp"
            with self.assertRaises(FileNotFoundError):
                bitmap(path)
            for data in (b"", b"text", b"BM" + bytes(52)):
                path.write_bytes(data)
                with self.assertRaises(ValueError):
                    bitmap(path)

    def test_accepts_payload_at_required_dimensions(self):
        with TemporaryDirectory() as directory:
            path = Path(directory) / "capture.bmp"
            offset = 54
            pixels = bytes(1360 * 820 * 4)
            header = bytearray(offset)
            header[:2] = b"BM"
            struct.pack_into("<I4xI", header, 2, len(pixels) + offset, offset)
            struct.pack_into("<iiHH", header, 18, 1360, 820, 1, 32)
            path.write_bytes(header + pixels)
            self.assertEqual(len(bitmap(path)), 64)
            path.write_bytes(header + pixels[:-1])
            with self.assertRaises(ValueError):
                bitmap(path)


class PackagingTest(unittest.TestCase):
    def test_appimage_builder_has_valid_shell_and_entrypoint(self):
        root = Path(__file__).resolve().parent.parent
        script = root / "packaging" / "appimage" / "build-appimage.sh"
        self.assertTrue(script.is_file())
        self.assertTrue(os.access(script, os.X_OK))
        result = subprocess.run(["bash", "-n", str(script)], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        makefile = (root / "Makefile").read_text(encoding="utf-8")
        self.assertIn("appimage:", makefile)
        self.assertIn("build-appimage.sh", makefile)


class CommitBudgetTest(unittest.TestCase):
    def test_rejects_oversized_staged_change(self):
        script = Path(__file__).with_name("check_changes.py").resolve()
        with TemporaryDirectory() as directory:
            subprocess.run(["git", "init", "-q", directory], check=True)
            (Path(directory) / "large.txt").write_text("one line\n" * 401)
            subprocess.run(["git", "add", "large.txt"], cwd=directory, check=True)
            result = subprocess.run(["python3", script], cwd=directory, capture_output=True, text=True)
            self.assertEqual(result.returncode, 1)
            self.assertIn("401/400", result.stderr)


if __name__ == "__main__":
    unittest.main()
