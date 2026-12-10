import tempfile
import unittest
from pathlib import Path

from unity_log_check import scan


class UnityLogCheckTests(unittest.TestCase):
    def _scan(self, text: str) -> dict:
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "unity.log"
            path.write_text(text, encoding="utf-8")
            return scan(path)

    def test_clean_log_passes(self):
        report = self._scan(
            "Import took 12.3 seconds.\n"
            "Exiting batchmode successfully\n"
        )
        self.assertTrue(report["passed"], report["failures"])

    def test_scene_object_reads_fail(self):
        report = self._scan(
            "Do not use ReadObjectThreaded on scene objects for Object with instance ID 123\n"
            "Exiting batchmode successfully\n"
        )
        self.assertFalse(report["passed"])
        self.assertIn("scene_object_reads", report["failures"])
        self.assertEqual(report["counts"]["scene_object_reads"], 1)

    def test_compile_error_fails(self):
        report = self._scan("Assets/Script.cs(12,3): error CS0103: name missing\n")
        self.assertFalse(report["passed"])
        self.assertIn("compile_errors", report["failures"])

    def test_missing_success_marker_fails(self):
        report = self._scan("Import took 1 second.\n")
        self.assertFalse(report["passed"])
        self.assertIn("batchmode_success", report["failures"])

    def test_abort_fails(self):
        report = self._scan(
            "Aborting batchmode due to failure: script compilation errors\n"
            "Exiting batchmode successfully\n"
        )
        self.assertFalse(report["passed"])
        self.assertIn("batchmode_failure", report["failures"])


if __name__ == "__main__":
    unittest.main()
