#!/usr/bin/env python3
"""Teste E2E do WebBridge (fcm26-web) com fixture CSD propria."""

import json
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from quality_smoke import fixture


def run_cmd(data_dir: Path, cmd: str, payload: dict | None = None):
    args = [str(ROOT / "fcm26-web"), str(data_dir), "--headless-cmd", cmd, json.dumps(payload or {})]
    out = subprocess.check_output(args, text=True)
    # Pula linhas de log iniciais até o JSON.
    for line in reversed(out.strip().splitlines()):
        if line.startswith("{") or line.startswith("["):
            return json.loads(line)
    raise AssertionError(f"JSON não encontrado na saída de {cmd}: {out}")


def main():
    with TemporaryDirectory(prefix="fcm26-web-e2e-") as tmp:
        data_dir = Path(tmp)
        fixture(data_dir)

        countries = run_cmd(data_dir, "getCountries")
        assert isinstance(countries, list) and len(countries) >= 1, countries

        clubs = run_cmd(data_dir, "getClubs", {"nationId": 0, "division": 0})
        assert len(clubs) == 24, f"esperado 24 clubes, obtido {len(clubs)}"

        state = run_cmd(data_dir, "createCareer", {
            "name": "Treinador Teste",
            "nationality": "Brasil",
            "age": 38,
            "style": "Tático",
            "clubId": clubs[0]["id"],
        })
        assert state["careerStarted"] is True
        assert state["manager"]["name"] == "Treinador Teste"
        assert state["club"]["name"] == clubs[0]["name"]

        # Testa também a criação direta no dataset real, se presente.
        print("[e2e] WebBridge fixture OK:", state["manager"]["name"], "->", state["club"]["name"])

    real_data = ROOT / "extracted" / "datasets" / "assets"
    if (real_data / "ClubsBinary.csd").is_file():
        countries = run_cmd(real_data, "getCountries")
        names = {c["name"]: [l["name"] for l in c["leagues"]] for c in countries}
        assert "Brasil" in names and "Brasileirão Série A" in names["Brasil"], names
        assert "Inglaterra" in names and "Premier League" in names["Inglaterra"], names
        br_clubs = run_cmd(real_data, "getClubs", {"nationId": 3, "division": 1})
        assert any(c["name"] == "Flamengo" for c in br_clubs), br_clubs[:5]
        print("[e2e] Países e ligas reais OK:", len(countries), "países,", len(br_clubs), "clubes na Série A")


if __name__ == "__main__":
    main()
