#!/usr/bin/env python3
"""Apply reconstructed method bodies from tools/patches/bodies/ to exported stubs.

AssetRipper recovers class/field/method signatures but not IL2CPP bodies.
Whole-file patches (tools/patches/*.cs) suit small classes; for large stubs
(PanelManager, DataManager) this tool replaces individual method bodies.
Fragments are named ``<Class>.<Method>.csbody`` and contain the full method
text (signature + body). The stub method it replaces must be the unique
empty-bodied overload of that name in the exported file.
"""

from __future__ import annotations

import argparse
import json
import re
from collections import defaultdict
from pathlib import Path
import sys


_TRIVIAL_BODY = re.compile(
    r"^\s*(?:[A-Za-z_][\w]*\s*=\s*(?:default(?:\([^)]*\))?|null)\s*;\s*)*"
    r"(return\s+(?:\([\w]+\)\s*)?(null|default|-?\d+(?:\.\d+)?f?|false|[\w]+(?:\.[\w]+)+|default\([^)]*\))\s*;)?\s*"
    r"(?:[A-Za-z_][\w]*\s*=\s*(?:default(?:\([^)]*\))?|null)\s*;\s*)*$"
)


def _brace_span(text: str, brace: int) -> tuple[int, str] | None:
    depth = 0
    i = brace
    while i < len(text):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return i + 1, text[brace + 1:i]
        i += 1
    return None


def find_accessor_stub(text: str, prop: str, accessor: str) -> tuple[int, int] | None:
    """Span of ``accessor`` block inside property ``prop`` stub."""
    match = re.search(r"(?m)^[ \t]*[^\n;{}]*\b" + re.escape(prop) + r"\s*\{", text)
    if not match:
        return None
    brace = text.index("{", match.start())
    span = _brace_span(text, brace)
    if span is None:
        return None
    prop_end = span[0]
    acc = re.search(r"(?m)^[ \t]*(?:(?:private|public|protected)\s+)?\b" + accessor + r"\b\s*\{", text[match.start():prop_end])
    if not acc:
        return None
    acc_brace = text.index("{", match.start() + acc.start())
    acc_span = _brace_span(text, acc_brace)
    if acc_span is None:
        return None
    # span from the accessor line start (keeps any private/public modifier)
    kw = text.rfind("\n", 0, match.start() + acc.start()) + 1
    return kw, acc_span[0]


def _param_count(params: str) -> int:
    params = params.strip()
    if not params:
        return 0
    depth = 0
    count = 1
    for ch in params:
        if ch in "(<[":
            depth += 1
        elif ch in ")>]":
            depth -= 1
        elif ch == "," and depth == 0:
            count += 1
    return count


def _param_types(params: str) -> tuple[str, ...]:
    params = params.strip()
    if not params:
        return ()
    parts: list[str] = []
    depth = 0
    current: list[str] = []
    for ch in params:
        if ch in "(<[":
            depth += 1
        elif ch in ")>]":
            depth -= 1
        if ch == "," and depth == 0:
            parts.append("".join(current))
            current = []
        else:
            current.append(ch)
    parts.append("".join(current))
    types = []
    for part in parts:
        part = part.split("=")[0].strip()
        tokens = [t for t in part.split() if t not in ("ref", "out", "in", "params", "this")]
        if len(tokens) >= 2:
            tokens = tokens[:-1]
        types.append(" ".join(tokens))
    return tuple(types)


def find_stub(
    text: str,
    method: str,
    indent: str | None = None,
    param_count: int | None = None,
    param_types: tuple[str, ...] | None = None,
) -> tuple[int, int] | None:
    """Return (start, end) span of the unique empty/trivial stub for ``method``.

    ``method`` may be ``Name`` (method), ``Prop.get``/``Prop.set`` (accessor).
    When ``indent``/``param_count``/``param_types`` are given, candidates
    must match them; this disambiguates outer-class methods from
    same-named nested-class methods (deeper indentation) and overloads
    by arity and parameter types.
    """
    if "." in method:
        prop, _, accessor = method.rpartition(".")
        if accessor in ("get", "set"):
            return find_accessor_stub(text, prop, accessor)
        method = method.rpartition(".")[2]
    matches = list(re.finditer(r"(?m)^[ \t]*(?:[^\n;{}]*\b" + re.escape(method) + r"(?:<[^>()]+>)?\s*\(([^)]*)\)\s*\{)", text))
    candidates = []
    for match in matches:
        if indent is not None:
            cand_indent = re.match(r"[ \t]*", match.group(0)).group(0)
            if cand_indent != indent:
                continue
        if param_count is not None and _param_count(match.group(1)) != param_count:
            continue
        start = match.start()
        brace = text.index("{", start)
        span = _brace_span(text, brace)
        if span is not None:
            candidates.append((start, span[0], span[1], _param_types(match.group(1))))
    empty = [c for c in candidates if _TRIVIAL_BODY.match(c[2])]
    if len(empty) == 1:
        return empty[0][0], empty[0][1]
    if len(empty) > 1 and param_types is not None:
        typed = [c for c in empty if c[3] == param_types]
        if len(typed) == 1:
            return typed[0][0], typed[0][1]
    return None


def find_class_body_span(text: str, cls: str) -> tuple[int, int] | None:
    """(brace, end_after_closing) of the first ``class <cls>`` body."""
    match = re.search(r"\bclass\s+" + re.escape(cls) + r"\b[^;{}]*\{", text)
    if not match:
        return None
    brace = text.index("{", match.start())
    span = _brace_span(text, brace)
    if span is None:
        return None
    return brace, span[0]


def _script_index(assets: Path) -> dict[str, list[Path]]:
    files = defaultdict(list)
    for path in sorted(assets.rglob("*.cs")):
        files[path.stem].append(path)
    return files


def _resolve_class_file(files: dict[str, list[Path]], cls: str) -> tuple[Path, str, int, int] | None:
    """Locate ``cls`` as (path, full_text, body_start, body_end).

    Prefers ``<Cls>.cs``; falls back to a nested class declared in
    another file (e.g. CSDUser.ClubRecord inside CSDUser.cs), in
    which case the span covers only that class body so stub search
    stays unambiguous. Returns None unless exactly one candidate.
    """
    targets = files.get(cls, [])
    if len(targets) == 1:
        text = targets[0].read_text(encoding="utf-8", errors="replace")
        return targets[0], text, 0, len(text)
    found = []
    for cand in (path for paths in files.values() for path in paths):
        ctext = cand.read_text(encoding="utf-8", errors="replace")
        if len(re.findall(r"\bclass\s+" + re.escape(cls) + r"\b", ctext)) != 1:
            continue
        span = find_class_body_span(ctext, cls)
        if span is not None:
            found.append((cand, ctext, span[0], span[1]))
    if len(found) == 1:
        return found[0]
    return None


def apply_body_patches(project: Path, bodies_dir: Path, dry_run: bool = False) -> dict:
    files = _script_index(project / "Assets")
    report = {"project": str(project), "dry_run": dry_run, "applied": [], "errors": []}
    fragments = sorted(bodies_dir.glob("*.csbody")) if bodies_dir.is_dir() else []
    for fragment in fragments:
        cls, _, method = fragment.name[: -len(".csbody")].partition(".")
        name_types = None
        if "(" in method:
            method, _, type_part = method.partition("(")
            name_types = _param_types(type_part.rstrip(")"))
        resolved = _resolve_class_file(files, cls)
        if resolved is None:
            found = len(files.get(cls, []))
            report["errors"].append(f"{fragment.name}: expected 1 target file, found {found}")
            continue
        target, full_text, body_start, body_end = resolved
        text = full_text[body_start:body_end]
        fragment_text = fragment.read_text(encoding="utf-8", errors="replace")
        first_line = next((ln for ln in fragment_text.splitlines() if ln.strip()), "")
        frag_indent = re.match(r"[ \t]*", first_line).group(0)
        paren = re.search(r"\(([^)]*)\)", first_line)
        frag_params = _param_count(paren.group(1)) if paren else None
        frag_types = _param_types(paren.group(1)) if paren else None
        if name_types is not None:
            frag_types = name_types
            frag_params = len(name_types)
        span = find_stub(text, method, indent=frag_indent, param_count=frag_params, param_types=frag_types)
        if span is None and method == ".ctor":
            # Implicit constructor: insert the fragment right after
            # the class opening brace (unless already present).
            if re.search(r"\b" + re.escape(cls) + r"\s*\(\s*\)\s*\{", text):
                report["applied"].append(f"{cls}.{method}")
                continue
            span = find_stub(text, cls, indent=frag_indent, param_count=frag_params, param_types=frag_types)
            if span is None:
                decl = re.search(r"\bclass\s+" + re.escape(cls) + r"\b[^;{}]*\{", text)
                if decl is not None:
                    if not dry_run:
                        insert_at = body_start + decl.end()
                        body = fragment.read_text(encoding="utf-8").rstrip("\n")
                        target.write_text(full_text[:insert_at] + "\n" + body + full_text[insert_at:])
                    report["applied"].append(f"{cls}.{method}")
                    continue
            else:
                body = fragment.read_text(encoding="utf-8").rstrip("\n")
                if not dry_run:
                    start, end = span
                    target.write_text(full_text[:body_start + start] + body + full_text[body_start + end:])
                report["applied"].append(f"{cls}.{method}")
                continue
        if span is None:
            report["errors"].append(f"{fragment.name}: stub not found or ambiguous in {target.name}")
            continue
        body = fragment.read_text(encoding="utf-8").rstrip("\n")
        if not dry_run:
            start, end = span
            # keep the stub's leading indentation before the signature
            line_start = text.rfind("\n", 0, start) + 1
            indent = text[line_start:start]
            target.write_text(full_text[:body_start + start] + body + full_text[body_start + end:], encoding="utf-8")
        report["applied"].append(f"{cls}.{method}")
    return report


def verify(project: Path, bodies_dir: Path) -> dict:
    files = _script_index(project / "Assets")
    missing = []
    resolved_classes = {}
    for fragment in sorted(bodies_dir.glob("*.csbody")) if bodies_dir.is_dir() else []:
        cls, _, method = fragment.name[: -len(".csbody")].partition(".")
        if cls not in resolved_classes:
            resolved_classes[cls] = _resolve_class_file(files, cls)
        resolved = resolved_classes[cls]
        body = fragment.read_text(encoding="utf-8").strip()
        if resolved is None or not body or body not in resolved[1][resolved[2]:resolved[3]]:
            missing.append(f"{cls}.{method}")
    return {"project": str(project), "missing": missing}


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project", type=Path, help="Unity project root (contains Assets/)")
    parser.add_argument("--apply", action="store_true", help="write reconstructed bodies")
    parser.add_argument("--verify", action="store_true", help="only report missing bodies")
    parser.add_argument("--bodies", type=Path, default=Path(__file__).resolve().parent / "patches" / "bodies")
    parser.add_argument("--json-out", type=Path)
    args = parser.parse_args(argv)

    root = args.project
    if not (root / "Assets").is_dir():
        root = root / "ExportedProject"
    if not (root / "Assets").is_dir():
        print(f"Unity project Assets/ not found under {args.project}", file=sys.stderr)
        return 2

    if args.verify:
        out = verify(root, args.bodies)
        code = 1 if out["missing"] else 0
    else:
        out = apply_body_patches(root, args.bodies, dry_run=not args.apply)
        code = 1 if out["errors"] else 0

    if args.json_out:
        args.json_out.parent.mkdir(parents=True, exist_ok=True)
        args.json_out.write_text(json.dumps(out, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(json.dumps(out, indent=2, sort_keys=True))
    return code


if __name__ == "__main__":
    sys.exit(main())
