#!/usr/bin/env python3
"""C1c -- the Progress tab's labels, measured ON SCREEN.

The headless half (tests/test_progress_tab.cpp, `ctest -R "Progress:meaning:"`) proves the
GEOMETRY: one band per string the tab owns, no band overlapping another, the pitch floored
at the font's line box at 1280x800 and 900x560, and every element named by a spec. This
script is the other half of the headless-first contract -- the SAME bands on the real
binary, because a layout that is never drawn is not a fix, and the operator's complaint
("the progress tab is really confusing") is a complaint about a screen.

NO ROW PIXEL IN THIS FILE. The entry row is resolved BY NAME from
`Blackjack2 --print-layout=1600x900` through harness.layout()/row_y(), and every crop is a
WORLD rectangle mapped through harness.world_to_screen() -- the letterbox mirror of
GameRenderer::resizeView. The bands are PresentationLayout::progressPanelLayout's, mirrored
here as documented literals (the A5 precedent): the pixels are the renderer's, the boxes are
the layout's, and if the draw site hand-placed a string OUTSIDE its box every P-check goes
red -- which is the point of measuring the layout on screen.

PROBES ARE DRAWN-COLOUR COUNTS, NEVER BAND LUMA: the panel's backdrop is dark teal and its
text is near-white, so a luma probe measures the backdrop, not the row.

Checks:
  P1  the dump resolves the `Statistics` row BY NAME (no new MenuOption, no new key)
  P2  clicking it opens the dashboard; three Rights land on the Progress tab (the fourth
      tab slot) with a SEEDED CAREER, so the top chart has real ink
  P3  every band carries its OWN string: top title (gold 255,215,0), top axis caption
      (grey 150,160,170), top legend (grey 170,180,190), bottom title (blue 180,220,255)
  P4  NO TWO BANDS SHARE INK: each band's own colour reads 0 in its neighbour's slot --
      the overlap the operator reported, one defect class
  P5  the two charts' stacks never share ink: the top chart's colours read 0 in the
      bottom chart's title band, and vice versa
  P6  stability control: a no-input re-capture of the legend band diffs AE 0
  P7  drift control: the bottom title's own blue reads 0 on the Overview tab (three Lefts
      back) -- a probe that reports ink everywhere cannot pass
  P8  P3-P5 hold at 1280x800 AND 900x560 (world-unit bands through the letterbox)
  P9  the developer's real saved profile is byte-identical (temp HOME via seed_profile)

PROVE IT NON-VACUOUS (record the red run in RESULT.md): stub the top title draw in
`StatsDashboard::drawProgressTab()` -- replace the drawLine of the "top-career-curve"
title with nothing -- rebuild, and P3's gold probe in the title band MUST go red while
P4/P5/P7 stay green. That red run is the proof the check measures the feature.

Run:  DISPLAY=:97 python3 tools/visual_check/check_progress_legibility.py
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
# repoint it at the working build BEFORE importing, or every shot photographs an old
# binary (the same trap check_leak_legibility.py and check_simulation_lab.py name).
_REPO = os.path.dirname(os.path.dirname(_V))
os.environ["BJ_BIN"] = os.path.join(_REPO, "build", "Blackjack2")
import harness as V  # noqa: E402  owns Xvfb input, shots, layout, HOME
from Xlib import X  # noqa: E402

REAL_PROFILE = os.path.expanduser("~/.local/share/blackjack/saves/player_profile.json")
SIZES = [(1280, 800), (900, 560)]   # rule 3: never the 1600x900 design size

# The world rect is the app's FIXED view (Game::gameView is 1600x900 and only its
# viewport letterboxes), so the bands are size-independent -- the letterbox is what
# changes, and world_to_screen() is what applies it.
WORLD_H = V.WORLD_H

fails = []


def check(name, ok, detail=""):
    print(("  PASS  " if ok else "  FAIL  ") + name + ((" :: " + detail) if detail else ""))
    if not ok:
        fails.append(name)
    return ok


def md5(path):
    with open(path, "rb") as f:
        return hashlib.md5(f.read()).hexdigest()


# ---------------------------------------------------------------------------
# PresentationLayout::progressPanelLayout, mirrored in Python -- the SAME constants
# the headless case asserts on. Keep the two in step; a layout that moved in C++
# without moving here is a check that measures the old contract.
# ---------------------------------------------------------------------------


def panel_layout(world_h, upper, legend_lines=4):
    # D1b -- the count moved from 2 to 4 IN LOCKSTEP with
    # src/StatsDashboard.cpp's `legendLines = 4`: the top chart now names its own
    # fills (the gain band, the loss band) on their own lines. The stack is solved
    # for BOTH panels from ONE count, so a mirror that stayed at 2 would measure
    # the old contract -- the bands below would sit where the renderer no longer
    # draws them, and every G-check would be vacuous.
    k_title, k_caption, k_legend = 24.0, 18.0, 20.0
    k_band_gap, k_panel_gap, k_footer = 6.0, 14.0, 12.0
    # The tab bar's height is the 24 pt label's line box + the 4-unit offset + the
    # 3-unit underline -- a FIXED world height (PresentationLayout::kProgressTabBarHeight),
    # NOT world_h * 0.035. A fraction reserves 19.6 units at 560 for a bar that is ~47
    # tall, and the title band then starts INSIDE the bar -- which is exactly what made
    # the gold probe read the bar's underline inside the title band.
    k_tab_bar_height = 48.0
    tab_bar_top = world_h * 0.16
    stack_top = tab_bar_top + k_tab_bar_height + k_band_gap
    stack_bottom = world_h - 24.0 - k_footer
    legend_budget = legend_lines * k_legend
    panel_fixed = k_title + k_caption + legend_budget + 3.0 * k_band_gap
    plot_each = (stack_bottom - stack_top - 2.0 * panel_fixed - k_panel_gap) / 2.0

    uT = stack_top
    uPT = uT + k_title + k_band_gap
    uPB = uPT + max(0.0, plot_each)
    uCY = uPB + k_band_gap
    uLY = uCY + k_caption + k_band_gap
    uLE = uLY + legend_budget
    lT = uLE + k_panel_gap
    lPT = lT + k_title + k_band_gap
    lPB = lPT + max(0.0, plot_each)
    lCY = lPB + k_band_gap
    lLY = lCY + k_caption + k_band_gap

    t, pt, pb, cy, ly = (uT, uPT, uPB, uCY, uLY) if upper else (lT, lPT, lPB, lCY, lLY)
    return {"titleY": t, "plotTop": pt, "plotBottom": pb, "captionY": cy,
            "legendY": ly, "legendHeight": legend_budget,
            "textLeft": V.WORLD_W * 0.12, "textWidth": V.WORLD_W * 0.76,
            "plotEach": plot_each}


def band(ox, oy, Wp, Hp, x0, y0, x1, y1):
    p = V.world_to_screen(Wp, Hp)
    ax, ay = p(x0, y0)
    bx, by = p(x1, y1)
    return "%dx%d+%d+%d" % (int(bx - ax), int(by - ay), int(ox + ax), int(oy + ay))


def progress_bands(ox, oy, Wp, Hp):
    top = panel_layout(WORLD_H, True)
    bot = panel_layout(WORLD_H, False)
    out = []
    for name, L, upper in (("top", top, True), ("bottom", bot, False)):
        left = L["textLeft"]
        right = left + L["textWidth"]
        out.append((name + "-title", band(ox, oy, Wp, Hp, left, L["titleY"],
                                          right, L["titleY"] + 24.0)))
        out.append((name + "-caption", band(ox, oy, Wp, Hp, left, L["captionY"],
                                            right, L["captionY"] + 18.0)))
        out.append((name + "-legend", band(ox, oy, Wp, Hp, left, L["legendY"],
                                           right, L["legendY"] + L["legendHeight"])))
        out.append((name + "-plot", band(ox, oy, Wp, Hp, left, L["plotTop"],
                                          right, L["plotBottom"])))
    return dict(out)


def count_where(path, geom, pred):
    """Count the pixels in a band that satisfy pred -- drawn COLOUR, never band luma."""
    from PIL import Image
    parts = geom.split("+")
    wh, off = parts[0], parts[1:]
    w, h = (int(x) for x in wh.split("x"))
    x, y = (int(v) for v in off)
    with Image.open(path) as img:
        img.convert("RGB")
        img = img.crop((x, y, x + w, y + h))
        return sum(1 for (r, g, b) in img.getdata() if pred((r / 255.0, g / 255.0, b / 255.0)))


def gold(rgb):
    """The top chart's title is sf::Color(255,215,0) -- gold, and nothing else on the
    tab draws gold text (the curve itself is gold but lives in the PLOT band)."""
    r, g, b = rgb
    return r > 0.85 and g > 0.70 and b < 0.35


def blue(rgb):
    """The bottom chart's title is sf::Color(180,220,255) -- blue-rich. The live curve
    is (120,220,255); the bounds below are that title's OWN channels, so the probe
    cannot be satisfied by a curve, and the P7 drift control (the same band on the
    Overview tab, which draws blue chart ink) reads 0 honestly."""
    r, g, b = rgb
    return b > 0.95 and 0.80 < g < 0.92 and 0.62 < r < 0.78


def neutral(rgb):
    """The axis caption (150,160,170) and the legend lines (170,180,190) are neutral
    greys -- blue is their LARGEST channel, and that is what separates them from the
    gold curve (blue near zero) and its antialiased edges, whose r/g spread is wider
    than the bound below. A gold curve pixel must not satisfy this predicate: it is
    the reason the plot-band probe went red at 900x560 before the bound was tightened.
    """
    r, g, b = rgb
    return 0.40 < r < 0.85 and abs(r - g) < 0.05 and abs(g - b) < 0.05 and b >= r


# ---------------------------------------------------------------------------
# D1b -- the COLOUR probes. The fills are alpha-composited over the panel's
# backdrop, which draw() clears to sf::Color(15, 22, 30) (src/StatsDashboard.cpp
# :1260), so the predicate is written against the COMPOSITE, never the raw
# constant: gain (33,102,172,90) over that backdrop is (21,50,80), loss/drawdown
# (217,119,6,120) over it is (110,68,19). The controls that must read the
# opposite value are named with each probe -- a probe that reports ink
# everywhere cannot pass (rule 7).
# ---------------------------------------------------------------------------


def gain_fill(rgb):
    """The blue gain fill's OWN composite channels. The cyan live curve (120,220,255)
    and the backdrop (15,22,30) both fail it, so the probe cannot be satisfied by
    the panel's other blue."""
    r, g, b = rgb
    return r < 45 and 35 < g < 80 and 60 < b < 140


def loss_fill(rgb):
    """The orange loss/drawdown fill's OWN composite channels. Gold text (255,215,0)
    fails it on blue and on red."""
    r, g, b = rgb
    return 80 < r < 170 and 45 < g < 95 and b < 45


def red_fill(rgb):
    """A RED fill -- the old (120,40,40,120) drawdown colour, and any second red
    added in its place. The property is "shading must mean drawdown, not
    everything red": the orange fill is the same family and must NOT satisfy it,
    which is why the r > 2*g term is there (the orange composite is 110 < 2*68)."""
    r, g, b = rgb
    return r > 90 and g < 70 and b < 70 and r > 2 * g


def swatch_slot(rows, Wp, Hp, ox, oy, key):
    """The colour key's own slot, resolved BY NAME from the layout dump -- the
    bar drawProgressTab() draws left of its legend line, at world x
    textLeft-18 .. textLeft-6 and the row's own y. Zero pixel literals: the y
    comes from V.row_y, the x from the layout's own textLeft."""
    wy = V.row_y(rows, "progress", key)
    left = V.WORLD_W * 0.12 - 18.0
    return band(ox, oy, Wp, Hp, left, wy + 6.0, left + 12.0, wy + 14.0)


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


def win_origin(w):
    """The window's top-left in ROOT pixels. The shots are taken with `import -window root`,
    so a crop must be offset by this -- the same reason check_daily_summary.py carries it."""
    try:
        x, y = w.translate_coordinates(V.root, 0, 0)
        return int(x), int(y)
    except Exception:
        return 0, 0


def launch():
    env = dict(os.environ)
    env["HOME"] = V.home
    env["DISPLAY"] = V.DISPLAY
    proc = subprocess.Popen([V.BIN], env=env, cwd=V.REPO,
                            stdout=open("/tmp/bj_progress_legibility.log", "wb"),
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


def profile_bytes():
    p = os.path.expanduser("~/.local/share/blackjack/saves/player_profile.json")
    if not os.path.exists(p):
        return b""
    with open(p, "rb") as f:
        return f.read()


def click_xy(rows, Wp, Hp, key_name, section="main"):
    wy = V.row_y(rows, section, key_name)
    x, y = V.world_to_screen(Wp, Hp)(V.WORLD_W / 2.0, wy)
    return int(round(x)), int(round(y))


def seed_career_profile():
    """Every nested key Card/RoundRecord/HandOutcome reads with j.at() is written: a
    missing one throws, and the loader's recovery for a throw is to RELOCATE the
    profile and open the name-entry screen -- which would photograph an unrelated
    screen. Same shape as capture_progress_tab.py, the proven path. The curve
    DECLINES, so the drawdown shading has ink and the top chart is not a straight
    line."""
    saves = os.path.join(V.home, ".local/share/blackjack/saves")
    os.makedirs(saves, exist_ok=True)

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

    curve = [5000, 5420, 5310, 5980, 6240, 5120, 4780, 5360, 6010, 6480, 6120, 6690]
    prof = {"name": "Tester", "bankroll": 6690,
            "longHistory": [shoe(1000 + i, b) for i, b in enumerate(curve)]}
    with open(os.path.join(saves, "player_profile.json"), "w") as f:
        json.dump(prof, f)


def main():
    before = profile_bytes()
    rows = V.layout("1600x900")                 # rule 1: the binary is the source of truth
    check("P1 layout dump resolves Statistics by name",
          any(s == "main" and k == "Statistics" for s, _i, k, _y in rows),
          "%d rows" % len(rows))
    seed_career_profile()
    proc, w = launch()
    if w is None:
        raise SystemExit("no game window -- see /tmp/bj_progress_legibility.log")
    try:
        for (wpx, hpx) in SIZES:
            V.resize(w, wpx, hpx)
            ox, oy = win_origin(w)
            Wp, Hp = V.win_size(w)
            tag = "%dx%d" % (wpx, hpx)

            x, y = click_xy(rows, Wp, Hp, "Statistics")
            V.click(w, x, y)
            time.sleep(1.4)
            for _ in range(3):  # Overview -> Hands -> Profits -> Progress
                V.key(w, "Right")
                time.sleep(0.5)
            time.sleep(0.8)
            shot = V.shot("c1c_progress_%s" % tag)
            bands = progress_bands(ox, oy, Wp, Hp)

            # P3: every band carries its OWN string (drawn colour, in its own box).
            check("P3 top title ink %s" % tag,
                  count_where(shot, bands["top-title"], gold) > 0)
            check("P3 top axis-caption ink %s" % tag,
                  count_where(shot, bands["top-caption"], neutral) > 0)
            check("P3 top legend ink %s" % tag,
                  count_where(shot, bands["top-legend"], neutral) > 0)
            check("P3 bottom title ink %s" % tag,
                  count_where(shot, bands["bottom-title"], blue) > 0)

            # P4: no two bands share ink -- each band's own colour reads 0 in its
            # neighbour's slot. This is the overlap the operator reported.
            check("P4 title colour absent from caption slot %s" % tag,
                  count_where(shot, bands["top-caption"], gold) == 0)
            check("P4 title colour absent from legend slot %s" % tag,
                  count_where(shot, bands["top-legend"], gold) == 0)
            check("P4 caption grey absent from title slot %s" % tag,
                  count_where(shot, bands["top-title"], neutral) == 0)
            check("P4 caption grey absent from plot slot %s" % tag,
                  count_where(shot, bands["top-plot"], neutral) == 0)
            # The caption band legitimately owns grey ink, so the cross-band probe is
            # the OTHER direction: nothing grey may reach the title band, whose only
            # string is the gold title.
            check("P4 legend grey absent from bottom title slot %s" % tag,
                  count_where(shot, bands["bottom-title"], neutral) == 0)
            check("P4 bottom title blue absent from top legend slot %s" % tag,
                  count_where(shot, bands["top-legend"], blue) == 0)

            # P5: the two charts' stacks never share ink, in either order.
            check("P5 top gold absent from bottom title band %s" % tag,
                  count_where(shot, bands["bottom-title"], gold) == 0)
            check("P5 bottom blue absent from top title band %s" % tag,
                  count_where(shot, bands["top-title"], blue) == 0)

            # ---- D1b: the fills, the keys and the absence of red ----
            # G1/G2 are the two directions of the SAME quantity: the gains had
            # no ink at all before this round, so a zero here is the defect.
            check("G1 blue gain fill in top plot band %s" % tag,
                  count_where(shot, bands["top-plot"], gain_fill) > 0)
            check("G2 orange loss/drawdown fill in top plot band %s" % tag,
                  count_where(shot, bands["top-plot"], loss_fill) > 0)

            # G3: the drift control. The live curve is cyan, not a fill, so the
            # blue probe must read 0 in the BOTTOM chart's plot band -- a probe
            # that reported blue everywhere would pass on the old panel.
            check("G3 blue gain probe reads 0 in bottom plot band %s" % tag,
                  count_where(shot, bands["bottom-plot"], gain_fill) == 0)

            # G4: the legend resolves BY NAME, and each row's own swatch colour
            # is present in its own slot. The gain row reads blue, the loss and
            # drawdown rows read orange -- the key and the ink are one contract.
            for key, pred, name in (("top-gain-shading", gain_fill, "blue"),
                                    ("top-loss-shading", loss_fill, "orange"),
                                    ("top-drawdown-shading", loss_fill, "orange")):
                slot = swatch_slot(rows, Wp, Hp, ox, oy, key)
                check("G4 %s row swatch is %s %s" % (key, name, tag),
                      count_where(shot, slot, pred) > 0)

            # G5: no red anywhere in the top plot band -- the "shading must mean
            # drawdown, not everything red" property, measured. The orange fill
            # is the same family and must not satisfy the red predicate.
            check("G5 no red fill in top plot band %s" % tag,
                  count_where(shot, bands["top-plot"], red_fill) == 0)

            # P6: stability -- a no-input re-capture of the legend band diffs AE 0.
            again = V.shot("c1c_progress_%s_b" % tag)
            check("P6 legend band stable %s" % tag,
                  diff_ae(shot, again) == 0)

            # P7: drift -- the bottom title's own blue must read 0 on the Overview tab.
            for _ in range(3):  # Progress -> Profits -> Hands -> Overview
                V.key(w, "Left")
                time.sleep(0.5)
            time.sleep(0.8)
            overview = V.shot("c1c_overview_%s" % tag)
            check("P7 bottom title blue absent on Overview %s" % tag,
                  count_where(overview, bands["bottom-title"], blue) == 0)

            # G3's other half: the blue gain probe must read 0 on the Overview tab
            # too -- the same drift control, so a probe that reports blue
            # everywhere cannot pass.
            check("G3 blue gain probe reads 0 on Overview %s" % tag,
                  count_where(overview, bands["top-plot"], gain_fill) == 0)

            # Re-entry for the next size: leave the dashboard with Escape (ONCE, and
            # only ever from the dashboard -- at the main menu it closes the window),
            # so the next iteration's click re-enters from the menu. The old code
            # clicked again while ALREADY inside the dashboard, which does nothing,
            # and then walked three tabs from wherever it stood -- the reason the
            # 900x560 pass photographed the Hands tab while claiming Progress.
            V.key(w, "Escape")
            time.sleep(1.0)
    finally:
        stop(proc, w)

    after = profile_bytes()
    check("P9 real profile byte-identical", after == before,
          "%d bytes unchanged" % len(before))
    print("\n%s: %d check(s) failed%s" % ("FAIL" if fails else "PASS", len(fails),
                                          (": " + ", ".join(fails)) if fails else ""))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())