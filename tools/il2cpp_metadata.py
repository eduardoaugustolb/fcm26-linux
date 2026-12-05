#!/usr/bin/env python3
"""Parser for Unity IL2CPP global-metadata.dat versions 29-31.

The parser is intentionally dependency-free and exposes both a reusable API and
a small command-line interface for inspecting types, methods, fields,
parameters and string literals.
"""

from __future__ import annotations

import argparse
import json
import struct
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import Iterator

MAGIC = 0xFAB11BAF

# Header entries are (offset, size) pairs. The order is the v29-v31 layout;
# metadata usage lists were removed in v29.
HEADER_FIELDS = [
    "string_literals",
    "string_literal_data",
    "strings",
    "events",
    "properties",
    "methods",
    "parameter_default_values",
    "field_default_values",
    "field_and_parameter_default_value_data",
    "field_marshaled_sizes",
    "parameters",
    "fields",
    "generic_parameters",
    "generic_parameter_constraints",
    "generic_containers",
    "nested_types",
    "interfaces",
    "vtable_methods",
    "interface_offsets",
    "type_definitions",
    "images",
    "assemblies",
    "field_refs",
    "referenced_assemblies",
    "attribute_data",
    "attribute_data_range",
    "unresolved_virtual_call_parameter_types",
    "unresolved_virtual_call_parameter_ranges",
    "windows_runtime_type_names",
    "windows_runtime_strings",
    "exported_type_definitions",
]


class MetadataError(RuntimeError):
    pass


@dataclass(frozen=True)
class Table:
    offset: int
    size: int

    @property
    def count(self) -> int:
        return self.size


@dataclass(frozen=True)
class StringLiteral:
    data_offset: int
    length: int
    value: str


@dataclass(frozen=True)
class TypeDefinition:
    index: int
    name: str
    namespace: str
    byval_type_index: int
    declaring_type_index: int
    parent_index: int
    flags: int
    field_start: int
    method_start: int
    event_start: int
    property_start: int
    nested_types_start: int
    interfaces_start: int
    vtable_start: int
    field_count: int
    method_count: int
    property_count: int
    token: int


@dataclass(frozen=True)
class MethodDefinition:
    index: int
    name: str
    declaring_type_index: int
    parameter_start: int
    return_type: int
    return_parameter_token: int
    generic_container_index: int
    token: int
    flags: int
    iflags: int
    slot: int
    parameter_count: int


@dataclass(frozen=True)
class FieldDefinition:
    index: int
    name: str
    type_index: int
    token: int


@dataclass(frozen=True)
class ParameterDefinition:
    index: int
    name: str
    token: int
    type_index: int


class Il2CppMetadata:
    """Parsed Unity IL2CPP metadata."""

    def __init__(self, path: str | Path):
        self.path = Path(path)
        self.data = self.path.read_bytes()
        if len(self.data) < 8:
            raise MetadataError("file is too small to be IL2CPP metadata")
        magic, version = struct.unpack_from("<II", self.data, 0)
        if magic != MAGIC:
            raise MetadataError(f"bad magic 0x{magic:08x}, expected 0x{MAGIC:08x}")
        if not 29 <= version <= 31:
            raise MetadataError(f"unsupported metadata version {version}; expected 29-31")
        self.version = version
        self.tables: dict[str, Table] = {}
        for index, name in enumerate(HEADER_FIELDS):
            offset, size = struct.unpack_from("<II", self.data, 8 + index * 8)
            if offset + size > len(self.data):
                raise MetadataError(
                    f"table {name} exceeds file: offset=0x{offset:x}, size=0x{size:x}"
                )
            self.tables[name] = Table(offset, size)

        self._strings_blob = self._blob("strings")
        self._string_literal_data = self._blob("string_literal_data")
        self.types = list(self._read_types())
        self.methods = list(self._read_methods())
        self.fields = list(self._read_fields())
        self.parameters = list(self._read_parameters())
        self.string_literals = list(self._read_string_literals())

    def _blob(self, name: str) -> bytes:
        table = self.tables[name]
        return self.data[table.offset : table.offset + table.size]

    def string(self, index: int) -> str:
        """Return a NUL-terminated UTF-8 metadata string by blob offset."""
        if index < 0 or index >= len(self._strings_blob):
            return f"<invalid-string-offset:0x{index:x}>"
        end = self._strings_blob.find(b"\0", index)
        if end < 0:
            end = len(self._strings_blob)
        return self._strings_blob[index:end].decode("utf-8", errors="replace")

    def _read_types(self) -> Iterator[TypeDefinition]:
        # v29-v31 Il2CppTypeDefinition is 88 bytes.
        blob = self._blob("type_definitions")
        if len(blob) % 88:
            raise MetadataError(
                f"type definition table size 0x{len(blob):x} is not divisible by 88"
            )
        for index in range(len(blob) // 88):
            values = struct.unpack_from("<8i", blob, index * 88)
            name_index, namespace_index = values[0], values[1]
            byval = values[2]
            declaring = values[4]
            parent = values[5]
            flags = struct.unpack_from("<I", blob, index * 88 + 28)[0]
            # v31 stores eight int32 table starts at 32..64, then the short
            # counters at 64..80, a uint32 bitfield at 80 and token at 84.
            starts = struct.unpack_from("<8i", blob, index * 88 + 32)
            counters = struct.unpack_from("<8H", blob, index * 88 + 64)
            token = struct.unpack_from("<I", blob, index * 88 + 84)[0]
            yield TypeDefinition(
                index=index,
                name=self.string(name_index),
                namespace=self.string(namespace_index),
                byval_type_index=byval,
                declaring_type_index=declaring,
                parent_index=parent,
                flags=flags,
                field_start=starts[0],
                method_start=starts[1],
                event_start=starts[2],
                property_start=starts[3],
                nested_types_start=starts[4],
                interfaces_start=starts[5],
                vtable_start=starts[6],
                field_count=counters[2],
                method_count=counters[0],
                property_count=counters[1],
                token=token,
            )

    def _read_methods(self) -> Iterator[MethodDefinition]:
        # v29-v31 Il2CppMethodDefinition is 24 bytes.
        blob = self._blob("methods")
        if len(blob) % 24:
            raise MetadataError(
                f"method definition table size 0x{len(blob):x} is not divisible by 24"
            )
        for index in range(len(blob) // 36):
            off = index * 36
            name_index = struct.unpack_from("<i", blob, off)[0]
            declaring_type, return_type, return_parameter_token, parameter_start, generic_container = struct.unpack_from(
                "<5i", blob, off + 4
            )
            token, flags, iflags, slot, parameter_count = struct.unpack_from(
                "<IHHHH", blob, off + 24
            )
            yield MethodDefinition(
                index=index,
                name=self.string(name_index),
                declaring_type_index=declaring_type,
                parameter_start=parameter_start,
                return_type=return_type,
                return_parameter_token=return_parameter_token,
                generic_container_index=generic_container,
                token=token,
                flags=flags,
                iflags=iflags,
                slot=slot,
                parameter_count=parameter_count,
            )

    def _read_fields(self) -> Iterator[FieldDefinition]:
        blob = self._blob("fields")
        if len(blob) % 12:
            raise MetadataError(f"field definition table size 0x{len(blob):x} is not divisible by 12")
        for index in range(len(blob) // 12):
            name_index, type_index, token = struct.unpack_from("<3i", blob, index * 12)
            yield FieldDefinition(index, self.string(name_index), type_index, token)

    def _read_parameters(self) -> Iterator[ParameterDefinition]:
        blob = self._blob("parameters")
        if len(blob) % 12:
            raise MetadataError(
                f"parameter definition table size 0x{len(blob):x} is not divisible by 12"
            )
        for index in range(len(blob) // 12):
            name_index, token, type_index = struct.unpack_from("<3i", blob, index * 12)
            yield ParameterDefinition(index, self.string(name_index), token, type_index)

    def _read_string_literals(self) -> Iterator[StringLiteral]:
        entries = self._blob("string_literals")
        if len(entries) % 8:
            raise MetadataError(f"string literal table size 0x{len(entries):x} is not divisible by 8")
        for index in range(len(entries) // 8):
            length, data_offset = struct.unpack_from("<iI", entries, index * 8)
            raw = self._string_literal_data[data_offset : data_offset + length]
            yield StringLiteral(data_offset, length, raw.decode("utf-8", errors="replace"))

    def type_name(self, type_index: int) -> str:
        if 0 <= type_index < len(self.types):
            item = self.types[type_index]
            return f"{item.namespace}.{item.name}" if item.namespace else item.name
        return f"<type:{type_index}>"

    def method_qualified_name(self, method: MethodDefinition) -> str:
        return f"{self.type_name(method.declaring_type_index)}::{method.name}"

    def parameter_names(self, method: MethodDefinition) -> list[str]:
        start = method.parameter_start
        return [self.parameters[i].name for i in range(start, start + method.parameter_count)]

    def summary(self) -> dict[str, object]:
        return {
            "path": str(self.path),
            "version": self.version,
            "types": len(self.types),
            "methods": len(self.methods),
            "fields": len(self.fields),
            "parameters": len(self.parameters),
            "string_literals": len(self.string_literals),
            "string_literal_bytes": len(self._string_literal_data),
            "strings_blob_bytes": len(self._strings_blob),
        }


def _write_dump(metadata: Il2CppMetadata, output: Path) -> None:
    output.mkdir(parents=True, exist_ok=True)
    with (output / "types.txt").open("w", encoding="utf-8") as stream:
        for item in metadata.types:
            full_name = f"{item.namespace}.{item.name}" if item.namespace else item.name
            stream.write(
                f"{item.index}\t{full_name}\tflags=0x{item.flags:04x}\t"
                f"methods={item.method_count}\tfields={item.field_count}\ttoken=0x{item.token:08x}\n"
            )
    with (output / "methods.txt").open("w", encoding="utf-8") as stream:
        for item in metadata.methods:
            params = ", ".join(metadata.parameter_names(item))
            stream.write(
                f"{item.index}\t{metadata.method_qualified_name(item)}\t"
                f"params=({params})\ttoken=0x{item.token:08x}\tflags=0x{item.flags:04x}\t"
                f"declaring_type={item.declaring_type_index}\n"
            )
    with (output / "strings.txt").open("w", encoding="utf-8") as stream:
        for item in metadata.string_literals:
            escaped = item.value.replace("\\", "\\\\").replace("\n", "\\n").replace("\r", "\\r")
            escaped = escaped.replace("\t", "\\t").replace("\x00", "\\0")
            stream.write(f"{item.data_offset}\t{item.length}\t{escaped}\n")
    with (output / "fields.txt").open("w", encoding="utf-8") as stream:
        for item in metadata.fields:
            stream.write(
                f"{item.index}\t{item.name}\ttype={item.type_index}\ttoken=0x{item.token:08x}\n"
            )
    with (output / "parameters.txt").open("w", encoding="utf-8") as stream:
        for item in metadata.parameters:
            stream.write(
                f"{item.index}\t{item.name}\ttype={item.type_index}\ttoken=0x{item.token:08x}\n"
            )


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("metadata", type=Path, help="path to global-metadata.dat")
    parser.add_argument("--summary", action="store_true", help="print table counts as JSON")
    parser.add_argument("--dump-dir", type=Path, help="write types/methods/strings/fields/parameters dumps")
    parser.add_argument("--search", help="case-insensitive substring search in type/method/literal names")
    parser.add_argument("--limit", type=int, default=100, help="maximum search results")
    args = parser.parse_args(argv)

    metadata = Il2CppMetadata(args.metadata)
    if args.summary or not args.dump_dir and not args.search:
        print(json.dumps(metadata.summary(), ensure_ascii=False, indent=2))
    if args.dump_dir:
        _write_dump(metadata, args.dump_dir)
    if args.search:
        needle = args.search.casefold()
        shown = 0
        for item in metadata.types:
            full_name = f"{item.namespace}.{item.name}" if item.namespace else item.name
            if needle in full_name.casefold():
                print(f"TYPE\t{item.index}\t{full_name}")
                shown += 1
                if shown >= args.limit:
                    return 0
        for item in metadata.methods:
            qualified = metadata.method_qualified_name(item)
            if needle in qualified.casefold():
                print(f"METHOD\t{item.index}\t{qualified}\t0x{item.token:08x}")
                shown += 1
                if shown >= args.limit:
                    return 0
        for item in metadata.string_literals:
            if needle in item.value.casefold():
                print(f"LITERAL\t{item.data_offset}\t{item.value!r}")
                shown += 1
                if shown >= args.limit:
                    return 0
    return 0


if __name__ == "__main__":
    sys.exit(main())
