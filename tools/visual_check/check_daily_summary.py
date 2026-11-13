#!/usr/bin/env python3
"""IDEAS.md #4 -- the Daily's one-and-done screens, measured on screen.

The reported defect: finish today's shoe, click the Daily row again, and ANOTHER shoe starts.
This script's central check is that a scored day opens the SUMMARY and deals NOTHING -- measured
as "the summary's date line has ink" AND "the felt band is not green", the second half being the
defect's own signature.

NOT ONE ROW PIXEL IN THIS FILE. Every row is resolved BY NAME from `Blackjack2 --print-layout`
through harness.layout()/row_y() (sections `dailysummary` and `dailyhistory`), and every crop is a
WORLD-space value mapped through harness.world_to_screen()'s letterbox. That is the rule the five
scripts in tools/visual_check/retired/ broke, and the reason they were retired (U15).

Checks:
  C1   the dump resolves Copy / History / Menu and the 10 list slots BY NAME
  C2a0 the window is ALIVE (the menu row's slot carries label ink) -- before trusting any 0 diff
  C2a  stability control: a no-input re-capture of the menu row's slot diffs 0 (the window is alive)
  C2b  a scored day opens the summary -- the date line carries ink
  C2c  the felt band is NOT green -- no shoe was dealt (the reported defect's signature)
  C2d  the ink probe is non-vacuous: the same probe on an empty band reads NO ink
  C2e  the summary's detail line (decks, hands, runs played) is drawn
  C2f  control: the summary draws no list row (slot0's band is empty here)
  C3   hovering History (by name) puts the hover pill in THAT row's slot -- the U11 shape
  C4   clicking History (by name) opens the list -- slot0's band gains ink
  C5a  the list's first two rows land at the dump's y (the run, and its Replay row)
  C5b  control: slot9 (no row there) carries NO ink -- makes the ink probe non-vacuous
  C6   Escape from the list returns to the summary (the date line regains ink)
  C7   pressing C fires the copy path (the run log carries the copy line)
  C12  the Copy shoe row is DRAWN on the summary (its row slot carries label ink)
  C13  pressing X fires the shoe-record copy path -- the log carries the line AND a non-zero byte
       count and round count (milestone 4a: the record, not the code, goes on the clipboard)
  C8   clicking the Replay row (slot1, by name) opens the REPLAY -- the felt band goes dark green
  C9   Escape from the summary returns to the menu (the Daily row's label is back)
  C10  the visit books NOTHING: dailyHistory / dailyLastPlayed / dailyStreak / dailyShoes unchanged
  C11  at 900x560 the list's rows land where the dump says (world units survive the letterbox)

C7 measures the LOG LINE, not the clipboard: no xclip/xsel is installed on this machine, so the
clipboard's CONTENTS are unreadable from here. The line is the artifact of the wiring (the key
binding, the row activation, the summaryText() call); the text itself is locked headlessly in
tests/test_daily_summary.cpp.

OBEYS THE README TRAPS: run ONE script at a time (every shot is the ROOT window, so two scripts
photograph each other); never press Escape at the main menu (it closes the window); click rows
rather than stepping arrow keys (Up/Down wrap, so a fixed press count is not deterministic); a
seeded profile must write EVERY nested key Card/RoundRecord/HandOutcome read with j.at(), because
a throw there makes the loader RELOCATE the profile and open the name-entry screen -- every
screenshot would then measure the same unrelated screen.
"""
import datetime
import json
import os
import re  # the copy path's log line: the readable artifact of a clipboard write
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import harness as V  # noqa: E402
from Xlib import X  # noqa: E402

V.KEY["c"] = 0x63  # the summary's copy key (the harness's KEY table has no 'c')
V.KEY["x"] = 0x78  # the summary's Copy-SHOE key (milestone 4a); 'x', because 's' moves the selection

RESULTS = []
TODAY = datetime.date.today().isoformat()
YESTERDAY = (datetime.date.today() - datetime.timedelta(days=1)).isoformat()
LOG = "/tmp/bj_run_dailysummary.log"

INK = 0.095      # a band carrying a text line (measured: rows 0.104, detail 0.138, date 0.15)
NOINK = 0.086    # the same probe on an empty band (measured: 0.0813; the backdrop is 0.0784)


def check(name, ok, detail=""):
    RESULTS.append((name, bool(ok), detail))
    print("  %s %s%s" % ("PASS" if ok else "FAIL", name, (" -- " + detail) if detail else ""))


def sh(args):
    p = subprocess.run(args, capture_output=True, text=True)
    return (p.stdout + p.stderr).strip(), p.returncode


def crop(src, geom, dst):
    sh(["convert", src, "-crop", geom, "+repage", dst])
    return dst


def ae_num(a, b, geom):
    ca, cb = crop(a, geom, "/tmp/ds_a.png"), crop(b, geom, "/tmp/ds_b.png")
    out, _rc = sh(["compare", "-metric", "AE", ca, cb, "null:"])
    digits = ""
    for ch in out.strip():
        if ch.isdigit():
            digits += ch
        else:
            break
    return int(digits) if digits else -1


def mean_luma(path, geom):
    c = crop(path, geom, "/tmp/ds_luma.png")
    out, _rc = sh(["convert", c, "-colorspace", "Gray", "-format", "%[fx:mean]", "info:"])
    try:
        return float(out.strip().splitlines()[-1])
    except Exception:
        return -1.0


def mean_pixel(path, geom):
    c = crop(path, geom, "/tmp/ds_mean.png")
    out, _rc = sh(["convert", c, "-format", "%[fx:mean.r] %[fx:mean.g] %[fx:mean.b]", "info:"])
    try:
        vals = [float(x) for x in out.split()[:3]]
        return vals if len(vals) == 3 else [-1.0, -1.0, -1.0]
    except Exception:
        return [-1.0, -1.0, -1.0]


def win_origin(w):
    try:
        x, y = w.translate_coordinates(V.root, 0, 0)
        return int(x), int(y)
    except Exception:
        return 0, 0


def win_ids():
    """Every window id currently on the display, recursively. A killed client can leave its window
    MAPPED in Xvfb's tree, and harness.find_window() then attaches to that corpse: the shots come
    back uniform (luma 0.0813 everywhere) and every ink check reports 'no ink' on a screen that was
    never on screen. Measured 2026-11-13: a probe that terminated its app without kill_client left
    two dead 900x560 windows, and the next script run photographed them."""
    out = set()

    def walk(w):
        for c in w.query_tree().children:
            try:
                out.add(c.id)
            except Exception:
                pass
            walk(c)

    walk(V.root)
    return out


def find_new_window(before, deadline=15.0):
    end = time.time() + deadline
    while time.time() < end:
        for w in V.root.query_tree().children:
            try:
                if w.get_wm_name() == V.TITLE and w.id not in before:
                    return w
            except Exception:
                pass
        time.sleep(0.2)
    return None


def launch(extra_args=()):
    env = dict(os.environ)
    env["HOME"] = V.home
    env["DISPLAY"] = V.DISPLAY
    before = win_ids()
    proc = subprocess.Popen([V.BIN] + list(extra_args), env=env, cwd=V.REPO,
                            stdout=open(LOG, "wb"), stderr=subprocess.STDOUT)
    w = find_new_window(before)
    if w:
        w.set_input_focus(X.InputFocus, X.CurrentTime)
        time.sleep(1.5)
    return proc, w


def stop(proc, w):
    if w:
        try:
            w.kill_client()
        except Exception:
            pass
    proc.terminate()
    try:
        proc.wait(timeout=5)
    except subprocess.TimeoutExpired:
        proc.kill()


# ---- geometry: WORLD units, mapped through the letterbox, resolved BY NAME ---------------------
def geom(ox, oy, Wp, Hp, x0, y0, x1, y1):
    project = V.world_to_screen(Wp, Hp)
    px0, py0 = project(x0, y0)
    px1, py1 = project(x1, y1)
    return "%dx%d+%d+%d" % (int(px1 - px0), int(py1 - py0), int(ox + px0), int(oy + py0))


def row_slot(ox, oy, Wp, Hp, rows, section, key, half=20.0):
    """A row's SLOT: 2*half world units about the centre the dump reports, across the row band. The
    SLOT, not the renderer's hover BAND -- the band overlaps its neighbours by design, and cropping
    it makes a hovered pill count as 'the neighbour changed' (9 false failures in the U11 pass)."""
    wy = V.row_y(rows, section, key)
    return geom(ox, oy, Wp, Hp, 400.0, wy - half, 1200.0, wy + half)


def row_center(ox, oy, Wp, Hp, rows, section, key):
    wy = V.row_y(rows, section, key)
    x, y = V.world_to_screen(Wp, Hp)(V.WORLD_W / 2.0, wy)
    return int(round(x)), int(round(y))


def row_slot_lower(ox, oy, Wp, Hp, rows, section, key):
    """The LOWER half of a row's pill (y+2 .. y+22). Measured: the summary's dateKey line (30pt,
    centred at world 243) spans ~223..263 and overlaps the list's slot0 pill (248..292) by 15 world
    units, so the FULL slot band measures 0.0936 on the summary -- that is the date text, not a row,
    and a discriminator built on it fails on both screens. The lower half is blank on the summary and
    a row on the list, which is the pair C2f / C4 / C6 need."""
    wy = V.row_y(rows, section, key)
    return geom(ox, oy, Wp, Hp, 400.0, wy + 2.0, 1200.0, wy + 22.0)


# The summary's text bands, read off the draw site in drawDailySummary (world fractions of 900):
# title 0.16 -> 144, dateKey 0.27 -> 243, numbers 0.35 -> 315, detail 0.43 -> 387, hint 0.88 -> 792.
#
# THE 1600x900 TABLE IS THE GEOMETRY AT EVERY WINDOW SIZE. The menu, the summary and the list draw
# into the FIXED 1600x900 gameView (GameRenderer::worldSizeOf), so a row's world y is the one
# `--print-layout=1600x900` prints, and the window size only changes the letterbox. `--print-layout
# =900x560` prints a SCALED table (DailyChallenge 260 -> 161.78) for the screens that draw into a
# window-sized world; feeding it to world_to_screen() crops onto the wrong band -- measured: slot1
# landed at y 127 while the row was drawn at 195, and the check reported "no ink" on a row that was
# plainly there. C11 therefore resolves the row in the 1600x900 table and maps it through the
# 900x560 letterbox, which is the U11 lesson, not a new one.
def title_band(ox, oy, Wp, Hp):
    return geom(ox, oy, Wp, Hp, 500.0, 120.0, 1100.0, 168.0)


def date_band(ox, oy, Wp, Hp):
    return geom(ox, oy, Wp, Hp, 550.0, 225.0, 1050.0, 261.0)


def blank_band(ox, oy, Wp, Hp):
    return geom(ox, oy, Wp, Hp, 550.0, 176.0, 1050.0, 204.0)


def detail_band(ox, oy, Wp, Hp):
    return geom(ox, oy, Wp, Hp, 500.0, 375.0, 1100.0, 400.0)


def felt_band(ox, oy, Wp, Hp):
    return geom(ox, oy, Wp, Hp, 60.0, 300.0, 520.0, 620.0)

# ---- the seeded profile: a SCORED day, two booked runs, their recorded shoes -------------------
def _card(v, s):
    return {"value": v, "suit": s}


def _hand(v1, v2):
    return {"cards": [_card(v1, 0), _card(v2, 1)], "actions": ["stand"], "wager": 25, "payout": 50,
            "won": True, "surrendered": False, "insuranceBet": 0, "insuranceTaken": False}


def _round(i):
    return {"dealerCards": [_card(10, 2), _card(7, 3)], "playerHands": [_hand(10, 0), _hand(7, 1)],
            "runningCount": i % 5, "trueCount": float(i % 3), "cardsRemaining": 300 - i,
            "timestamp": 1700000000 + i}


def _shoe(datekey, seed, decks):
    return {"shoeDecks": decks, "shuffleSeed": seed, "shoeCardCount": decks * 52 + 1,
            "isContinuation": False, "mode": 1, "rounds": [_round(i) for i in range(12)],
            "completed": True, "bankrollAtShoeEnd": 1040, "dateKey": datekey}


def seed_daily_profile():
    """dailyLastPlayed == today with dailyStartedOn == 0 is exactly the state the gate answers
    ShowSummary for. Every nested key Card / RoundRecord / HandOutcome reads with j.at() is written:
    a missing one throws, and the loader's recovery for a throw is to RELOCATE the profile and start
    fresh -- which would leave every screenshot below photographing the name-entry screen."""
    saves = os.path.join(V.home, ".local/share/blackjack/saves")
    os.makedirs(saves, exist_ok=True)
    prof = {
        "name": "Tester",
        "bankroll": 5000,
        "dailyLastPlayed": TODAY,
        "dailyStreak": 3,
        "dailyBest": 240,
        "dailyStartedOn": 0,
        "dailyActiveDateKey": "",
        "dailyHistory": [
            {"dateKey": TODAY, "net": 140, "isContinuation": False, "practice": False},
            {"dateKey": YESTERDAY, "net": -60, "isContinuation": False, "practice": True},
        ],
        "dailyShoes": [_shoe(TODAY, 4242, 6), _shoe(YESTERDAY, 1234, 8)],
    }
    with open(os.path.join(saves, "player_profile.json"), "w") as f:
        json.dump(prof, f)
    return prof


def profile_daily_fields():
    p = os.path.join(V.home, ".local/share/blackjack/saves/player_profile.json")
    if not os.path.exists(p):
        return None
    with open(p) as f:
        j = json.load(f)
    return (len(j.get("dailyHistory", [])), j.get("dailyLastPlayed"), j.get("dailyStreak"),
            len(j.get("dailyShoes", [])))


ROWS = V.layout()


def main():
    seed_daily_profile()
    before = profile_daily_fields()

    # ---- C1: the dump resolves the new rows BY NAME -------------------------------------------
    summary_keys = [k for (s, _i, k, _y) in ROWS if s == "dailysummary"]
    history_slots = [k for (s, _i, k, _y) in ROWS if s == "dailyhistory"]
    check("C1 the dump resolves Copy/CopyShoe/History/Menu and 10 list slots by name",
          summary_keys == ["Copy", "CopyShoe", "History", "Menu"] and len(history_slots) == 10,
          "summary=%s, history=%d slots" % (",".join(summary_keys), len(history_slots)))

    # ---- C2: a scored day opens the SUMMARY and deals NO shoe ----------------------------------
    proc, w = launch()
    if not w:
        check("menu window", False, "no window -- see " + LOG)
        return 1
    ox, oy = win_origin(w)
    Wp, Hp = V.win_size(w)
    daily_slot = row_slot(ox, oy, Wp, Hp, ROWS, "main", "DailyChallenge")
    menu = V.shot("ds_1a_menu")
    menu_again = V.shot("ds_1b_menu_recapture")
    # The README's third rule: a diff of two shots needs a third check -- is the window ALIVE? Two
    # photographs of the same dead window diff 0 and every ink probe reads the backdrop.
    menu_ink = mean_luma(menu, daily_slot)
    check("C2a0 the window is alive: the menu's Daily row slot carries label ink",
          menu_ink > INK, "row-slot luma=%.4f over %s" % (menu_ink, daily_slot))
    stab = ae_num(menu, menu_again, daily_slot)
    check("C2a stability control: a no-input re-capture of the menu row's slot diffs 0", stab == 0,
          "AE=%d over %s" % (stab, daily_slot))

    V.click(w, *row_center(ox, oy, Wp, Hp, ROWS, "main", "DailyChallenge"))
    time.sleep(1.4)
    summary = V.shot("ds_2_summary")
    date_luma = mean_luma(summary, date_band(ox, oy, Wp, Hp))
    blank_luma = mean_luma(summary, blank_band(ox, oy, Wp, Hp))
    r, g, b = mean_pixel(summary, felt_band(ox, oy, Wp, Hp))
    check("C2b a scored day opens the summary: the date line carries ink", date_luma > INK,
          "date band luma=%.4f (threshold %.3f)" % (date_luma, INK))
    check("C2c the felt band is NOT green -- no shoe was dealt (the reported defect)",
          not (g > 0.12 and g > r + 0.05 and g > b + 0.02),
          "mean rgb=(%.3f,%.3f,%.3f) over %s" % (r, g, b, felt_band(ox, oy, Wp, Hp)))
    check("C2d ink probe is non-vacuous: the same probe on an empty band reads NO ink",
          blank_luma < NOINK, "blank band luma=%.4f" % blank_luma)
    detail_luma = mean_luma(summary, detail_band(ox, oy, Wp, Hp))
    check("C2e the summary's detail line (decks, hands, runs played) is drawn", detail_luma > INK,
          "detail band luma=%.4f" % detail_luma)
    # The summary draws NO list row: slot0's band is empty here and carries ink on the list. That is
    # the discriminator for C4/C6, and the control that makes C5a's ink probe mean something.
    slot0_geom = row_slot_lower(ox, oy, Wp, Hp, ROWS, "dailyhistory", "slot0")
    slot0_on_summary = mean_luma(summary, slot0_geom)
    check("C2f control: the summary draws no list row (slot0's pill band is empty here)",
          slot0_on_summary < NOINK, "slot0 luma on the summary=%.4f over %s" % (slot0_on_summary, slot0_geom))

    # ---- C3: the row under the cursor is the row that fires (the U11 shape) --------------------
    hist_slot = row_slot(ox, oy, Wp, Hp, ROWS, "dailysummary", "History")
    plain = V.shot("ds_3a_summary_nohover")
    hx, hy = row_center(ox, oy, Wp, Hp, ROWS, "dailysummary", "History")
    V.motion(w, hx, hy)
    time.sleep(0.6)
    hov = V.shot("ds_3b_summary_hover_history")
    l_plain = mean_luma(plain, hist_slot)
    l_hover = mean_luma(hov, hist_slot)
    check("C3 hovering History (by name) puts the hover pill in THAT row's slot",
          l_hover > l_plain * 1.10,
          "slot luma plain=%.4f hovered=%.4f over %s" % (l_plain, l_hover, hist_slot))

    # ---- C7: the copy key fires the copy path (measured from the run log) ----------------------
    V.key(w, "c")
    time.sleep(0.6)
    with open(LOG, "r", errors="replace") as f:
        logtext = f.read()
    check("C7 pressing C fires the copy path (the run log carries the copy line)",
          "copied to the clipboard" in logtext, "log=%d bytes" % len(logtext))

    # ---- C12 / C13: the Copy SHOE row (IDEAS.md #4 milestone 4a) --------------------------------
    # The row is resolved BY NAME from the dump, like every other row here. What it puts on the
    # clipboard is the run's RECORDED SHOE (compact JSON, cards included), not the shoe code: a code
    # shares how to build a shoe, the record shares what happened on one.
    shoe_slot = row_slot(ox, oy, Wp, Hp, ROWS, "dailysummary", "CopyShoe")
    shoe_shot = V.shot("ds_3c_copyshoe_row")
    shoe_luma = mean_luma(shoe_shot, shoe_slot)
    check("C12 the Copy shoe row is drawn on the summary (its row slot carries label ink)",
          shoe_luma > INK, "row-slot luma=%.4f over %s" % (shoe_luma, shoe_slot))

    V.key(w, "x")
    time.sleep(0.8)
    with open(LOG, "r", errors="replace") as f:
        shoelog = f.read()
    copy_line = re.search(r"Daily shoe copied to the clipboard \((\d+) bytes, (\d+) rounds\)", shoelog)
    check("C13 pressing X copies the run's SHOE RECORD: the log names it with a non-zero byte count",
          copy_line is not None and int(copy_line.group(1)) > 100 and int(copy_line.group(2)) > 0,
          "line=%s" % (copy_line.group(0) if copy_line else "ABSENT"))

    # ---- C4 / C5: History opens the list, and its rows land at the dump's y --------------------
    V.click(w, hx, hy)
    time.sleep(1.2)
    listing = V.shot("ds_4_history_list")
    slot0_now = mean_luma(listing, slot0_geom)
    l0 = mean_luma(listing, row_slot(ox, oy, Wp, Hp, ROWS, "dailyhistory", "slot0"))
    l1 = mean_luma(listing, row_slot(ox, oy, Wp, Hp, ROWS, "dailyhistory", "slot1"))
    l9 = mean_luma(listing, row_slot(ox, oy, Wp, Hp, ROWS, "dailyhistory", "slot9"))
    check("C4 clicking History (by name) opens the list: slot0's band gains ink",
          slot0_now > INK and ae_num(summary, listing, slot0_geom) > 0,
          "slot0 luma summary=%.4f list=%.4f, AE=%d" %
          (slot0_on_summary, slot0_now, ae_num(summary, listing, slot0_geom)))
    check("C5a the list's first two rows land at the dump's y (the run, and its Replay row)",
          l0 > INK and l1 > INK, "slot0 luma=%.4f slot1 luma=%.4f" % (l0, l1))
    check("C5b control: slot9 (no row there) carries NO ink", l9 < NOINK, "slot9 luma=%.4f" % l9)

    # ---- C11: the list's geometry survives the letterbox at 900x560 ----------------------------
    # The row is resolved in the 1600x900 table (the fixed gameView) and mapped through the 900x560
    # letterbox -- see the geometry note above.
    V.resize(w, 900, 560)
    ox, oy = win_origin(w)
    Wp, Hp = V.win_size(w)
    slot1_s = row_slot(ox, oy, Wp, Hp, ROWS, "dailyhistory", "slot1")
    V.motion(w, *row_center(ox, oy, Wp, Hp, ROWS, "dailyhistory", "slot1"))
    time.sleep(0.6)
    small = V.shot("ds_5_list_900x560")
    l_small = mean_luma(small, slot1_s)
    check("C11 at 900x560 the list's slot1 lands where the dump says (world units)",
          l_small > INK, "slot1 luma=%.4f over %s" % (l_small, slot1_s))

    # ---- C6: Escape returns to the summary -----------------------------------------------------
    # slot0's band is recomputed for the CURRENT window (the letterbox changed at 900x560), so the
    # "rows go away" half measures the same band the C11 crop just measured full of ink.
    V.key(w, "Escape")
    time.sleep(1.0)
    back = V.shot("ds_6_back_to_summary")
    date_back = mean_luma(back, date_band(ox, oy, Wp, Hp))
    slot0_back = mean_luma(back, row_slot_lower(ox, oy, Wp, Hp, ROWS, "dailyhistory", "slot0"))
    check("C6 Escape from the list returns to the summary (the date line regains ink, the rows go)",
          date_back > INK and slot0_back < NOINK,
          "date luma=%.4f slot0 luma=%.4f" % (date_back, slot0_back))

    # ---- C9: Escape returns to the menu (the LAST Escape: Escape at the menu closes the window) -
    V.resize(w, 1600, 900)
    time.sleep(0.5)
    ox, oy = win_origin(w)
    Wp, Hp = V.win_size(w)
    V.key(w, "Escape")
    time.sleep(1.0)
    menu_back = V.shot("ds_7_back_to_menu")
    d_back = ae_num(summary, menu_back, row_slot(ox, oy, Wp, Hp, ROWS, "main", "DailyChallenge"))
    check("C9 Escape from the summary returns to the menu (the Daily row's label is back)",
          d_back > 0, "row-slot AE=%d" % d_back)
    stop(proc, w)

    # ---- C8: the Replay row opens the recorded shoe in the replay ------------------------------
    proc, w = launch()
    if not w:
        check("replay window", False, "no window -- see " + LOG)
        return 1
    ox, oy = win_origin(w)
    Wp, Hp = V.win_size(w)
    V.click(w, *row_center(ox, oy, Wp, Hp, ROWS, "main", "DailyChallenge"))
    time.sleep(1.4)
    V.click(w, *row_center(ox, oy, Wp, Hp, ROWS, "dailysummary", "History"))
    time.sleep(1.2)
    V.click(w, *row_center(ox, oy, Wp, Hp, ROWS, "dailyhistory", "slot1"))
    time.sleep(1.6)
    replay = V.shot("ds_8_replay_open")
    r, g, b = mean_pixel(replay, felt_band(ox, oy, Wp, Hp))
    check("C8 clicking the Replay row (slot1, by name) opens the recorded shoe in the replay",
          g > 0.12 and g > r + 0.05 and g > b + 0.02,
          "mean rgb=(%.3f,%.3f,%.3f) over %s -- the replay's table fills the window"
          % (r, g, b, felt_band(ox, oy, Wp, Hp)))
    V.key(w, "Escape")
    time.sleep(0.6)
    stop(proc, w)

    # ---- C10: the visit books nothing ----------------------------------------------------------
    after = profile_daily_fields()
    check("C10 the visit books NOTHING: dailyHistory / dailyLastPlayed / dailyStreak / dailyShoes unchanged",
          after == before, "%s -> %s" % (before, after))

    failed = [n for (n, ok, _d) in RESULTS if not ok]
    print("\n%d/%d checks passed" % (len(RESULTS) - len(failed), len(RESULTS)))
    if failed:
        print("FAILED: " + "; ".join(failed))
    print("temp home:", V.home)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())

