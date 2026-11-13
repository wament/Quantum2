#!/usr/bin/env python3
"""IDEAS.md #4 milestone 4a -- sharing a shoe RECORD, measured on screen.

A shoe CODE shares how to BUILD a shoe. A shared ShoeRecord shares what HAPPENED on one, and it
carries the cards, so Replay can play it with no seed and no code. This measures the two keys that
move a record across the clipboard boundary from the history list:

    C  copy the selected shoe's record
    V  paste a record someone shared, landing it as a guest

Checks:
  S1  Review History opens the list -- the instructions band carries ink (the window is alive)
  S2  control: the status band carries NO ink before anything is copied or pasted -- this runs
      FIRST, because a copy writes that line, and measuring "empty" afterwards measures the copy
  S3  pressing C fires the record copy: the log names it with a non-zero byte count
  S3b the copy answers ON SCREEN: the status band gains ink
  S4  pressing V with no shoe on the clipboard is REFUSED OUT LOUD: the log carries the refusal
      AND the status band's text CHANGES (a silent no-op on a 24 KB paste reads as a broken key)
  S5  the visit books NOTHING: the profile's Daily fields are unchanged
  S5b NOTHING is corrupted: no .corrupt. file appears in the home. The loader's relocation --
      "a throw means relocate the profile and start fresh" -- is the hazard this input path is
      designed not to reach, and this is the on-screen half of that claim

WHAT THIS CANNOT MEASURE, STATED RATHER THAN GLOSSED: clipboard CONTENTS are unreadable on this
machine (no xclip/xsel), so S2 measures the LOG LINE -- the artifact of the wiring -- exactly as
C7 in check_daily_summary.py does. The text itself and the whole refusal surface (truncated paste,
out-of-range card, hostile field) are locked headlessly in tests/test_shoe_share.cpp, where they
belong: 24 KB of hostile JSON is not something to type into a window.

The paste's SUCCESS path is therefore not driven from here -- nothing can put a shoe on the
clipboard from outside. It is covered headlessly (parse + the addShoeRecord router) and by S4,
which proves the binding, the parse call, the status line and the message.

OBEYS THE README TRAPS: one script at a time; never Escape at the main menu; click rows rather
than stepping arrow keys; the seeded profile writes every nested key the strict readers want.
"""
import glob
import os
import re
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import harness as V  # noqa: E402
import check_daily_summary as D  # noqa: E402  seeding, launch, crops, the ink probe, check()

D.LOG = "/tmp/bj_run_shoeshare.log"  # launch() reads this module global
V.KEY["c"] = 0x63
V.KEY["v"] = 0x76

check = D.check  # appends to D.RESULTS and prints PASS/FAIL


def instructions_band(ox, oy, Wp, Hp):
    return D.geom(ox, oy, Wp, Hp, 60, 64, 900, 84)


def status_band(ox, oy, Wp, Hp):
    # The line the replay list draws under its instructions: the copy/paste outcome.
    return D.geom(ox, oy, Wp, Hp, 60, 88, 900, 108)


def main():
    D.seed_daily_profile()
    before = D.profile_daily_fields()

    proc, w = D.launch()
    if not w:
        check("S0 window", False, "no window -- see " + D.LOG)
        return 1
    ox, oy = D.win_origin(w)
    Wp, Hp = V.win_size(w)

    # ---- S1: open the history list -------------------------------------------------------------
    V.click(w, *D.row_center(ox, oy, Wp, Hp, D.ROWS, "main", "ReviewHistory"))
    time.sleep(1.4)
    listing = V.shot("ss_1_history_list")
    inst_luma = D.mean_luma(listing, instructions_band(ox, oy, Wp, Hp))
    check("S1 Review History opens the list: the instructions band carries ink",
          inst_luma > D.INK, "instructions band luma=%.4f (threshold %.3f)" % (inst_luma, D.INK))

    # ---- S2: control -- the status band is EMPTY before anything is copied or pasted -------------
    # This must come first: a copy writes the status line, so measuring "empty" afterwards measures
    # the copy, not the absence of one. (The first run of this script measured exactly that, and
    # failed: the band was already full of ink because C had just written it.)
    before_shot = V.shot("ss_2_status_before")
    s2_luma = D.mean_luma(before_shot, status_band(ox, oy, Wp, Hp))
    check("S2 control: the status band carries NO ink before a copy or a paste", s2_luma < D.NOINK,
          "status band luma=%.4f over %s" % (s2_luma, status_band(ox, oy, Wp, Hp)))

    # ---- S3: C copies the selected shoe's RECORD ------------------------------------------------
    V.key(w, "c")
    time.sleep(0.8)
    with open(D.LOG, "r", errors="replace") as f:
        logtext = f.read()
    copy_shot = V.shot("ss_2b_status_after_copy")
    copy_line = re.search(r"Shoe record copied to the clipboard \((\d+) bytes\)", logtext)
    s3_luma = D.mean_luma(copy_shot, status_band(ox, oy, Wp, Hp))
    check("S3 pressing C copies the selected shoe's RECORD: the log names it with a byte count",
          copy_line is not None and int(copy_line.group(1)) > 100,
          "line=%s" % (copy_line.group(0) if copy_line else "ABSENT"))
    check("S3b the copy answers on screen: the status band gains ink", s3_luma > D.INK,
          "status band luma before=%.4f after=%.4f" % (s2_luma, s3_luma))

    # ---- S4: V with no shoe on the clipboard is refused OUT LOUD --------------------------------
    V.key(w, "v")
    time.sleep(0.9)
    with open(D.LOG, "r", errors="replace") as f:
        pastelog = f.read()
    paste_shot = V.shot("ss_3_status_after_paste")
    refused = re.search(r"Shared shoe refused: (.+)", pastelog)
    # The band already carries the copy's message, so the on-screen half measures the message
    # CHANGING, not appearing: the refusal replaces it, which is what the player sees.
    status_ae = D.ae_num(copy_shot, paste_shot, status_band(ox, oy, Wp, Hp))
    check("S4 pressing V with no shoe on the clipboard is refused in the log AND on screen",
          refused is not None and status_ae > 0,
          "refused=%s status-band AE=%d"
          % (repr(refused.group(1)) if refused else "ABSENT", status_ae))

    V.key(w, "Escape")
    time.sleep(0.6)
    D.stop(proc, w)

    # ---- S5: the visit books nothing, and corrupts nothing --------------------------------------
    after = D.profile_daily_fields()
    check("S5 the share visit books NOTHING: Daily fields unchanged", after == before,
          "%s -> %s" % (before, after))
    corrupt = glob.glob(os.path.join(V.home, "**", "*.corrupt.*"), recursive=True)
    check("S5b no .corrupt. profile appears: the loader's relocation never fired",
          not corrupt, "home=%s corrupt=%s" % (V.home, corrupt))

    failed = [n for (n, ok, _d) in D.RESULTS if not ok]
    print("\n%d/%d checks passed" % (len(D.RESULTS) - len(failed), len(D.RESULTS)))
    if failed:
        print("FAILED: " + "; ".join(failed))
    print("temp home:", V.home)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())

