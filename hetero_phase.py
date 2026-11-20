#!/usr/bin/env python3
"""Phase driver: run a SEQUENCE of orchestrator rounds to completion, from one manifest.

hetero_orch.py runs ONE round: planner -> TASK.md -> coder -> RESULT.md -> gate -> metrics.
A phase is a list of items, and the standing brief's own rule is "one item per round", so a
phase needs a loop above the orchestrator. That is this file.

    ./hetero_healthcheck.py && python3 hetero_phase.py --dry-run
    python3 hetero_phase.py --xvfb            # A1 -> A8 -> A3 -> A5
    python3 hetero_phase.py --only A1
    python3 hetero_phase.py --from A3 --xvfb

Items come from the ```step0 blocks in .summaries/0.5/PHASE_A.md (see that file for the
contract, the scope decision, the stop conditions and the commit policy). The driver never
invents a task: it dispatches what the manifest says and judges the round on measured facts.

Per item, in order:
  1. preflight  -- healthcheck exits 0, tree CLEAN, ctest -N count, profile md5, HEAD
  2. round      -- hetero_orch.py "<goal>" --brief B --verify --strict, streamed to a log
  3. read-back  -- the NEW record in METRICS.jsonl: gate.passed, acceptance.ok, test delta
  4. postchecks -- the item's own done-when, as shell commands
  5. commit     -- only if 2+3+4 are all green
  6. ledger     -- one line in PHASE_LEDGER.md, one JSON record in PHASE_METRICS.jsonl

Three design constraints, all earned by this repo:

  * **Logs go OUTSIDE the repo** (~/.cache/hetero_phase/). A log written into the tree during
    a round enters after.porcelain, lands in the round's `touched` set, and fails
    `scope_respected` -- the driver would break the gate it is driving.
  * **A dirty tree between items is a halt, not a warning.** Every 0.4 round ran dirty and made
    the porcelain delta the only way to isolate a round's work; the phase keeps the tree clean
    so each round's scope is readable.
  * **The driver does not revert on failure.** It stops and leaves the tree exactly as the
    round left it, because a halted phase is an inspection, not a cleanup.

Stdlib only, like the rest of the hetero_* family.
"""
from __future__ import annotations

import argparse
import json
import os
import re
import signal
import subprocess
import sys
import threading
import time
from datetime import datetime, timezone
from pathlib import Path

import hetero_lib as H

HERE = Path(__file__).resolve().parent
MANIFEST_DEFAULT = Path(".summaries") / "0.5" / "PHASE_A.md"
# The live coder server's config: the scope meter reads n_ctx out of it (see coder_window()).
CODER_CFG = Path("/home/william-ament/Documents/strata/Strata/strata-coder-iq1_m.json")
# Cline's system prompt + tool schemas, measured on iteration one of a real coder leg.
CLINE_BASELINE = 4831
# PHASE_A.md's Round size rule: a round's scope must be readable in ~25k tokens. Above that,
# split it -- which is what A1a/A1b and A8a/A8b are.
READ_BUDGET_TOKENS = 25_000
PHASE_LEDGER_FILE = "PHASE_LEDGER.md"
PHASE_METRICS_FILE = "PHASE_METRICS.jsonl"
# The orchestrator's OWN round record -- not the phase's. This distinction is not pedantry:
# the first A1 round ran 24 minutes, was measured, and FAILED, and the driver reported "the
# round never ran" because metrics_path() resolved to .summaries/0.4/PHASE_METRICS.jsonl, a
# file that does not exist -- zero records before, zero after, so nothing "happened".
ROUND_METRICS_FILE = "METRICS.jsonl"
LEGACY_HANDOFF = ".summaries/0.4"

# The gate that counts: the full suite, in the tree the gate gates on.
DEFAULT_CHECK_CMD = "cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure"

# The driver's own files. Untracked at start, they get one opening commit so round 1 begins
# from a clean tree (a dirty tree at an item's start is a halt condition).
PHASE_OWN = {".summaries/0.5/PHASE_A.md", "hetero_phase.py",
             f".summaries/0.5/{PHASE_LEDGER_FILE}", f".summaries/0.5/{PHASE_METRICS_FILE}"}


def _is_phase_own(p: str) -> bool:
    """The driver's own files, by pattern.

    PHASE_OWN names PHASE_A.md literally, so a Part B manifest (PHASE_B1.md ... PHASE_B6.md)
    is not the driver's own file: its opening commit would skip it and its preflight would
    treat a round's manifest edit as unexplained dirt. The comment below this block already
    records the lesson -- a fixed set is how PHASE_OWN missed hetero_selftest.py -- so the
    fix is the pattern, not a longer list.
    """
    return p in PHASE_OWN or bool(re.fullmatch(
        r"\.summaries/0\.5/(PHASE|NIGHT_)[A-Za-z0-9_]*\.(md|jsonl)", p))

# The harness's own modules. A3's round scored `scope_respected FAIL: 2 out of scope` and
# named `hetero_overnight.py` and `hetero_selftest.py` -- files the operator edited DURING
# the round, which entered after.porcelain and were attributed to the coder. The harness is
# not the coder's work and must never be measured as such.
#
# This is a PATTERN, not a literal list: a fixed set is how PHASE_OWN missed
# hetero_selftest.py in the first place. A coder that edits harness Python is still caught,
# by the hash-based do_not_touch checks, which survive this change because they compare
# content, not porcelain.
HARNESS_GLOB = "hetero_"


def _is_harness(path: str) -> bool:
    return Path(path).name.startswith(HARNESS_GLOB) and path.endswith(".py")

# ctest's own scratch log. This repo TRACKS Testing/, and every `ctest -N` -- including the
# driver's own test-count baseline -- rewrites LastTest.log. A clean-tree gate that the
# driver's own measuring trips is a gate that halts every phase, so this dirt is tolerated.
# It is not work, and it is not the coder's doing.
IGNORABLE_DIRT = {"Testing/Temporary/LastTest.log", "Testing/Temporary/LastTestsFailed.log",
                  "Testing/Temporary/CTestCostData.txt", "Testing/Temporary/CTestCache.json"}

# The handoff medium itself. The planner writes TASK.md moments before every baseline and it
# is never committed, so it sits in `porcelain` at the start of every item; RESULT.md,
# LEDGER.md and METRICS.jsonl are written by the harness mid-round for the same reason. A
# clean-tree gate that the harness's own bookkeeping trips is a gate that halts every phase
# -- the same trap as the ctest log above. These are not work and not the coder's doing;
# hetero_metrics already exempts them via ALWAYS_ALLOWED, and `touched` measures the delta.
HANDOFF_ARTIFACTS = {f".summaries/0.5/{n}" for n in
                     ("TASK.md", "RESULT.md", "LEDGER.md", "METRICS.jsonl", "EVIDENCE.md")}

SCALAR_KEYS = ("ORDER", "ITEM", "TITLE", "HANDOFF_DIR", "BRIEF", "GOAL", "CHECK_CMD",
               "VISION", "COMMIT", "FIRST_RED_TEST", "OPEN_DECISIONS", "DONE_WHEN",
               "READ_BUDGET", "DRIVER", "STATUS", "TIMEOUT")
LIST_KEYS = ("SCOPE", "DO_NOT_TOUCH", "MILESTONES", "POSTCHECK")
KEY_RE = re.compile(r"^([A-Z][A-Z_]*):\s*(.*)$")
BULLET_RE = re.compile(r"^\s*[-*]\s+(.*)$")
BLOCK_RE = re.compile(r"(?ms)^```step0[ \t]*\n(.*?)^```[ \t]*$")


def _clean(value: str) -> str:
    """Strip the backticks the manifest uses so hetero_metrics can harvest the path."""
    return value.strip().strip("`").strip()


def driver_of(item: dict) -> str:
    """The item's DRIVER key, normalized: lower-cased, with the manifest's trailing
    `# comment` removed the way `item_timeout` strips TIMEOUT's.

    Every consumer MUST go through this. A bare `== "verify"` reads the comment as part of
    the value, and the item silently runs as a full planner+coder round -- which for a
    landed Part B item means paying ~4,000 s to redo committed work, the exact thing
    DRIVER: verify exists to prevent. Proven by a control in hetero_selftest.py.
    """
    return (item.get("DRIVER") or "").strip().lower().split("#")[0].strip()


def parse_manifest(path: Path) -> list[dict]:
    """Every ```step0 block in the manifest, as a dict (list keys -> list of strings).

    A block with no ITEM is skipped loudly: a silently-dropped item is how a phase ends up
    shipping four of five things and reporting five.
    """
    if not path.exists():
        raise SystemExit(f"[phase] manifest not found: {path}")
    text = path.read_text(encoding="utf-8")
    items: list[dict] = []
    for block in BLOCK_RE.finditer(text):
        item: dict = {k: "" for k in SCALAR_KEYS}
        item.update({k: [] for k in LIST_KEYS})
        open_list: str | None = None
        for raw in block.group(1).splitlines():
            m = KEY_RE.match(raw)
            if m:
                key, val = m.group(1), m.group(2).strip()
                if key in LIST_KEYS:
                    open_list = key
                    item[key] = []
                elif key in SCALAR_KEYS:
                    open_list = None
                    item[key] = val
                else:
                    print(f"[phase] note: unknown key {key!r} in a step0 block (ignored)")
                continue
            b = BULLET_RE.match(raw)
            if b and open_list:
                item[open_list].append(_clean(b.group(1)))
                continue
            if raw.strip() and open_list and item[open_list]:
                item[open_list][-1] += " " + raw.strip()
                continue
            if raw.strip():
                print(f"[phase] note: unparsed step0 line ignored: {raw.strip()[:60]}")
        if not item["ITEM"]:
            print("[phase] WARNING: a step0 block has no ITEM: -- it is NOT in the phase")
            continue
        item["order"] = int(item["ORDER"]) if item["ORDER"].strip().isdigit() else len(items) + 1
        item["scope"] = item.pop("SCOPE")
        item["do_not_touch"] = item.pop("DO_NOT_TOUCH")
        item["postchecks"] = item.pop("POSTCHECK")
        item["milestones"] = item.pop("MILESTONES")
        items.append(item)
    declared = len(re.findall(r"^ITEM:", text, re.M))
    if declared and declared != len(items):
        raise SystemExit(
            f"[phase] MANIFEST DEFECT: {path.name} declares {declared} ITEM: line(s) but "
            f"{len(items)} step0 block(s) parsed. A block whose closing ``` fence is not "
            f"alone on its line is invisible to BLOCK_RE, so its item vanishes -- the phase "
            f"then runs fewer rounds than it advertises, which is how a queue reports a "
            f"finished night that dispatched nothing. Check the fences.")
    items.sort(key=lambda i: i["order"])
    return items


# ------------------------------------------------------------------ repo state

import hashlib  # noqa: E402 -- kept beside its only users


def _git(repo: str, *args: str) -> subprocess.CompletedProcess:
    return subprocess.run(["git", "-C", repo, *args], text=True, capture_output=True)


def porcelain(repo: str) -> list[str]:
    """Every dirty path. Same parse hetero_metrics uses, so the two never disagree."""
    out: list[str] = []
    for line in _git(repo, "status", "--porcelain").stdout.splitlines():
        if len(line) < 4:
            continue
        path = line[3:].strip()
        if " -> " in path:
            path = path.split(" -> ")[-1]
        out.append(path.strip('"'))
    return sorted(out)


def head(repo: str) -> str:
    return _git(repo, "rev-parse", "--short", "HEAD").stdout.strip()


def test_count(repo: str, build_dir: str) -> int | None:
    """`ctest -N` total, or None when the dir is not configured -- never guess."""
    proc = subprocess.run(["ctest", "--test-dir", build_dir, "-N"], cwd=repo,
                          text=True, capture_output=True)
    m = re.search(r"Total Tests:\s*(\d+)", proc.stdout)
    return int(m.group(1)) if m else None


def sync_build(repo: str, build_dir: str) -> str | None:
    """Make `build_dir` describe the CURRENT tree before any test count is read from it.

    Catch2 registers CTest tests at BUILD time (`catch_discover_tests` runs the binary with
    --list-test-names-only), so a build dir's test list is a snapshot of the LAST BUILD,
    not of the tree. B1a's round built 14 new tests, its work was then PRESERVED, and
    `build/` went on advertising 522 tests the tree no longer contains. The next round's
    baseline reads 522, its gate rebuilds to 508, and `test_count_not_lower` -- a HARD
    acceptance check -- fails a round that did nothing wrong. A baseline measured from a
    stale build is not a baseline.

    Incremental, so this is not extra work in the common case: the gate builds the same
    directory moments later, and an up-to-date tree costs seconds.
    """
    before = test_count(repo, build_dir)
    proc = subprocess.run(["cmake", "--build", build_dir, "-j8"], cwd=repo,
                          text=True, capture_output=True)
    if proc.returncode != 0:
        tail = (proc.stdout + proc.stderr).strip().splitlines()[-3:]
        return (f"{build_dir} does not build from the current tree -- refusing to "
                f"baseline: " + " | ".join(t.strip()[:90] for t in tail))
    after = test_count(repo, build_dir)
    if before is not None and after is not None and before != after:
        print(f"[phase] build dir re-synced to the tree: tests {before} -> {after} "
              f"(that count was a snapshot of the last build, not of the tree)")
    return None


def profile_md5() -> str | None:
    p = Path("~/.local/share/blackjack/saves/player_profile.json").expanduser()
    if not p.exists():
        return None
    h = hashlib.md5()
    with p.open("rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def now() -> str:
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


# ------------------------------------------------------ the round's measured record

def metrics_path(repo: str, handoff_dir: str) -> Path:
    """The ROUND's record (hetero_metrics.append writes METRICS.jsonl), not the phase's."""
    return Path(repo) / handoff_dir / ROUND_METRICS_FILE


def count_records(path: Path) -> int:
    if not path.exists():
        return 0
    return sum(1 for line in path.read_text(encoding="utf-8").splitlines() if line.strip())


def last_record(path: Path) -> dict | None:
    """The newest JSON object line. Tolerates a non-dict line: 0.4's file has history."""
    if not path.exists():
        return None
    lines = [l for l in path.read_text(encoding="utf-8").splitlines() if l.strip()]
    for raw in reversed(lines):
        try:
            rec = json.loads(raw)
        except json.JSONDecodeError:
            continue
        if isinstance(rec, dict):
            return rec
    return None


def read_new_record(path: Path, before: int, grace_s: float = 25.0) -> dict | None:
    """The round's record, allowing for the child's write landing after stdout EOF.

    The wording on failure is deliberately narrow. A missing record means *this file* gained
    no line; it does not mean the round did not happen, and the driver's first version
    claimed exactly that about a round that ran 1,453 s and was measured.
    """
    deadline = time.time() + grace_s
    while True:
        if count_records(path) > before:
            rec = last_record(path)
            if rec is not None:
                return rec
        if time.time() >= deadline:
            return None
        time.sleep(1.0)


def hard_failures(record: dict) -> list[str]:
    acc = record.get("acceptance") or {}
    return [c.get("name", "?") for c in (acc.get("checks") or [])
            if c.get("hard") and not c.get("ok")]


# ------------------------------------------------------------------- the round

def orch_supports_handoff_dir(repo: str, cache: dict) -> bool:
    """Does hetero_orch.py accept --handoff-dir yet? A1 is the round that makes it true."""
    if "handoff_flag" not in cache:
        proc = subprocess.run([sys.executable, "hetero_orch.py", "--help"], cwd=repo,
                              text=True, capture_output=True)
        cache["handoff_flag"] = "--handoff-dir" in (proc.stdout + proc.stderr)
    return cache["handoff_flag"]


def resolve_handoff_dir(item: dict, repo: str, cache: dict) -> str:
    """Where THIS round's TASK / RESULT / LEDGER / METRICS land.

    The manifest names the dir each item wants, but the driver asks the orchestrator what it
    actually supports instead of trusting the manifest: A1's own round cannot use the flag it
    is adding, so before A1 lands everything lands in 0.4 -- exactly as NEXT_STEPS.md says,
    and the fix is A1's job, not something to work around by hand-editing 0.4's files.
    """
    want = (item.get("HANDOFF_DIR") or "").strip()
    if orch_supports_handoff_dir(repo, cache):
        return want or ".summaries/0.5"
    if want and want != LEGACY_HANDOFF:
        print(f"[phase] note: hetero_orch.py has no --handoff-dir yet, so this round's handoff "
              f"lands in {LEGACY_HANDOFF} (A1 is the round that changes that)")
    return LEGACY_HANDOFF



def goal_text(item: dict, manifest_rel: str) -> str:
    """The goal handed to the planner. It POINTS at the manifest block instead of restating
    it, so the manifest stays the single source of truth and TASK.md stays inside its budget.
    """
    parts = [
        f"{item['ITEM']} - {item['TITLE']}.",
        f"Read the '{item['ITEM']}' Step 0 block in {manifest_rel} and author TASK.md for "
        "exactly that one item.",
        f"GOAL: {item['GOAL']}",
        "In TASK.md: copy the block's 'Files in scope' (DROP any file this round will not "
        "write and ADD any file it discovers it must write -- scope_complete fails a declared "
        "literal file that is never changed), copy its 'Do NOT touch' list verbatim, put its "
        "milestones in 'Do exactly' in order, make its FIRST_RED_TEST step 1 (write the test, "
        "confirm it is red, name it), and put its DONE_WHEN in 'Acceptance'.",
        f"Open decisions to answer in the opening report: {item['OPEN_DECISIONS'] or 'none'}.",
        "Post-round checks that MUST pass: " + " | ".join(item["postchecks"]) + ".",
        "One item only: do not start any other Part A or Part B item, and write nothing "
        "outside the declared scope.",
    ]
    return " ".join(parts)


def vision_available(item: dict, repo: str) -> bool:
    """A --vision script must exist before it is run. A3 authors its own check, so on the
    first A3 round there is nothing to screenshot -- that is expected, not a failure.
    """
    script = (item.get("VISION") or "").strip()
    if not script:
        return False
    last = script.split()[-1]
    if Path(repo, last).exists():
        return True
    print(f"[phase] vision skipped: {last} does not exist yet (the round authors it)")
    return False


def item_timeout(item: dict, args) -> int:
    """The per-agent timeout for THIS item, in seconds.

    The orchestrator's default is 1800s -- 30 minutes per agent leg. B1a's round ran 4,033s
    and its coder leg was killed at the 30-minute mark: `coder_finished_clean FAIL: 1 leg(s):
    no_run_result -- DIED mid-round`. The work was COMPLETE: 5/5 declared files delivered,
    0 outside scope, 10/10 do-not-touch clean, gate green, 99 tool calls with 0 forbidden
    reads. It was thrown away because a 67-minute round was handed a 30-minute leg, and the
    archive that was supposed to protect it was empty. A round's budget has to come from the
    round, so the manifest states it.
    """
    raw = (item.get("TIMEOUT") or "").strip()
    if not raw:
        return args.timeout
    try:
        return int(raw.split()[0].replace(",", ""))
    except ValueError:
        print(f"[phase] TIMEOUT {raw!r} is not an integer -- using --timeout {args.timeout}")
        return args.timeout


def build_cmd(item: dict, args, repo: str, handoff_dir: str, goal: str,
              cache: dict, vision_ok: bool, deadline: float | None = None,
              max_rounds: int | None = None) -> list[str]:
    cmd = [sys.executable, "hetero_orch.py", goal,
           "--repo", repo,
           "--brief", item["BRIEF"] or "handoff_prompt.md",
           "--check-cmd", item["CHECK_CMD"] or args.check_cmd,
           "--max-rounds", str(args.max_rounds if max_rounds is None else max_rounds),
           "--timeout", str(item_timeout(item, args)),
           "--thinking", args.thinking]
    if deadline:
        # The driver's own deadline, handed down so the orchestrator can refuse to start a
        # verify round it cannot pay for. Without it the orchestrator happily authorizes
        # 1 planner + 3 coder legs (6 h) inside whatever wall clock the queue imposed --
        # which is the arithmetic that killed B2b.
        cmd += ["--deadline-epoch", str(int(deadline))]
    if args.verify:
        cmd.append("--verify")
    if args.strict:
        cmd.append("--strict")
    if args.skip_plan:
        cmd.append("--skip-plan")
    if args.force:
        cmd.append("--force")
    if orch_supports_handoff_dir(repo, cache):
        cmd += ["--handoff-dir", handoff_dir]
    if vision_ok:
        cmd += ["--vision", item["VISION"].strip()]
    return cmd


def _newest_transcript(base: Path) -> tuple[float, str]:
    """The newest session transcript under `base`, and its path. (-1, "") when unreadable."""
    best, newest = 0.0, ""
    try:
        for d in base.iterdir():
            try:
                for f in d.glob("*.messages.json"):
                    try:
                        m = f.stat().st_mtime
                    except OSError:
                        continue
                    if m > best:
                        best, newest = m, str(f)
            except OSError:
                continue
    except OSError:
        return -1.0, ""
    return (best, newest) if best else (-1.0, "")


def coder_transcript_mtime() -> tuple[float, str]:
    """The newest coder session transcript's mtime, and its path.

    This is the round's LIVENESS signal, and it is NOT the server's /health endpoint: the
    B2b coder livelocked client-side for 73 minutes with `clite` at 57% CPU while the
    coder server sat idle and answered /health perfectly. A real iteration moves the
    transcript file; a livelock does not. Returns (-1, "") when nothing is readable.

    `HETERO_CODER_SESSIONS` repoints the scan at a fixture dir, so the watchdog has a
    control in hetero_selftest.py. The first version of the watchdog had no such control,
    shipped a false positive, and killed B2c's leg at 745s on the first live run.
    """
    return _newest_transcript(Path(os.environ.get("HETERO_CODER_SESSIONS")
                                   or (Path(H.CODER_DIR) / "state" / "sessions")))


def planner_transcript_mtime() -> tuple[float, str]:
    """The planner leg's liveness signal -- the same signal, on the other model.

    Added 2026-11-20 after the B2c round died with its PLANNER hung: clite (pid 562331) sat
    62 minutes at 0% CPU in poll_schedule_timeout, the planner server idle, and the round
    wrote nothing. `run_stream` wraps the WHOLE round (planner leg THEN coder leg), so a
    watchdog that reads only the coder transcript is blind for the first 10-15 minutes of
    every item, and a hung planner leg was visible to nothing but `--timeout`.
    """
    return _newest_transcript(Path(os.environ.get("HETERO_PLANNER_SESSIONS")
                                   or (Path(H.PLANNER_DIR) / "state" / "sessions")))


def run_stream(cmd: list[str], cwd: str, log_path: Path,
               deadline: float | None = None, stall_seconds: int = 0,
               label: str = "leg") -> tuple[int, str | None]:
    """Run a leg, streaming live AND teeing to a log OUTSIDE the repo.

    The log location is not cosmetic: a file written inside the tree during a round enters
    after.porcelain, enters the round's `touched` set, and fails scope_respected. The driver
    would break the gate it is driving.

    TWO WALL CLOCKS, because clite's own `--timeout` is not one. The B2b leg was handed
    `--timeout 5400` and ran 2 h 15 m: that flag bounds a single request, not the run, and
    `subprocess.run` in hetero_orch.py passes no timeout at all. So the harness bounds the
    PROCESS here.
      deadline       epoch seconds; the leg is killed once it passes, so a leg can never
                     outlive the driver's own budget and be SIGKILLed mid-write.
      stall_seconds  kill the leg once the coder transcript has stopped advancing for this
                     long -- the livelock signature (clite burning CPU, server idle).
    A killed leg returns (128+signal, reason); the caller preserves the tree, it does not
    discard it.

    THE STALL CLOCK STARTS ONLY WHEN THIS LEG'S CODER SESSION EXISTS. The planner leg runs
    FIRST and spends 10-15 minutes authoring TASK.md; the whole time, the newest coder
    transcript on disk is the PREVIOUS round's, frozen for hours. The first version of this
    watchdog baselined "last move" at leg start and so measured the previous round's age:
    it killed B2c at 745s, 12 minutes into a round whose coder had not started yet, and
    `--retry-passes 1` would have done it twice before the cascade moved on. A watchdog that
    fires on a round that has not begun is worse than no watchdog: it is a guaranteed FAIL
    on every item in the queue.
    """
    log_path.parent.mkdir(parents=True, exist_ok=True)
    printable = " ".join(repr(c) if re.search(r"[\s|;&]", c) else c for c in cmd)
    killed: dict = {}

    with log_path.open("w", encoding="utf-8") as fh:
        fh.write(f"$ {printable}\n")
        fh.flush()
        print(f"[phase] running ({len(cmd)} args) -- full command in {log_path}"
              + (f"; deadline in {max(0, deadline - time.time()):,.0f}s" if deadline else "")
              + (f"; stall limit {stall_seconds}s" if stall_seconds else ""))
        proc = subprocess.Popen(cmd, cwd=cwd, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True,
                                start_new_session=True)

        def _watch() -> None:
            leg_start = time.time()
            base_mtime, last_move = 0.0, leg_start
            seen, seen_role, armed = "", "", False
            while proc.poll() is None:
                now = time.time()
                if deadline and now > deadline:
                    killed["why"] = (f"{label.upper()}-DEADLINE: the leg ran past its "
                                     f"wall-clock deadline by {now - deadline:.0f}s")
                    break
                if stall_seconds > 0:
                    # A round is live when EITHER model's transcript moves. run_stream wraps
                    # the whole round, so the planner leg runs FIRST and the coder transcript
                    # on disk is the PREVIOUS round's for the first 10-15 minutes: watching
                    # only the coder is blind to a hung planner (2026-11-20, 62 min at 0% CPU),
                    # and watching only the newest mtime overall is how the false positive died.
                    for role, src in (("planner", planner_transcript_mtime),
                                      ("coder", coder_transcript_mtime)):
                        m, path = src()
                        if m >= leg_start and m > base_mtime:
                            # A transcript that moved AFTER the leg began belongs to THIS leg.
                            base_mtime, last_move, seen, seen_role = m, now, path, role
                            armed = True
                    if armed and now - last_move > stall_seconds:
                        killed["why"] = (
                            f"{label.upper()}-STALL: the {seen_role} transcript "
                            f"({Path(seen).name}) has not advanced in "
                            f"{int(now - last_move)}s -- clite is livelocked, the "
                            f"{seen_role} server is idle")
                        break
                time.sleep(15)
            if killed.get("why"):
                print(f"[phase] {killed['why']} -- killing the leg's process group")
                try:
                    os.killpg(os.getpgid(proc.pid), signal.SIGKILL)
                except (OSError, ProcessLookupError):
                    pass

        watcher = threading.Thread(target=_watch, daemon=True)
        watcher.start()
        for line in (proc.stdout or []):
            sys.stdout.write(line)
            sys.stdout.flush()
            fh.write(line)
            fh.flush()
        proc.wait()

    if killed.get("why"):
        return 128 + 9, killed["why"]
    return proc.returncode, None


def run_postchecks(item: dict, repo: str) -> list[dict]:
    """The item's own done-when, as commands. A green gate over an unmet done-when is not done."""
    out: list[dict] = []
    for cmd in item["postchecks"]:
        proc = subprocess.run(cmd, shell=True, cwd=repo, text=True, capture_output=True)
        tail = (proc.stdout + "\n" + proc.stderr).strip().splitlines()[-6:]
        ok = proc.returncode == 0
        print(f"[postcheck] {'ok  ' if ok else 'FAIL'} $ {cmd}")
        for line in tail:
            print(f"            {line}")
        out.append({"cmd": cmd, "ok": ok, "exit": proc.returncode, "tail": tail})
    return out


def commit_item(item: dict, repo: str) -> dict:
    msg = item["COMMIT"] or f"feat(0.5 {item['ITEM']}): {item['TITLE']}"
    if _git(repo, "add", "-A").returncode != 0:
        return {"ok": False, "hash": None, "msg": msg, "why": "git add -A failed"}
    if _git(repo, "diff", "--cached", "--quiet").returncode == 0:
        return {"ok": False, "hash": None, "msg": msg,
                "why": "nothing staged -- the round wrote no files"}
    c = _git(repo, "commit", "-m", msg)
    if c.returncode != 0:
        return {"ok": False, "hash": None, "msg": msg,
                "why": (c.stdout + c.stderr).strip()[:200]}
    return {"ok": True, "hash": head(repo), "msg": msg, "why": ""}



# ------------------------------------------------------------------ phase record

import hetero_metrics as M  # noqa: E402 -- the measurement layer, reused not re-derived


def phase_dir(repo: str) -> Path:
    return Path(repo) / ".summaries" / "0.5"


def ledger_append(repo: str, line: str) -> None:
    path = phase_dir(repo) / PHASE_LEDGER_FILE
    path.parent.mkdir(parents=True, exist_ok=True)
    stamp = datetime.now(timezone.utc).strftime("%Y-%m-%d %H:%MZ")
    with path.open("a", encoding="utf-8") as fh:
        fh.write(f"- {stamp} {line}\n")


def metrics_append(repo: str, record: dict) -> Path:
    path = phase_dir(repo) / PHASE_METRICS_FILE
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("a", encoding="utf-8") as fh:
        fh.write(json.dumps(record, ensure_ascii=False, sort_keys=True) + "\n")
    return path


# -------------------------------------------------------------------- preflight

def ensure_xvfb(display: str) -> None:
    """The visual-check harness drives the real binary under Xvfb; :97 is the docs' display."""
    sock = Path("/tmp/.X11-unix") / f"X{display.lstrip(':')}"
    if sock.exists():
        print(f"[phase] {display} is already up")
        return
    proc = subprocess.Popen(["Xvfb", display, "-screen", "0", "1600x1024x24"],
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    for _ in range(40):
        if sock.exists():
            print(f"[phase] started Xvfb {display} (pid {proc.pid})")
            return
        time.sleep(0.25)
    print(f"[phase] WARNING: Xvfb {display} did not come up -- on-screen checks will fail")


def preflight(repo: str) -> str | None:
    """Return a halt reason, or None when it is safe to launch a round."""
    rc = subprocess.run([sys.executable, "hetero_healthcheck.py"], cwd=repo).returncode
    if rc != 0:
        return f"hetero_healthcheck.py exited {rc} -- a round cannot start broken"
    dirty = [p for p in porcelain(repo)
             if not _is_phase_own(p) and not _is_harness(p)
             and p not in IGNORABLE_DIRT | HANDOFF_ARTIFACTS]
    if dirty:
        return ("tree is not clean at this item's start: " + ", ".join(dirty[:8])
                + (" ..." if len(dirty) > 8 else "")
                + " -- a dirty tree makes the round's scope delta unreadable")
    return None


def open_phase_commit(repo: str, manifest: str = "") -> None:
    """Commit the phase's own files so round 1 starts from a clean tree."""
    own = [p for p in porcelain(repo) if _is_phase_own(p) or _is_harness(p)]
    if not own:
        return
    print(f"[phase] opening commit for the phase's own files: {', '.join(own)}")
    # Add ONLY the phase's own paths: `git add -A` here would sweep in any unrelated dirt the
    # tree arrived with, and the phase would silently commit work it did not do.
    _git(repo, "add", "--", *own)
    # Derived, not hardcoded. The message used to read "open the Part A phase -- PHASE_A.md"
    # unconditionally, so a Part B run committed its report under a Part A label -- which is
    # what a6806df and 7928e27 both are: two Part A messages on a Part B night.
    stem = Path(manifest).stem.replace("PHASE_", "") if manifest else "unnamed"
    name = Path(manifest).name if manifest else "<no --manifest>"
    c = _git(repo, "commit", "-m",
             f"chore(0.5): open the {stem} phase -- {name} and harness files")
    if c.returncode != 0:
        print("[phase] WARNING: opening commit failed: "
              + (c.stdout + c.stderr).strip()[:200])


def scope_bytes(item: dict, repo: str) -> int:
    """Declared scope as an UPPER BOUND on reading: the summed size of the files in scope.

    It overstates a range-read round (a 46-line strike in NEXT_STEPS.md costs ~46 lines, not
    59,621 chars), so it is a warning and never a verdict. It exists because A1's declared
    scope was 227,312 chars = ~56.8k tokens against a 60.7k window, and the round died at the
    wall without any check in the harness naming the cause.
    """
    total = 0
    for p in item["scope"]:
        f = Path(repo) / p
        if f.exists():
            total += f.stat().st_size
    return total


def coder_window() -> tuple[int, int]:
    """(n_ctx, usable) read out of the LIVE coder server config, not out of a constant.

    The coder's ceiling has moved 8192 -> 32768 -> 65536 -> 131072 in three days. A hard-coded
    "60.7k usable" in the scope meter is a number that goes stale and then lies about a round
    fitting, which is the exact failure that killed A1 -- so read the file the server starts
    from. Cline's own prompt+tools cost 4,831 tokens on iteration one (hetero_coder_ctx.py).
    """
    n = 0
    try:
        args = json.loads(CODER_CFG.read_text(encoding="utf-8")).get("args") or []
        if "--max-context" in args:
            n = int(args[args.index("--max-context") + 1])
    except (OSError, ValueError, json.JSONDecodeError):
        pass
    if n <= 0:
        n = 65536          # the documented recipe; the config is missing or unreadable
    return n, n - CLINE_BASELINE


def select(items: list[dict], only: str, frm: str, max_items: int) -> list[dict]:
    if only:
        want = [o.strip() for o in only.split(",") if o.strip()]
        items = [i for i in items if i["ITEM"] in want]
        missing = set(want) - {i["ITEM"] for i in items}
        if missing:
            raise SystemExit(f"[phase] not in the manifest: {', '.join(sorted(missing))}")
    if frm:
        idx = next((n for n, i in enumerate(items) if i["ITEM"] == frm), None)
        if idx is None:
            raise SystemExit(f"[phase] --from {frm} is not in the manifest")
        items = items[idx:]
    return items[:max_items] if max_items else items


def verdict_of(rc: int, rec: dict | None, posts: list[dict],
               metrics_file: Path | None = None) -> list[str]:
    """Why this item is NOT done. Empty means every measured fact says it is.

    The NO-OP and CONTEXT STARVED rules exist because the gate is structurally blind to an
    empty round: a coder that writes nothing leaves the suite exactly as green as it started.
    A1 proved it -- gate green after 1 round, tests 461->461, `touched: []`, and the only
    check that caught the emptiness was scope_complete (0/8 delivered).
    """
    reasons: list[str] = []
    if rc != 0:
        reasons.append(f"orchestrator exit {rc}")
    if rec is None:
        reasons.append("no new record in "
                       + (str(metrics_file) if metrics_file else "the round's METRICS.jsonl")
                       + " -- this round produced no measurement")
    else:
        if not (rec.get("gate") or {}).get("passed"):
            reasons.append("gate red")
        acc = rec.get("acceptance") or {}
        if not acc.get("ok"):
            reasons.append("acceptance FAIL: " + (",".join(hard_failures(rec)) or "unknown"))
        if not (acc.get("touched") or []):
            reasons.append("NO-OP: the round touched 0 files -- a green gate over an empty "
                           "tree is the suite sitting exactly where it started")
        coder = rec.get("coder") or {}
        tin, tout = int(coder.get("input") or 0), int(coder.get("output") or 0)
        if tin > 400_000 and tout < 10_000:
            reasons.append(f"CONTEXT STARVED: {tin:,} prompt tokens read against {tout:,} "
                           "written -- the coder spent the window reading and had no room to "
                           "edit (Cline still reports finish=completed; trust the ratio)")
    reasons += ["postcheck failed: " + p["cmd"] for p in posts if not p["ok"]]
    return reasons


def summary_table(results: list[dict]) -> str:
    rows = [f"{'item':<6} {'verdict':<8} {'tests':<12} {'gate':<6} {'commit':<9} why",
            "-" * 78]
    for r in results:
        rows.append(f"{r['item']:<6} {r['verdict']:<8} {r['tests']:<12} "
                    f"{str(r['gate']):<6} {str(r['commit'] or '-'):<9} "
                    f"{'; '.join(r['reasons'])[:120]}")
    return "\n".join(rows)



def phase_footer(items: list[dict], results: list[dict]) -> tuple[str, int]:
    """The one-line phase verdict and the exit code. Split out so it can be tested directly.

    The denominator is the SELECTED list, and a halt `break`s the loop -- so on a halted run
    `results` holds one row while `items` holds five, and the footer used to print
    `0/5 item(s) DONE` under a summary table with a single row. That reads as "five items
    attempted, none shipped" when the truth was "one attempted, four never started". So the
    line names all three numbers and the item that stopped the loop.

    A MANUAL item is not a round the driver can complete, so it must not read as a failure
    once every round ships: 5 DONE + 1 MANUAL is a finished phase, not 5/6.
    """
    done = sum(1 for r in results if r["verdict"] == "DONE")
    manual = sum(1 for r in results if r["verdict"] == "MANUAL")
    attempted = len(results)
    not_started = len(items) - attempted
    stopper = next((r["item"] for r in reversed(results)
                    if r["verdict"] not in ("DONE", "MANUAL")), None)
    tail = (f", {manual} MANUAL (driven by hand -- its postchecks are the proof)"
            if manual else "")
    if not_started:
        tail += (f" -- {attempted} item(s) ATTEMPTED, {not_started} NOT STARTED "
                 f"(the loop broke after {stopper or 'the last item'}); the denominator is the "
                 f"{len(items)} selected item(s), not the whole manifest")
    return (f"{done}/{attempted} ATTEMPTED item(s) DONE{tail}",
            0 if done + manual == len(items) else 1)


# -------------------------------------------------------------------------- main

def main() -> int:
    ap = argparse.ArgumentParser(
        description="Run a sequence of hetero_orch.py rounds defined by a phase manifest "
                    "(default .summaries/0.5/PHASE_A.md: A1 -> A8 -> A3 -> A5).")
    ap.add_argument("--manifest", default=str(MANIFEST_DEFAULT),
                    help="the phase manifest: one ```step0 block per item")
    ap.add_argument("--repo", default=".", help="working directory (default: cwd)")
    ap.add_argument("--only", default="", help="run only these items, comma-separated (A1,A3)")
    ap.add_argument("--from", dest="frm", default="", help="start at this item")
    ap.add_argument("--max-items", type=int, default=0, help="cap the number of items")
    ap.add_argument("--dry-run", action="store_true",
                    help="print the plan and the exact commands, run nothing")
    ap.add_argument("--no-commit", dest="commit", action="store_false",
                    help="do not commit; runs ONE item and stops, leaving the work for a human")
    ap.add_argument("--continue-on-fail", action="store_true",
                    help="record a FAIL and move on (refuses when the tree is left dirty)")
    ap.add_argument("--no-verify", dest="verify", action="store_false",
                    help="do not run the gate (default: --verify)")
    ap.add_argument("--no-strict", dest="strict", action="store_false",
                    help="an acceptance failure does not change the exit code (default: --strict)")
    ap.add_argument("--skip-plan", action="store_true",
                    help="dispatch the TASK.md already on disk, for every selected item")
    ap.add_argument("--force", action="store_true", help="pass --force to the orchestrator")
    ap.add_argument("--check-cmd", default=DEFAULT_CHECK_CMD,
                    help="the gate, used by any item with no CHECK_CMD of its own")
    ap.add_argument("--max-rounds", type=int, default=3, help="max verify/fix rounds per item")
    ap.add_argument("--timeout", type=int, default=1800, help="per-agent timeout in seconds")
    ap.add_argument("--wall-seconds", type=int, default=0,
                    help="this driver's OWN wall-clock budget, in seconds (0 = unbounded). "
                         "The queue passes --item-timeout minus a reserve. The driver sizes "
                         "--max-rounds to the agent legs it can actually pay for and refuses "
                         "to START an item it cannot fund, so a leg is never SIGKILLed "
                         "mid-write and left dirty. 3 rounds x (planner+coder) x TIMEOUT is "
                         "6h of authorized legs; a 3h wall clock kills that arithmetic.")
    ap.add_argument("--stall-minutes", type=int, default=12,
                    help="kill a leg whose coder transcript has not advanced for this many "
                         "minutes (0 disables). The livelock signature measured 2026-11-20: "
                         "clite at 57%% CPU for 73 minutes with the coder server idle.")
    ap.add_argument("--thinking", default="high",
                    choices=["none", "low", "medium", "high", "xhigh"],
                    help="planner reasoning effort")
    ap.add_argument("--xvfb", metavar="DISPLAY", nargs="?", const=":97", default=None,
                    help="start this Xvfb display if it is not up (bare --xvfb means :97) -- "
                         "the visual-check harness needs one")
    ap.set_defaults(commit=True, verify=True, strict=True)
    args = ap.parse_args()

    repo = str(Path(args.repo).resolve())
    # The driver's OWN deadline. `--wall-seconds` is the queue's --item-timeout minus a
    # reserve, so the driver stops itself BEFORE the queue's SIGKILL lands. A leg killed
    # mid-write leaves the tree dirty, and a dirty tree self-cancels every item behind it
    # in the clean-tree preflight: the 2026-11-20 night lost 10 items in 9 seconds that way.
    run_deadline = (time.time() + args.wall_seconds) if args.wall_seconds > 0 else None
    if run_deadline:
        print(f"[phase] wall clock {args.wall_seconds:,}s -- the driver sizes --max-rounds "
              f"to the legs it can fund and stops itself before the queue's kill")
    manifest = Path(args.manifest)
    if not manifest.is_absolute():
        manifest = Path(repo) / manifest
    items = select(parse_manifest(manifest), args.only, args.frm, args.max_items)
    if not items:
        print("[phase] nothing selected")
        return 1
    if not args.commit and len(items) > 1:
        print("[phase] --no-commit: running ONE item and stopping -- the next item's start "
              "requires a clean tree, and that requirement is the point")
        items = items[:1]

    root_bd = M.build_dir_from_cmd(args.check_cmd)
    branch = _git(repo, "rev-parse", "--abbrev-ref", "HEAD").stdout.strip()
    print(f"[phase] repo={repo}\n[phase] branch={branch}  HEAD={head(repo)}  "
          f"tests={test_count(repo, root_bd)} (as registered in {root_bd}; re-synced to "
          f"the tree per item)  profile_md5={str(profile_md5())[:12]}")
    print(f"[phase] manifest={manifest}")
    print("[phase] items: " + " -> ".join(i["ITEM"] for i in items))
    print(f"[phase] gate={args.check_cmd}\n[phase] commit={'on' if args.commit else 'OFF'}  "
          f"verify={args.verify}  strict={args.strict}  thinking={args.thinking}")

    if args.dry_run:
        cache: dict = {}
        _n_ctx, usable = coder_window()
        print(f"[phase] coder window: n_ctx {_n_ctx:,} - Cline's {CLINE_BASELINE:,} = "
              f"~{usable:,} usable tokens")
        for item in items:
            if (item.get("STATUS") or "").strip().lower().startswith(("done", "shipped", "landed")):
                print(f"\n--- {item['ITEM']} {item['TITLE']} -- STATUS: "
                      f"{item['STATUS'].strip()}, no round dispatched (verify, do not redo) ---")
                continue
            drv = driver_of(item)
            if drv == "verify":
                print(f"\n--- {item['ITEM']} {item['TITLE']} -- DRIVER: verify -- MEASURED, "
                      f"no round dispatched ({len(item['postchecks'])} postchecks, "
                      f"0 agent legs) ---")
                for p in item["postchecks"]:
                    print(f"    $ {p}")
                continue
            if drv in ("manual", "none", "cline"):
                print(f"\n--- {item['ITEM']} {item['TITLE']} -- DRIVER: "
                      f"{drv}, no round dispatched ---")
                print(f"  read plan: {item['READ_BUDGET'] or 'NOT STATED in the manifest'}")
                print(f"  postchecks ({len(item['postchecks'])}):")
                for p in item["postchecks"]:
                    print(f"    $ {p}")
                continue
            handoff = resolve_handoff_dir(item, repo, cache)
            # The dry-run must print the plan that will ACTUALLY run, so it applies the same
            # funding arithmetic the live loop uses. Printing `--max-rounds 3` for an item
            # whose wall clock funds 1 round advertises legs that will never be started.
            _to_d = item_timeout(item, args)
            _fr_d = (args.max_rounds if not run_deadline
                     else H.rounds_fundable(args.wall_seconds, _to_d))
            _rd = max(0, min(args.max_rounds, _fr_d))
            cmd = build_cmd(item, args, repo, handoff,
                            goal_text(item, str(args.manifest)), cache,
                            vision_available(item, repo),
                            deadline=run_deadline, max_rounds=_rd)
            print(f"\n--- {item['ITEM']} {item['TITLE']} (handoff -> {handoff}) ---")
            if run_deadline:
                print(f"  funding: {_rd} verify round(s) of the {args.max_rounds} ceiling "
                      f"({H.legs_for_item(_rd)} agent legs at {_to_d:,}s + "
                      f"{H.GATE_RESERVE_SECONDS}s gate) in a {args.wall_seconds:,}s wall clock"
                      + ("  ** REFUSED: cannot fund 1 planner + 1 coder leg **" if _rd < 1
                         else ""))
            sb = scope_bytes(item, repo)
            print(f"  scope upper bound: {sb:,} chars (~{sb/4/1000:.1f}k tokens; the coder's "
                  f"usable window is ~{usable/1000:.1f}k)"
                  + ("  ** OVER BUDGET **" if sb / 4 > READ_BUDGET_TOKENS else ""))
            print(f"  read plan: {item['READ_BUDGET'] or 'NOT STATED in the manifest'}")
            for c in cmd:
                print("  " + (repr(c) if re.search(r"[\s|;&]", c) else c))
            print(f"  postchecks ({len(item['postchecks'])}):")
            for p in item["postchecks"]:
                print(f"    $ {p}")
        print("\n[dry-run] nothing ran.")
        return 0


    if args.xvfb:
        ensure_xvfb(args.xvfb)
    if args.commit:
        open_phase_commit(repo, str(manifest))

    cache = {}
    log_root = (Path("~/.cache/hetero_phase").expanduser()
                / datetime.now(timezone.utc).strftime("%Y%m%d-%H%M%S"))
    results: list[dict] = []
    for item in items:
        # STATUS: done -- the manifest closes an item that already shipped, so a full phase
        # run verifies it instead of redoing it. A1a is the case that motivated this: the
        # round delivered 5/5 declared files, kept the suite at 461/461, passed every
        # postcheck and was committed at 07cf679 -- while the acceptance layer scored the
        # harness's OWN bookkeeping (`.summaries/0.5/{RESULT,LEDGER}.md`, written into the
        # dir the round had just repointed) as out-of-scope edits and recorded FAIL. The
        # work is in history; re-running the round would burn 88 minutes to redo it.
        # Skipped LOUDLY, with its postchecks printed as the proof to run by hand.
        status = (item.get("STATUS") or "").strip().lower()
        if status.startswith(("done", "shipped", "landed")):
            print(f"\n=== {item['ITEM']} -- {item['TITLE']} ===")
            print(f"[phase] SKIPPED: STATUS: {(item.get('STATUS') or '').strip()} -- shipped "
                  f"before this run. VERIFY it, do not redo it:")
            for p in item["postchecks"]:
                print(f"    $ {p}")
            results.append({"item": item["ITEM"], "title": item["TITLE"], "verdict": "DONE",
                            "tests": "-", "gate": None, "commit": None,
                            "reasons": [f"STATUS: {(item.get('STATUS') or '').strip()} -- "
                                        "shipped before this run; re-verify by running its "
                                        "postchecks, which the driver did not run"],
                            "secs": 0.0, "handoff": item["HANDOFF_DIR"], "log": None,
                            "orchestrator_exit": None, "record_seen": False,
                            "coder_input": None, "coder_output": None, "coder_finish": [],
                            "touched": [], "postchecks": []})
            continue

        # DRIVER: manual -- the item is not a coder round. A8's audit is the case that
        # motivated it: the audit needs the 257k planner window to read the row list, and a
        # coder round that reads 34k tokens of IDEAS.md is the A1 failure mode. So the audit
        # is driven by hand, and only the patch application is a round. Skipped loudly, never
        # silently: an item that quietly disappears is how a phase reports five and ships four.
        # `.split("#")[0]` so a manifest may annotate the key the way it annotates TIMEOUT
        # ("4200  # per-agent leg"); a bare `== "verify"` would read the comment as the value.
        driver = driver_of(item)
        # DRIVER: verify -- the item shipped before this run, and its POSTCHECK blocks are the
        # proof. `STATUS: landed` PRINTS those checks and scores DONE without running one of
        # them (its own reason string says "which the driver did not run"), which is a manifest
        # that lies about its rounds -- the exact class fixed at 1298c88 and the reason a full
        # Part B run from B1 could report four landed items it had never measured. This RUNS
        # them and scores the result. Zero agent legs: no planner, no coder, no gate, no
        # commit -- the work is in history, and re-running the round is what burns 88 minutes
        # to redo it. A RED check means the landed item has REGRESSED: score FAIL, name it.
        if driver == "verify":
            print(f"\n=== {item['ITEM']} -- {item['TITLE']} ===")
            print(f"[phase] DRIVER: verify -- measuring, not dispatching: "
                  f"{len(item['postchecks'])} postchecks, no agent legs.")
            t_verify = time.time()
            posts = run_postchecks(item, repo)
            v_secs = round(time.time() - t_verify, 1)
            red = [p for p in posts if not p["ok"]]
            green = len(posts) - len(red)
            verdict = "DONE" if not red and posts else "FAIL"
            if not posts:
                reasons = ["DRIVER: verify -- the item declares NO postchecks, so there is "
                          "nothing to measure; a verify item with no checks verifies nothing"]
            elif red:
                reasons = [f"DRIVER: verify -- {len(red)}/{len(posts)} postchecks RED: "
                           + " | ".join(p["cmd"][:70] for p in red)]
            else:
                reasons = [f"DRIVER: verify -- {green}/{len(posts)} postchecks green "
                           f"in {v_secs}s; the shipped work still holds"]
            row = {"item": item["ITEM"], "title": item["TITLE"], "verdict": verdict,
                   "tests": "-", "gate": not red, "commit": None,
                   "reasons": reasons, "secs": v_secs, "handoff": item["HANDOFF_DIR"],
                   "log": None, "orchestrator_exit": None, "record_seen": False,
                   "coder_input": None, "coder_output": None, "coder_finish": [],
                   "touched": [], "postchecks": posts}
            results.append(row)
            line = (f"{item['ITEM']} VERIFY: {green}/{len(posts)} postchecks green in "
                    f"{v_secs}s -- "
                    + ("the shipped work holds, no round dispatched"
                       if verdict == "DONE"
                       else "REGRESSION in work already committed; a human must look"))
            ledger_append(repo, line)
            metrics_append(repo, {**row, "ts": now()})
            print(f"[phase] {line}")
            continue
        if driver in ("manual", "none", "cline"):
            print(f"\n=== {item['ITEM']} -- {item['TITLE']} ===")
            print(f"[phase] SKIPPED: DRIVER: {(item.get('DRIVER') or '').strip()} -- not a coder "
                  f"round; it is driven by hand. {item['READ_BUDGET'] or ''}")
            row = {"item": item["ITEM"], "title": item["TITLE"], "verdict": "MANUAL",
                   "tests": "-", "gate": None, "commit": None,
                   "reasons": [f"DRIVER: {(item.get('DRIVER') or '').strip()} -- no round "
                               "dispatched, nothing measured; run its postchecks by hand"],
                   "secs": 0.0, "handoff": item["HANDOFF_DIR"], "log": None,
                   "orchestrator_exit": None, "record_seen": False,
                   "coder_input": None, "coder_output": None, "coder_finish": [],
                   "touched": [], "postchecks": []}
            results.append(row)
            # Recorded in the ledger and the metrics like any other item: a phase record with a
            # hole where A8a sits reads as "A8a shipped", which is the opposite of the truth.
            line = (f"{item['ITEM']} MANUAL: no round dispatched -- driven by hand. Its "
                    f"postchecks are the proof; run them before the item that depends on it.")
            ledger_append(repo, line)
            metrics_append(repo, {**row, "ts": now()})
            print(f"[phase] {line}")
            continue
        print(f"\n=== {item['ITEM']} -- {item['TITLE']} ===")
        _to = item_timeout(item, args)
        # How many verify rounds can this item actually PAY FOR out of the driver's own
        # wall clock? 1 planner leg + R coder legs + a gate reserve must fit. This is the
        # fix for the arithmetic that killed B2b: the manifest authorized 1 planner + 3
        # coder legs (6 h) and the queue gave the item 3 h, so the round was always going
        # to be SIGKILLed mid-write.
        _remaining = (run_deadline - time.time()) if run_deadline else float("inf")
        _fund = (args.max_rounds if not run_deadline
                 else H.rounds_fundable(_remaining, _to))
        _rounds = max(0, min(args.max_rounds, _fund))
        print(f"[phase] per-agent leg timeout: {_to:,}s "
              f"({'the manifest TIMEOUT' if item['TIMEOUT'] else 'default --timeout'}); "
              f"a leg killed mid-round scores no_run_result and its work is discarded")
        if run_deadline:
            print(f"[phase] wall clock left {_remaining:,.0f}s -> funding "
                  f"{H.legs_for_item(_rounds)} agent legs ({_rounds} verify round(s) of a "
                  f"{args.max_rounds}-round ceiling); the driver stops itself, the queue "
                  f"never has to kill it")
        sb = scope_bytes(item, repo)
        _n_ctx, usable = coder_window()
        # Hand the LIVE window to the metrics layer. `read_budget`'s hard line is a fraction
        # of the window, and hetero_lib's CODER_HEADROOM constant (60,705) describes a
        # 65,536-token server this box no longer runs.
        os.environ["HETERO_CODER_ROOM"] = str(int(usable))
        if sb / 4 > READ_BUDGET_TOKENS:
            print(f"[phase] WARNING: declared scope is {sb:,} chars (~{sb/4/1000:.1f}k tokens) "
                  f"against a ~{usable/1000:.1f}k coder window and a {READ_BUDGET_TOKENS/1000:.0f}k "
                  f"read budget -- range-read only. Read plan: "
                  f"{item['READ_BUDGET'] or 'NOT STATED in the manifest'}")
        reason = preflight(repo)
        if reason:
            print(f"[phase] HALT before {item['ITEM']}: {reason}")
            results.append({"item": item["ITEM"], "verdict": "PREFLIGHT", "tests": "-",
                            "gate": None, "commit": None, "reasons": [reason], "secs": 0.0})
            break
        handoff = resolve_handoff_dir(item, repo, cache)
        mpath = metrics_path(repo, handoff)
        before = count_records(mpath)
        bd = M.build_dir_from_cmd(item["CHECK_CMD"] or args.check_cmd)
        stale = sync_build(repo, bd)
        if stale:
            print(f"[phase] HALT before {item['ITEM']}: {stale}")
            results.append({"item": item["ITEM"], "verdict": "PREFLIGHT", "tests": "-",
                            "gate": None, "commit": None, "reasons": [stale], "secs": 0.0})
            break
        if _rounds < 1:
            # The item cannot pay for a planner leg plus one coder leg. Starting it anyway
            # is what poisons the whole queue: the leg gets killed mid-write, the tree is
            # left dirty, and every item behind it dies in the clean-tree preflight.
            why = (f"wall clock left {_remaining:,.0f}s cannot fund 1 planner leg + 1 coder "
                   f"leg at {_to:,}s each (+{H.GATE_RESERVE_SECONDS}s gate reserve) -- "
                   f"refusing to start a leg that would be killed mid-write")
            print(f"[phase] DEADLINE before {item['ITEM']}: {why}")
            results.append({"item": item["ITEM"], "verdict": "DEADLINE", "tests": "-",
                            "gate": None, "commit": None, "reasons": [why], "secs": 0.0})
            break
        t_before = test_count(repo, bd)
        cmd = build_cmd(item, args, repo, handoff,
                        goal_text(item, str(args.manifest)), cache,
                        vision_available(item, repo),
                        deadline=run_deadline, max_rounds=_rounds)
        log_path = log_root / f"{item['ITEM']}.log"
        t0 = time.time()
        rc, kill_why = run_stream(cmd, repo, log_path,
                                  deadline=run_deadline,
                                  stall_seconds=args.stall_minutes * 60,
                                  label=item["ITEM"])
        rec = read_new_record(mpath, before)
        posts = run_postchecks(item, repo)
        reasons = verdict_of(rc, rec, posts, mpath)
        if kill_why:
            # Name the kill. "orchestrator exit 137" alone reads like a crash; the whole
            # point is that the harness chose to stop the leg and knows why.
            reasons.insert(0, kill_why)
        committed = None
        if not reasons and args.commit:
            committed = commit_item(item, repo)
            if not committed["ok"]:
                reasons.append("commit failed: " + committed["why"])
        t_after = test_count(repo, bd)
        acc = (rec or {}).get("acceptance") or {}
        coder = (rec or {}).get("coder") or {}
        row = {"item": item["ITEM"], "title": item["TITLE"],
               "verdict": "DONE" if not reasons else "FAIL",
               "tests": f"{t_before}->{t_after}",
               "gate": (rec or {}).get("gate", {}).get("passed"),
               "commit": (committed or {}).get("hash"), "reasons": reasons,
               "secs": round(time.time() - t0, 1), "handoff": handoff, "log": str(log_path),
               "orchestrator_exit": rc, "record_seen": rec is not None,
               "coder_input": coder.get("input"), "coder_output": coder.get("output"),
               "coder_finish": [l.get("finish") for l in (coder.get("legs") or [])],
               "touched": acc.get("touched"), "postchecks": posts}
        results.append(row)
        line = (f"{item['ITEM']} {row['verdict']}: tests {row['tests']}, gate {row['gate']}, "
                f"commit {row['commit'] or '-'}, {row['secs']}s"
                + (f" -- {'; '.join(reasons)[:180]}" if reasons else ""))
        ledger_append(repo, line)
        metrics_append(repo, {**row, "ts": now()})
        print(f"[phase] {line}")
        if reasons:
            if not args.continue_on_fail:
                print(f"[phase] HALT after {item['ITEM']} -- the tree is left exactly as the "
                      f"round left it, for inspection. Resume with --from {item['ITEM']}")
                break
            dirty = [p for p in porcelain(repo) if p not in IGNORABLE_DIRT]
            if dirty:
                print("[phase] HALT: --continue-on-fail will not start the next item with a "
                      "dirty tree -- commit, revert, or inspect first")
                break

    print("\n" + summary_table(results))
    print(f"[phase] logs:   {log_root}")
    print(f"[phase] ledger: {phase_dir(repo) / PHASE_LEDGER_FILE}")
    line, rc = phase_footer(items, results)
    print(f"[phase] {line}")
    return rc


if __name__ == "__main__":
    sys.exit(main())

