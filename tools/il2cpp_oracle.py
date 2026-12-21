#!/usr/bin/env python3
"""Differential oracle harness: run an IL2CPP ARM32 routine under Unicorn.

Usage:
  python3 tools/il2cpp_oracle.py <rva> [--args 0,0,0] [--max-steps 100000]

Maps the ELF segments of libil2cpp.so into a Unicorn ARMv7 emulator, executes
the routine at the given RVA with a deterministic stack/heap and returns r0.
The same inputs always produce the same output (differential oracle), and an
invalid RVA fails with a diagnostic instead of executing garbage.
"""

from __future__ import annotations

import argparse
import os
import struct
import sys
from pathlib import Path

from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UcError
from unicorn.arm_const import (
    UC_ARM_REG_R0,
    UC_ARM_REG_R1,
    UC_ARM_REG_R2,
    UC_ARM_REG_R3,
    UC_ARM_REG_SP,
    UC_ARM_REG_LR,
    UC_ARM_REG_PC,
    UC_ARM_REG_FPEXC,
)

DEFAULT_ELF = Path(os.environ.get("FCM26_ARMV7_SO", "extracted/native-full/lib/armeabi-v7a/libil2cpp.so"))

STACK_BASE = 0x7F000000
STACK_SIZE = 0x100000
HEAP_BASE = 0x10000000
HEAP_SIZE = 0x100000
LR_SENTINEL = 0xDEAD0000


class OracleError(RuntimeError):
    """Diagnostic failure: the routine cannot be executed safely."""


def load_segments(data: bytes) -> list[tuple[int, int, int, int]]:
    """Return (vaddr, offset, filesz, memsz) for each PT_LOAD segment."""
    if len(data) < 0x34 or data[:4] != b"\x7fELF":
        raise OracleError("entrada nao e um ELF32 valido")
    ei_class, ei_data = data[4], data[5]
    if ei_class != 1 or ei_data != 1:
        raise OracleError("esperado ELF32 little-endian (ARM)")
    phoff = struct.unpack_from("<I", data, 0x1C)[0]
    phentsize = struct.unpack_from("<H", data, 0x2A)[0]
    phnum = struct.unpack_from("<H", data, 0x2C)[0]
    segments = []
    for i in range(phnum):
        base = phoff + i * phentsize
        if base + 32 > len(data):
            raise OracleError("program header truncado")
        p_type, _p_offset, p_vaddr, _pa, p_filesz, p_memsz, _flags, _align = struct.unpack_from(
            "<8I", data, base
        )
        if p_type == 1:
            segments.append((p_vaddr, _p_offset, p_filesz, p_memsz))
    if not segments:
        raise OracleError("ELF sem segmentos PT_LOAD")
    return segments


def map_elf(uc: Uc, data: bytes, segments: list[tuple[int, int, int, int]]) -> None:
    # Mapeia o intervalo contínuo inteiro coberto pelos PT_LOADs: evita buracos
    # entre segmentos que causariam UC_ERR_READ_UNMAPPED em acessos via GOT.
    lo = min(vaddr for vaddr, _o, _f, _m in segments) & ~0xFFF
    hi = max(vaddr + memsz for vaddr, _o, _f, memsz in segments)
    hi = (hi + 0xFFF) & ~0xFFF
    uc.mem_map(lo, hi - lo)
    for vaddr, offset, filesz, _memsz in segments:
        uc.mem_write(vaddr, data[offset : offset + filesz])


def run_function(
    elf_path: Path,
    rva: int,
    args: tuple[int, int, int, int] = (0, 0, 0, 0),
    max_steps: int = 1_000_000,
    stack_args: tuple[int, ...] = (),
    heap_writes: dict[int, bytes] | None = None,
) -> int:
    """Execute the routine at ``rva`` and return r0. Deterministic by design."""
    # Unicorn trata count <= 0 como "sem limite": sem esta guarda um loop
    # infinito travaria o harness em vez de falhar com OracleError.
    if max_steps < 1:
        raise OracleError(f"max-steps invalido {max_steps}: deve ser >= 1")
    data = Path(elf_path).read_bytes()
    segments = load_segments(data)
    if not any(vaddr <= rva < vaddr + memsz for vaddr, _o, _f, memsz in segments):
        raise OracleError(f"RVA invalido 0x{rva:08x}: fora de qualquer segmento PT_LOAD")

    uc = Uc(UC_ARCH_ARM, UC_MODE_ARM)
    map_elf(uc, data, segments)
    uc.mem_map(STACK_BASE - STACK_SIZE, STACK_SIZE)
    uc.mem_map(HEAP_BASE, HEAP_SIZE)
    uc.mem_map(LR_SENTINEL & ~0xFFF, 0x1000)
    for address, payload in (heap_writes or {}).items():
        uc.mem_write(address, payload)

    uc.reg_write(UC_ARM_REG_SP, STACK_BASE - 0x1000)
    uc.reg_write(UC_ARM_REG_FPEXC, 0x40000000)  # enable VFP (routes with float args)
    for i, value in enumerate(args[:4]):
        uc.reg_write(UC_ARM_REG_R0 + i, value)
    for i, value in enumerate(stack_args):
        uc.mem_write(STACK_BASE - 0x1000 + i * 4, struct.pack("<I", value & 0xFFFFFFFF))
    uc.reg_write(UC_ARM_REG_LR, LR_SENTINEL)

    try:
        uc.emu_start(rva, LR_SENTINEL, count=max_steps)
    except UcError as error:
        pc = uc.reg_read(UC_ARM_REG_PC)
        raise OracleError(f"falha de emulacao em 0x{pc:08x}: {error}") from error
    pc = uc.reg_read(UC_ARM_REG_PC)
    if pc != LR_SENTINEL:
        raise OracleError(
            f"execucao interrompida antes do retorno em 0x{pc:08x} "
            f"(limite de {max_steps} instrucoes)"
        )
    return uc.reg_read(UC_ARM_REG_R0)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rva", type=lambda value: int(value, 0))
    parser.add_argument("--elf", type=Path, default=DEFAULT_ELF)
    parser.add_argument("--args", default="0,0,0,0", help="r0..r3 em decimal/hex")
    parser.add_argument("--max-steps", type=int, default=1_000_000)
    options = parser.parse_args()
    args = tuple(int(part, 0) for part in options.args.split(","))
    try:
        result = run_function(options.elf, options.rva, args, options.max_steps)
    except OracleError as error:
        print(f"ORACLE-ERROR: {error}", file=sys.stderr)
        return 2
    print(f"r0=0x{result:08x}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
