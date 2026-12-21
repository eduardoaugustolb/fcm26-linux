#!/usr/bin/env python3
"""ARMv7 reference tests for Player average match rating."""

from __future__ import annotations

import struct
import unittest

from tools import il2cpp_oracle as oracle

ELF = oracle.DEFAULT_ELF
THIS = oracle.HEAP_BASE


def fbits(x: float) -> int:
    return struct.unpack("<I", struct.pack("<f", x))[0]


@unittest.skipUnless(ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
class AverageRatingOracleTests(unittest.TestCase):
    def test_average_matches_binary(self) -> None:
        ratings = THIS + 0x1000
        writes = {THIS + 0x64: struct.pack("<I", ratings)}
        for r0, r1, r2 in [(650, 650, 650), (900, 300, 600), (0, 0, 0), (1000, 999, 1), (650, 0, 0)]:
            with self.subTest(ratings=(r0, r1, r2)):
                w = dict(writes)
                # array: header 0x10, length at +0xc, data at +0x10
                w[ratings + 0xC] = struct.pack("<I", 3)
                for i, v in enumerate((r0, r1, r2)):
                    w[ratings + 0x10 + 2 * i] = struct.pack("<h", v)
                got = oracle.run_function(ELF, 0x106DF78, args=(THIS,), heap_writes=w)
                want = fbits(((r0 + r1 + r2) // 3) / 100.0)
                self.assertEqual(got, want)


if __name__ == "__main__":
    unittest.main()
