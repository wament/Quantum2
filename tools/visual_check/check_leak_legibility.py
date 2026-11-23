#!/usr/bin/env python3
"""C1a -- the Leaks tab's world-unit layout, measured ON SCREEN.

The headless half (tests/test_leak_report.cpp, `ctest -R "Leaks:legibility:"`) proves the
GEOMETRY: one band per string the panel owns, no band overlapping another, the row pitch
floored at the font's line box at 1280x720 and 1024x640. This script is the other half of
the headless-first contract -- the same bands, photographed on the real binary, because a
layout that is never drawn is not a fix. Both halves ship; neither papers over the other.

NO ROW PIXEL IN THIS FILE. The entry row is resolved BY NAME from
`Blackjack2 --print-layout=1600x900` through harness.layout()/row_y(), and every crop is a
WORLD rectangle mapped through harness.world_to_screen() -- the letterbox mirror of
GameRenderer::resizeView. The panel's own bands are the fractions PresentationLayout's
leakLayout() derives (the same constants the headless test asserts on), never a remembered
pixel. Measured at 1280x800 and 900x560 -- a 1600x900-only verification verifies nothing.

PROBES ARE DRAWN-COLOUR COUNTS, NEVER BAND LUMA (the trap check_simulation_lab.py names):
the panel's backdrop is dark teal and its text is near-white, so a luma probe measures the
backdrop, not the row.

Checks:
  L1  the dump resolves the `Statistics` row BY NAME (no new MenuOption, no new key)
  L2  clicking it opens the dashboard; four Rights land on the Leaks tab (the appended
      index) -- the fifth tab slot and the honesty band carry ink
  L3  every band carries its OWN string: title (orange), mode line (gold), honesty label
      (grey), headline (salmon), ranked rows (salmon/cream) -- each band's own colour > 0
  L4  NO TWO BANDS SHARE INK: each band's own colour reads 0 in its neighbour's slot,
      and the header stack reads 0 in the tab bar's slot -- the collision the hand-placed
      h*0.155 / h*0.185 / h*0.225 stack had
  L5  an over-long row is TRUNCATED WITH THE MARKER: its ink stops inside its band, and
      the tail of that ink is three dots (three column-runs), not a row drawn over its
      neighbour
  L6  stability control: a no-input re-capture of the row band diffs AE 0
  L7  drift control: the same row band on the Overview tab reads 0 of the row colour --
      a probe that reports ink everywhere cannot pass
  L8  L3-L5 hold at 1280x800 AND 900x560 (world-unit bands through the letterbox)
  L9  the developer's real saved profile is byte-identical (temp HOME via seed_profile)

PROVE IT NON-VACUOUS (record the red run in RESULT.md): stub
`StatsDashboard::leakRows()` to return `{}` in src/StatsDashboard.cpp, rebuild, and L3's
row-band check, L4's neighbour check and L5's marker check go RED while L1/L2/L6/L7/L9
stay green -- the probes measure the rows, not the panel's backdrop. Restore it and the
whole thing is green again.

Run: DISPLAY=:97 python3 tools/visual_check/check_leak_legibility.py
ONE script at a time on :97 (every shot is the ROOT window); never press Escape at the
main menu -- it closes the window.
"""
import os
import subprocess
import sys
import time

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
# harness.py reads BJ_BIN AT IMPORT TIME and its default is the stale preset tree;
# repoint it at the working build BEFORE importing, or every shot photographs an old
# binary (the same trap check_simulation_lab.py names).
os.environ["BJ_BIN"] = os.path.join(REPO, "build", "Blackjack2")

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import harness as V  # noqa: E402
from Xlib import X, display  # noqa: E402

LOG = "/tmp/bj_run_leak_legibility.log"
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
    ca, cb = crop(a, geom, "/tmp/ll_a.png"), crop(b, geom, "/tmp/ll_b.png")
    out, _rc = sh(["compare", "-metric", "AE", ca, cb, "null:"])
    digits = ""
    for ch in out.strip():
        if ch.isdigit():
            digits += ch
        else:
            break
    return int(digits) if digits else -1


def win_origin(w):
    try:
        x, y = w.translate_coordinates(V.root, 0, 0)
        return int(x), int(y)
    except Exception:
        return 0, 0


# ---------------------------------------------------------------------------
# The panel's bands, in WORLD units -- the fractions PresentationLayout's leakLayout()
# derives at the 1600x900 design world (the view is a fixed 1600x900 rect, so these are
# size-independent; only the letterbox changes). Read off the draw site, never a screenshot.
# ---------------------------------------------------------------------------


def band(ox, oy, Wp, Hp, x0, y0, x1, y1):
    p = V.world_to_screen(Wp, Hp)
    ax, ay = p(x0, y0)
    bx, by = p(x1, y1)
    return "%dx%d+%d+%d" % (int(bx - ax), int(by - ay), int(ox + ax), int(oy + ay))


def world_frac_x(f):
    return V.WORLD_W * f


def leak_layout(world_h, row_count):
    """PresentationLayout::leakLayout's constants, mirrored in Python -- the A5
    precedent (a check that mirrors a layout's fractions as documented literals so
    the two must move together). The bands below are the LAYOUT's contract; the
    pixels are the RENDERER's. If the draw site still hand-places its header stack
    at h*0.155 / h*0.185 / h*0.225, the ink lands OUTSIDE these bands and every
    L3/L4 check goes red -- which is the point of measuring the layout on screen.
    The world rect is the app's fixed 1600x900 view, so these are size-independent;
    only the letterbox changes, and world_to_screen() is what applies it."""
    H = world_h
    title_y = max(H * 0.06, H * 0.16 - 41.0 - 12.0)
    tab_top, tab_h = H * 0.16, H * 0.035
    mode_y = max(H * 0.215, tab_top + tab_h + 21.0)
    honest_y = mode_y + 26.0
    head_y = honest_y + 26.0
    rows_top = H * 0.32
    rows_bottom = min(H * 0.88, H - 24.0 - 12.0 - 18.0)
    start = max(rows_top, head_y + 30.0 + 21.0)
    space = max(0.0, rows_bottom - start)
    n = max(0, row_count)
    if n == 0 or space <= 0.0:
        pitch, visible = 22.0, 0
    else:
        pitch = max(22.0, space / n)
        pitch = min(pitch, space)
        visible = max(1, int(space / pitch + 0.0001))
    return {"titleY": title_y, "tabTop": tab_top, "tabH": tab_h, "modeY": mode_y,
            "honestY": honest_y, "headY": head_y, "startRowY": start, "pitch": pitch,
            "visibleRows": visible, "rowBandBottom": rows_bottom,
            "overflowY": rows_bottom + 12.0,
            "bandLeft": V.WORLD_W * 0.16, "bandWidth": V.WORLD_W * 0.68}


def leak_bands(ox, oy, Wp, Hp, row_count):
    L = leak_layout(V.WORLD_H, row_count)
    left, right = L["bandLeft"], L["bandLeft"] + L["bandWidth"]
    out = [
        ("title", band(ox, oy, Wp, Hp, 0.0, L["titleY"], V.WORLD_W, L["titleY"] + 41.0)),
        ("tabbar", band(ox, oy, Wp, Hp, 0.0, L["tabTop"], V.WORLD_W, L["tabTop"] + L["tabH"])),
        ("mode", band(ox, oy, Wp, Hp, left, L["modeY"], right, L["modeY"] + 21.0)),
        ("honesty", band(ox, oy, Wp, Hp, left, L["honestY"], right, L["honestY"] + 21.0)),
        ("headline", band(ox, oy, Wp, Hp, left, L["headY"], right, L["headY"] + 30.0)),
        ("overflow", band(ox, oy, Wp, Hp, left, L["overflowY"], right, L["overflowY"] + 18.0)),
    ]
    for i in range(min(L["visibleRows"], row_count)):
        y = L["startRowY"] + i * L["pitch"]
        out.append(("row%d" % i, band(ox, oy, Wp, Hp, left, y, right, y + 21.0)))
    return out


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


def orange(rgb):
    """The panel title is sf::Color(255,150,90) -- red-rich, green-mid, blue-poor."""
    r, g, b = rgb
    return r > 0.85 and 0.45 < g < 0.72 and b < 0.50


def gold(rgb):
    """The mode line is sf::Color(255,215,0); the tab bar's underline is gold too,
    which is exactly why the tab-bar band is a SEPARATE probe (L4d)."""
    r, g, b = rgb
    return r > 0.85 and g > 0.70 and b < 0.35


def grey(rgb):
    """The honesty label is sf::Color(170,180,190) and the ranked rows are
    sf::Color(220,200,190): NEAR-WHITE AND NEUTRAL glyph pixels. The neutral bound
    is what separates them from the salmon headline (255,120,120), whose luma is
    also above 0.6 -- a luma probe alone cannot tell the two apart."""
    r, g, b = rgb
    return (r + g + b) / 3.0 > 0.55 and (max(r, g, b) - min(r, g, b)) < 0.25


def row_runs(path, geom, pred):
    """(runs, largest gap between runs, ink count) of the INK ROWS inside a band.
    Two features that share ink read 1 run; bands that are laid out apart read
    >= 2 runs with a gap of whitespace between them. This is the on-screen half
    of "no two bands share ink" -- the vertical direction, where the panel's
    bands are stacked and a hand-placed header stack collided."""
    from PIL import Image
    parts = geom.split("+")
    wh, off = parts[0], parts[1:]
    w, h = (int(x) for x in wh.split("x"))
    x, y = (int(v) for v in off)
    with Image.open(path) as img:
        img.convert("RGB")
        img = img.crop((x, y, x + w, y + h))
        rows = [False] * h
        n = 0
        for yy in range(h):
            for xx in range(w):
                if pred(img.getpixel((xx, yy))):
                    rows[yy] = True
                    n += 1
        if n == 0:
            return (0, 0, 0)
        inked = [yy for yy in range(h) if rows[yy]]
        runs, biggest = 1, 0
        for a, b in zip(inked, inked[1:]):
            if b > a + 1:
                runs += 1
                biggest = max(biggest, b - a - 1)
        return (runs, biggest, n)


def salmon(rgb):
    """The headline and the first ranked row are sf::Color(255,120,120)."""
    r, g, b = rgb
    return r > 0.85 and 0.35 < g < 0.60 and 0.35 < b < 0.60


def ink_extent(path, geom, pred):
    """The leftmost and rightmost ink COLUMN inside a band, in band-local pixels,
    plus the ink count. This is what measures a truncation: a row drawn past its
    band has ink at the band's right edge; a truncated one stops inside it."""
    from PIL import Image
    parts = geom.split("+")
    wh, off = parts[0], parts[1:]
    w, h = (int(x) for x in wh.split("x"))
    x, y = (int(v) for v in off)
    with Image.open(path) as img:
        img.convert("RGB")
        img = img.crop((x, y, x + w, y + h))
        cols = [False] * w
        n = 0
        for yy in range(h):
            for xx in range(w):
                if pred(img.getpixel((xx, yy))):
                    cols[xx] = True
                    n += 1
        if not n:
            return (-1, -1, 0)
        lo = cols.index(True)
        hi = len(cols) - 1 - cols[::-1].index(True)
        return (lo, hi, n)


def dot_runs(path, geom, pred, tail_px):
    """Count the separate ink column-RUNS in the rightmost tail_px columns of a band.
    The truncation marker is three periods -- three runs with gaps between them --
    and it is the LAST thing drawn on a cut row, so a cut row reads 3 here while
    an uncut row (letters running to the band edge) or an empty band does not."""
    from PIL import Image
    parts = geom.split("+")
    wh, off = parts[0], parts[1:]
    w, h = (int(x) for x in wh.split("x"))
    x, y = (int(v) for v in off)
    with Image.open(path) as img:
        img.convert("RGB")
        img = img.crop((x, y, x + w, y + h))
        cols = [False] * w
        for yy in range(h):
            for xx in range(w):
                if cols[xx] or pred(img.getpixel((xx, yy))):
                    cols[xx] = True
        inked = [xx for xx in range(w) if cols[xx]]
        if not inked:
            return 0
        start = max(inked[0], inked[-1] - tail_px + 1)
        runs = 0
        prev = False
        for xx in range(start, inked[-1] + 1):
            cur = cols[xx]
            runs += 1 if (cur and not prev) else 0
            prev = cur
        return runs


def launch(extra_args=()):
    env = dict(os.environ)
    env["HOME"] = V.home
    env["DISPLAY"] = V.DISPLAY
    proc = subprocess.Popen([V.BIN] + list(extra_args), env=env, cwd=V.REPO,
                            stdout=open(LOG, "wb"), stderr=subprocess.STDOUT)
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


def seed_history():
    """A seeded profile whose career prices TWO real leaks, one of them deliberately
    over-long, so the panel has rows to lay out AND a row to truncate.

    The first shoe is the fixture check_leak_report.py carries: a Regular shoe whose
    only hand is hard 16 (9c + 7d) against a 10, HIT when the rules-aware advisor says
    stand -- 16 vs 10 is the genuine near-zero pair (0.000604/unit), so at $100 it is a
    real $0.06 leak above the one-cent suppression floor. A second shoe is tagged
    DailyChallenge: the career ledger must NOT price it (rule 4).

    The third shoe is the layout fixture: the same 16 vs 10 deviation at a wager big
    enough that formatLeakRows() emits a row wider than the panel's band -- the row
    that must be CUT WITH THE MARKER rather than drawn over its neighbour. This is
    presentation only: the row's bytes come from formatLeakRows(), which this round
    does not touch (C1b owns the data).
    """
    import json
    saves = os.path.join(V.home, ".local/share/blackjack/saves")
    os.makedirs(saves, exist_ok=True)

    def cards(vals_suits):
        suits = {"C": 3, "D": 2, "H": 1, "S": 0}
        return [{"value": v, "suit": suits[s]} for (v, s) in vals_suits]

    def shoe(mode, wager):
        return {"rounds": [{"dealerCards": cards([(10, "H")]),
                            "playerHands": [{"cards": cards([(9, "C"), (7, "D")]),
                                            "actions": ["H"],
                                            "wager": wager, "payout": 0, "won": False,
                                            "surrendered": False, "insuranceBet": 0,
                                            "insuranceTaken": False, "playerName": "Tester"}],
                            "runningCount": 0, "trueCount": 0.0, "cardsRemaining": 300,
                            "timestamp": 1}],
                "shoeDecks": 6, "shuffleSeed": 7, "shoeCardCount": 312,
                "isContinuation": False, "mode": mode, "completed": True,
                "bankrollAtShoeEnd": 5000, "dateKey": ""}

    # The third shoe is the layout fixture: a SPLIT pair (8c + 8s against a 10, stood
    # instead of split) played out over many hands, so formatLeakRows() emits its
    # "pair 8,8 ... N plays" tail -- a row wider than the panel's band, which must
    # be CUT WITH THE MARKER rather than drawn over its neighbour. The row's bytes
    # come from formatLeakRows(), which this round does not touch.
    profile = {"name": "Tester", "bankroll": 5000,
               "longHistory": [shoe(0, 100), shoe(1, 100), pair_shoe(100, 12)]}
    with open(os.path.join(saves, "player_profile.json"), "w") as f:
        json.dump(profile, f)


w_global = None


def main():
    V.seed_profile()
    seed_history()
    real_before = profile_bytes()

    ROWS = V.layout("1600x900")
    keys = [k for (s, _i, k, _y) in ROWS if s == "main"]
    check("L1 the dump resolves the Statistics row by name", "Statistics" in keys,
          "%d main rows: %s" % (len(keys), ",".join(keys)))
    if "Statistics" not in keys:
        print("\n0/%d checks passed" % len(RESULTS))
        return 1

    proc, w = launch()
    if not w:
        check("menu window", False, "no window -- see " + LOG)
        return 1
    w_global = w
    ox, oy = win_origin(w)
    Wp, Hp = V.win_size(w)

    try:
        for tag, (Wp, Hp) in (("1600x900", (1600, 900)), ("1280x800", (1280, 800)),
                              ("900x560", (900, 560))):
            V.resize(w, Wp, Hp)
            ox, oy = win_origin(w)
            bands = dict((n, g) for (n, g) in leak_bands(ox, oy, Wp, Hp))

            # ---- L1/L2: reach the panel from the row the dump NAMES, then Right x4 --
            menu = V.shot("ll_%s_menu" % tag)
            V.click(w, *click_xy(ROWS, Wp, Hp, "Statistics"))
            time.sleep(1.2)
            overview = V.shot("ll_%s_overview" % tag)
            for _ in range(4):  # the appended tab's index: Overview -> ... -> Leaks
                V.key(w, "Right")
                time.sleep(0.25)
            time.sleep(0.8)
            leaks = V.shot("ll_%s_leaks" % tag)
            again = V.shot("ll_%s_leaks_recapture" % tag)

            check("L2.%s the fifth tab slot has ink (the appended tab is on screen)" % tag,
                  count_where(leaks, bands["tabbar"], gold) > 0,
                  "tab-bar band gold=%d" % count_where(leaks, bands["tabbar"], gold))
            check("L2.%s the honesty band has ink (this IS the Leaks tab)" % tag,
                  count_where(leaks, bands["honesty"], grey) > 0,
                  "honesty band grey=%d" % count_where(leaks, bands["honesty"], grey))

            # ---- L3: every band carries its OWN string ------------------------------
            counts = {
                "title": count_where(leaks, bands["title"], orange),
                "mode": count_where(leaks, bands["mode"], gold),
                "honesty": count_where(leaks, bands["honesty"], grey),
                "headline": count_where(leaks, bands["headline"], salmon),
                "row0": count_where(leaks, bands["row0"], grey) +
                        count_where(leaks, bands["row0"], salmon),
                "row1": count_where(leaks, bands["row1"], grey),
            }
            for name in ("title", "mode", "honesty", "headline", "row0", "row1"):
                check("L3.%s band %s carries its own string" % (tag, name), counts[name] > 0,
                      "%s ink=%d" % (name, counts[name]))

            # ---- L4: NO TWO BANDS SHARE INK ----------------------------------------
            # (a) each band's OWN colour reads 0 in its neighbour's slot -- the title's
            #     orange in the tab bar, the mode line's gold in the honesty band, the
            #     honesty label's grey in the headline band, the headline's salmon in the
            #     first row's band, the first row's grey in the second row's band;
            # (b) the whole header stack, cropped as ONE band, carries separate ink ROW
            #     runs with whitespace between them -- the vertical direction, where a
            #     hand-placed h*0.155 / h*0.185 / h*0.225 stack collapsed into one run.
            neighbours = [
                ("title", orange, "tabbar"),
                ("mode", gold, "honesty"),
                ("honesty", grey, "headline"),
                ("headline", salmon, "row0"),
                ("row0", grey, "row1"),
            ]
            for src, pred, other in neighbours:
                n = count_where(leaks, bands[other], pred)
                check("L4.%s %s's ink reads 0 in %s's slot (no shared ink)" % (tag, src, other),
                      n == 0, "ink=%d in the neighbour band" % n)

            stack_geom = band(ox, oy, Wp, Hp, world_frac_x(0.16), V.WORLD_H * 0.215,
                              world_frac_x(0.84), V.WORLD_H * 0.330 + 22.0)
            runs, gap, ink = row_runs(leaks, stack_geom, grey)
            check("L4.%s the header stack reads >= 3 separate ink runs with a >= 10 px gap (bands apart)" % tag,
                  runs >= 3 and gap >= 10 and ink > 0,
                  "runs=%d, largest gap=%d px, ink=%d" % (runs, gap, ink))

            # ---- L5: an over-long row is TRUNCATED WITH THE MARKER ----------------
            lo, hi, n = ink_extent(leaks, bands["row1"], grey)
            band_w = int(bands["row1"].split("+")[0].split("x")[0])
            dots = dot_runs(leaks, bands["row1"], grey, 26)
            if tag == "1600x900":
                # The control: at the design size the row FITS (its 67 characters are
                # inside the 72-character capacity), so it must NOT be cut. Truncation
                # is derived from the band, not applied unconditionally.
                check("L5.1600x900 control: a row that fits its band is NOT cut (no marker)" % tag,
                      dots < 3 and n > 0, "marker runs=%d, ink=%d" % (dots, n))
            else:
                check("L5.%s the over-long row's ink stops INSIDE its band (truncated, not drawn over)" % tag,
                      n > 0 and hi < band_w - 2,
                      "ink=%d, ink right edge=%d of band width %d" % (n, hi, band_w))
                check("L5.%s the cut carries the marker: three dots at the end of the row's ink" % tag,
                      dots >= 3, "dot runs in the row's tail=%d" % dots)

            # ---- L5: an over-long row is TRUNCATED WITH THE MARKER ----------------
            lo, hi, n = ink_extent(leaks, bands["row1"], grey)
            band_w = int(bands["row1"].split("+")[0].split("x")[0])
            check("L5.%s the over-long row's ink stops INSIDE its band (truncated, not drawn over)" % tag,
                  n > 0 and hi < band_w - 2,
                  "ink=%d, ink right edge=%d of band width %d" % (n, hi, band_w))
            check("L5.%s the cut carries the marker: three dots at the end of the row's ink" % tag,
                  dot_runs(leaks, bands["row1"], grey, 26) >= 3,
                  "dot runs in the row's tail=%d" % dot_runs(leaks, bands["row1"], grey, 26))

            # ---- L6: stability control --------------------------------------------
            check("L6.%s stability: a no-input re-capture of the row band diffs AE 0" % tag,
                  ae_num(leaks, again, bands["row0"]) == 0,
                  "row-band AE=%d" % ae_num(leaks, again, bands["row0"]))

            # ---- L7: drift control -----------------------------------------------
            drift = count_where(overview, bands["row0"], grey)
            check("L7.%s drift: the same row band on the Overview tab reads 0" % tag,
                  drift == 0, "Overview band grey=%d" % drift)
    finally:
        stop(proc, w)

    after = profile_bytes()
    check("L9 the developer's real saved profile is byte-identical", after == real_before,
          "%d -> %d bytes" % (len(real_before), len(after)))

    failed = [n for (n, ok, _d) in RESULTS if not ok]
    print("\n%s: %d/%d checks passed%s" % ("FAIL" if failed else "PASS",
                                          len(RESULTS) - len(failed), len(RESULTS),
                                          (" -- " + "; ".join(failed)) if failed else ""))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())