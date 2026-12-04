#!/usr/bin/env python3
"""hetero_overnight.py -- run a queue of Part A items unattended, and wake you to a report.

Why this exists: the driver halts on the first failure, so an overnight run of `--from A3`
stops at A3 and A5 never starts. Halting is right -- a human inspects the tree between
items. Asleep, there is no human, so the queue needs a rule for what to do in the morning's
absence. It has one, and it is the rule this session established four times over:

    **A round whose own postchecks are green has finished its work, even when the
    acceptance layer scores it FAIL.** A1a, A1b and A8b all did that -- every cause traced
    to the harness (the handoff-dir transition paradox, a DONE_WHEN that told the coder to
    overwrite its own TASK.md, a fingerprint that compared a file to the string that wrote
    it). Each shipped complete work. Each was committed by hand in the morning.

So: postchecks green + gate green + tests not lower  ->  commit as NEEDS-REVIEW and
continue. Anything else  ->  STOP, leave the tree exactly as the round left it, and write
the report. The queue never reverts, never pushes, never reboots, and never runs a second
round after a red postcheck -- a red postcheck is the one signal that says "a human must
look at this", and it is the only one worth waking you for.

Suspend is the real threat, not the models: this box is set to `sleep-inactive-ac-type =
'suspend'`, which kills a round mid-generation. Launch under systemd-inhibit (see the
command in the report header) and the queue refuses to start if the inhibitor is absent.

Usage:
    systemd-inhibit --what=idle:sleep --who=hetero-overnight \
        --why="Part A rounds" python3 hetero/lib/hetero_overnight.py --from A5 --yes

`--what=idle:sleep` is the valid specification. `idle:sleep:suspend` is REJECTED by
systemd-inhibit with "Invalid what specification" -- that is how the first version of this
documented command failed, which would have left the queue blocked all night dispatching
nothing. The queue's own gate is what turns that from a silent loss into a visible refusal.
"""
from __future__ import annotations

import argparse
import fcntl
import fnmatch
import json
import shutil
import os
import re
import subprocess
import sys
import time
from datetime import datetime, timezone
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]   # the REPO ROOT, not this module's directory
MANIFEST = REPO / ".summaries" / "0.5" / "PHASE_A.md"
MANIFEST_DEFAULT = MANIFEST   # configure() rebinds MANIFEST; the default must not move
PHASE_METRICS_NAME = "PHASE_METRICS.jsonl"
# The queue's OWN record. The driver writes ROUND_METRICS_FILE ("METRICS.jsonl") into the
# round's handoff dir; these are two different files by design -- one per queue, one per
# round -- and configure() puts both beside the manifest, not in 0.5.
PHASE_METRICS = REPO / ".summaries" / "0.5" / PHASE_METRICS_NAME
REPORT = REPO / ".summaries" / "0.5" / "NIGHT_REPORT.md"
REL_REPORT = ".summaries/0.5/NIGHT_REPORT.md"
PHASE_LEDGER = REPO / ".summaries" / "0.5" / "PHASE_LEDGER.md"
LOCK = Path("/tmp/hetero_overnight.lock")
LOGDIR = Path.home() / ".cache" / "hetero_overnight"

LIBDIR = Path(__file__).resolve().parent          # the MODULE dir (siblings), not REPO
sys.path.insert(0, str(LIBDIR))
# The driver is dispatched by ABSOLUTE path (run_item), and the process signatures below match
# `[^ ]*` before the module name. Both are load-bearing since the 2026-11-26 root cleanup
# deleted the repo-root forwarding stubs: a bare "hetero_phase.py" resolved against cwd is a
# file that no longer exists, and the queue dispatched 22 items in 3 seconds to
# NO-MEASUREMENT / "the driver exited 2 in 0.0s" -- the models never saw a request.
import hetero_lib as H  # noqa: E402  (the shared leg-funding arithmetic)
import hetero_phase as P  # noqa: E402  (the driver owns manifest parsing; do not fork it)
import hetero_replay as R  # noqa: E402  (the landed audit, shared with the operator's CLI --
                          # one implementation, so the launch table and the CLI table agree)
import hetero_sched as Z  # noqa: E402  (the pipelining plan: which windows may overlap)

# The queue's kill is a BACKSTOP, not the policy. The driver is handed a wall clock this
# much shorter than the queue's --item-timeout, so it reaches its own deadline, preserves
# what landed, and reports -- before subprocess.run SIGKILLs it. A SIGKILLed driver leaves
# the tree exactly as the coder left it, and that single dirty tree then self-cancels every
# item behind it in the clean-tree preflight (10 items in 9 seconds, 2026-11-20).
QUEUE_KILL_MARGIN = int(os.environ.get("HETERO_QUEUE_KILL_MARGIN", "900"))


def now() -> str:
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def log(msg: str) -> None:
    print(f"[queue {datetime.now().strftime('%H:%M:%S')}] {msg}", flush=True)


def count_records() -> int:
    if not PHASE_METRICS.exists():
        return 0
    return sum(1 for l in PHASE_METRICS.read_text(encoding="utf-8").splitlines() if l.strip())


def newest_record(after: int) -> dict | None:
    """The record the just-finished item wrote. Read the driver's own numbers."""
    if not PHASE_METRICS.exists():
        return None
    lines = [l for l in PHASE_METRICS.read_text(encoding="utf-8").splitlines() if l.strip()]
    if len(lines) <= after:
        return None
    try:
        return json.loads(lines[-1])
    except json.JSONDecodeError:
        return None


def rounds_running() -> list[str]:
    out = subprocess.run(["ps", "-eo", "cmd"], text=True, capture_output=True).stdout
    hits = []
    for line in out.splitlines():
        if re.search(r"python3? [^ ]*(hetero_phase\.py|hetero_orch\.py)", line):
            hits.append(line.strip()[:120])
    return hits



def rescue_rule(rec: dict) -> tuple[bool, list[str]]:
    """May a FAIL be committed and the queue continue? Returns (allowed, reasons).

    Every condition here is a signal that the WORK landed, measured from the driver's own
    record. `postchecks` is the item's DONE_WHEN executed as commands -- the only layer
    that checks the item's actual goal, and the layer that was right every time the
    acceptance layer was wrong.
    """
    reasons: list[str] = []
    pcs = rec.get("postchecks") or []
    if not pcs:
        return False, ["no postchecks ran -- nothing measures this item's own goal"]
    red = [p for p in pcs if str(p.get("ok")).lower() != "true"]
    if red:
        return False, [f"postcheck RED: {p['cmd'][:70]}" for p in red]
    if rec.get("gate") is not True:
        return False, [f"gate is {rec.get('gate')!r}, not True -- the suite is not green"]
    if not rec.get("record_seen"):
        return False, ["no METRICS record -- the round produced no measurement"]
    m = re.match(r"(\d+)->(\d+)", str(rec.get("tests", "")))
    if m and int(m.group(2)) < int(m.group(1)):
        return False, [f"test count FELL {rec.get('tests')}"]
    if not (rec.get("touched") or []):
        return False, ["NO-OP: the round touched 0 files"]
    return True, reasons


def commit_rescue(item: str, rec: dict) -> str | None:
    """Commit a rescued round so the NEXT item's clean-tree preflight can pass."""
    porcelain = subprocess.run(["git", "-C", str(REPO), "status", "--porcelain"],
                               text=True, capture_output=True).stdout.strip()
    if not porcelain:
        return "clean"
    # The rescue rule says the work landed (postchecks ALL GREEN). Mark the manifest
    # DRIVER: verify so the landed item LEAVES the LIVE set. A live manifest that grew a
    # file rots the read-claims of every other live manifest quoting it, and the healthcheck
    # then blocks the NEXT launch -- the D3b/D3c/D5b and D6a/D6b/D6e/D7a/D7b pattern, three
    # nights running. mark_verify is idempotent; the `git add -A` below folds the marker into
    # this same rescue commit, so the item is a verify row the moment it lands.
    try:
        P.mark_verify(MANIFEST, item)
    except Exception as e:
        print(f"[overnight] mark_verify({item}) failed: {e}")
    subprocess.run(["git", "-C", str(REPO), "add", "-A"], check=True)
    body = (f"item: {item}\n"
            f"verdict: {rec.get('verdict')} (acceptance), postchecks: ALL GREEN\n"
            f"acceptance reasons: {'; '.join(rec.get('reasons') or [])}\n"
            f"gate: {rec.get('gate')}  tests: {rec.get('tests')}  secs: {rec.get('secs')}\n"
            f"touched: {', '.join(rec.get('touched') or [])}\n"
            f"log: {rec.get('log')}\n"
            f"Rescued by hetero_overnight.py: the item's own DONE_WHEN commands all pass, "
            f"so the work landed. Read the acceptance reasons above before trusting the "
            f"score -- in this phase every FAIL with green postchecks traced to the "
            f"harness, not the coder.\n")
    msg = f"rescue(0.5 {item}): round scored FAIL with ALL postchecks green -- NEEDS-REVIEW\n\n{body}"
    subprocess.run(["git", "-C", str(REPO), "commit", "-q", "-F", "-"],
                   input=msg, text=True, check=True)
    sha = subprocess.run(["git", "-C", str(REPO), "rev-parse", "--short", "HEAD"],
                         text=True, capture_output=True).stdout.strip()
    return sha


# ------------------------------------------------------- the driver's OWN named cause

# The verdicts a driver names for an item it NEVER DISPATCHED. Each is a measured fact about
# why no leg ran, and each is the opposite of rescue_rule's "no postchecks ran -- nothing
# measures this item's own goal", which is TRUE of every one of them and explains NONE.
DRIVER_NAMED_VERDICTS = ("PREFLIGHT", "DEADLINE", "TIMEOUT", "NO-SELECTION", "CRASH",
                         "NO-MEASUREMENT")

# The literals below are copied from hetero_phase.py's own print/raise sites, not invented:
#   1401/1412  print(f"[phase] HALT before {item['ITEM']}: {reason}")   preflight, stale build dir
#   1422       print(f"[phase] DEADLINE before {item['ITEM']}: {why}")  rounds_fundable < 1 leg
#   1125       print("[phase] nothing selected")                        select() matched nothing
#   964        raise SystemExit(f"[phase] not in the manifest: ...")    --only names a stranger
#   968        raise SystemExit(f"[phase] --from {frm} is not in the manifest")
# A SystemExit goes to STDERR, so the queue must read stderr too -- stdout alone loses it.
# "HALT after" (1494) is deliberately NOT here: it follows a round that ran, and a parser
# that claims it turns a real FAIL into a halt that never happened.
_HALT_RE = re.compile(r"^\[phase\] HALT before (\S+): (.+)$")
_DEADLINE_RE = re.compile(r"^\[phase\] DEADLINE before (\S+): (.+)$")
_ONLY_RE = re.compile(r"^\[phase\] not in the manifest: (.+)$")
_FROM_RE = re.compile(r"^\[phase\] --from (\S+) is not in the manifest$")


def driver_cause(out: str, err: str) -> tuple[str, list[str]] | None:
    """The driver's own named reason for an item it never dispatched. (verdict, [reasons]).

    B4b, 2026-11-21 23:22Z: the queue killed it twice in 0.8s and the report read "no
    postchecks ran -- nothing measures this item's own goal" for a round that was never
    STARTED. The driver printed why, and nothing carried it: PREFLIGHT/DEADLINE rows are
    appended to the driver's summary table and to stdout, and to NOTHING the queue reads
    (metrics_append fires at 1285 verify / 1306 manual / 1356 pre-audit / 1482 dispatched --
    never on the halt paths at 1402/1413/1424), so newest_record() returned None, rec was
    {}, and run_item kept only lines starting with "[postcheck]" out of the stdout. The
    reason printed at 17:22:31 is in no record on disk, and a triage window inherits a
    mystery where the driver left a sentence.

    NEVER INVENTS: no cause line, no verdict, None. A queue that guesses turns a crash into
    a PREFLIGHT, and the operator fixes a tree that was never the problem.
    """
    for src in (out, err):
        for line in (src or "").splitlines():
            line = line.strip()
            m = _HALT_RE.match(line)
            if m:
                return "PREFLIGHT", [f"the driver HALTED before dispatching {m.group(1)}: "
                                     f"{m.group(2)}"]
            m = _DEADLINE_RE.match(line)
            if m:
                return "DEADLINE", [f"the driver refused to start {m.group(1)}: "
                                    f"{m.group(2)}"]
            if line == "[phase] nothing selected":
                return "NO-SELECTION", ["the driver selected no item -- --only/--from "
                                        "matched nothing in the manifest, so no round ran"]
            m = _ONLY_RE.match(line)
            if m:
                return "NO-SELECTION", [f"--only names an item the manifest does not "
                                        f"contain: {m.group(1)}"]
            m = _FROM_RE.match(line)
            if m:
                return "NO-SELECTION", [f"--from {m.group(1)} is not in the manifest"]
    if "Traceback (most recent call last)" in (err or ""):
        tail = [l.strip() for l in err.splitlines() if l.strip()]
        return "CRASH", ["the driver died with a Python traceback: "
                         + " | ".join(tail[-3:])[:220]]
    return None


def cause_applies(rec: dict) -> bool:
    """May a driver cause be written onto this rec? Only when the rec says NOTHING.

    THE OPPOSITE HALF of the fix. A round that ran appended a record with postchecks, a
    verdict and reasons, and THAT is the authority; renaming its FAIL to PREFLIGHT because
    the driver also printed a HALT-after line would launder a genuine failure into a
    harness halt. The queue's own keys (item, queue_exit, queue_secs, queue_stdout_tail)
    are not measurements, so they do not count.
    """
    return not (rec.get("verdict") or rec.get("reasons") or rec.get("postchecks")
                or rec.get("record_seen"))


def run_item(item: str, xvfb: bool, timeout: int, max_rounds: int = 3,
             stall_minutes: int = 12) -> dict:
    """One item through the driver. The driver commits a round it scores green."""
    # ABSOLUTE path, not a bare name: the repo root holds no harness files, so a bare
    # "hetero_phase.py" resolves against the queue's cwd and Python exits 2 on a missing file.
    cmd = [sys.executable, str(LIBDIR / "hetero_phase.py"),
           "--manifest", str(MANIFEST), "--only", item]
    if xvfb:
        cmd.append("--xvfb")
    cmd += ["--max-rounds", str(max_rounds), "--stall-minutes", str(stall_minutes)]
    # The driver gets its OWN deadline, a margin shorter than the queue's kill, so it stops
    # itself and reports. `subprocess.run(timeout=...)` below is the backstop, not the
    # policy: it SIGKILLs, and a SIGKILLed driver leaves the tree exactly as the coder left
    # it -- which is how the 2026-11-20 night ended and how the cascade of dirty files began.
    cmd += ["--wall-seconds", str(max(0, timeout - QUEUE_KILL_MARGIN))]
    before = count_records()
    log(f"{item}: dispatching (timeout {timeout}s, driver wall clock "
        f"{max(0, timeout - QUEUE_KILL_MARGIN)}s)")
    t0 = time.time()
    try:
        proc = subprocess.run(cmd, cwd=str(REPO), text=True, capture_output=True,
                              timeout=timeout)
        rc, out, err = proc.returncode, proc.stdout, proc.stderr
    except subprocess.TimeoutExpired as exc:
        rc, out = 124, (exc.stdout or "") if isinstance(exc.stdout, str) else ""
        err = (exc.stderr or "") if isinstance(exc.stderr, str) else ""
        log(f"{item}: TIMED OUT after {timeout}s -- the driver did not stop itself in time. "
            f"The SIGKILL left the tree as the round left it; resolving the dirt now.")
    dur = round(time.time() - t0, 1)
    rec = newest_record(before) or {}
    rec.setdefault("item", item)
    rec["queue_exit"] = rc
    rec["queue_secs"] = dur
    rec["queue_stdout_tail"] = [l for l in out.splitlines() if l.startswith("[postcheck]")][:12]
    # THE DRIVER'S FULL STDOUT, ON DISK. `capture_output=True` above means the driver's own
    # prints NEVER reach the queue log: the 2026-12-04 run's queue log held 212 `[phase]`
    # lines and every single one was "unparsed step0" noise, so the item-boundary prints --
    # the funding arithmetic, the prefetch decision, the downtime report -- existed in no log
    # at all, and the run could not say why layer 3 never fired. The tail kept in the record
    # is [postcheck] lines only; that is a receipt, not a record of the round.
    _out_tail = [l for l in out.splitlines()
                 if l.startswith(("[phase] prefetch", "[phase] PROMOTED",
                                  "[phase] per-agent leg timeout", "[phase] wall clock left",
                                  "[phase] server downtime", "[phase] snapshot"))][:16]
    rec["queue_stdout_markers"] = _out_tail
    _lg = rec.get("log")
    if _lg:
        try:
            _dl = Path(str(_lg) + ".driver.txt")
            _dl.write_text(
                f"# driver stdout+stderr for {item} (queue exit {rc}, {dur}s)\n"
                + "".join(f"[out] {l}\n" for l in out.splitlines())
                + "".join(f"[err] {l}\n" for l in err.splitlines()),
                encoding="utf-8")
            rec["driver_log"] = str(_dl)
        except OSError:
            pass                         # a log must never be the reason a round fails
    if rc == 124:
        # A killed round appends NOTHING to METRICS.jsonl (the driver appends only after a
        # round completes), so `newest_record` returns {} and the queue used to report the
        # vacuous "no postchecks ran -- nothing measures this item's own goal" for a round
        # that never ran at all, and then PRESERVED a tree it never touched. Name the
        # verdict, and clean the dirt the kill left behind so the NEXT item can start:
        # a dirty tree makes every later item die in the clean-tree preflight in 0.5s.
        rec["verdict"] = "TIMEOUT"
        rec["reasons"] = [f"queue wall clock {timeout}s exhausted; the driver was killed "
                          f"before it could report, so the round produced no measurement"]
        rec["postchecks"] = rec.get("postchecks") or []
        rec["tests"] = rec.get("tests") or "-"
        rec["gate"] = rec.get("gate")
        rec["commit"] = None
        rec["record_seen"] = bool(newest_record(before))
        rec["touched"] = rec.get("touched") or []
        dest = preserve_and_clean(item, rec)
        rec["preserved"] = str(dest) if dest else None
    if cause_applies(rec):
        # The driver appended NOTHING to PHASE_METRICS.jsonl, so `newest_record` handed back
        # an empty dict and the item's whole story was the queue's own inference. Ask the
        # driver's stdout/stderr first -- it prints a sentence at every halt it takes.
        named = driver_cause(out, err)
        if named:
            rec["verdict"], rec["reasons"] = named
            rec["driver_cause"] = rec["reasons"][0]
            log(f"{item}: the driver named its own cause -- {rec['verdict']}: "
                f"{rec['driver_cause'][:110]}")
        else:
            # No cause line either. Say the measured thing -- the exit code and the absence
            # -- instead of rescue_rule's sentence, which describes the symptom of a halt
            # and names none of its causes. This is the half that keeps driver_cause from
            # being the only door: a queue that can only report what it parsed would
            # report nothing about a driver that died printing nothing.
            rec["verdict"] = "NO-MEASUREMENT"
            rec["driver_cause"] = (f"the driver exited {rc} in {dur}s, appended no record "
                                   f"to PHASE_METRICS.jsonl and printed no cause line")
            rec["reasons"] = [rec["driver_cause"]]
            log(f"{item}: {rec['verdict']} -- {rec['driver_cause'][:110]}")
    return rec

def inhibited() -> bool:
    """True when a sleep inhibitor is held. `sleep-inactive-ac-type = 'suspend'` on this
    box kills a round mid-generation, so the queue refuses to run without one."""
    lst = subprocess.run(["systemd-inhibit", "--list"], text=True,
                         capture_output=True).stdout
    return "hetero-overnight" in lst or "Part A rounds" in lst


def unresolved_rows(rows: list[dict]) -> list[dict]:
    """Rows that are neither DONE nor committed. One rule, shared by both reports.

    The B1a night proved the old rule was a lie: B1a FAILed and was PRESERVED, B1b and both
    retries never ran (0.4-0.6s each), `stopped` was None, and the report printed
    "QUEUE FINISHED -- every queued item reached DONE or was rescued and committed".
    A morning report that says all-done when nothing shipped is the worst failure this
    system can have, because it is the one that is believed.
    """
    return [r for r in rows
            if not (r.get("verdict") == "DONE" or r.get("commit_sha"))]


def _verdict_tail(rows: list[dict], stopped: str | None, resume: str) -> list[str]:
    unresolved = unresolved_rows(rows)
    if stopped:
        return ["## STOPPED", "", f"**{stopped}**", "",
                "The tree is left exactly as the round left it. Nothing was reverted.",
                f"Decide, then resume: `{resume}`"]
    if unresolved:
        return ["## NOT FINISHED", "",
                f"**{len(unresolved)} of {len(rows)} rows are neither DONE nor committed.**",
                "",
                "| item | pass | verdict | commit | why |", "|---|---|---|---|---|"] + [
                    f"| {r.get('item')} | {r.get('pass', 0)} | {r.get('verdict')} "
                    f"| {r.get('commit_sha') or ('PRESERVED' if r.get('preserved') else '-')} "
                    f"| {str(r.get('halt_reason') or r.get('reasons') or '')[:110]} |"
                    for r in unresolved] + ["", f"Resume: `{resume}`"]
    return ["## QUEUE FINISHED", "",
            "Every queued item reached DONE or was rescued and committed.",
            "Verify: `./hetero_selftest.py && ./hetero_healthcheck.py`"]


def write_report(rows: list[dict], stopped: str | None, started: str) -> None:
    lines = [
        "# Overnight queue report",
        "",
        f"Started {started}  ·  finished {now()}",
        "",
        "Generated by `hetero_overnight.py`. Read this before touching the tree: the queue",
        "commits a round whose postchecks are green and stops on anything it cannot verify.",
        "",
        "| pass | item | verdict | postchecks | tests | gate | commit | secs |",
        "|---|---|---|---|---|---|---|---|",
    ]
    for r in rows:
        pcs = r.get("postchecks") or []
        green = sum(1 for p in pcs if str(p.get("ok")).lower() == "true")
        commit = r.get("commit_sha") or ("PRESERVED" if r.get("preserved") else "-")
        lines.append(f"| {r.get('pass', 0)} | {r.get('item')} | {r.get('verdict')} "
                     f"| {green}/{len(pcs)} green "
                     f"| {r.get('tests')} | {r.get('gate')} | {commit} "
                     f"| {r.get('secs')} |")
    lines.append("")
    for r in rows:
        lines.append(f"## pass {r.get('pass', 0)} · {r.get('item')}")
        lines.append("")
        lines.append(f"- verdict **{r.get('verdict')}**, queue exit {r.get('queue_exit')}, "
                     f"{r.get('queue_secs')}s")
        # The driver's sentence, verbatim, ahead of the queue's inference. B4b's two rows
        # read "no postchecks ran -- nothing measures this item's own goal" for a round that
        # was never started; the cause the driver printed is worth more on the page than the
        # rule that fired on the absence of one.
        if r.get("driver_cause"):
            lines.append(f"- **the driver's own line** ({r.get('verdict')}): "
                         f"`{r['driver_cause']}`")
        _rs = [x for x in (r.get("reasons") or []) if x and x != r.get("driver_cause")]
        if _rs:
            lines.append(f"- acceptance said: **{'; '.join(_rs)}**")
        if r.get("halt_reason"):
            lines.append(f"- the queue's own rule said: **{r['halt_reason']}**")
        if r.get("preserved"):
            lines.append(f"- **work preserved, not discarded**: `{r['preserved']}` — "
                         f"read its `MANIFEST.txt`, which carries the restore commands")
        for p in (r.get("postchecks") or []):
            mark = "ok " if str(p.get("ok")).lower() == "true" else "RED"
            lines.append(f"- postcheck `{mark}` :: `{p['cmd'][:96]}`")
            if mark == "RED" and p.get("tail"):
                lines.append(f"  - `{str(p['tail'])[:180]}`")
        if r.get("touched"):
            lines.append(f"- touched: {', '.join((r['touched'] or [])[:12])}")
        if r.get("log"):
            lines.append(f"- full log: `{r['log']}`")
        lines.append("")
    lines += _verdict_tail(rows, stopped,
                           "python3 hetero/lib/hetero_phase.py --from <item> --xvfb")
    REPORT.write_text("\n".join(lines) + "\n", encoding="utf-8")
    log(f"report written: {REPORT}")

HARNESS_ALLOW = ("hetero_*.py", ".summaries/0.5/PHASE_A.md", ".summaries/0.5/PHASE_LEDGER.md",
                 ".summaries/0.5/PHASE_METRICS.jsonl", ".summaries/0.5/NIGHT_REPORT.md")


def decide_action(rec: dict, cascade: bool) -> tuple[str, str]:
    """The queue's whole policy, as a pure function: (action, reason).

      ship     the driver scored it green; the driver already committed
      commit   FAIL, but the rescue rule says the work landed -> NEEDS-REVIEW commit
      preserve FAIL, work not verified, cascade on -> park it, clean the tree, continue
      stop     FAIL, work not verified, cascade off -> leave the tree for a human
    """
    verdict = rec.get("verdict")
    if verdict in ("DONE", "MANUAL"):
        return "ship", ""
    # The driver named the cause itself: PREFLIGHT (a dirty tree at the item's start),
    # DEADLINE (the wall clock cannot fund a leg), TIMEOUT (the queue's kill fired),
    # NO-SELECTION (--only/--from matched nothing), CRASH (a Python traceback),
    # NO-MEASUREMENT (it exited, recorded nothing and printed no cause line).
    # rescue_rule's "no postchecks ran -- nothing measures this item's own goal" is TRUE of
    # all of them and explains NONE of them; it is what made the 2026-11-20 report read as
    # though 10 items had been dispatched and failed, when in fact 10 items were never
    # started, and the 2026-11-21 report read the same way twice about B4b. The driver's own
    # reason wins.
    own = [r for r in (rec.get("reasons") or []) if r]
    if verdict in DRIVER_NAMED_VERDICTS and own:
        reason = "; ".join(own)
        return ("preserve", reason) if cascade else ("stop", reason)
    ok, why = rescue_rule(rec)
    if ok:
        return "commit", ""
    reason = "; ".join(why)
    return ("preserve", reason) if cascade else ("stop", reason)


WRITE_TOOLS = {"apply_patch", "write_to_file", "replace_in_file", "editor", "write_file",
               "attempt_completion"}


def _ps(fields: str, pattern: str, skip: str = "") -> list[str]:
    """`skip` excludes the caller's own command line: `--status` grepping ps for
    `hetero_overnight.py` matches ITSELF, so a finished queue reported `ALIVE pid <self>
    elapsed 0:00:00 :: --status` -- a liveness check that measures itself is worth nothing.
    """
    out = subprocess.run(["ps", "-eo", fields], text=True, capture_output=True).stdout
    hits = []
    for line in out.splitlines():
        if not re.search(pattern, line) or "grep" in line:
            continue
        if skip and skip in line:
            continue
        if line.split()[0] == str(os.getpid()):
            continue
        hits.append(line)
    return hits


def queue_process() -> str:
    hits = _ps("pid,etimes,cmd", r"python3? [^ ]*hetero_overnight\.py", skip="--status")
    if not hits:
        return "NOT RUNNING (finished, or it never started)"
    pid, et, rest = hits[0].split(None, 2)
    h, m, s = int(int(et) // 3600), int(int(et) % 3600 // 60), int(et) % 60
    flags = " ".join(w for w in rest.split() if w.startswith("--"))
    return f"ALIVE pid {pid} elapsed {h}:{m:02d}:{s:02d} :: {flags[:110]}"


def current_round() -> str:
    hits = _ps("etimes,cmd", r"python3? [^ ]*hetero_phase\.py")
    if not hits:
        return "no round in flight"
    et, cmd = hits[0].split(None, 1)
    h, m, s = int(int(et) // 3600), int(int(et) % 3600 // 60), int(et) % 60
    item = re.search(r"--only\s+(\S+)", cmd)
    return f"{item.group(1) if item else '?'} running {h}:{m:02d}:{s:02d}"


def coder_activity() -> str:
    """Tool calls and WRITES from the newest coder session. Writes are the only true
    progress signal: the A1 round made 22 calls, opened 28 files, and wrote zero."""
    try:
        import hetero_trace as T
        dirs = T.newest_sessions(T.ROLE_DIRS["coder"], 1)
        if not dirs:
            return "no coder session"
        d = dirs[0]
        evs = T.events(d / f"{d.name}.messages.json")
        tools = [e["text"].split()[0] for e in evs if e["kind"] == "tool_use"]
        writes = [t for t in tools if t in WRITE_TOOLS]
        age = int(time.time() - d.stat().st_mtime)
        last = tools[-1] if tools else "-"
        return (f"{len(tools)} tool calls, {len(writes)} WRITES, last={last}, "
                f"session idle {age}s")
    except Exception as exc:  # noqa: BLE001
        return f"unavailable ({type(exc).__name__})"


def configure(manifest: Path) -> None:
    """Point the queue at a manifest, and at that manifest's own report and ledger.

    Part B is deliberately split across PHASE_B1..B6 so no single document gets long
    enough to starve a coder round, which means the queue has to drive one manifest at a
    time. Hard-wiring PHASE_A.md would make the documented Part B command die on an
    unrecognized flag, and sharing one report would let a Part B run overwrite Part A's.
    """
    global MANIFEST, REPORT, REL_REPORT, PHASE_LEDGER, PHASE_METRICS, HARNESS_ALLOW
    MANIFEST = manifest
    stem = manifest.stem.replace("PHASE_", "")          # PHASE_A.md -> A, PHASE_B1.md -> B1
    report = "NIGHT_REPORT.md" if stem == "A" else f"NIGHT_REPORT_{stem}.md"
    ledger = "PHASE_LEDGER.md" if stem == "A" else f"PHASE_LEDGER_{stem}.md"
    # DERIVED from the manifest, not hard-coded to 0.5. hetero_phase.resolve_handoff_dir now
    # defaults a round's TASK/RESULT/metrics to the manifest's own directory, so the queue's
    # report and ledger must follow the same rule or 0.6's records land in 0.5 -- one record
    # growing across two phases, which is the defect the 2026-11-22 compaction just fixed.
    sdir = H_path(manifest.parent)                      # ".summaries/0.6"
    REPORT = Path(sdir).resolve() / report
    REL_REPORT = sdir + "/" + report
    PHASE_LEDGER = Path(sdir).resolve() / ledger
    PHASE_METRICS = Path(sdir).resolve() / PHASE_METRICS_NAME
    # The preserve step refuses to commit files the queue did not author. The active
    # manifest must be allowed, or a round that strikes its own section cannot be rescued.
    HARNESS_ALLOW = ("hetero_*.py", REL_MANIFEST(manifest), REL_REPORT,
                     sdir + "/PHASE_LEDGER.md",
                     sdir + "/" + ledger,
                     sdir + "/" + PHASE_METRICS_NAME)


def H_path(p) -> str:
    """`p` as a repo-relative posix string (absolute in, repo-relative out when it fits)."""
    p = Path(p)
    if not p.is_absolute():
        return p.as_posix()
    try:
        return p.resolve().relative_to(REPO).as_posix()
    except ValueError:
        return p.as_posix()


def REL_MANIFEST(manifest: Path) -> str:
    try:
        return manifest.resolve().relative_to(REPO).as_posix()
    except ValueError:
        return manifest.as_posix()


def status() -> int:
    """Where the queue got to. The report is written at the END, so mid-run this is the
    only single-command answer -- which is why the report is now also written per item."""
    print(f"[status] queue  : {queue_process()}")
    print(f"[status] round  : {current_round()}")
    print(f"[status] coder  : {coder_activity()}")
    if PHASE_METRICS.exists():
        recs = [json.loads(l) for l in PHASE_METRICS.read_text(encoding="utf-8").splitlines()
                if l.strip()]
        print(f"[status] items  : {len(recs)} measured round(s) total; last 4:")
        for r in recs[-4:]:
            pcs = r.get("postchecks") or []
            green = sum(1 for p in pcs if str(p.get("ok")).lower() == "true")
            print(f"           {r.get('ts')} {r.get('item'):4s} {r.get('verdict'):6s} "
                  f"gate={r.get('gate')} tests={r.get('tests')} "
                  f"postchecks {green}/{len(pcs)} commit={r.get('commit')}")
    if PHASE_LEDGER.exists():
        tail = PHASE_LEDGER.read_text(encoding="utf-8").splitlines()[-3:]
        print("[status] ledger :")
        for l in tail:
            print(f"           {l[:110]}")
    newest = sorted(LOGDIR.glob("*/"), key=lambda p: p.name)[-1:] if LOGDIR.exists() else []
    if newest:
        logs = [p for p in newest[0].glob("*.log")]
        for p in logs:
            print(f"[status] log    : {p} ({p.stat().st_size} bytes, "
                  f"idle {int(time.time() - p.stat().st_mtime)}s)")
    print(f"[status] report : {REPORT} "
          f"({'exists' if REPORT.exists() else 'written when the queue finishes'})")
    print(f"[status] live   : tail -f /tmp/overnight.out")
    return 0


def harness_paths(porcelain_lines: list[str]) -> list[str]:
    """The allowlisted subset of a dirty tree. Pure, so it can be tested without committing.

    A halted round's src/, tests/ and doc edits are evidence; sweeping them into a
    housekeeping commit would destroy the thing the morning review needs to read.
    """
    out = []
    for line in porcelain_lines:
        p = line[3:].strip()
        if p and any(fnmatch.fnmatch(p, pat) for pat in HARNESS_ALLOW):
            out.append(p)
    return out


# OUTSIDE the repo, deliberately. It used to be .summaries/0.5/halted/, inside the tree,
# and that broke cascade twice over: (1) the archive is untracked, so the NEXT item's
# clean-tree preflight saw dirt and halted in 0.4s -- one preserve poisoned every later
# dispatch in the night; (2) each preserve swept the PREVIOUS archive out as "untracked
# work", nesting 20 path components deep (halted/B1b/untracked/.summaries/0.5/halted/B1a/
# untracked/.../src/ActionEV.cpp). A preserve dir inside the tree being preserved is a
# recursion by construction.
PRESERVE_DIR = Path.home() / ".cache" / "hetero_phase" / "halted"


def _strip(line: str) -> str:
    return line[3:].strip()


def _keep_paths(porcelain_lines: list[str]) -> set[str]:
    """Paths cascade mode must NOT remove: the harness, the handoff medium, the phase's own
    files, ctest's scratch log. A blanket `git clean -fd` would delete the untracked
    hetero_overnight.py that is running, TASK.md, and the ledger -- and kill the queue."""
    keep = set(harness_paths(porcelain_lines))
    keep |= set(P.HANDOFF_ARTIFACTS) | set(P.IGNORABLE_DIRT) | set(P.PHASE_OWN)
    keep.add(REL_REPORT)
    # `is_phase_bookkeeping` is the pattern half: `P.HANDOFF_ARTIFACTS` is a 0.5 literal set,
    # so a blanket membership test would let cascade `git clean` away 0.6's TASK.md, ledger and
    # reports -- deleting the queue's own record of the round it is preserving.
    return {p for p in (_strip(l) for l in porcelain_lines)
            if p in keep or P.is_phase_bookkeeping(p)}


def preserve_and_clean(item: str, rec: dict,
                       porcelain_lines: list[str] | None = None) -> Path | None:
    """Cascade: park a halted round's work on disk, verify it is restorable, clean the tree.

    The driver's clean-tree preflight makes "continue to the next item" impossible while the
    tree is dirty -- so the queue must resolve the dirt, and the two options are commit
    (only when postchecks are green) and preserve. Preserving is not discarding: the patch
    is verified with `git apply --check` BEFORE the tree is touched, and untracked files are
    copied out, not deleted. Nothing is destroyed to make room.
    """
    # -uall: plain --porcelain COLLAPSES an untracked directory to one line (`?? .summaries/`),
    # and a keep-filter over collapsed paths cannot protect a file inside one -- cascade would
    # delete a new directory that holds TASK.md. Every file must be named.
    porcelain = (porcelain_lines if porcelain_lines is not None
                 else subprocess.run(["git", "-C", str(REPO), "status", "--porcelain", "-uall"],
                                     text=True, capture_output=True).stdout.splitlines())
    keep = _keep_paths(porcelain)
    tracked = [p for l in porcelain if l[:2] != "??" and (p := _strip(l)) not in keep]
    untracked = [p for l in porcelain if l[:2] == "??" and (p := _strip(l)) not in keep]
    if not tracked and not untracked:
        # Nothing real to preserve: the round's dirt is all harness/handoff bookkeeping
        # (TASK.md, RESULT.md, LEDGER.md, METRICS.jsonl, the phase's own files), which the
        # next item's clean-tree preflight tolerates -- it is ignorable. A NO-OP round (the
        # coder touched only RESULT.md and wrote no source) must NOT poison the cascade.
        # Returning None here made run_passes read "nothing to preserve" as a fatal
        # "cascade could not preserve-and-clean" STOP, which is exactly backwards: it
        # stopped the first Part B night (2026-11-20) on a no-op B1a. Record the empty
        # preserve and return it, so the item is retried with fresh context and the
        # remaining items run.
        stamp = datetime.now(timezone.utc).strftime("%Y%m%d-%H%M%S")
        dest = PRESERVE_DIR / f"{item}-{stamp}"
        (dest / "untracked").mkdir(parents=True, exist_ok=True)
        (dest / "MANIFEST.txt").write_text(
            f"item: {item}\nverdict: {rec.get('verdict')}\n"
            f"acceptance reasons: {'; '.join(rec.get('reasons') or [])}\n"
            f"postchecks: {[(str(p.get('ok')), p.get('cmd', '')[:60]) for p in rec.get('postchecks') or []]}\n"
            f"gate: {rec.get('gate')}  tests: {rec.get('tests')}  secs: {rec.get('secs')}\n"
            f"log: {rec.get('log')}\npreserved: {stamp}\n\n"
            f"NO SOURCE WORK: the round touched only harness/handoff bookkeeping "
            f"(no src/, tests/, docs). Nothing to restore. The tree is clean of real "
            f"work; the item is re-dispatched with fresh context.\n", encoding="utf-8")
        log(f"{item}: no source work to preserve (touched only bookkeeping) -- "
            f"tree is clean of real work, queue continues")
        return dest

    stamp = datetime.now(timezone.utc).strftime("%Y%m%d-%H%M%S")
    dest = PRESERVE_DIR / f"{item}-{stamp}"
    (dest / "untracked").mkdir(parents=True, exist_ok=True)

    patch = dest / "work.patch"
    if tracked:
        d = subprocess.run(["git", "-C", str(REPO), "diff", "--", *tracked],
                           text=True, capture_output=True)
        patch.write_text(d.stdout, encoding="utf-8")
        # Verify with a REVERSE apply against the dirty tree. Forward `--check` can never
        # pass: the tree already contains the work, so the patch always conflicts with it --
        # the first version of this refused to clean every round for that reason. Reverse
        # applying proves the patch describes exactly what is in the tree, which is the
        # property that matters: after the revert, a forward apply restores it.
        chk = subprocess.run(["git", "-C", str(REPO), "apply", "--check", "-R", str(patch)],
                             text=True, capture_output=True)
        if chk.returncode != 0:
            log(f"{item}: REFUSING to clean -- the preserved patch does not describe the "
                f"tree: {chk.stderr[:120]}")
            return None
    for rel in untracked:
        src = REPO / rel
        if src.is_file():
            tgt = dest / "untracked" / rel
            tgt.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(src, tgt)

    (dest / "MANIFEST.txt").write_text(
        f"item: {item}\nverdict: {rec.get('verdict')}\n"
        f"acceptance reasons: {'; '.join(rec.get('reasons') or [])}\n"
        f"postchecks: {[(str(p.get('ok')), p.get('cmd', '')[:60]) for p in rec.get('postchecks') or []]}\n"
        f"gate: {rec.get('gate')}  tests: {rec.get('tests')}  secs: {rec.get('secs')}\n"
        f"log: {rec.get('log')}\n"
        f"preserved: {stamp}\n\n"
        f"tracked (in work.patch): {', '.join(tracked)}\n"
        f"untracked (copied): {', '.join(untracked)}\n\n"
        f"RESTORE:\n  cd {REPO} && git apply {dest}/work.patch\n"
        + "".join(f"  cp -a {dest}/untracked/{p} {p}\n" for p in untracked)
        + f"  rm -rf {dest}\n", encoding="utf-8")

    if tracked:
        # `git checkout -- <path>` FAILS on an unmerged path ("path X is unmerged"), which
        # killed the whole C queue on 2026-12-01: the PARTIAL seeding applies halted work with
        # `git apply -3`, and a 3-way conflict leaves the path unmerged in the index. The
        # reverse-apply check above already proved the patch describes the tree, so the work is
        # safe in work.patch; force-checkout HEAD's copy to clear the unmerged stages (1/2/3 ->
        # 0) AND the working file in one step. -f is required: without it a dirty/unmerged path
        # is refused. This is the clean, not the preserve -- the preserve already succeeded.
        subprocess.run(["git", "-C", str(REPO), "checkout", "-f", "HEAD", "--", *tracked],
                       check=True)
    for rel in untracked:
        f = REPO / rel
        if f.is_file():
            f.unlink()
    log(f"{item}: work preserved at {dest} -- tree cleaned, queue continues")
    return dest


def prequeue_commit() -> str | None:
    """Commit pending HARNESS changes once no round is in flight.

    The queue is launched while a round is running, so it cannot commit at startup: moving
    HEAD mid-round makes `head_unchanged` accuse that round's coder of a commit they did
    not make. After the wait, no round is in flight, and a dirty harness tree would just
    trip the driver's clean-tree preflight on the first item.

    Allowlisted to harness paths: a halted round's leftovers (src/, tests/, docs) are
    evidence and must NOT be swept into a housekeeping commit.
    """
    porcelain = subprocess.run(["git", "-C", str(REPO), "status", "--porcelain", "-uall"],
                               text=True, capture_output=True).stdout.splitlines()
    paths = harness_paths(porcelain)
    if not paths:
        return None
    subprocess.run(["git", "-C", str(REPO), "add", "--", *paths], check=True)
    msg = ("chore(harness): pre-queue commit of harness files\n\n"
           f"staged by hetero_overnight.py after the in-flight round finished, so the first "
           f"item's clean-tree preflight can pass.\npaths: {', '.join(paths)}\n"
           "Allowlisted to hetero_*.py and the phase's own files -- a halted round's source "
           "and doc edits are evidence and are never swept here.\n")
    subprocess.run(["git", "-C", str(REPO), "commit", "-q", "-F", "-"],
                   input=msg, text=True, check=True)
    sha = subprocess.run(["git", "-C", str(REPO), "rev-parse", "--short", "HEAD"],
                         text=True, capture_output=True).stdout.strip()
    log(f"pre-queue commit {sha}: {', '.join(paths)}")
    return sha


def run_passes(args, picked, t0, started):
    """One manifest, all its passes. The dispatch/rescue/preserve policy is the Part A
    policy MOVED VERBATIM -- retyping it is how a queue silently loses a rule.
    """
    rows: list[dict] = []
    stopped: str | None = None
    pending = list(picked)
    passes = 1 + (args.retry_passes if args.cascade else 0)
    for p in range(passes):
        if not pending:
            break
        if p:
            log(f"retry pass {p} (fresh context): {' -> '.join(pending)}")
        retryable: list[str] = []
        for item in pending:
            if time.time() - t0 > args.total_budget:
                stopped = (f"total budget {args.total_budget}s exhausted; "
                           f"{', '.join(pending)} never dispatched")
                rows.append({"item": item, "verdict": "NOT RUN", "postchecks": [],
                             "tests": "-", "gate": None, "commit_sha": None,
                             "secs": None, "queue_exit": None, "queue_secs": None})
                break
            rec = run_item(item, args.xvfb, args.item_timeout,
                           max_rounds=args.max_rounds, stall_minutes=args.stall_minutes)
            rec["pass"] = p
            rows.append(rec)
            action, reason = decide_action(rec, args.cascade)
            rec["action"] = action
            if action == "ship":
                rec["commit_sha"] = rec.get("commit")
                log(f"{item}: {rec.get('verdict')}")
                continue
            if action == "commit":
                sha = commit_rescue(item, rec)
                rec["commit_sha"] = sha
                log(f"{item}: FAIL -> postchecks ALL GREEN, committed {sha} as NEEDS-REVIEW")
                continue
            rec["commit_sha"] = None
            rec["halt_reason"] = reason
            if action == "stop":
                stopped = (f"{item} scored {rec.get('verdict')} and the rescue rule "
                           f"refused: {reason}")
                log(f"{item}: STOP -- {stopped}")
                break
            dest = preserve_and_clean(item, rec)
            if dest is None:
                stopped = (f"{item}: cascade could not preserve-and-clean the tree, so no "
                           f"later item can run -- the tree is left as the round left it")
                log(f"{item}: STOP -- {stopped}")
                break
            rec["preserved"] = str(dest)
            retryable.append(item)
        # Write the report after every pass, not only at the end: a queue that runs for
        # hours is unreadable mid-flight if the only report appears when it finishes.
        write_report(rows, stopped, started)
        if stopped:
            break
        pending = retryable

    return rows, stopped


def funding_warnings(manifests: list[Path], args) -> list[str]:
    """Refuse to launch a queue whose wall clock cannot fund the legs its manifests ask for.

    The 2026-11-20 night ran B2b for 2 h 15 m and lost the whole round to a SIGKILL,
    because the manifest authorized 1 planner + 3 coder legs at `TIMEOUT: 5400` (6 h)
    inside `--item-timeout 10800` (3 h). The driver now refuses to start a leg it cannot
    pay for -- so that exact launch would now dispatch NOTHING and the night would be
    silently empty. Catch it HERE, at launch, where the operator can change a number,
    rather than at 04:00 where the only witness is a morning report.
    """
    out: list[str] = []
    for m in manifests:
        try:
            items = P.parse_manifest(m)
        except SystemExit as exc:
            out.append(f"{m.name}: manifest will not parse: {exc}")
            continue
        for it in items:
            st = (it.get("STATUS") or "").strip().lower()
            if st.startswith(("done", "shipped", "landed")):
                continue
            if (it.get("DRIVER") or "").strip().lower() in ("manual", "none", "cline"):
                continue
            raw = (it.get("TIMEOUT") or "").strip().split()
            leg = int(raw[0].replace(",", "")) if raw else 1800   # the driver's default
            need = H.legs_for_item(1) * leg + H.GATE_RESERVE_SECONDS
            wall = args.item_timeout - QUEUE_KILL_MARGIN
            rounds = min(args.max_rounds, H.rounds_fundable(wall, leg))
            if rounds < 1:
                out.append(
                    f"{m.name} {it['ITEM']}: WILL NOT RUN -- TIMEOUT {leg:,}s needs "
                    f"{need:,}s (1 planner leg + 1 coder leg + {H.GATE_RESERVE_SECONDS}s "
                    f"gate reserve) but --item-timeout {args.item_timeout:,}s leaves "
                    f"{wall:,}s, which funds 0 rounds. Raise --item-timeout to at least "
                    f"{need + QUEUE_KILL_MARGIN:,}s, or lower TIMEOUT in the manifest.")
            elif rounds < args.max_rounds:
                out.append(
                    f"{m.name} {it['ITEM']}: self-limits to {rounds} verify round(s) of the "
                    f"{args.max_rounds} ceiling (TIMEOUT {leg:,}s in a {wall:,}s wall clock). "
                    f"The driver stops itself; the queue never has to kill it.")
            # ZERO-SLACK. The two branches above cover "cannot fund a round" and "funds fewer
            # rounds than the ceiling". Neither names the third case, which is the one B4b
            # lived in: the wall funds EXACTLY the legs and NOTHING for the gate. B4b at the
            # default --item-timeout 12,600 gives a 11,700s wall, and 1 round at TIMEOUT 5,400
            # costs 5,400 + 5,400 + 900 = 11,700 -- slack 0s. The driver accepts the round,
            # the two legs consume the whole clock, and the build+test gate (a full -j8 build
            # of 608 tests is ~10 min) then runs past the wall into the queue's SIGKILL: the
            # round is killed mid-gate, appends nothing to METRICS.jsonl, and the item is
            # scored NO-MEASUREMENT for a reason that is arithmetic, not the model. That is
            # the B2b failure mode wearing a second face -- B2b could not fund a round at all;
            # B4b can fund a round it cannot FINISH. LOUD, with the number to raise it to.
            slack = wall - (H.legs_for_item(rounds) * leg + H.GATE_RESERVE_SECONDS)
            if rounds >= 1 and slack < H.GATE_RESERVE_SECONDS:
                need = H.legs_for_item(rounds) * leg + 2 * H.GATE_RESERVE_SECONDS
                out.append(
                    f"{m.name} {it['ITEM']}: WILL RUN WITH NO GATE SLACK -- TIMEOUT {leg:,}s "
                    f"costs {H.legs_for_item(rounds) * leg + H.GATE_RESERVE_SECONDS:,}s of the "
                    f"{wall:,}s wall, leaving {slack:,}s for a build+test gate that needs "
                    f"~{H.GATE_RESERVE_SECONDS:,}s. The legs can consume the whole clock and "
                    f"the queue kills the round mid-gate (scored NO-MEASUREMENT). Raise "
                    f"--item-timeout to at least {need + QUEUE_KILL_MARGIN:,}s.")
    return out


def pick(manifest, args):
    """The items to run from one manifest, honouring --only / --from."""
    items = P.parse_manifest(manifest)
    ids = [i["ITEM"] for i in items]
    if args.only:
        picked = [i for i in args.only if i in ids]
        if len(picked) != len(args.only):
            return items, [], f"{manifest.name}: not in the manifest: {sorted(set(args.only) - set(ids))}"
    elif args.from_item:
        if args.from_item not in ids:
            return items, [], f"{manifest.name}: {args.from_item!r} not in the manifest: {ids}"
        picked = ids[ids.index(args.from_item):]
    else:
        picked = ids
    return items, picked, None


def write_master(rows, stopped, started, manifests):
    """The morning view across EVERY manifest. Each manifest writes its own report
    (configure() points REPORT at it); a six-manifest night needs one place that says
    how far the WHOLE queue got. Written after every manifest, so it is live."""
    master = REPO / ".summaries" / "0.5" / "NIGHT_MASTER_REPORT.md"
    lines = ["# Overnight queue -- all manifests", "",
             f"Started {started}   manifests: "
             + ", ".join(m.name for m in manifests), ""]
    by = {}
    for r in rows:
        by.setdefault(r.get("pass", 0), []).append(r)
    lines += ["| pass | item | verdict | postchecks | tests | gate | commit | secs |",
              "|---|---|---|---|---|---|---|---|"]
    for pn in sorted(by):
        for r in by[pn]:
            pc = r.get("postchecks") or []
            lines.append(f"| {pn} | {r.get('item')} | {r.get('verdict')} "
                         f"| {len([c for c in pc if c.get('ok')])}/{len(pc)} "
                         f"| {r.get('tests')} | {r.get('gate')} "
                         f"| {r.get('commit_sha')} | {r.get('secs')} |")
    lines.append("")
    for m in manifests:
        stem = m.stem.replace("PHASE_", "")
        rep = "NIGHT_REPORT.md" if stem == "A" else f"NIGHT_REPORT_{stem}.md"
        lines.append(f"- `{m.name}` -> `.summaries/0.5/{rep}`")
    lines += [""] + _verdict_tail(
        rows, stopped,
        "python3 hetero/lib/hetero_overnight.py --manifest <the manifests that did not finish> "
        "--cascade --retry-passes 1 --yes")
    master.write_text("\n".join(lines) + "\n", encoding="utf-8")
    log(f"master report written: {master}")


def main() -> int:
    ap = argparse.ArgumentParser(description="Unattended phase queue with a morning report.")
    ap.add_argument("--manifest", dest="manifests", action="append",
                    help="the phase manifest to drive (repeatable, run in the order given; "
                         "default: PHASE_A.md). Each manifest gets its own "
                         "NIGHT_REPORT_<stem>.md, so a Part B run cannot overwrite A's.")
    ap.add_argument("--part-b", action="store_true",
                    help="shorthand for --manifest .summaries/0.5/PHASE_B{1..6}.md in the "
                         "slate order")
    ap.add_argument("--from", dest="from_item", help="start at this item")
    ap.add_argument("--only", dest="only", action="append",
                    help="run exactly this item (repeatable)")
    ap.add_argument("--xvfb", action="store_true", help="pass --xvfb to the driver")
    ap.add_argument("--item-timeout", type=int, default=12600,
                    help="wall clock per item (default 12600s = 3.5h). It MUST fund at least "
                         "1 planner leg + 1 coder leg + a gate reserve out of the manifest's "
                         "TIMEOUT, or the driver refuses the item. 12600 funds a TIMEOUT 5400 "
                         "item (5400+5400+900 = 11700) with 900s of kill margin. The old "
                         "default 10800 could not fund a 5400s item at all -- that is the "
                         "arithmetic that killed B2b on 2026-11-20. funding_warnings checks "
                         "every item at launch and prints the number to raise it to.")
    ap.add_argument("--max-rounds", type=int, default=3,
                    help="verify/fix round CEILING passed to the driver (default 3). The "
                         "driver self-limits below it when the wall clock cannot pay.")
    ap.add_argument("--stall-minutes", type=int, default=12,
                    help="the driver kills a leg whose coder transcript stops advancing for "
                         "this long (0 disables). 2026-11-20: clite livelocked 73 min at "
                         "57%% CPU with the coder server idle, and nothing noticed.")
    ap.add_argument("--total-budget", type=int, default=25200,
                    help="stop dispatching past this many seconds (default 7h)")
    ap.add_argument("--wait-for-current", type=int, default=14400,
                    help="seconds to wait for a round already in flight (default 4h)")
    ap.add_argument("--no-audit", action="store_true",
                    help="skip the launch-time landed audit (it measures every item's own "
                         "postchecks before dispatching anything, ~2-3 min on the Part B "
                         "slate). The audit is what stops a night from paying ~1h per item to "
                         "redo work the tree already contains -- 6.0h of it on 2026-11-20.")
    ap.add_argument("--allow-suspend", action="store_true",
                    help="run without a sleep inhibitor (not recommended)")
    ap.add_argument("--yes", action="store_true", help="confirm an unattended run")
    ap.add_argument("--cascade", action="store_true",
                    help="a halt does not stop the queue: preserve the round's work, clean "
                         "the tree, run the remaining items")
    ap.add_argument("--retry-passes", type=int, default=0,
                    help="with --cascade, re-dispatch halted items this many times after "
                         "the first pass, each with a fresh planner and coder context")
    ap.add_argument("--status", action="store_true",
                    help="print where a running queue got to and exit (no dispatch)")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--qa-vision", action="store_true",
                    help="after all items land, run the sprint-end vision-QA soft gate "
                         "(the 8080 vision model looks at the running app; blocks only on CRITICAL)")
    ap.add_argument("--sprint", default="0.7",
                    help="which sprint's screen list the vision-QA pass checks (default 0.7)")
    args = ap.parse_args()
    manifests = [Path(m) for m in (args.manifests or [str(MANIFEST_DEFAULT)])]
    if args.part_b:
        manifests = [REPO / ".summaries" / "0.5" / f"PHASE_B{n}.md" for n in range(1, 7)]
    for m in manifests:
        if not m.exists():
            print(f"[queue] manifest not found: {m}")
            return 1
    if len(manifests) > 1 and (args.only or args.from_item):
        print("[queue] --only/--from name an ITEM, which is ambiguous across several\n"
              "  manifests. Pass one manifest with them, or several manifests without.")
        return 1

    configure(manifests[0])

    if args.status:
        return status()

    # Launch-time leg funding. The 2026-11-20 night lost B2b to exactly this: the manifest
    # asked for 6 h of agent legs and the wall clock gave 3 h. The driver now refuses a leg
    # it cannot pay for, so an under-funded launch dispatches NOTHING -- say so HERE, where
    # the operator can change a number, not in a 04:00 morning report nobody reads live.
    warns = funding_warnings(manifests, args)
    fatal = [w for w in warns if "WILL NOT RUN" in w]
    for w in warns:
        print(f"[queue] {'BLOCKED' if 'WILL NOT RUN' in w else 'note  '} {w}")
    if fatal and not args.dry_run:
        print(f"[queue] BLOCKED: {len(fatal)} item(s) cannot be funded by --item-timeout "
              f"{args.item_timeout:,}s, so nothing would be dispatched. Raise "
              f"--item-timeout (and --total-budget to match), or lower TIMEOUT in the "
              f"manifest. Re-run with --dry-run to see the whole plan.")
        return 1

    # LAYER 2: the pipelining plan, computed at the one moment it CAN be computed -- sprint
    # start, when every phase is generated and every leg is allocated. Advisory: nothing
    # consumes it until layer 3, and layer 3 reads a missing row as "serialize", never as
    # "pipeline", so a plan that was never written costs overlap, never correctness.
    #
    # Written as .jsonl into the LIVE phase dir, which is_phase_bookkeeping exempts. A .json
    # there would be DIRT, and the next item's clean-tree preflight would halt on the queue's
    # own plan file -- the exact failure mode that killed the 2026-12-03 run via
    # NIGHT_REPORT_*.md. A plan that reproduces that bug is worse than no plan.
    #
    # It never stops the queue: a plan is a report.
    try:
        _plan = Z.plan_manifests(manifests)
        _ok = sum(1 for r in _plan if r["safe"])
        print(f"[queue] pipelining plan: {len(_plan)} window(s), {_ok} safe "
              f"({100 * _ok / max(len(_plan), 1):.0f}%)")
        # PRINT in a dry run, WRITE only in a real run: "a dry run must not touch the repo"
        # is this file's own rule, learned when --part-b --dry-run committed
        # hetero_overnight.py. A plan file is a repo file.
        if not args.dry_run:
            _pp = Z.write_plan(Path(H.handoff_dir()) / Z.SPRINT_PLAN_NAME, _plan)
            print(f"[queue]   plan written to {_pp}")
        for r in _plan:
            if not r["safe"]:
                print(f"[queue]   SERIALIZE {r['pair']}: "
                      f"{r.get('reason') or ', '.join(r['hard'][:4])}")
    except Exception as e:  # noqa: BLE001 - a report must never stop a queue
        print(f"[queue] note: the pipelining plan could not be computed ({e}); layer 3 will "
              "serialize every window")

    # The landed audit, at the one moment it can still change the plan: before any leg runs.
    # The 2026-11-20 night finished with 6.0 h of LANDED work (B3, B4a, B5a) still described by
    # the manifests as full rounds, because the queue knew what a round SCORED and never what
    # the tree CONTAINED. A relaunch that night would have paid ~1 h each to redo it.
    if not args.no_audit:
        rows = R.audit_rows(manifests, str(Path.cwd()))
        redo = R.print_audit(rows)
        partial = [r["item"] for r in rows if r["cls"] == "PARTIAL"]
        vacuous = [r["item"] for r in rows if r["cls"] == "VACUOUS-GREEN"]
        nochecks = [r["item"] for r in rows if r["cls"] == "NO-CHECKS"]
        if partial:
            print(f"[queue] PARTIAL -- seeded, not rebuilt: {', '.join(partial)}. Each round "
                  f"is told which checks are already green and which to make green, and may "
                  f"amend its own SCOPE; it may not narrow POSTCHECK/DO_NOT_TOUCH.")
        if vacuous:
            print(f"[queue] all-green with NO prior dispatch: {', '.join(vacuous)} -- those "
                  f"greens are GUARDS, not features (rule 0). They must be dispatched.")
        if nochecks:
            print(f"[queue] NO POSTCHECKS -- nothing measures their own goal: "
                  f"{', '.join(nocheks)}. They cannot be verified, so do not trust them as done.")
        if redo:
            print(f"[queue] {redo / 3600:.1f}h of landed work is UNMARKED. The driver's "
                  f"pre-dispatch audit marks it as it goes (DRIVER: verify, 0.1s per item "
                  f"thereafter) -- commit those manifest edits, or run "
                  f"`python3 hetero/lib/hetero_replay.py --part-b --mark --yes` now.")

    if not args.yes and not args.dry_run:
        print("[queue] refusing to run unattended without --yes: this queue commits rounds "
              "it cannot fully verify. Re-run with --yes.")
        return 2

    lock = LOCK.open("w")
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError:
        print("[queue] another overnight queue holds the lock -- refusing to run two")
        return 1

    if not args.dry_run and not args.allow_suspend and not inhibited():
        print("[queue] BLOCKED: no sleep inhibitor. This box suspends on idle AC "
              "(sleep-inactive-ac-type='suspend'), which kills a round mid-generation.\n"
              "  systemd-inhibit --what=idle:sleep --who=hetero-overnight \\\n"
              "      --why='phase rounds' python3 hetero/lib/hetero_overnight.py --part-b --yes")
        return 1

    started = now()
    t0 = time.time()
    if args.wait_for_current:
        deadline = time.time() + args.wait_for_current
        while rounds_running():
            if time.time() > deadline:
                write_report([], f"never got the tree: a round was still running after "
                                 f"{args.wait_for_current}s", started)
                return 1
            log(f"a round is in flight ({len(rounds_running())} proc) -- waiting")
            # Clamp the sleep to the remaining budget: sleeping a fixed 60s made
            # --wait-for-current 1 block for a full minute, because the deadline was only
            # ever checked AFTER a whole interval had elapsed.
            time.sleep(max(1.0, min(20.0, deadline - time.time())))

    if not args.dry_run:
        # A dry run must not touch the repo. prequeue_commit() commits the harness's own
        # files, so running it in dry-run mode mutates exactly what the dry run is there
        # to inspect. (It did: a --part-b --dry-run committed hetero_overnight.py.)
        prequeue_commit()
    all_rows = []
    stopped = None
    for m in manifests:
        configure(m)
        items, picked, err = pick(m, args)
        if err:
            print(f"[queue] {err}")
            return 1
        log(f"queue: {' -> '.join(picked)}   (manifest {m.name})")
        if args.dry_run:
            for i in picked:
                it = next(x for x in items if x["ITEM"] == i)
                print(f"  {i}: {P.driver_of(it) or 'round'} :: {it.get('TITLE', '')[:60]}")
            continue
        left = args.total_budget - (time.time() - t0)
        if left <= 0:
            stopped = f"total budget {args.total_budget}s exhausted before {m.name}"
            log(f"STOP -- {stopped}")
            break
        log(f"{m.name}: {int(left)}s of the {args.total_budget}s budget left")
        rows, stopped = run_passes(args, picked, t0, started)
        all_rows.extend(rows)
        write_master(all_rows, stopped, started, manifests)
        if stopped and not args.cascade:
            log(f"{m.name}: stopped -- not starting the next manifest (no --cascade)")
            break

    if args.dry_run:
        print("[queue] dry run: nothing dispatched.")
        return 0

    print()
    for r in all_rows:
        extra = f"  preserved={Path(str(r['preserved'])).name}" if r.get("preserved") else ""
        print(f"  pass{r.get('pass', 0)} {str(r.get('item')):5s} "
              f"{str(r.get('verdict')):8s} commit={r.get('commit_sha')}{extra}")
    print(f"\n[queue] master report: {REPO / '.summaries' / '0.5' / 'NIGHT_MASTER_REPORT.md'}")

    # Sprint-end VISION-QA soft gate: the 8080 vision model looks at the running app.
    # Runs ONCE, after every item has landed. Advisory on MINOR findings; blocks
    # sprint-complete (exit 1) only on CRITICAL (blank/crash/gross overlap). Bounded:
    # one pass, a fixed screen list, 2 sizes, one vision call per screen.
    if getattr(args, "qa_vision", False) and not args.dry_run:
        qa_script = Path(__file__).resolve().parent / "hetero_qa_vision.py"
        print("\n[queue] sprint-end vision-QA (soft gate on CRITICAL)...")
        rc = subprocess.run([sys.executable, str(qa_script),
                             "--sprint", args.sprint, "--gate"]).returncode
        if rc != 0:
            print("[queue] vision-QA CRITICAL findings -- sprint NOT complete "
                  "(see .summaries/%s/QA_VISION_REPORT.md)" % args.sprint)
            stopped = (stopped or "") + " vision-QA CRITICAL"

    return 0 if not stopped else 1


if __name__ == "__main__":
    sys.exit(main())


