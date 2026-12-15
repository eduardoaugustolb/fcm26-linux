#!/usr/bin/env python3
"""Tests for the scene reference cycle repair."""

from __future__ import annotations

import tempfile
import unittest
from pathlib import Path

from fix_scene_ref_cycles import apply_fixes, find_cycles, plan_scene, verify

SCENE_GUID = "11111111111111111111111111111111"
ASSET_GUID = "22222222222222222222222222222222"
SCRIPT_GUID = "33333333333333333333333333333333"

SCENE = """%YAML 1.1
%TAG !u! tag:unity3d.com,2011:
--- !u!1 &1000
GameObject:
  m_ObjectHideFlags: 0
  m_Component:
  - component: {fileID: 1001}
  - component: {fileID: 1002}
  m_Name: Label
--- !u!114 &1001
MonoBehaviour:
  m_GameObject: {fileID: 1000}
  m_Script: {fileID: 11500000, guid: 44444444444444444444444444444444, type: 3}
  m_LocalizeTarget: {fileID: 11400000, guid: 22222222222222222222222222222222, type: 2}
--- !u!114 &1002
MonoBehaviour:
  m_GameObject: {fileID: 1000}
  m_Script: {fileID: 11500000, guid: 44444444444444444444444444444444, type: 3}
"""

ASSET = """%YAML 1.1
%TAG !u! tag:unity3d.com,2011:
--- !u!114 &11400000
MonoBehaviour:
  m_ObjectHideFlags: 0
  m_CorrespondingSourceObject: {fileID: 0}
  m_PrefabInstance: {fileID: 0}
  m_PrefabAsset: {fileID: 0}
  m_GameObject: {fileID: 0}
  m_Enabled: 1
  m_EditorHideFlags: 0
  m_Script: {fileID: 11500000, guid: 33333333333333333333333333333333, type: 3}
  m_Name:
  m_EditorClassIdentifier:
  mTarget: {fileID: 1002, guid: 11111111111111111111111111111111, type: 2}
"""


def write(path: Path, content: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")


class SceneRefCycleTest(unittest.TestCase):
    def build_project(self, root: Path) -> Path:
        assets = root / "Assets"
        write(assets / "Scenes/Main.unity", SCENE)
        write(assets / "Scenes/Main.unity.meta", f"guid: {SCENE_GUID}\n")
        write(assets / "MonoBehaviour/MonoBehaviour_1.asset", ASSET)
        write(assets / "MonoBehaviour/MonoBehaviour_1.asset.meta", f"guid: {ASSET_GUID}\n")
        return assets

    def test_find_cycles_reports_asset_pointing_into_scene(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            assets = self.build_project(Path(tmp))
            cycles = find_cycles(assets)
            self.assertEqual(len(cycles), 1)
            self.assertEqual(cycles[0].asset_guid, ASSET_GUID)
            self.assertEqual(cycles[0].scene_guid, SCENE_GUID)
            self.assertEqual(cycles[0].target_file_ids, [1002])

    def test_plan_scene_inlines_component_and_rewires_references(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            assets = self.build_project(Path(tmp))
            cycles = find_cycles(assets)
            text, items = plan_scene(assets / "Scenes/Main.unity", cycles)
            self.assertEqual(len(items), 1)
            new_id = items[0].new_file_id
            self.assertNotIn(ASSET_GUID, text)
            self.assertIn(f"m_LocalizeTarget: {{fileID: {new_id}}}", text)
            self.assertIn(f"--- !u!114 &{new_id}", text)
            self.assertIn("mTarget: {fileID: 1002}", text)
            self.assertIn(
                f"  - component: {{fileID: {new_id}}}\n"
                "  - component: {fileID: 1002}\n"
                "  m_Name: Label\n",
                text,
            )
            self.assertIn("m_GameObject: {fileID: 1000}", text)

    def test_multiple_insertions_into_same_owner_and_adjacent_references(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            assets = self.build_project(Path(tmp))
            other_guid = "5" * 32
            write(assets / "MonoBehaviour/MonoBehaviour_2.asset", ASSET)
            write(assets / "MonoBehaviour/MonoBehaviour_2.asset.meta", f"guid: {other_guid}\n")
            scene = assets / "Scenes/Main.unity"
            pointer = f"{{fileID: 11400000, guid: {ASSET_GUID}, type: 2}}"
            scene.write_text(SCENE.replace(pointer, pointer + pointer.replace(ASSET_GUID, other_guid)))
            text, items = plan_scene(scene, find_cycles(assets))
            self.assertEqual([item.new_file_id for item in items], [1003, 1004])
            self.assertIn("m_LocalizeTarget: {fileID: 1003}{fileID: 1004}", text)
            self.assertIn(
                "  - component: {fileID: 1003}\n"
                "  - component: {fileID: 1004}\n"
                "  - component: {fileID: 1002}\n",
                text,
            )

    def test_apply_removes_asset_and_is_idempotent(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            assets = self.build_project(root)
            report = apply_fixes(root)
            self.assertEqual(report["assets_inlined"], 1)
            self.assertEqual(report["assets_removed"], 1)
            self.assertFalse((assets / "MonoBehaviour/MonoBehaviour_1.asset").exists())
            self.assertFalse((assets / "MonoBehaviour/MonoBehaviour_1.asset.meta").exists())
            self.assertEqual(verify(root)["remaining_cycles"], 0)
            self.assertEqual(apply_fixes(root)["cycles_found"], 0)

    def test_dry_run_keeps_assets_untouched(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            assets = self.build_project(root)
            report = apply_fixes(root, dry_run=True)
            self.assertEqual(report["assets_inlined"], 1)
            self.assertEqual(report["assets_removed"], 0)
            self.assertTrue((assets / "MonoBehaviour/MonoBehaviour_1.asset").exists())


if __name__ == "__main__":
    unittest.main()
