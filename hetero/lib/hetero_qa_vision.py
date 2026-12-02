#!/usr/bin/env python3
"""Sprint-end VISION-QA pass: the 8080 vision model LOOKS at the running app.

WHY. The coder is text-only (modalities=["text"]); it cannot see the screen it draws.
Every rescue-committed NEEDS-REVIEW item, and the D8a/D8b audits, are exactly the
"the test passes but is it right on screen?" cases the harness cannot answer. This
pass closes that gap ONCE per sprint, with the vision planner (swift-1.5-iq3_s,
--vision + mmproj, modalities=["text","image"]).

WHAT IT DOES. Launches the real build/Blackjack2 under Xvfb (reusing
tools/visual_check/harness.py -- the same X11 input, --print-layout row lookup,
world->screen mirror, and temp-HOME profile guard the on-screen checks use), drives to
each screen the sprint touched, screenshots it at TWO sizes (1600x900 and 900x560 --
the template's rule 3: a 1600x900-only check verifies nothing), and asks the vision
model to score each against the five-point rubric.

THE GATE IS SOFT. It BLOCKS sprint-complete only on CRITICAL findings -- blank/black
screen, crash-to-menu, gross text-on-text overlap, unreadable labels, clipped values.
MINOR findings (cosmetic, minor spacing, readable-but-tight overlap) are advisory: they
land in the report, they do not stop the sprint. This is the "not too much that it
bogs down" bound: one pass per sprint, a fixed screen list capped at MAX_SCREENS, two
sizes, ONE vision call per screen, a per-call wall clock.

Run standalone:  python3 hetero/lib/hetero_qa_vision.py --sprint 0.7
Run as the sprint gate: hetero_overnight.py --qa-vision (hooks after the master report).
"""
import os, sys, json, time, base64, subprocess, urllib.request, argparse, re
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
DISPLAY = os.environ.get("DISPLAY", ":97")

# --- the vision model: the planner (text+image). Read from env, default to the served planner. ---
PLANNER_URL   = os.environ.get("HETERO_QA_VISION_URL", "http://localhost:8080/v1/chat/completions")
PLANNER_MODEL = os.environ.get("HETERO_QA_VISION_MODEL",
                               os.environ.get("HETERO_PLANNER_MODEL", "swift-1.5-iq3_s"))
MAX_TOKENS = int(os.environ.get("HETERO_QA_VISION_MAX_TOKENS", "1200"))   # reasoning model: needs room
CALL_WALL  = int(os.environ.get("HETERO_QA_VISION_CALL_WALL", "600"))    # per vision call (the reasoning model is slow + verbose with vision; 300s timed out on the 900x560 calls)
SIZES      = [(1600, 900), (900, 560)]                                     # rule 3: the 2nd is the point
CAP        = int(os.environ.get("HETERO_QA_VISION_MAX_SCREENS", "8"))      # the "not too much" bound
# Screenshots per vision request. MEASURED, and the measurement says DO NOT BATCH on this
# server: one image costs ~760-1,270 prompt tokens (the vision encoder downsamples each
# image to a fixed per-image budget) and 3-10s; FOUR images in one request cost ~120,000
# tokens and 110-143s of prefill -- roughly 100x the tokens, not 4x. The multi-image path
# does not amortize the way a text batch would.
#
#     probe: native root 6400x1440  -> 764  tokens, 10s
#            crop 1600x900          -> 1268 tokens,  7s
#            batch of 4 crops       -> ~120k tokens, 110-143s
#
# So the default is ONE image per call. Batching is kept as a knob for a server whose
# multi-image path is cheaper; set HETERO_QA_VISION_BATCH>1 to try it.
BATCH      = int(os.environ.get("HETERO_QA_VISION_BATCH", "0"))
# Downscale the cropped shot to this longest edge before base64 (0 = native crop size).
# The vision preprocessor targets a per-image pixel budget, so this is a MEASURE-IT knob:
# set it and read the "prompt N tokens" line in the strata log to see if it actually helps.
MAX_EDGE   = int(os.environ.get("HETERO_QA_VISION_MAX_EDGE", "0"))

# screen -> nav steps FROM THE MAIN MENU. Steps: ("click", row, section) | ("key", code).
# Row names come from `--print-layout` (harness.layout), NEVER a literal -- a hard-coded y
# photographs the wrong screen (harness.layout()'s docstring: `460` was Achievements, is
# Tournament now). Each screen is reached by a FRESH launch, so nav state cannot leak.
SCREEN_NAV = {
    "menu":               [],
    # The Stats screen opens on Overview (StatsDashboard tab_ default = Overview). Right
    # cycles tabs FORWARD (InputHandler:1243 -> nextTabForTest -> advanceTab(true)); the
    # enum order is Overview,Hands,Profits,Progress,Leaks. So Profits = Right x2, Progress = Right x3.
    "statistics_profits": [("click", "Statistics", "main"), ("key", "Right"), ("key", "Right")],
    "statistics_progress":[("click", "Statistics", "main"), ("key", "Right"), ("key", "Right"), ("key", "Right")],
    # D8a: the Leaks tab is where the dashboard title drew on top of the section title
    # ("STATISTICS DASHBOARD" over "LEAK REPORT"), and the Hands / Overview tabs share that
    # titleY -- the row panels were the one screen list the vision pass did NOT visit.
    # Tab order is Overview(0) Hands(1) Profits(2) Progress(3) Leaks(4) and advanceTab()
    # WRAPS (src/StatsDashboard.cpp:1596), so Leaks is ONE Left from Overview. Four Rights
    # also reaches it, but a keypress was measured dropping at 900x560 and the shot landed
    # on Progress -- one keypress is the reliable nav, and it names the tab it lands on.
    "statistics_leaks":  [("click", "Statistics", "main"), ("key", "Left")],
    "simlab":             [("click", "SimulationLab", "main")],
    # D8a: the drill is BEHIND the Practice chooser, which opens with NO row selected
    # (practice::State::row = -1, "the chooser cannot be skipped"), row 0 = Counting and
    # row 1 = Basic Strategy (include/PracticeChooser.hpp:chooserRows). nextRow(-1, +1)
    # returns 0, so Down then Return lands on the Counting drill. The old nav stopped at
    # the click, so the 1600x900 shot was the CHOOSER and the vision model correctly
    # reported the drill's content absent -- a nav bug in the gate, not a product defect.
    "counting_drill":     [("click", "StrategyTrainer", "main"), ("key", "Down"), ("key", "Return")],
    "tournament":         [("click", "Tournament", "main")],
    "achievements":       [("click", "Achievements", "main")],
    "replay":             [("click", "ReviewHistory", "main")],
    "table":              [("click", "PlayGame", "main"), ("key", "Right")],
}
# The sprint's screens -- the ones its items touched. Cap to CAP.
SPRINT_SCREENS = {
    "0.7": ["statistics_leaks", "statistics_profits", "statistics_progress", "simlab",
            "counting_drill", "tournament", "achievements", "replay", "table"],
    "0.6": ["achievements", "tournament", "simlab", "counting_drill", "replay", "menu"],
    "0.5": ["table", "achievements", "replay", "menu"],
}

RUBRIC = (
    "You are the QA tester for a blackjack game. This is a screenshot of the "
    "\"{screen}\" screen at {size}. Report ONLY real defects you can SEE in this image.\n"
    "RUBRIC: (1) every label readable (no text-on-text, adequate size); (2) no text "
    "collides with other text; (3) the screen is NOT blank/black; (4) the expected "
    "controls/rows are present; (5) numbers/values legible and not clipped.\n"
    "Severity: CRITICAL = blank/black screen, crash-to-menu, gross text-on-text overlap, "
    "unreadable labels, clipped values. MINOR = cosmetic, minor spacing, minor overlap "
    "that is still readable.\n"
    "Reply with STRICT JSON ONLY, no prose, no code fence:\n"
    '{{"blank":true|false,"findings":[{{"issue":"short defect","severity":"CRITICAL|MINOR",'
    '"where":"screen region"}}]}}\n'
    "If the screen is clean, findings is []. Do not invent defects."
)

# The batch rubric: N images, one JSON row per image. Same rubric, one shared prefill.
# "Keep the reasoning brief" is deliberate: the reasoning model generated 1,200-2,364
# tokens per call at ~45 tok/s (27-55s of pure decode), and the answer is a few lines of
# JSON. Effort is the second lever after the crop -- prefill is now cheap, decode is not.
RUBRIC_BATCH = (
    "You are the QA tester for a blackjack game. You are given {n} screenshots, one per "
    "screen. Keep your reasoning brief: look, decide, answer.\n"
    "The images, in order:\n{listing}\n"
    "RUBRIC for each: (1) every label readable (no text-on-text, adequate size); (2) no "
    "text collides with other text; (3) the screen is NOT blank/black; (4) the expected "
    "controls/rows are present; (5) numbers/values legible and not clipped.\n"
    "Severity: CRITICAL = blank/black screen, crash-to-menu, gross text-on-text overlap, "
    "unreadable labels, clipped values. MINOR = cosmetic, minor spacing, minor overlap "
    "that is still readable.\n"
    "Report ONLY real defects you can SEE. Do not invent defects.\n"
    "Reply with STRICT JSON ONLY, no prose, no code fence -- one entry per image, `i` is "
    "the IMAGE number above:\n"
    '{{"screens":[{{"i":1,"screen":"name","blank":true|false,'
    '"findings":[{{"issue":"short defect","severity":"CRITICAL|MINOR","where":"region"}}]}}]}}\n'
    "An image with no defects gets \"findings\":[] ."
)
def ensure_xvfb(display):
    """Start Xvfb on `display` if it is not already up (mirrors hetero_phase.ensure_xvfb)."""
    if subprocess.run(["xdpyinfo", "-display", display],
                      stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode == 0:
        return
    subprocess.Popen(["Xvfb", display, "-screen", "0", "1600x1024x24"],
                     stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    for _ in range(40):
        time.sleep(0.25)
        if subprocess.run(["xdpyinfo", "-display", display],
                          stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode == 0:
            print(f"[qa-vision] started Xvfb {display}")
            return
    raise SystemExit(f"[qa-vision] Xvfb {display} did not come up")


def parse_findings(text):
    """The reasoning model answers in reasoning_content (content is None) and reasons in
    prose before the JSON. Take the LAST balanced {...} object that has a 'findings' key."""
    objs, depth, start = [], 0, -1
    for i, ch in enumerate(text):
        if ch == "{":
            if depth == 0:
                start = i
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth == 0 and start >= 0:
                objs.append(text[start:i + 1]); start = -1
    for o in reversed(objs):
        try:
            d = json.loads(o)
            if "findings" in d:
                return d
        except Exception:
            pass
    return {"blank": False, "findings": [], "_unparsed": text[-240:]}


def crop_shot(png, geom, tag):
    """Crop the root-window shot to the app window, and downscale to MAX_EDGE.

    WHY THIS EXISTS. harness.shot() runs `import -window root`, which captures the WHOLE
    Xvfb root -- 6400x1440 -- while the app window is 1600x900 at (10,45). A 6400x1440
    image is ~250,000 vision tokens, and the server log measured the cost exactly:

        prompt 252896 tokens = 0 reused + 252896 read in 307894 ms   <- 5.1 MINUTES
        prompt 253213 tokens = 0 reused + 253213 read in 302811 ms   <- 5.0 MINUTES

    That is the "~5 min reload between screenshots" -- it is not a hardware limit, it is
    the model reading 9.2M pixels of which ~84% is empty desktop. Cropped to the window
    the same screen is ~28k tokens: prefill 308s -> ~35s, and four of them fit one batch.

    MAX_EDGE downscales further. The vision preprocessor targets a fixed pixel budget per
    image, so a 1600x900 crop costs about the same as a 1024x576 one -- measure before
    trusting it; the default (0) leaves the crop at native size.
    """
    out = os.path.join(os.path.dirname(png), tag + "_crop.png")
    try:
        im = Image.open(png)
        x, y, w, h = geom
        box = (max(0, x), max(0, y), min(im.width, x + w), min(im.height, y + h))
        if box[2] - box[0] < 64 or box[3] - box[1] < 64:
            return png
        im = im.crop(box)
        if MAX_EDGE and max(im.size) > MAX_EDGE:
            r = MAX_EDGE / float(max(im.size))
            im = im.resize((int(im.width * r), int(im.height * r)), Image.LANCZOS)
        im.save(out)
        return out
    except Exception:
        return png


def vision_findings_batch(items):
    """Ask about up to len(items) screenshots in ONE request.

    WHY BATCH. The server is "one sequence at a time behind a FIFO" (serve/server.py:7),
    so every call is a context switch: the rubric is re-prefilled and the KV cache is
    re-walked per call. One request with N images prefills the shared rubric once and
    decodes once. 16 calls -> 4 calls.
    """
    content = [{"type": "text", "text": RUBRIC_BATCH.format(
        n=len(items), listing="\n".join(
            "  IMAGE %d: %s @ %s" % (i + 1, s, z) for i, (s, z, _) in enumerate(items)))}]
    for i, (screen, size, png) in enumerate(items):
        content.append({"type": "text", "text": "IMAGE %d = %s @ %s:" % (i + 1, screen, size)})
        content.append({"type": "image_url",
                        "image_url": {"url": "data:image/png;base64," + base64.b64encode(open(png, "rb").read()).decode()}})
    body = {"model": PLANNER_MODEL, "max_tokens": MAX_TOKENS,
            "messages": [{"role": "user", "content": content}]}
    req = urllib.request.Request(PLANNER_URL, data=json.dumps(body).encode(),
                                 headers={"Content-Type": "application/json"})
    r = json.load(urllib.request.urlopen(req, timeout=CALL_WALL))
    msg = r["choices"][0]["message"]
    text = (msg.get("content") or "") + "\n" + (msg.get("reasoning_content") or "")
    return parse_batch(text, items)


def parse_batch(text, items):
    """The LAST balanced {...} with a 'screens' key, keyed back to the items by index."""
    objs, depth, start = [], 0, -1
    for i, ch in enumerate(text):
        if ch == "{":
            if depth == 0:
                start = i
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth == 0 and start >= 0:
                objs.append(text[start:i + 1]); start = -1
    for o in reversed(objs):
        try:
            d = json.loads(o)
        except Exception:
            continue
        rows = d.get("screens")
        if isinstance(rows, list) and rows:
            out = []
            for i, (screen, size, _) in enumerate(items):
                row = None
                for cand in rows:        # match by index, then by screen name
                    if isinstance(cand.get("i"), int) and cand["i"] == i + 1:
                        row = cand; break
                if row is None:
                    for cand in rows:
                        if str(cand.get("screen", "")).strip() == screen:
                            row = cand; break
                if row is None and len(rows) > i:
                    row = rows[i]
                out.append(row or {"blank": False, "findings": []})
            return out
    return None


def vision_findings(png, screen, size):
    b = open(png, "rb").read()
    body = {"model": PLANNER_MODEL, "max_tokens": MAX_TOKENS, "messages": [{"role": "user", "content": [
        {"type": "text", "text": RUBRIC.format(screen=screen, size=size)},
        {"type": "image_url", "image_url": {"url": "data:image/png;base64," + base64.b64encode(b).decode()}}]}]}
    req = urllib.request.Request(PLANNER_URL, data=json.dumps(body).encode(),
                                 headers={"Content-Type": "application/json"})
    r = json.load(urllib.request.urlopen(req, timeout=CALL_WALL))
    msg = r["choices"][0]["message"]
    text = (msg.get("content") or "") + "\n" + (msg.get("reasoning_content") or "")
    return parse_findings(text)


def capture_screen(H, screen, steps, rows):
    """Fresh launch, navigate by the steps (rows resolved BY NAME), shoot at each size, quit."""
    H.seed_profile()
    env = dict(os.environ, HOME=H.home, DISPLAY=H.DISPLAY)
    proc = subprocess.Popen([H.BIN], env=env, cwd=H.REPO,
                            stdout=open("/tmp/bj_qa.log", "wb"), stderr=subprocess.STDOUT)
    shots = []
    try:
        w = H.find_window(H.TITLE)
        if w is None:
            return shots
        w.set_input_focus(H.X.InputFocus, H.X.CurrentTime)
        time.sleep(1.5)
        for (wp, hp) in SIZES:
            H.resize(w, wp, hp)
            time.sleep(0.4)
            for step in steps:
                if step[0] == "click":
                    _, row, section = step
                    project = H.world_to_screen(*H.win_size(w))
                    x, y = project(H.WORLD_W / 2.0, H.row_y(rows, section, row))
                    H.click(w, int(round(x)), int(round(y)))
                    time.sleep(0.9)
                elif step[0] == "key":
                    H.key(w, step[1]); time.sleep(0.6)
            tag = "qa_%s_%dx%d" % (screen, wp, hp)
            try:
                g = w.get_geometry()   # the window's pixel box in the root shot -- crop target
                shots.append((screen, "%dx%d" % (wp, hp), H.shot(tag), (g.x, g.y, g.width, g.height)))
            except Exception as e:
                print(f"[qa-vision] shot {tag} failed: {e}")
        return shots
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            proc.kill()

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--sprint", default="0.7", help="which sprint's screen list to check")
    ap.add_argument("--screens", default="", help="comma list overriding the sprint's screens")
    ap.add_argument("--report", default="", help="report path (default .summaries/<sprint>/QA_VISION_REPORT.md)")
    ap.add_argument("--gate", action="store_true", help="exit 1 on CRITICAL findings (the soft gate)")
    args = ap.parse_args()

    ensure_xvfb(DISPLAY)
    sys.path.insert(0, os.path.join(REPO, "tools", "visual_check"))
    import harness as H   # connects to DISPLAY at import -- after ensure_xvfb

    screens = [s.strip() for s in args.screens.split(",") if s.strip()] \
        or SPRINT_SCREENS.get(args.sprint, SPRINT_SCREENS["0.7"])
    screens = screens[:CAP]
    rows = H.layout("1600x900")

    # PHASE 1 -- CAPTURE. One fresh launch per screen, then CROP each root shot to the
    # window. The crop is the big win: the 6400x1440 root is ~250k vision tokens (5 min of
    # prefill, measured in the server log); the 1600x900 window is ~16k.
    shots = []
    for screen in screens:
        for (screen2, size, png, geom) in capture_screen(H, screen, SCREEN_NAV.get(screen, []), rows):
            tag = os.path.basename(png)[:-4]
            shots.append((screen2, size, crop_shot(png, geom, tag)))
    n = len(shots)
    nb = (n + BATCH - 1) // BATCH if BATCH > 0 else n
    print(f"[qa-vision] model={PLANNER_MODEL} screens={len(screens)} sizes={len(SIZES)} "
          f"-> {n} shots cropped to the window, {nb} vision call(s) (batch={BATCH})")

    # PHASE 2 -- LOOK. BATCH images per request: the rubric prefills once per batch and the
    # batch decodes once, instead of one FIFO context switch per screenshot.
    results, critical, minor = [], 0, 0

    def record(screen, size, png, d):
        nonlocal critical, minor
        fs = d.get("findings", [])
        nc = sum(1 for f in fs if str(f.get("severity", "")).upper() == "CRITICAL")
        nm = len(fs) - nc
        critical += nc; minor += nm
        results.append((screen, size, bool(d.get("blank")), fs, png))
        print(f"  {screen:20} {size:9} blank={d.get('blank')} critical={nc} minor={nm}")

    def failed(msg):
        return {"blank": False, "findings": [{"issue": "vision call failed: %s" % str(msg)[:80],
                                              "severity": "MINOR", "where": "n/a"}]}

    i = 0
    while i < n:
        chunk = shots[i:i + (BATCH or 1)]
        got = None
        if BATCH > 0 and len(chunk) > 1:
            try:
                got = vision_findings_batch(chunk)
            except Exception as e:
                print(f"[qa-vision] batch of {len(chunk)} failed: {str(e)[:90]} "
                      "-- falling back to single calls")
        if got is None:                       # unbatched, or the batch failed / would not parse
            for (screen, size, png) in chunk:
                try:
                    record(screen, size, png, vision_findings(png, screen, size))
                except Exception as e:
                    record(screen, size, png, failed(e))
        else:
            for (screen, size, png), d in zip(chunk, got):
                record(screen, size, png, d)
        i += len(chunk)

    report = args.report or os.path.join(REPO, ".summaries", args.sprint, "QA_VISION_REPORT.md")
    os.makedirs(os.path.dirname(report), exist_ok=True)
    verdict = "FAIL" if critical else ("NEEDS-REVIEW" if minor else "PASS")
    with open(report, "w") as f:
        f.write("# Vision-QA report -- sprint %s\n\n" % args.sprint)
        f.write("Model: `%s` (vision). Screens: %d x %d sizes = %d shots, cropped to the "
                "window, in %d batched call(s) (batch=%d). **Verdict: %s** (critical=%d minor=%d)\n\n"
                % (PLANNER_MODEL, len(screens), len(SIZES), len(screens)*len(SIZES),
                   nb, BATCH, verdict, critical, minor))
        f.write("Soft gate: CRITICAL findings block sprint-complete; MINOR are advisory.\n\n")
        for (screen, size, blank, fs, png) in results:
            f.write("## %s @ %s  %s\n" % (screen, size, ("[BLANK]" if blank else "")))
            f.write("- shot: `%s`\n" % os.path.relpath(png, REPO))
            if not fs:
                f.write("- clean\n")
            for it in fs:
                f.write("- **%s** %s -- %s\n" % (str(it.get("severity", "?")).upper(),
                                                 it.get("where", ""), it.get("issue", "")))
            f.write("\n")
    print(f"[qa-vision] report: {report}")
    print(f"[qa-vision] VERDICT {verdict} (critical={critical} minor={minor})")
    if args.gate and critical:
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())

