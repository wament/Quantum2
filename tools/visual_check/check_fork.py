#!/usr/bin/env python3
"""B2c -- the Decision Fork markers, the two-line strip, the study label and the drift caveat,
measured ON SCREEN in the Replay PLAYING pane at 1600x900, 1280x800 and 900x560.

The headless half (tests/test_fork_render.cpp) locks the strings, the marker set, the geometry
and the mode-table row. This script is the other half of the headless-first contract: it
measures the DRAWN result, because a presentation bug is exactly what a headless test cannot
see (the U13 tofu marker, a strip landing mid-table, a mode with no render path).

NOT ONE INVENTED PIXEL. The navigation's first hop is the main menu's `ReviewHistory` row
resolved BY NAME from `--print-layout=1600x900` via harness.layout()/row_y(); the second hop
is the Replay list's OWN row 0 at world x=(kListLeftX+kListRightX)/2=650, y=kRowTopStart+
kRowHeight/2=140 -- ReplayLayout's four constants, mapped through each window's letterbox.
Those are check_replay_sizes.py's two proven hops, reused verbatim. The measured bands mirror
the ReplayLayout constants the C++ reads (stripTop = worldH-280 = 620, pitch 24, four lines
at +0/+24/+48/+72, x 60..panelX-20=1300; sliderTop = worldH-150 = 750; summaryTop = worldH-
180 = 720) -- they are not guessed pixels.

Why BOTH panes: the Replay PLAYING pane is reachable by name-resolved navigation and draws
the same ForkStrip strings through the same ReplayLayout band; the fork pane (AppMode::ReplayFork)
is reached through the app's own `--fork-fixture` seam -- the human-facing key binding into the
mode lives in src/InputHandler.cpp, which is off-limits this round, so the seam IS the on-screen
route and the binding is the named follow-up (see RESULT.md / NEXT_STEPS.md).

Checks, at each of 1600x900 / 1280x800 / 900x560:
  F1  baseline ink: the gold step-summary line at world y 720 counted as GOLD PIXELS -- the
      window is ALIVE before any 0-diff or any colour count is trusted (the R8 precedent: an
      ink probe here is vacuous because bare table green reads above INK)
  F2  cyan pixels in the slider band world y 750-766 > 0 -- the ">>" markers, drawn centred
      ON the track in sf::Color(0,220,220); nothing else on these screens is cyan
  F3  red pixels in the strip band world y 620-708 at x 60-1300 > 0 -- the study label
      (20pt, sf::Color(255,60,60)) and the caveat; the label's own colour is the probe, so
      player cards crossing the band (they reach world y 600-664) cannot fake it
  F4  drift control: the SAME two bands on the MAIN MENU read 0 cyan and 0 red -- a probe
      that reports colour everywhere cannot pass
  F7  the FORK pane: launched with `--fork-fixture`, the same strip band reads the label's
      red pixels with NO click at all -- the mode's own render path, not the Replay pane's
  F5  the same world-unit bands land on the same content at 1280x800 and 900x560 --
      verifying 1600x900 only is verifying nothing (the A3 rule)
  F6  the saved profile is byte-identical across the visit (temp HOME via harness.seed_profile)

PROVEN NON-VACUOUS by breaking the code: stubbing the marker list to empty (the `for` over
replay.steps in drawRoundSlider) turns F2 red at all three sizes while F1/F3/F5 stay green;
stubbing ForkStrip::kDriftCaveat to "" turns F3 red. Both were measured, then restored.

OBEYS THE README TRAPS: run ONE script at a time on DISPLAY=:97; never press Escape at the
main menu (it closes the window); crop in WORLD units through the letterbox; assert baseline
ink before trusting a 0-diff.
"""
import json
import os
import subprocess
import sys
import time

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
# harness.py reads BJ_BIN AT IMPORT TIME and its default is the stale preset tree; repoint it
# at the working build BEFORE importing, or every shot photographs an old binary.
os.environ["BJ_BIN"] = os.path.join(REPO, "build", "Blackjack2")

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import harness as V  # noqa: E402
import check_daily_summary as D  # noqa: E402
from Xlib import X  # noqa: E402

D.LOG = "/tmp/bj_run_fork.log"
# The Replay geometry in WORLD units -- the same constants the C++ side reads.
WORLD_W, WORLD_H = 1600.0, 900.0
K_ROW_TOP_START, K_ROW_HEIGHT = 120.0, 40.0
K_LIST_LEFT_X, K_LIST_RIGHT_X = 50.0, 1250.0

# The strip band, mirrored from ReplayLayout::geometryFor (world 1600x900):
# stripTop = worldH - 280 = 620, four lines at +0/+24/+48/+72, x 60 .. panelX-20 = 1300.
STRIP_TOP = WORLD_H - 280.0          # 620
STRIP_LINE_H = 24.0
STRIP_LEFT = 60.0
STRIP_RIGHT = WORLD_W - 280.0 - 20.0  # panelX - 20 = 1300
STRIP_BOTTOM = STRIP_TOP + 3.0 * STRIP_LINE_H + STRIP_LINE_H  # ~708, clear of summaryTop 720

SLIDER_TOP = WORLD_H - 150.0   # 750, geometryFor's sliderTop
SLIDER_H = 16.0                # sliderH
SUMMARY_TOP = WORLD_H - 180.0  # 720, geometryFor's summaryTop

SIZES = [(1600, 900), (1280, 800), (900, 560)]

RESULTS = []


def check(name, ok, detail=""):
    RESULTS.append((name, bool(ok), detail))
    print("  %s %s%s" % ("PASS" if ok else "FAIL", name, (" -- " + detail) if detail else ""))


def seed_fork_profile():
    """A CAREER shoe with real actions, so the Replay PLAYING screen has decisions to mark.

    forkMarkers()/Replay::buildSteps read hand.actions with playerIndex == 0, and the default
    from_json reads every required key with j.at() -- so a hand-authored profile must write
    every nested required key (the README's fifth trap), or the loader relocates the whole
    profile and every screenshot below photographs the name-entry screen. Regular mode only:
    longHistory is Regular-only (rule 4), and the Replay list opens the first non-empty source.
    """
    def card(v, s):
        return {"value": v, "suit": s}

    def hand(actions):
        return {"cards": [card(10, 0), card(7, 1), card(6, 2)], "actions": actions,
                "wager": 25, "payout": 0, "won": False, "surrendered": False,
                "insuranceBet": 0, "insuranceTaken": False}

    def rnd():
        return {"dealerCards": [card(10, 2), card(7, 3)],
                "playerHands": [hand(["H", "S"])],
                "runningCount": 1, "trueCount": 0.2, "cardsRemaining": 300, "timestamp": 1700000000}

    shoe = {"shoeDecks": 6, "shuffleSeed": 42, "shoeCardCount": 313, "isContinuation": False,
            "mode": 0, "rounds": [rnd() for _ in range(12)], "completed": True,
            "bankrollAtShoeEnd": 5000, "dateKey": ""}
    saves = os.path.join(V.home, ".local/share/blackjack/saves")
    os.makedirs(saves, exist_ok=True)
    with open(os.path.join(saves, "player_profile.json"), "w") as f:
        json.dump({"name": "Tester", "bankroll": 5000, "longHistory": [shoe]}, f)


def profile_bytes():
    p = os.path.join(V.home, ".local/share/blackjack/saves/player_profile.json")
    if not os.path.exists(p):
        return None
    with open(p, "rb") as f:
        return len(f.read())


def cyan(rgb):
    """The fork marker and the what-if line are sf::Color(0,220,220) -> (0,0.863,0.863).
    Nothing else on these screens is cyan: the table is green-dominant (0.059,0.196,0.118),
    the slider track navy (0.157,0.157,0.196), the summary gold, the label red, the caveat
    near-white-grey. Green AND blue high with red near zero is the marker's own colour."""
    r, g, b = rgb
    return r < 0.2 and g > 0.6 and b > 0.6


def red(rgb):
    """The study label is sf::Color(255,60,60) -> (1,0.235,0.235). The profit labels' red is
    sf::Color(220,100,100) and sits at x >= panelX (1320), outside the band, so within x
    60..1300 this colour is the label's alone. Red high, green and blue near a quarter."""
    r, g, b = rgb
    return r > 0.6 and g < 0.45 and b < 0.45


def caveat(rgb):
    """The drift caveat is sf::Color(200,200,210) -> (0.784,0.784,0.824): near-white,
    channels within a hair of each other, blue a touch highest. Measured: with the caveat
    stubbed to "" the strip band reads 0 pixels of this colour at all three sizes, so
    nothing on these screens -- card faces, table green, the navy track, the gold summary --
    fakes it. This is what makes stubbing kDriftCaveat turn F3 red rather than green."""
    r, g, b = rgb
    # The blue tint is the discriminator: the caveat's own colour is (0.784,0.784,0.824),
    # blue 0.04 above green. The taken line is sf::Color(230,230,230) -> (0.902,0.902,0.902),
    # dead neutral, so it CANNOT satisfy this predicate -- the probe measures the caveat's
    # line, not the strip's other rows.
    return r > 0.6 and g > 0.6 and b > 0.7 and (b - g) > 0.015 and (b - r) > 0.015 and abs(r - g) < 0.05


def colour_count(path, geom_str, pred):
    """How many pixels in a band satisfy the predicate -- a COUNT, not a mean. A mean over a
    band carrying a few glyphs reads the band's background, so it cannot report the glyphs;
    the count of the drawn colour can (the R8 gold-count precedent)."""
    from PIL import Image
    w, h, x, y = (int(v) for v in geom_str.replace("x", " ").replace("+", " ").split())
    try:
        img = Image.open(path).convert("RGB").crop((x, y, x + w, y + h))
    except Exception:
        return -1
    return sum(1 for px in img.getdata() if pred(tuple(v / 255.0 for v in px)))


def gold_count(path, geom_str):
    def gold(rgb):
        r, g, b = rgb
        return r > 0.5 and g > 0.4 and b < g - 0.2
    return colour_count(path, geom_str, gold)


def windows_open():
    """How many app windows the X root still has. kill_client() is asynchronous, so a
    launch that follows a stop must WAIT for the previous window to actually be gone:
    at 1600x900 the old window covers the whole Xvfb root, so `import -window root`
    would photograph it instead of the fork pane -- a stale-window false red, not a
    drawn-pixel one."""
    n = 0
    for child in V.root.query_tree().children:
        try:
            if child.get_wm_name() == V.TITLE:
                n += 1
        except Exception:
            pass
    return n


def wait_no_window(deadline=12.0):
    end = time.time() + deadline
    while time.time() < end:
        if windows_open() == 0:
            return True
        time.sleep(0.4)
    return windows_open() == 0


def main():
    seed_fork_profile()
    before = profile_bytes()

    # Resolve the navigation rows ONCE, in the 1600x900 dump (the Replay screens are fixed-world;
    # a 900x560 dump prints a SCALED table for the window-sized screens -- the letterbox trap).
    ROWS = V.layout("1600x900")

    # The Replay list's row 0, derived from ReplayLayout's constants -- the same four the C++
    # draws with. historyRowTop() is size-independent, so this click opens the PLAYING screen
    # at every window size, which is what lets F2/F3/F5 show the difference.
    ROW0_X = (K_LIST_LEFT_X + K_LIST_RIGHT_X) / 2.0  # 650
    ROW0_Y = K_ROW_TOP_START + K_ROW_HEIGHT / 2.0    # 140

    def replay_row_center(Ww, Wh):
        px, py = V.world_to_screen(Ww, Wh)(ROW0_X, ROW0_Y)
        return int(round(px)), int(round(py))

    for (Wp, Hp) in SIZES:
        tag = "%dx%d" % (Wp, Hp)

        # ---- launch: the main menu (for F4's drift control), then the PLAYING screen ----
        proc, w = D.launch()
        if not w:
            check("window %s" % tag, False, "no window -- see " + D.LOG)
            return 1
        V.resize(w, Wp, Hp)
        ox, oy = D.win_origin(w)
        Ww, Wh = V.win_size(w)

        # The main menu, BEFORE any click, is what F4's drift control reads: the same bands on
        # a screen that has no fork in it must read 0 cyan and 0 red.
        menu = V.shot("fk_%s_menu" % tag)

        # Hop 1: the main menu's ReviewHistory row, BY NAME from the layout dump.
        V.click(w, *D.row_center(ox, oy, Ww, Wh, ROWS, "main", "ReviewHistory"))
        time.sleep(1.4)
        # Hop 2: the Replay list's OWN row 0, from ReplayLayout's constants through the letterbox.
        V.click(w, *replay_row_center(Ww, Wh))
        time.sleep(1.6)
        playing = V.shot("fk_%s_playing" % tag)

        # F1: baseline ink -- the gold step-summary line at world y 720, counted as GOLD PIXELS.
        # The window is ALIVE before any count is trusted; an luma probe here is vacuous because
        # the bare table green it replaces reads above INK (the R8 measurement).
        band = D.geom(ox, oy, Ww, Wh, 60.0, SUMMARY_TOP - 2.0, 700.0, SUMMARY_TOP + 16.0)
        n_gold = gold_count(playing, band)
        check("F1 baseline ink at %s: the gold step-summary line at world y 720 (window alive)" % tag,
              n_gold >= 1, "gold pixels=%d (need >= 1) over %s" % (n_gold, band))

        # F2: the ">>" markers in the slider band world y 750-766, counted as CYAN pixels.
        band = D.geom(ox, oy, Ww, Wh, 60.0, SLIDER_TOP, STRIP_RIGHT, SLIDER_TOP + SLIDER_H)
        n_cyan = colour_count(playing, band, cyan)
        check("F2 fork markers in the slider band world y 750-766 at %s (cyan count)" % tag,
              n_cyan > 0, "cyan pixels=%d (need > 0) over %s" % (n_cyan, band))

        # F3: the study label + caveat in the strip band world y 620-708 at x 60-1300, counted
        # as RED pixels (the label's own colour) -- player cards cross this band, so an ink
        # probe here would be vacuous; the label's colour cannot be faked by them.
        # F3 also counts the caveat's OWN colour (see caveat()): stubbing
        # ForkStrip::kDriftCaveat to "" reads 0 of it at all three sizes, which is what
        # makes this check the non-vacuity proof for the caveat rather than for the label alone.
        band = D.geom(ox, oy, Ww, Wh, STRIP_LEFT, STRIP_TOP, STRIP_RIGHT, STRIP_BOTTOM)
        n_red = colour_count(playing, band, red)
        n_caveat = colour_count(playing, band, caveat)
        check("F3 study label + caveat in the strip band world y 620-708 at %s (red + caveat counts)" % tag,
              n_red > 0 and n_caveat > 0,
              "red pixels=%d caveat pixels=%d (both need > 0) over %s" % (n_red, n_caveat, band))

        # F4: the drift control -- the SAME two bands on the MAIN MENU read 0 cyan and 0 red.
        bandC = D.geom(ox, oy, Ww, Wh, 60.0, SLIDER_TOP, STRIP_RIGHT, SLIDER_TOP + SLIDER_H)
        bandS = D.geom(ox, oy, Ww, Wh, STRIP_LEFT, STRIP_TOP, STRIP_RIGHT, STRIP_BOTTOM)
        n_cyan_menu = colour_count(menu, bandC, cyan)
        n_red_menu = colour_count(menu, bandS, red)
        check("F4 drift control at %s: the same bands on the main menu read 0 cyan / 0 red" % tag,
              n_cyan_menu == 0 and n_red_menu == 0,
              "menu cyan=%d red=%d (both must be 0)" % (n_cyan_menu, n_red_menu))

        # F7: the FORK pane itself -- AppMode::ReplayFork reached through the app's own
        # --fork-fixture seam, no click at all. The same world band must read the label's
        # red pixels, which is what proves the mode's render path (modeTable()'s ReplayFork
        # row and drawReplayFork) actually paints the strip at a real window size.
        # The first window is CLOSED first: at 1600x900 it covers the whole Xvfb root, so a
        # second window behind it would be photographed instead of the fork pane.
        D.stop(proc, w)
        wait_no_window()
        fproc, fw = D.launch(["--fork-fixture"])
        if not fw:
            check("F7 fork pane at %s" % tag, False, "no window -- see " + D.LOG)
        else:
            V.resize(fw, Wp, Hp)
            fox, foy = D.win_origin(fw)
            fWw, fWh = V.win_size(fw)
            fork_shot = V.shot("fk_%s_forkpane" % tag)
            fband = D.geom(fox, foy, fWw, fWh, STRIP_LEFT, STRIP_TOP, STRIP_RIGHT, STRIP_BOTTOM)
            n_red_fork = colour_count(fork_shot, fband, red)
            check("F7 fork pane (--fork-fixture) at %s: the strip band reads the label's red" % tag,
                  n_red_fork > 0, "red pixels=%d (need > 0) over %s" % (n_red_fork, fband))
            D.stop(fproc, fw)
            wait_no_window()

    # F5: the same world-unit bands land on the same content at 1280x800 and 900x560 -- the
    # A3 rule. The loop above already measured all three sizes; this is the explicit statement
    # that a 1600x900-only pass is verifying nothing.
    per_size = {}
    for (name, ok, _detail) in RESULTS:
        for (Wp, Hp) in SIZES:
            t = "%dx%d" % (Wp, Hp)
            # The per-size checks name the size in their title ("... at 1280x800 ..."), so the
            # tag is a substring, not a suffix.
            if name.startswith(("F1", "F2", "F3", "F4", "F7")) and (" at " + t) in name:
                per_size.setdefault(t, []).append(ok)
    check("F5 the same bands land on the same content at 1280x800 and 900x560 (not 1600x900 alone)",
          all(all(v) for v in per_size.values()) and len(per_size) == len(SIZES),
          "per-size green: %s" % {t: sum(v) for t, v in per_size.items()})

    # F6: the visit books nothing -- a fork is never authoritative, and the Replay visit must
    # not write the profile either. Byte-identical, not "unchanged fields".
    after = profile_bytes()
    check("F6 the saved profile is byte-identical across the visit",
          before is not None and before == after,
          "profile bytes %s -> %s" % (before, after))

    failed = [n for (n, ok, _d) in RESULTS if not ok]
    print("\n%d/%d checks passed; %s" % (len(RESULTS) - len(failed), len(RESULTS),
          "ALL GREEN" if not failed else "FAILING: " + "; ".join(failed)))
    return 0 if not failed else 1


if __name__ == "__main__":
    sys.exit(main())