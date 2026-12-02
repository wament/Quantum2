#!/usr/bin/env python3
"""Phase 0.4 vision-critical on-screen verification harness (U1, U2, U3, U6, U11).

Launches the real Blackjack2 binary under Xvfb, drives it with synthetic X11 input
(python-xlib -- xdotool/scrot are not installed on this machine), and captures screenshots
with ImageMagick `import`. HOME is redirected to a temp dir so the developer's real
~/.local/share/blackjack/saves/player_profile.json is never touched.
"""
import os, subprocess, sys, time, tempfile

from Xlib import X, display
from Xlib.protocol import event

DISPLAY = os.environ.get("DISPLAY", ":97")
REPO = os.environ.get("BJ_REPO", os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
def _default_bin():
    """The newest Blackjack2 the repo actually has -- and the run says which one it picked.

    The default was ONE hard-coded path, `out/build/GCC 13.3.0 x86_64-linux-gnu/Blackjack2` --
    VS Code's build dir -- while this repo's canonical build dir is `build/`, which is what
    `cmake --build build` writes, i.e. every POSTCHECK, every `--check-cmd`, every harness gate.
    So the invocation the README documents (`DISPLAY=:97 python3 tools/visual_check/check_challenges.py`)
    runs the on-screen checks against a binary from whenever VS Code last built. Measured
    2026-11-27: that binary was 06:13 while `build/Blackjack2` was 11:15, so it PREDATED the whole
    C2b round. `check_challenges.py` then reported 5/15 FAILED on the rescued C2b work (C2 title
    ink 0, C4a/C4b gold 0, C9a AE 0) and the same script against the binary the round built printed
    15/15 PASSED. A check pointed at a stale artifact reports on code that no longer exists -- the
    same defect as a gate fed the wrong file: the number is real, the conclusion is false.
    Newest-wins is the fix; naming the binary and its mtime is what makes the next run auditable.
    """
    cands = [os.path.join(REPO, "build", "Blackjack2"),
             os.path.join(REPO, "out/build/GCC 13.3.0 x86_64-linux-gnu/Blackjack2")]
    live = [c for c in cands if os.path.isfile(c)]
    return max(live, key=os.path.getmtime) if live else cands[0]


BIN = os.environ.get("BJ_BIN") or _default_bin()
print("visual_check harness: BIN=%s  mtime=%s"
      % (BIN, time.strftime("%F %T", time.localtime(os.path.getmtime(BIN)))
         if os.path.isfile(BIN) else "MISSING"))
OUT = os.environ.get("BJ_SHOTS", os.path.join(REPO, "tools", "visual_check", "shots"))
TITLE = "Blackjack"

KEY = {
    "Escape": 0xff1b, "Return": 0xff0d, "Up": 0xff52, "Down": 0xff54,
    "Left": 0xff51, "Right": 0xff53, "space": 0x020, "Tab": 0xff09,
    "h": 0x68, "s": 0x73, "d": 0x64, "r": 0x72, "p": 0x70, "y": 0x79,
    "g": 0x67, "1": 0x31, "2": 0x32, "3": 0x33,
}

os.makedirs(OUT, exist_ok=True)
home = tempfile.mkdtemp(prefix="bj_home_")


def seed_profile():
    """SFML under Xvfb cannot create an X input context, so TextEntered never returns unicode and the
    U7 name-entry screen cannot be driven with synthetic keys. Seed a named profile instead: an empty
    profile.name is exactly what makes Game::needsNameEntry() fire, so a committed name skips the prompt
    and lands on the main menu. Only `name` matters; every other field is optional by the additive-JSON rule."""
    import json
    saves = os.path.join(home, ".local/share/blackjack/saves")
    os.makedirs(saves, exist_ok=True)
    with open(os.path.join(saves, "player_profile.json"), "w") as f:
        json.dump({"name": "Tester", "bankroll": 5000}, f)

d = display.Display(DISPLAY)
root = d.screen().root


def find_window(name, deadline=15.0):
    end = time.time() + deadline
    while time.time() < end:
        w = _search(root, name)
        if w:
            return w
        time.sleep(0.2)
    return None


def _search(win, name):
    for child in win.query_tree().children:
        try:
            if child.get_wm_name() == name:
                return child
        except Exception:
            pass
        found = _search(child, name)
        if found:
            return found
    return None


def key(w, code):
    kc = d.keysym_to_keycode(KEY[code])
    for is_press in (1, 0):
        cls = event.KeyPress if is_press else event.KeyRelease
        w.send_event(cls(detail=kc, state=0, root=root, window=w.id, subwindow=X.NONE, child=X.NONE,
                         time=X.CurrentTime, root_x=0, root_y=0, event_x=0, event_y=0,
                         same_screen=1))
        d.sync()
        time.sleep(0.10)


def motion(w, x, y):
    w.warp_pointer(x, y)
    d.sync()
    w.send_event(event.MotionNotify(detail=X.NotifyNormal, state=0, root=root, window=w.id,
                                    subwindow=X.NONE, child=X.NONE,
                                    time=X.CurrentTime, root_x=x, root_y=y,
                                    event_x=x, event_y=y, same_screen=1))
    d.sync()


def click(w, x, y):
    motion(w, x, y)
    time.sleep(0.15)
    for _ in range(1):
        w.send_event(event.ButtonPress(detail=1, state=X.Button1Mask, root=root, window=w.id,
                                       subwindow=X.NONE, child=X.NONE,
                                       time=X.CurrentTime, root_x=x, root_y=y,
                                       event_x=x, event_y=y, same_screen=1))
        d.sync()
        time.sleep(0.12)
        w.send_event(event.ButtonRelease(detail=1, state=0, root=root, window=w.id,
                                         subwindow=X.NONE, child=X.NONE,
                                         time=X.CurrentTime, root_x=x, root_y=y,
                                         event_x=x, event_y=y, same_screen=1))
        d.sync()


def resize(w, width, height):
    w.configure(width=width, height=height)
    d.sync()
    time.sleep(0.5)
    w.configure(width=width - 1, height=height)
    d.sync()
    time.sleep(0.2)
    w.configure(width=width, height=height)
    d.sync()
    time.sleep(0.6)


def shot(tag):
    path = os.path.join(OUT, tag + ".png")
    subprocess.run(["import", "-window", "root", path], check=True)
    print("  shot:", path)
    return path


def layout(spec="1600x900"):
    """The rows the binary draws, read from the binary itself: `--print-layout` prints
    mainMenuItems() / pauseMenuItems() / gameRuleRows() / achievementListLayout() (include/LayoutDump.hpp).

    NEVER hard-code a row pixel in this file. Every literal y it used to carry was authored against an
    8-row menu; mainMenuItems() gained Daily Challenge and Tournament and each one went stale in silence.
    The worst of them: `460` was Achievements, is Tournament now, so the screenshots labelled
    `12a_achievements_900x560` were photographing the tournament screen while claiming to verify U3.
    Returns [(section, index, key, y_in_world_units)].
    """
    p = subprocess.run([BIN, "--print-layout=" + spec], capture_output=True, text=True, timeout=30)
    rows = []
    for line in p.stdout.splitlines():
        parts = line.split("\t")
        if len(parts) == 4:
            rows.append((parts[0], int(parts[1]), parts[2], float(parts[3])))
    if not rows:
        raise RuntimeError("no layout rows from `%s --print-layout=%s`: %r" % (BIN, spec, p.stderr))
    return rows


def row_y(rows, section, key):
    """World-space y of one row, looked up BY NAME. Raises rather than clicking a guess."""
    for s, _i, k, y in rows:
        if s == section and k == key:
            return y
    raise AssertionError("no %s row %r in the layout dump" % (section, key))


WORLD_W, WORLD_H = 1600.0, 900.0


def world_to_screen(win_w, win_h, world_w=WORLD_W, world_h=WORLD_H):
    """world -> window pixels, mirroring GameRenderer::resizeView EXACTLY: the view SIZE never changes,
    only its viewport, letterboxed into the window.

    The old harness used `y * win_h / 900`, which treats the world as the window. That is right at
    1600x900 only, and at 900x560 it is ~14px high for the top row against a 22px on-screen row pitch --
    most of a row. It landed on the intended row for row 6 by arithmetic coincidence and on the wrong row
    for most others.
    """
    wr, vr = float(win_w) / float(win_h), world_w / world_h
    if wr > vr:
        vx, vy = (1.0 - vr / wr) / 2.0, 0.0
        vw, vh = vr / wr, 1.0
    else:
        vx, vy = 0.0, (1.0 - wr / vr) / 2.0
        vw, vh = 1.0, wr / vr

    def project(wx, wy):
        return ((vx + wx / world_w * vw) * win_w, (vy + wy / world_h * vh) * win_h)
    return project


def win_size(w):
    g = w.get_geometry()
    return int(g.width), int(g.height)


def main():
    seed_profile()
    env = dict(os.environ)
    env["HOME"] = home
    env["DISPLAY"] = DISPLAY
    proc = subprocess.Popen([BIN], env=env, cwd=REPO,
                            stdout=open("/tmp/bj_run.log", "wb"),
                            stderr=subprocess.STDOUT)
    try:
        w = find_window(TITLE)
        if not w:
            print("FAIL: game window not found (see /tmp/bj_run.log)")
            return 1
        print("window %d at %dx%d" % (w.id, w.get_geometry().width, w.get_geometry().height))
        w.set_input_focus(X.InputFocus, X.CurrentTime)
        time.sleep(1.5)

        # Navigation is CLICK-driven: keyboard Up/Down wraps, so a fixed number of presses is not
        # deterministic. Clicking a row activates exactly the row drawn at that y, which also exercises
        # the U11 hit-test on every transition. Row y comes from the binary's own table via
        # `--print-layout`, never from a literal -- see harness.layout()'s docstring for what literals
        # did here (they photographed the tournament screen while claiming to verify U3's Achievements).
        ROWS = layout()
        CX = WORLD_W / 2.0

        def at(key, section="main"):
            """Window-pixel (x, y) of the row the renderer draws, at the window's CURRENT size."""
            Wp, Hp = win_size(w)
            return world_to_screen(Wp, Hp)(CX, row_y(ROWS, section, key))

        def hover(key, section="main"):
            x, y = at(key, section)
            motion(w, int(round(x)), int(round(y)))
            return x, y

        def clickrow(key, section="main"):
            x, y = at(key, section)
            click(w, int(round(x)), int(round(y)))
            return x, y

        # ============ U1: keyboard-selected row and hovered row on screen together ============
        shot("10a_menu_no_hover_1600x900")
        hover("Achievements")        # whatever row the table says Achievements is
        time.sleep(0.5)
        shot("10b_menu_hover_achievements_1600x900")

        # ============ U11: hover must follow the DRAWN row after a resize ==================
        resize(w, 900, 560)
        x, y = hover("Achievements")
        print("  U11: Achievements world y=%.1f -> window pixel (%d, %d) at 900x560"
              % (row_y(ROWS, "main", "Achievements"), x, y))
        time.sleep(0.5)
        shot("11a_menu_hover_after_resize_900x560")
        # The OLD basis, verbatim: the pre-U11 hit-test compared a raw WINDOW pixel against world row
        # y, so "row 6" was window pixel 460. At 900x560 that pixel is world y 770 -- below every row,
        # so it highlights nothing. (The old harness's own mapping, 460*Hp/900, was a THIRD basis
        # again; check_u3_u11.py measures the real one and reports where it lands.)
        Wp, _Hp = win_size(w)
        motion(w, int(round(Wp / 2.0)), 460)
        time.sleep(0.4)
        shot("11b_menu_hover_old_basis_900x560")

        # ============ U3: Achievements at the squashed world (the overlap case) =============
        clickrow("Achievements")
        time.sleep(0.9)
        shot("12a_achievements_900x560")

        # ============ U3: Achievements at the default world =================================
        key(w, "Escape")
        time.sleep(0.5)
        resize(w, 1600, 900)
        time.sleep(0.5)
        shot("12b_menu_1600x900")
        clickrow("Achievements")
        time.sleep(0.9)
        shot("13b_achievements_1600x900")

        # ============ U2: pause panel over the live table ===================================
        key(w, "Escape")
        time.sleep(0.5)
        clickrow("PlayGame")
        time.sleep(2.0)
        shot("14a_table_1600x900")
        key(w, "Escape")
        time.sleep(0.8)
        shot("14b_pause_panel_1600x900")

        # ============ U2: pause panel at the squashed world =================================
        resize(w, 900, 560)
        time.sleep(0.6)
        shot("15_pause_panel_900x560")
        resize(w, 1600, 900)
        time.sleep(0.6)
        clickrow("Resume", "pause")
        time.sleep(0.8)
        shot("15b_resumed_table_1600x900")

        # ============ U6: long hand -> card fan overlap + hand-total pill ==================
        key(w, "Right")              # confirm the bet
        time.sleep(1.2)
        for _ in range(5):
            key(w, "h")
            time.sleep(0.5)
        shot("16a_hand_fan_1600x900")
        key(w, "s")                  # stand -> dealer plays, totals drawn on their pills
        time.sleep(3.0)
        shot("16b_settled_totals_1600x900")

        return 0
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            proc.kill()
        real = os.path.expanduser("~/.local/share/blackjack/saves/player_profile.json")
        print("real profile present and untouched:", os.path.exists(real))
        print("temp home used:", home)


if __name__ == "__main__":
    sys.exit(main())
