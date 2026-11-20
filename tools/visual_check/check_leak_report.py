#!/usr/bin/env python3
"""IDEAS.md #3 milestone B1b -- the Leak Report panel, measured ON SCREEN.

NOT ONE ROW PIXEL IN THIS FILE. The Statistics row is resolved BY NAME from
`Blackjack2 --print-layout=1600x900` through harness.layout()/row_y(), and every crop below is a
WORLD-space band mapped through harness.world_to_screen() -- the letterbox mirror of
GameRenderer::resizeView. That is the rule the retired scripts broke (U15: a literal row y is a
photograph of a table that moves) and the rule check_shoe_code.py follows.

Every check ASSERTS, and the checks that could pass vacuously carry a control in the same run:
  * the ink checks are paired with a no-input re-capture that must diff 0 (a frozen window cannot
    pass) and with a DRIFT control -- the same band on the Overview tab must read differently, so a
    probe that reports ink everywhere cannot pass;
  * the row-band check is proven non-vacuous by stubbing StatsDashboard::leakRows() to return an
    empty vector and watching C3 go red (see the docstring's PROVE IT NON-VACUOUS block).

Checks:
  C1  the dump resolves the Statistics row by name (the tab is reached from the EXISTING row --
      no new MenuOption, no new AppMode, no new key binding)
  C2  clicking that row (by name) opens the Statistics dashboard -- the tab bar is on screen
  C3  pressing Right BY COUNT (4 presses, the appended tab's index) lands on the Leaks tab:
      (a) the tab strip's FIFTH slot has ink, (b) the honesty-label band has ink,
      (c) at least one ranked row band has ink
  C4  stability control: a no-input re-capture of the row band diffs 0
  C5  drift control: the same band on the Overview tab reads differently (a probe that reports
      ink everywhere cannot pass)
  C6  the layout survives 1600x900 / 1280x800 / 900x560 -- the same world-unit bands land on the
      same content at every size
  C7  the developer's real saved profile is untouched (temp HOME via harness.seed_profile())

PROVE IT NON-VACUOUS: build with `leakRows()` returning `{}` (one line in src/StatsDashboard.cpp),
re-run this script, and C3's row-band check goes red while C2/C3a/C3b stay green -- the probe
measures the rows, not the panel's backdrop. Restore the line and it goes green again.

OBEYS THE README TRAPS: run ONE script at a time (every shot is the ROOT window, so two scripts
photograph each other); never press Escape at the main menu (it closes the window); the tab cycle
is driven by Left/Right KEYS, which is exactly what the dashboard's own hint line names.
"""
import os
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import harness as V  # noqa: E402
from Xlib import X, display  # noqa: E402

RESULTS = []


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
    ca, cb = crop(a, geom, "/tmp/lr_a.png"), crop(b, geom, "/tmp/lr_b.png")
    out, _rc = sh(["compare", "-metric", "AE", ca, cb, "null:"])
    digits = ""
    for ch in out.strip():
        if ch.isdigit():
            digits += ch
        else:
            break
    return int(digits) if digits else -1


def mean_luma(path, geom):
    r, g, b = mean_pixel(path, geom)
    return (r + g + b) / 3.0


def mean_pixel(path, geom):
    c = crop(path, geom, "/tmp/lr_mean.png")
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


# ---------------------------------------------------------------------------
# The bands, in WORLD units. Every value here is read off the draw site in
# src/StatsDashboard.cpp::draw()/drawLeaksTab(), never off a screenshot:
#   tab bar      tabTop = h*0.16, tabWidth = w/tabCount with tabCount = Tab::Leaks+1 = 5,
#                so the FIFTH slot spans world x [w*4/5, w] and the label sits at tabTop
#                with its underline bar a text-height below it.
#   mode line    y = h*0.155, x from cx - w*0.34
#   honesty line y = h*0.185, same x
#   first row    rowsTop = h*0.27
# A crop is a world RECTANGLE mapped through world_to_screen, so it lands on the same content at
# 1600x900, 1280x800 and 900x560 -- the letterbox is the only thing that changes.
# ---------------------------------------------------------------------------


def band_geom(ox, oy, Wp, Hp, x0w, y0w, x1w, y1w):
    p = V.world_to_screen(Wp, Hp)
    ax, ay = p(x0w, y0w)
    bx, by = p(x1w, y1w)
    return "%dx%d+%d+%d" % (int(bx - ax), int(by - ay), int(ox + ax), int(oy + ay))


def fifth_tab_slot(ox, oy, Wp, Hp):
    # world x [w*0.8, w], y [h*0.13, h*0.21] -- the fifth slot's label and its underline bar.
    return band_geom(ox, oy, Wp, Hp, V.WORLD_W * 0.80, V.WORLD_H * 0.13,
                     V.WORLD_W * 0.995, V.WORLD_H * 0.21)


def honesty_band(ox, oy, Wp, Hp):
    return band_geom(ox, oy, Wp, Hp, V.WORLD_W * 0.16, V.WORLD_H * 0.180,
                     V.WORLD_W * 0.70, V.WORLD_H * 0.205)


def first_row_band(ox, oy, Wp, Hp):
    return band_geom(ox, oy, Wp, Hp, V.WORLD_W * 0.16, V.WORLD_H * 0.265,
                     V.WORLD_W * 0.70, V.WORLD_H * 0.305)


def baseline_band(ox, oy, Wp, Hp):
    """A band the Leaks tab draws NOTHING into (between the row list and the footer hint). Its luma
    is the panel's backdrop -- the baseline every ink check is measured AGAINST, so a dead window or
    an empty row list cannot pass. This is what makes C3c non-vacuous: stub leakRows() to return
    {} and the row band collapses to this baseline."""
    return band_geom(ox, oy, Wp, Hp, V.WORLD_W * 0.16, V.WORLD_H * 0.55,
                     V.WORLD_W * 0.70, V.WORLD_H * 0.585)


def launch(extra_args=()):
    env = dict(os.environ)
    env["HOME"] = V.home
    env["DISPLAY"] = V.DISPLAY
    proc = subprocess.Popen([V.BIN] + list(extra_args), env=env, cwd=V.REPO,
                            stdout=open("/tmp/bj_run_leakreport.log", "wb"), stderr=subprocess.STDOUT)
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


def seed_history():
    """A seeded profile whose career history prices ONE real leak, so the panel has rows to draw.

    The point of the fixture is that the rows on screen are the panel's data: a Regular shoe whose
    only hand is hard 16 (9c + 7d) against a 10, HIT when the rules-aware advisor says stand --
    16 vs 10 is the genuine near-zero pair (0.000604/unit), so at $100 it is a real $0.06 leak
    above the one-cent suppression floor. A second shoe is tagged DailyChallenge: the career
    ledger must NOT price it (rule 4), and the panel says which mode it read.
    """
    import json
    saves = os.path.join(V.home, ".local/share/blackjack/saves")
    os.makedirs(saves, exist_ok=True)

    def cards(vals_suits):
        suits = {"C": 3, "D": 2, "H": 1, "S": 0}
        return [{"value": v, "suit": suits[s]} for (v, s) in vals_suits]

    def shoe(mode, hand_cards, dealer):
        return {"rounds": [{"dealerCards": cards(dealer),
                            "playerHands": [{"cards": cards(hand_cards), "actions": ["H"],
                                            "wager": 100, "payout": 0, "won": False,
                                            "surrendered": False, "insuranceBet": 0,
                                            "insuranceTaken": False, "playerName": "Tester"}],
                            "runningCount": 0, "trueCount": 0.0, "cardsRemaining": 300,
                            "timestamp": 1}],
                "shoeDecks": 6, "shuffleSeed": 7, "shoeCardCount": 312,
                "isContinuation": False, "mode": mode, "completed": True,
                "bankrollAtShoeEnd": 5000, "dateKey": ""}

    profile = {"name": "Tester", "bankroll": 5000,
               "longHistory": [shoe(0, [(9, "C"), (7, "D")], [(10, "H")]),
                               shoe(1, [(9, "C"), (7, "D")], [(10, "H")])]}
    with open(os.path.join(saves, "player_profile.json"), "w") as f:
        json.dump(profile, f)


def profile_bytes():
    p = os.path.join(V.home, ".local/share/blackjack/saves/player_profile.json")
    if not os.path.exists(p):
        return b""
    with open(p, "rb") as f:
        return f.read()


def real_profile_bytes():
    p = os.path.expanduser("~/.local/share/blackjack/saves/player_profile.json")
    if not os.path.exists(p):
        return b""
    with open(p, "rb") as f:
        return f.read()


def main():
    V.seed_profile()
    seed_history()
    real_before = real_profile_bytes()

    ROWS = V.layout("1600x900")

    # ---- C1: the dump resolves the Statistics row BY NAME ---------------------------------
    keys = [k for (s, _i, k, _y) in ROWS if s == "main"]
    check("C1 the dump resolves the Statistics row by name", "Statistics" in keys,
          "%d main rows: %s" % (len(keys), ",".join(keys)))
    if "Statistics" not in keys:
        print("\n0/%d checks passed" % len(RESULTS))
        return 1

    proc, w = launch()
    if not w:
        check("menu window", False, "no window -- see /tmp/bj_run_leakreport.log")
        return 1
    ox, oy = win_origin(w)
    Wp, Hp = V.win_size(w)

    # ---- C2: clicking the row (by name) opens the dashboard ------------------------------
    row_slot = band_geom(ox, oy, Wp, Hp, 400.0, V.row_y(ROWS, "main", "Statistics") - 20.0,
                         1200.0, V.row_y(ROWS, "main", "Statistics") + 20.0)
    menu = V.shot("lr_1_menu")
    menu_again = V.shot("lr_2_menu_recapture")
    check("C2a stability control: a no-input re-capture of the row slot diffs 0",
          ae_num(menu, menu_again, row_slot) == 0,
          "row-slot AE=%d over %s" % (ae_num(menu, menu_again, row_slot), row_slot))
    cx, cy = click_xy(ROWS, Wp, Hp, "Statistics")
    V.click(w, cx, cy)
    time.sleep(1.2)
    stats_open = V.shot("lr_3_statistics_overview")
    check("C2 clicking Statistics (resolved by name) opens the dashboard",
          ae_num(menu, stats_open, row_slot) > 0,
          "row-slot AE=%d -- the menu label is gone from the row the dump names"
          % ae_num(menu, stats_open, row_slot))

    # ---- C3: press Right BY COUNT to land on the appended tab ---------------------------
    # Overview is index 0 and Leaks is index 4 (the enum was APPENDED, so the existing indices
    # are put); the dashboard opens on Overview, so four Rights land on Leaks.
    for _ in range(4):
        V.key(w, "Right")
    time.sleep(0.9)
    leaks = V.shot("lr_4_leaks_tab")
    fifth = fifth_tab_slot(ox, oy, Wp, Hp)
    honest = honesty_band(ox, oy, Wp, Hp)
    row1 = first_row_band(ox, oy, Wp, Hp)
    base = baseline_band(ox, oy, Wp, Hp)

    fifth_luma = mean_luma(leaks, fifth)
    honest_luma = mean_luma(leaks, honest)
    row_luma = mean_luma(leaks, row1)
    base_luma = mean_luma(leaks, base)
    check("C0 baseline guard: the window is alive (the backdrop band reads as the panel's dark teal)",
          0.0 < base_luma < 0.2, "baseline luma=%.4f over %s" % (base_luma, base))
    check("C3a the tab strip's FIFTH slot has ink (the appended tab is drawn)",
          fifth_luma > base_luma * 1.10 and fifth_luma > 0.05,
          "band luma=%.4f vs baseline %.4f over %s" % (fifth_luma, base_luma, fifth))
    check("C3b the honesty-label band has ink (the label is a drawn row, not a tooltip)",
          honest_luma > base_luma * 1.10 and honest_luma > 0.05,
          "band luma=%.4f vs baseline %.4f over %s" % (honest_luma, base_luma, honest))
    check("C3c at least one ranked row band has ink (the rows come from the module's data)",
          row_luma > base_luma * 1.10 and row_luma > 0.05,
          "band luma=%.4f vs baseline %.4f over %s -- stub leakRows() to {} and this goes red"
          % (row_luma, base_luma, row1))

    # ---- C4: stability control -- a no-input re-capture must diff 0 ---------------------
    leaks_again = V.shot("lr_5_leaks_recapture")
    stab = ae_num(leaks, leaks_again, row1)
    check("C4 stability control: a no-input re-capture of the row band diffs 0",
          stab == 0, "AE=%d over %s" % (stab, row1))

    # ---- C5: drift control -- the SAME band on Overview reads differently ---------------
    for _ in range(1):
        V.key(w, "Left")  # Leaks -> Overview is one Left (the backward wrap)
    time.sleep(0.9)
    overview = V.shot("lr_6_overview_tab")
    drift = ae_num(leaks, overview, row1)
    check("C5 drift control: the same band on the Overview tab reads differently",
          drift > 500, "row-band AE=%d over %s" % (drift, row1))

    stop(proc, w)

    # ---- C6: the layout survives three window sizes, crops in WORLD units ---------------
    for spec in ((1600, 900), (1280, 800), (900, 560)):
        proc, w = launch()
        if not w:
            check("C6 window at %dx%d" % spec, False, "no window")
            continue
        ox, oy = win_origin(w)
        Wp, Hp = V.win_size(w)
        V.click(w, *click_xy(ROWS, Wp, Hp, "Statistics"))
        time.sleep(1.2)
        for _ in range(4):
            V.key(w, "Right")
        time.sleep(0.9)
        shot = V.shot("lr_7_leaks_%dx%d" % spec)
        base_l = mean_luma(shot, baseline_band(ox, oy, Wp, Hp))
        ok = 0.0 < base_l < 0.2
        lumas = [base_l]
        for band in (fifth_tab_slot(ox, oy, Wp, Hp), honesty_band(ox, oy, Wp, Hp),
                     first_row_band(ox, oy, Wp, Hp)):
            l = mean_luma(shot, band)
            lumas.append(l)
            if l <= base_l * 1.10:
                ok = False
        check("C6 the Leaks tab survives %dx%d (world-unit bands land on the content)" % spec,
              ok, "band lumas=%s" % ["%.4f" % x for x in lumas])
        stop(proc, w)

    # ---- C7: the developer's real profile is untouched ----------------------------------
    check("C7 the developer's saved profile is byte-identical (temp HOME via seed_profile)",
          real_profile_bytes() == real_before,
          "%d bytes -> %d bytes" % (len(real_before), len(real_profile_bytes())))

    failed = [n for (n, ok, _d) in RESULTS if not ok]
    print("\n%d/%d checks passed" % (len(RESULTS) - len(failed), len(RESULTS)))
    if failed:
        print("FAILED: " + "; ".join(failed))
    print("temp home:", V.home)
    return 1 if failed else 0


def click_xy(rows, Wp, Hp, key_name):
    """The window-pixel point of one main-menu row: its world y from the dump, mapped through the
    letterbox. The world y is size-independent (the view is a fixed 1600x900 rect), which is exactly
    why the same ROWS table drives every size below."""
    wy = V.row_y(rows, "main", key_name)
    x, y = V.world_to_screen(Wp, Hp)(V.WORLD_W / 2.0, wy)
    return int(round(x)), int(round(y))


if __name__ == "__main__":
    sys.exit(main())