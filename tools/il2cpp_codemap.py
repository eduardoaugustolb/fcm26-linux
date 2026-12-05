#!/usr/bin/env python3
"""Map IL2CPP metadata methods to native RVAs in an ARM32 libil2cpp.so.

The mapper reconstructs Unity's per-assembly Il2CppCodeGenModule tables from
the ELF, then pairs their method-pointer arrays with the method definitions of
the matching metadata image. The pairing is exact for this binary: the
Assembly-CSharp module has 17,876 pointers and the metadata image has 17,876
methods in the same order.
"""

from __future__ import annotations

import argparse
import re
import struct
import sys
from dataclasses import dataclass
from pathlib import Path

from il2cpp_metadata import Il2CppMetadata

ELF_HEADER = struct.Struct("<16sHHIIIIIHHHHHH")
PROGRAM_HEADER = struct.Struct("<8I")


@dataclass
class CodeGenModule:
    name: str
    method_pointer_count: int
    method_pointers_va: int
    method_pointers: list[int]


class Elf32:
    def __init__(self, path: Path):
        self.data = path.read_bytes()
        header = ELF_HEADER.unpack_from(self.data, 0)
        self.entry = header[4]
        self.phoff = header[5]
        self.phentsize = header[9]
        self.phnum = header[10]
        self.segments: list[tuple[int, int, int, int]] = []
        for index in range(self.phnum):
            p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align = PROGRAM_HEADER.unpack_from(
                self.data, self.phoff + index * self.phentsize
            )
            if p_type == 1:
                self.segments.append((p_vaddr, p_offset, p_filesz, p_memsz))

    def va_to_offset(self, va: int) -> int | None:
        for vaddr, offset, filesz, memsz in self.segments:
            if vaddr <= va < vaddr + memsz:
                if va - vaddr < filesz:
                    return offset + va - vaddr
                return None
        return None

    def offset_to_va(self, offset: int) -> int | None:
        for vaddr, file_offset, filesz, memsz in self.segments:
            if file_offset <= offset < file_offset + filesz:
                return vaddr + offset - file_offset
        return None

    def cstring(self, va: int, limit: int = 512) -> str:
        offset = self.va_to_offset(va)
        if offset is None:
            return ""
        end = self.data.find(b"\0", offset, offset + limit)
        if end < 0:
            end = offset + limit
        return self.data[offset:end].decode("utf-8", errors="replace")

    def u32(self, va: int) -> int:
        offset = self.va_to_offset(va)
        if offset is None:
            raise ValueError(f"VA 0x{va:x} is not file-backed")
        return struct.unpack_from("<I", self.data, offset)[0]

    def u32_array(self, va: int, count: int) -> list[int]:
        offset = self.va_to_offset(va)
        if offset is None:
            raise ValueError(f"VA 0x{va:x} is not file-backed")
        return list(struct.unpack_from(f"<{count}I", self.data, offset))


def find_codegen_modules(elf: Elf32) -> list[CodeGenModule]:
    """Find Il2CppCodeGenModule structures by their moduleName pointer."""
    candidates: set[int] = set()
    dll_name = re.compile(r"^[A-Za-z0-9_.+-]+\.dll$")
    for word_offset in range(0, len(elf.data) - 4, 4):
        va = struct.unpack_from("<I", elf.data, word_offset)[0]
        if va == 0 or va >= len(elf.data):
            continue
        name = elf.cstring(va)
        if dll_name.match(name):
            candidates.add(word_offset)

    modules: list[CodeGenModule] = []
    seen: set[tuple[str, int]] = set()
    for word_offset in sorted(candidates):
        module_va = elf.offset_to_va(word_offset)
        if module_va is None:
            continue
        try:
            count = elf.u32(module_va + 4)
            pointers_va = elf.u32(module_va + 8)
        except ValueError:
            continue
        if count == 0 or count > 500_000:
            continue
        pointer_offset = elf.va_to_offset(pointers_va)
        if pointer_offset is None or pointer_offset + count * 4 > len(elf.data):
            continue
        name = elf.cstring(elf.u32(module_va))
        key = (name, pointers_va)
        if key in seen:
            continue
        seen.add(key)
        modules.append(
            CodeGenModule(
                name=name,
                method_pointer_count=count,
                method_pointers_va=pointers_va,
                method_pointers=elf.u32_array(pointers_va, count),
            )
        )
    return modules


def parse_images(metadata: Il2CppMetadata) -> list[tuple[str, int, int]]:
    """Return (image name, type start, type count) tuples."""
    table = metadata.tables["images"]
    blob = metadata._blob("images")
    images = []
    for index in range(len(blob) // 40):
        name_index, _assembly, type_start, type_count = struct.unpack_from("<4i", blob, index * 40)
        images.append((metadata.string(name_index), type_start, type_count))
    return images


def map_methods(metadata: Il2CppMetadata, elf: Elf32) -> tuple[dict[int, int], list[str]]:
    modules = {module.name: module for module in find_codegen_modules(elf)}
    images = parse_images(metadata)
    method_rvas: dict[int, int] = {}
    notes: list[str] = []
    for image_name, type_start, type_count in images:
        module = modules.get(image_name)
        if module is None:
            notes.append(f"no codegen module for image {image_name}")
            continue
        indexes: list[int] = []
        for type_index in range(type_start, type_start + type_count):
            type_def = metadata.types[type_index]
            start = type_def.method_start
            indexes.extend(range(start, start + type_def.method_count))
        if len(indexes) != module.method_pointer_count:
            notes.append(
                f"{image_name}: metadata has {len(indexes)} methods, module has "
                f"{module.method_pointer_count} pointers"
            )
            continue
        for method_index, rva in zip(indexes, module.method_pointers):
            method_rvas[method_index] = rva
    return method_rvas, notes


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("elf", type=Path)
    parser.add_argument("metadata", type=Path)
    parser.add_argument("--output", type=Path, help="write TSV mapping")
    parser.add_argument("--search", help="substring filter for qualified method names")
    parser.add_argument("--limit", type=int, default=100)
    args = parser.parse_args(argv)

    metadata = Il2CppMetadata(args.metadata)
    elf = Elf32(args.elf)
    method_rvas, notes = map_methods(metadata, elf)
    if notes:
        for note in notes:
            print(f"NOTE\t{note}", file=sys.stderr)
    print(
        f"mapped {len(method_rvas)}/{len(metadata.methods)} methods; "
        f"ELF entry RVA 0x{elf.entry:x}"
    )
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        with args.output.open("w", encoding="utf-8") as stream:
            stream.write("method_index\tqualified_name\ttoken\trva\n")
            for method in metadata.methods:
                rva = method_rvas.get(method.index)
                if rva is None:
                    continue
                stream.write(
                    f"{method.index}\t{metadata.method_qualified_name(method)}\t"
                    f"0x{method.token:08x}\t0x{rva:08x}\n"
                )
    if args.search:
        needle = args.search.casefold()
        shown = 0
        for method in metadata.methods:
            qualified = metadata.method_qualified_name(method)
            if needle in qualified.casefold():
                print(
                    f"{method.index}\t{qualified}\t0x{method.token:08x}\t"
                    f"0x{method_rvas.get(method.index, 0):08x}"
                )
                shown += 1
                if shown >= args.limit:
                    break
    return 0


if __name__ == "__main__":
    sys.exit(main())
