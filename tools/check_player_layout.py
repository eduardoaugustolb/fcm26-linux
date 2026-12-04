#!/usr/bin/env python3
"""Confere o layout do registro de jogador do PlayerBinary.csd.

Offsets medidos a partir do fim do nome (end = offset + len):
  +6   clubId (u16 LE, 5000 = sem clube)
  +16  ano de contrato (u16 LE)
  +18  posição (1 byte)
  +70  número da camisa (1 byte)
  +121 overall (1 byte)
  +122 potencial (1 byte)
"""
import sys
import struct
from collections import Counter

BASE = "extracted/datasets/assets"


def decode_name(data, start, length):
    end = start + length
    if length < 2 or length > 60 or end > len(data):
        return None
    raw = data[start:end]
    try:
        text = raw.decode("utf-8")
    except UnicodeDecodeError:
        return None
    for ch in text:
        code = ord(ch)
        if code < 0x20 or code == 0x7F:
            return None
        if not (ch.isalpha() or ch in " .-_'"):
            return None
    return text


def parse(path):
    data = open(path, "rb").read()
    out = []
    n = len(data)
    for o in range(2, n - 1):
        length = struct.unpack_from("<H", data, o - 2)[0]
        name = decode_name(data, o, length)
        if not name or "." not in name[:3]:
            continue
        end = o + length
        if end + 123 > n:
            continue
        club = struct.unpack_from("<H", data, end + 6)[0]
        contract = struct.unpack_from("<H", data, end + 16)[0]
        rec = {
            "name": name,
            "club": club,
            "contract": contract,
            "pos": data[end + 18],
            "shirt": data[end + 70],
            "ovr": data[end + 121],
            "pot": data[end + 122],
            "end": end,
        }
        out.append(rec)
    return out


def main():
    ds1 = parse(f"{BASE}/DataSet1/PlayerBinary.csd")
    ds2 = parse(f"{BASE}/DataSet2/PlayerBinary.csd")
    print("DS1", len(ds1), "DS2", len(ds2))
    for label, recs in (("DS1", ds1), ("DS2", ds2)):
        print(f"--- {label}")
        print("pos:", sorted(Counter(r["pos"] for r in recs).items()))
        print("ovr range:", min(r["ovr"] for r in recs), max(r["ovr"] for r in recs))
        print("shirt range:", min(r["shirt"] for r in recs), max(r["shirt"] for r in recs))
        bad = sum(1 for r in recs if r["pot"] < r["ovr"])
        print("pot<ovr:", bad, "de", len(recs))
        for r in recs[:3]:
            print("  ", r)
    # occurrences of some known players
    for target in ("C.Lema", "E.Cavani", "S.Romero", "L.Messi"):
        print("==", target)
        for label, recs in (("DS1", ds1), ("DS2", ds2)):
            for r in recs:
                if r["name"] == target:
                    print(f"  {label} club={r['club']} contract={r['contract']} pos={r['pos']} "
                          f"shirt={r['shirt']} ovr={r['ovr']} pot={r['pot']}")


if __name__ == "__main__":
    sys.exit(main())
