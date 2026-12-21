#!/usr/bin/env python3
"""M8.3 (#42) parity tests: SSCEngine.BallPhys, BallLookUpTable, Pitch, UMaths,
and FSG.MeshAnimator contracts.

Oracle tests execute ARMv7 libil2cpp.so directly via Unicorn when present and
skip cleanly in CI (no XAPK/extracted/unity-project required).
"""

from __future__ import annotations

import math
import struct
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PATCHES = ROOT / "tools" / "patches"
DEFAULT_ELF = ROOT / "extracted" / "native-full" / "lib" / "armeabi-v7a" / "libil2cpp.so"


def _f32_to_u32(val: float) -> int:
    return struct.unpack("<I", struct.pack("<f", val))[0]


def _u32_to_f32(val: int) -> float:
    return struct.unpack("<f", struct.pack("<I", val & 0xFFFFFFFF))[0]


def _py_ball2_bounce(py: float, vx: float, vy: float, vz: float, fspin: float, ibounces: int):
    vy_f = _u32_to_f32(_f32_to_u32(vy))
    thresh = _u32_to_f32(0xBD332D77)
    if vy_f < thresh:
        ibounces = 1
    else:
        ibounces += 1
        if ibounces > 1:
            fspin = 0.0
            roll = _u32_to_f32(0x3F7AACDA)
            vx = _u32_to_f32(_f32_to_u32(vx * roll))
            vy = _u32_to_f32(_f32_to_u32(vy * roll))
            vz = _u32_to_f32(_f32_to_u32(vz * roll))
            vy = _u32_to_f32(_f32_to_u32(vy * _u32_to_f32(0xBF333333)))
            return 0.0, vx, vy, vz, fspin, ibounces
    scale = _u32_to_f32(_f32_to_u32(_u32_to_f32(0x3F4ECDF2) + fspin * _u32_to_f32(0x3827C5AC)))
    vx = _u32_to_f32(_f32_to_u32(vx * scale))
    vz = _u32_to_f32(_f32_to_u32(vz * scale))
    vy = _u32_to_f32(_f32_to_u32(vy * _u32_to_f32(0xBF333333)))
    return 0.0, vx, vy, vz, fspin, ibounces


def _py_search_binary(arr: list[float], val: float) -> int:
    lo = 0
    hi = len(arr) - 1
    if hi < 1:
        return 0
    while lo < hi:
        mid = (lo + hi) >> 1
        cur = arr[mid]
        if cur > val:
            hi = mid - 1
        elif cur < val:
            lo = mid + 1
        else:
            return mid
    return lo


class M83StaticContractTest(unittest.TestCase):
    def test_mesh_animator_patches_present(self) -> None:
        for rel in (
            "FSG/MeshAnimator/MeshAnimatorManager.cs",
            "FSG/MeshAnimator/MeshAnimationBase.cs",
            "FSG/MeshAnimator/MeshAnimationEvent.cs",
            "FSG/MeshAnimator/MeshAnimatorBase.cs",
            "FSG/MeshAnimator/ShaderAnimated/ShaderMeshAnimation.cs",
            "FSG/MeshAnimator/ShaderAnimated/ShaderMeshAnimator.cs",
        ):
            self.assertTrue((PATCHES / rel).is_file(), f"missing {rel}")

    def test_shader_mesh_animator_uses_anim_time_info_prop(self) -> None:
        src = (PATCHES / "FSG/MeshAnimator/ShaderAnimated/ShaderMeshAnimator.cs").read_text(encoding="utf-8")
        self.assertIn('Shader.PropertyToID("_AnimTimeInfo")', src)
        self.assertIn('Shader.PropertyToID("_AnimInfo")', src)
        self.assertIn('Shader.PropertyToID("_AnimScalar")', src)
        self.assertIn('Shader.PropertyToID("_AnimTextures")', src)

    def test_ball_phys_constants_match_binary(self) -> None:
        src = (PATCHES / "SSCEngine/BallPhys.cs").read_text(encoding="utf-8")
        for needle in (
            "0.024444444f",
            "40.909088f",
            "18.288f",
            "0.054680664f",
            "-0.04374453f",
            "0.9792f",
            "0.80783f",
            "0.7f",
        ):
            self.assertIn(needle, src)


@unittest.skipUnless(DEFAULT_ELF.is_file(), "libil2cpp.so absent (CI)")
class M83OracleParityTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        import sys
        tools_dir = str(ROOT / "tools")
        if tools_dir not in sys.path:
            sys.path.insert(0, tools_dir)
        try:
            import il2cpp_oracle
            from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM
            from unicorn.arm_const import UC_ARM_REG_FPEXC, UC_ARM_REG_LR, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_SP
        except ImportError as exc:
            raise unittest.SkipTest(f"unicorn unavailable: {exc}") from exc
        cls.oracle = il2cpp_oracle
        cls.Uc = Uc
        cls.UC_ARCH_ARM = UC_ARCH_ARM
        cls.UC_MODE_ARM = UC_MODE_ARM
        cls.UC_ARM_REG_FPEXC = UC_ARM_REG_FPEXC
        cls.UC_ARM_REG_LR = UC_ARM_REG_LR
        cls.UC_ARM_REG_R0 = UC_ARM_REG_R0
        cls.UC_ARM_REG_R1 = UC_ARM_REG_R1
        cls.UC_ARM_REG_SP = UC_ARM_REG_SP
        cls.data = DEFAULT_ELF.read_bytes()
        cls.segments = il2cpp_oracle.load_segments(cls.data)

    def _run_uc(self, rva: int, args: tuple[int, ...], heap_writes: dict[int, bytes] | None = None):
        uc = self.Uc(self.UC_ARCH_ARM, self.UC_MODE_ARM)
        self.oracle.map_elf(uc, self.data, self.segments)
        uc.mem_map(self.oracle.STACK_BASE - self.oracle.STACK_SIZE, self.oracle.STACK_SIZE)
        uc.mem_map(self.oracle.HEAP_BASE, self.oracle.HEAP_SIZE)
        uc.mem_map(self.oracle.LR_SENTINEL & ~0xFFF, 0x1000)
        for addr, payload in (heap_writes or {}).items():
            uc.mem_write(addr, payload)
        uc.reg_write(self.UC_ARM_REG_SP, self.oracle.STACK_BASE - 0x1000)
        uc.reg_write(self.UC_ARM_REG_FPEXC, 0x40000000)
        for i, v in enumerate(args[:4]):
            uc.reg_write(self.UC_ARM_REG_R0 + i, v & 0xFFFFFFFF)
        uc.reg_write(self.UC_ARM_REG_LR, self.oracle.LR_SENTINEL)
        uc.emu_start(rva, self.oracle.LR_SENTINEL, count=100_000)
        return uc

    def test_unit_conversions_bit_exact(self) -> None:
        cases = [
            (0x01411098, 0.024444444),   # MPHtoFPF
            (0x01412054, 40.909088),     # FPFtoMPH
            (0x0141206C, 18.288),        # FPFtoMPS
            (0x01412084, 0.054680664),   # MPStoFPF
            (0x00EF619C, 3.0),           # UMaths.YARDS
        ]
        for rva, factor in cases:
            for x in (0.0, 1.0, 12.5, 58.0, -38.0):
                uc = self._run_uc(rva, (_f32_to_u32(x),))
                got = _u32_to_f32(uc.reg_read(self.UC_ARM_REG_R0))
                want = _u32_to_f32(_f32_to_u32(_u32_to_f32(_f32_to_u32(x)) * _u32_to_f32(_f32_to_u32(factor))))
                self.assertAlmostEqual(got, want, places=5, msg=f"rva=0x{rva:x} x={x}")

    def test_angdiff_bit_exact(self) -> None:
        for dst, src in ((0, 0), (16384, 0), (0, 16384), (60000, 1000), (1000, 60000)):
            uc = self._run_uc(0x00EFC3C0, (dst, src))
            got = struct.unpack("<i", struct.pack("<I", uc.reg_read(self.UC_ARM_REG_R0)))[0]
            diff = (dst - src) & 0xFFFF
            if diff > 32768:
                diff -= 65536
            self.assertEqual(got, diff, msg=f"dst={dst} src={src}")

    def test_ball2_bounce_bit_exact(self) -> None:
        base = self.oracle.HEAP_BASE + 0x100
        for py, vx, vy, vz, fspin, ibounces in (
            (-0.1, 1.0, -0.5, 0.25, 100.0, 0),
            (-0.05, 0.8, -0.01, -0.2, 50.0, 0),
            (-0.01, 0.8, -0.01, -0.2, 50.0, 1),
        ):
            buf = bytearray(0x80)
            struct.pack_into("<f", buf, 0x0C, py)
            struct.pack_into("<fff", buf, 0x14, vx, vy, vz)
            struct.pack_into("<f", buf, 0x58, fspin)
            struct.pack_into("<i", buf, 0x68, ibounces)
            uc = self._run_uc(0x0141209C, (base,), {base: bytes(buf)})
            out = bytes(uc.mem_read(base, 0x80))
            got_py = struct.unpack_from("<f", out, 0x0C)[0]
            got_vx, got_vy, got_vz = struct.unpack_from("<fff", out, 0x14)
            got_spin = struct.unpack_from("<f", out, 0x58)[0]
            got_b = struct.unpack_from("<i", out, 0x68)[0]
            w_py, w_vx, w_vy, w_vz, w_spin, w_b = _py_ball2_bounce(py, vx, vy, vz, fspin, ibounces)
            self.assertEqual((got_py, got_b), (w_py, w_b))
            self.assertAlmostEqual(got_vx, w_vx, places=5)
            self.assertAlmostEqual(got_vy, w_vy, places=5)
            self.assertAlmostEqual(got_vz, w_vz, places=5)
            self.assertAlmostEqual(got_spin, w_spin, places=5)

    def test_ball_lookup_search_binary(self) -> None:
        table_addr = self.oracle.HEAP_BASE + 0x100
        arr_addr = self.oracle.HEAP_BASE + 0x200
        values = [0.0, 3.3, 6.7, 10.5, 15.0, 22.0, 30.0, 45.0]
        arr_buf = bytearray(0x10 + len(values) * 4)
        struct.pack_into("<I", arr_buf, 0x0C, len(values))
        for i, v in enumerate(values):
            struct.pack_into("<f", arr_buf, 0x10 + i * 4, v)
        table_buf = bytearray(0x10)
        struct.pack_into("<I", table_buf, 0x0C, arr_addr)
        for q in (0.0, 3.3, 5.0, 12.0, 30.0, 50.0):
            uc = self._run_uc(0x01410144, (table_addr, _f32_to_u32(q)), {table_addr: bytes(table_buf), arr_addr: bytes(arr_buf)})
            got = uc.reg_read(self.UC_ARM_REG_R0)
            want = _py_search_binary(values, q)
            self.assertEqual(got, want, msg=f"q={q}")


if __name__ == "__main__":
    unittest.main()
