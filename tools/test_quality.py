#!/usr/bin/env python3
"""Negative controls for the commit guard."""

from pathlib import Path
import os
import subprocess
from tempfile import TemporaryDirectory
import unittest


def _isolated_git_env():
    """Drop inherited GIT_* vars so tests never touch the caller repo during hooks."""
    return {
        k: v for k, v in os.environ.items()
        if not k.startswith("GIT_") or k in ("GIT_CONFIG_NOSYSTEM", "GIT_AUTHOR_NAME", "GIT_AUTHOR_EMAIL")
    }


class CommitBudgetTest(unittest.TestCase):
    def test_rejects_oversized_staged_change(self):
        script = Path(__file__).with_name("check_changes.py").resolve()
        env = _isolated_git_env()
        with TemporaryDirectory() as directory:
            subprocess.run(["git", "init", "-q", directory], cwd=directory, env=env, check=True)
            (Path(directory) / "large.txt").write_text("one line\n" * 401, encoding="utf-8")
            subprocess.run(["git", "add", "large.txt"], cwd=directory, env=env, check=True)
            result = subprocess.run(
                ["python3", str(script)], cwd=directory, env=env, capture_output=True, text=True
            )
            self.assertEqual(result.returncode, 1)
            self.assertIn("401/400", result.stderr)

    def test_rejects_local_inputs_and_outputs_even_with_a_size_exception(self):
        script = Path(__file__).with_name("check_changes.py").resolve()
        env = _isolated_git_env()
        with TemporaryDirectory() as directory:
            subprocess.run(["git", "init", "-q", directory], cwd=directory, env=env, check=True)
            paths = (
                "unity-project/foo.txt", "Assets/Scenes/Test.unity", "private/split.APK",
                "fcm26.xapk", "libil2cpp.so", "copy/lib.so.1", "raw/arm64.bin", "global-metadata.dat",
                "build/run/report.json", "test/lifted_000.c", "out/fcm26-smoke", "old/fcm26-save.txt",
                ".tools/compiler", ".quality/audit.json", "tools/patches/logic.cs",
            )
            for rel in paths:
                p = Path(directory) / rel
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_text("dummy\n", encoding="utf-8")
            subprocess.run(["git", "add", "-f", "-A"], cwd=directory, env=env, check=True)
            result = subprocess.run(
                ["python3", str(script), "--no-size"], cwd=directory, env=env, capture_output=True, text=True
            )
            self.assertEqual(result.returncode, 1)
            for rel in paths:
                self.assertIn(f"Artefato local versionado: {rel}\n", result.stderr)


if __name__ == "__main__":
    unittest.main()
