#!/usr/bin/env python3
"""A3 -- the Replay screens in WORLD units, measured at 1600x900, 1280x800 and 900x560.

The reported defect: every Replay screen laid itself out from window.getSize(), so the SAME screen
drew at three different places after a resize -- at 900x560 the table covered 56% of the view, the
analysis panel sat mid-table, and the slider/controls/step-summary landed where nothing was. This
script's central check is that the Replay geometry is the FIXED 1600x900 world at every window
size: each band is cropped in WORLD units through the letterbox, so a screen that shrinks with the
window cannot pass.

NOT ONE INVENTED PIXEL. The Replay bands come from ReplayLayout's constants (kRowTopStart 120,
kRowHeight 40, kListLeftX 50, kListRightX 1250) and from the world 1600x900; the navigation rows
come from `--print-layout=1600x900` resolved BY NAME. The path into the PLAYING screen is
main ReviewHistory (the layout dump's row) and then the Replay list's OWN row 0, whose world
centre is derived from the same constants -- x = (kListLeftX + kListRightX)/2 = 650,
y = kRowTopStart + kRowHeight/2 = 140 -- mapped through the letterbox. That second hop is
layout-constant derivation, not an invented pixel, and historyRowTop() is size-independent in
BOTH the broken and the fixed basis, so the click opens the PLAYING screen pre-fix and post-fix:
which is exactly what lets R1-R4 / R7-R9 show the difference. The C8 path (main DailyChallenge ->
dailysummary History -> dailyhistory slot1) does NOT reach it -- measured, every rs_*_playing.png
on that path read the bare backdrop (0.078,0.078,0.118) at 1600x900 and 1280x800 and the
DAILY HISTORY LIST at 900x560, so the PLAYING-screen checks measured empty space.

Checks, at each of 1600x900 / 1280x800 / 900x560:
  R0   baseline ink: the history list's instructions band carries ink -- the window is ALIVE
       before any 0-diff is trusted
  R1   the table fills the world: the bottom-right band reads table green, not the dark backdrop
  R2   the analysis panel occupies world x 1320-1580 (its interior is panel navy, not backdrop)
  R3   the control bar occupies world y 785-845 (its interior is bar navy, not table green)
  R4   the slider track sits at world y 750-766 (track navy, not table green)
  R5   the history list's scroll track spans world y 120-900 at x 1258-1268 (track grey)
  R6   history row 0's slot lands at world y 120-160 at all three sizes (row ink)
  R7   the legend's right edge lands at world x 1530 (ink left of it, none right of it)
  R8   the step-summary line lands at world y 720 -- counted as GOLD PIXELS (the summary text is
       sf::Color(255,215,0)), never as band luma: the bare table green it replaces already reads
       luma ~0.14-0.16, above INK 0.095, so an ink probe there is vacuous by construction
  R9   drift control: the SAME R1 band on the MAIN MENU reads NOT-table-green -- a probe that
       reports green everywhere cannot pass
  R10  the visit books nothing (profile_daily_fields unchanged) and no `.corrupt.` file appears

OBEYS THE README TRAPS: run ONE script at a time; never press Escape at the main menu (it closes
the window -- Escape here is pressed from the replay, which returns to the list); resolve rows in
the 1600x900 dump and map through the letterbox (the Replay screens are fixed-world, so a 900x560
dump prints a SCALED table for the window-sized screens and crops onto the wrong band).
"""
import json
import os
import subprocess
import sys
import time

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
# harness.py reads BJ_BIN AT IMPORT TIME and its default is the stale preset tree (458 tests);
# repoint it at the working build BEFORE importing, or every shot photographs an old binary.
os.environ["BJ_BIN"] = os.path.join(REPO, "build", "Blackjack2")

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import harness as V  # noqa: E402
import check_daily_summary as D  # noqa: E402
from Xlib import X  # noqa: E402

D.LOG = "/tmp/bj_run_replaysizes.log"

# The Replay geometry in WORLD units -- the same constants the C++ side reads (ReplayLayout.hpp
# kRowTopStart 120 / kRowHeight 40 / kListLeftX 50 / kListRightX 1250, world 1600x900).
WORLD_W, WORLD_H = 1600.0, 900.0
K_ROW_TOP_START, K_ROW_HEIGHT = 120.0, 40.0
K_LIST_LEFT_X, K_LIST_RIGHT_X = 50.0, 1250.0

SIZES = [(1600, 900), (1280, 800), (900, 560)]

RESULTS = []


def check(name, ok, detail=""):
    RESULTS.append((name, bool(ok), detail))
    print("  %s %s%s" % ("PASS" if ok else "FAIL", name, (" -- " + detail) if detail else ""))


def seed_daily_profile_many():
    """D.seed_daily_profile() seeds TWO daily shoes -- enough for the C8 path, but two rows can
    never overflow the 19 rows the fixed world shows (maxOffset = entries - visibleRows = 0), so
    the list's scroll track (R5) is never drawn and the probe measures empty space. Same _shoe()
    shape, more of them: 24 rows > 19 visible, so the track and the thumb exist and R5 measures
    the track's own geometry."""
    prof = D.seed_daily_profile()
    prof["dailyShoes"] = [D._shoe(D.TODAY, 4242 + i, 6) for i in range(24)]
    saves = os.path.join(V.home, ".local/share/blackjack/saves")
    with open(os.path.join(saves, "player_profile.json"), "w") as f:
        json.dump(prof, f)


def table_green(rgb):
    """The replay's table fill is sf::Color(15,50,30) -> (0.059,0.196,0.118); the backdrop is
    dark and near-neutral (measured luma 0.078). Green-dominant is the table, not the backdrop."""
    r, g, b = rgb
    return g > 0.12 and g > r + 0.05 and g > b + 0.02


def white_on_navy(rgb):
    """The legend is sf::Color::White on the navy bar (0.078,0.078,0.118). White glyphs raise
    RED the most (the bar's own red is its lowest channel), so the discriminator is red: a band
    carrying glyphs reads r >= 0.13 while the bare bar reads 0.078 and the table 0.059. The
    blue channel is NOT a discriminator -- the bar's blue (0.118) already exceeds a glyph-free
    band's red, which is why the luma probe the first version used read 0.0926 on a bare bar
    and failed against D.NOINK = 0.086. The threshold sits at 0.11, not 0.13: measured, a
    1280x800 / 900x560 band over a few glyphs reads r 0.128-0.129 (the glyphs cover only part
    of a letterboxed band), while the bare bar and the table stay at 0.078 / 0.059."""
    r, g, b = rgb
    return r > 0.11 and r >= g - 0.02


def panel_navy(rgb):
    """The analysis panel's fill is sf::Color(15,15,25) -> (0.0588,0.0588,0.0980). The backdrop
    clear is sf::Color(20,20,30) -> (0.0784,0.0784,0.1176) -- one step lighter in EVERY channel,
    which is what makes the two separable: red under 0.07 is the panel, red ~0.078 is empty
    space. Measured in the red run: (0.059,0.059,0.098) at 1600x900 (panel there) vs
    (0.078,0.078,0.118) at 1280x800 and 900x560 (the panel sat at world x 1000 / 620 instead)."""
    r, g, b = rgb
    return r < 0.07 and b > r


def gold(rgb):
    """The scroll thumb and the step-summary line are sf::Color(255,215,0): red and green high,
    blue far below both. Nothing else on these screens reads gold."""
    r, g, b = rgb
    return r > 0.5 and g > 0.4 and b < g - 0.2


def scroll_track_grey(rgb):
    """The list's scroll track fill is sf::Color(60,60,80) -> (0.235,0.235,0.313): every channel
    in the 0.2-0.35 band with blue highest. The backdrop it replaces is (0.078,0.078,0.118) --
    every channel under 0.12 -- so a window-sized track leaves this band reading backdrop."""
    r, g, b = rgb
    return min(rgb) > 0.18 and max(rgb) < 0.4 and b >= r


def scroll_marker(rgb):
    """Either half of the scroll track: its grey fill or the gold thumb drawn over it (the thumb's
    position depends on the scroll offset, so a band accepts either)."""
    return scroll_track_grey(rgb) or gold(rgb)


def slider_track(rgb):
    """The round-slider track fill is sf::Color(40,40,50) -> (0.157,0.157,0.196): red and green
    level above 0.13 with blue highest. Neither the backdrop (0.078,0.078,0.118) nor the table it
    is drawn over (0.059,0.196,0.118, green-dominant) reaches that: measured in the red run the
    band read (0.063,0.195,0.123) at 1280x800 (the track sat at world y 650, so this is bare
    table) and (0.078,0.078,0.118) at 900x560 (bare backdrop)."""
    r, g, b = rgb
    return r > 0.13 and b > r and g < 0.22


def gold_count(path, geom_str):
    """How many pixels in a band are GOLD under the predicate above -- a COUNT, not a mean.

    R8's ink probe was vacuous: the bare table green it replaces reads luma ~0.14-0.16, already
    above INK 0.095, so it reports PASS on a band that carries no summary at all. Nothing on
    these screens -- backdrop (0.078,0.078,0.118), table (0.059,0.196,0.118), panel, bar -- is
    gold, so a count of the summary text's own colour (sf::Color(255,215,0)) cannot report ink
    that is not there. PIL rather than ImageMagick: the repo already uses PIL in
    check_u3_u11.py, and `compare -metric AE` counts the DIFFERENCE of two images, not the
    pixels of one."""
    from PIL import Image
    w, h, x, y = (int(v) for v in geom_str.replace("x", " ").replace("+", " ").split())
    try:
        img = Image.open(path).convert("RGB").crop((x, y, x + w, y + h))
    except Exception:
        return -1
    return sum(1 for (r, g, b) in img.getdata() if gold((r / 255.0, g / 255.0, b / 255.0)))


def main():
    seed_daily_profile_many()
    before = D.profile_daily_fields()

    # Resolve the navigation rows ONCE, in the 1600x900 dump (the Replay screens are fixed-world;
    # a 900x560 dump prints a SCALED table for the window-sized screens -- the letterbox trap).
    ROWS = V.layout("1600x900")

    # The Replay list's row 0, derived from ReplayLayout's constants -- the same four the C++
    # draws with (kListLeftX 50 / kListRightX 1250 / kRowTopStart 120 / kRowHeight 40). historyRowTop()
    # is size-independent in BOTH the broken and the fixed basis, so this click opens the PLAYING
    # screen pre-fix and post-fix, which is what lets R1-R4 / R7-R9 show the difference.
    ROW0_X = (K_LIST_LEFT_X + K_LIST_RIGHT_X) / 2.0  # 650
    ROW0_Y = K_ROW_TOP_START + K_ROW_HEIGHT / 2.0    # 140

    def replay_row_center(Ww, Wh):
        px, py = V.world_to_screen(Ww, Wh)(ROW0_X, ROW0_Y)
        return int(round(px)), int(round(py))

    for (Wp, Hp) in SIZES:
        tag = "%dx%d" % (Wp, Hp)
        # ---- launch 1: the REPLAY PLAYING screen (menu row by name, then the list's row 0) ----
        proc, w = D.launch()
        if not w:
            check("window %s" % tag, False, "no window -- see " + D.LOG)
            return 1
        V.resize(w, Wp, Hp)
        ox, oy = D.win_origin(w)
        Ww, Wh = V.win_size(w)
        # The main menu, for R9's drift control, is what a fresh launch shows BEFORE any click
        # (the seeded profile carries a committed name, so name entry is skipped -- harness.seed_profile's
        menu = V.shot("rs_%s_menu" % tag)
        # The path that is size-independent: the main menu's ReviewHistory row (resolved BY NAME
        # from the layout dump) opens the Replay history list, and the list's OWN row 0 -- derived
        # from ReplayLayout's constants, mapped through this window's letterbox -- loads that shoe
        # into the PLAYING screen (Replay::processEvents' hovered-row click, which loads the shoe
        # under the cursor). The C8 path above never reaches it: measured, its rs_*_playing.png
        # read bare backdrop at 1600x900 and 1280x800 and the DAILY list at 900x560.
        V.click(w, *D.row_center(ox, oy, Ww, Wh, ROWS, "main", "ReviewHistory"))
        time.sleep(1.4)
        V.click(w, *replay_row_center(Ww, Wh))
        time.sleep(1.6)
        playing = V.shot("rs_%s_playing" % tag)
        D.stop(proc, w)

        # ---- launch 2: the REPLAY'S OWN history list (ReplayView::drawHistoryList) ------------
        # A fresh launch rather than an Escape walk: the list is opened from the MAIN MENU by the
        # ReviewHistory row (loadHistory(longHistory, dailyShoes, tournamentShoes)), and with the
        # career history empty historybrowser::preferredOpen() falls to the first non-empty source,
        # which is the seeded Daily one -- 24 rows, so the scroll track exists. The dailysummary
        # History row above is the DAILY list, drawn by GameRenderer::drawDailyHistory with its
        # own row geometry; probing that one for Replay bands measures a different screen.
        proc, w = D.launch()
        if not w:
            check("window %s" % tag, False, "no window -- see " + D.LOG)
            return 1
        V.resize(w, Wp, Hp)
        ox, oy = D.win_origin(w)
        Ww, Wh = V.win_size(w)
        time.sleep(1.0)
        V.click(w, *D.row_center(ox, oy, Ww, Wh, ROWS, "main", "ReviewHistory"))
        time.sleep(1.2)
        listing = V.shot("rs_%s_list" % tag)

        # R0: the window is ALIVE before any 0-diff is trusted -- the list's instructions line.
        band = D.geom(ox, oy, Ww, Wh, 60.0, 66.0, 1100.0, 86.0)
        luma = D.mean_luma(listing, band)
        check("R0 baseline ink at %s: the instructions band carries ink (window alive)" % tag,
              luma > D.INK, "luma=%.4f (threshold %.3f) over %s" % (luma, D.INK, band))

        # R1: the table fills the world -- bottom-right band is table green, not backdrop.
        band = D.geom(ox, oy, Ww, Wh, 1400.0, 820.0, 1590.0, 890.0)
        rgb = D.mean_pixel(playing, band)
        check("R1 table fills the world at %s: bottom-right band reads table green" % tag,
              table_green(rgb), "mean rgb=(%.3f,%.3f,%.3f) over %s" % (rgb[0], rgb[1], rgb[2], band))

        # R2: the analysis panel occupies world x 1320-1580 (interior navy, not backdrop).
        band = D.geom(ox, oy, Ww, Wh, 1330.0, 300.0, 1570.0, 400.0)
        rgb = D.mean_pixel(playing, band)
        check("R2 analysis panel occupies world x 1320-1580 at %s" % tag,
              panel_navy(rgb), "mean rgb=(%.3f,%.3f,%.3f) over %s" % (rgb[0], rgb[1], rgb[2], band))

        # R3: the control bar occupies world y 785-845. Its fill is sf::Color(20,20,30) -- the
        # SAME colour as the backdrop clear -- so the fill cannot be seen; what is seen is the
        # white status line the bar carries at world (70, controlsTop-15) = (70, 825). The old
        # basis put that line at world y 725 at 1280x800 and y 485 at 900x560, so the band here
        # read bare backdrop.
        band = D.geom(ox, oy, Ww, Wh, 70.0, 826.0, 260.0, 840.0)
        rgb = D.mean_pixel(playing, band)
        check("R3 control bar occupies world y 785-845 at %s" % tag,
              white_on_navy(rgb), "mean rgb=(%.3f,%.3f,%.3f) over %s" % (rgb[0], rgb[1], rgb[2], band))

        # R4: the slider track sits at world y 750-766. Its fill is sf::Color(40,40,50) ->
        # (0.157,0.157,0.196), one step lighter than the backdrop in every channel, and it is
        # drawn OVER the table (0.059,0.196,0.118) -- so the discriminator is "not green": the
        # table is green-dominant, the track never is. Measured in the red run: the track sat at
        # world y 650 at 1280x800 (band here read table green 0.063,0.195,0.123) and at world
        # y 410 at 900x560 (band here read backdrop 0.078,0.078,0.118).
        band = D.geom(ox, oy, Ww, Wh, 300.0, 750.0, 1300.0, 766.0)
        rgb = D.mean_pixel(playing, band)
        check("R4 slider track sits at world y 750-766 at %s" % tag,
              slider_track(rgb), "mean rgb=(%.3f,%.3f,%.3f) over %s" % (rgb[0], rgb[1], rgb[2], band))

        # R5: the list's scroll track spans world y 120-900 at x 1258-1268 (kListRightX 1250 + 8,
        # the drawn trackX/trackW). The probe is a pair of bands, top (y 120-140) and bottom
        # (y 880-899): each must carry the track -- either its grey (sf::Color 60,60,80 ->
        # 0.235,0.235,0.313) or the gold thumb drawn over it (sf::Color 255,215,0), whose
        # position depends on the scroll offset, so the pair accepts either. What the old basis
        # breaks is the SPAN: a track sized to the window stops at world y 560 at 900x560 and
        # y 800 at 1280x800, so the bottom band there reads backdrop (0.078,0.078,0.118).
        top = D.geom(ox, oy, Ww, Wh, 1258.0, 120.0, 1268.0, 140.0)
        bot = D.geom(ox, oy, Ww, Wh, 1258.0, 880.0, 1268.0, 899.0)
        rgbT = D.mean_pixel(listing, top)
        rgbB = D.mean_pixel(listing, bot)
        check("R5 scroll track spans world y 120-900 at x 1258-1268 at %s" % tag,
              scroll_marker(rgbT) and scroll_marker(rgbB),
              "top rgb=(%.3f,%.3f,%.3f) gold thumb, bottom rgb=(%.3f,%.3f,%.3f) track grey over %s / %s" %
              (rgbT[0], rgbT[1], rgbT[2], rgbB[0], rgbB[1], rgbB[2], top, bot))

        # R6: history row 0's slot lands at world y 120-160 (kRowTopStart 120, kRowHeight 40).
        band = D.geom(ox, oy, Ww, Wh, K_LIST_LEFT_X, K_ROW_TOP_START,
                      K_LIST_RIGHT_X, K_ROW_TOP_START + K_ROW_HEIGHT)
        luma = D.mean_luma(listing, band)
        check("R6 history row 0 lands at world y 120-160 at %s" % tag,
              luma > D.INK, "luma=%.4f (threshold %.3f) over %s" % (luma, D.INK, band))

        # R7: the legend's right edge lands at world x 1530 (worldW - 70). The legend is
        # default-white text on the navy bar (sf::Color 20,20,30 -> 0.078,0.078,0.118), so the
        # discriminator is the COLOUR, not luma: the bare bar reads luma 0.086, above D.NOINK,
        # and the table behind it 0.14, above D.INK -- an ink probe measures the wrong thing.
        # Left band = inside the text (its right edge is at world 1530), right band = past the
        # edge, inside the bar's right margin (the bar spans x 60..1540), so it must read NOT-white.
        left = D.geom(ox, oy, Ww, Wh, 1450.0, 826.0, 1525.0, 840.0)
        right = D.geom(ox, oy, Ww, Wh, 1535.0, 826.0, 1539.0, 840.0)
        rgbL = D.mean_pixel(playing, left)
        rgbR = D.mean_pixel(playing, right)
        check("R7 legend right edge lands at world x 1530 at %s" % tag,
              white_on_navy(rgbL) and not white_on_navy(rgbR),
              "left rgb=(%.3f,%.3f,%.3f) white glyphs, right rgb=(%.3f,%.3f,%.3f) bare bar" %
              (rgbL[0], rgbL[1], rgbL[2], rgbR[0], rgbR[1], rgbR[2]))

        # R8: the step-summary line lands at world y 720 (geometryFor's summaryTop = worldH - 180).
        # NOT an ink probe: measured, the bare table green this band replaces reads luma ~0.14-0.16,
        # already above INK 0.095, so an luma check here passes on a band with no summary in it --
        # the old R8 was vacuous by construction. The summary text is sf::Color(255,215,0) and
        # NOTHING else on these screens is gold, so the count of gold pixels is the probe: >= 1 at
        # the world y the fixed basis draws, 0 at the window y the broken basis draws (380 at
        # 900x560, 320 at 1280x800 -- both mid-table, where the summary is nowhere).
        band = D.geom(ox, oy, Ww, Wh, 60.0, 718.0, 700.0, 736.0)
        n_gold = gold_count(playing, band)
        check("R8 step-summary line lands at world y 720 at %s (gold-pixel count, not luma)" % tag,
              n_gold >= 1, "gold pixels=%d (need >= 1) over %s" % (n_gold, band))

        # R9: the drift control -- the SAME R1 band on the main menu (captured in this size's
        # first launch, three Escapes back) reads NOT-table-green. Without this, a probe that
        # reports "table green" everywhere -- e.g. one pointed at the wrong window, or a stale
        # shot -- passes every other check without measuring the Replay at all.
        bandR1 = D.geom(ox, oy, Ww, Wh, 1400.0, 820.0, 1590.0, 890.0)
        rgb = D.mean_pixel(menu, bandR1)
        check("R9 drift control at %s: the R1 band on the main menu is NOT table green" % tag,
              not table_green(rgb), "mean rgb=(%.3f,%.3f,%.3f) over %s" % (rgb[0], rgb[1], rgb[2], bandR1))

        D.stop(proc, w)

    # R10: the visit books nothing, and no corrupt-relocated profile masquerades as a screenshot.
    after = D.profile_daily_fields()
    corrupt = subprocess.run(["find", V.home, "-name", "*.corrupt.*"], capture_output=True, text=True)
    check("R10 the visit books nothing and no .corrupt. file appears",
          after == before and not corrupt.stdout.strip(),
          "%s -> %s ; corrupt files: %r" % (before, after, corrupt.stdout.strip()))

    failed = [n for (n, ok, _d) in RESULTS if not ok]
    print("\n%d/%d checks passed" % (len(RESULTS) - len(failed), len(RESULTS)))
    if failed:
        print("FAILED: " + "; ".join(failed))
    print("temp home:", V.home)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())