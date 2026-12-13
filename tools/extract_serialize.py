#!/usr/bin/env python3
"""Extract the field-write sequence of Club.Serialize from libil2cpp.so.

The true Serialize body is not at its codemap label (labels are locally
shifted in the Club cluster). It was located by scanning for
BitConverter.GetBytes call sites: the large body starting at RVA
0x10324b4 (labelled DisplayClass309_0::.ctor) serializes a string field
via Encoding.GetBytes (BLX through [klass+0x158]) and then a sub-object
at [this+0x40] via BitConverter.GetBytes overloads. This tool emits the
ordered (site, overload, preceding field load) sequence as JSON so the
field order can be mapped to Club.cs stub fields without re-disassembling
by hand. It does not generate C# by itself.
"""

from __future__ import annotations

import argparse
import json
import re
import struct
import sys
from pathlib import Path

from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM, CS_MODE_LITTLE_ENDIAN

ELF = Path("extracted/native-full/lib/armeabi-v7a/libil2cpp.so")
GET_BYTES = {0x29901E4, 0x29902E4, 0x29904E8, 0x29905FC, 0x2990678}
LOAD_RE = re.compile(r"\b(ldr|ldrh|ldrsb|ldrb|vldr)\b.*\[(r\d+|sl|fp|sb)(?:, #(0x[0-9a-f]+|\d+))?\]")


def segments(data: bytes):
    phoff = struct.unpack_from("<I", data, 0x1C)[0]
    phnum = struct.unpack_from("<H", data, 0x2C)[0]
    phent = struct.unpack_from("<H", data, 0x2A)[0]
    out = []
    for i in range(phnum):
        t, o, v, _p, fs, _ms, _fl, _al = struct.unpack_from("<8I", data, phoff + i * phent)
        if t == 1:
            out.append((v, o, fs))
    return out


def va_to_offset(segs, va):
    for v, o, fs in segs:
        if v <= va < v + fs:
            return o + va - v
    return None


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--start", type=lambda v: int(v, 0), default=0x10324B4)
    parser.add_argument("--end", type=lambda v: int(v, 0), default=0x10343EC)
    parser.add_argument("--elf", type=Path, default=ELF)
    parser.add_argument("--out", type=Path, default=Path("analysis/club-serialize-sequence.json"))
    args = parser.parse_args(argv)

    data = args.elf.read_bytes()
    segs = segments(data)
    offset = va_to_offset(segs, args.start)
    if offset is None:
        print(f"RVA 0x{args.start:x} is not file-backed", file=sys.stderr)
        return 1
    md = Cs(CS_ARCH_ARM, CS_MODE_ARM | CS_MODE_LITTLE_ENDIAN)
    insns = list(md.disasm(data[offset:offset + (args.end - args.start)], args.start))

    sequence = []
    for idx, insn in enumerate(insns):
        kind = None
        if insn.mnemonic == "bl":
            try:
                target = int(insn.op_str.strip("#"), 16)
            except ValueError:
                continue
            if target in GET_BYTES:
                kind = f"BitConverter.GetBytes@{hex(target)}"
        elif insn.mnemonic == "blx":
            window = " ".join(f"{i.mnemonic} {i.op_str}" for i in insns[max(0, idx - 3):idx])
            if "#0x158" in window:
                kind = "Encoding.GetBytes (virtual [klass+0x158])"
        if kind is None:
            continue
        load = None
        for prev in reversed(insns[max(0, idx - 24):idx]):
            m = LOAD_RE.search(f"{prev.mnemonic} {prev.op_str}")
            if m and m.group(3):
                off = int(m.group(3), 0)
                # skip vtable/klass loads (Encoding instance at [klass+0x158] etc.)
                if off >= 0x100:
                    continue
                load = {
                    "op": m.group(1),
                    "base": m.group(2),
                    "offset": off,
                    "site": hex(prev.address),
                }
                break
        sequence.append({"site": hex(insn.address), "call": kind, "load": load})

    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(json.dumps({
        "start": hex(args.start),
        "end": hex(args.end),
        "count": len(sequence),
        "sequence": sequence,
    }, indent=2) + "\n", encoding="utf-8")
    print(f"wrote {args.out} ({len(sequence)} sites)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
