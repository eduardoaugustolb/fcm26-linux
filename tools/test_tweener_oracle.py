"""Differential oracle check: Tweener.Tween (tools/patches/Tweener.cs formulas)
against libil2cpp.so dispatcher at RVA 0x13b68dc.

Polynomial easing families only. Transcendental families (Circ, Elastic, Expo,
Sine) call libm icalls through a lazy resolver that Unicorn cannot execute
without a full IL2CPP runtime, so they are covered by disassembly inspection
of their leaves instead (standard Penner equations, same shape).

Skipped when the extracted native library is absent (CI has no XAPK data).
"""

from __future__ import annotations

import struct
import unittest
from pathlib import Path

from tools import il2cpp_oracle as oracle

ELF = oracle.DEFAULT_ELF
DISPATCHER_RVA = 0x13B68DC


def fbits(value: float) -> int:
    return struct.unpack("<I", struct.pack("<f", value))[0]


def run_tween(type_: int, time: float, overshoot: float = 0.0) -> float:
    result = oracle.run_function(
        ELF, DISPATCHER_RVA,
        args=(type_, fbits(time), fbits(0.0), fbits(1.0)),
        stack_args=(fbits(1.0), fbits(overshoot), fbits(0.0)),
    )
    return struct.unpack("<f", struct.pack("<I", result & 0xFFFFFFFF))[0]


def back_in(t, s=1.70158):
    return t * t * ((s + 1) * t - s)


def back_out(t, s=1.70158):
    t -= 1
    return t * t * ((s + 1) * t + s) + 1


def back_inout(t, s=1.70158 * 1.525):
    u = t * 2
    if u < 1:
        return 0.5 * (u * u * ((s + 1) * u - s))
    u -= 2
    return 0.5 * (u * u * ((s + 1) * u + s) + 2)


def bounce_out(t):
    if t < 1 / 2.75:
        return 7.5625 * t * t
    if t < 2 / 2.75:
        return 7.5625 * (t - 1.5 / 2.75) ** 2 + 0.75
    if t < 2.5 / 2.75:
        return 7.5625 * (t - 2.25 / 2.75) ** 2 + 0.9375
    return 7.5625 * (t - 2.625 / 2.75) ** 2 + 0.984375


def bounce_in(t):
    return 1 - bounce_out(1 - t)


def bounce_inout(t):
    if t < 0.5:
        return bounce_in(t * 2) * 0.5
    return bounce_out(t * 2 - 1) * 0.5 + 0.5


def cubic_in(t):
    return t ** 3


def cubic_out(t):
    return (t - 1) ** 3 + 1


def cubic_inout(t):
    u = t * 2
    if u < 1:
        return 0.5 * u ** 3
    return 0.5 * ((u - 2) ** 3 + 2)


def quad_in(t):
    return t * t


def quad_out(t):
    return -t * (t - 2)


def quad_inout(t):
    u = t * 2
    if u < 1:
        return 0.5 * u * u
    u -= 1
    return -0.5 * (u * (u - 2) - 1)


def quart_in(t):
    return t ** 4


def quart_out(t):
    return -((t - 1) ** 4 - 1)


def quart_inout(t):
    u = t * 2
    if u < 1:
        return 0.5 * u ** 4
    return -0.5 * ((u - 2) ** 4 - 2)


def quint_in(t):
    return t ** 5


def quint_out(t):
    return (t - 1) ** 5 + 1


def quint_inout(t):
    u = t * 2
    if u < 1:
        return 0.5 * u ** 5
    return 0.5 * ((u - 2) ** 5 + 2)


# binary Tweener.Type -> (reference, overshoot arg)
CASES = {
    1: (back_in, 1.70158), 2: (back_out, 1.70158), 3: (back_inout, 1.70158),
    4: (bounce_in, 0.0), 5: (bounce_out, 0.0), 6: (bounce_inout, 0.0),
    10: (cubic_in, 0.0), 11: (cubic_out, 0.0), 12: (cubic_inout, 0.0),
    19: (quad_in, 0.0), 20: (quad_out, 0.0), 21: (quad_inout, 0.0),
    22: (quart_in, 0.0), 23: (quart_out, 0.0), 24: (quart_inout, 0.0),
    25: (quint_in, 0.0), 26: (quint_out, 0.0), 27: (quint_inout, 0.0),
    31: (quint_in, 0.0), 32: (quint_out, 0.0), 33: (quint_inout, 0.0),
}


@unittest.skipUnless(ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
class TweenerOracleTests(unittest.TestCase):
    def test_none_is_identity(self) -> None:
        for t in (0.0, 0.25, 0.5, 0.75, 1.0):
            self.assertAlmostEqual(run_tween(0, t), t, places=5)

    def test_polynomial_families_match_penner(self) -> None:
        for type_, (reference, overshoot) in CASES.items():
            for t in (0.0, 0.25, 0.5, 0.75, 1.0):
                got = run_tween(type_, t, overshoot)
                self.assertAlmostEqual(
                    got, reference(t), places=4,
                    msg=f"type={type_} t={t}: got {got} want {reference(t)}",
                )


if __name__ == "__main__":
    unittest.main()
