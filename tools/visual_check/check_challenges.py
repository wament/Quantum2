#!/usr/bin/env python3
"""IDEAS.md #7 (B6b) -- the Achievements screen's Challenges section and the exact
Daily phrase, measured ON SCREEN.

NOT ONE ROW PIXEL IN THIS FILE. The main-menu `Achievements` row is resolved BY
NAME from `Blackjack2 --print-layout=1600x900` through harness.layout()/row_y(),
and every crop below is a WORLD-space band mapped through harness.world_to_screen()
-- the letterbox mirror of GameRenderer::resizeView. The `ach` rows and the
`ach/-1/footer` line come from the dump, so the section band this script measures
is the band the renderer derives from the SAME ListLayout, not a guess.

Every check ASSERTS, and the checks that could pass vacuously carry a control in
the same run:
  * the ink checks are paired with a no-input re-capture that must diff 0 (a
    frozen window cannot pass) and with a DRIFT control -- the same left-footer
    band on the MAIN MENU must read 0 gold, so a probe that reports gold
    everywhere cannot pass;
  * the phrase probe is a GOLD-PIXEL COUNT, never band luma: the achievement
    title is gold at world y 40 and the phrase sits on the footer line (world y
    872), so a luma probe on the footer band would read the felt.

Checks:
  C1  the dump resolves the main-menu Achievements row by name (the screen is
      reached from the EXISTING row -- no new MenuOption, no new AppMode)
  C2  clicking that row (by name) opens the Achievements screen -- baseline-ink
      guard first (the title band carries ink), then the row slot changed
  C3  the Challenges section has ink: the band from the LAST `ach` row's slot to
      `ach/-1/footer` (the header, one row and the note line live there)
  C4  the phrase -- gold-pixel count >= 1 in the LEFT half (world x 40..760) of
      the `ach/-1/footer` band, gold = r>0.9, g>0.8, b<0.35
  C5  drift control: the same left-footer band on the main menu reads 0 gold
  C6  stability control: a no-input re-capture of the section band diffs AE 0
  C7  C3 + C4 survive 1280x800 and 900x560 -- the same world-unit bands land on
      the same content at every size (a size OTHER than 1600x900 is measured)
  C8  the developer's real saved profile is byte-identical (temp HOME via
      harness.seed_profile())

PROVE IT NON-VACUOUS: comment out the phrase line in
src/GameRenderer.cpp::drawAchievementList (the `Challenges never run inside the
Daily` draw), rebuild, and C4 reads 0 gold while C1/C2/C3/C5/C6/C7/C8 stay green
-- the probe measures the phrase's own glyphs, not the footer band's backdrop.
Restore it and it goes green again. That red run IS this half's red proof.

OBEYS THE README TRAPS: run ONE script at a time (every shot is the ROOT window,
so two scripts photograph each other); never press Escape at the main menu (it
closes the window -- Escape is only pressed from the Achievements screen); every
crop is in world units through world_to_screen; the baseline-ink guard runs
before any zero is trusted; rows are resolved by NAME.
"""
import os
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import harness as V  # noqa: E402
from PIL import Image  # noqa: E402
from Xlib import X  # noqa: E402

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
    ca, cb = crop(a, geom, "/tmp/ch_a.png"), crop(b, geom, "/tmp/ch_b.png")
    out, _rc = sh(["compare", "-metric", "AE", ca, cb, "null:"])
    digits = ""
    for ch in out.strip():
        if ch.isdigit():
            digits += ch
        else:
            break
    return int(digits) if digits else -1


# ---------------------------------------------------------------------------
# The bands, in WORLD units, derived from the dump -- never from a screenshot.
#
#   last `ach` row      the dump's highest non-negative `ach` index (world y 756
#                       at the 1600x900 layout).
#   row pitch           the dump's own row1 - row0 (60), so the section band's
#                       top is where the row GRID ends, not where the last row's
#                       glyphs end (the desc line reaches 26px below its y).
#   footer line         `ach/-1/footer` (world y 872 = worldH - kFooterFromBottom).
#   phrase band         the footer line's own text height: the draw site is
#                       sf::Text at y = L.footerY with a 14pt face, so the glyphs
#                       occupy footerY .. footerY + ~20. The LEFT HALF is world x
#                       40..760 -- the phrase is drawn left-aligned at world x 40,
#                       and the centred "Esc: back" hint sits at cx = 800, so the
#                       half excludes the hint and cannot pass on it.
# ---------------------------------------------------------------------------


def band_geom(ox, oy, Wp, Hp, x0w, y0w, x1w, y1w):
    p = V.world_to_screen(Wp, Hp)
    ax, ay = p(x0w, y0w)
    bx, by = p(x1w, y1w)
    return "%dx%d+%d+%d" % (int(bx - ax), int(by - ay), int(ox + ax), int(oy + ay))


def gold(rgb):
    """The phrase is sf::Color(255,215,0) -> (1.0, 0.843, 0.0): red and green
    high, blue far below both. The Achievements backdrop is the felt (18,28,24)
    -> (0.071,0.110,0.094) and the list's own text is white/grey/green elsewhere
    on the screen -- nothing near the footer line is gold except the phrase,
    which is why this is a COUNT and not a mean (a luma probe reads the felt,
    which already sits above any plausible ink threshold)."""
    r, g, b = rgb
    return r > 0.9 and g > 0.8 and b < 0.35


def gold_count(path, geom_str):
    """How many pixels in a band are GOLD under the predicate above -- a COUNT,
    not a mean. A count of 0 means the phrase's glyphs are not there."""
    w, h, x, y = (int(v) for v in geom_str.replace("x", " ").replace("+", " ").split())
    try:
        img = Image.open(path).convert("RGB").crop((x, y, x + w, y + h))
    except Exception:
        return -1
    return sum(1 for (r, g, b) in img.getdata() if gold((r / 255.0, g / 255.0, b / 255.0)))


def bright(path, geom_str):
    """Bright glyph pixels inside a band. The Achievements screen draws over the
    FELT backdrop (18,28,24) -- a gradient, not a flat colour -- so "unique
    colours == 1" and "differs from (20,20,30)" are both useless there. Text is
    133..255 in every channel; the felt never exceeds ~45, so brightness
    separates ink from backdrop (the same predicate check_u3_u11.py uses)."""
    w, h, x, y = (int(v) for v in geom_str.replace("x", " ").replace("+", " ").split())
    try:
        px = Image.open(path).convert("RGB").crop((x, y, x + w, y + h)).getdata()
    except Exception:
        return -1
    return sum(1 for (r, g, b) in px if max(r, g, b) > 90)


def section_bounds(rows):
    """(last_row_y, pitch, footer_y) for the `ach` list, read off the dump."""
    drawn = [y for (s, i, _k, y) in rows if s == "ach" and i >= 0]
    ys = sorted([y for (s, i, _k, y) in rows if s == "ach" and i in (0, 1)])
    foot = V.row_y(rows, "ach", "footer")
    if len(drawn) < 2 or len(ys) < 2:
        raise AssertionError("the dump carries no `ach` row pitch")
    return max(drawn), ys[1] - ys[0], foot


def launch(extra_args=()):
    env = dict(os.environ)
    env["HOME"] = V.home
    env["DISPLAY"] = V.DISPLAY
    proc = subprocess.Popen([V.BIN] + list(extra_args), env=env, cwd=V.REPO,
                            stdout=open("/tmp/bj_run_challenges.log", "wb"), stderr=subprocess.STDOUT)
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


def win_origin(w):
    try:
        x, y = w.translate_coordinates(V.root, 0, 0)
        return int(x), int(y)
    except Exception:
        return 0, 0


def real_profile_bytes():
    p = os.path.expanduser("~/.local/share/blackjack/saves/player_profile.json")
    if not os.path.exists(p):
        return b""
    with open(p, "rb") as f:
        return f.read()


def click_xy(rows, Wp, Hp, key_name):
    wy = V.row_y(rows, "main", key_name)
    x, y = V.world_to_screen(Wp, Hp)(V.WORLD_W / 2.0, wy)
    return int(round(x)), int(round(y))


def measure_open(ROWS, ox, oy, Wp, Hp, tag):
    """C2/C3/C4 at one window size: returns (title_ink, section_ink, gold_left, bands...)."""
    last_y, pitch, foot = section_bounds(ROWS)
    title_y = V.row_y(ROWS, "ach", "title")
    title = band_geom(ox, oy, Wp, Hp, V.WORLD_W / 2.0 - 300.0, title_y - 6.0,
                      V.WORLD_W / 2.0 + 300.0, title_y + 40.0)
    # The section band: from where the row GRID ends (last row's y + one pitch) to
    # the footer line. The renderer derives its header from the same ListLayout, so
    # this is the band the section is drawn into at every size.
    section = band_geom(ox, oy, Wp, Hp, V.WORLD_W / 2.0 - 250.0, last_y + pitch,
                        V.WORLD_W / 2.0 + 250.0, foot)
    # The phrase band: the footer line's own text height, LEFT half only.
    phrase = band_geom(ox, oy, Wp, Hp, 40.0, foot - 4.0, 760.0, min(V.WORLD_H - 2.0, foot + 22.0))
    shot = V.shot("ch_%s_%dx%d" % (tag, Wp, Hp))
    return (bright(shot, title), bright(shot, section), gold_count(shot, phrase),
            title, section, phrase, shot)


def main():
    V.seed_profile()
    real_before = real_profile_bytes()

    ROWS = V.layout("1600x900")

    # ---- C1: the dump resolves the main-menu Achievements row BY NAME -------
    keys = [k for (s, _i, k, _y) in ROWS if s == "main"]
    check("C1 the dump resolves the main-menu Achievements row by name",
          "Achievements" in keys and any(s == "ach" for (s, _i, _k, _y) in ROWS),
          "%d main rows: %s ; ach rows=%d" % (len(keys), ",".join(keys),
                                              sum(1 for (s, _i, _k, _y) in ROWS if s == "ach")))
    if "Achievements" not in keys:
        print("\n0/%d checks passed" % len(RESULTS))
        return 1

    proc, w = launch()
    if not w:
        check("menu window", False, "no window -- see /tmp/bj_run_challenges.log")
        return 1
    ox, oy = win_origin(w)
    Wp, Hp = V.win_size(w)

    # ---- C2: clicking the row (by name) opens the screen -------------------
    menu = V.shot("ch_1_menu")
    menu_again = V.shot("ch_2_menu_recapture")
    last_y, pitch, foot = section_bounds(ROWS)
    row_slot = band_geom(ox, oy, Wp, Hp, V.WORLD_W / 2.0 - 250.0,
                         V.row_y(ROWS, "main", "Achievements") - pitch / 2.0,
                         V.WORLD_W / 2.0 + 250.0,
                         V.row_y(ROWS, "main", "Achievements") + pitch / 2.0)
    check("C2a stability control: a no-input re-capture of the row slot diffs 0",
          ae_num(menu, menu_again, row_slot) == 0,
          "row-slot AE=%d over %s" % (ae_num(menu, menu_again, row_slot), row_slot))
    V.click(w, *click_xy(ROWS, Wp, Hp, "Achievements"))
    time.sleep(1.2)
    t_ink, s_ink, g_left, title, section, phrase, opened = measure_open(ROWS, ox, oy, Wp, Hp, "open")
    check("C2 clicking Achievements (by name) opens the screen (title band carries ink)",
          t_ink > 200 and ae_num(menu, opened, row_slot) > 0,
          "title-band ink px=%d over %s ; row-slot AE=%d" % (t_ink, title, ae_num(menu, opened, row_slot)))

    # ---- C3: the Challenges section has ink in the band the layout derives --
    check("C3 the Challenges section has ink (band from the last ach row's slot to the footer)",
          s_ink > 20, "section-band ink px=%d over %s" % (s_ink, section))

    # ---- C4: the phrase, as a gold-pixel COUNT in the left footer half -----
    check("C4 the phrase is on screen (gold-pixel count >= 1, never band luma)",
          g_left >= 1, "gold pixels=%d (need >= 1) over %s" % (g_left, phrase))

    # ---- C6: stability control -- a no-input re-capture of the section ------
    again = V.shot("ch_3_section_recapture")
    stab = ae_num(opened, again, section)
    check("C6 stability control: a no-input re-capture of the section band diffs 0",
          stab == 0, "AE=%d over %s" % (stab, section))

    # ---- C5: drift control -- the SAME left-footer band on the main menu ----
    V.key(w, "Escape")
    time.sleep(0.6)
    back = V.shot("ch_4_back_to_menu")
    g_menu = gold_count(back, phrase)
    check("C5 drift control: the same left-footer band on the main menu reads 0 gold",
          g_menu == 0, "gold pixels on the main menu=%d over %s" % (g_menu, phrase))

    stop(proc, w)

    # ---- C7: the section and the phrase survive two OTHER window sizes -----
    for spec in ((1280, 800), (900, 560)):
        proc, w = launch()
        if not w:
            check("C7 window at %dx%d" % spec, False, "no window")
            continue
        # The window is the one asked for: the app's own default size is 1600x900,
        # so without this resize every "other size" shot is a 1600x900 photograph
        # and the check would pass on the wrong window. The geometry is read AFTER
        # the resize, which is what makes the crops land on the letterboxed window.
        V.resize(w, spec[0], spec[1])
        ox, oy = win_origin(w)
        Wp, Hp = V.win_size(w)
        V.click(w, *click_xy(ROWS, Wp, Hp, "Achievements"))
        time.sleep(1.2)
        t2, s2, g2, _t, sec2, ph2, _shot = measure_open(ROWS, ox, oy, Wp, Hp, "size")
        check("C7 the section and the phrase survive %dx%d (world-unit bands land on the content)" % spec,
              s2 > 20 and g2 >= 1,
              "section ink=%d over %s ; gold pixels=%d over %s" % (s2, sec2, g2, ph2))
        stop(proc, w)

    # ---- C8: the developer's real profile is untouched ---------------------
    check("C8 the developer's saved profile is byte-identical (temp HOME via seed_profile)",
          real_profile_bytes() == real_before,
          "%d bytes -> %d bytes" % (len(real_before), len(real_profile_bytes())))

    failed = [n for (n, ok, _d) in RESULTS if not ok]
    print("\n%d/%d checks passed" % (len(RESULTS) - len(failed), len(RESULTS)))
    if failed:
        print("FAILED: " + "; ".join(failed))
    print("temp home:", V.home)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())