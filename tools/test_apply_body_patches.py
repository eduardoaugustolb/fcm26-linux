#!/usr/bin/env python3
"""Tests for apply_body_patches: synthetic stub projects."""

from __future__ import annotations

import tempfile
import unittest
from pathlib import Path

from apply_body_patches import apply_body_patches, verify

STUB = """public class PanelManager : MonoBehaviour
{
\tprivate void Awake()
\t{
\t}

\tprivate void Start()
\t{
\t\tUnityEngine.Debug.Log("real body");
\t}
}
"""

FRAGMENT = """\tprivate void Awake()
\t{
\t\tInstance = this;
\t}
"""


def write(path: Path, content: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")


class BodyPatchTest(unittest.TestCase):
    def build(self, root: Path) -> tuple[Path, Path]:
        assets = root / "Assets" / "Scripts" / "Assembly-CSharp"
        write(assets / "PanelManager.cs", STUB)
        bodies = root / "bodies"
        write(bodies / "PanelManager.Awake.csbody", FRAGMENT)
        return root, bodies

    def test_apply_replaces_only_empty_stub(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root, bodies = self.build(Path(tmp))
            report = apply_body_patches(root, bodies)
            self.assertEqual(report["errors"], [])
            self.assertEqual(report["applied"], ["PanelManager.Awake"])
            text = (root / "Assets/Scripts/Assembly-CSharp/PanelManager.cs").read_text(encoding="utf-8")
            self.assertIn("Instance = this;", text)
            self.assertIn('Debug.Log("real body")', text)
            self.assertEqual(verify(root, bodies)["missing"], [])

    def test_verify_requires_the_whole_fragment(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root, bodies = self.build(Path(tmp))
            target = root / "Assets/Scripts/Assembly-CSharp/PanelManager.cs"
            target.write_text(STUB.replace('Debug.Log("real body");', "Instance = this;"))
            self.assertEqual(verify(root, bodies)["missing"], ["PanelManager.Awake"])

    def test_dry_run_does_not_write(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root, bodies = self.build(Path(tmp))
            apply_body_patches(root, bodies, dry_run=True)
            text = (root / "Assets/Scripts/Assembly-CSharp/PanelManager.cs").read_text(encoding="utf-8")
            self.assertNotIn("Instance = this;", text)
            self.assertEqual(verify(root, bodies)["missing"], ["PanelManager.Awake"])


STUB_ENUM = """public enum PlayingPosition
{
\tGK = 0,
\tCB = 1
}

public class Player
{
\tpublic PlayingPosition GetBestPosition()
\t{
\t\treturn PlayingPosition.GK;
\t}
}
"""

FRAGMENT_ENUM = """\tpublic PlayingPosition GetBestPosition()
\t{
\t\treturn PlayingPosition.CB;
\t}
"""


STUB_FLOAT = """public class Player
{
\tpublic float GetPotential()
\t{
\t\treturn 0f;
\t}
}
"""

FRAGMENT_FLOAT = """\tpublic float GetPotential()
\t{
\t\treturn 42f;
\t}
"""


class FloatStubPatchTest(unittest.TestCase):
    def test_apply_replaces_float_returning_stub(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            assets = root / "Assets" / "Scripts" / "Assembly-CSharp"
            write(assets / "Player.cs", STUB_FLOAT)
            bodies = root / "bodies"
            write(bodies / "Player.GetPotential.csbody", FRAGMENT_FLOAT)
            report = apply_body_patches(root, bodies)
            self.assertEqual(report["errors"], [])
            self.assertEqual(report["applied"], ["Player.GetPotential"])
            text = (assets / "Player.cs").read_text(encoding="utf-8")
            self.assertIn("return 42f;", text)


STUB_UINT = """public static class MailManager
{
\tpublic static uint GetNewMailID()
\t{
\t\treturn 0u;
\t}
}
"""

FRAGMENT_UINT = """\tpublic static uint GetNewMailID()
\t{
\t\treturn 1u;
\t}
"""


class UIntStubPatchTest(unittest.TestCase):
    def test_apply_replaces_uint_returning_stub(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            assets = root / "Assets" / "Scripts" / "Assembly-CSharp"
            write(assets / "MailManager.cs", STUB_UINT)
            bodies = root / "bodies"
            write(bodies / "MailManager.GetNewMailID.csbody", FRAGMENT_UINT)
            report = apply_body_patches(root, bodies)
            self.assertEqual(report["errors"], [])
            self.assertEqual(report["applied"], ["MailManager.GetNewMailID"])
            text = (assets / "MailManager.cs").read_text(encoding="utf-8")
            self.assertIn("return 1u;", text)


class EnumStubPatchTest(unittest.TestCase):
    def test_apply_replaces_enum_returning_stub(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            assets = root / "Assets" / "Scripts" / "Assembly-CSharp"
            write(assets / "Player.cs", STUB_ENUM)
            bodies = root / "bodies"
            write(bodies / "Player.GetBestPosition.csbody", FRAGMENT_ENUM)
            report = apply_body_patches(root, bodies)
            self.assertEqual(report["errors"], [])
            self.assertEqual(report["applied"], ["Player.GetBestPosition"])
            text = (assets / "Player.cs").read_text(encoding="utf-8")
            self.assertIn("return PlayingPosition.CB;", text)


STUB_OUT = """public class Fixture
{
\tpublic void GetAggregateScore(out int aggHomeScore, out int aggAwayScore)
\t{
\t\taggHomeScore = default;
\t\taggAwayScore = default;
\t}

\tpublic void GetAggregateScore(int homeGoals, int awayGoals, out int aggHomeScore, out int aggAwayScore)
\t{
\t\taggHomeScore = default;
\t\taggAwayScore = default;
\t}
}
"""

FRAGMENT_OUT = """\tpublic void GetAggregateScore(out int aggHomeScore, out int aggAwayScore)
\t{
\t\taggHomeScore = _homeScore;
\t\taggAwayScore = _awayScore;
\t}
"""


class OutDefaultStubPatchTest(unittest.TestCase):
    def test_apply_replaces_out_default_stub_overload(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            assets = root / "Assets" / "Scripts" / "Assembly-CSharp"
            write(assets / "Fixture.cs", STUB_OUT)
            bodies = root / "bodies"
            write(bodies / "Fixture.GetAggregateScore(out int aggHomeScore, out int aggAwayScore).csbody", FRAGMENT_OUT)
            report = apply_body_patches(root, bodies)
            self.assertEqual(report["errors"], [])
            self.assertEqual(report["applied"], ["Fixture.GetAggregateScore"])
            text = (assets / "Fixture.cs").read_text(encoding="utf-8")
            self.assertIn("aggHomeScore = _homeScore;", text)
            # the 4-arg overload stub remains untouched
            self.assertIn("aggHomeScore = default;", text)


STUB_CTOR_PARAMS = """public class League
{
\tpublic League(int tier, int teamCount)
\t{
\t}
}
"""

FRAGMENT_CTOR_PARAMS = """\tpublic League(int tier, int teamCount)
\t{
\t\t_tier = tier;
\t\t_teamCount = teamCount;
\t}
"""


STUB_OUT_NULL = """public class MatchEngine
{
\tpublic void GenerateReceiverCoverageValues(out float[] possCovIndices, out float[] offCovIndices, out float possCoverage, out float offCoverage)
\t{
\t\tpossCovIndices = null;
\t\toffCovIndices = null;
\t\tpossCoverage = default;
\t\toffCoverage = default;
\t}
}
"""

FRAGMENT_OUT_NULL = """\tpublic void GenerateReceiverCoverageValues(out float[] possCovIndices, out float[] offCovIndices, out float possCoverage, out float offCoverage)
\t{
\t\tpossCovIndices = new float[10];
\t}
"""


class OutNullStubPatchTest(unittest.TestCase):
    def test_apply_replaces_out_null_stub(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            assets = root / "Assets" / "Scripts" / "Assembly-CSharp"
            write(assets / "MatchEngine.cs", STUB_OUT_NULL)
            bodies = root / "bodies"
            write(bodies / "MatchEngine.GenerateReceiverCoverageValues.csbody", FRAGMENT_OUT_NULL)
            report = apply_body_patches(root, bodies)
            self.assertEqual(report["errors"], [])
            self.assertEqual(report["applied"], ["MatchEngine.GenerateReceiverCoverageValues"])
            text = (assets / "MatchEngine.cs").read_text(encoding="utf-8")
            self.assertIn("possCovIndices = new float[10];", text)


STUB_CAST_ENUM = """public class MatchSquad
{
\tpublic PlayStyle GetPlayStyle(bool withGamePlan = true)
\t{
\t\treturn (PlayStyle)0;
\t}
}
"""

FRAGMENT_CAST_ENUM = """\tpublic PlayStyle GetPlayStyle(bool withGamePlan = true)
\t{
\t\treturn _playStyle;
\t}
"""


class CastEnumStubPatchTest(unittest.TestCase):
    def test_apply_replaces_cast_enum_stub(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            assets = root / "Assets" / "Scripts" / "Assembly-CSharp"
            write(assets / "MatchSquad.cs", STUB_CAST_ENUM)
            bodies = root / "bodies"
            write(bodies / "MatchSquad.GetPlayStyle(bool).csbody", FRAGMENT_CAST_ENUM)
            report = apply_body_patches(root, bodies)
            self.assertEqual(report["errors"], [])
            self.assertEqual(report["applied"], ["MatchSquad.GetPlayStyle"])
            text = (assets / "MatchSquad.cs").read_text(encoding="utf-8")
            self.assertIn("return _playStyle;", text)


class ParameterizedCtorPatchTest(unittest.TestCase):
    def test_apply_replaces_parameterized_ctor_stub(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            assets = root / "Assets" / "Scripts" / "Assembly-CSharp"
            write(assets / "League.cs", STUB_CTOR_PARAMS)
            bodies = root / "bodies"
            write(bodies / "League..ctor.csbody", FRAGMENT_CTOR_PARAMS)
            report = apply_body_patches(root, bodies)
            self.assertEqual(report["errors"], [])
            self.assertEqual(report["applied"], ["League..ctor"])
            text = (assets / "League.cs").read_text(encoding="utf-8")
            self.assertEqual(text.count("public League(int tier, int teamCount)"), 1)
            self.assertIn("_teamCount = teamCount;", text)


STUB_PROP = """public class DataManager : MonoBehaviour
{
\tpublic static DataManager Instance
\t{
\t\tget
\t\t{
\t\t\treturn null;
\t\t}
\t\tprivate set
\t\t{
\t\t}
\t}
}
"""

FRAGMENT_GET = """get
{
\t\t\treturn _instance;
\t\t}
"""


STUB_NESTED = """public class CSDUser
{
\tpublic class LoanOffer
\t{
\t\tpublic byte[] Serialize()
\t\t{
\t\t\treturn null;
\t\t}
\t}

\tpublic class ClubRecord
\t{
\t\tpublic byte[] Serialize()
\t\t{
\t\t\treturn null;
\t\t}
\t}
}
"""

FRAGMENT_NESTED = """\t\tpublic byte[] Serialize()
\t\t{
\t\t\treturn new byte[] { 1 };
\t\t}
"""


class NestedClassPatchTest(unittest.TestCase):
    def test_nested_class_body_replaced_in_host_file(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            assets = root / "Assets" / "Scripts" / "Assembly-CSharp"
            write(assets / "CSDUser.cs", STUB_NESTED)
            bodies = root / "bodies"
            write(bodies / "LoanOffer.Serialize.csbody", FRAGMENT_NESTED)
            report = apply_body_patches(root, bodies)
            self.assertEqual(report["errors"], [])
            self.assertEqual(report["applied"], ["LoanOffer.Serialize"])
            text = (assets / "CSDUser.cs").read_text(encoding="utf-8")
            # Only the LoanOffer stub (first) was replaced.
            self.assertEqual(text.count("return new byte[] { 1 };"), 1)
            self.assertEqual(text.count("return null;"), 1)
            self.assertLess(text.index("return new byte[] { 1 };"), text.index("class ClubRecord"))
            self.assertEqual(verify(root, bodies)["missing"], [])


class AccessorPatchTest(unittest.TestCase):
    def test_accessor_replaces_trivial_getter(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            assets = root / "Assets" / "Scripts" / "Assembly-CSharp"
            write(assets / "DataManager.cs", STUB_PROP)
            bodies = root / "bodies"
            write(bodies / "DataManager.Instance.get.csbody", FRAGMENT_GET)
            report = apply_body_patches(root, bodies)
            self.assertEqual(report["errors"], [])
            self.assertEqual(report["applied"], ["DataManager.Instance.get"])
            text = (assets / "DataManager.cs").read_text(encoding="utf-8")
            self.assertIn("return _instance;", text)
            self.assertEqual(verify(root, bodies)["missing"], [])


if __name__ == "__main__":
    unittest.main()
