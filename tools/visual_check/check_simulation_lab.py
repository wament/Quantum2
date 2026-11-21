#!/usr/bin/env python3
"""B4c -- the Simulation Lab (IDEAS.md #2), measured ON SCREEN.

NOT ONE ROW PIXEL IN THIS FILE. Every band is a world rectangle derived from the
binary's OWN row table -- `Blackjack2 --print-layout=1600x900` through harness.layout()/
row_y(), resolved BY NAME (the `simlab` section comes from LayoutDump.hpp reading
simlab::rowGeometry(), the same table drawSimulationLab draws at and
tests/test_sim_lab_surface.cpp asserts, rule 7) -- and cropped through
harness.world_to_screen(), the letterbox mirror of GameRenderer::resizeView. A screen
that shrinks with the window, or a row that moved, cannot pass.

Flow (the README's traps, all three): ONE script per run; NEVER press Escape at the
main menu (it closes the window) -- the Lab's own Escape path is pressed from inside
the Lab and writes nothing; the rows are clicked by name, not by a remembered y.

  resolve the main `SimulationLab` row from V.layout("1600x900") -> click it
  -> press Right ONCE (hands 0 -> 1000; the setup screen refuses an empty run BY NAME,
     so pressing Return with hands == 0 would book nothing) -> press Return -> sleep 2.5
  -> the results screen.

Checks:
  L1  the dump resolves `SimulationLab` by name (the appended MenuOption has a key)
  L2  clicking it opens the Lab: the header band AE > 0, and the setup band named
      `setup_hands` has ink over the Lab's own empty-band baseline
  L3  GOLD pixels (r>0.85, g>0.70, b<0.35) in the seed band > 0 -- the seed is
      printed WITH the result, and nothing else on this screen is gold
  L4  curve pixels (g>0.65, r<0.75) in the plot band > 0 -- the convergence plot
      is drawn through ChartPrimitives from the helper's own series
  L5  grey ink (luma>0.6) in a result-row band > 0 -- the rows come from the run
  L6  stability control: a no-input re-capture of the result band diffs 0
  L7  drift control: the SAME seed band on the MAIN MENU reads 0 gold -- a probe
      that reports gold everywhere cannot pass
  L8  L3/L4/L5 hold at 1280x800 and 900x560 (world-unit bands, letterbox-mapped)
  L9  the developer's real saved profile is byte-identical (temp HOME via seed_profile)

PROVE IT NON-VACUOUS (recorded in RESULT.md with the measured counts): stub
`simlab::resultRows()` to return `{}` -> L5 goes red; stub `simlab::seedLine()` to
return "" -> L3 goes red. Restore both and it is green again.
"""
import os
import subprocess
import sys
import time

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
# harness.py reads BJ_BIN AT IMPORT TIME and its default is the stale preset tree;
# repoint it at the working build BEFORE importing, or every shot photographs an old
# binary (the same trap check_replay_sizes.py names).
os.environ["BJ_BIN"] = os.path.join(REPO, "build", "Blackjack2")

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import harness as V  # noqa: E402
from Xlib import X, display  # noqa: E402

LOG = "/tmp/bj_run_simulation_lab.log"
RESULTS = []


def check(name, ok, detail=""):
    RESULTS.append((name, bool(ok), detail))
    print("  %s %s%s" % ("PASS" if ok else "FAIL", name,
                         (" -- " + detail) if detail else ""))


def sh(args):
    p = subprocess.run(args, capture_output=True, text=True)
    return (p.stdout + p.stderr).strip(), p.returncode


def crop(src, geom, dst):
    sh(["convert", src, "-crop", geom, "+repage", dst])
    return dst


def ae_num(a, b, geom):
    ca, cb = crop(a, geom, "/tmp/sl_a.png"), crop(b, geom, "/tmp/sl_b.png")
    out, _rc = sh(["compare", "-metric", "AE", ca, cb, "null:"])
    digits = ""
    for ch in out.strip():
        if ch.isdigit():
            digits += ch
        else:
            break
    return int(digits) if digits else -1


def mean_pixel(path, geom):
    c = crop(path, geom, "/tmp/sl_mean.png")
    out, _rc = sh(["convert", c, "-format", "%[fx:mean.r] %[fx:mean.g] %[fx:mean.b]", "info:"])
    try:
        vals = [float(x) for x in out.split()[:3]]
        return vals if len(vals) == 3 else [-1.0, -1.0, -1.0]
    except Exception:
        return [-1.0, -1.0, -1.0]


def mean_luma(path, geom):
    r, g, b = mean_pixel(path, geom)
    return (r + g + b) / 3.0


def count_where(path, geom, pred):
    """Count the pixels in a band that satisfy pred, on the PIL basis check_replay_sizes.py
    uses. A band luma cannot tell a drawn row from a lit backdrop here (the Lab's backdrop
    is dark teal and its text is near-white, but so is the menu's), so the probes below are
    counts of the drawn colour, never averages."""
    from PIL import Image
    parts = geom.split("+")
    wh, off = parts[0], parts[1:]
    w, h = (int(x) for x in wh.split("x"))
    x, y = (int(v) for v in off)
    with Image.open(path) as img:
        img.convert("RGB")
        img = img.crop((x, y, x + w, y + h))
        return sum(1 for (r, g, b) in img.getdata()
                   if pred((r / 255.0, g / 255.0, b / 255.0)))


def gold(rgb):
    """The seed line and the selected setup row are sf::Color(255,215,0); nothing else on
    the Lab's screens is gold, so a count of this colour is the probe, not a luma."""
    r, g, b = rgb
    return r > 0.85 and g > 0.70 and b < 0.35


def curve(rgb):
    """The convergence polyline is sf::Color(120,220,170) -- green-dominant, red-poor.
    The Lab's backdrop (24,40,34) is green-dominant too but reads r 0.094, so the
    r<0.75 bound is what separates the drawn curve from the panel."""
    r, g, b = rgb
    return g > 0.65 and r < 0.75


def grey(rgb):
    """The result rows are sf::Color(220,220,220): near-white, and the backdrop is
    luma ~0.11, so a luma floor of 0.6 counts glyph pixels and nothing else."""
    r, g, b = rgb
    return (r + g + b) / 3.0 > 0.6


def win_origin(w):
    try:
        x, y = w.translate_coordinates(V.root, 0, 0)
        return int(x), int(y)
    except Exception:
        return 0, 0


def band(ox, oy, Wp, Hp, x0, y0, x1, y1):
    p = V.world_to_screen(Wp, Hp)
    ax, ay = p(x0, y0)
    bx, by = p(x1, y1)
    return "%dx%d+%d+%d" % (int(bx - ax), int(by - ay), int(ox + ax), int(oy + ay))


# Every band below is a world rectangle AROUND A ROW THE DUMP NAMES. The half-heights
# are the row's own font box (simlab::kResultRowFontPt scaled the way the pitch is),
# never a remembered pixel.
ROW_HALF = 16.0            # world px, half a result row's glyph box at the 900 design height
SEED_HALF = 14.0           # the seed line is drawn at 22 pt


def row_band(ROWS, ox, oy, Wp, Hp, section, key, half=ROW_HALF):
    wy = V.row_y(ROWS, section, key)
    return band(ox, oy, Wp, Hp, V.WORLD_W * 0.10, wy - half,
                V.WORLD_W * 0.90, wy + half)


def plot_band(ROWS, ox, oy, Wp, Hp):
    """The plot frame, centred on the dump's own `plot` slot and spanning the frame's
    height (simlab::plotFrame() is 0.40-0.58 of the world, so half is 0.09 * 900)."""
    wy = V.row_y(ROWS, "simlab", "plot")
    return band(ox, oy, Wp, Hp, V.WORLD_W * 0.10, wy - V.WORLD_H * 0.09,
                V.WORLD_W * 0.90, wy + V.WORLD_H * 0.09)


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


def click_xy(ROWS, Wp, Hp, key_name, section="main"):
    wy = V.row_y(ROWS, section, key_name)
    x, y = V.world_to_screen(Wp, Hp)(V.WORLD_W / 2.0, wy)
    return int(round(x)), int(round(y))


def lab_run(ROWS, ox, oy, Wp, Hp, tag):
    """Click the Lab row by name, configure hands with ONE Right, start with Return,
    wait for the run. Returns the shots: (menu, setup, results, results-again)."""
    menu = V.shot("sl_%s_menu" % tag)
    V.click(w_global, *click_xy(ROWS, Wp, Hp, "SimulationLab"))
    time.sleep(1.2)
    setup = V.shot("sl_%s_setup" % tag)
    V.key(w_global, "Right")   # hands 0 -> 1000; the setup refuses an empty run by name
    time.sleep(0.4)
    V.key(w_global, "Return")
    time.sleep(2.5)
    results = V.shot("sl_%s_results" % tag)
    again = V.shot("sl_%s_results_recapture" % tag)
    return menu, setup, results, again


w_global = None


def main():
    global w_global
    V.seed_profile()
    real_before = profile_bytes()

    ROWS = V.layout("1600x900")

    # ---- L1: the dump resolves the appended row BY NAME --------------------------
    keys = [k for (s, _i, k, _y) in ROWS if s == "main"]
    check("L1 the dump resolves the SimulationLab row by name", "SimulationLab" in keys,
          "%d main rows: %s" % (len(keys), ",".join(keys)))
    lab_keys = [k for (s, _i, k, _y) in ROWS if s == "simlab"]
    check("L1b the dump carries the Lab's own rows by name",
          {"seed", "hands", "plot", "setup_hands"} <= set(lab_keys),
          "simlab keys=%s" % ",".join(sorted(lab_keys)))
    if "SimulationLab" not in keys:
        print("\n0/%d checks passed" % len(RESULTS))
        return 1

    proc, w_global = launch()
    if not w_global:
        check("menu window", False, "no window -- see " + LOG)
        return 1
    ox, oy = win_origin(w_global)
    Wp, Hp = V.win_size(w_global)

    menu, setup, results, again = lab_run(ROWS, ox, oy, Wp, Hp, "1600x900")

    # ---- L2: clicking it opens the Lab -----------------------------------------
    header = row_band(ROWS, ox, oy, Wp, Hp, "simlab", "header", 22.0)
    check("L2a the header band changes when the Lab opens (AE > 0)",
          ae_num(menu, setup, header) > 0,
          "header-band AE=%d over %s" % (ae_num(menu, setup, header), header))
    # The empty-band baseline is the Lab's own backdrop band (the row block's empty
    # space at world y 0.88-0.90, above the footer hint) -- the reference every ink
    # check is measured against, so a dead window or an empty setup cannot pass.
    base = band(ox, oy, Wp, Hp, V.WORLD_W * 0.10, V.WORLD_H * 0.88,
                V.WORLD_W * 0.90, V.WORLD_H * 0.90)
    base_luma = mean_luma(setup, base)
    setup_band = row_band(ROWS, ox, oy, Wp, Hp, "simlab", "setup_hands", 20.0)
    setup_luma = mean_luma(setup, setup_band)
    # A text band's MEAN barely moves over the backdrop (a 20 pt line covers a few
    # percent of a 1280x40 crop), so the luma comparison is kept as the baseline
    # guard and the load-bearing probe is the count of the drawn colours: the
    # selected setup row is gold and the others are near-white, and the backdrop
    # is neither.
    n_setup = count_where(setup, setup_band, lambda rgb: grey(rgb) or gold(rgb))
    check("L2b the setup band named setup_hands has ink over the Lab's empty-band baseline",
          setup_luma > base_luma and n_setup > 0,
          "setup luma=%.4f vs baseline %.4f, drawn-pixel count=%d over %s"
          % (setup_luma, base_luma, n_setup, setup_band))

    # ---- L3: the seed is printed WITH the result ------------------------------
    seed_band = row_band(ROWS, ox, oy, Wp, Hp, "simlab", "seed", SEED_HALF)
    n_gold = count_where(results, seed_band, gold)
    check("L3 gold pixels in the seed band > 0 (the seed rides with the result)",
          n_gold > 0, "gold count=%d over %s" % (n_gold, seed_band))

    # ---- L4: the convergence plot is on screen --------------------------------
    pb = plot_band(ROWS, ox, oy, Wp, Hp)
    n_curve = count_where(results, pb, curve)
    check("L4 curve pixels in the plot band > 0 (the series reaches the screen)",
          n_curve > 0, "curve count=%d over %s" % (n_curve, pb))

    # ---- L5: a result row is drawn -------------------------------------------
    rb = row_band(ROWS, ox, oy, Wp, Hp, "simlab", "riskofruin")
    n_grey = count_where(results, rb, grey)
    check("L5 grey ink in a result-row band > 0 (the rows come from the run)",
          n_grey > 0, "grey count=%d over %s -- stub resultRows() to {} and this goes red"
          % (n_grey, rb))

    # ---- L6: stability control -----------------------------------------------
    stab = ae_num(results, again, rb)
    check("L6 stability control: a no-input re-capture of the result band diffs 0",
          stab == 0, "AE=%d over %s" % (stab, rb))

    # ---- L7: drift control -- the same band on the main menu reads 0 gold ----
    n_menu_gold = count_where(menu, seed_band, gold)
    check("L7 drift control: the same seed band on the main menu reads 0 gold",
          n_menu_gold == 0, "gold count=%d over %s" % (n_menu_gold, seed_band))

    stop(proc, w_global)

    # ---- L8: the same world-unit bands land on the content at other sizes ----
    for spec in ((1280, 800), (900, 560)):
        proc, w_global = launch()
        if not w_global:
            check("L8 window at %dx%d" % spec, False, "no window")
            continue
        V.resize(w_global, spec[0], spec[1])
        ox, oy = win_origin(w_global)
        Wp, Hp = V.win_size(w_global)
        menu2, _setup2, results2, _again2 = lab_run(ROWS, ox, oy, Wp, Hp, "%dx%d" % spec)
        g3 = count_where(results2, row_band(ROWS, ox, oy, Wp, Hp, "simlab", "seed", SEED_HALF), gold)
        g4 = count_where(results2, plot_band(ROWS, ox, oy, Wp, Hp), curve)
        g5 = count_where(results2, row_band(ROWS, ox, oy, Wp, Hp, "simlab", "riskofruin"), grey)
        check("L8 L3/L4/L5 hold at %dx%d (world-unit bands, letterbox-mapped)" % spec,
              g3 > 0 and g4 > 0 and g5 > 0,
              "gold=%d curve=%d grey=%d at %s" % (g3, g4, g5, "%dx%d" % spec))
        # The Lab's own Escape path exits to the menu and writes nothing; the main
        # menu's Escape closes the window, so it is never pressed here.
        stop(proc, w_global)

    # ---- L9: the developer's real profile is untouched -----------------------
    check("L9 the developer's saved profile is byte-identical",
          profile_bytes() == real_before,
          "%d bytes -> %d bytes" % (len(real_before), len(profile_bytes())))

    failed = [n for (n, ok, _d) in RESULTS if not ok]
    print("\n%d/%d checks passed" % (len(RESULTS) - len(failed), len(RESULTS)))
    if failed:
        print("FAILED: " + "; ".join(failed))
    print("temp home:", V.home)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())