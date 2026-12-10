#!/usr/bin/env python3
"""Synthetic fixture tests for tools/unity_audit.py."""

from __future__ import annotations

import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
from unity_audit import audit_project


def _write(path: Path, content: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")


class UnityAuditTest(unittest.TestCase):
    def test_audits_exported_project_and_detects_missing_scripts(self) -> None:
        with TemporaryDirectory() as tmp:
            root = Path(tmp) / "unity-project"
            ep = root / "ExportedProject"
            _write(ep / "ProjectSettings" / "ProjectVersion.txt", "m_EditorVersion: 6000.0.63f1\n")
            _write(
                ep / "ProjectSettings" / "EditorBuildSettings.asset",
                "  m_Scenes:\n  - enabled: 1\n    path: Assets/Scenes/FCM - StartUp.unity\n",
            )
            guid_a = "a" * 32
            guid_pkg = "b" * 32
            _write(ep / "Assets" / "Scripts" / "Assembly-CSharp" / "BootCtrl.cs", "class BootCtrl {}\n")
            _write(ep / "Assets" / "Scripts" / "Assembly-CSharp" / "BootCtrl.cs.meta", f"guid: {guid_a}\n")
            _write(ep / "Assets" / "Scripts" / "PlayFab" / "PFClient.cs", "class PFClient {}\n")
            _write(ep / "Assets" / "Scripts" / "PlayFab" / "PFClient.cs.meta", f"guid: {'c'*32}\n")
            _write(ep / "Assets" / "Plugins" / "Android" / "pairip.aar", "bin")
            _write(ep / "Assets" / "Shader" / "CustomGlow.shader", "Shader \"Custom/Glow\" {}")
            _write(ep / "Assets" / "StreamingAssets" / "ClubsBinary.csd", "csd")
            scene_yaml = (
                "%YAML 1.1\n--- !u!114 &1\nMonoBehaviour:\n"
                f"  m_Script: {{fileID: 11500000, guid: {guid_a}, type: 3}}\n"
                "--- !u!114 &2\nMonoBehaviour:\n"
                f"  m_Script: {{fileID: 11500000, guid: {guid_pkg}, type: 3}}\n"
                "--- !u!114 &3\nMonoBehaviour:\n"
                "  m_Script: {fileID: 0}\n"
            )
            _write(ep / "Assets" / "Scenes" / "FCM - StartUp.unity", scene_yaml)
            _write(ep / "Assets" / "Scenes" / "StadiumSetup" / "STD_Test_0.unity", "%YAML 1.1\n")

            out_json = Path(tmp) / "out.json"
            report = audit_project(root)
            out_json.write_text(json.dumps(report), encoding="utf-8")

            self.assertEqual(report["unity_version"], "6000.0.63f1")
            self.assertEqual(report["build_settings_scene_count"], 1)
            self.assertEqual(report["exported_scene_count"], 2)
            self.assertEqual(report["scene_groups"]["stadium_setup"], 1)
            self.assertEqual(report["totals"]["resolved_scripts"], 1)
            self.assertEqual(report["totals"]["external_or_package"], 1)
            self.assertEqual(report["totals"]["missing_scripts"], 1)
            startup = report["core_fcm_scenes"]["FCM - StartUp"]
            self.assertEqual(startup["assembly_csharp_scripts"], ["BootCtrl"])
            self.assertIn("PlayFab", report["script_assemblies"]["mobile_online_stub"])
            self.assertIn("Android/pairip.aar", report["plugins"]["mobile_online_stub"])
            self.assertEqual(report["shaders"], ["CustomGlow.shader"])
            self.assertEqual(report["streaming_assets"], ["ClubsBinary.csd"])


if __name__ == "__main__":
    unittest.main()
