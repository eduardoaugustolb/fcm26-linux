"""Testes do loader determinístico de CSD (issue #4 [M2.1]).

Cobertura:
  1. Contagens e valores de campos coincidem com a referência do parser
     (parse_csd.py) para cada dataset real disponível.
  2. Arquivo truncado produz TruncatedCsdError (exit 2) antes de instalar
     qualquer estado parcial (fixtures sintéticas).
"""

from __future__ import annotations

import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(REPO / "tools"))

from csd_loader import TruncatedCsdError, load_csd  # noqa: E402

DATASETS = [
    REPO / "extracted/datasets/assets/ClubsBinary.csd",
    REPO / "extracted/datasets/assets/DataSet1/PlayerBinary.csd",
    REPO / "extracted/datasets/assets/DataSet1/StaffBinary.csd",
    REPO / "extracted/datasets/assets/DataSet2/PlayerBinary.csd",
    REPO / "extracted/datasets/assets/DataSet2/StaffBinary.csd",
]


def _existing_datasets():
    return [p for p in DATASETS if p.is_file()]


def _parse_reference(path: Path):
    """Referência: algoritmo de parse_csd.py, chamado em processo (mesma
    fonte validada; evita fragilidade de JSON Lines com caracteres de controle)."""
    from parse_csd import Field, group_records, scan_strings

    data = path.read_bytes()
    fields = scan_strings(data, 3)
    records = group_records(fields, data)
    return [
        [(f.offset, f.length, f.text, f.encoding) for f in record]
        for record in records
    ]


def _csd_record(*names: bytes, sep: bytes = b"\x01\x00") -> bytes:
    """Registro sintético no formato real: strings contíguas separadas por
    blocos binários curtos (gap < 3 dentro do registro)."""
    return sep.join(names)


_RECORD_SEP = b"\x01\x00\x02\x00\x03\x00"  # gap >= 3: inicia novo registro


class TestCsdLoaderParity(unittest.TestCase):
    def test_counts_and_fields_match_reference(self):
        datasets = _existing_datasets()
        if not datasets:
            self.skipTest("nenhum dataset CSD encontrado (árvore limpa sem extracted/)")
        for path in datasets:
            with self.subTest(dataset=path.name):
                dataset = load_csd(path)
                reference = _parse_reference(path)
                got = [
                    [(f.offset, f.length, f.text, f.encoding) for f in record]
                    for record in dataset.records
                ]
                self.assertEqual(
                    len(got),
                    len(reference),
                    f"contagem de registros diverge em {path.name}",
                )
                for idx, (g, r) in enumerate(zip(got, reference)):
                    self.assertEqual(g, r, f"campos divergem no registro {idx} de {path.name}")

    def test_synthetic_fixture_roundtrip(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "synthetic.csd"
            payload = (
                _csd_record(b"Alpha", b"Bravo")
                + _RECORD_SEP
                + _csd_record(b"Charlie")
            )
            path.write_bytes(payload)
            dataset = load_csd(path)
            self.assertEqual(dataset.record_count, 2)
            self.assertEqual([f.text for f in dataset.records[0]], ["Alpha", "Bravo"])
            self.assertEqual([f.text for f in dataset.records[1]], ["Charlie"])


class TestCsdLoaderTruncation(unittest.TestCase):
    def test_truncated_length_prefix_raises_before_any_state(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "truncated.csd"
            # Sequência UTF-8 multibyte cortada no fim do arquivo.
            path.write_bytes(b"Nome valido\x01\x00" + "Clubeão".encode("utf-8")[:-2])
            with self.assertRaises(TruncatedCsdError) as ctx:
                load_csd(path)
            self.assertGreaterEqual(ctx.exception.offset, 0)

    def test_truncated_cli_exit_code_2(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "truncated.csd"
            path.write_bytes(b"Nome valido\x01\x00" + "Clubeão".encode("utf-8")[:-2])
            proc = subprocess.run(
                [sys.executable, str(REPO / "tools/csd_loader.py"), str(path)],
                capture_output=True,
                text=True,
            )
            self.assertEqual(proc.returncode, 2)
            self.assertIn("truncado", proc.stderr)

    def test_record_count_is_zero_when_loader_fails(self):
        """Atomicidade: em falha, nenhum registro é entregue (exceção, não lista parcial)."""
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "truncated.csd"
            path.write_bytes(b"Nome valido\x01\x00" + "Clubeão".encode("utf-8")[:-2])
            try:
                dataset = load_csd(path)
            except TruncatedCsdError:
                dataset = None
            self.assertTrue(dataset is None or dataset.record_count == 0)


if __name__ == "__main__":
    unittest.main()
