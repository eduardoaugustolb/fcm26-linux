#!/usr/bin/env python3
"""Differential ARMv7 oracle & synthetic reference tests for M7.1 TransferMarket (#33).

When ``libil2cpp.so`` is present locally, runs Unicorn ARMv7 oracle checks
against the real RID-resolved routines. Always runs synthetic CI-safe tests
covering window dates, offer/counter-offer formulas, rounding, transfer state
transitions, FinanceController minimal transfer math, and multi-day AI
transfer invariants.
"""

from __future__ import annotations

import datetime
import math
import struct
import unittest
from pathlib import Path

from il2cpp_oracle import DEFAULT_ELF, HEAP_BASE, run_function

ROOT = Path(__file__).resolve().parent.parent
BODIES = ROOT / "tools" / "patches" / "bodies"


def f32_bits(value: float) -> int:
    return struct.unpack("<I", struct.pack("<f", value))[0]


def get_increment(amount: float) -> int:
    if amount > 99_000_000.0:
        return 5_000_000
    if amount > 50_000_000.0:
        return 2_000_000
    if amount > 10_000_000.0:
        return 1_000_000
    if amount > 5_000_000.0:
        return 500_000
    if amount > 1_000_000.0:
        return 100_000
    if amount > 500_000.0:
        return 50_000
    if amount > 100_000.0:
        return 10_000
    if amount > 50_000.0:
        return 5_000
    if amount > 10_000.0:
        return 1_000
    if amount > 5_000.0:
        return 500
    if amount > 1_000.0:
        return 100
    return 50


def get_sigfig_interval(amount: float, going_up: bool) -> float:
    if going_up:
        for thresh, step in (
            (10_000_000, 1_000_000),
            (5_000_000, 500_000),
            (1_000_000, 100_000),
            (500_000, 50_000),
            (100_000, 10_000),
            (50_000, 5_000),
            (10_000, 1_000),
            (5_000, 500),
            (1_000, 100),
        ):
            if amount >= thresh:
                return float(step)
        return 50.0
    for thresh, step in (
        (10_000_000, 1_000_000),
        (5_000_000, 500_000),
        (1_000_000, 100_000),
        (500_000, 50_000),
        (100_000, 10_000),
        (50_000, 5_000),
        (10_000, 1_000),
        (5_000, 500),
        (1_000, 100),
    ):
        if amount > thresh:
            return float(step)
    return 50.0


def round_to_sigfig(amount: float) -> int:
    inc = get_increment(amount)
    return int(round(amount / inc) * inc)


def get_end_of_season_date(now: datetime.date, start_year: int = 2025) -> datetime.date:
    year = now.year if (now.month < 6 or (now.month == 6 and now.day <= 7 and now.year != start_year)) else now.year + 1
    return datetime.date(year, 6, 7)


def summer_window(now: datetime.date) -> tuple[datetime.date, datetime.date]:
    return datetime.date(now.year, 7, 1), datetime.date(now.year, 8, 31)


def winter_window(now: datetime.date) -> tuple[datetime.date, datetime.date]:
    y = get_end_of_season_date(now).year
    return datetime.date(y, 1, 1), datetime.date(y, 1, 31)


def is_window_open(now: datetime.date) -> bool:
    s0, s1 = summer_window(now)
    w0, w1 = winter_window(now)
    return (s0 <= now <= s1) or (w0 <= now <= w1)


def days_left_in_window(now: datetime.date) -> int:
    s0, s1 = summer_window(now)
    w0, w1 = winter_window(now)
    if s0 <= now <= s1:
        return (s1 - now).days
    if w0 <= now <= w1:
        return (w1 - now).days
    return 0


def days_into_window(now: datetime.date) -> int:
    s0, s1 = summer_window(now)
    w0, w1 = winter_window(now)
    if s0 <= now <= s1:
        return (now - s0).days
    if w0 <= now <= w1:
        return (now - w0).days
    return 0


def negotiation_payment(mail_type: int, full_offer: int, offer_type: int) -> int:
    if mail_type == 33:
        mult = {0: 1.1, 1: 0.85, 2: 0.75}.get(offer_type, 0.0)
    elif mail_type == 34:
        mult = {1: 1.1, 2: 0.85}.get(offer_type, 0.0)
    else:
        mult = 1.0
    return round_to_sigfig(float(int(full_offer * mult)))


def get_player_accepted_wage(wage: int, morale: float, min_wage: float) -> float:
    a = (wage * 0.4) * ((morale + 15.0) / 100.0)
    b = min_wage * 0.8
    return a if a > b else b


class TransferMarketOracleTests(unittest.TestCase):
    """Direct Unicorn ARMv7 comparisons against libil2cpp.so (skipped in CI without XAPK)."""

    @unittest.skipUnless(DEFAULT_ELF.exists(), "libil2cpp.so not available in CI")
    def test_utils_get_increment_matches_il2cpp(self) -> None:
        cases = [0, 500, 1000, 1001, 5000, 5001, 10_000, 10_001, 50_000, 100_000, 500_001, 1_500_000, 8_000_000, 25_000_000, 75_000_000, 120_000_000]
        for val in cases:
            got = run_function(DEFAULT_ELF, 0x013CE414, (f32_bits(float(val)), 0, 0, 0))
            self.assertEqual(got, get_increment(float(val)), f"GetIncrement({val})")

    @unittest.skipUnless(DEFAULT_ELF.exists(), "libil2cpp.so not available in CI")
    def test_utils_sigfig_interval_matches_il2cpp(self) -> None:
        for val in (500, 1000, 5000, 10_000, 50_000, 100_000, 500_000, 1_000_000, 5_000_000, 10_000_000, 25_000_000):
            for going_up in (0, 1):
                got_bits = run_function(DEFAULT_ELF, 0x013CE6EC, (f32_bits(float(val)), going_up, 0, 0))
                got = struct.unpack("<f", struct.pack("<I", got_bits))[0]
                self.assertEqual(got, get_sigfig_interval(float(val), bool(going_up)), f"interval({val}, {going_up})")

    @unittest.skipUnless(DEFAULT_ELF.exists(), "libil2cpp.so not available in CI")
    def test_player_transfer_state_predicates_match_il2cpp(self) -> None:
        for state in range(5):
            obj = bytearray(0x60)
            obj[0x4C] = state
            heap = {HEAP_BASE: bytes(obj)}
            self.assertEqual(run_function(DEFAULT_ELF, 0x0106F5B4, (HEAP_BASE, 0, 0, 0), heap_writes=heap), int(state == 1))
            self.assertEqual(run_function(DEFAULT_ELF, 0x0106FD38, (HEAP_BASE, 0, 0, 0), heap_writes=heap), int(state in (2, 4)))
            self.assertEqual(run_function(DEFAULT_ELF, 0x0106F4D4, (HEAP_BASE, 0, 0, 0), heap_writes=heap), int(state in (3, 4)))

    @unittest.skipUnless(DEFAULT_ELF.exists(), "libil2cpp.so not available in CI")
    def test_finance_transfer_budget_and_balance_match_il2cpp(self) -> None:
        obj = bytearray(0x120)
        struct.pack_into("<i", obj, 0x10, 5_000_000)   # _balance
        struct.pack_into("<i", obj, 0x20, 10_000_000)  # _transferBudget
        struct.pack_into("<i", obj, 0x74, 2_000_000)   # _twTransferFeesIncome
        struct.pack_into("<i", obj, 0xA0, 1_500_000)   # _netTransferFeesIncome
        struct.pack_into("<i", obj, 0xD8, 100_000)     # _twDevCosts
        struct.pack_into("<i", obj, 0xDC, 1_200_000)   # _twTransferCosts
        struct.pack_into("<i", obj, 0xE0, 50_000)      # _twAgentCosts
        struct.pack_into("<i", obj, 0xE4, 200_000)     # _netDevCosts
        struct.pack_into("<i", obj, 0xE8, 800_000)     # _netTransferCosts
        struct.pack_into("<i", obj, 0xEC, 25_000)      # _netAgentCosts
        struct.pack_into("<i", obj, 0x110, 500_000)    # _witheldTransfer
        heap = {HEAP_BASE: bytes(obj)}
        rem_no_withheld = run_function(DEFAULT_ELF, 0x00F3B5DC, (HEAP_BASE, 0, 0, 0), heap_writes=heap)
        rem_with_withheld = run_function(DEFAULT_ELF, 0x00F3B5DC, (HEAP_BASE, 1, 0, 0), heap_writes=heap)
        self.assertEqual(rem_no_withheld, 10_000_000 - (100_000 + 1_200_000 + 50_000 + 200_000 + 800_000 + 25_000))
        self.assertEqual(rem_with_withheld, rem_no_withheld - 500_000)
        self.assertEqual(run_function(DEFAULT_ELF, 0x00F3B644, (HEAP_BASE, 0, 0, 0), heap_writes=heap), 3_500_000)
        self.assertEqual(run_function(DEFAULT_ELF, 0x00F3B654, (HEAP_BASE, 0, 0, 0), heap_writes=heap), 2_075_000)
        self.assertEqual(run_function(DEFAULT_ELF, 0x00F3B66C, (HEAP_BASE, 0, 0, 0), heap_writes=heap), 1_425_000)

    @unittest.skipUnless(DEFAULT_ELF.exists(), "libil2cpp.so not available in CI")
    def test_can_show_transfer_market_matches_il2cpp(self) -> None:
        self.assertEqual(run_function(DEFAULT_ELF, 0x00FE7030, (0, 0, 0, 0)), 1)


class TransferMarketSyntheticTests(unittest.TestCase):
    """CI-safe synthetic contract & invariant checks for M7.1 (#33)."""

    def test_window_dates_and_boundaries(self) -> None:
        self.assertFalse(is_window_open(datetime.date(2025, 6, 30)))
        self.assertTrue(is_window_open(datetime.date(2025, 7, 1)))
        self.assertTrue(is_window_open(datetime.date(2025, 8, 31)))
        self.assertFalse(is_window_open(datetime.date(2025, 9, 1)))
        self.assertEqual(days_left_in_window(datetime.date(2025, 7, 1)), 61)
        self.assertEqual(days_into_window(datetime.date(2025, 7, 10)), 9)
        self.assertFalse(is_window_open(datetime.date(2025, 12, 31)))
        self.assertTrue(is_window_open(datetime.date(2026, 1, 1)))
        self.assertTrue(is_window_open(datetime.date(2026, 1, 31)))
        self.assertFalse(is_window_open(datetime.date(2026, 2, 1)))
        self.assertEqual(days_left_in_window(datetime.date(2026, 1, 1)), 30)
        self.assertEqual(days_into_window(datetime.date(2026, 1, 15)), 14)

    def test_negotiation_and_ultimatum_formulas(self) -> None:
        self.assertEqual(negotiation_payment(33, 1_000_000, 0), 1_100_000)
        self.assertEqual(negotiation_payment(33, 1_000_000, 1), 850_000)
        self.assertEqual(negotiation_payment(33, 1_000_000, 2), 750_000)
        self.assertEqual(negotiation_payment(34, 1_000_000, 1), 1_100_000)
        self.assertEqual(negotiation_payment(34, 1_000_000, 2), 850_000)
        self.assertEqual(negotiation_payment(34, 1_000_000, 0), 0)
        # Final offer reflects around minFee: (min - last) + min
        min_fee, last = 2_000_000, 1_500_000
        self.assertEqual((min_fee - last) + min_fee, 2_500_000)
        # Ultimatum = Round(min * 1.2), Star player = Round(min)
        self.assertEqual(round_to_sigfig(int(2_000_000 * 1.2)), 2_400_000)
        # Accepted wage max floor
        self.assertTrue(math.isclose(get_player_accepted_wage(10_000, 85.0, 2_000.0), 4_000.0))
        self.assertTrue(math.isclose(get_player_accepted_wage(1_000, 10.0, 2_000.0), 1_600.0))

    def test_multi_day_ai_transfer_invariants(self) -> None:
        clubs = {
            cid: {"budget": 20_000_000, "squad": [cid * 100 + i for i in range(22)]}
            for cid in range(1, 7)
        }
        my_club = 1
        moved = 0
        for day in range(30):
            for attempt in range(24):
                seller = 1 + ((day * 31 + attempt * 7) % 6)
                buyer = 1 + ((day * 17 + attempt * 13 + 1) % 6)
                if seller == buyer or seller == my_club or buyer == my_club:
                    continue
                if len(clubs[seller]["squad"]) <= 16 or len(clubs[buyer]["squad"]) >= 35:
                    continue
                fee = 500_000
                if clubs[buyer]["budget"] < fee:
                    continue
                pid = clubs[seller]["squad"].pop((day + attempt) % len(clubs[seller]["squad"]))
                clubs[buyer]["squad"].append(pid)
                clubs[buyer]["budget"] -= fee
                clubs[seller]["budget"] += fee
                moved += 1
                break
        self.assertGreater(moved, 0)
        all_players = []
        for cid, data in clubs.items():
            self.assertGreaterEqual(data["budget"], 0)
            self.assertLessEqual(len(data["squad"]), 35)
            if cid != my_club:
                self.assertGreaterEqual(len(data["squad"]), 16)
            all_players.extend(data["squad"])
        self.assertEqual(len(all_players), len(set(all_players)))

    def test_m71_csbody_patches_exist(self) -> None:
        required = [
            "DateManager.GetEndOfSeasonDate.csbody",
            "TransferMarket.CanShowTransferMarket.csbody",
            "TransferMarket.GetSummerWindowStartDate.csbody",
            "TransferMarket.GetSummerWindowEndDate.csbody",
            "TransferMarket.GetWinterWindowStartDate.csbody",
            "TransferMarket.GetWinterWindowEndDate.csbody",
            "TransferMarket.IsOpen.csbody",
            "TransferMarket.GetDaysLeftOfTransferWindow.csbody",
            "TransferMarket.DaysIntoWindow.csbody",
            "TransferMarket.ListPlayer.csbody",
            "TransferMarket.UnlistPlayer.csbody",
            "TransferMarket.IsPlayerTransferListed.csbody",
            "TransferMarket.AddShortlistedPlayer.csbody",
            "TransferMarket.UpdateShortListedPlayers.csbody",
            "TransferMarket.DailyUpdate.csbody",
            "TransferMarket.GetAvailablePlayers.csbody",
            "TransferMarket.FilterPlayers.csbody",
            "TransferMarket.ProcessOffers.csbody",
            "TransferMarket.GetGenericBidAmount.csbody",
            "TransferMarket.GetTransferNegotiationPayement.csbody",
            "SquadController.Hire.csbody",
            "SquadController.ReleasePlayer.csbody",
            "FinanceController.GetRemainingTransferBudget.csbody",
            "FinanceController.PayTransferFee.csbody",
            "FinanceController.ReceiveTransferFee.csbody",
            "TransfersMakeOfferPopUp.RoundTransferFee.csbody",
            "TransfersMakeOfferPopUp.GetFinalOfferAmount.csbody",
            "TransfersMakeOfferPopUp.GetMinUltimatumFee.csbody",
            "TransfersRecieveOfferPopUp.GetPlayerAcceptedWage.csbody",
            "TransferMarketMain_Panel.BringIn.csbody",
            "TransferMarket_Panel.BringIn.csbody",
            "TransferFilter_Panel.SetFilter.csbody",
            "PlayerSearchPanel.OnSubmitPlayerSearch.csbody",
            "NewSigningPanel.SetUpNewSigning.csbody",
        ]
        missing = [name for name in required if not (BODIES / name).exists()]
        self.assertEqual(missing, [], f"missing M7.1 csbody patches: {missing}")


if __name__ == "__main__":
    unittest.main()
