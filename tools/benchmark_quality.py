#!/usr/bin/env python3
"""Compare two release CLI binaries with the same synthetic workloads."""

import argparse
import json
from pathlib import Path
import os
from statistics import median
import subprocess
from tempfile import TemporaryDirectory
from time import perf_counter

from quality_smoke import fixture


def sample(binary, directory, commands):
    start = perf_counter()
    process = subprocess.run([str(binary), str(directory)], cwd=directory, input=commands,
                             text=True, capture_output=True, check=True, timeout=15,
                             env=dict(os.environ, LC_ALL="C.UTF-8", TZ="UTC"))
    elapsed = perf_counter() - start
    if "Carreira iniciada:" not in process.stdout or process.stdout.count("\n===") < commands.count("j"):
        raise RuntimeError(f"Carga de benchmark incompleta: {binary}")
    return elapsed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("base", type=lambda value: Path(value).resolve(strict=True))
    parser.add_argument("candidate", type=lambda value: Path(value).resolve(strict=True))
    parser.add_argument("--enforce", action="store_true", help="Falhar em regressões fora do ruído")
    args = parser.parse_args()
    failed = False
    with TemporaryDirectory(prefix="fcm26-bench-") as directory:
        directory = Path(directory)
        fixture(directory)
        for name, commands in (("career-start", "0\nq\n"), ("career-and-round", "0\nj\nq\n")):
            base, candidate = [], []
            sample(args.base, directory, commands)
            sample(args.candidate, directory, commands)
            for _ in range(5):
                base.append(sample(args.base, directory, commands))
                candidate.append(sample(args.candidate, directory, commands))
            delta = median(candidate) - median(base)
            variation = max(max(base) - min(base), max(candidate) - min(candidate))
            regression = delta > median(base) * 0.1 and delta > variation
            failed |= regression
            print(json.dumps({"workload": name, "base": str(args.base),
                              "candidate": str(args.candidate), "base_seconds": base,
                              "candidate_seconds": candidate, "regression": regression}))
    return failed and args.enforce


if __name__ == "__main__":
    raise SystemExit(main())
