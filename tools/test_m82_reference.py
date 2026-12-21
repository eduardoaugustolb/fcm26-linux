#!/usr/bin/env python3
"""M8.2 (#41) parity tests: FormationManager, Player activeRating/ratings,
MatchEngine.Foul card tail, early-shootout floorf curve, and U23 squad flow.

Oracle tests run ARMv7 libil2cpp.so directly via Unicorn when present and
skip cleanly in CI (no XAPK/extracted/unity-project required).
"""

from __future__ import annotations

import math
import re
import struct
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BODIES = ROOT / "tools" / "patches" / "bodies"
DEFAULT_ELF = ROOT / "extracted" / "native-full" / "lib" / "armeabi-v7a" / "libil2cpp.so"


def _parse_cs_formation_tables() -> dict[int, list[tuple[int, int]]]:
    src = (BODIES / "FormationManager.GetPositionOrigin(FormationID,int).csbody").read_text(encoding="utf-8")
    tables: dict[int, list[tuple[int, int]]] = {}
    for m in re.finditer(
        r"case (\d+): return new PitchCoord\(new byte\[\] \{ ([^}]+) \}\[i\], new byte\[\] \{ ([^}]+) \}\[i\]\);",
        src,
    ):
        fid = int(m.group(1))
        xs = [int(v.strip()) for v in m.group(2).split(",")]
        ys = [int(v.strip()) for v in m.group(3).split(",")]
        tables[fid] = [(10, 0)] + list(zip(xs, ys))
    return tables


def _parse_positional_modifier_matrix() -> list[list[float]]:
    src = (BODIES / "Player.PositionalModifier(PlayingPosition).csbody").read_text(encoding="utf-8")
    rows: list[list[float]] = []
    for m in re.finditer(r"\{ (-?[0-9.]+f(?:, -?[0-9.]+f){13}) \}", src):
        rows.append([float(v.strip().rstrip("f")) for v in m.group(1).split(",")])
    return rows


def _clamp_live(pos: int, x: int, y: int) -> tuple[int, int]:
    bounds = {
        1: (3, 17, 2, 14),
        2: (0, 7, 3, 17),
        3: (12, 20, 3, 17),
        4: (0, 7, 4, 19),
        5: (12, 20, 4, 19),
        6: (5, 15, 4, 16),
        7: (3, 17, 6, 20),
        8: (0, 7, 7, 20),
        9: (12, 20, 7, 20),
        10: (4, 16, 8, 25),
        11: (0, 7, 10, 26),
        12: (12, 20, 10, 26),
        13: (5, 11, 14, 26),
    }
    mn_x, mx_x, mn_y, mx_y = bounds.get(pos, (8, 12, 0, 3))
    x = max(mn_x, min(mx_x, x))
    y = max(mn_y, min(mx_y, y))
    return x, y


def _get_pos_for_pitch(x: int, y: int) -> int:
    if y < 2:
        return 0
    if 4 <= x <= 16:
        if y < 10:
            return 1
        if y < 14:
            return 6
        if y < 17:
            return 7
        return 13 if y > 19 else 10
    if x <= 3:
        if y < 10:
            return 2
        if y < 14:
            return 4
        return 11 if y > 16 else 8
    if y < 10:
        return 3
    if y < 14:
        return 5
    return 12 if y > 16 else 9


_MIN_Y = [5, 6, 6, 10, 10, 10, 14, 14, 14, 17, 17, 17, 20]
_MAX_Y = [9, 9, 9, 13, 13, 13, 16, 16, 16, 19, 21, 21, 22]


def _live_origin(tables: dict[int, list[tuple[int, int]]], form: int, pos_num: int, ment: int, bx: int, by: int) -> tuple[int, int]:
    if pos_num == 0:
        return (10, 0)
    ox, oy = tables[form][pos_num]
    role = _get_pos_for_pitch(ox, oy)
    if ment == 0:
        base_y = _MIN_Y[role - 1] if 1 <= role <= 13 else 0
    elif ment == 2:
        base_y = _MAX_Y[role - 1] if 1 <= role <= 13 else 0
    else:
        base_y = oy
    y = max(0, ((base_y + by) & 0xFF) - 15)
    dx = bx - 10
    # C# signed division truncates toward zero
    x = max(0, ox + int(dx / 4))
    return _clamp_live(role, x, y)


def _early_shootout_over(state_index: int, team_on_ball: int, home_pens: int, away_pens: int) -> bool:
    rem_a = int(5.0 - math.floor(state_index * 0.5))
    rem_b = int(6.0 - math.floor((state_index + 1) * 0.5))
    if team_on_ball == 0:
        rem_a -= 1
    else:
        rem_b -= 1
    return home_pens != away_pens and ((home_pens - away_pens > rem_b) or (away_pens - home_pens > rem_a))


def _foul_card_outcome(active_count: int, roll: float, yellows_so_far: int, stop_red: bool = False) -> tuple[int, int, int]:
    """Mirror MatchEngine.Foul card tail (@0xee4bf4..0xee52c8).

    Returns (card_type, new_yellows, new_reds).
    """
    if active_count < 10:
        return (0, yellows_so_far, 0)
    is_inf = math.isinf(roll) and roll > 0
    card_roll = -2147483648 if is_inf else int(roll)
    if not is_inf and card_roll == 0 and not stop_red:
        return (2, yellows_so_far, 1)
    if is_inf or card_roll <= 24:
        if stop_red:
            return (0, yellows_so_far, 0)
        y = yellows_so_far + 1
        if y == 2:
            return (3, 0, 1)
        return (1, y, 0)
    return (0, yellows_so_far, 0)


class TestM82Synthetic(unittest.TestCase):
    def test_all_21_formation_tables_present_and_bounded(self) -> None:
        tables = _parse_cs_formation_tables()
        self.assertEqual(sorted(tables.keys()), list(range(21)))
        for fid, coords in tables.items():
            self.assertEqual(len(coords), 11, f"formation {fid}")
            self.assertEqual(coords[0], (10, 0), f"formation {fid} GK")
            for x, y in coords[1:]:
                self.assertTrue(0 <= x <= 20, f"f={fid} x={x}")
                self.assertTrue(1 <= y <= 28, f"f={fid} y={y}")

    def test_positional_modifier_matrix_shape_and_diagonal(self) -> None:
        mat = _parse_positional_modifier_matrix()
        self.assertEqual(len(mat), 14)
        for i, row in enumerate(mat):
            self.assertEqual(len(row), 14)
            self.assertEqual(row[i], 0.0, f"diagonal {i}")

    def test_early_shootout_curve(self) -> None:
        # After 3 kicks each (state_index=6, team 1 just kicked): 3-0 is clinched (2 left for team 1? No, 2 left for both).
        self.assertFalse(_early_shootout_over(6, 1, 2, 0))  # 2-0 with 2 left each: still possible
        self.assertTrue(_early_shootout_over(6, 1, 3, 0))   # 3-0 with 2 left for team 1: clinched
        self.assertTrue(_early_shootout_over(7, 0, 0, 3))   # after 4th team0 kick: remA=1, 0-3 clinched
        self.assertFalse(_early_shootout_over(1, 0, 1, 0))  # kick 1: 1-0 not clinched
        self.assertFalse(_early_shootout_over(10, 1, 4, 4)) # tied after 5 each -> sudden death

    def test_foul_card_tail_transitions(self) -> None:
        self.assertEqual(_foul_card_outcome(9, 0.0, 0), (0, 0, 0))      # <10 men: no card
        self.assertEqual(_foul_card_outcome(11, 0.0, 0), (2, 0, 1))     # straight red
        self.assertEqual(_foul_card_outcome(11, 0.0, 0, True), (0, 0, 0))  # StopRedCards
        self.assertEqual(_foul_card_outcome(11, 12.7, 0), (1, 1, 0))    # yellow 1
        self.assertEqual(_foul_card_outcome(11, 12.7, 1), (3, 0, 1))    # second yellow -> red
        self.assertEqual(_foul_card_outcome(11, 25.0, 0), (0, 0, 0))    # foul only
        self.assertEqual(_foul_card_outcome(10, float("inf"), 0), (1, 1, 0))  # +inf -> yellow

    def test_screen_pos_body_uses_decoded_constants(self) -> None:
        src = (BODIES / "FormationManager.GetScrenPosFromPitchCoord.csbody").read_text(encoding="utf-8")
        for token in ("11.5f", "21f", "0.85f", "-0.85f", "23f", "0.5f", "-0.5f"):
            self.assertIn(token, src)

    def test_bodies_present_for_m82_scope(self) -> None:
        required = [
            "FormationManager.GetPositionOrigin(FormationID,int).csbody",
            "FormationManager.GetPositionOrigin(FormationID,int,DefensiveTactic).csbody",
            "FormationManager.GetLivePositionOrigin(FormationID,int,Mentality,PitchCoord).csbody",
            "FormationManager.GetLiveDefPositionOrigin(FormationID,int,DefensiveTactic,PitchCoord).csbody",
            "FormationManager.GetPositionMinY.csbody",
            "FormationManager.GetPositionMaxY.csbody",
            "FormationManager.ClampLivePosition.csbody",
            "FormationManager.GetRoleForPos.csbody",
            "FormationManager.GetRoleForPitchCoord.csbody",
            "FormationManager.GetScrenPosFromPitchCoord.csbody",
            "Player.UpdateActiveRating.csbody",
            "Player.SetActivePosition.csbody",
            "Player.PositionalModifier(PlayingPosition).csbody",
            "Player.GetBoostForPositionalChange.csbody",
            "Player.GetRatingForLocation(PitchCoord,bool,bool).csbody",
            "Player.GetRatingForPosition(PlayingPosition,bool,bool).csbody",
            "Player.SuspendPlayer.csbody",
            "Player.IsSuspended.csbody",
            "MatchEngine.Foul.csbody",
            "MatchEngine.PenaltyShootout.csbody",
            "SquadController.GetU23MatchDaySquad.csbody",
            "SquadController.GetAllPlayersInU23Match.csbody",
            "SquadController.CreateU23SquadFromAvailablePlayers.csbody",
            "SquadController.CreateDummyPlayerForU23Match.csbody",
        ]
        for name in required:
            self.assertTrue((BODIES / name).is_file(), f"missing {name}")


@unittest.skipUnless(DEFAULT_ELF.is_file(), "libil2cpp.so not present (CI)")
class TestM82Oracle(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        import sys
        sys.path.insert(0, str(ROOT / "tools"))
        import il2cpp_oracle as o
        import il2cpp_disasm as d
        from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM
        from unicorn.arm_const import UC_ARM_REG_FPEXC

        cls.o = o
        cls.data = DEFAULT_ELF.read_bytes()
        segs = o.load_segments(cls.data)
        uc = Uc(UC_ARCH_ARM, UC_MODE_ARM)
        o.map_elf(uc, cls.data, segs)
        uc.mem_map(o.STACK_BASE - o.STACK_SIZE, o.STACK_SIZE)
        uc.mem_map(o.HEAP_BASE, o.HEAP_SIZE)
        uc.mem_map(o.LR_SENTINEL & ~0xFFF, 0x1000)
        uc.reg_write(UC_ARM_REG_FPEXC, 0x40000000)
        for flag_addr in (
            0x15AC348 + 8 + 0x027B86CE,
            0x15AC7D4 + 8 + 0x027B8243,
            0x15AC864 + 8 + 0x027B81B3,
            0x15ACA04 + 8 + 0x027B8010,
        ):
            uc.mem_write(flag_addr, b"\x01")
        dummy_cls = o.HEAP_BASE + 0x100
        dummy_ptr = o.HEAP_BASE + 0x200
        uc.mem_write(dummy_cls + 0x74, b"\x01\x00\x00\x00")
        uc.mem_write(dummy_ptr, struct.pack("<I", dummy_cls))
        got_ptr = d.read_u32((0x15AC884 + 8 + 0x154) & ~3)
        got_addr = (0x15AC88C + 8 + got_ptr) & 0xFFFFFFFF
        uc.mem_write(got_addr, struct.pack("<I", dummy_ptr))
        cls.uc = uc

    def _call(self, rva: int, r0: int = 0, r1: int = 0, r2: int = 0, r3: int = 0) -> int:
        from unicorn.arm_const import (
            UC_ARM_REG_LR,
            UC_ARM_REG_R0,
            UC_ARM_REG_R1,
            UC_ARM_REG_R2,
            UC_ARM_REG_R3,
            UC_ARM_REG_SP,
        )

        self.uc.reg_write(UC_ARM_REG_SP, self.o.STACK_BASE - 0x1000)
        self.uc.reg_write(UC_ARM_REG_LR, self.o.LR_SENTINEL)
        self.uc.reg_write(UC_ARM_REG_R0, r0)
        self.uc.reg_write(UC_ARM_REG_R1, r1)
        self.uc.reg_write(UC_ARM_REG_R2, r2)
        self.uc.reg_write(UC_ARM_REG_R3, r3)
        self.uc.emu_start(rva, self.o.LR_SENTINEL, count=5000)
        return self.uc.reg_read(UC_ARM_REG_R0)

    def test_all_21_formations_match_unicorn(self) -> None:
        tables = _parse_cs_formation_tables()
        for f in range(21):
            for p in range(11):
                raw = self._call(0x15AC334, f, p)
                self.assertEqual((raw & 0xFF, (raw >> 8) & 0xFF), tables[f][p], f"f={f} p={p}")

    def test_live_origin_matches_unicorn(self) -> None:
        tables = _parse_cs_formation_tables()
        for f in (0, 7, 10, 20):
            for ment in (0, 1, 2):
                for bx, by in ((10, 15), (2, 25), (18, 5), (0, 0), (20, 28)):
                    for p in range(11):
                        raw = self._call(0x15AC844, f, p, ment, (by << 8) | bx)
                        got = (raw & 0xFF, (raw >> 8) & 0xFF)
                        exp = _live_origin(tables, f, p, ment, bx, by)
                        self.assertEqual(got, exp, f"f={f} p={p} m={ment} ball=({bx},{by})")

    def test_def_origin_matches_unicorn(self) -> None:
        tables = _parse_cs_formation_tables()
        for f in (0, 7, 10):
            for ds in (0, 1, 2):
                for p in range(11):
                    raw = self._call(0x15AC9EC, f, p, ds)
                    ox, oy = tables[f][p]
                    if p == 0:
                        exp = (10, 0)
                    elif ds == 2:
                        exp = (ox, oy + 1)
                    elif ds == 0:
                        exp = (ox, max(2, oy) - 2)
                    else:
                        exp = (ox, oy)
                    self.assertEqual((raw & 0xFF, (raw >> 8) & 0xFF), exp, f"f={f} p={p} ds={ds}")

    def test_role_for_pitch_coord_matches_unicorn(self) -> None:
        for y in (0, 1, 5, 9, 10, 13, 16, 17, 25):
            raw = self._call(0x15ACF94, (y << 8) | 10)
            exp = 0 if y == 0 else (1 if y < 10 else (3 if y > 16 else 2))
            self.assertEqual(raw, exp, f"y={y}")

    def test_positional_modifier_matrix_matches_unicorn(self) -> None:
        mat = _parse_positional_modifier_matrix()
        player = self.o.HEAP_BASE + 0x400
        for row in range(14):
            self.uc.mem_write(player + 0x18, struct.pack("<I", row))
            for col in range(14):
                raw = self._call(0x107BA34, player, col)
                got = struct.unpack("<f", struct.pack("<I", raw))[0]
                self.assertAlmostEqual(got, mat[row][col], places=5, msg=f"({row},{col})")

    def test_boost_for_positional_change_matches_unicorn(self) -> None:
        for old_p in range(14):
            for new_p in range(14):
                for foot in range(4):
                    raw = self._call(0x107B574, old_p, new_p, foot)
                    got = struct.unpack("<f", struct.pack("<I", raw))[0]
                    right = foot in (1, 2)
                    left = foot in (0, 3)
                    exp = 1.0
                    if old_p in (11, 12) and new_p == 10:
                        exp = 1.12
                    elif old_p == 6 and new_p == 1:
                        exp = 1.05
                    elif old_p == 13 and ((new_p == 12 and right) or (new_p == 11 and left)):
                        exp = 1.02
                    elif old_p == 1 and ((new_p == 3 and right) or (new_p == 2 and left)):
                        exp = 1.02
                    self.assertAlmostEqual(got, exp, places=5, msg=f"({old_p},{new_p},{foot})")

    def test_update_active_rating_gk_matches_unicorn(self) -> None:
        player = self.o.HEAP_BASE + 0x500
        for base_lvl, growth, gk in ((40, 0.25, 65), (50, 0.8, 80), (70, 0.0, 50)):
            self.uc.mem_write(player + 0x2D, bytes([base_lvl]))
            self.uc.mem_write(player + 0x38, bytes([gk]))
            self.uc.mem_write(player + 0x40, struct.pack("<f", growth))
            self._call(0x1072D24, player, 10)  # y=0, x=10 (GK)
            raw = struct.unpack("<I", self.uc.mem_read(player + 0x8C, 4))[0]
            got = struct.unpack("<f", struct.pack("<I", raw))[0]
            exp_growth = (base_lvl + growth * (100 - base_lvl)) / 100.0
            exp = (7.0 + gk * 0.35) * exp_growth * 1.01
            self.assertAlmostEqual(got, exp, places=4)


if __name__ == "__main__":
    unittest.main()
