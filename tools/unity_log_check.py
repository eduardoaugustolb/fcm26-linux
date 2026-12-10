#!/usr/bin/env python3
"""Check a Unity batchmode log against the import quality gates.

Exit code 0 means the Editor imported the project without the scene-object read
warnings, without compilation errors and without unhandled exceptions.
"""

from __future__ import annotations

import argparse
import json
import re
from pathlib import Path
import sys

PATTERNS = {
    "scene_object_reads": r"Do not use ReadObjectThreaded on scene objects",
    "compile_errors": r"error CS\d+",
    "exceptions": r"^Unhandled exception|NullReferenceException|Exception: ",
    "import_completed": r"Import took |Refresh completed|Domain Reload complete",
    "batchmode_success": r"Exiting batchmode successfully",
    "batchmode_failure": r"Aborting batchmode due to failure|Fatal Error",
}


def scan(path: Path) -> dict:
    text = path.read_text(encoding="utf-8", errors="replace")
    counts = {name: len(re.findall(pattern, text, re.M)) for name, pattern in PATTERNS.items()}
    failures = []
    if counts["scene_object_reads"]:
        failures.append("scene_object_reads")
    if counts["compile_errors"]:
        failures.append("compile_errors")
    if counts["exceptions"]:
        failures.append("exceptions")
    if counts["batchmode_failure"]:
        failures.append("batchmode_failure")
    if not counts["batchmode_success"]:
        failures.append("batchmode_success")
    return {
        "log": str(path),
        "counts": counts,
        "failures": failures,
        "passed": not failures,
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--json-out", type=Path)
    args = parser.parse_args(argv)
    if not args.log.is_file():
        print(f"log not found: {args.log}", file=sys.stderr)
        return 2
    report = scan(args.log)
    print(json.dumps(report, indent=2))
    if args.json_out:
        args.json_out.parent.mkdir(parents=True, exist_ok=True)
        args.json_out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    sys.exit(main())
