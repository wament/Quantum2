#!/usr/bin/env python3
"""Evidence CAPTURE for the #6 shelving decision — this is NOT a check and asserts nothing.

Read it as the opposite of a test. The retired/README's rule 2 is "assert, don't just capture: a
script that ends in `return 0` after taking screenshots is not a test" — so this is labelled for
what it is. It exists because a decision to shelve a shipped feature was made from a screen, and the
ledger that records the decision should carry that screen and a way to re-derive it.

The user's report: "there are no axis labels or anything to indicate what the graph represents", and
the bottom chart "relies on a live shoe in play that must be abandoned to go into the stats dashboard
view". This photographs the Progress tab with REAL career data in it, so the claim "the charts are
labelled" can be checked against pixels rather than against the source. It was: the tab draws a
title and a 13px caption giving a y RANGE, and no axis values, ticks, gridlines, base line, units or
legend. See IDEAS.md #6 and CONTEXT.md §5 (2026-11-13).

Output: tools/visual_check/evidence/shelved_2_progress_tab.png (COMMITTED — `shots/` is gitignored,
which is why the evidence lives in its own tracked directory).

Seeds a career history with varied bankrollAtShoeEnd so the top chart draws a curve WITH drawdown (a
flat series would photograph a straight line and prove nothing).

Run:  DISPLAY=:97 python3 tools/visual_check/capture_progress_tab.py
"""
import json
import os
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
_V = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _V)
import harness as V  # noqa: E402
import check_daily_summary as D  # noqa: E402  launch(), win_origin(), row_center() -- the proven path
from Xlib import X  # noqa: E402


def card(v, s):
    return {"value": v, "suit": s}


def hand(v1, v2, wager, payout, won):
    return {"cards": [card(v1, 0), card(v2, 1)], "actions": ["stand"], "wager": wager,
            "payout": payout, "won": won, "surrendered": False, "insuranceBet": 0,
            "insuranceTaken": False}


def rnd(i):
    return {"dealerCards": [card(10, 2), card(7, 3)],
            "playerHands": [hand(10, 7, 25, 50, True), hand(7, 9, 25, 0, False)],
            "runningCount": i % 5, "trueCount": float(i % 3), "cardsRemaining": 300 - i,
            "timestamp": 1700000000 + i}


def shoe(seed, bankroll, decks=6):
    return {"shoeDecks": decks, "shuffleSeed": seed, "shoeCardCount": decks * 52 + 1,
            "isContinuation": False, "mode": 0, "rounds": [rnd(i) for i in range(10)],
            "completed": True, "bankrollAtShoeEnd": bankroll, "dateKey": ""}


def seed_career_profile():
    """Every nested key Card/RoundRecord/HandOutcome reads with j.at() is written: a missing one
    throws, and the loader's recovery for a throw is to RELOCATE the profile and open the
    name-entry screen -- which would photograph an unrelated screen."""
    saves = os.path.join(V.home, ".local/share/blackjack/saves")
    os.makedirs(saves, exist_ok=True)
    curve = [5000, 5420, 5310, 5980, 6240, 5120, 4780, 5360, 6010, 6480, 6120, 6690]
    prof = {"name": "Tester", "bankroll": 6690,
            "longHistory": [shoe(1000 + i, b) for i, b in enumerate(curve)]}
    with open(os.path.join(saves, "player_profile.json"), "w") as f:
        json.dump(prof, f)
    return prof


def main():
    seed_career_profile()
    # D.launch / D.row_center apply the WINDOW ORIGIN offset; a bare world_to_screen() does not, and
    # the first run of this script clicked the menu row as a hover and never activated it.
    proc, w = D.launch()
    if not w:
        print("FAIL: no window -- see " + D.LOG)
        return 1
    ox, oy = D.win_origin(w)
    Wp, Hp = V.win_size(w)

    def at(key, section="main"):
        return D.row_center(ox, oy, Wp, Hp, D.ROWS, section, key)

    V.click(w, *at("Statistics"))
    time.sleep(1.4)
    V.shot("shelved_1_overview")

    for _ in range(3):  # Overview -> Hands -> Profits -> Progress
        V.key(w, "Right")
        time.sleep(0.5)
    time.sleep(0.8)
    shot = V.shot("shelved_2_progress_tab")

    # Escape ONCE, from the dashboard. Never at the main menu -- that closes the window (README trap).
    V.key(w, "Escape")
    time.sleep(0.5)
    D.stop(proc, w)

    print("shot:", shot)
    print("temp home:", V.home)
    return 0


if __name__ == "__main__":
    sys.exit(main())
