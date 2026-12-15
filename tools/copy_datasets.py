#!/usr/bin/env python3
"""Copy the five required career datasets from an APK or XAPK into StreamingAssets."""

import shutil
import sys
import tempfile
import zipfile
from pathlib import Path

WANTED = {
    "assets/ClubsBinary.csd",
    "assets/DataSet1/PlayerBinary.csd",
    "assets/DataSet1/StaffBinary.csd",
    "assets/DataSet2/PlayerBinary.csd",
    "assets/DataSet2/StaffBinary.csd",
}


def read_datasets(archive, datasets, nested=False):
    for entry in archive.infolist():
        name = entry.filename
        if name in WANTED:
            data = archive.read(entry)
            if not data or (name in datasets and datasets[name] != data):
                raise ValueError(f"dataset vazio ou conflitante: {name}")
            datasets[name] = data
        elif nested and name.lower().endswith(".apk"):
            with archive.open(entry) as source, tempfile.TemporaryFile() as package:
                shutil.copyfileobj(source, package)
                with zipfile.ZipFile(package) as apk:
                    read_datasets(apk, datasets)


def main(source, project):
    datasets = {}
    try:
        with zipfile.ZipFile(source) as archive:
            read_datasets(archive, datasets, nested=source.suffix.lower() == ".xapk")
        missing = WANTED - datasets.keys()
        if missing:
            raise ValueError("datasets ausentes: " + ", ".join(sorted(missing)))
        for name, data in datasets.items():
            target = project / "Assets" / "StreamingAssets" / name.removeprefix("assets/")
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
    except (OSError, ValueError, zipfile.BadZipFile, RuntimeError) as error:
        print(f"{source}: {error}", file=sys.stderr)
        return 1
    print(len(datasets))
    return 0


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("Uso: copy_datasets.py <input.apk|input.xapk> <project-dir>")
    sys.exit(main(*map(Path, sys.argv[1:])))
