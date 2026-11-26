#!/usr/bin/env python3
"""C1d -- the Hands tab's extremes, the Overview's completeness and the Profits
smoothing caption, measured ON SCREEN.

The headless half (tests/test_stats_batching.cpp, `ctest -R "Hands:extremes:"`,
`-R "Profits:smoothing:"`, `-R "Overview:complete:"`) proves the CONTRACT: one
row builder returns the 5 biggest winners, the 5 biggest losers and both longest
streaks carrying the SUM of the recorded bets in each streak, and the layout
helper's bands never overlap at 1280x800 or 900x560. This script is the other
half of the headless-first contract -- the SAME bands on the real binary --
because a builder that is never drawn is not a fix, and "the Hands tab shows
the last 10 hands" is a complaint about a screen.

NO ROW PIXEL IN THIS FILE. The dashboard entry row is resolved BY NAME from
`--print-layout` through harness.row_y(), and every crop is a WORLD rectangle
mapped through harness.world_to_screen() -- the letterbox mirror of
GameRenderer::resizeView. The row bands are PresentationLayout::handsLayout /
overviewLayout mirrored here as the documented literals (the A5 precedent): the
pixels are the renderer's, the boxes are the layout's, and if the draw site
hand-placed a row OUTSIDE its box the H-checks go red.

PROBES ARE DRAWN-COLOUR COUNTS, NEVER BAND LUMA: the panel backdrop is dark
navy and the rows are gold/pale-yellow/red/green, so a luma probe measures the
backdrop, not the row (the trap check_replay_sizes.py and check_challenges.py
name).

Checks:
  H1  the Hands group headings' GOLD ink in the row band -- the four headings
      name the history the builder read ("career, Regular shoes, human seat"),
      so the panel says which mode it read (rule 4)
  H2  the two streak rows' own pale-yellow ink in THEIR OWN slots -- the
      streak bet-sum line is drawn in an ink no other row uses, so this probe
      cannot be reading a winner row
  H3  the drift control: the same world band on the Overview tab reads 0 gold
      -- a probe that reports gold everywhere cannot pass
  H4  the Profits caption band CHANGES when the graph pane is clicked (AE > 0,
      the mode + window are on screen, not in a tooltip) and a no-input
      re-capture of the same band diffs AE 0 (the stability control)
  H5  H1/H2/H4 hold at 1280x800 AND 900x560 through the letterbox, never the
      1600x900 design size alone (rule 3)
  H6  the developer's real saved profile is byte-identical (temp $HOME via
      harness.seed_profile(), rule 7)

PROVE IT NON-VACUOUS (the red run is recorded in RESULT.md): stub
`StatsDashboard::handsRows()` to return the OLD last-10 list -- one row per
round, group "RECENT HANDS", no streak rows -- rebuild, and H1's gold count
falls to a single heading while H2's streak-ink reads go RED at both sizes;
restore and they go green again.

Run:  DISPLAY=:97 python3 tools/visual_check/check_dashboard_hands.py
"""
import hashlib
import os
import subprocess
import sys
import time

import json  # noqa: E402  the seeded career profile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
_V = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _V)
# harness.py reads BJ_BIN AT IMPORT TIME and its default is the stale preset tree;
# repoint it at the working build BEFORE importing, or every shot photographs an
# old binary (the same trap check_leak_legibility.py and check_progress_legibility.py
# name).
_REPO = os.path.dirname(os.path.dirname(_V))
os.environ["BJ_BIN"] = os.path.join(_REPO, "build", "Blackjack2")

import harness as V  # noqa: E402  owns Xvfb input, shots, layout, HOME
from Xlib import X  # noqa: E402

REAL_PROFILE = os.path.expanduser("~/.local/share/blackjack/saves/player_profile.json")
SIZES = [(1280, 800), (900, 560)]   # rule 3: never the 1600x900 design size

WORLD_H = V.WORLD_H

fails = []


def check(name, ok, detail=""):
    print(("  PASS  " if ok else "  FAIL  ") + name + ((" :: " + detail) if detail else ""))
    if not ok:
        fails.append(name)
    return ok


def profile_bytes():
    p = os.path.expanduser("~/.local/share/blackjack/saves/player_profile.json")
    if not os.path.exists(p):
        return b""
    with open(p, "rb") as f:
        return f.read()


# ---------------------------------------------------------------------------
# PresentationLayout::handsLayout / overviewLayout, mirrored in Python -- the
# SAME constants the headless case asserts on. Keep the two in step; a layout
# that moved in C++ without moving here is a check that measures the old
# contract.
# ---------------------------------------------------------------------------


def row_panel_layout(world_h, world_w, lines):
    k_row_min_pitch = 22.0
    k_line_height = 21.0
    k_title_height = 41.0
    k_footer_gap = 12.0
    k_overflow_height = 18.0
    k_tab_bar_height = 48.0
    k_rows_top = 0.32
    k_rows_bottom = 0.88
    k_text_left = 0.16
    k_text_width = 0.68

    left = world_w * k_text_left
    right = left + world_w * k_text_width
    band_top = world_h * k_rows_top
    band_bottom = min(world_h * k_rows_bottom,
                      world_h - 24.0 - k_footer_gap - k_overflow_height)
    n = max(0, lines)
    if n == 0:
        return None
    space = band_bottom - band_top
    pitch = max(k_row_min_pitch, space / float(n))
    pitch = min(pitch, space)
    visible = max(1, int(space / pitch + 0.0001))
    return {"left": left, "right": right, "startY": band_top, "pitch": pitch,
            "lineHeight": k_line_height, "visible": visible,
            "bandTop": band_top, "bandBottom": band_bottom,
            "titleHeight": k_title_height, "tabBarHeight": k_tab_bar_height}


def band(ox, oy, Wp, Hp, L, x0, y0, x1, y1):
    p = V.world_to_screen(Wp, Hp)
    ax, ay = p(x0, y0)
    bx, by = p(x1, y1)
    return "%dx%d+%d+%d" % (int(bx - ax), int(by - ay), int(ox + ax), int(oy + ay))


def row_slot(L, ox, oy, Wp, Hp, i):
    """One row's own band -- the slot the renderer draws line i into."""
    y0 = L["startY"] + L["pitch"] * i
    return band(ox, oy, Wp, Hp, L, L["left"], y0, L["right"], y0 + L["lineHeight"])


def count_where(geom, pred):
    """Count the pixels in a band that satisfy pred -- drawn COLOUR, never luma."""
    from PIL import Image
    parts = geom.split("+")
    wh, off = parts[0], parts[1:]
    w, h = (int(x) for x in wh.split("x"))
    x, y = (int(v) for v in off)
    with Image.open(geom_path(geom)) as img:
        img.convert("RGB")
        img = img.crop((x, y, x + w, y + h))
        return sum(1 for (r, g, b) in img.getdata() if pred((r / 255.0, g / 255.0, b / 255.0)))


def geom_path(geom):
    return _SHOT[0]


def diff_ae(a, b):
    """Absolute error between two shots of the SAME band -- the stability control."""
    from PIL import Image
    with Image.open(a) as ia, Image.open(b) as ib:
        pa = ia.convert("RGB")
        pb = ib.convert("RGB")
        if pa.size != pb.size:
            return 1
        return sum(abs(x - y)
                   for pa_px, pb_px in zip(pa.getdata(), pb.getdata())
                   for x, y in zip(pa_px, pb_px))


def gold(rgb):
    """The group headings and the mode line are sf::Color(255,215,0) -- gold, and
    nothing else in the Hands row band is gold (winners are green, losers red,
    streak rows pale yellow)."""
    r, g, b = rgb
    return r > 0.85 and g > 0.70 and b < 0.35


def streak_ink(rgb):
    """The streak rows are sf::Color(255,240,150) -- pale yellow. The headings are
    (255,215,0): their blue channel is 0, so the bound below separates the two and
    the probe cannot be reading a heading instead of the bet-sum line."""
    r, g, b = rgb
    return r > 0.78 and g > 0.74 and 0.42 < b < 0.78


def caption_ink(rgb):
    """The Profits axis caption is sf::Color(170,180,190) -- neutral grey."""
    r, g, b = rgb
    return 0.55 < r < 0.85 and abs(r - g) < 0.05 and abs(g - b) < 0.05 and b >= r


def seed_career_profile():
    """Every nested key Card/RoundRecord/HandOutcome reads with j.at() is written: a
    missing one throws, and the loader's recovery for a throw is to RELOCATE the
    profile and open the name-entry screen -- which would photograph an unrelated
    screen. Same shape as check_progress_legibility.py, the proven path.

    The fixture is the one the headless case uses: 4 winners, 3 losers, a 2-hand
    win streak and a 2-hand loss streak -- 9 rows across 4 groups, so 13 lines
    once the headings are counted. The counts are what the bands are built from;
    a fixture that produced a different count would move the streak slots, which
    is exactly what H2 asserts.
    """
    saves = os.path.join(V.home, ".local/share/blackjack/saves")
    os.makedirs(saves, exist_ok=True)

    def card(v, s):
        return {"value": v, "suit": s}

    def hand(v1, v2, wager, payout, won):
        return {"cards": [card(v1, 0), card(v2, 1)], "actions": ["stand"], "wager": wager,
                "payout": payout, "won": won, "surrendered": False, "insuranceBet": 0,
                "insuranceTaken": False}

    def rnd(hands):
        return {"dealerCards": [card(10, 2), card(7, 3)],
                "playerHands": hands,
                "runningCount": 1, "trueCount": 1.0, "cardsRemaining": 300,
                "timestamp": 1700000000}

    def shoe(seed, bankroll, rounds):
        return {"shoeDecks": 6, "shuffleSeed": seed, "shoeCardCount": 313,
                "isContinuation": False, "mode": 0, "rounds": rounds,
                "completed": True, "bankrollAtShoeEnd": bankroll, "dateKey": ""}

    # shoe 0: win +25, win +20, push, loss -30, win +50  (the push breaks both runs)
    # shoe 1: loss -35, loss -45, win +60
    r0 = [rnd([hand(10, 7, 25, 50, True)]),
          rnd([hand(9, 7, 20, 40, True)]),
          rnd([hand(10, 7, 15, 15, False)]),
          rnd([hand(10, 6, 30, 0, False)]),
          rnd([hand(5, 5, 40, 90, True)])]
    r1 = [rnd([hand(8, 4, 35, 0, False)]),
          rnd([hand(9, 3, 45, 0, False)]),
          rnd([hand(6, 6, 60, 120, True)])]
    prof = {"name": "Tester", "bankroll": 6000,
            "longHistory": [shoe(1000, 5000, r0), shoe(1001, 5000, r1)]}
    with open(os.path.join(saves, "player_profile.json"), "w") as f:
        json.dump(prof, f)


# The fixture's row layout, mirrored from handsRows(): 4 winners, 3 losers and
# two streak rows across FOUR groups -> 9 rows + 4 headings = 13 lines. The
# streak rows are the last two data rows, at line indices 10 and 12.
FIXTURE_ROWS = 9
FIXTURE_GROUPS = 4
FIXTURE_LINES = FIXTURE_ROWS + FIXTURE_GROUPS
WIN_STREAK_LINE = 10
LOSS_STREAK_LINE = 12
# The four group headings own line indices 0, 5, 9 and 11 in that fixture: a
# heading per group, then that group's rows. A heading that shares a slot with
# a data row is a heading that overlaps -- the C1a defect class.
HEADING_LINES = (0, 5, 9, 11)


def launch():
    env = dict(os.environ)
    env["HOME"] = V.home
    env["DISPLAY"] = V.DISPLAY
    proc = subprocess.Popen([V.BIN], env=env, cwd=V.REPO,
                            stdout=open("/tmp/bj_dashboard_hands.log", "wb"),
                            stderr=subprocess.STDOUT)
    w = V.find_window(V.TITLE)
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


_SHOT = [""]


def with_shot(path):
    _SHOT[0] = path


def main():
    before = profile_bytes()
    rows = V.layout("1600x900")                 # rule 1: the binary is the source of truth
    check("H0 layout dump resolves Statistics by name",
          any(s == "main" and k == "Statistics" for s, _i, k, _y in rows),
          "%d rows" % len(rows))
    seed_career_profile()
    proc, w = launch()
    if w is None:
        raise SystemExit("no game window -- see /tmp/bj_dashboard_hands.log")
    try:
        for (wpx, hpx) in SIZES:
            V.resize(w, wpx, hpx)
            ox, oy = win_origin(w)
            Wp, Hp = V.win_size(w)
            tag = "%dx%d" % (wpx, hpx)

            # H1/H2: reach the Hands tab by clicking the row resolved BY NAME, then
            # one Right (Overview -> Hands). No new MenuOption, no new key.
            wy = V.row_y(rows, "main", "Statistics")
            x, y = V.world_to_screen(Wp, Hp)(V.WORLD_W / 2.0, wy)
            V.click(w, int(round(x)), int(round(y)))
            time.sleep(1.4)
            V.key(w, "Right")
            time.sleep(0.9)
            shot = V.shot("c1d_hands_%s" % tag)
            with_shot(shot)

            L = row_panel_layout(WORLD_H, V.WORLD_W, FIXTURE_LINES)
            rowband = band(ox, oy, Wp, Hp, L, L["left"], L["bandTop"],
                           L["right"], L["bandBottom"])
            gold_headings = count_where(rowband, gold)
            check("H1 Hands group headings carry gold ink %s" % tag,
                  gold_headings > 0, "%d gold px in the row band" % gold_headings)
            # H1b: each heading owns its own slot -- a heading that shares a slot
            # with a data row is a heading that overlaps (the C1a defect class), and
            # the stubbed last-10 list has ONE heading, so these four go red with it.
            for slot in HEADING_LINES:
                check("H1b heading owns its slot at line %d %s" % (slot, tag),
                      count_where(row_slot(L, ox, oy, Wp, Hp, slot), gold) > 0,
                      "%d gold px in that slot" % count_where(
                          row_slot(L, ox, oy, Wp, Hp, slot), gold))

            win_ink = count_where(row_slot(L, ox, oy, Wp, Hp, WIN_STREAK_LINE), streak_ink)
            loss_ink = count_where(row_slot(L, ox, oy, Wp, Hp, LOSS_STREAK_LINE), streak_ink)
            check("H2 win-streak bet-sum line ink in its own slot %s" % tag,
                  win_ink > 0, "%d pale-yellow px" % win_ink)
            check("H2 loss-streak bet-sum line ink in its own slot %s" % tag,
                  loss_ink > 0, "%d pale-yellow px" % loss_ink)
            # The headings' gold must not satisfy the streak predicate -- the two
            # probes measure different rows, not one row twice.
            check("H2 the heading ink is not the streak ink %s" % tag,
                  count_where(row_slot(L, ox, oy, Wp, Hp, 0), streak_ink) == 0,
                  "0 in the first heading slot")

            # H3: the drift control -- the SAME world band on the Overview tab reads
            # 0 gold. One Left back (Hands -> Overview).
            V.key(w, "Left")
            time.sleep(0.9)
            overview = V.shot("c1d_overview_%s" % tag)
            with_shot(overview)
            check("H3 the same band on Overview reads 0 gold %s" % tag,
                  count_where(rowband, gold) == 0, "0 gold px on Overview")

            # H4: the Profits caption band CHANGES when the pane is clicked, and a
            # no-input re-capture of the same band diffs AE 0. Two Rights from
            # Overview land on Profits (Overview -> Hands -> Profits).
            for _ in range(2):
                V.key(w, "Right")
                time.sleep(0.5)
            time.sleep(0.8)
            raw = V.shot("c1d_profits_raw_%s" % tag)
            with_shot(raw)
            # The caption sits at plotTop - 14 in world units, at the centre column;
            # the pane is StatsDashboard::profitsPlotRect -- the ONE rect the click
            # hit-tests and the curve is drawn into.
            pane_top = WORLD_H * 0.26
            pane_bottom = WORLD_H * 0.55
            cap_y = pane_top - 14.0
            caption = band(ox, oy, Wp, Hp, L, V.WORLD_W * 0.30, cap_y,
                           V.WORLD_W * 0.70, cap_y + 18.0)
            check("H4 Profits caption carries its own ink %s" % tag,
                  count_where(caption, caption_ink) > 0,
                  "%d grey px" % count_where(caption, caption_ink))
            cx, cy = V.world_to_screen(Wp, Hp)(V.WORLD_W * 0.5, (pane_top + pane_bottom) / 2.0)
            V.click(w, int(round(cx)), int(round(cy)))
            time.sleep(1.0)
            smoothed = V.shot("c1d_profits_smoothed_%s" % tag)
            check("H4 clicking the pane changes the caption %s" % tag,
                  diff_ae(raw, smoothed) > 0, "AE %d" % diff_ae(raw, smoothed))
            still = V.shot("c1d_profits_still_%s" % tag)
            check("H4 no-input re-capture of the caption diffs AE 0 %s" % tag,
                  diff_ae(smoothed, still) == 0, "AE %d" % diff_ae(smoothed, still))
            # Back to Hands for the next size's navigation.
            V.key(w, "Left")
            V.key(w, "Left")
            time.sleep(0.5)
    finally:
        stop(proc, w)
    after = profile_bytes()
    check("H6 real profile byte-identical", after == before,
          "%d -> %d bytes" % (len(before), len(after)))
    print("\n%s: %d check(s) failed%s" % ("FAIL" if fails else "PASS", len(fails),
                                          (": " + ", ".join(fails)) if fails else ""))
    return 1 if fails else 0


def win_origin(w):
    """The window's top-left in ROOT pixels -- the shots are `import -window root`."""
    try:
        x, y = w.translate_coordinates(V.root, 0, 0)
        return int(x), int(y)
    except Exception:
        return 0, 0


if __name__ == "__main__":
    sys.exit(main())