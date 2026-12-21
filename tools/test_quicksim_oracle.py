"""Differential oracle for the MatchEngine.IsPaused getter.

The body at 0xedc990 is five instructions with no calls:

    ldr   r1, [r0, #0xbc]
    mov   r0, #0
    cmp   r1, #0
    movwgt r0, #1
    bx    lr

The historical QuickSimFixture label in the RVA table is shifted.
This test pins the pause word at this+0xbc (#7, #18, #78). The
simulation entry at 0xed9f8c is outside this comparison.

Skipped when the extracted native library is absent (CI has no XAPK data).
"""

from __future__ import annotations

import struct
import unittest

from tools import il2cpp_oracle as oracle

ELF = oracle.DEFAULT_ELF
QUICKSIM_FIXTURE_RVA = 0xEDC990
ENGINE = oracle.HEAP_BASE
FIELD_OFFSET = 0xBC


def run_quicksim(word: int) -> int:
    return oracle.run_function(
        ELF, QUICKSIM_FIXTURE_RVA, args=(ENGINE, 0, 0, 0),
        heap_writes={ENGINE + FIELD_OFFSET: struct.pack("<I", word & 0xFFFFFFFF)},
    )


def reference(word: int) -> int:
    signed = word - 2**32 if word >= 2**31 else word
    return 1 if signed > 0 else 0


@unittest.skipUnless(ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
class QuickSimOracleTests(unittest.TestCase):
    def test_word_gate_matches_binary(self) -> None:
        cases = [
            0, 1, -1, 42, -42, 2**31 - 1, -(2**31), 5000, -5000,
            # float bit patterns stored in the same word
            struct.unpack("<I", struct.pack("<f", 0.5))[0],
            struct.unpack("<I", struct.pack("<f", -0.5))[0],
            struct.unpack("<I", struct.pack("<f", 0.0))[0],
            struct.unpack("<I", struct.pack("<f", -0.0))[0],
            0x7FC00000,  # quiet NaN bits: positive as a signed word
        ]
        for word in cases:
            with self.subTest(word=hex(word)):
                self.assertEqual(run_quicksim(word), reference(word))


if __name__ == "__main__":
    unittest.main()
