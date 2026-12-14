"""Testes do oráculo diferencial ARMv7 (tools/il2cpp_oracle.py).

Fixtures sintéticas: um ELF32 ARM mínimo é gerado em memória, sem depender
dos binários originais do jogo.
"""

from __future__ import annotations

import contextlib
import io
import struct
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from tools import il2cpp_oracle as oracle


def build_synthetic_elf(code: bytes, vaddr: int = 0x1000) -> bytes:
    """ELF32 little-endian com um PT_LOAD contendo ``code`` em ``vaddr``."""
    ehdr = bytearray(0x34)
    ehdr[0:4] = b"\x7fELF"
    ehdr[4] = 1  # ELFCLASS32
    ehdr[5] = 1  # little-endian
    struct.pack_into("<H", ehdr, 0x10, 2)  # ET_EXEC
    struct.pack_into("<H", ehdr, 0x12, 40)  # EM_ARM
    struct.pack_into("<I", ehdr, 0x18, vaddr)  # e_entry
    struct.pack_into("<I", ehdr, 0x1C, 0x34)  # e_phoff
    struct.pack_into("<H", ehdr, 0x2A, 32)  # e_phentsize
    struct.pack_into("<H", ehdr, 0x2C, 1)  # e_phnum
    phdr = struct.pack("<8I", 1, 0x54, vaddr, vaddr, len(code), len(code), 5, 0x1000)
    return bytes(ehdr) + phdr + code


# add r0, r0, r1 ; bx lr  ( Thumb-safe: usa ARM mode)
ADD_CODE = struct.pack("<II", 0xE0800001, 0xE12FFF1E)

# ldr r0, [r0, #0xbc] ; bx lr
LOAD_CODE = struct.pack("<II", 0xE59000BC, 0xE12FFF1E)

# b . ; bx lr  (loop infinito: nunca retorna)
LOOP_CODE = struct.pack("<II", 0xEAFFFFFE, 0xE12FFF1E)


class OracleSyntheticTests(unittest.TestCase):
    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory()
        self.elf = Path(self._tmp.name) / "synthetic.so"
        self.elf.write_bytes(build_synthetic_elf(ADD_CODE))

    def tearDown(self) -> None:
        self._tmp.cleanup()

    def test_heap_writes_semeia_memoria_sintetica(self) -> None:
        load_elf = Path(self._tmp.name) / "load.so"
        load_elf.write_bytes(build_synthetic_elf(LOAD_CODE))
        base = oracle.HEAP_BASE
        result = oracle.run_function(
            load_elf, 0x1000, args=(base, 0, 0, 0),
            heap_writes={base + 0xBC: struct.pack("<i", -42)},
        )
        self.assertEqual(result & 0xFFFFFFFF, (-42) & 0xFFFFFFFF)

    def test_executa_e_retorna_r0(self) -> None:
        result = oracle.run_function(self.elf, 0x1000, args=(2, 3, 0, 0), max_steps=2)
        self.assertEqual(result, 5)

    def test_limite_de_passos_rejeita_resultado_parcial(self) -> None:
        with self.assertRaisesRegex(oracle.OracleError, "antes do retorno"):
            oracle.run_function(self.elf, 0x1000, args=(2, 3, 0, 0), max_steps=1)

    def test_limite_interrompe_loop_sem_retorno(self) -> None:
        loop_elf = Path(self._tmp.name) / "loop.so"
        loop_elf.write_bytes(build_synthetic_elf(LOOP_CODE))
        with self.assertRaisesRegex(oracle.OracleError, "antes do retorno"):
            oracle.run_function(loop_elf, 0x1000, args=(2, 3, 0, 0), max_steps=10)

    def test_orcamento_invalido_rejeitado_sem_executar(self) -> None:
        # No Unicorn, count <= 0 significa "sem limite": 0/negativo deve
        # virar OracleError em vez de retornar r0 ou travar num loop.
        for steps in (0, -1):
            with self.subTest(max_steps=steps):
                with self.assertRaisesRegex(oracle.OracleError, "max-steps invalido"):
                    oracle.run_function(self.elf, 0x1000, args=(2, 3, 0, 0), max_steps=steps)

    def test_cli_orcamento_zero_sai_com_2(self) -> None:
        argv = [
            "il2cpp_oracle.py", "0x1000",
            "--elf", str(self.elf), "--args", "2,3,0,0", "--max-steps", "0",
        ]
        stderr = io.StringIO()
        with mock.patch.object(sys, "argv", argv), contextlib.redirect_stderr(stderr):
            code = oracle.main()
        self.assertEqual(code, 2)
        self.assertIn("ORACLE-ERROR: max-steps invalido 0", stderr.getvalue())

    def test_determinismo_entre_execucoes_independentes(self) -> None:
        first = oracle.run_function(self.elf, 0x1000, args=(7, 35, 0, 0))
        second = oracle.run_function(self.elf, 0x1000, args=(7, 35, 0, 0))
        self.assertEqual(first, second)
        self.assertEqual(first, 42)

    def test_rva_invalido_falha_com_diagnostico(self) -> None:
        with self.assertRaises(oracle.OracleError) as ctx:
            oracle.run_function(self.elf, 0xDEADBEEF)
        self.assertIn("RVA invalido", str(ctx.exception))

    def test_entrada_nao_elf_falha_com_diagnostico(self) -> None:
        bad = Path(self._tmp.name) / "bad.so"
        bad.write_bytes(b"nao e um elf")
        with self.assertRaises(oracle.OracleError) as ctx:
            oracle.run_function(bad, 0x1000)
        self.assertIn("ELF32", str(ctx.exception))

    def test_segmentos_sem_pt_load_falham(self) -> None:
        data = bytearray(build_synthetic_elf(ADD_CODE))
        struct.pack_into("<I", data, 0x34, 9)  # PT_LOAD -> PT_TLS-ish inválido p/ carga
        path = Path(self._tmp.name) / "noload.so"
        path.write_bytes(bytes(data))
        with self.assertRaises(oracle.OracleError):
            oracle.run_function(path, 0x1000)


if __name__ == "__main__":
    unittest.main()
