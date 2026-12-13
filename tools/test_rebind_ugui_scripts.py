#!/usr/bin/env python3
"""Tests for the uGUI plugin->package script rebind."""

from __future__ import annotations

import tempfile
import unittest
from pathlib import Path

from rebind_ugui_scripts import PLUGIN_GUID, apply_rebind, scan

SCENE = f"""%YAML 1.1
%TAG !u! tag:unity3d.com,2011:
--- !u!1 &1000
GameObject:
  m_Name: Label
  m_Component:
  - component: {{fileID: 1001}}
--- !u!114 &1001
MonoBehaviour:
  m_GameObject: {{fileID: 1000}}
  m_Script: {{fileID: -765806418, guid: {PLUGIN_GUID}, type: 3}}
  m_Name:
--- !u!114 &1002
MonoBehaviour:
  m_GameObject: {{fileID: 1000}}
  m_Script: {{fileID: 1980459831, guid: {PLUGIN_GUID}, type: 3}}
  m_Name:
"""


def write(path: Path, content: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")


class RebindUguiTest(unittest.TestCase):
    def build_project(self, root: Path) -> Path:
        assets = root / "Assets"
        write(assets / "Scenes/Main.unity", SCENE)
        return assets

    def test_apply_rewrites_plugin_refs_to_package(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            assets = self.build_project(Path(tmp))
            report = apply_rebind(assets)
            self.assertEqual(report["rewritten"], 2)
            text = (assets / "Scenes/Main.unity").read_text(encoding="utf-8")
            self.assertNotIn(PLUGIN_GUID, text)
            self.assertIn("{fileID: 11500000, guid: fe87c0e1cc204ed48ad3b37840f39efc, type: 3}", text)
            self.assertIn("{fileID: 11500000, guid: 0cd44c1031e13a943bb63640046fad76, type: 3}", text)
            self.assertEqual(scan(assets)["refs"], {})
            self.assertEqual(apply_rebind(assets)["rewritten"], 0)

    def test_unknown_file_id_aborts_without_writes(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            assets = Path(tmp) / "Assets"
            write(assets / "Scenes/Main.unity",
                  SCENE.replace("-765806418", "-424242424"))
            report = apply_rebind(assets)
            self.assertIn("error", report)
            self.assertEqual(report["rewritten"], 0)
            self.assertIn(PLUGIN_GUID, (assets / "Scenes/Main.unity").read_text(encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()
