#!/usr/bin/env python3
"""Small Capstone helper for IL2CPP ARM32 functions.

Usage:
  python3 tools/il2cpp_disasm.py <rva> [--count 200]

Prints ARM instructions and resolves PC-relative literal loads into the ELF.
"""

from __future__ import annotations

import argparse
import struct
import sys
from pathlib import Path

from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM, CS_MODE_LITTLE_ENDIAN
from capstone.arm import ARM_OP_MEM, ARM_REG_PC

ELF = Path("extracted/native-full/lib/armeabi-v7a/libil2cpp.so")
DATA = ELF.read_bytes()
# The ELF is mapped 1:1 for executable sections; .data.rel.ro has a +0x4000
# delta which is handled by the program headers below.
PHOFF = struct.unpack_from("<I", DATA, 0x1C)[0]
PHNUM = struct.unpack_from("<H", DATA, 0x2C)[0]
PHENT = struct.unpack_from("<H", DATA, 0x2A)[0]
SEGMENTS = []
for i in range(PHNUM):
    p_type, p_offset, p_vaddr, _paddr, p_filesz, p_memsz, _flags, _align = struct.unpack_from(
        "<8I", DATA, PHOFF + i * PHENT
    )
    if p_type == 1:
        SEGMENTS.append((p_vaddr, p_offset, p_filesz, p_memsz))


def va_to_offset(va: int) -> int | None:
    for vaddr, offset, filesz, memsz in SEGMENTS:
        if vaddr <= va < vaddr + memsz and va - vaddr < filesz:
            return offset + va - vaddr
    return None


def read_u32(va: int) -> int | None:
    offset = va_to_offset(va)
    if offset is None:
        return None
    return struct.unpack_from("<I", DATA, offset)[0]


def resolve_operand(insn, op) -> str | None:
    if op.type == ARM_OP_MEM and op.mem.base == ARM_REG_PC and insn.mnemonic == "ldr":
        target = (insn.address + 8 + op.mem.disp) & ~3
        value = read_u32(target)
        if value is None:
            return None
        return f"=0x{value:08x}"
    return None


def load_method_names() -> dict[int, str]:
    names = {}
    path = Path("analysis/il2cpp/method-rvas.tsv")
    if not path.exists():
        return names
    for line in path.read_text(encoding="utf-8").splitlines()[1:]:
        parts = line.split("\t")
        if len(parts) >= 4:
            names[int(parts[3], 16)] = parts[1]
    return names


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rva", type=lambda value: int(value, 0))
    parser.add_argument("--count", type=int, default=200)
    args = parser.parse_args()
    method_names = load_method_names()

    md = Cs(CS_ARCH_ARM, CS_MODE_ARM | CS_MODE_LITTLE_ENDIAN)
    md.detail = True
    offset = va_to_offset(args.rva)
    if offset is None:
        print(f"RVA 0x{args.rva:x} is not file-backed", file=sys.stderr)
        return 1
    code = DATA[offset : offset + args.count * 4]
    for insn in md.disasm(code, args.rva):
        operands = insn.op_str
        annotations = []
        for op in insn.operands:
            resolved = resolve_operand(insn, op)
            if resolved:
                annotations.append(resolved)
        suffix = f"  ; {' '.join(annotations)}" if annotations else ""
        if insn.mnemonic in ("bl", "b", "bne", "beq", "ble", "bge", "blt", "bgt", "bls", "bhi"):
            target = int(insn.op_str.lstrip("#"), 16)
            if target in method_names:
                suffix += f"  -> {method_names[target]}"
        print(f"0x{insn.address:08x}\t{insn.mnemonic}\t{operands}{suffix}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
