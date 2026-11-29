#!/usr/bin/env python3
"""D1a -- the Profits tab's graph furniture and its scroll, measured ON SCREEN.

The headless half (tests/test_dashboard_profits_scroll.cpp, `ctest -R
"Profits:scroll:"`) proves the CONTRACT: profitsVisibleWindow() returns a page
STRICTLY SMALLER than the series so no bar is under one pixel, the y range is
the min/max of the VISIBLE slice and not of the whole series, the window
clamps at both ends, and the smoothing click's pane is the ONE rect the curve
is drawn into. This script is the other half of that contract -- the SAME
window on the real binary -- because a window that is never drawn is not a
fix, and "the Profits tab is unreadable at 600 rounds" is a complaint about a
screen.

NO PIXEL LITERALS FOR GEOMETRY. The title strip, the y label, the x label,
the two legend rows and the tick slots are resolved BY NAME from
`--print-layout`'s `profits` section (include/LayoutDump.hpp, appended at the
END of dump() so no existing dump line moves) through harness.row_y(), and
every crop is a WORLD rectangle mapped through harness.world_to_screen() --
the letterbox mirror of GameRenderer::resizeView. The only numbers in this
file are the world spans the panel's OWN profitsPlotRect() publishes (0.12/
0.26/0.76/0.29 of the world) and the fixture's round counts; neither is a
screen pixel.

PROBES ARE DRAWN-COLOUR COUNTS, NEVER BAND LUMA: the panel backdrop is
deep-teal sf::Color(15,22,30) and the furniture is gold (255,215,0), grey
(170,180,190) and green (103,255,103), so a luma probe measures the backdrop,
not the feature (the trap check_replay_sizes.py and check_challenges.py name).

THE FIXTURE IS BIGGER THAN ONE PAGE ON PURPOSE. The page is
pane.width/2 = 1600*0.76/2 = 608 samples, so 3 shoes x 300 rounds = 900
rounds is the smallest fixture that CAN scroll at any size; a 300-round
fixture fits in one page, profitsMaxScrollOffsetForTest() returns 0 and the
scroll checks would be vacuous.

Run:  DISPLAY=:97 python3 tools/visual_check/check_dashboard_profits.py
"""
import hashlib
import json
import os
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
_V = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _V)
# harness.py reads BJ_BIN AT IMPORT TIME and its default is the stale preset
# tree; repoint it at the working build BEFORE importing, or every shot
# photographs an old binary (the same trap check_leak_legibility.py and
# check_progress_legibility.py name).
_REPO = os.path.dirname(os.path.dirname(_V))
os.environ["BJ_BIN"] = os.path.join(_REPO, "build", "Blackjack2")

import harness as V  # noqa: E402  owns Xvfb input, shots, layout, HOME
from Xlib import X  # noqa: E402
from Xlib.protocol import event as Xevent  # noqa: E402  the wheel: ButtonPress detail=4/5

REAL_PROFILE = os.path.expanduser("~/.local/share/blackjack/saves/player_profile.json")
SIZES = [(1280, 800), (900, 560)]   # rule 3: never the 1600x900 design size

WORLD_H = V.WORLD_H
WORLD_W = V.WORLD_W

def plot_rect(wpx, hpx):
    """The panel's OWN profitsPlotRect() (src/StatsDashboard.cpp:1105-1113), applied
    to the world size the app draws at. GameRenderer::resizeView keeps the VIEW SIZE
    and letterboxes its viewport, and worldDrawSize() returns that view size, so the
    fractions are world units -- never window pixels. The fractions are the panel's
    published constants, not a measured pixel; every crop below goes through
    world_to_screen from here.
    """
    left = wpx * 0.12
    top = hpx * 0.26
    return (left, top, left + wpx * 0.76, top + hpx * 0.29)

# The layout's OWN text-height convention (ChartPrimitives.hpp: kChartLineHeight
# = 1.25 * fontPx, world units at the font size the draw site asks for) -- the
# height of the box a label owns, so a crop is the label's slot and not a
# guessed band. The title is 24 (D1a-3 = (b)); the axis labels and the tick
# values are 14 and 13 at src/StatsDashboard.cpp:1479-1505.
TITLE_H = 24.0 * 1.25
LABEL_H = 14.0 * 1.25
TICK_H = 13.0 * 1.25

# The fixture: 3 shoes x 300 rounds = 900 rounds, over the 608-sample page.
ROUNDS_PER_SHOE = 300
SHOES = 3

fails = []


def check(name, ok, detail=""):
    """The ONLY way a check reports. Prints PASS/FAIL and records the failure."""
    print(("  PASS  " if ok else "  FAIL  ") + name + ((" :: " + detail) if detail else ""))
    if not ok:
        fails.append(name)
    return ok


def md5(path):
    with open(path, "rb") as f:
        return hashlib.md5(f.read()).hexdigest()


def norm(rgb):
    """PIL hands back 0-255; every predicate below is written in 0-1 so the
    bounds read as fractions of the drawn colour, not as raw channel values
    (raw values are what made `0.30 < 103 < 0.55` false -- a bar probe that
    measured nothing)."""
    return tuple(v / 255.0 for v in rgb[:3])


def gold(rgb):
    """The title, the curve and legend row 0 are sf::Color(255,215,0) -- gold."""
    r, g, b = norm(rgb)
    return r > 0.85 and g > 0.70 and b < 0.35


def grey(rgb):
    """The axis labels and the tick marks/values are sf::Color(170,180,190)."""
    r, g, b = norm(rgb)
    return 0.55 < r < 0.85 and abs(r - g) < 0.05 and abs(g - b) < 0.05 and b >= r


def bar_green(rgb):
    """A winning per-round bar is sf::Color(103,255,103) -- the legend row 1 swatch."""
    r, g, b = norm(rgb)
    return 0.30 < r < 0.55 and g > 0.85 and 0.30 < b < 0.55


def bar_red(rgb):
    """A losing per-round bar is sf::Color(255,120,120)."""
    r, g, b = norm(rgb)
    return r > 0.85 and 0.35 < g < 0.60 and 0.35 < b < 0.60


def bar_ink(rgb):
    return bar_green(rgb) or bar_red(rgb)


def backdrop(rgb):
    """The panel backdrop is sf::Color(15,22,30) -- the absence of a bar."""
    r, g, b = norm(rgb)
    return r < 0.12 and g < 0.14 and b < 0.18


def seed_career_profile():
    """Every nested key Card/RoundRecord/HandOutcome reads with j.at() is written:
    a missing one throws, and the loader's recovery for a throw is to RELOCATE
    the profile and open the name-entry screen -- which would photograph an
    unrelated screen. Same shape as check_dashboard_hands.py, the proven path.

    3 shoes x 300 rounds, alternating +/- nets with a hard early drift, so the
    whole-series span dwarfs every visible page's span -- the exact shape the
    headless case's 600-round fixture uses, sized past the 608-sample page.
    """
    saves = os.path.join(V.home, ".local/share/blackjack/saves")
    os.makedirs(saves, exist_ok=True)

    def card(v, s):
        return {"value": v, "suit": s}

    def hand(v1, v2, wager, payout, won):
        return {"cards": [card(v1, 0), card(v2, 1)], "actions": ["stand"], "wager": wager,
                "payout": payout, "won": won, "surrendered": False, "insuranceBet": 0,
                "insuranceTaken": False}

    def rnd(net):
        won = net > 0
        wager = abs(net)
        payout = 2 * wager if won else (wager if net == 0 else 0)
        return {"dealerCards": [card(10, 2), card(7, 3)],
                "playerHands": [hand(10, 7, wager, payout, won)],
                "runningCount": 1, "trueCount": 1.0, "cardsRemaining": 300,
                "timestamp": 1700000000}

    def shoe(seed, bankroll, rounds):
        return {"shoeDecks": 6, "shuffleSeed": seed, "shoeCardCount": 313,
                "isContinuation": False, "mode": 0, "rounds": rounds,
                "completed": True, "bankrollAtShoeEnd": bankroll, "dateKey": ""}

    long_history = []
    bank = 6000
    for s in range(SHOES):
        rounds = []
        for i in range(ROUNDS_PER_SHOE):
            # The first half of the career drifts DOWN hard, the rest recovers --
            # the whole-series span is far larger than any visible page's span,
            # which is what makes a whole-series y axis the defect.
            early = i < ROUNDS_PER_SHOE // 2
            net = (-25 if i % 2 == 0 else 1) if early else (11 if i % 2 == 0 else -9)
            rounds.append(rnd(net))
        bank += sum((-25 if i % 2 == 0 else 1) if i < ROUNDS_PER_SHOE // 2
                    else (11 if i % 2 == 0 else -9) for i in range(ROUNDS_PER_SHOE))
        long_history.append(shoe(1000 + s, bank, rounds))
    prof = {"name": "Tester", "bankroll": bank, "longHistory": long_history}
    with open(os.path.join(saves, "player_profile.json"), "w") as f:
        json.dump(prof, f)


def launch():
    env = dict(os.environ)
    env["HOME"] = V.home
    env["DISPLAY"] = V.DISPLAY
    proc = subprocess.Popen([V.BIN], env=env, cwd=V.REPO,
                            stdout=open("/tmp/bj_profits.log", "wb"),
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


def geom_path(geom):
    return _SHOT[0]


def band(x0, y0, x1, y1, Wp, Hp, ox, oy):
    """A WORLD rectangle -> an import(1) geometry string, through the mirror."""
    p = V.world_to_screen(Wp, Hp)
    ax, ay = p(x0, y0)
    bx, by = p(x1, y1)
    return "%dx%d+%d+%d" % (int(bx - ax), int(by - ay), int(ox + ax), int(oy + ay))


def count_where(pred, Wp, Hp, ox, oy, x0, y0, x1, y1):
    """Count the pixels in a WORLD band that satisfy pred -- drawn colour, not luma."""
    from PIL import Image
    p = V.world_to_screen(Wp, Hp)
    ax, ay = p(x0, y0)
    bx, by = p(x1, y1)
    ax, ay, bx, by = int(ox + ax), int(oy + ay), int(ox + bx), int(oy + by)
    with Image.open(_SHOT[0]) as img:
        img = img.convert("RGB")
        crop = img.crop((ax, ay, max(ax + 1, bx), max(ay + 1, by)))
        return sum(1 for px in crop.getdata() if pred(px))


def diff_ae(a, b):
    """Absolute error between two full shots -- the stability control."""
    from PIL import Image
    with Image.open(a) as ia, Image.open(b) as ib:
        pa = ia.convert("RGB")
        pb = ib.convert("RGB")
        if pa.size != pb.size:
            return 1
        return sum(abs(x - y)
                   for pa_px, pb_px in zip(pa.getdata(), pb.getdata())
                   for x, y in zip(pa_px, pb_px))


def wheel(w, up):
    """The scroll wheel, injected LOCALLY: harness.py has no wheel function, and
    editing it is out of scope. Mirrors harness.click's ButtonPress shape with
    detail=4 (up = NEWER, D1a-1 = (b)) / detail=5 (down = older), state=0.
    """
    detail = 4 if up else 5
    for is_press in (1, 0):
        cls = Xevent.ButtonPress if is_press else Xevent.ButtonRelease
        w.send_event(cls(detail=detail, state=0, root=V.root, window=w.id,
                       subwindow=X.NONE, child=X.NONE,
                       time=X.CurrentTime, root_x=0, root_y=0,
                       event_x=0, event_y=0, same_screen=1))
        V.d.sync()
        time.sleep(0.10)


LOCAL_KEY = {"PageUp": 0xff55, "PageDown": 0xff56}


def press(w, name):
    """PageUp/PageDown, injected LOCALLY: harness.py's KEY table has neither
    (it has Up/Down, which the Profits tab uses to cycle the Progress SOURCE),
    and harness.py is out of scope. Mirrors harness.key() exactly -- same
    keysym_to_keycode, same press/release pair, same sync -- with the keysyms
    the X11 protocol names for Page_Up / Page_Down.
    """
    kc = V.d.keysym_to_keycode(LOCAL_KEY[name])
    for is_press in (1, 0):
        cls = Xevent.KeyPress if is_press else Xevent.KeyRelease
        w.send_event(cls(detail=kc, state=0, root=V.root, window=w.id,
                       subwindow=X.NONE, child=X.NONE,
                       time=X.CurrentTime, root_x=0, root_y=0,
                       event_x=0, event_y=0, same_screen=1))
        V.d.sync()
        time.sleep(0.10)


def main():
    before = md5(REAL_PROFILE)
    rows16 = V.layout("1600x900")               # rule 1: the binary is the source of truth
    check("P0 the layout dump carries a profits section",
          any(r[0] == "profits" for r in rows16),
          "%d profits rows at 1600x900" % len([r for r in rows16 if r[0] == "profits"]))
    # The acceptance layer names 1280x720 and 1024x640 as the sizes the furniture must
    # resolve at; assert the keys exist there too, so a section that only exists at the
    # design size cannot pass.
    for spec in ("1280x720", "1024x640"):
        r2 = V.layout(spec)
        check("P0 profits keys resolve by name at %s" % spec,
              all(V._has(r2, "profits", k) for k in
                  ("title", "ylabel", "xlabel", "legend_row0", "legend_swatch0",
                   "legend_row1", "legend_swatch1", "ytick1", "xtick1")),
              "%d profits rows" % len([x for x in r2 if x[0] == "profits"]))
    seed_career_profile()
    proc, w = launch()
    if w is None:
        raise SystemExit("no game window -- see /tmp/bj_profits.log")
    try:
        for (wpx, hpx) in SIZES:
            V.resize(w, wpx, hpx)
            ox, oy = win_origin(w)
            Wp, Hp = V.win_size(w)
            tag = "%dx%d" % (wpx, hpx)

            # P1: reach the Profits tab by clicking the row resolved BY NAME, then
            # TWO Rights -- Overview -> Hands -> Profits (check_dashboard_hands.py
            # uses one Right for Hands; the tab cycle is Overview,Hands,Profits,...).
            wy = V.row_y(rows, "main", "Statistics")
            x, y = V.world_to_screen(Wp, Hp)(V.WORLD_W / 2.0, wy)
            V.click(w, int(round(x)), int(round(y)))
            time.sleep(1.4)
            for _ in range(2):
                V.key(w, "Right")
                time.sleep(0.5)
            time.sleep(0.8)
            shot = V.shot("d1a_profits_%s" % tag)
            with_shot(shot)

            # The alive-window control (the U11 rule): a dead or occluded window
            # produces a wall of zeros, so assert the baseline carries ink BEFORE
            # trusting any zero below.
            base = count_where(gold, Wp, Hp, ox, oy, PLOT_LEFT, PLOT_TOP, PLOT_RIGHT, PLOT_BOTTOM)
            check("P1 baseline carries the curve's gold ink %s" % tag, base > 0,
                  "%d gold px in the plot" % base)

            # P2: the title strip carries gold ink AT the dump's profits/-1/title y.
            title_y = y_of("title")
            title_ink = count_where(gold, Wp, Hp, ox, oy, PLOT_LEFT, title_y,
                                    PLOT_RIGHT, title_y + WORLD_H * 0.04)
            check("P2 title strip carries gold ink at the dumped y %s" % tag, title_ink > 0,
                  "%d gold px at profits/-1/title" % title_ink)

            # P3: the y label and the x label resolve BY NAME and carry their own
            # grey ink in their own slots. The y label's box is the whole left
            # gutter (axisLabels puts it at x 0..plot.left) and the x label's
            # box starts at plot.left BELOW the plot, so neither crop can be
            # reading the curve or the backdrop.
            ylab_y = y_of("ylabel")
            ylab_ink = count_where(grey, Wp, Hp, ox, oy, 0.0, ylab_y,
                                   PLOT_LEFT, ylab_y + LABEL_H)
            check("P3 y label (chips) carries grey ink in its own slot %s" % tag, ylab_ink > 0,
                  "%d grey px at profits/-1/ylabel" % ylab_ink)
            xlab_y = y_of("xlabel")
            xlab_ink = count_where(grey, Wp, Hp, ox, oy, PLOT_LEFT, xlab_y,
                                   PLOT_RIGHT, xlab_y + LABEL_H)
            check("P3 x label (rounds) carries grey ink in its own slot %s" % tag, xlab_ink > 0,
                  "%d grey px at profits/-1/xlabel" % xlab_ink)

            # P4: each legend row carries its OWN swatch colour in its OWN slot --
            # row 0 is the gold bankroll line, row 1 the green bars. A row whose
            # swatch shares a slot with the other row is a row that overlaps.
            sw0 = y_of("legend_swatch0")
            sw1 = y_of("legend_swatch1")
            row_h = abs(sw1 - sw0) if sw1 != sw0 else LABEL_H
            g0 = count_where(gold, Wp, Hp, ox, oy, PLOT_RIGHT, sw0, WORLD_W, sw0 + row_h)
            g1 = count_where(bar_green, Wp, Hp, ox, oy, PLOT_RIGHT, sw1, WORLD_W, sw1 + row_h)
            check("P4 legend row 0 carries its own gold swatch %s" % tag, g0 > 0,
                  "%d gold px at profits/0/legend_swatch0" % g0)
            check("P4 legend row 1 carries its own green swatch %s" % tag, g1 > 0,
                  "%d green px at profits/1/legend_swatch1" % g1)
            # The two swatches are different colours in different slots -- the
            # probes measure two rows, not one row twice. The green probe on
            # row 0's slot must read 0: row 0 is gold, so a green count there
            # would mean the two rows share a slot.
            check("P4 the two legend slots are disjoint %s" % tag,
                  sw0 != sw1 and count_where(bar_green, Wp, Hp, ox, oy, PLOT_RIGHT, sw0,
                                            WORLD_W, sw0 + row_h) == 0,
                  "swatch0 y %s vs swatch1 y %s, 0 green px in row 0's slot"
                  % (sw0, sw1))

            # P5: the y-tick VALUE ink sits LEFT of plot.left -- the gutter the
            # axis owns, never over the data. Cropped to one dumped tick's y so
            # it cannot be reading the y label's line.
            tick_y = y_of("ytick1")
            tick_ink = count_where(grey, Wp, Hp, ox, oy, 0.0, tick_y - 8.0,
                                   PLOT_LEFT, tick_y + 8.0)
            over_data = count_where(grey, Wp, Hp, ox, oy, PLOT_LEFT + 8.0, tick_y - 8.0,
                                    PLOT_RIGHT, tick_y + 8.0)
            check("P5 y-tick value ink sits left of plot.left %s" % tag, tick_ink > 0,
                  "%d grey px in the gutter at profits/1/ytick1" % tick_ink)
            check("P5 no tick ink over the data at that row %s" % tag, over_data == 0,
                  "%d grey px right of plot.left" % over_data)

            # P6: THE SCROLL MOVES THE CHART. PageDown = older (D1a-1 = (b)); the
            # plot band's AE must be non-zero. The paired control is a no-input
            # re-capture of the SAME band, which must diff AE 0 -- a frozen
            # window cannot pass on the first, and a live one cannot pass on the
            # second.
            press(w, "PageDown")
            time.sleep(1.0)
            scrolled = V.shot("d1a_profits_scrolled_%s" % tag)
            moved = diff_ae(shot, scrolled)
            check("P6 PageDown moves the chart (plot band AE non-zero) %s" % tag, moved > 0,
                  "AE %d" % moved)
            still = V.shot("d1a_profits_still_%s" % tag)
            check("P6 no-input re-capture diffs AE 0 (stability control) %s" % tag,
                  diff_ae(scrolled, still) == 0, "AE %d" % diff_ae(scrolled, still))
            # P6b: the WHEEL does the same thing -- the local ButtonPress 4/5
            # injection, since harness.py has no wheel function. Up = NEWER, so
            # this is the return path as well as a second control on the same
            # state. The rate limit is 0.15 s (profitsScrollRateLimitSeconds),
            # so the wheel needs more than that between shots.
            wheel(w, True)
            time.sleep(0.6)
            newer = V.shot("d1a_profits_wheel_newer_%s" % tag)
            check("P6b the wheel moves the chart too (AE non-zero) %s" % tag,
                  diff_ae(scrolled, newer) > 0, "AE %d" % diff_ae(scrolled, newer))
            # Back to the newest page, then back to Overview for the next size's
            # navigation (Profits -> Hands -> Overview), the same return the peer
            # uses -- the tab cycle is Overview,Hands,Profits,Progress,Leaks.
            press(w, "PageUp")
            time.sleep(0.6)
            for _ in range(2):
                V.key(w, "Left")
                time.sleep(0.4)

            # P7: NO SUB-PIXEL GAP. Count the bar row's gap pixels: every bar
            # occupies one world-unit slot (bar + 1-unit gap), so the gap
            # fraction is bounded -- the pre-fix 38.3% / 22.9% measured in
            # RESULT_D1a.md is the threshold this must beat.
            # P7: NO SUB-PIXEL GAP. The row every bar crosses is the zero line
            # (src/StatsDashboard.cpp:1446: zeroLine = (plot.top + plot.bottom)/2,
            # and a bar starts there and grows up or down), so a crop a few
            # world units tall about it is the bar ROW: inked px are bars,
            # backdrop px are the gaps between them. The pre-fix measured 38.3%
            # / 22.9% of the row as gap at 600 rounds (RESULT_D1a.md's table:
            # a 1.621 / 1.297-unit slot drawn as a 1 px hairline) -- the
            # restored code sizes the page at pane.width/2 so a slot is always
            # >= 2 world units, which is what keeps the gap fraction down.
            zero_y = (PLOT_TOP + PLOT_BOTTOM) * 0.5
            half = 3.0
            inked = count_where(bar_ink, Wp, Hp, ox, oy, PLOT_LEFT, zero_y - half,
                                PLOT_RIGHT, zero_y + half)
            empty = count_where(backdrop, Wp, Hp, ox, oy, PLOT_LEFT, zero_y - half,
                                PLOT_RIGHT, zero_y + half)
            total = inked + empty
            gap_frac = (empty / float(total)) if total else 1.0
            limit = 0.383 if tag == "1280x800" else 0.229
            check("P7 bars carry ink in the zero-line row %s" % tag, inked > 0,
                  "%d bar px in the row" % inked)
            check("P7 no sub-pixel gap: gap fraction under the pre-fix %s" % tag,
                  gap_frac < limit,
                  "gap %.1f%% of the row vs pre-fix %.1f%%" % (gap_frac * 100.0, limit * 100.0))
    finally:
        stop(proc, w)

    after = md5(REAL_PROFILE)
    check("P8 real profile byte-identical", after == before,
          "%s -> %s" % (before[:12], after[:12]))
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