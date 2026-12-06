#!/usr/bin/env python3
"""Phase driver: run a SEQUENCE of orchestrator rounds to completion, from one manifest.

hetero_orch.py runs ONE round: planner -> TASK.md -> coder -> RESULT.md -> gate -> metrics.
A phase is a list of items, and the standing brief's own rule is "one item per round", so a
phase needs a loop above the orchestrator. That is this file.

    hetero/lib/hetero_healthcheck.py && python3 hetero/lib/hetero_phase.py --dry-run
    python3 hetero/lib/hetero_phase.py --xvfb            # A1 -> A8 -> A3 -> A5
    python3 hetero/lib/hetero_phase.py --only A1
    python3 hetero/lib/hetero_phase.py --from A3 --xvfb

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
import atexit   # the postcheck memo is flushed on exit, so a gate process's verdicts outlive it
import hashlib
import json
import os
import re
import shutil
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
# HETERO_CODER_CFG points the scope meter at a DIFFERENT coder config -- e.g. the Qwen4 pool
# member (Strata/strata-qwen4-compact-b.json). The default is the IQ1_M coder, unchanged.
CODER_CFG = Path(os.environ.get("HETERO_CODER_CFG",
                              "/home/william-ament/Documents/strata/Strata/strata-coder-iq1_m.json"))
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
# The gate. `-E "Bench|Slow"` is load-bearing, not cosmetic: a `[Bench]` case is an OBSERVATION
# instrument, sized to resolve a measurement, and a `[Slow]` case is a REAL capability test whose
# runtime is too big for every gate round. Both are registered as ordinary ctest tests, so an
# unfiltered `ctest -j8` runs them. Measured 2026-11-23: B4b's 1,000,000-hand [Bench] case reached
# ~20-27 min added to every verify round; measured 2026-12-03 the 100,000-hand [Slow] convergence
# case costs ~96s. Both runtimes are the ones the operator explicitly ruled out of the gate. The
# exclusion is by NAME (the ctest -E regex matches the test-case name), so the next long case is
# excluded by writing `[Bench]`/`[Slow]` and putting that word in its name, not by editing this line.
# Run the excluded tiers on demand:  ctest --test-dir build -R "Bench|Slow".
# The `-j` counts are COMPUTED, not typed. They used to be the literal `-j8` twice, which on
# this 24-physical-core / 32-logical box spent 8 cores building and 8 running a 660-case suite
# while 24 sat idle; hetero_orch.py's own default was `-j4` with a fully SERIAL ctest. The
# counts now come from hetero_lib.build_jobs()/test_jobs(): cores AND free RAM, whichever is
# smaller, overridable with HETERO_BUILD_JOBS / HETERO_TEST_JOBS. See that file for the
# measurements behind it (378 MB peak RSS per compile job; ~84 GB of the 94 GB is the models').
DEFAULT_CHECK_CMD = (f'cmake --build build -j{H.build_jobs()} && '
                     f'ctest --test-dir build -j{H.test_jobs()} --output-on-failure '
                     '-E "Bench|Slow"')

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

    The `0\\.5` in this regex was the same bug one level up. It is now a pattern over LIVE
    phase dirs -- `0\\.\\d+`, minus the archive. See `is_phase_bookkeeping` and
    `ARCHIVE_PHASE_DIRS` for what each edge cost.
    """
    if p in PHASE_OWN:
        return True
    d = live_phase_dir(p)
    if d is None:
        return False
    rest = p[len(d) + 1:]
    return bool(re.fullmatch(r"(PHASE|NIGHT_)[A-Za-z0-9_]*\.(md|jsonl)", rest))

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
#
# `0.5` was hard-coded here, and that is what killed the 0.6 slate. The queue writes its own
# NIGHT_REPORT_<stem>.md into the manifest's directory; under a 0.5-only exemption that file
# is "unexplained dirt", so every item after the first dispatch died at its own preflight.
# Measured 2026-11-23 00:33Z: C1a ran 4,883 s and landed, then 10 items x 2 passes died in
# 12 seconds, each with `tree is not clean at this item's start:
# .summaries/0.6/NIGHT_REPORT_...`. The queue dirties the tree with its own bookkeeping and
# then refuses to run because of it -- trap 18's family, one level up: a gate firing on the
# record of its own operation. The control that existed for this class listed 0.5 paths and
# stayed green, because 0.6 is the first phase to dispatch more than one item: a control
# written about the directory you are in is not a control over the class.
#
# The fix is a pattern over LIVE phase dirs, and the archive is NOT one of them. Widening
# `0\.5` to `0\.\d+` also exempts `.summaries/0.4`, and 0.4 is the archive: trap 17 says its
# CONTEXT.md / first_handoff.md / LEDGER.md stay byte-identical, so an edit there is real
# damage the gate must see. Control (bb) caught that over-broad widening; control (ii) keeps
# both edges sharp -- 0.6 exempt, 0.4 never, `src/…` never.
ARCHIVE_PHASE_DIRS = {".summaries/0.4"}
HANDOFF_NAMES = ("TASK.md", "RESULT.md", "LEDGER.md", "METRICS.jsonl", "EVIDENCE.md",
                 PHASE_METRICS_FILE, PHASE_LEDGER_FILE)
HANDOFF_ARTIFACTS = {f".summaries/0.5/{n}" for n in HANDOFF_NAMES}

# The staging name a PREFETCHED task is authored under (hazard 3, layer 3).
PENDING_SUFFIX = ".pending.md"


def pending_name(item_id: str) -> str:
    """The phase-dir file a prefetched TASK.md is authored into before promotion.

    Why staging is needed at all: TASK.md is ONE shared path, referenced ~96 times across
    the harness (hetero_orch 50, hetero_metrics 28, hetero_phase 13, hetero_overnight 5,
    hetero_healthcheck 3). A prefetch for item N+1 that wrote TASK.md directly would
    overwrite the file item N's coder is reading at that exact moment -- a write-write
    collision that Layer 1's snapshot does NOT fix, because planner() writes TASK.md from
    the LIVE cwd by design.

    So the prefetch authors TASK_<ITEM>.pending.md and the driver promotes it to TASK.md at
    item N+1's boundary, immediately before the orch runs with --skip-plan. By the time any
    leg runs, TASK.md is the normal single file, so the scope parser, task_md_intact,
    HANDOFF_ARTIFACTS and the healthcheck need no knowledge that pipelining happened.
    """
    return f"TASK_{str(item_id).strip()}{PENDING_SUFFIX}"


# Layer 3's switch. OFF by default, and OFF means the loop is byte-for-byte the serial
# harness: no prefetch process, no staging file, no --skip-plan, the original funding math.
PIPELINE_ENV = "HETERO_PIPELINE"


def pipeline_enabled() -> bool:
    """Is cross-item pipelining on? OFF by default; see PIPELINE_ENV."""
    return (os.environ.get(PIPELINE_ENV) or "").strip().lower() in {"1", "true", "yes", "on"}


def pending_path(repo: str, item_id: str) -> Path:
    """The staging file for `item_id`, in the handoff dir of `repo`."""
    return Path(repo) / H.handoff_dir() / pending_name(item_id)


def task_declares(body: str) -> str:
    """The item id a TASK.md body declares in its `# TASK: <id>` heading, or ""."""
    m = re.search(r"^#\s*TASK[:\s]+([A-Za-z0-9_]+)", body or "", re.M)
    return m.group(1) if m else ""


def promote_pending(repo: str, item_id: str, verbose: bool = True) -> bool:
    """Move TASK_<ITEM>.pending.md into TASK.md. True when the promotion happened.

    This is the one moment a shared TASK.md can silently carry the wrong contract, so the
    promotion checks IDENTITY before it moves anything. The orchestrator checks it again on
    the real leg (task_item_mismatch, the C1c-built-C3a guard) -- the double check is the
    point. Measured 2026-11-24: C1c was dispatched with a TASK.md declaring C3a, the coder
    faithfully built C3a, and C1c scored FAIL on scope_complete + do_not_touch_clean +
    read_budget after two hours of GPU, leaving a dirty tree that PREFLIGHT-halted C2a, C2b
    and C2c. Catching that at authoring time costs a regex.

    A refused promotion is not a failure: the caller falls back to a normal serial planner
    leg, which is exactly what ran yesterday.
    """
    src = pending_path(repo, item_id)
    if not src.exists():
        return False
    body = src.read_text(encoding="utf-8", errors="replace")
    declared = task_declares(body)
    if declared and declared != str(item_id):
        if verbose:
            print(f"[phase] prefetch REFUSED for {item_id}: the staged task declares "
                  f"{declared!r}. The staged file is left in place for a human; the item "
                  "runs with a normal planner leg.")
        return False
    if len(body.strip()) < 120:
        if verbose:
            print(f"[phase] prefetch REFUSED for {item_id}: the staged task is "
                  f"{len(body.strip())} chars, below the 120 the orchestrator requires. "
                  "The item runs with a normal planner leg.")
        return False
    dst = Path(repo) / H.handoff_dir() / "TASK.md"
    dst.parent.mkdir(parents=True, exist_ok=True)
    dst.write_text(body if body.endswith("\n") else body + "\n", encoding="utf-8")
    src.unlink()
    if verbose:
        print(f"[phase] prefetch PROMOTED for {item_id}: {len(body):,} chars staged -> "
              f"{dst}, dispatched with --skip-plan")
    return True


def live_phase_dir(p: str) -> str | None:
    """The `.summaries/<dir>` owning `p`, or None if it owns nothing exempt.

    None for anything outside a `.summaries` dir, and None for an ARCHIVE dir -- the
    archive is history, not bookkeeping, and a coder that edits it must be measured.

    A dir is LIVE in two ways:

      1. by name, `0.N` -- the phase-dir convention every slate before refactor1 used;
      2. by resolution -- it is the handoff dir THIS run resolved, i.e. `_PHASE_DIR_REL`,
         which main() rebinds from the manifest's own directory.

    (2) is the fix for the refactor1 slate, and it is the SAME defect as the 0.6 slate,
    third time. The docstring above `ARCHIVE_PHASE_DIRS` records the 0.6 case verbatim:
    "The queue writes its own NIGHT_REPORT_<stem>.md into the manifest's directory; under a
    0.5-only exemption that file is 'unexplained dirt', so every item after the first
    dispatch died at its own preflight... a control written about the directory you are in
    is not a control over the class." The widening to `0\\.\\d+` fixed the instance, not
    the class: it exempts dirs NAMED `0.N`, and `resolve_handoff_dir()` derives the dir
    from the manifest's location, so a queue whose manifests live in
    `.summaries/refactor1/` writes its NIGHT_REPORT_R3.md there and its own preflight
    rejects it. Measured 2026-12-03: all six refactor1 ledger entries halted at PREFLIGHT
    on `tree is not clean at this item's start: .summaries/refactor1/NIGHT_RE...`.

    Case (2) is deliberately narrow, so both edges stay sharp:
      * it compares against the dir the harness ITSELF resolved for this run, so a queue
        cannot exempt an arbitrary directory by naming it;
      * ARCHIVE_PHASE_DIRS is checked first, so `.summaries/0.4` stays non-exempt even if
        a run were pointed at it (trap 17);
      * the CALLERS still require exactly three components and a harness-record NAME
        (`PHASE*` / `NIGHT_*` / `RESULT_<item>` / HANDOFF_NAMES), so
        `.summaries/refactor1/notes.md` and any coder file stay dirt.
    """
    s = str(p).replace("\\", "/")
    m = re.match(r"^(\.summaries/[^/]+)/", s)
    if not m:
        return None
    d = m.group(1)
    if d in ARCHIVE_PHASE_DIRS:
        return None
    leaf = d.split("/", 1)[1]
    if re.fullmatch(r"0\.\d+", leaf):
        return d
    cur = str(_PHASE_DIR_REL or "").strip().rstrip("/")
    return d if cur and d == cur else None


def is_phase_bookkeeping(p: str) -> bool:
    """Is `p` a live phase's own bookkeeping?

    Narrow on purpose, in the same shape as `hetero_metrics.is_handoff_medium`: exactly three
    components, a live `0.N` directory, and one of the names the harness writes itself (or a
    PHASE_*/NIGHT_* report). `src/Game.cpp`, `include/Game.hpp`, `CMakeLists.txt`,
    `.summaries/0.6/notes.md` and anything under `.summaries/0.4/` are NOT bookkeeping and
    stay dirt. A coder's work must never be exempted by the rule that exempts the harness's
    own -- selftest control (ii) locks that boundary in both directions.
    """
    if live_phase_dir(p) is None:
        return False
    parts = str(p).replace("\\", "/").split("/")
    if len(parts) != 3:
        return False
    name = parts[2]
    # `RESULT_<ITEM>.md` joins this set, and the boundary is the point: the round WRITES the
    # fragment, and the HARNESS consumes it (fold_result_fragment appends it into the canonical
    # record), exactly as it consumes NIGHT_REPORT_*.md. Without this the fragment is dirt, so
    # a round that FAILS leaves it in the tree and the NEXT item's preflight halts on the
    # queue's own record mechanism -- the 2026-11-23 failure this docstring already describes.
    # The pattern is narrow: `RESULT_` + an item id + `.md`, in a live `0.N` directory, at
    # exactly three components. `.summaries/0.6/notes.md`, `src/Game.cpp` and a bare
    # `RESULT.md` stay dirt, and control (ii) pins that in both directions.
    # `TASK_<ITEM>.pending.md` joins this set for the same reason RESULT_ does, and this is
    # hazard 3: a prefetched task file lands in the phase dir DURING item N's coder leg, and
    # the next item's clean-tree preflight would halt on the harness's own staging file.
    # That is the 2026-11-23 / 2026-12-03 NIGHT_REPORT failure mode reproduced exactly -- a
    # queue killed not by a bad round but by its own bookkeeping. The pattern stays narrow:
    # `TASK_` + item id + the literal `.pending`, so a bare `TASK_R2.md` (a name the harness
    # never writes) stays dirt.
    return name in HANDOFF_NAMES or bool(re.fullmatch(
        r"((PHASE|NIGHT_|SPRINT_PLAN)[A-Za-z0-9_]*|RESULT_[A-Za-z0-9_]+|TASK_[A-Za-z0-9_]+\.pending)"
        r"\.(md|jsonl)", name))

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


def check_fp(cmd: str) -> str:
    """A stable fingerprint of one postcheck command string.

    Whitespace-normalised so reformatting a manifest line does not invent a new check, and
    short so it survives in a JSON record. It exists to prove a **red -> green transition**:
    a check that is green now proves nothing on its own (guards are green at baseline --
    B6b shows 4/7 green and has never been dispatched). A check recorded RED that is green
    now is evidence the feature was built.
    """
    return hashlib.sha1(" ".join(cmd.split()).encode("utf-8")).hexdigest()[:12]


def manifest_sets(path: Path, item_id: str) -> dict:
    """The item's claim sets, for the manifest-integrity guard.

    The planner is ALLOWED to amend the manifest -- widen SCOPE for a file the round
    discovers it must write, add a POSTCHECK, raise TIMEOUT, record what it repaired. That
    is the right call on a partially built item, where re-scoping beats starting from scratch.

    It is NOT allowed to shrink its own gate. So the guard compares SETS, not text:
    POSTCHECK and DO_NOT_TOUCH may only GROW; SCOPE may grow; a removal from the first two
    is a hard FAIL. A reworded check shows up as remove+add, which is what a narrowing
    looks like.
    """
    for it in parse_manifest(path):
        if it["ITEM"] == item_id:
            return {
                "item": item_id,
                "postchecks": sorted(check_fp(c) for c in it["postchecks"]),
                "dnt": sorted(_clean(p) for p in it["do_not_touch"]),
                "scope": sorted(_clean(p) for p in it["scope"]),
                "timeout": (it.get("TIMEOUT") or "").strip(),
                "driver": driver_of(it),
            }
    return {}


def mark_verify(path: Path, item_id: str) -> tuple[bool, str]:
    """Write `DRIVER: verify` into an item's step0 block, in place.

    Why the driver writes the plan of record at all: an item whose postchecks are ALL GREEN
    before a round is dispatched is already built, and dispatching it costs ~1 h to redo
    committed work. Marking it costs 0.1 s forever. On one real night that was **6.0 hours**
    of landed work (B3, B4a, B5a) sitting unmarked, because they landed by rescue and the
    manifest still described them as full rounds.

    Rules: never write `STATUS: landed` (hetero_phase tests STATUS BEFORE DRIVER, so STATUS
    scores an unmeasured DONE and prints postchecks it never runs); never write a trailing
    comment on the key (driver_of strips it, a bare comparison elsewhere does not);
    idempotent -- an item that already carries DRIVER is left alone.
    """
    text = path.read_text(encoding="utf-8")
    out, marked = [], False
    in_block, cur, block = False, None, []
    for line in text.splitlines(keepends=True):
        if not in_block and line.startswith("```step0"):
            in_block, block, cur = True, [line], None
            continue
        if in_block:
            if cur is None and line.startswith("ITEM:"):
                cur = line.split(":", 1)[1].strip()
            if line.startswith("```"):
                if cur == item_id and not any(l.strip().startswith("DRIVER:") for l in block):
                    block.append("DRIVER: verify\n")   # BEFORE the fence: a block whose closing
                    marked = True                      # fence is not alone on its line is
                block.append(line)                     # invisible to BLOCK_RE, and the item
                out.extend(block)                      # vanishes -- the phase then runs fewer
                in_block, cur, block = False, None, [] # rounds than it advertises
                continue
            block.append(line)
            continue
        out.append(line)
    if not marked:
        return False, f"{item_id}: block not found, or DRIVER already present -- nothing written"
    path.write_text("".join(out), encoding="utf-8")
    return True, f"{item_id}: DRIVER: verify written into {path.name}"


def manifest_integrity(before: dict, after: dict) -> tuple[list[str], str]:
    """Compare an item's claim sets across a round. Returns (hard reasons, note).

    The permission this encodes: on a partially built item the planner is ALLOWED to amend
    its own manifest block -- widen SCOPE for a file the round discovers it must write, add
    a POSTCHECK, raise TIMEOUT, record what it repaired. That is the right call, and a
    blanket ban on touching the manifest would force rounds to start from scratch.

    The guardrail: a round may not shrink its own gate. Removing a POSTCHECK, rewording one
    into a tautology, or dropping a DO_NOT_TOUCH entry widens what can pass, and the round
    is the party being graded. Sets, not text: an addition is fine, a removal is a hard
    FAIL, and a reword shows up as remove+add, which is exactly what a narrowing looks
    like.
    """
    if not before or not after:
        return [], "manifest block not readable -- integrity not measured"
    reasons: list[str] = []
    gone = set(before["postchecks"]) - set(after["postchecks"])
    added = set(after["postchecks"]) - set(before["postchecks"])
    dnt_gone = set(before["dnt"]) - set(after["dnt"])
    dnt_added = set(after["dnt"]) - set(before["dnt"])
    scope_added = set(after["scope"]) - set(before["scope"])
    scope_gone = set(before["scope"]) - set(after["scope"])
    if gone:
        reasons.append(
            f"MANIFEST INTEGRITY: {len(gone)} POSTCHECK(s) removed or narrowed during the "
            f"round ({len(before['postchecks'])} -> {len(after['postchecks'])}). A round "
            f"that edits its own gate cannot certify itself -- restore the removed check(s).")
    if dnt_gone:
        reasons.append(
            f"MANIFEST INTEGRITY: {len(dnt_gone)} DO_NOT_TOUCH entr(ies) removed "
            f"({len(before['dnt'])} -> {len(after['dnt'])}) -- the round widened its own "
            f"permission not to touch files.")
    notes = []
    if added:
        notes.append(f"+{len(added)} POSTCHECK added")
    if dnt_added:
        notes.append(f"+{len(dnt_added)} DO_NOT_TOUCH added")
    if scope_added:
        notes.append(f"+{len(scope_added)} SCOPE added (allowed: the round discovered a file "
                     f"it must write)")
    if scope_gone:
        notes.append(f"-{len(scope_gone)} SCOPE dropped (allowed: scope_complete fails a "
                     f"declared file that is never changed)")
    if before.get("timeout") != after.get("timeout"):
        notes.append(f"TIMEOUT {before.get('timeout') or '-'} -> {after.get('timeout') or '-'}")
    return reasons, ("manifest amended: " + ", ".join(notes) if notes else "manifest unchanged")


def history_items(repo: str) -> dict:
    """item id -> its LAST recorded round, from PHASE_METRICS.jsonl.

    The dispatch history is the evidence that an item was ATTEMPTED. That is what separates
    "already built -- do not pay an hour to redo it" from "never built -- dispatch it
    blind", and it is why the pre-dispatch audit is cheap: an item with no history has no
    prior work in the tree, so measuring it before the round is pure cost.
    """
    path = phase_dir(repo) / PHASE_METRICS_FILE
    last: dict = {}
    if not path.exists():
        return last
    for line in path.read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if not line:
            continue
        try:
            rec = json.loads(line)
        except json.JSONDecodeError:
            continue
        item = rec.get("item")
        if item:
            last[item] = rec
    return last


def halted_dir(repo: str, item_id: str) -> str:
    """The newest preserved attempt for an item that contains REAL work, if any.

    A preserved dir is not automatically evidence of work in the tree. --cascade preserves
    a halted round's directory, and when the round touched only harness/handoff bookkeeping
    its MANIFEST.txt says so in terms: "NO SOURCE WORK ... The tree is clean of real work;
    the item is re-dispatched with fresh context." B6b has two such dirs from an earlier
    session; treating them as prior work would classify it PARTIAL and seed a round with
    "do not rebuild" instructions about files it never wrote -- the rule-0 trap, in the
    audit itself. So the newest dir whose manifest does NOT disclaim source work.
    """
    root = Path.home() / ".cache" / "hetero_phase" / "halted"
    if not root.exists():
        return ""
    hits = sorted((d for d in root.iterdir()
                   if d.is_dir() and d.name.startswith(f"{item_id}-")),
                  key=lambda d: d.name, reverse=True)
    for d in hits:
        man = d / "MANIFEST.txt"
        if not man.exists():
            return str(d)
        if "NO SOURCE WORK" not in man.read_text(encoding="utf-8", errors="replace"):
            return str(d)
    return ""


def seed_text(pre: list[dict], halted: str = "") -> str:
    """What the planner is told about work the tree ALREADY contains, on a partial item.

    Without this a round on a partially built item starts from scratch: it re-reads, re-
    plans and re-writes what is already green, and the parts that were right get churned.
    B2c's best attempt was 5/6 green with the only red being a docs marker -- a round told
    "build B2c" rebuilds all of it; a round told "these five are green, make this one red
    check green" finishes it.
    """
    green = [p["cmd"] for p in pre if p["ok"]]
    red = [p["cmd"] for p in pre if not p["ok"]]
    parts = [
        f"PARTIAL ITEM -- the tree already contains a prior attempt. {len(green)} of "
        f"{len(pre)} post-round checks are ALREADY GREEN: do not rebuild, rewrite or tidy "
        f"what satisfies them. They are:"
        + "".join(f"\n  [green] {c}" for c in green),
        f"Make exactly these {len(red)} RED checks green, and nothing else:"
        + "".join(f"\n  [RED] {c}" for c in red),
        "You MAY amend this item's manifest block: widen SCOPE for a file this round must "
        "write, add a POSTCHECK, raise TIMEOUT, and record what you repaired. You may NOT "
        "remove or narrow a POSTCHECK or a DO_NOT_TOUCH entry -- acceptance compares those "
        "sets before and after the round and a shrink is a hard FAIL. A gate you weakened "
        "is a gate that certifies nothing.",
    ]
    if halted:
        parts.append(f"A preserved copy of the prior attempt is at {halted} (its MANIFEST.txt "
                     f"carries the restore commands) -- read it before rewriting a file it "
                     f"already contains.")
    return " ".join(parts)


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
    proc = subprocess.run(["cmake", "--build", build_dir, f"-j{H.build_jobs()}"], cwd=repo,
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
        proc = subprocess.run([sys.executable, str(HERE / "hetero_orch.py"), "--help"], cwd=repo,
                              text=True, capture_output=True)
        cache["handoff_flag"] = "--handoff-dir" in (proc.stdout + proc.stderr)
    return cache["handoff_flag"]


def manifest_dir_rel(manifest, repo: str = ".") -> str:
    """The repo-relative DIRECTORY a manifest lives in, e.g. ".summaries/0.5".

    The handoff, the round metrics, the night report and the phase ledger all belong
    BESIDE the manifest. 0.6 was planned as its own phase with its own memory; a queue that
    writes 0.6's TASK.md, NIGHT_REPORT and PHASE_LEDGER_C1a into `.summaries/0.5/` re-creates
    the exact defect the 2026-11-22 compaction fixed -- one record growing for two phases at
    once, until nobody can afford to open it. Deriving it from the manifest also means a
    phase-0.7 needs no code change.
    """
    m = Path(manifest)
    if not m.is_absolute():
        m = Path(repo) / m
    try:
        rel = m.resolve().relative_to(Path(repo).resolve())
    except (ValueError, OSError):
        return str(m.parent.as_posix())
    return rel.parent.as_posix()


def resolve_handoff_dir(item: dict, repo: str, cache: dict, manifest_dir: str = "") -> str:
    """Where THIS round's TASK / RESULT / LEDGER / METRICS land.

    The manifest names the dir each item wants, but the driver asks the orchestrator what it
    actually supports instead of trusting the manifest: A1's own round cannot use the flag it
    is adding, so before A1 lands everything lands in 0.4 -- exactly as NEXT_STEPS.md says,
    and the fix is A1's job, not something to work around by hand-editing 0.4's files.

    With no `HANDOFF_DIR` key the default is the manifest's OWN directory (0.5's manifests
    have no key and resolve to `.summaries/0.5`, byte-identical to the old hard-code; 0.6's
    resolve to `.summaries/0.6`), so the default is derived, not inherited.
    """
    want = (item.get("HANDOFF_DIR") or "").strip()
    default = (manifest_dir or "").strip().rstrip("/") or LEGACY_HANDOFF
    if orch_supports_handoff_dir(repo, cache):
        return want or default
    if want and want != LEGACY_HANDOFF:
        print(f"[phase] note: hetero_orch.py has no --handoff-dir yet, so this round's handoff "
              f"lands in {LEGACY_HANDOFF} (A1 is the round that changes that)")
    return LEGACY_HANDOFF



def goal_text(item: dict, manifest_rel: str, seed: str = "") -> str:
    """The goal handed to the planner. It POINTS at the manifest block instead of restating
    it, so the manifest stays the single source of truth and TASK.md stays inside its budget.

    `seed` is the PARTIAL note from the pre-dispatch audit: which checks the tree already
    satisfies, which remain, and that the prior attempt is preserved. Empty on a fresh item.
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
        "A drop goes in its OWN labelled block AFTER the scope bullets, headed exactly "
        "'**DROPPED from the manifest's SCOPE**', one bullet per dropped file with its reason. "
        "The scope parser STOPS at that heading, so a dropped file cannot become a delivery "
        "obligation; a drop left inline among the bullets is graded as a file the round was "
        "required to change. Measured on C4b: 5 drops read as demands, scope_complete scored "
        "7/12 with the drops listed as SKIPPED, and a round with green postchecks, 0 files "
        "outside scope and 12/12 do-not-touch clean landed in NEEDS-REVIEW.",
        "The round's report goes in its OWN file, '<manifest dir>/RESULT_<ITEM>.md' (e.g. "
        "'.summaries/0.6/RESULT_C4b.md') -- declare THAT path in 'Files in scope', not the "
        "repo-root RESULT.md, and tell the coder to write there. The harness appends that "
        "fragment into the repo-root RESULT.md after the leg and BEFORE the postchecks, so a "
        "POSTCHECK that greps root RESULT.md for the round's token still works. Do NOT tell "
        "the coder to rewrite root RESULT.md: it is ONE shared file and every round that "
        "rewrote it could erase its predecessors. On the 0.6 slate one did -- C4a's round "
        "destroyed C2a's and C3b's reports, C2a's survives only because a cache copy "
        "happened to be taken mid-flight, and C3b's red-first evidence is gone for good.",
        f"Open decisions to answer in the opening report: {item['OPEN_DECISIONS'] or 'none'}.",
        "Post-round checks that MUST pass: " + " | ".join(item["postchecks"]) + ".",
        "One item only: do not start any other Part A or Part B item, and write nothing "
        "outside the declared scope.",
    ]
    if seed:
        parts.insert(3, seed)   # the planner must see the state of the tree BEFORE it plans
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
    cmd = [sys.executable, str(HERE / "hetero_orch.py"), goal,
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
def prefetch_cmd(item: dict, args, repo: str, handoff: str, cache: dict, manifest,
                 pending: Path) -> list[str]:
    """The orch command that authors `item`'s task into `pending` and stops.

    It is build_cmd() plus --plan-only and --task-out. Two things are deliberately NOT
    carried over, and both are the reason this is safe to run during another item's leg:

      * --verify / the gate. A prefetch that built the tree would build the tree the
        current item's coder is editing, mid-edit. --plan-only returns before the baseline,
        so the gate never runs, but the flag is stripped too so a future refactor of the
        return point cannot reintroduce it.
      * --vision. vision_capture() spawns Xvfb and drives the app to take screenshots.
        Doing that while a coder leg is running contends the display and the GPU for a
        screenshot the current round does not need. The prefetched planner loses its
        screenshots -- that is the honest, recorded cost of the overlap, not a free win.
    """
    cmd = build_cmd(item, args, repo, handoff, goal_text(item, str(manifest), ""),
                    cache, vision_available(item, repo))
    while "--vision" in cmd:
        i = cmd.index("--vision")
        del cmd[i:i + 2]
    if "--verify" in cmd:
        cmd.remove("--verify")
    cmd += ["--plan-only", "--task-out", str(pending)]
    return cmd



def sprint_plan_path(repo: str) -> Path:
    """The layer-2 plan file for this run's phase dir."""
    import hetero_sched as Z
    return Path(repo) / H.handoff_dir() / Z.SPRINT_PLAN_NAME


def load_sprint_plan(repo: str) -> list:
    """The layer-2 plan, or [] when there is none. [] means NO window is approved -- the
    safe direction: a missing plan costs overlap, never correctness."""
    import hetero_sched as Z
    return Z.load_plan(sprint_plan_path(repo))


def prefetch_why(prev: dict, nxt: dict, repo: str) -> str:
    """The FIRST reason this window must serialize; "" when the prefetch may run.

    Three gates, all of them a reason to serialize:
      * `nxt` must be a real round. A verify/manual item runs no planner leg, so there is
        nothing to prefetch.
      * the window must be conflict-free by the manifest's own SCOPE/READ_BUDGET.
      * the layer-2 plan must APPROVE the window. An unlisted pair is not approved --
        a plan from an older sprint, or one that never got written, must not license an
        overlap.

    RETURNING A REASON, NOT A BOOL, IS THE POINT. The layer-3 gate decided silently for a
    whole sprint: the 2026-12-04 run's plan approved 2/2 windows, no `prefetch STARTED` line
    existed in ANY log, the item timings showed no speedup (R2 1,676s / R3 1,608s against a
    1,779s serial median), and nothing could say which gate closed. A gate that cannot name
    the gate it failed is not debuggable, and a silent decline is indistinguishable from a
    feature that was never enabled.
    """
    import hetero_sched as Z
    drv = driver_of(nxt)
    if drv in ("verify", "manual"):
        return (f"{nxt['ITEM']} is a {drv} item: it runs no planner leg, so there is "
                "nothing to prefetch")
    ok, hard = Z.window_is_safe(prev, nxt)
    if not ok:
        return (f"{prev['ITEM']}->{nxt['ITEM']} is a read/write conflict: {nxt['ITEM']}'s "
                f"planner reads what {prev['ITEM']}'s coder writes: {sorted(hard)[:4]}")
    rows = load_sprint_plan(repo)
    verdict = Z.window_approved(rows, prev["ITEM"], nxt["ITEM"])
    if verdict is None:
        return (f"the sprint plan says nothing about {prev['ITEM']}->{nxt['ITEM']} "
                f"(plan: {sprint_plan_path(repo)}); an unlisted pair is never approved")
    if verdict is not True:
        return f"the sprint plan marks {prev['ITEM']}->{nxt['ITEM']} SERIALIZE"
    return ""


def prefetchable(prev: dict, nxt: dict, repo: str) -> bool:
    """May `nxt`'s planner leg run during `prev`'s coder leg? See prefetch_why for the why."""
    return prefetch_why(prev, nxt, repo) == ""


def start_prefetch(idx: int, items: list, args, repo: str, handoff: str, cache: dict,
                   log_root: Path, allow: bool,
                   deadline: float | None = None) -> dict | None:
    """Spawn the plan-only leg for items[idx+1], in a thread. None when not applicable.

    `allow` is the contention rule: prefetch when the CURRENT item has no planner leg of
    its own (it was prefetched, so its planner leg already ran), because two planner legs
    on one planner server is contention and contention is what makes an overlap cost more
    than it buys.

    THE RULE NEEDS A SEED, and the naive version of it is dead on arrival. "prefetch only
    when this item was prefetched" is self-defeating: item 1 is never prefetched, so it
    prefetches nothing, so item 2 is never prefetched, so nothing ever pipelines -- a
    simulated 6-item sprint came out 0 pipelined, 1.00x, forever. So item 1 is allowed to
    prefetch and PAYS the contention (its own planner leg and item 2's prefetch queue on
    one server). Simulated at planner 750 s / coder 1,000 s: 1.00x -> 1.12x at 2 items,
    1.37x at 4, 1.47x at 6, 1.57x at 10. The seed cost is one half-planner leg, once.

    A failed promotion stops the chain (the failed item ran a planner leg, so the rule
    refuses the next prefetch). That is the intended degradation: it falls back to serial,
    it does not cascade, and it can never go below 1.00x.

    `deadline` is the CURRENT item's wall clock, and it is not optional in practice.
    join_prefetch() runs at the item boundary, so an unbounded prefetch that outlives the
    coder leg BLOCKS the boundary and pushes the item past its own deadline -- the exact
    B2b class this harness already documents (a leg killed mid-write leaves the tree dirty
    and self-cancels every item behind it). Bounded, a prefetch that cannot finish in the
    window is killed, promotion finds no staged file, and the next item runs a normal
    planner leg: the overlap is skipped, never paid for in overrun.
    """
    # THE BOUNDS CHECK MUST PRECEDE THE INDEXING. Moving the `items[idx + 1]` read above the
    # guard -- so the decline messages could name the next item -- crashed the driver on the
    # LAST item of every slate: R5 and R6 each died in ~1s with `IndexError`, twice per item
    # across the retry pass, and never ran. A print that needs a value must not move the
    # value's guard.
    if not pipeline_enabled():
        return None
    if idx + 1 >= len(items):
        return None                      # the last item has no next: normal, not a decline
    nxt, prev = items[idx + 1], items[idx]
    nid = nxt["ITEM"]
    if not allow:
        print(f"[phase] prefetch HELD for {nid}: {prev['ITEM']} is running its own planner "
              f"leg, and two planner legs on one server is contention -- the seed pays this "
              f"once, item 1 never pipelines")
        return None
    _why = prefetch_why(prev, nxt, repo)
    if _why:
        print(f"[phase] prefetch DECLINED for {nid}: {_why}")
        return None
    pending = pending_path(repo, nid)
    if pending.exists():
        pending.unlink()          # a stale stage from a killed sprint must not be promoted
    cmd = prefetch_cmd(nxt, args, repo, handoff, cache, args.manifest, pending)
    box: dict = {"rc": None, "why": None}

    def _run() -> None:
        try:
            box["rc"], box["why"] = run_stream(cmd, repo, log_root / f"{nid}.prefetch.log",
                                               deadline=deadline,
                                               stall_seconds=args.stall_minutes * 60,
                                               empty_seconds=args.empty_seconds,
                                               label=f"{nid}-prefetch", kind="prefetch")
        except Exception as e:  # noqa: BLE001 - a prefetch must never break the running item
            box["rc"], box["why"] = 1, f"prefetch raised: {e}"

    th = threading.Thread(target=_run, daemon=True)
    th.start()
    print(f"[phase] prefetch STARTED for {nid} (authored during {prev['ITEM']}'s coder leg; "
          f"staged to {pending.name})")
    return {"thread": th, "item": nid, "pending": pending, "box": box}


def join_prefetch(pf: dict | None) -> None:
    """Wait for the prefetch and report. Never raises: a failed prefetch means the next
    item runs with a normal planner leg, which is what ran yesterday."""
    if not pf:
        return
    pf["thread"].join()
    box = pf.get("box") or {}
    if box.get("rc") not in (0, None):
        print(f"[phase] prefetch FAILED for {pf['item']}: rc {box.get('rc')} "
              f"({box.get('why') or 'see the prefetch log'}); {pf['item']} runs with a "
              "normal planner leg")
        return
    if not pf["pending"].exists():
        print(f"[phase] prefetch produced no staged task for {pf['item']}; it runs with a "
              "normal planner leg")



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


def transcript_empty_tail(path: str) -> bool:
    """True when the transcript's LAST message is an assistant turn with NO content blocks.

    WHY THIS EXISTS. 2026-12-04, R4. The planner ran 36 productive tool_use turns, then turn
    37 came back `content: []` -- an empty completion. clite has nothing to act on, so the
    transcript stops advancing, and the mtime watchdog sits on it for the full
    `--stall-minutes` (720s) before killing a leg that is already, unambiguously, dead. R4
    lost 2,042s that way, and its retry lost 825s dying the same way on turn 1.

    This is a DIFFERENT signature from the 2026-11-20 livelock that `--stall-minutes 12` was
    tuned for (clite at 57% CPU for 73 minutes, server idle, transcript silent). That one is
    a slow stall and needs the long fuse. This one is terminal and needs a short one, so the
    two get separate thresholds instead of one number that is wrong for both.

    DEFENSIVE BY CONSTRUCTION. The transcript is being written by another process: a partial
    JSON read is normal, not exceptional, and a control that fires on a torn read is the
    B2c false positive again (the first watchdog shipped without a control and killed a live
    leg at 745s). Anything unreadable, truncated, or not ending on an empty assistant turn
    returns False.

    Returns False for an empty/missing path, so a role with no sessions dir is never killed.
    """
    if not path:
        return False
    try:
        with open(path, "r", encoding="utf-8", errors="replace") as fh:
            msgs = json.load(fh)
    except Exception:
        return False
    if isinstance(msgs, dict):
        msgs = msgs.get("messages") or msgs.get("items") or []
    if not isinstance(msgs, list) or not msgs:
        return False
    last = msgs[-1]
    if not isinstance(last, dict):
        return False
    if (last.get("role") or last.get("type")) != "assistant":
        return False
    # An assistant turn that carries tool_use, text, or thinking is LIVE: clite is working.
    # Only a turn with no blocks at all is the terminal signature.
    return not (last.get("content") or [])


def mem_sample() -> str:
    """One line: RAM available, swap in use, memory PSI, free VRAM per GPU.

    WHY THIS EXISTS. The standing hypothesis for the queue's interruptions is memory: the
    two model servers hold ~78 GB of a 94 GB box, so a leg that swaps runs slow and hits
    its wall clock. Measured 2026-11-26 that hypothesis is NOT supported: ZERO CPU
    `oom-kill:` records since 11-20, PSI memory `avg300=0.00` (2.8 s cumulative since boot),
    and a full fresh configure + `cmake --build -j8` + the 662-test suite (which passed
    662/662 in 236 s) bottoms out at **4.42 GB MemAvailable, mean 6.72 GB over 143
    samples** -- the auxiliary work FITS in the ~7 GB free. What IS tight is VRAM: both
    RTX 5060 Ti at 94-95% (559 / 393 MiB free) and **39 NVRM GPU0 "Out of memory" driver
    lines** since 11-24 (`ctxBufPoolReserve: Failed to reserve memory. trimming all
    pools`; 71 NVRM GPU0 lines in total, 50 `NV_ERR_NO_MEMORY` across both cards).

    Nobody can settle this from the ledger, because the ledger records no memory at the
    moment of the kill -- it records only WHY the harness killed the leg. So sample AT the
    kill. If a DEADLINE/STALL kill lands with 40 GB free and 300 MiB of GPU, the answer is
    not memory, and the next person stops tuning RAM. One line, no guessing.
    """
    parts: list[str] = []
    try:
        mi = Path("/proc/meminfo").read_text(encoding="utf-8")
        kb = {k.split(":")[0]: int(v.split()[0])
              for k, v in (l.split(":", 1) for l in mi.splitlines() if ":" in l)}
        avail = kb.get("MemAvailable", 0) / 1048576
        swap = (kb.get("SwapTotal", 0) - kb.get("SwapFree", 0)) / 1048576
        parts.append(f"RAM avail {avail:.2f} GB, swap in use {swap:.2f} GB")
    except (OSError, ValueError, IndexError):
        parts.append("RAM avail ?")
    try:
        psi = Path("/proc/pressure/memory").read_text(encoding="utf-8").split("\n")[0]
        parts.append(f"mem PSI {psi.split(' ', 1)[1].strip()}")
    except (OSError, IndexError):
        pass
    if shutil.which("nvidia-smi"):
        try:
            out = subprocess.run(["nvidia-smi",
                                  "--query-gpu=index,memory.free",
                                  "--format=csv,noheader,nounits"],
                                 capture_output=True, text=True, timeout=10).stdout
            gpus = ", ".join(f"GPU{a.strip()} {int(b)} MiB free"
                             for a, b in (l.split(",") for l in out.strip().splitlines() if "," in l))
            if gpus:
                parts.append(gpus)
        except (subprocess.SubprocessError, OSError, ValueError):
            pass
    return "; ".join(parts)


# ---------------------------------------------------------------------------
# SERVER DOWNTIME ACCOUNTING (added 2026-12-03)
#
# WHY. The layer split makes model residency a HANDOVER, not a constant: --idle-unload
# gives the idle server's VRAM back and each server's --before-load hook unloads the peer,
# so the model is ABSENT for the length of a reload -- planner 46.84 GiB at ~1.7-1.9 GiB/s,
# coder 23.42 GiB at ~1.2 GiB/s, i.e. tens of seconds plus cache warm-up. That cost is the
# split's entire downside, and NOTHING measured it: the ledger records leg seconds, so a 40 s
# reload inside a 4,883 s leg is invisible, and the split cannot be judged against
# one-model-per-card without the number. Same reasoning as mem_sample above: stop guessing,
# sample.
#
# The signal is the MODEL ID in /models, NOT the port. After an OOM the wrapper LINGERS with
# the port answering, so /health reads "up" while the model is gone -- the same fact
# _selfheal_coder relies on ("the port is not the signal, the model id is").
#
# Contract, from hetero_selftest.py: a watchdog probe must RETURN, never raise, and must
# report NUMBERS. It runs on boxes with the servers down.
# ---------------------------------------------------------------------------

DOWNTIME_SAMPLE_S = 5.0

# Populated by run_stream at leg end. Module level so run_stream's (rc, reason) return
# stays a 2-TUPLE for every existing caller, including the selftest controls.
LEG_DOWNTIME: dict = {}


def server_availability(timeout: float = 2.0) -> dict:
    """{role: bool} -- is each server's model RESIDENT right now? Never raises.

    Unreachable reads as False: a server that is not answering is not serving the model,
    which is exactly the downtime being measured.
    """
    out: dict = {}
    for role, url, seed in (("planner", H.PLANNER_URL, H.SEED_PLANNER_ID),
                            ("coder", H.CODER_URL, H.SEED_WORKER_ID)):
        try:
            _, ids = H.fetch_models(url, timeout=timeout)
            out[role] = seed in ids
        except Exception:  # noqa: BLE001 - a probe that raises loses the leg's record
            out[role] = False
    return out


def duty_sample() -> str:
    """One line, numbers: what each server is doing at this instant. Never raises."""
    a = server_availability()
    return "; ".join(f"{r} {'resident' if up else 'UNLOADED'}" for r, up in a.items())


def format_downtime(duty: dict, n: dict, leg_secs: float) -> str:
    """`planner 41s (8/240 samples), coder 0s (0/240) -- 41s of 4,883s leg (0.84%)`.

    Two numbers, and the distinction matters. `total` is SERVER-seconds: the sum over both
    roles, which can exceed the leg (both models unloaded at once = 2x). What a leg actually
    LOSES is the wall-clock window in which the model it needs was absent -- the MAX role,
    not the sum -- so the percentage is taken on the max. Reporting the sum as a percentage
    of the leg reads as ">100%", which is a number that means nothing.
    """
    total = sum(duty.get(r, 0.0) for r in ("planner", "coder"))
    wall = max([duty.get(r, 0.0) for r in ("planner", "coder")] + [0.0])
    pct = (100.0 * wall / leg_secs) if leg_secs > 0 else 0.0
    parts = [f"{r} {duty.get(r, 0.0):,.0f}s ({n.get(r, 0)}/{n.get('_total', 0)} samples)"
             for r in ("planner", "coder")]
    return (f"{', '.join(parts)} -- {wall:,.0f}s wall impact, {total:,.0f} server-seconds, "
            f"{pct:.2f}% of a {leg_secs:,.0f}s leg")


# ------------------------------------------------------------------ in-flight legs
# WHY THIS EXISTS (hazard 1, 2026-12-03). _selfheal_coder() restarts the coder server at an
# item boundary, and its docstring states the assumption that makes that safe: "preflight()
# runs BETWEEN items, so no leg is in flight". That is true of the SERIAL harness and it
# stops being true the moment a planner leg is prefetched into the previous item's coder leg
# (layer 3): at the boundary after item N, item N+1's planner leg IS running, and a
# launch-both.sh --coder-only restart aimed at it kills the prefetch mid-write. The prefetch
# then silently falls back to a serial planner leg, and the pipelining win is gone with no
# record of why -- the exact shape of failure this harness keeps documenting.
#
# So the assumption is made CHECKABLE before the code that violates it exists. Today the
# registry holds at most the one serial leg, preflight runs between items, the registry is
# empty there, and self-heal behaves exactly as it always did.
_INFLIGHT: dict = {}
_INFLIGHT_LOCK = threading.Lock()


def leg_begin(kind: str, label: str = "", pid=None) -> None:
    """Record a running leg. `kind` is "serial" for the item's own leg, "prefetch" for a
    planner leg authored during another item's coder leg."""
    with _INFLIGHT_LOCK:
        _INFLIGHT[kind] = {"label": label, "pid": pid, "t0": time.time()}


def leg_end(kind: str) -> None:
    """Record a leg finishing. Idempotent."""
    with _INFLIGHT_LOCK:
        _INFLIGHT.pop(kind, None)


def _pid_alive(pid) -> bool:
    """Is `pid` running? Unknown/unparseable counts as alive: the conservative direction is
    to BLOCK a restart, because a restart that kills a live leg is the expensive error."""
    if pid is None:
        return True
    try:
        os.kill(int(pid), 0)
    except ProcessLookupError:
        return False
    except (PermissionError, OSError, ValueError, TypeError):
        return True
    return True


def legs_in_flight() -> dict:
    """The legs running right now, keyed by kind.

    An entry whose pid has exited is DROPPED here. That matters more than it looks: a leg
    that ends by an exception path skips leg_end(), and a phantom entry would block
    self-heal for the rest of the sprint -- turning a recoverable dead server into a queue
    that PREFLIGHT-halts every remaining item.
    """
    with _INFLIGHT_LOCK:
        dead = [k for k, v in _INFLIGHT.items() if not _pid_alive(v.get("pid"))]
        for k in dead:
            _INFLIGHT.pop(k, None)
        return dict(_INFLIGHT)


def run_stream(cmd: list[str], cwd: str, log_path: Path,
               deadline: float | None = None, stall_seconds: int = 0,
               empty_seconds: int = 0,
               label: str = "leg", kind: str = "serial") -> tuple[int, str | None]:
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
    leg_t0 = time.time()

    # Server downtime accounting. A SEPARATE thread on its own cadence, so the watchdog's
    # proven 15 s loop is untouched: that loop shipped a false positive that killed B2c's
    # leg at 745 s, and retuning its timing to add instrumentation is how that happens
    # again. The sampler only measures; it never kills, never touches `killed`.
    duty: dict = {"planner": 0.0, "coder": 0.0}
    duty_n: dict = {"planner": 0, "coder": 0, "_total": 0}
    stop_duty = threading.Event()

    def _duty() -> None:
        last = time.time()
        while not stop_duty.is_set():
            if stop_duty.wait(DOWNTIME_SAMPLE_S):
                break
            now = time.time()
            gap, last = now - last, now
            duty_n["_total"] += 1
            for role, up in server_availability().items():
                if not up:
                    duty[role] = duty.get(role, 0.0) + gap
                    duty_n[role] = duty_n.get(role, 0) + 1

    with log_path.open("w", encoding="utf-8") as fh:
        fh.write(f"$ {printable}\n")
        fh.flush()
        print(f"[phase] running ({len(cmd)} args) -- full command in {log_path}"
              + (f"; deadline in {max(0, deadline - time.time()):,.0f}s" if deadline else "")
              + (f"; stall limit {stall_seconds}s" if stall_seconds else ""))
        proc = subprocess.Popen(cmd, cwd=cwd, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True,
                                start_new_session=True)
        # The leg is now a fact other code can see. See legs_in_flight: this is what
        # _selfheal_coder() checks before restarting a server.
        leg_begin(kind, label, proc.pid)
        # LEG_DOWNTIME is ONE module global, read by the ledger row after the item's leg.
        # A prefetch leg running CONCURRENTLY would clear() and update() it against the
        # serial leg and the item's downtime would be whichever leg finished last -- not
        # wrong so much as meaningless, and it is the number the layer split is traded
        # against. Only the serial leg owns the sampler.
        duty_thread = None
        if kind == "serial":
            duty_thread = threading.Thread(target=_duty, daemon=True)
            duty_thread.start()

        def _watch() -> None:
            leg_start = time.time()
            base_mtime, last_move = 0.0, leg_start
            seen, seen_role, armed = "", "", False
            empty_since = None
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
                    # THE SHORT FUSE. An assistant turn with no content blocks is terminal --
                    # clite has received nothing to act on and will not ask again. Waiting the
                    # full stall window on it buys nothing and costs a whole leg (R4: 2,042s,
                    # then 825s on the retry). The long fuse stays for the SILENT transcript,
                    # which is a genuinely different signature. See transcript_empty_tail.
                    if empty_seconds > 0 and armed and seen and transcript_empty_tail(seen):
                        if empty_since is None:
                            empty_since = now
                        elif now - empty_since > empty_seconds:
                            killed["why"] = (
                                f"{label.upper()}-EMPTY-COMPLETION: the {seen_role} transcript "
                                f"({Path(seen).name}) ends on an assistant turn with no content "
                                f"blocks, unchanged for {int(now - empty_since)}s -- the model "
                                f"returned an empty completion and clite has nothing to act on. "
                                f"Not a stall: this is terminal, so the retry runs with a fresh "
                                f"session instead of waiting out the {stall_seconds}s stall fuse.")
                            break
                    else:
                        empty_since = None
                    if armed and now - last_move > stall_seconds:
                        killed["why"] = (
                            f"{label.upper()}-STALL: the {seen_role} transcript "
                            f"({Path(seen).name}) has not advanced in "
                            f"{int(now - last_move)}s -- clite is livelocked, the "
                            f"{seen_role} server is idle")
                        break
                time.sleep(15)
            if killed.get("why"):
                # Record the machine's state AT THE KILL, in the reason string, so it lands
                # in the ledger next to the kill cause. See mem_sample's docstring: the
                # memory hypothesis for interruptions has never been testable from the
                # ledger, because the ledger only recorded WHY the leg was killed.
                killed["why"] += f"  [{mem_sample()}]"
                # The server state at the kill, as numbers. Kept as a SEPARATE append so
                # the selftest control that pins the mem_sample append stays green.
                killed["why"] += f"  [server at kill: {duty_sample()}]"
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
        leg_end(kind)
        if duty_thread is not None:
            stop_duty.set()
            duty_thread.join(timeout=DOWNTIME_SAMPLE_S + 5.0)

            leg_secs = time.time() - leg_t0
            LEG_DOWNTIME.clear()
            LEG_DOWNTIME.update({"planner": duty["planner"], "coder": duty["coder"],
                                 "samples": duty_n["_total"], "leg_secs": leg_secs,
                                 "total": sum(duty.get(r, 0.0) for r in ("planner", "coder")),
                                 "wall": max([duty.get(r, 0.0) for r in ("planner", "coder")]
                                             + [0.0])})
            line = (f"[phase] server downtime during {label}: "
                    f"{format_downtime(duty, duty_n, leg_secs)}\n")
            sys.stdout.write(line)
            sys.stdout.flush()
            fh.write(line)
            fh.flush()

    if killed.get("why"):
        return 128 + 9, killed["why"]
    return proc.returncode, None


# Postcheck memoization. The launch gate's audit (gate 4) replays EVERY item's postchecks
# over ONE unchanged tree, and the manifests share commands: measured on the refactor1
# slate, 32 invocations for 26 unique commands, and the full suite
# `ctest -E "Bench|Slow"` ran FIVE times -- five identical multi-minute runs of a suite
# whose answer cannot change, because nothing wrote a file between them. That is most of
# the gate's wall time.
#
# Memoizing is legal because of the contract hetero_replay.py already states: "Read-only by
# convention: postchecks are assert-style commands by contract". A postcheck that writes is
# outside the contract, and the tree signature below is what makes the reuse safe anyway:
# a result is only reused while HEAD and the working-tree diff are byte-identical, so a real
# round that changes the tree NEVER inherits a stale verdict.
#
# THE MEMO IS ON DISK, and that is the point. The launch gate runs SIX separate
# `hetero_replay.py` processes (gate 3: 0.5, 0.6, 0.7; gate 4: the audit and its control),
# all over the SAME tree. Measured on this repo: 290 postcheck invocations across gates 3+4,
# 238 unique -- and an in-process memo shares nothing between those processes. Of the 52
# repeat invocations, 4 are the full suite, which is ~77 s each at -j12: ~5 minutes of the
# gate is the same suite re-run in a process that has never seen it. A second `--check`
# (the operator runs them in a row when a gate goes red) pays the whole 290 again.
_PC_CACHE: dict[tuple[str, str], dict] = {}
_PC_CACHE_PATH: Path | None = None
_PC_LOADED = False


def pc_cache_path(repo: str) -> Path:
    """The memo file, per repo, under the harness's own cache dir (never in the tree: a
    cache file inside the repo would show up as dirt and halt the clean-tree preflight)."""
    root = Path(H.cache_dir() if hasattr(H, "cache_dir") else (Path.home() / ".cache" / "hetero_phase"))
    tag = hashlib.sha1(str(Path(repo).resolve()).encode("utf-8", "replace")).hexdigest()[:12]
    return root / f"pc_cache-{tag}.json"


def _pc_load(repo: str) -> None:
    global _PC_CACHE_PATH, _PC_LOADED
    if _PC_LOADED:
        return
    _PC_LOADED = True
    _PC_CACHE_PATH = pc_cache_path(repo)
    try:
        raw = json.loads(_PC_CACHE_PATH.read_text(encoding="utf-8", errors="replace"))
        sig = tree_sig(repo)
        # Only entries for THIS tree are loaded. Everything else is dropped, which is also
        # how the file stays bounded: it can never grow across sprints.
        for cmd, rec in (raw.get(sig) or {}).items():
            _PC_CACHE[(cmd, sig)] = rec
    except Exception:
        pass    # no cache file, unreadable, mid-write: run the checks, never trust a guess


def _pc_save(repo: str) -> None:
    """Persist the entries for THIS tree, atomically. Concurrent gate processes each write
    the same verdicts for the same keys, so last-writer-wins is benign; the atomic rename
    is what stops a reader from seeing a half-written file."""
    if _PC_CACHE_PATH is None:
        return
    sig = tree_sig(repo)
    body = {sig: {c: r for (c, s), r in _PC_CACHE.items() if s == sig}}
    try:
        _PC_CACHE_PATH.parent.mkdir(parents=True, exist_ok=True)
        tmp = _PC_CACHE_PATH.with_suffix(f".{os.getpid()}.tmp")
        tmp.write_text(json.dumps(body), encoding="utf-8")
        os.replace(tmp, _PC_CACHE_PATH)
    except Exception:
        pass


def tree_sig(repo: str) -> str:
    """HEAD + the CONTENT of the working-tree diff + the untracked path set, as one cheap
    string. The cache key's validity half: identical while nothing has been written,
    changed the moment anything is.

    The content hash is not optional and is the reason this function is three git calls
    and not one. Found while testing 2026-12-04: `git status --porcelain` reports PATHS AND
    FLAGS, never content, so editing a tracked file in place leaves the status string
    byte-identical -- ` M src/GameRenderer.cpp` before the edit and after it. A key built
    from porcelain alone therefore serves a round the PREVIOUS round's green verdict, which
    is the exact silent-stale-verdict failure the memo is supposed to be immune to. The
    first version of this function had that bug and a control caught it.

    Measured cost on this repo: `git diff HEAD` is 0.00 s (build/ is gitignored, so the
    diff is source-only), against a suite run of 76.9 s. Three git calls per item is noise.

    Known gap, stated rather than hidden: an UNTRACKED file's CONTENT changing at the same
    path is not detected -- porcelain lists the path, and `git diff` does not cover
    untracked files. A postcheck that reads an untracked generated artifact can therefore
    reuse a verdict across a change to that artifact. Tracked sources, which is what the
    gate gates on, are fully covered.
    """
    try:
        h = subprocess.run(["git", "-C", repo, "rev-parse", "HEAD"],
                           capture_output=True, text=True, timeout=20)
        d = subprocess.run(["git", "-C", repo, "status", "--porcelain", "-uall"],
                           capture_output=True, text=True, timeout=20)
        # `git diff` alone is not enough: a staged change shows in `git status` and in
        # `git diff HEAD` but NOT in a plain `git diff`. HEAD..worktree is the whole tree.
        g = subprocess.run(["git", "-C", repo, "diff", "--no-color", "HEAD"],
                           capture_output=True, text=True, timeout=60)
        # subprocess.run does NOT raise on a non-zero exit, and an empty stdout is not an
        # exception either. Checked for the first time on 2026-12-04: pointed at a directory
        # that is not a repo, both calls "succeeded" with EMPTY output, and the key came out
        # as the sha1 of nothing -- a CONSTANT, shared by every non-repo path on the box.
        # That is the exact silent-stale-verdict failure this function exists to prevent, so
        # the git answers are validated, not trusted: a real HEAD, and calls that ran.
        head = h.stdout.strip()
        if h.returncode != 0 or d.returncode != 0 or g.returncode != 0:
            raise RuntimeError("a git call failed")
        if not head or len(head) < 7:
            raise RuntimeError("git gave no usable HEAD")
    except Exception:
        # No git, no usable HEAD, a timeout: the key must be UNREUSABLE, never a constant.
        # A constant would silently serve cached verdicts across a real tree change.
        return f"untracked-{id(repo)}-{time.time()}"
    diff_sha = hashlib.sha1(g.stdout.encode("utf-8", "replace")).hexdigest()
    dirt_sha = hashlib.sha1(d.stdout.encode("utf-8", "replace")).hexdigest()
    return f"{head}|{dirt_sha}|{diff_sha}"


def run_postchecks(item: dict, repo: str) -> list[dict]:
    """The item's own done-when, as commands. A green gate over an unmet done-when is not done."""
    out: list[dict] = []
    sig = tree_sig(repo)
    _pc_load(repo)
    atexit.register(lambda: _pc_save(repo))
    for cmd in item["postchecks"]:
        hit = _PC_CACHE.get((cmd, sig))
        if hit is not None:
            # Echo the line so the gate log still shows every check the item declares --
            # a silent skip would make the manifest look like it had fewer postchecks.
            print(f"[postcheck] {'ok  ' if hit['ok'] else 'FAIL'} $ {cmd}")
            print(f"            (cached: same command, same tree -- {hit['why_cached']})")
            out.append(dict(hit, cached=True))
            continue
        # A postcheck with no ceiling is a gate that can hang forever: measured 2026-12-04,
        # a serial `ctest -R "Simulator:"` (the manifests write no -j) sat 7.5 min inside
        # gate 4 with nothing to bound it. The ceiling is generous -- a leg's own timeout
        # is the real bound -- this is the backstop that turns a hang into a red row.
        try:
            proc = subprocess.run(cmd, shell=True, cwd=repo, text=True, capture_output=True,
                                  timeout=H.postcheck_timeout_s())
        except subprocess.TimeoutExpired as exc:
            _lim = H.postcheck_timeout_s()
            tail = (f"POSTCHECK-TIMEOUT: no exit inside {_lim}s -- recorded RED, not skipped",
                    f"partial: {str((exc.stdout or '') + (exc.stderr or ''))[-400:]}")
            print(f"[postcheck] FAIL $ {cmd}")
            for line in tail:
                print(f"            {line}")
            rec = {"cmd": cmd, "ok": False, "exit": 124, "tail": list(tail),
                   "why_cached": f"timed out at {_lim}s"}
            _PC_CACHE[(cmd, sig)] = rec
            out.append(dict(rec, cached=False))
            continue
        tail = (proc.stdout + "\n" + proc.stderr).strip().splitlines()[-6:]
        ok = proc.returncode == 0
        print(f"[postcheck] {'ok  ' if ok else 'FAIL'} $ {cmd}")
        for line in tail:
            print(f"            {line}")
        rec = {"cmd": cmd, "ok": ok, "exit": proc.returncode, "tail": tail,
               "why_cached": "first run in this tree"}
        _PC_CACHE[(cmd, sig)] = rec
        out.append(dict(rec, cached=False))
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


_PHASE_DIR_REL = ".summaries/0.5"     # main() rebinds this from the manifest's own directory


def set_phase_dir(rel: str) -> None:
    """Point the phase ledger/metrics at a manifest's directory (".summaries/0.6")."""
    global _PHASE_DIR_REL
    rel = (rel or "").strip().rstrip("/")
    if rel:
        _PHASE_DIR_REL = rel


def phase_dir(repo: str) -> Path:
    """Where a round's PHASE_LEDGER / PHASE_METRICS land.

    Defaults to `.summaries/0.5` byte-identically, and `main()` rebinds it from the
    manifest's own directory -- the same derivation as `configure()` and
    `resolve_handoff_dir()`. Leaving this hard-coded re-created, on the first 0.6 round,
    the exact defect the 2026-11-22 compaction fixed: that round appended its
    NO-MEASUREMENT record to `.summaries/0.5/PHASE_METRICS.jsonl` while its own record
    said `"handoff": ".summaries/0.6"`. One record growing across two phases is a record
    that becomes unaffordable to read, which is how law 1 dies.
    """
    return Path(repo) / _PHASE_DIR_REL


def ledger_append(repo: str, line: str) -> None:
    path = phase_dir(repo) / PHASE_LEDGER_FILE
    path.parent.mkdir(parents=True, exist_ok=True)
    stamp = datetime.now(timezone.utc).strftime("%Y-%m-%d %H:%MZ")
    # APPEND-ONLY INTEGRITY: if the file's last byte is not a newline, a plain append
    # CONCATENATES onto the previous entry. Two ledger entries then share one line, which
    # is how a record stops being line-addressable and how `tail -1` shows a round buried
    # inside a harness note. Measured 2026-11-22: the first 0.6 round's row landed glued to
    # the end of a 3,886-byte harness entry, and the queue's ledger line for C1a was
    # unreadable as a row. A ledger is a table of lines; the writer must guarantee the line.
    try:
        needs_nl = path.stat().st_size > 0 and path.read_bytes()[-1:] != b"\n"
    except OSError:
        needs_nl = False
    with path.open("a", encoding="utf-8") as fh:
        if needs_nl:
            fh.write("\n")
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


def unexplained_dirt(repo: str) -> list[str]:
    """`porcelain(repo)` minus everything the harness writes itself.

    BOTH clean-tree gates must call this, and only this. The preflight learned the lesson in
    the 2026-11-22 23:11Z run (see the HANDOFF_ARTIFACTS comment above); the `--continue-on-fail`
    gate kept its own one-line `p not in IGNORABLE_DIRT` filter and stayed green in every
    control, because no control ever ran a multi-item manifest under `--continue-on-fail`.
    Two gates that each decide "is this dirt?" is two chances to disagree, and the disagreement
    is silent: the queue halts the next item and cites the harness's own report as the reason.
    Measured 2026-11-23: `PHASE_B4.md` carries 3 items, so a B4a FAIL under
    `--continue-on-fail` writes NIGHT_REPORT_B4.md + PHASE_LEDGER.md, and that gate then
    refuses B4b for the dirt the queue made.

    The rule is one sentence: a coder's work is dirt, the harness's own bookkeeping is not.
    """
    return [p for p in porcelain(repo)
            if not _is_phase_own(p) and not _is_harness(p)
            and not is_phase_bookkeeping(p)
            and p not in IGNORABLE_DIRT | HANDOFF_ARTIFACTS]


def requote_manifest(repo: str, manifest: str) -> str:
    """Re-measure the manifest's READ_BUDGET claims from the tree, then return a halt
    reason ("" when it re-measured cleanly).

    WHY THIS RUNS HERE. The read-budget probe BLOCKS a round on an under-billed claim,
    and a claim goes stale the moment an earlier item lands and grows a file a LATER
    manifest quotes (trap 40). The numbers are mechanically knowable -- bytes // 4 --
    so they are measured at item start, not transcribed by the planner and hoped for.
    hetero_requote.py is the cure the probe ships with, and running it by hand is what
    left the 2026-11-24 slate broken twice in one night: it was applied at 17:40Z, the
    queue re-rotted by 22:06Z, and C2b + C2c died at PREFLIGHT in ~0.7 s each with NO
    leg ever run. A cure an operator has to remember is a cure that fires once a night,
    not one a queue runs before every dispatch. This is the "at item start" half of the
    policy hetero_requote.py's own docstring states.
    """
    if not manifest:
        return ""
    # getattr, not attribute access: the selftest's fake subprocess.run returns a stub
    # carrying only `returncode`, and a control that crashes on a legal stub measures
    # nothing (the class of selftest control (as)).
    rq = subprocess.run([sys.executable, str(HERE / "hetero_requote.py"), str(manifest)],
                        cwd=repo, capture_output=True, text=True)
    out = str(getattr(rq, "stdout", "") or "").strip()
    if getattr(rq, "returncode", 0) != 0:
        return ("hetero_requote.py exited "
                f"{getattr(rq, 'returncode', '?')} on {manifest}: "
                + (out or str(getattr(rq, "stderr", "") or "").strip())[:300])
    if out:
        print(f"[phase] re-measured {Path(manifest).name}'s READ_BUDGET from the tree:")
        for line in out.splitlines():
            print(f"          {line}")
    return ""


def _selfheal_coder() -> bool:
    """Layer-2 self-heal: if the CODER server is down at an item boundary, restart it once
    and probe-wait. preflight() runs BETWEEN items, so no leg is in flight -- a restart is
    safe. The heartbeat watchdog (Layer 1) recovers within 60 s; this closes the gap at the
    item boundary so a dead coder does not PREFLIGHT-halt the item. Fires only when the
    coder's model id is ABSENT from /models -- after an OOM the wrapper LINGERS with the
    port answering, so the port is not the signal, the model id is. Bounded: one restart
    per preflight. Disable with HETERO_SELFHEAL=0. Returns True if a restart was attempted.

    "no leg is in flight" is CHECKED, not asserted (hazard 1). Serially it is true; with a
    prefetched planner leg (layer 3) it is false at the boundary after item N, and a
    --coder-only restart aimed at that leg kills it mid-write. The restart is skipped and
    Layer 1's watchdog, which recovers without touching a leg, is left to handle it.
    """
    try:
        _, ids = H.fetch_models(H.CODER_URL)
    except Exception:  # noqa: BLE001 - an unreachable server reads as "no model"
        ids = []
    if H.SEED_WORKER_ID in ids:
        return False                      # coder is UP -- not a coder-down failure, don't touch it
    lb = os.path.expanduser("~/Documents/strata/Strata/launch-both.sh")
    if not os.path.exists(lb):
        return False
    flight = legs_in_flight()
    if flight:
        who = ", ".join(f"{k}:{v.get('label') or k}" for k, v in sorted(flight.items()))
        print(f"[phase] self-heal: SKIPPED -- a leg is in flight ({who}); restarting the "
              "coder server would kill it mid-write. Layer 1's heartbeat watchdog recovers "
              "within 60 s without touching a leg, so it is left to do that.")
        return False
    print(f"[phase] self-heal: coder {H.CODER_URL} lists no model -- restarting (no leg in flight)")
    subprocess.run([lb, "--coder-only"], cwd=os.path.dirname(lb))   # launch-both probes/waits for ready
    return True


def preflight(repo: str, manifest: str = "") -> str | None:
    """Return a halt reason, or None when it is safe to launch a round.

    `manifest` scopes the healthcheck's read-budget probe to the manifest this round
    will actually read. Unscoped, one stale quote in ANY manifest halts EVERY item:
    measured 2026-11-23, C1b landing `055c3cd` grew a file its own manifest quoted,
    the quote went 3,217 tok stale, and 10 items x 2 passes died at PREFLIGHT in ~1 s
    each with 144,582 s of budget idle. The block stays -- under-billing is the
    dangerous direction -- it is just aimed at the manifest that pays for it.

    The manifest is re-measured BEFORE that scoped probe runs, so the probe judges the
    numbers the round is about to read against the tree as it is now, not as the
    planner last transcribed them. Requote leaves an accurate manifest byte-identical,
    so this costs a stat per item and churns nothing.
    """
    if manifest:
        rq = requote_manifest(repo, manifest)
        if rq:
            return rq
    cmd = [sys.executable, str(HERE / "hetero_healthcheck.py")]
    if manifest:
        cmd += ["--manifest", str(manifest)]
    rc = subprocess.run(cmd, cwd=repo).returncode
    if rc != 0 and os.environ.get("HETERO_SELFHEAL", "1") == "1" and _selfheal_coder():
        rc = subprocess.run(cmd, cwd=repo).returncode
    if rc != 0:
        return f"hetero_healthcheck.py exited {rc} -- a round cannot start broken"
    dirty = unexplained_dirt(repo)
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
        # Qwen4's engine spells the ceiling --max-ctx (qwen4_family.STRATA_SERVE_FLAGS); the
        # Flash-Next engine spells it --max-context. Read both: reading only one makes a Qwen4
        # coder fall through to the 65536 fallback below, which would UNDER-REPORT the window and
        # then approve a round scope that fits easily.
        for _flag in ("--max-context", "--max-ctx"):
            if _flag in args:
                n = int(args[args.index(_flag) + 1])
                break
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

def snapshot_trail(log_root: Path, handoff: str | Path, item_id: str,
                   names: tuple[str, ...] = ("TASK.md", "RESULT.md")) -> list[Path]:
    """Copy the round's contract and report into the round cache, named by item.

    THE TRAIL. TASK.md and RESULT.md are ONE shared file per handoff dir, overwritten by
    every round, so when the next round starts the previous round's contract and report are
    gone -- and with them the only record of what the coder was actually told. Measured
    2026-11-24: C1c's round was scored against a TASK.md that declared C3a, and nothing on
    disk could prove it afterwards, because the round cache held only the driver's .log.
    Snapshot both, named by item, so every round leaves the contract it dispatched and the
    report it got -- which is what makes a FAIL triageable after the fact instead of a
    guess read out of the acceptance row.
    """
    out: list[Path] = []
    src_dir = Path(handoff)
    for fn in names:
        try:
            src = src_dir / fn
            if src.is_file():
                dst = Path(log_root) / f"{item_id}.{fn}"
                shutil.copy2(src, dst)
                out.append(dst)
        except OSError as e:
            print(f"[phase] trail: could not snapshot {fn} for {item_id}: {e}")
    return out


def result_fragment_path(manifest: str | Path, item_id: str) -> Path:
    """Where a round writes its OWN report: `<manifest dir>/RESULT_<ITEM>.md`."""
    return Path(manifest).parent / f"RESULT_{item_id}.md"


def fold_result_fragment(repo: str | Path, item_id: str, manifest: str | Path,
                         result_name: str = "RESULT.md") -> str:
    """Append the round's report fragment into the canonical record, preserving history.

    WHY THIS EXISTS. `RESULT.md` is ONE shared file per repo, and every round rewrites it,
    so a report survives only if the next round chooses to inherit it -- and inheritance is
    a courtesy, not a mechanism. Measured on the 0.6 slate: root RESULT.md's section order
    is C4a, C1b, C1c, C4b, which is NOT the round order (C1b, C1c, C1d, C2a, C3b, C4a, C4b)
    -- the fingerprint of rounds that preserved their predecessors and rounds that did not.
    C4a's round destroyed C2a's and C3b's sections. C2a's report is readable today only
    because `snapshot_trail` happened to copy the shared file mid-flight; C3b's was never
    written at all, and its red-first evidence is gone for good. Every acceptance check on
    those rounds could pass over a destroyed record, and did.

    So the round does not own the canonical file. It writes a fragment named for itself,
    which it cannot collide with, and the HARNESS appends it. POSTCHECKs keep grepping the
    root file, because this runs after the leg and BEFORE `run_postchecks`.

    Idempotent by content: a fragment already inside the canonical file is not appended
    twice, so a re-run (`--from <ITEM>`) cannot duplicate a report.
    """
    frag = result_fragment_path(manifest, item_id)
    canon = Path(repo) / result_name
    if not frag.is_file():
        return (f"no report fragment at {frag} -- the round wrote the canonical file "
                "directly (legacy) or wrote no report at all")
    try:
        body = frag.read_text(encoding="utf-8").strip()
    except OSError as e:
        return f"fragment {frag} unreadable: {e}"
    if not body:
        return f"fragment {frag} is empty -- nothing to fold"
    prev = ""
    if canon.is_file():
        try:
            prev = canon.read_text(encoding="utf-8")
        except OSError as e:
            return f"canonical {canon} unreadable, refusing to overwrite it: {e}"
        if body in prev:
            return f"fragment already folded into {result_name} (idempotent, not appended)"
    try:
        canon.write_text((prev.rstrip("\n") + "\n\n---\n\n" + body + "\n") if prev
                         else body + "\n", encoding="utf-8")
    except OSError as e:
        return f"could not append into {canon}: {e}"
    n_prev = len(re.findall(r"(?m)^#\s*RESULT\b", prev))
    return (f"folded {frag.name} into {result_name} "
            f"(+{len(body):,} chars; {n_prev} prior section(s) kept)")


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
    ap.add_argument("--empty-seconds", dest="empty_seconds", type=int,
                    default=int(os.environ.get("HETERO_EMPTY_SECONDS", "60")),
                    help="kill a leg whose transcript ENDS on an assistant turn with no content "
                         "blocks, after this many seconds of it staying that way (0 disables). "
                         "This is the 2026-12-04 R4 signature: the model returns an empty "
                         "completion, clite has nothing to act on, and the transcript freezes. "
                         "It is TERMINAL, not slow, so it gets its own short fuse -- the 12 "
                         "minutes that suit the silent livelock cost a whole 2,042s leg here.")
    ap.add_argument("--precheck", choices=["auto", "off"], default="auto",
                    help="for an item with a RECORDED PRIOR ATTEMPT, run its own postchecks "
                         "BEFORE dispatching. All green -> score DONE, dispatch nothing (the "
                         "work is already in the tree; a round here pays ~1h to redo it). "
                         "Some green -> seed the round with the green/red split so it FINISHES "
                         "the item instead of rebuilding it. Items with no history are "
                         "dispatched blind: no prior work exists, so measuring first is pure "
                         "cost. --precheck off restores the old behaviour.")
    ap.add_argument("--no-auto-mark", dest="auto_mark", action="store_false",
                    help="do not write DRIVER: verify into an item the pre-audit found fully "
                         "green. Default writes it: an unmarked landed item is ~1h of redone "
                         "work on every future run, and 6.0h of it on one real night. Never "
                         "writes STATUS: landed (STATUS is tested BEFORE DRIVER, so it scores "
                         "an unmeasured DONE and prints postchecks it never runs).")
    ap.add_argument("--thinking", default="high",
                    choices=["none", "low", "medium", "high", "xhigh"],
                    help="planner reasoning effort")
    ap.add_argument("--xvfb", metavar="DISPLAY", nargs="?", const=":97", default=None,
                    help="start this Xvfb display if it is not up (bare --xvfb means :97) -- "
                         "the visual-check harness needs one")
    ap.set_defaults(commit=True, verify=True, strict=True, auto_mark=True)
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
    # Where this manifest's records land -- derived, so a 0.6 slate writes its TASK.md,
    # RESULT.md, round metrics and ledger into .summaries/0.6 and not into 0.5.
    mdir = manifest_dir_rel(manifest, repo)
    set_phase_dir(mdir)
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
    print(f"[phase] gate={args.check_cmd}\n[phase] jobs={H.jobs_note()}\n"
          f"[phase] commit={'on' if args.commit else 'OFF'}  "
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
            handoff = resolve_handoff_dir(item, repo, cache, mdir)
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
    for _idx, item in enumerate(items):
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

        # ---- pre-dispatch audit: never pay an hour to redo what the tree already has ----
        # The driver used to know only what a round SCORED, never what the tree CONTAINS. So
        # an item that landed by rescue (B3, B5a) or by a committed round (B4a) was still
        # described as a full round, and a relaunch paid ~1 h each to redo it: 6.0 hours of
        # already-finished work on one real night. And an item that is 5/6 built was started
        # from scratch, churning the five parts that were right.
        #
        # So: for an item with a RECORDED PRIOR ATTEMPT, run its own postchecks before
        # dispatching anything.
        #   all green  -> the work is in the tree. Score DONE, dispatch nothing, and (unless
        #                --no-auto-mark) write DRIVER: verify so every future run costs 0.1s.
        #   some green -> seed the round with the green/red split. It finishes the item; it
        #                does not rebuild it.
        #   none green -> dispatch blind, as before.
        # An item with NO history has no prior work in the tree, so measuring it first is
        # pure cost -- that is why the audit is gated on history, not run on everything.
        seed = ""
        if (args.precheck == "auto" and item["postchecks"]
                and (item["ITEM"] in history_items(repo) or halted_dir(repo, item["ITEM"]))):
            print(f"[phase] pre-dispatch audit -- {item['ITEM']} has a recorded prior "
                  f"attempt: running its {len(item['postchecks'])} postchecks, no agent legs.")
            t_pre = time.time()
            pre = run_postchecks(item, repo)
            pre_secs = round(time.time() - t_pre, 1)
            pre_red = [p for p in pre if not p["ok"]]
            pre_green = len(pre) - len(pre_red)
            if not pre_red:
                mark = ""
                if args.auto_mark:
                    wrote, mark = mark_verify(Path(args.manifest), item["ITEM"])
                    mark = (mark + " -- commit it: every later run costs 0.1s, not ~1h") \
                        if wrote else f"[no mark written] {mark}"
                line = (f"{item['ITEM']} PRE-AUDIT: {pre_green}/{len(pre)} postchecks green in "
                        f"{pre_secs}s BEFORE dispatch -- the tree already contains this item. "
                        f"No round dispatched. {mark}")
                row = {"item": item["ITEM"], "title": item["TITLE"], "verdict": "DONE",
                       "tests": "-", "gate": True, "commit": None,
                       "reasons": [f"pre-dispatch audit: {pre_green}/{len(pre)} green, so the "
                                   f"work is already in the tree; dispatching a round here "
                                   f"would pay ~1h to redo committed work"],
                       "secs": pre_secs, "handoff": item["HANDOFF_DIR"], "log": None,
                       "orchestrator_exit": None, "record_seen": False,
                       "coder_input": None, "coder_output": None, "coder_finish": [],
                       "touched": [], "postchecks": pre}
                results.append(row)
                ledger_append(repo, line)
                metrics_append(repo, {**row, "ts": now()})
                print(f"[phase] {line}")
                continue
            seed = seed_text(pre, halted_dir(repo, item["ITEM"]))
            print(f"[phase] PARTIAL {item['ITEM']}: {pre_green}/{len(pre)} green, "
                  f"{len(pre_red)} red in {pre_secs}s -- seeding the round to FINISH it, "
                  f"not rebuild it. Prior attempt preserved at "
                  f"{halted_dir(repo, item['ITEM']) or 'no halted copy'}.")
            ledger_append(repo, f"{item['ITEM']} PRE-AUDIT: PARTIAL "
                                f"{pre_green}/{len(pre)} green before dispatch -- round seeded "
                                f"with the green/red split; the planner may amend SCOPE, may "
                                f"not narrow POSTCHECK/DO_NOT_TOUCH")

        print(f"\n=== {item['ITEM']} -- {item['TITLE']} ===")
        _to = item_timeout(item, args)
        # How many verify rounds can this item actually PAY FOR out of the driver's own
        # wall clock? 1 planner leg + R coder legs + a gate reserve must fit. This is the
        # fix for the arithmetic that killed B2b: the manifest authorized 1 planner + 3
        # coder legs (6 h) and the queue gave the item 3 h, so the round was always going
        # to be SIGKILLed mid-write.
        # LAYER 3: is this item's task ALREADY authored? Promotion is the item-boundary
        # moment. A promoted item pays no planner leg and dispatches with --skip-plan, so
        # the funding math must see it -- and the prefetch that authored it must itself be
        # funded, which is what prefetch_leg_seconds is for.
        _prefetched = pipeline_enabled() and promote_pending(repo, item["ITEM"])
        _remaining = (run_deadline - time.time()) if run_deadline else float("inf")
        _fund = (args.max_rounds if not run_deadline
                 else H.rounds_fundable(_remaining, _to, prefetched=_prefetched))
        _rounds = max(0, min(args.max_rounds, _fund))
        print(f"[phase] per-agent leg timeout: {_to:,}s "
              f"({'the manifest TIMEOUT' if item['TIMEOUT'] else 'default --timeout'}); "
              f"a leg killed mid-round scores no_run_result and its work is discarded")
        if run_deadline:
            print(f"[phase] wall clock left {_remaining:,.0f}s -> funding "
                  f"{H.legs_for_item(_rounds, prefetched=_prefetched)} agent legs "
                  f"({_rounds} verify round(s) of a "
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
        reason = preflight(repo, manifest)
        if reason:
            print(f"[phase] HALT before {item['ITEM']}: {reason}")
            results.append({"item": item["ITEM"], "verdict": "PREFLIGHT", "tests": "-",
                            "gate": None, "commit": None, "reasons": [reason], "secs": 0.0})
            break
        handoff = resolve_handoff_dir(item, repo, cache, mdir)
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
        # Snapshot the item's claim sets BEFORE the round, so the integrity guard can compare
        # them after. The planner may amend the block; it may not shrink its own gate.
        m_before = manifest_sets(Path(args.manifest), item["ITEM"])
        cmd = build_cmd(item, args, repo, handoff,
                        goal_text(item, str(args.manifest), seed), cache,
                        vision_available(item, repo),
                        deadline=run_deadline, max_rounds=_rounds)
        if _prefetched:
            # The task is on disk and identity-checked by promote_pending(); the orch's own
            # task_item_mismatch guard (the C1c-built-C3a guard) runs again on this leg.
            cmd.append("--skip-plan")
        log_path = log_root / f"{item['ITEM']}.log"
        t0 = time.time()
        # LAYER 3: author the NEXT item's task during THIS item's leg. `allow` is the
        # contention rule and it needs the item-1 SEED -- see start_prefetch, which records
        # why the unseeded rule pipelines nothing. The prefetch is a plan-only leg: no
        # baseline, no coder, no gate, no metrics row, and its log is outside the repo. It
        # is bounded by THIS item's deadline so it can never overrun the item boundary.
        _pf = start_prefetch(_idx, items, args, repo, handoff, cache, log_root,
                             allow=(_prefetched or _idx == 0), deadline=run_deadline)
        rc, kill_why = run_stream(cmd, repo, log_path,
                                  deadline=run_deadline,
                                  stall_seconds=args.stall_minutes * 60,
                                  empty_seconds=args.empty_seconds,
                                  label=item["ITEM"])
        join_prefetch(_pf)
        snapshot_trail(log_root, handoff, item["ITEM"])
        # Fold the round's own report fragment into the canonical record BEFORE the
        # postchecks, so a POSTCHECK that greps RESULT.md for this round's token sees it,
        # and so no round can overwrite a predecessor's report: the round writes
        # `RESULT_<ITEM>.md`, the harness appends. See fold_result_fragment.
        fold_note = fold_result_fragment(repo, item["ITEM"], args.manifest)
        print(f"[phase] record: {fold_note}")
        rec = read_new_record(mpath, before)
        posts = run_postchecks(item, repo)
        reasons = verdict_of(rc, rec, posts, mpath)
        # Manifest integrity: the round may amend its own block (widen SCOPE, add a check,
        # raise TIMEOUT, record the repair) -- that is the permission that lets a PARTIAL
        # item be finished instead of rebuilt. It may not shrink its own gate: a removed
        # POSTCHECK or DO_NOT_TOUCH entry widens what can pass, and this is the party being
        # graded. Sets, not text, so a reworded check reads as remove+add and FAILS.
        m_reasons, m_note = manifest_integrity(m_before, manifest_sets(Path(args.manifest),
                                                                       item["ITEM"]))
        reasons = reasons + m_reasons
        print(f"[phase] {item['ITEM']} {m_note}")
        if m_reasons:
            for r in m_reasons:
                print(f"[phase] !! {r}")
        if kill_why:
            # Name the kill. "orchestrator exit 137" alone reads like a crash; the whole
            # point is that the harness chose to stop the leg and knows why.
            reasons.insert(0, kill_why)
        committed = None
        if not reasons and args.commit:
            committed = commit_item(item, repo)
            if not committed["ok"]:
                reasons.append("commit failed: " + committed["why"])
            else:
                # A clean-DONE round landed: mark the manifest DRIVER: verify so it LEAVES
                # the LIVE set the moment it lands. The rescue path (hetero_overnight
                # commit_rescue) already does this; the clean-PASS path did NOT, so every
                # clean-landed item re-seeded the read-claim rot -- D0b landed clean, stayed
                # live, quoted a file the sprint grew, and BLOCKED the healthcheck.
                try:
                    mark_verify(Path(args.manifest), item["ITEM"])
                except Exception as e:
                    print(f"[phase] mark_verify({item['ITEM']}) after DONE commit failed: {e}")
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
               "touched": acc.get("touched"), "postchecks": posts,
               # The layer split's handover cost, measured per leg. See LEG_DOWNTIME: the
               # split's only downside is the reload at a handover, and it can only be
               # traded against one-model-per-card if the number is in the record.
               "server_downtime": {k: round(float(v), 1) for k, v in LEG_DOWNTIME.items()}}
        results.append(row)
        line = (f"{item['ITEM']} {row['verdict']}: tests {row['tests']}, gate {row['gate']}, "
                f"commit {row['commit'] or '-'}, {row['secs']}s"
                + (f", server downtime {LEG_DOWNTIME.get('total', 0):.0f}s "
                   f"(planner {LEG_DOWNTIME.get('planner', 0):.0f}s / "
                   f"coder {LEG_DOWNTIME.get('coder', 0):.0f}s)" if LEG_DOWNTIME else "")
                + (f" -- {'; '.join(reasons)[:180]}" if reasons else ""))
        ledger_append(repo, line)
        metrics_append(repo, {**row, "ts": now()})
        print(f"[phase] {line}")
        if reasons:
            if not args.continue_on_fail:
                print(f"[phase] HALT after {item['ITEM']} -- the tree is left exactly as the "
                      f"round left it, for inspection. Resume with --from {item['ITEM']}")
                break
            dirty = unexplained_dirt(repo)
            if dirty:
                print("[phase] HALT: --continue-on-fail will not start the next item with a "
                      "dirty tree -- commit, revert, or inspect first")
                print(f"[phase]        unexplained dirt: {', '.join(dirty[:8])}"
                      + (" ..." if len(dirty) > 8 else ""))
                break

    print("\n" + summary_table(results))
    print(f"[phase] logs:   {log_root}")
    print(f"[phase] ledger: {phase_dir(repo) / PHASE_LEDGER_FILE}")
    line, rc = phase_footer(items, results)
    print(f"[phase] {line}")
    return rc


if __name__ == "__main__":
    sys.exit(main())

