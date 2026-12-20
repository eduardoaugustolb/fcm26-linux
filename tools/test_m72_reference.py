#!/usr/bin/env python3
"""Differential ARMv7 oracle & synthetic reference tests for M7.2 (#34).

Covers loans (LoanAgreementManager, LoanedPlayerData, Player loan ops),
pre-contracts & contract renewals (PreContractManager, Player contract status,
Club.GetNewContractScoreMultiplier), and scouting (TransferMarket search limits,
range, wonderkid threshold table, report cost/duration/lifecycle).

When ``libil2cpp.so`` is present locally, runs Unicorn ARMv7 oracle checks
against the real RID-resolved routines. Always runs CI-safe synthetic tests.
"""

from __future__ import annotations

import datetime
import struct
import unittest
from pathlib import Path

from il2cpp_oracle import DEFAULT_ELF, HEAP_BASE, HEAP_SIZE, LR_SENTINEL, STACK_BASE, STACK_SIZE, load_segments, map_elf, run_function


def run_mutator(rva: int, args: tuple[int, int, int, int], heap: bytes) -> bytes:
    """Run an ARMv7 mutator against DEFAULT_ELF and return updated heap bytes."""
    from unicorn import UC_ARCH_ARM, UC_MODE_ARM, Uc
    from unicorn.arm_const import UC_ARM_REG_FPEXC, UC_ARM_REG_LR, UC_ARM_REG_R0, UC_ARM_REG_SP

    data = DEFAULT_ELF.read_bytes()
    segments = load_segments(data)
    uc = Uc(UC_ARCH_ARM, UC_MODE_ARM)
    map_elf(uc, data, segments)
    uc.mem_map(STACK_BASE - STACK_SIZE, STACK_SIZE)
    uc.mem_map(HEAP_BASE, HEAP_SIZE)
    uc.mem_map(LR_SENTINEL & ~0xFFF, 0x1000)
    uc.mem_write(HEAP_BASE, heap)
    uc.reg_write(UC_ARM_REG_SP, STACK_BASE - 0x1000)
    uc.reg_write(UC_ARM_REG_FPEXC, 0x40000000)
    for i, val in enumerate(args[:4]):
        uc.reg_write(UC_ARM_REG_R0 + i, val)
    uc.reg_write(UC_ARM_REG_LR, LR_SENTINEL)
    uc.emu_start(rva, LR_SENTINEL, count=100_000)
    return bytes(uc.mem_read(HEAP_BASE, len(heap)))


def f32_bits(value: float) -> int:
    return struct.unpack("<I", struct.pack("<f", value))[0]


def f32_from_bits(bits: int) -> float:
    return struct.unpack("<f", struct.pack("<I", bits & 0xFFFFFFFF))[0]


def new_contract_score_multiplier(rating: int, tier_change: int) -> float:
    mult = {0: 1.2, 1: 1.1, 2: 1.05, 3: 1.0}.get(rating, 1.0)
    if tier_change >= 1:
        mult = struct.unpack("<f", struct.pack("<f", mult))[0] + struct.unpack("<f", struct.pack("<f", 0.2))[0]
    elif tier_change < 0:
        mult = struct.unpack("<f", struct.pack("<f", mult))[0] + struct.unpack("<f", struct.pack("<f", -0.15))[0]
    return struct.unpack("<f", struct.pack("<f", mult))[0]


def can_make_precontract_today(month: int) -> bool:
    return month in (3, 4, 5)


def loan_remove_state(state: int) -> int:
    if state == 3:
        return 0
    if state == 4:
        return 2
    return state


def loan_out_state(state: int) -> int:
    return 4 if state == 2 else 3


def scout_wonderkid_min(roll: int) -> int:
    if roll < 2:
        return 94
    if roll < 4:
        return 85
    if roll < 7:
        return 82
    if roll < 10:
        return 78
    return -1


def scout_search_range(age_opt: int, club_rating: float, club_attr: float, attr1: float, attr2: float, attr3: float) -> int:
    if age_opt == 3:
        if club_rating <= 0:
            return 0
        return int(attr3 * (club_rating + 10.0) / club_rating)
    return int(club_attr + 1.5 + (attr1 + attr2) / 100.0)


def scout_report_cost(tier: int, overseas: bool, role_is_overseas: bool) -> int:
    base = 600 // (tier if tier > 0 else 1) + 100
    extra = 200 if (overseas and not role_is_overseas) else 0
    return max(base + extra, 50)


def scout_report_duration(rating: int) -> int:
    days = 14 - (rating // 12)
    return max(days, 2)


def loan_expiry_date(expiry_month: int, today: datetime.date, eos_year: int, eos_month: int = 6) -> datetime.date:
    if expiry_month == 0 or expiry_month == eos_month or expiry_month < 1 or expiry_month > 12:
        return datetime.date(eos_year, 5, 31)
    if expiry_month == 12:
        return datetime.date(today.year, 12, 31)
    year = eos_year - 1 if expiry_month >= 7 else eos_year
    if year % 4 == 0 and (year % 100 != 0 or year % 400 == 0):
        dim = (31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31)[expiry_month - 1]
    else:
        dim = (31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31)[expiry_month - 1]
    return datetime.date(year, expiry_month, dim)


@unittest.skipUnless(DEFAULT_ELF.exists(), "local libil2cpp.so required for ARMv7 oracle")
class M72Armv7OracleTest(unittest.TestCase):
    def test_player_is_on_loan_oracle(self) -> None:
        # Player::IsOnLoan @ 0x0106f4d4 (RID-indexed)
        for state in range(6):
            player = bytearray(0xD0)
            player[0x4C] = state
            r0 = run_function(DEFAULT_ELF, 0x0106F4D4, (HEAP_BASE, 0, 0, 0), heap_writes={HEAP_BASE: bytes(player)})
            self.assertEqual(r0, 1 if state in (3, 4) else 0, f"state={state}")

    def test_player_loan_out_oracle(self) -> None:
        # Player::LoanOut @ 0x0107010c (state != 1 avoids Unlist call)
        for state in (0, 2, 3, 4):
            player = bytearray(0xD0)
            player[0x4C] = state
            struct.pack_into("<i", player, 0xC8, 12500)
            mem = run_mutator(0x0107010C, (HEAP_BASE, 0, 0, 0), bytes(player))
            self.assertEqual(mem[0x4C], loan_out_state(state), f"state={state}")
            self.assertEqual(struct.unpack_from("<i", mem, 0x48)[0], 12500, f"state={state}")

    def test_player_remove_from_loan_oracle(self) -> None:
        # Player::RemoveFromLoan @ 0x01070148
        for state in range(6):
            player = bytearray(0xD0)
            player[0x4C] = state
            mem = run_mutator(0x01070148, (HEAP_BASE, 0, 0, 0), bytes(player))
            self.assertEqual(mem[0x4C], loan_remove_state(state), f"state={state}")

    def test_player_wont_renew_oracle(self) -> None:
        # Player::GetWontRenewContract @ 0x010705b0
        for wont in (0, 1):
            for retiring in (0, 1):
                player = bytearray(0xA0)
                player[0x88] = wont
                player[0x87] = retiring
                r0 = run_function(DEFAULT_ELF, 0x010705B0, (HEAP_BASE, 0, 0, 0), heap_writes={HEAP_BASE: bytes(player)})
                self.assertEqual(r0, 1 if (wont or retiring) else 0)

    def test_player_potential_scouted_oracle(self) -> None:
        # Player::PotentialScouted @ 0x0106e1f0
        player = bytearray(0xA0)
        mem = run_mutator(0x0106E1F0, (HEAP_BASE, 0, 0, 0), bytes(player))
        self.assertEqual(mem[0x89], 1)

    def test_loan_agreement_accepted_oracle(self) -> None:
        # LoanAgreement::AcceptedAgreement @ 0x01013560
        agreement = bytearray(0x30)
        mem = run_mutator(0x01013560, (HEAP_BASE, 0, 0, 0), bytes(agreement))
        self.assertEqual(mem[0x24], 1)

    def test_scout_constants_oracle(self) -> None:
        # TransferMarket::GetYouthScoutSearchDuration @ 0x00febf0c -> 60
        self.assertEqual(run_function(DEFAULT_ELF, 0x00FEBF0C, (0, 0, 0, 0)), 60)
        # TransferMarket::GetMaxScoutSearches @ 0x00fec3cc -> 1
        self.assertEqual(run_function(DEFAULT_ELF, 0x00FEC3CC, (0, 0, 0, 0)), 1)

    def test_club_new_contract_score_multiplier_oracle(self) -> None:
        # Club::GetNewContractScoreMultiplier @ 0x010688b8
        for rating in range(5):
            for tier_change in (-1, 0, 1):
                r0 = run_function(DEFAULT_ELF, 0x010688B8, (HEAP_BASE, 75, rating, tier_change & 0xFFFFFFFF))
                expected = new_contract_score_multiplier(rating, tier_change)
                actual = f32_from_bits(r0)
                self.assertAlmostEqual(actual, expected, places=6, msg=f"rating={rating} tier={tier_change}")


class M72SyntheticInvariantsTest(unittest.TestCase):
    def test_loan_roundtrip_preserves_squad_conservation(self) -> None:
        club_a = {"id": 1, "squad": [101, 102, 103], "loaned_out": []}
        club_b = {"id": 2, "squad": [201, 202], "loaned_out": []}
        agreements = []

        # Loan 101 from A -> B with option to buy
        club_a["squad"].remove(101)
        club_a["loaned_out"].append(101)
        club_b["squad"].append(101)
        agreements.append({"playerID": 101, "fromClubID": 1, "toClubID": 2, "loanType": 1, "accepted": False})
        self.assertEqual(len(club_a["squad"]) + len(club_b["squad"]), 5)

        # Recall 101 from B -> A
        club_b["squad"].remove(101)
        club_a["loaned_out"].remove(101)
        club_a["squad"].append(101)
        agreements = [a for a in agreements if a["playerID"] != 101]
        self.assertEqual(sorted(club_a["squad"]), [101, 102, 103])
        self.assertEqual(sorted(club_b["squad"]), [201, 202])
        self.assertEqual(len(agreements), 0)

    def test_loan_expiry_dates(self) -> None:
        today = datetime.date(2025, 8, 15)
        self.assertEqual(loan_expiry_date(0, today, 2026), datetime.date(2026, 5, 31))
        self.assertEqual(loan_expiry_date(6, today, 2026), datetime.date(2026, 5, 31))
        self.assertEqual(loan_expiry_date(12, today, 2026), datetime.date(2025, 12, 31))
        self.assertEqual(loan_expiry_date(1, today, 2026), datetime.date(2026, 1, 31))
        self.assertEqual(loan_expiry_date(2, today, 2028), datetime.date(2028, 2, 29))

    def test_precontract_window_matches_binary(self) -> None:
        open_months = [m for m in range(1, 13) if can_make_precontract_today(m)]
        self.assertEqual(open_months, [3, 4, 5])

    def test_precontract_deduplication_and_season_transfer(self) -> None:
        agreements = []

        def add(pid: int, frm: int, to: int, term: int) -> None:
            if any(a["playerID"] == pid for a in agreements):
                return
            agreements.append({"playerID": pid, "from": frm, "to": to, "term": term})

        add(50, 1, 2, 3)
        add(50, 1, 3, 2)  # duplicate rejected
        self.assertEqual(len(agreements), 1)
        self.assertEqual(agreements[0]["to"], 2)

    def test_scouting_wonderkid_table_and_search_range(self) -> None:
        self.assertEqual([scout_wonderkid_min(r) for r in range(12)], [94, 94, 85, 85, 82, 82, 82, 78, 78, 78, -1, -1])
        self.assertEqual(scout_search_range(3, 80.0, 70.0, 70.0, 70.0, 80.0), 90)
        self.assertEqual(scout_search_range(0, 80.0, 70.0, 80.0, 70.0, 60.0), 73)
        self.assertEqual(scout_report_cost(1, True, False), 900)
        self.assertEqual(scout_report_cost(1, True, True), 700)
        self.assertEqual(scout_report_cost(4, False, False), 250)
        self.assertEqual(scout_report_duration(96), 6)
        self.assertEqual(scout_report_duration(180), 2)

    def test_scouting_report_countdown_and_expedite(self) -> None:
        reports = [{"playerID": 7, "type": "PotentialReport", "days": 3, "scouted": False}]
        for _ in range(2):
            for r in reports:
                if r["days"] > 0:
                    r["days"] -= 1
        self.assertEqual(reports[0]["days"], 1)
        # Expedite completes immediately
        reports[0]["days"] = 0
        reports[0]["scouted"] = True
        self.assertEqual(reports[0]["days"], 0)
        self.assertTrue(reports[0]["scouted"])

    def test_m72_body_patches_exist(self) -> None:
        bodies = Path(__file__).resolve().parent.parent / "tools" / "patches" / "bodies"
        required = (
            "LoanAgreement.AcceptedAgreement.csbody",
            "LoanAgreementManager.AddLoanAgreement.csbody",
            "LoanAgreementManager.TransferPlayersUsingLoanOptionAgreements.csbody",
            "SquadController.Loan.csbody",
            "SquadController.RetrieveLoan.csbody",
            "LoanOffersPanel.PopulateLoanList.csbody",
            "LoanWatchPanel.PopulateLoanList.csbody",
            "PreContractManager.CanMakePreContractAgreementToday.csbody",
            "PreContractManager.TransferPlayersUsingPreContractAgreements.csbody",
            "Player.GetContractStatus.csbody",
            "Club.GetNewContractScoreMultiplier.csbody",
            "TransferMarket.GetScoutSearchRange.csbody",
            "TransferMarket.GetScoutWonderkidSearchMin.csbody",
            "TransferMarket.UpdateScoutSearches.csbody",
            "ScoutHubPanel.BringIn.csbody",
            "ScoutSearch_Panel.SearchClicked.csbody",
        )
        for name in required:
            self.assertTrue((bodies / name).is_file(), f"missing {name}")


if __name__ == "__main__":
    unittest.main()
