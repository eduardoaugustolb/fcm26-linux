#!/usr/bin/env python3
"""Negative controls and harness checks for the Unity 6 rebuild."""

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


class MakefileTargetsTest(unittest.TestCase):
    def test_makefile_exposes_unity_rebuild_targets(self):
        root = Path(__file__).resolve().parent.parent
        makefile = (root / "Makefile").read_text(encoding="utf-8")
        for target in ("check-fast:", "check:", "audit:", "clean:", "smoke:", "smoke-release:"):
            self.assertIn(target, makefile)

    def test_release_smoke_runs_the_full_match_flow(self):
        root = Path(__file__).resolve().parent.parent
        wrapper = (root / "tools/smoke_release.sh").read_text(encoding="utf-8")
        self.assertIn('smoke_run.sh" m42', wrapper)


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

    def test_rejects_forbidden_unity_paths(self):
        script = Path(__file__).with_name("check_changes.py").resolve()
        env = _isolated_git_env()
        with TemporaryDirectory() as directory:
            subprocess.run(["git", "init", "-q", directory], cwd=directory, env=env, check=True)
            for rel in ("unity-project/foo.txt", "Assets/Scenes/Test.unity"):
                p = Path(directory) / rel
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_text("dummy\n", encoding="utf-8")
            subprocess.run(["git", "add", "-A"], cwd=directory, env=env, check=True)
            result = subprocess.run(
                ["python3", str(script)], cwd=directory, env=env, capture_output=True, text=True
            )
            self.assertEqual(result.returncode, 1)
            self.assertIn("Artefato local versionado", result.stderr)


if __name__ == "__main__":
    unittest.main()
