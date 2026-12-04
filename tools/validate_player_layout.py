#!/usr/bin/env python3
"""Valida o layout do registro de jogador contra as tabelas do vault.

Ground truth: vault/20 - Dados/Elencos/*.md (nome, posição, overall, contrato).
Casamento por (nome, club_id) para não misturar homônimos.
"""
import json
import re
import struct
import sys
from collections import Counter, defaultdict

BASE = "extracted/datasets/assets"
VAULT = "vault/20 - Dados/Elencos"

ROW_RE = re.compile(r"^\|\s*([^|]+?)\s*\|\s*([^|]+?)\s*\|\s*([^|]+?)\s*\|\s*([^|]+?)\s*\|\s*([^|]+?)\s*\|\s*([^|]+?)\s*\|\s*([^|]+?)\s*\|\s*$")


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
        out.append({
            "name": name,
            "club": struct.unpack_from("<H", data, end + 6)[0],
            "contract": struct.unpack_from("<H", data, end + 16)[0],
            "pos": data[end + 18],
            "shirt": data[end + 70],
            "ovr": data[end + 121],
            "b122": data[end + 122],
            "end": end,
        })
    return out


def load_vault():
    entries = []
    for fname in sorted(__import__("pathlib").Path(VAULT).glob("*.md")):
        text = fname.read_text(encoding="utf-8")
        m = re.search(r"club_id:\s*(\d+)", text)
        club = int(m.group(1)) if m else None
        for line in text.splitlines():
            if not line.startswith("|"):
                continue
            cells = [c.strip() for c in line.strip().strip("|").split("|")]
            if len(cells) != 7:
                continue
            if not cells[1] or cells[1] == "Nome":
                continue
            num, name, pos, slot, ovr, pot, contract = cells
            if not num.isdigit():
                continue
            entries.append({
                "club": club,
                "name": name,
                "pos_label": pos,
                "slot": slot,
                "ovr": int(ovr),
                "pot": int(pot),
                "contract": int(contract),
            })
    return entries


def main():
    ds1 = parse(f"{BASE}/DataSet1/PlayerBinary.csd")
    ds2 = parse(f"{BASE}/DataSet2/PlayerBinary.csd")
    index = {}
    for rec in ds1:
        index.setdefault((rec["name"], rec["club"]), rec)
    for rec in ds2:
        index[(rec["name"], rec["club"])] = rec

    vault = load_vault()
    print(f"vault entries: {len(vault)}")

    conf = defaultdict(Counter)
    matched = 0
    ovr_ok = ovr_bad = 0
    contract_ok = contract_bad = 0
    shirt_hist = Counter()
    slot_conf = defaultdict(Counter)
    for entry in vault:
        rec = index.get((entry["name"], entry["club"]))
        if rec is None:
            continue
        matched += 1
        conf[entry["pos_label"]][rec["pos"]] += 1
        slot_conf[entry["slot"]][rec["pos"]] += 1
        if rec["ovr"] == entry["ovr"]:
            ovr_ok += 1
        else:
            ovr_bad += 1
        if rec["contract"] == entry["contract"]:
            contract_ok += 1
        else:
            contract_bad += 1
        shirt_hist[rec["shirt"]] += 1

    print(f"matched: {matched}")
    print(f"overall@+121 ok={ovr_ok} bad={ovr_bad}")
    print(f"contract@+16 ok={contract_ok} bad={contract_bad}")
    print("shirt@+70 hist:", sorted(shirt_hist.items())[:20])

    print("\nposition byte -> vault label:")
    for label in sorted(conf):
        total = sum(conf[label].values())
        best, n = conf[label].most_common(1)[0]
        print(f"  {label:24s} -> {best:3d} ({n}/{total})  {dict(conf[label])}")

    print("\nvault slot -> position byte:")
    for slot in sorted(slot_conf):
        print(f"  slot {slot:>3s}: {dict(slot_conf[slot])}")

    out = {
        "matched": matched,
        "overall_ok": ovr_ok,
        "overall_bad": ovr_bad,
        "contract_ok": contract_ok,
        "contract_bad": contract_bad,
        "position_map": {label: dict(c) for label, c in conf.items()},
    }
    with open("analysis/player-layout-validation.json", "w") as fh:
        json.dump(out, fh, indent=2, ensure_ascii=False)


if __name__ == "__main__":
    sys.exit(main())
