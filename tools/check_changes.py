#!/usr/bin/env python3
"""Validate the staged changes or each commit in a CI revision range."""

import argparse
import fnmatch
import subprocess
import sys

FORBIDDEN = (
    "*.apk", "*.xapk", "extracted/*", "assets/extracted/*", "assets/bin/*",
    "unity-project/*", "unity-build/*", ".tools/*", "*.unity", "*.prefab", "*.asset",
    "analysis/ui/*", "*.bmp", "*.o", "*.so", "*.pyc", "fcm26", "fcm26-sdl",
    "fcm26-save.txt", "vault/*", "last_chat.md", "evidence-bundle*.json",
    ".quality/*", "build/*", "dist/*", "gen/*", "tools/patches/*", "*.csbody",
    "fcm26-smoke", "lifted_*.c", "lifted.h", "*.a", "*.so.*", "*.dll", "*.whl",
    "*.bin", "*.aab", "*.apks", "*.dex", "*.csd", "*.obb", "*.dat",
)


def git(*args):
    return subprocess.check_output(["git", *args])


def check(args, exception=False, limits=True):
    subprocess.run(["git", "diff", "--check", *args], check=True)
    entries = git("diff", "--numstat", "--no-renames", "-z", *args).split(b"\0")
    files = lines = 0
    errors = []
    paths = git("diff", "--name-only", "--diff-filter=ACMRT", "--no-renames", "-z", *args)
    for filename in paths.decode(errors="surrogateescape").split("\0"):
        path = filename.casefold()
        if any(fnmatch.fnmatchcase(path if "/" in pattern else path.rsplit("/", 1)[-1], pattern)
               for pattern in FORBIDDEN):
            errors.append(f"Artefato local versionado: {filename}")
    for entry in filter(None, entries):
        added, removed, _ = entry.split(b"\t", 2)
        files += 1
        lines += sum(int(value) for value in (added, removed) if value != b"-")
    if limits and (lines > 400 or files > 10) and not exception:
        errors.append(f"Divida em commits seriais: {files}/10 arquivos, {lines}/400 linhas.")
    for error in errors:
        print(error, file=sys.stderr)
    return not errors


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--range", metavar="BASE..HEAD")
    parser.add_argument("--message", type=argparse.FileType("r"))
    parser.add_argument("--no-size", action="store_true")
    options = parser.parse_args()

    def justified(message):
        return any(line.startswith("Quality-Exception: ") and
                   line.removeprefix("Quality-Exception: ").strip() for line in message.splitlines())

    if options.range:
        commits = git("rev-list", "--reverse", "--no-merges", options.range).decode().split()
        if not commits:
            parser.error("intervalo sem commits")
        passed = True
        for commit in commits:
            print(f"Verificando {commit}", flush=True)
            message = git("show", "-s", "--format=%B", commit).decode()
            passed &= check((f"{commit}^", commit), justified(message))
        return not passed
    return not check(("--cached",), options.message and justified(options.message.read()),
                     limits=not options.no_size)


if __name__ == "__main__":
    sys.exit(main())
