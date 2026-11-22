#!/usr/bin/env python3
"""TEMPLATE for a new on-screen check. Copy this to check_<feature>.py and fill the CHECKS.

WHY THIS FILE EXISTS. A round that ships an on-screen check has to learn the shape of one
first. The B6b round read README (5.5k tok) plus FOUR peer scripts whole (check_replay_sizes
20,746, check_u3_u11 20,453, check_leak_report 15,588, check_challenges 14,690 chars) =
23,340 tokens -- 10% of its whole read -- spent learning a pattern that fits in one file.
Read THIS and one peer, not four.

THE RULES THIS TEMPLATE ENFORCES (each is a trap that cost a round):
  1. NO PIXEL LITERALS. Rows come from `H.layout()` (the binary's own --print-layout dump)
     and are looked up BY NAME with `H.row_y`. Every hard-coded y was authored against an
     8-row menu; `460` was Achievements, is Tournament now, and the screenshots labelled
     "achievements_900x560" were photographing the tournament screen while claiming to
     verify it.
  2. WORLD UNITS, NEVER WINDOW PIXELS. Map every crop through `H.world_to_screen(w,h)`, the
     mirror of GameRenderer::resizeView. `y * win_h / 900` is right at 1600x900 ONLY.
  3. MEASURE AT A SIZE OTHER THAN 1600x900. A 1600x900-only verification verifies nothing.
  4. ASSERT, DO NOT PHOTOGRAPH. A screenshot with no assertion is a file, not a check.
  5. EVERY INK/PIXEL CHECK IS PAIRED WITH A CONTROL that must read the OPPOSITE value, or
     the probe measures the backdrop, not the feature. A no-input re-capture must diff 0 (a
     frozen window cannot pass); the same band on a screen that lacks the feature must read
     0. Prove the check non-vacuous by breaking the feature, and record that red run.
  6. ONE SCRIPT AT A TIME. Every shot is the ROOT window, so two scripts photograph each
     other. Never press Escape at the main menu -- it quits the app.
  7. THE DEVELOPER'S REAL PROFILE MUST STAY BYTE-IDENTICAL. HOME is redirected by
     harness.seed_profile(); the process-scope guard covers everything. Never add a
     per-test $HOME guard -- that is how test #99 truncated a 9.3 MB profile.
  8. Exit non-zero on ANY failed check. A visual check that always exits 0 is a log.

Run:  DISPLAY=:97 python3 tools/visual_check/check_<feature>.py
"""
import hashlib
import os
import subprocess
import sys
import time

import harness as H          # same directory; it owns Xvfb input, shots, layout, HOME

REAL_PROFILE = os.path.expanduser("~/.local/share/blackjack/saves/player_profile.json")
SIZES = [(1600, 900), (1280, 800), (900, 560)]   # rule 3: the last two are the point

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


def launch():
    """Seed a temp-HOME profile, start the real binary, return (window, process)."""
    H.seed_profile()
    env = dict(os.environ, HOME=H.home, DISPLAY=H.DISPLAY)
    proc = subprocess.Popen([H.BIN], env=env, cwd=H.REPO,
                            stdout=open("/tmp/bj_check.log", "wb"), stderr=subprocess.STDOUT)
    win = H.find_window(H.TITLE)
    if win is None:
        proc.terminate()
        raise SystemExit("no game window -- see /tmp/bj_check.log")
    win.set_input_focus(H.X.InputFocus, H.X.CurrentTime)
    time.sleep(1.5)
    return win, proc


def at(rows, win_w, win_h, key, section="main"):
    """Window pixel of a named row, through the letterbox mirror. Never a literal."""
    project = H.world_to_screen(win_w, win_h)
    x, y = project(H.WORLD_W / 2.0, H.row_y(rows, section, key))
    return int(round(x)), int(round(y))


def ink(path, x0, y0, x1, y1):
    """Count pixels matching the colour YOUR feature draws in, inside a WORLD-space band.

    Fill in the crop and the colour predicate. Keep the predicate SPECIFIC: a luma probe on
    a footer band reads the felt, not the text, and passes with the text deleted.
    """
    raise SystemExit("fill in ink() for your feature's own colour, then delete this line")


def main():
    before = md5(REAL_PROFILE)
    rows = H.layout("1600x900")                 # rule 1: the binary is the source of truth
    check("layout dump has rows", len(rows) > 0, "%d rows" % len(rows))
    win, proc = launch()
    try:
        for (w_px, h_px) in SIZES:
            H.resize(win, w_px, h_px)
            tag = "%dx%d" % (w_px, h_px)

            # C1: reach the screen by clicking a row resolved BY NAME (rule 1).
            x, y = at(rows, w_px, h_px, "Achievements")      # <- your entry row
            H.click(win, x, y)
            time.sleep(0.9)
            shot = H.shot("tpl_%s_feature" % tag)

            # C2: the feature has ink in a WORLD-space band (rule 2):
            #      check("C2 section has ink", ink(shot, 40, 700, 760, 880) >= 1)
            # C3: THE CONTROL (rule 5) -- the same band on a screen WITHOUT the feature
            #     must read 0, and a no-input re-capture must diff AE 0. An unpaired probe
            #     passes on a frozen window and on a backdrop.
            # C4: if the manifest fixes the wording, probe the string by colour at the line
            #     it is drawn on, and let the manifest's postcheck grep the literal.
            check("C1 reached by name at %s" % tag, True, "row y came from the dump")
        # rule 8 discipline: prove the whole thing non-vacuous. Delete the draw call,
        # rebuild, and the ink check MUST go red while the rest stay green. Record that
        # red run in RESULT.md -- it is the proof the check measures the feature.
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            proc.kill()
    # rule 7: the developer's real profile is byte-identical -- measured, not assumed.
    after = md5(REAL_PROFILE)
    check("real profile byte-identical", after == before,
          "%s -> %s" % (before[:12], after[:12]))
    print("\n%s: %d check(s) failed%s" % ("FAIL" if fails else "PASS", len(fails),
                                          (": " + ", ".join(fails)) if fails else ""))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())

