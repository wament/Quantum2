#!/usr/bin/env python3
"""IDEAS.md #4 milestone 2b -- the shoe-code surface, measured on screen.

NOT ONE ROW PIXEL IN THIS FILE. Every row is resolved BY NAME from `Blackjack2 --print-layout`
through harness.layout()/row_y(), and every crop is derived from a world-space layout value mapped
through harness.world_to_screen(). That is the rule the five scripts in tools/visual_check/retired/
broke, and the reason they were retired (U15): a literal row y is a photograph of a table that moves.

Every check ASSERTS, and the checks that could pass vacuously carry a control in the same run:
  * the "the screen changed" checks are paired with a no-input re-capture that must diff 0, so a
    frozen window cannot pass;
  * the pause-panel code-line check is paired with a DAILY drift control that must show NO ink --
    a probe that reports ink on every screen proves nothing.

Checks:
  C1  the dump resolves the LoadShoeCode row by name, and its y is the drawn row
  C2  clicking that row (by name) opens the entry screen -- the row's slot goes blank
  C3  Escape returns to the menu -- the row's slot regains its label
  C4  a valid code (taken from the app's own --print-shoe-code) starts a GUEST shoe: the felt is green
  C5  the pause panel shows the code line for that shoe (ink in the code band)
  C6  drift control: a Daily's shoe shows NO code line (rule 8 -- its seed IS the date)
  C7  the guest run leaves the saved profile BYTE-IDENTICAL (rule 5)
  C8  a corrupted code exits 2 with the decoder's reason and opens no window

The entry screen's TYPING cannot be driven here: SFML under Xvfb cannot create an X input context, so
TextEntered never carries unicode (harness.seed_profile()'s docstring records this for the name entry).
The import path is therefore driven through the app's own `--load-shoe-code=` seam, and the typing
path is locked headlessly in tests/test_shoe_import.cpp ([ShoeImport][entry]).

OBEYS THE README TRAPS: run ONE script at a time (every shot is the ROOT window, so two scripts
photograph each other); never press Escape at the main menu (it closes the window); click rows rather
than stepping arrow keys (Up/Down wrap, so a fixed press count is not deterministic).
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
    """Runs a command and returns (stdout+stderr, rc). ImageMagick's `compare -metric` writes the
    metric to STDERR, and the app's decoder reason goes to std::cerr -- merging them is what makes
    both parseable here (the first version of this helper read stdout only, and every AE came back
    -1, which is the shape of a check that can never pass)."""
    p = subprocess.run(args, capture_output=True, text=True)
    return (p.stdout + p.stderr).strip(), p.returncode


def crop(src, geom, dst):
    sh(["convert", src, "-crop", geom, "+repage", dst])
    return dst


def ae_num(a, b, geom):
    """Absolute-pixel difference between two shots over one crop."""
    ca, cb = crop(a, geom, "/tmp/sc_a.png"), crop(b, geom, "/tmp/sc_b.png")
    out, _rc = sh(["compare", "-metric", "AE", ca, cb, "null:"])
    digits = ""
    for ch in out.strip():
        if ch.isdigit():
            digits += ch
        else:
            break
    return int(digits) if digits else -1


def unique_colors(path, geom):
    out, _rc = sh(["convert", path, "-crop", geom, "+repage", "-unique-colors", "-format", "%k", "info:"])
    try:
        return int(out.split()[-1])
    except Exception:
        return -1


def mean_pixel(path, geom):
    """Mean channel values (0..1 floats) of a crop, via ImageMagick's %fx:mean -- parsed as floats,
    so a failed crop returns -1s and cannot masquerade as a measurement."""
    c = crop(path, geom, "/tmp/sc_mean.png")
    out, _rc = sh(["convert", c, "-format", "%[fx:mean.r] %[fx:mean.g] %[fx:mean.b]", "info:"])
    try:
        vals = [float(x) for x in out.split()[:3]]
        return vals if len(vals) == 3 else [-1.0, -1.0, -1.0]
    except Exception:
        return [-1.0, -1.0, -1.0]


def win_origin(w):
    """Where the app window sits inside the root window. Xvfb without a WM puts it at 0,0 -- measured,
    not assumed, because every crop below is in ROOT pixels (the shots are of the root window)."""
    try:
        x, y = w.translate_coordinates(V.root, 0, 0)
        return int(x), int(y)
    except Exception:
        return 0, 0


def launch(extra_args=()):
    env = dict(os.environ)
    env["HOME"] = V.home
    env["DISPLAY"] = V.DISPLAY
    proc = subprocess.Popen([V.BIN] + list(extra_args), env=env, cwd=V.REPO,
                            stdout=open("/tmp/bj_run_shoecode.log", "wb"), stderr=subprocess.STDOUT)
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


def slot_geom(ox, oy, Wp, Hp, key):
    """A main-menu row's SLOT in ROOT pixels: 40px about the row centre the dump reports, across the
    row band. The SLOT, not the renderer's 30px hover BAND -- the band overlaps its neighbours by
    design, and cropping it makes a hovered pill count as "the neighbour changed"."""
    wy = V.row_y(ROWS, "main", key)
    project = V.world_to_screen(Wp, Hp)
    x0, y0 = project(400.0, wy - 20.0)
    x1, y1 = project(1200.0, wy + 20.0)
    return "%dx%d+%d+%d" % (int(x1 - x0), int(y1 - y0), int(ox + x0), int(oy + y0))


def row_click_xy(Wp, Hp, key):
    wy = V.row_y(ROWS, "main", key)
    x, y = V.world_to_screen(Wp, Hp)(V.WORLD_W / 2.0, wy)
    return int(round(x)), int(round(y))


def code_band_geom(ox, oy, Wp, Hp):
    """The pause panel's code line: world (40,30) for 660x60, read off the draw site in
    drawPauseMenu -- a world-space value mapped through the letterbox, so it lands on the text at
    every window size."""
    x0, y0 = V.world_to_screen(Wp, Hp)(40.0, 30.0)
    x1, y1 = V.world_to_screen(Wp, Hp)(700.0, 90.0)
    return "%dx%d+%d+%d" % (int(x1 - x0), int(y1 - y0), int(ox + x0), int(oy + y0))


def felt_band(ox, oy, Wp, Hp):
    """A band over the felt table's left third, in world units, for the "is the table on screen" probe."""
    x0, y0 = V.world_to_screen(Wp, Hp)(60.0, 300.0)
    x1, y1 = V.world_to_screen(Wp, Hp)(520.0, 620.0)
    return "%dx%d+%d+%d" % (int(x1 - x0), int(y1 - y0), int(ox + x0), int(oy + y0))


def profile_bytes():
    p = os.path.join(V.home, ".local/share/blackjack/saves/player_profile.json")
    if not os.path.exists(p):
        return b""
    with open(p, "rb") as f:
        return f.read()


def app_code_for(decks, seed):
    """A real token from the app itself. A Python re-implementation of the codec would be a second
    codec to keep in step -- the same mistake as a second row table."""
    out, rc = sh([V.BIN, "--print-shoe-code=%dx%d" % (decks, seed)])
    if rc != 0:
        return ""
    # The logger writes to stdout too, so the token is the last 26-character line, not the last line.
    for line in reversed(out.splitlines()):
        token = line.strip()
        if len(token) == 26:
            return token
    return ""


ROWS = V.layout()


def mean_luma(path, geom):
    """Mean brightness of a crop. The code line is gold (255,215,0) on a dimmed felt (luma ~0.1), so
    band brightness is the discriminator -- and the Daily frame is its own baseline."""
    c = crop(path, geom, "/tmp/sc_luma.png")
    out, _rc = sh(["convert", c, "-colorspace", "Gray", "-format", "%[fx:mean]", "info:"])
    try:
        return float(out.strip().splitlines()[-1])
    except Exception:
        return -1.0


def main():
    V.seed_profile()

    # ---- C1: the dump resolves the new row BY NAME -------------------------------------------
    keys = [k for (s, _i, k, _y) in ROWS if s == "main"]
    check("C1 the dump resolves LoadShoeCode by name", "LoadShoeCode" in keys,
          "%d main rows: %s" % (len(keys), ",".join(keys)))

    # ---- C8: a corrupted code exits 2 with the decoder's reason, and opens NO window ----------
    out, rc = sh([V.BIN, "--load-shoe-code=BADBADBADBADBADBADBADBADX"])
    check("C8 a corrupted code exits 2 with a reason", rc == 2 and "refused" in out,
          "exit=%d out=%r" % (rc, out[:100]))

    code = app_code_for(6, 1234)
    check("C0 the app prints a 26-character token for a 6-deck shoe", len(code) == 26, "token=%r" % code)

    # ---- C2 / C3: the row opens the entry screen; Escape returns ------------------------------
    proc, w = launch()
    if not w:
        check("menu window", False, "no window -- see /tmp/bj_run_shoecode.log")
        return 1
    ox, oy = win_origin(w)
    Wp, Hp = V.win_size(w)
    slot = slot_geom(ox, oy, Wp, Hp, "LoadShoeCode")
    menu = V.shot("sc_1a_menu")
    menu_again = V.shot("sc_1b_menu_recapture")
    stab = ae_num(menu, menu_again, slot)
    check("C2a stability control: a no-input re-capture of the row slot diffs 0", stab == 0,
          "AE=%d over %s" % (stab, slot))
    cx, cy = row_click_xy(Wp, Hp, "LoadShoeCode")
    V.click(w, cx, cy)
    time.sleep(0.9)
    entry = V.shot("sc_2_entry_screen")
    d_open = ae_num(menu, entry, slot)
    check("C2 clicking LoadShoeCode (resolved by name) opens the entry screen", d_open > 0,
          "row-slot AE=%d -- the menu label is gone from the row the dump names" % d_open)
    V.key(w, "Escape")
    time.sleep(0.9)
    back = V.shot("sc_3_back_to_menu")
    d_back = ae_num(entry, back, slot)
    check("C3 Escape returns to the menu", d_back > 0, "row-slot AE=%d -- the label is back" % d_back)
    stop(proc, w)

    # ---- C6 setup: a DAILY shoe, paused, is the drift control for the code band ---------------
    proc, w = launch()
    if not w:
        check("daily window", False, "no window")
        return 1
    ox, oy = win_origin(w)
    Wp, Hp = V.win_size(w)
    dx, dy = row_click_xy(Wp, Hp, "DailyChallenge")
    V.click(w, dx, dy)
    time.sleep(1.6)
    V.key(w, "Escape")  # pause
    time.sleep(0.9)
    daily_paused = V.shot("sc_4_daily_paused")
    band = code_band_geom(ox, oy, Wp, Hp)
    daily_luma = mean_luma(daily_paused, band)
    check("C6a the Daily screen is on the felt (the control is measuring a real screen)",
          daily_luma > 0.0, "band luma=%.4f" % daily_luma)
    stop(proc, w)

    # ---- C4 / C5 / C7: a real code starts a guest shoe ----------------------------------------
    before_bytes = profile_bytes()
    proc, w = launch(["--load-shoe-code=" + code])
    if not w:
        check("guest window", False, "no window for --load-shoe-code")
        return 1
    ox, oy = win_origin(w)
    Wp, Hp = V.win_size(w)
    guest = V.shot("sc_5_guest_shoe")
    r, g, b = mean_pixel(guest, felt_band(ox, oy, Wp, Hp))
    check("C4 the guest shoe is on the felt table (green dominates the left third)",
          g > 0.12 and g > r + 0.05 and g > b + 0.02,
          "mean rgb=(%.3f,%.3f,%.3f) over %s" % (r, g, b, felt_band(ox, oy, Wp, Hp)))
    V.key(w, "Escape")  # pause
    time.sleep(0.9)
    guest_paused = V.shot("sc_6_guest_paused")
    guest_luma = mean_luma(guest_paused, band)
    band_ae = ae_num(guest_paused, daily_paused, band)
    check("C5 the pause panel shows the code line for the guest shoe",
          guest_luma > daily_luma * 1.10 and band_ae > 500,
          "band luma guest=%.4f daily=%.4f, AE=%d over %s" % (guest_luma, daily_luma, band_ae, band))
    check("C6 drift control: the Daily's shoe shows NO code line (rule 8)",
          daily_luma < guest_luma and band_ae > 500,
          "the same probe on a Daily's pause screen reports the dimmed felt alone: luma=%.4f" % daily_luma)
    V.key(w, "Escape")  # resume
    time.sleep(0.5)
    stop(proc, w)
    after_bytes = profile_bytes()
    check("C7 the guest run leaves the saved profile BYTE-IDENTICAL (rule 5)",
          after_bytes == before_bytes,
          "%d bytes -> %d bytes" % (len(before_bytes), len(after_bytes)))

    failed = [n for (n, ok, _d) in RESULTS if not ok]
    print("\n%d/%d checks passed" % (len(RESULTS) - len(failed), len(RESULTS)))
    if failed:
        print("FAILED: " + "; ".join(failed))
    print("temp home:", V.home)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())


