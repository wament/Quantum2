#!/usr/bin/env python3
"""U3 + U11 on-screen verification, derived from the app's own layout table.

Why this exists next to harness.py: harness.py captured the U1/U2/U3/U11 screenshots, but it hard-coded
row pixels and used `y * winH / 900` as its world->screen mapping. Both were wrong once the menu grew:

  * `460` was Achievements in an 8-row menu. mainMenuItems() gained Daily Challenge and Tournament, so
    460 is Tournament now -- the shots named `12a_achievements_900x560` were photographing the
    tournament screen while claiming to verify U3's Achievements reflow.
  * `y * winH / 900` treats the world as the window. GameRenderer::resizeView keeps the view at a fixed
    1600x900 and letterboxes its VIEWPORT, so at 900x560 the true pixel for world y=500 is 308, not 286.

So this script asks the binary which row is which (`--print-layout`, include/LayoutDump.hpp), maps
world -> pixels with resizeView's own arithmetic, and MEASURES pixels into PASS/FAIL:

  U11  hovering the drawn row lights a pill inside THAT row's slot and no other row's slot, at
       1600x900 / 1280x800 / 900x560; the pill's measured centre lands on the row centre the harness
       clicked (<= 2 world px), which is the proof that the row drawn and the row clicked are the same
       row at that window size; and the pill fits the slot, so it cannot reach a neighbour's glyphs.
  U11  the OLD basis -- raw window pixel 460, written to mean "Achievements" -- must NOT light
       Achievements. It lights a DIFFERENT row (drift) or nothing at all (dead space); both are the
       defect, and this is the non-vacuity control, because a check that has only ever reported
       "nothing" is indistinguishable from one pointed at empty space.
  U11  clicking Achievements BY NAME at 900x560 opens the Achievements screen (title ink present).
  U3   on the Achievements screen AND the Custom Game Rules screen, the strip between the LAST drawn
       list row and the footer line is empty, while the row band and the footer band both carry ink --
       so the flat strip is measured between two real things, not in a dead zone. The measured gap must
       honour PresentationLayout::kListFooterGap (12 world px), not merely be non-negative.

Two measurement rules this script learned the hard way:

  * The crops come from the WORLD layout (1600x900), because Game::gameView is a fixed 1600x900 rect
    and resizeView only letterboxes its VIEWPORT -- the app never draws a 900x560 world, so asking for
    one measures a layout that does not exist. The window size enters ONLY through the world->pixel
    transform, which is the whole point: U3 was a footer placed at a WINDOW-pixel y while the rows sat
    at WORLD y, and U11 was a hit-test reading WINDOW pixels against WORLD rows.
  * The measurement box is a row's SLOT (pitch/2 above and below the centre, pitch read from the dump),
    NOT the hover BAND. The band is 30 world px tall BY DESIGN and overlaps its neighbours (nearest
    centre wins, so clicking stays unambiguous); the pill measures 38px on a 40px pitch. Cropping the
    band made the hovered pill's own top edge count as "the neighbour changed" -- 9 false failures.

Run it ALONE: every script captures the root window (README rule).
"""
import os
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import harness as V                      # noqa: E402
from PIL import Image                    # noqa: E402
from Xlib import X                       # noqa: E402

SIZES = [(1600, 900), (1280, 800), (900, 560)]
# Never the keyboard-selected row: hovering the selected row renders SELECTED (gold), not the pill --
# that is U1's design, so a pill measurement on row 0 would be measuring the wrong visual state.
HOVER_KEYS = ["Achievements", "Statistics", "Tournament"]

# PresentationLayout::kListFooterGap, in world px -- the gap both list layouts promise between the last
# drawn row and their footer line. The check asserts the MEASURED gap honours it.
FOOTER_GAP = 12.0

results = []


def check(name, ok, detail=""):
    results.append((name, bool(ok), detail))
    print(("PASS  " if ok else "FAIL  ") + name + ("   " + detail if detail else ""))


def view_rect(W, H):
    """resizeView's letterbox in pixels: (offset_x, offset_y, width, height). Mirrors
    GameRenderer::resizeView exactly -- the view SIZE never changes, only its viewport."""
    wr, vr = float(W) / float(H), V.WORLD_W / V.WORLD_H
    if wr > vr:
        s = vr / wr
        return ((1.0 - s) / 2.0 * W, 0.0, s * W, 1.0 * H)
    s = wr / vr
    return (0.0, (1.0 - s) / 2.0 * H, 1.0 * W, s * H)


def rect(W, H, wx, wy, ww, wh):
    """A world-space rect -> a pixel box (x0, y0, x1, y1) in the window."""
    ox, oy, sw, sh = view_rect(W, H)
    sx, sy = sw / V.WORLD_W, sh / V.WORLD_H
    return (int(round(ox + wx * sx)), int(round(oy + wy * sy)),
            int(round(ox + (wx + ww) * sx)), int(round(oy + (wy + wh) * sy)))


def px_to_world_y(W, H, py):
    """The inverse of rect()'s y mapping: the world y shown by a pixel row. Used to report WHERE the
    old window-pixel basis actually lands (at 900x560, pixel 460 is world y 770 -- below every row)."""
    _ox, oy, _sw, sh = view_rect(W, H)
    return (py - oy) / (sh / V.WORLD_H)


def uniq(path, box):
    """Unique colours inside a pixel box: 1 means flat background."""
    return len(set(Image.open(path).convert("RGB").crop(box).getdata()))


def bright(path, box):
    """Bright glyph pixels inside a box. The Achievements screen draws over the FELT backdrop
    (18,28,24) -- a gradient, not a flat colour -- so "unique colours == 1" and "differs from
    (20,20,30)" are both useless there (a first version measured the felt as 100% ink). Text is
    133..255 in every channel; the felt never exceeds ~45. So brightness separates ink from backdrop."""
    px = Image.open(path).convert("RGB").crop(box).getdata()
    return sum(1 for (r, g, b) in px if max(r, g, b) > 90)


def ink(path, box):
    """Pixels that are not the MAIN MENU's backdrop (20,20,30). Only valid on the menu, which
    window.clear()s to exactly that in drawMainMenu."""
    px = Image.open(path).convert("RGB").crop(box).getdata()
    return sum(1 for (r, g, b) in px if abs(r - 20) > 6 or abs(g - 20) > 6 or abs(b - 30) > 6)


def band_diff(a, b, box, thresh=12):
    """Pixels that CHANGED between two shots inside a box. Measuring the pill by colour fails: the
    pill's fill (44,44,53) sits exactly on the antialiasing ramp between a label glyph (200,200,200)
    and the backdrop (20,20,30), so every row with text "has a pill" (~140 px at 1600x900). Diffing
    against a shot with nothing hovered isolates the pill, because the labels do not change."""
    pa = Image.open(a).convert("RGB").crop(box).getdata()
    pb = Image.open(b).convert("RGB").crop(box).getdata()
    return sum(1 for (r1, g1, b1), (r2, g2, b2) in zip(pa, pb)
               if abs(r1 - r2) > thresh or abs(g1 - g2) > thresh or abs(b1 - b2) > thresh)


def ink_profile(path, W, H, wx, ww, wy0, wy1, thresh=90):
    """Per-world-row bright-pixel counts over a world-space column. Used to MEASURE where a screen's
    ink actually starts and stops, rather than deriving it from font arithmetic and guessing at
    antialiasing (a first version did, and read the last row's descenders as footer overlap)."""
    out = []
    for wy in range(int(wy0), int(wy1) + 1):
        box = rect(W, H, wx, float(wy), ww, 1.0)
        px = Image.open(path).convert("RGB").crop(box).getdata()
        out.append((wy, sum(1 for (r, g, b) in px if max(r, g, b) > thresh)))
    return out


def diff_profile(a, b, W, H, wx, ww, wy0, wy1, thresh=12):
    """Per-world-row CHANGED-pixel counts between two shots, over a world-space column.

    Sampled one WORLD row at a time and mapped through rect(), so it is valid at every window size: at
    900x560 the world->pixel scale is 0.62, and a profile taken in pixel rows would report a 38px-tall
    pill as 24px."""
    pa, pb = Image.open(a).convert("RGB"), Image.open(b).convert("RGB")
    out = []
    for wy in range(int(wy0), int(wy1) + 1):
        box = rect(W, H, wx, float(wy), ww, 1.0)
        ca = pa.crop(box).getdata()
        cb = pb.crop(box).getdata()
        out.append((wy, sum(1 for (r1, g1, b1), (r2, g2, b2) in zip(ca, cb)
                            if abs(r1 - r2) > thresh or abs(g1 - g2) > thresh
                            or abs(b1 - b2) > thresh)))
    return out


def runs_of(prof, min_n=3):
    """Contiguous world-y runs carrying more than min_n pixels."""
    runs, cur = [], None
    for wy, n in prof:
        if n > min_n:
            if cur is None:
                cur = [wy, wy]
            else:
                cur[1] = wy
        elif cur:
            runs.append(tuple(cur))
            cur = None
    if cur:
        runs.append(tuple(cur))
    return runs


def centroid(prof):
    """Pixel-weighted centre of a profile, in world units."""
    total = sum(n for _wy, n in prof)
    if total == 0:
        return None
    return sum(wy * n for wy, n in prof) / float(total)


def u3_measure(world_rows, Wp, Hp, section, tag):
    """U3 at one window size on one list screen: the last drawn row, the footer line, and the strip
    between them. `section` is "ach" (Achievements) or "rules" (Custom Game Rules) -- the two screens
    U3 named, both of which read window pixels and world units inside one screen.

    The crops come from the WORLD layout (1600x900). Game::gameView is a fixed 1600x900 rect and
    resizeView only letterboxes its VIEWPORT, so the app never draws a 900x560 world -- asking for one
    measures a layout that does not exist (a first version did, and its crops landed on bare felt).
    The window size enters ONLY through the world->pixel transform, which is the whole point: U3 was
    the footer placed at a WINDOW-pixel y while the rows sat at WORLD y.
    """
    drawn = [(i, y) for (s, i, _k, y) in world_rows if s == section and i >= 0]
    foot = V.row_y(world_rows, section, "footer")
    last_y = max(y for (_i, y) in drawn)
    cx = V.WORLD_W / 2.0

    shot = V.shot("u3_%s_%dx%d" % (tag, Wp, Hp))
    prof = ink_profile(shot, Wp, Hp, cx - 240.0, 480.0, last_y - 6.0,
                       min(V.WORLD_H - 4.0, foot + 40.0))
    inked = [wy for (wy, n) in prof if n > 3]

    gap, row_bottom, footer_top = 0, 0, 0
    prev = None
    for wy in inked:
        if prev is not None and wy - prev - 1 > gap:
            gap, row_bottom, footer_top = wy - prev - 1, prev, wy
        prev = wy

    delta = footer_top - foot
    check("U3 %s %dx%d the list clears its footer AND the footer sits in world space" % (section, Wp, Hp),
          gap >= FOOTER_GAP and abs(delta) <= 12 and len(inked) > 0,
          "measured gap %dpx (layout promises %.0f); list ink ends %d, footer ink starts %d; "
          "layout footer y=%.0f, measured delta=%+d; %d rows drawn, last at world y=%.0f"
          % (gap, FOOTER_GAP, row_bottom, footer_top, foot, delta, len(drawn), last_y))


def main():
    V.seed_profile()
    env = dict(os.environ)
    env["HOME"] = V.home
    env["DISPLAY"] = V.DISPLAY
    proc = subprocess.Popen([V.BIN], env=env, cwd=V.REPO,
                            stdout=open("/tmp/bj_u3u11.log", "wb"), stderr=subprocess.STDOUT)
    try:
        w = V.find_window(V.TITLE)
        if not w:
            print("FAIL: no window (see /tmp/bj_u3u11.log)")
            return 1
        w.set_input_focus(X.InputFocus, X.CurrentTime)
        time.sleep(1.5)

        rows = V.layout()
        main_rows = [(k, y) for (s, _i, k, y) in rows if s == "main"]
        ach_title = V.row_y(rows, "ach", "title")
        y_by_key = dict(main_rows)

        # The row pitch, measured from the dump: the slot the pill has to fit and the box the
        # neighbour-isolation check crops. Never a literal -- the pitch is 40 because the table says so.
        ys = sorted(y for (_k, y) in main_rows)
        pitch = min(b - a for a, b in zip(ys, ys[1:]))
        check("layout dump resolves rows by name and its pitch", len(main_rows) >= 10 and pitch > 0,
              "%d main rows; pitch %.1f world px; Achievements at world y=%.1f, Tournament at %.1f"
              % (len(main_rows), pitch, y_by_key["Achievements"], y_by_key["Tournament"]))

        def at(W, H, key, section="main"):
            return V.world_to_screen(W, H)(V.WORLD_W / 2.0, V.row_y(rows, section, key))

        # -------- U11: the pill follows the DRAWN row, at every window size ----------------
        # The crop is a row's SLOT (pitch/2 about its centre), NOT the renderer's hover BAND
        # (RowBand{y, 30, 250} in hoveredMainRowAt). The band overlaps its neighbours BY DESIGN --
        # nearest centre wins, so clicking stays unambiguous -- so cropping the band makes the hovered
        # pill's own top edge read as "the neighbour changed" (9 false failures before this was fixed).
        def slot_box(Wp, Hp, wy):
            return rect(Wp, Hp, V.WORLD_W / 2.0 - 250.0, wy - pitch / 2.0, 500.0, pitch)

        for (Wp, Hp) in SIZES:
            V.resize(w, Wp, Hp)
            proj = V.world_to_screen(Wp, Hp)

            # Baseline: park the cursor where no band reaches (world 850 is 270 below the last row's
            # centre, far outside its 30px half-height) so every diff measures "nothing -> hovered".
            bx, by = proj(V.WORLD_W / 2.0, 850.0)
            V.motion(w, int(round(bx)), int(round(by)))
            time.sleep(0.45)
            baseline = V.shot("u11_baseline_%dx%d" % (Wp, Hp))

            # Non-vacuity guard (README trap 2): every measurement below is a DIFF, so a window that is
            # dead, occluded, or someone else's produces all zeros and a wall of "nothing changed" --
            # which is what a run of this script did when a second instance was capturing the same
            # display. Prove the menu is actually on screen before trusting any zero.
            base_ink = ink(baseline, rect(Wp, Hp, V.WORLD_W / 2.0 - 250.0, 200.0, 500.0, 400.0))
            check("U11 %dx%d the menu is on screen (baseline carries ink)" % (Wp, Hp), base_ink > 500,
                  "%d non-backdrop px in the menu column (rows 220..580)" % base_ink)

            for key in HOVER_KEYS:
                wy = V.row_y(rows, "main", key)
                x, y = proj(V.WORLD_W / 2.0, wy)
                V.motion(w, int(round(x)), int(round(y)))
                time.sleep(0.45)
                shot = V.shot("u11_hover_%s_%dx%d" % (key, Wp, Hp))
                diffs = {k: band_diff(baseline, shot, slot_box(Wp, Hp, y2)) for (k, y2) in main_rows}
                others = {k: c for k, c in diffs.items() if k != key}
                worst_other = max(others.values()) if others else 0
                lit_other = max(others, key=others.get) if others else "-"
                check("U11 %dx%d hovering %s lights its own row slot and no other row's" % (Wp, Hp, key),
                      diffs[key] > 400 and worst_other < 25,
                      "changed px in %s's slot=%d, worst other row=%d (%s), at pixel %d,%d"
                      % (key, diffs[key], worst_other, lit_other, x, y))

                # WHERE the pill landed, measured: its centre must be the row the harness clicked --
                # that is the drawn-row == clicked-row proof at this window size -- and it must fit the
                # slot, so it can never reach a neighbour's glyphs.
                prof = diff_profile(baseline, shot, Wp, Hp, V.WORLD_W / 2.0 - 250.0, 500.0,
                                    wy - pitch, wy + pitch)
                centre = centroid(prof)
                rr = runs_of(prof)
                extent = (rr[0][0], rr[-1][1]) if rr else (None, None)
                height = (rr[-1][1] - rr[0][0] + 1) if rr else 0
                check("U11 %dx%d the pill is centred on the row it clicked (%s)" % (Wp, Hp, key),
                      centre is not None and abs(centre - wy) <= 2.0,
                      "row centre world y=%.1f, pill centre %s, measured extent %s"
                      % (wy, ("%.1f (offset %+.1f px)" % (centre, centre - wy))
                         if centre is not None else "none", extent))
                check("U11 %dx%d the pill fits %s's row slot (pitch %.0f)" % (Wp, Hp, key, pitch),
                      bool(rr) and height <= pitch,
                      "pill height %d px vs pitch %.1f px" % (height, pitch))

            # The DRIFT control -- U11's actual defect. The old code compared a raw WINDOW pixel
            # against world row positions, so "row 6" (Achievements then) was window pixel 460. At any
            # size where window pixels and world units differ, that cursor lands on a DIFFERENT row --
            # or, once it falls outside the letterboxed viewport, on nothing. Both are the defect: the
            # pixel that meant Achievements no longer means Achievements. At 1600x900 the two bases
            # coincide, which is exactly why the old code looked correct.
            if (Wp, Hp) != (1600, 900):
                V.motion(w, int(round(Wp / 2.0)), 460)
                time.sleep(0.45)
                shot = V.shot("u11_old_basis_%dx%d" % (Wp, Hp))
                diffs = {k: band_diff(baseline, shot, slot_box(Wp, Hp, y2)) for (k, y2) in main_rows}
                lit = max(diffs, key=diffs.get)
                world_y = px_to_world_y(Wp, Hp, 460)
                check("U11 %dx%d the old pixel basis drifts off the row it means" % (Wp, Hp),
                      diffs["Achievements"] < 25 and lit != "Achievements"
                      and (diffs[lit] > 400 or max(diffs.values()) < 25),
                      "window pixel 460 (written to mean Achievements) is world y=%.0f: lights %s, diff %d; "
                      "Achievements' own slot changed %d px" % (world_y, lit, diffs[lit], diffs["Achievements"]))

        # -------- U11: clicking Achievements BY NAME at 900x560 opens Achievements ---------
        V.resize(w, 900, 560)
        x, y = V.world_to_screen(900, 560)(V.WORLD_W / 2.0, V.row_y(rows, "main", "Achievements"))
        V.click(w, int(round(x)), int(round(y)))
        time.sleep(1.0)
        shot = V.shot("u11_click_achievements_900x560")
        t_ink = bright(shot, rect(900, 560, V.WORLD_W / 2.0 - 300.0, ach_title - 6.0, 600.0, 40.0))
        check("U11 clicking Achievements at 900x560 opens the Achievements screen", t_ink > 200,
              "title-band ink px = %d at world y=%.1f (clicked window pixel %d,%d)"
              % (t_ink, ach_title, x, y))

        # -------- U3: the list clears its footer, at both window sizes --------------------
        # The layout is the WORLD's (1600x900) at every window size -- see u3_measure.
        u3_measure(rows, 900, 560, "ach", "achievements")

        V.key(w, "Escape")
        time.sleep(0.4)
        V.resize(w, 1600, 900)
        time.sleep(0.4)
        x, y = V.world_to_screen(1600, 900)(V.WORLD_W / 2.0, V.row_y(rows, "main", "Achievements"))
        V.click(w, int(round(x)), int(round(y)))
        time.sleep(1.0)
        u3_measure(rows, 1600, 900, "ach", "achievements")

        # -------- U3's second half: the Custom Game Rules list --------------------------
        # The same defect with different constants -- a fixed 46px pitch with the instruction line at
        # h*0.78, so at a squashed world the rows ran to 444 while the line sat at 436.8, i.e. on top
        # of the last row. Measured exactly like the Achievements list, at both window sizes.
        for (Wp, Hp) in [(1600, 900), (900, 560)]:
            V.key(w, "Escape")
            time.sleep(0.4)
            V.resize(w, Wp, Hp)
            time.sleep(0.4)
            x, y = V.world_to_screen(Wp, Hp)(V.WORLD_W / 2.0, V.row_y(rows, "main", "GameRules"))
            V.click(w, int(round(x)), int(round(y)))
            time.sleep(1.0)
            u3_measure(rows, Wp, Hp, "rules", "game_rules")
        return 0
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            proc.kill()
        passed = sum(1 for _n, ok, _d in results if ok)
        print("\n%d/%d checks passed" % (passed, len(results)))
        for n, ok, d in results:
            if not ok:
                print("  FAILED: %s   %s" % (n, d))
        print("temp home:", V.home)


if __name__ == "__main__":
    sys.exit(main())
