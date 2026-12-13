#!/usr/bin/env python3
"""Embed the .csd dataset files from the input APK/XAPK into the exported
project's Assets/StreamingAssets so the Linux player can load them at
runtime (the Android game ships them as APK assets and copies them to the
persistent data path; see DataManager.CopyFilesToPersistentDataPath).

Usage: copy_datasets.py <input.apk|input.xapk> <project-dir>
Prints the number of files copied (0 when the input is not a readable zip
or carries no dataset entries, e.g. synthetic test fixtures).
"""
import io
import os
import sys
import zipfile

WANTED = {
    "assets/ClubsBinary.csd",
    "assets/DataSet1/PlayerBinary.csd",
    "assets/DataSet1/StaffBinary.csd",
    "assets/DataSet2/PlayerBinary.csd",
    "assets/DataSet2/StaffBinary.csd",
}


def copy_from_zip(zf, dest):
    count = 0
    for name in zf.namelist():
        if name in WANTED:
            rel = name[len("assets/"):]
            out = os.path.join(dest, rel)
            os.makedirs(os.path.dirname(out), exist_ok=True)
            with open(out, "wb") as fh:
                fh.write(zf.read(name))
            count += 1
        elif name.endswith(".apk"):
            try:
                count += copy_from_zip(zipfile.ZipFile(io.BytesIO(zf.read(name))), dest)
            except Exception:
                pass
    return count


def main():
    if len(sys.argv) != 3:
        print("0")
        return 0
    source, project = sys.argv[1], sys.argv[2]
    dest = os.path.join(project, "Assets", "StreamingAssets")
    try:
        zf = zipfile.ZipFile(source)
    except Exception:
        print("0")
        return 0
    print(copy_from_zip(zf, dest))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
