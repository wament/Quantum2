#!/usr/bin/env python3
"""Heterogeneous Cline orchestration: a vision-capable Planner directs a text-only Coder.

Roles (both are local Strata servers; see hetero_setup.py / hetero_healthcheck.py)

  Planner : GPU0, localhost:8080, "swift-1.5-iq3_s"
            n_ctx 262144, VISION (mmproj). Runs plan mode (-p): reads, reasons, screenshots,
            decides. Writes the handoff. Edits no source.
  Coder   : GPU1, localhost:8787, "qwen3.8-flash-next-coder-iq1_m"
            n_ctx 131072 (--kv q4_0 --kv-resident 32768), text only. Runs act mode: edits
            files, builds, runs tests. (The live number comes from the server's /props via
            hetero_phase.coder_window(); this line is prose, so trust the healthcheck.)

Why two isolated config dirs
  Cline's -P/-m are run-level overrides and there is no per-agent model switch inside one CLI
  run, so each role gets its OWN config dir (`--config` + `--data-dir`) pinning it to exactly
  one endpoint. Note the provider KEY must be a registered provider id ("openai-native"), not
  a label -- that is what made the previous version answer "Unknown or disabled provider".

The communication medium is MARKDOWN, in the HANDOFF DIR -- hetero_lib.handoff_dir(),
  default .summaries/0.5, repointed per run by --handoff-dir / HETERO_HANDOFF_DIR.
  Every path below is RELATIVE TO THE REPO ROOT, which is how hetero_metrics compares
  git porcelain output.
  handoff_prompt.md / ideas_handoff_prompt.md   the standing brief (you author these)
  CONTEXT.md  NEXT_STEPS.md  IDEAS.md           ledger: planner reads, coder must not
  TASK.md     planner -> coder    the ONE chunk to do, self-contained
  RESULT.md   coder -> planner    what landed, test delta, what is still red
  EVIDENCE.md planner's vision findings + screenshot paths
  LEDGER.md   append-only round log

Why file-based and not model-to-model: the handoff stays inspectable, resumable, and auditable.
Context is no longer the binding constraint (the coder's window is read LIVE off the server --
it has moved 8192 -> 32768 -> 65536 -> 131072, and CODER_RULES quotes the live number now), so
the planner's job is SELECTION rather than pure compression: TASK.md carries the decision, the
constraints and the acceptance test, and leaves the coder room to read the source itself.

Usage
  ./hetero_healthcheck.py && ./hetero_orch.py "Fix B9: Logger flush on summary overlay"
  ./hetero_orch.py "Build idea #7" --brief ideas_handoff_prompt.md --verify
  ./hetero_orch.py "Fix the mojibake in U13" --vision tools/visual_check/check_u3_u11.py
  ./hetero_orch.py "..." --workers 2 --verify --check-cmd "cmake --build build -j$(nproc) && ctest --test-dir build -j$(nproc)"

The --check-cmd DEFAULT sizes its -j counts itself (hetero_lib.build_jobs()/test_jobs(): the
smaller of cores and free RAM, overridable with HETERO_BUILD_JOBS / HETERO_TEST_JOBS), so you
rarely need to write the gate at all.

Keep --workers at 1 (default). The coder is ONE server on a GPU that is already ~95% full;
N concurrent coders means N request streams against that one card.
"""
from __future__ import annotations

import argparse
import json
import os
import re
import signal
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor, as_completed
from datetime import datetime, timezone
from pathlib import Path

import hetero_lib as H
import hetero_metrics as M
import hetero_sched as S

# Resolve the cline binary once, and put ~/.local/bin on PATH so a non-login shell works too.
_CLINE_BIN = H.bootstrap_path()

# A round runs many minutes per agent. When stdout is a pipe (nohup, tee, a CI step) Python
# block-buffers print(), so the operator sees nothing at all until the process exits -- which
# reads exactly like a hang. Line-buffer so progress streams live.
try:
    sys.stdout.reconfigure(line_buffering=True)
    sys.stderr.reconfigure(line_buffering=True)
except Exception:  # noqa: BLE001 - very old Python; progress is just buffered again
    pass

# The handoff dir is RESOLVED, never spelled here: hetero_lib.handoff_dir() is the single
# source of truth, and --handoff-dir / HETERO_HANDOFF_DIR repoints it per run (see main(),
# which rebinds it via set_handoff_dir() BEFORE the first M.baseline() call). It stays a
# repo-relative STRING because every path hetero_metrics compares is repo-relative.
HANDOFF_DIR = H.handoff_dir()


def set_handoff_dir(d: str) -> None:
    """Rebind the module-level dir that planner(), coder() and ledger() build paths from.

    Also republishes it in the environment, because hetero_lib.handoff_path() -- the single
    source of truth every handoff path now goes through -- reads the env at call time. A
    module global that can drift from the env is how a round ends up writing TASK.md into
    one directory while measuring another.
    """
    global HANDOFF_DIR
    HANDOFF_DIR = str(d)
    os.environ["HETERO_HANDOFF_DIR"] = str(d)

TASK_FILE = "TASK.md"
RESULT_FILE = "RESULT.md"
EVIDENCE_FILE = "EVIDENCE.md"
LEDGER_FILE = "LEDGER.md"

# The coder runs --max-context 65536 and Cline's system prompt costs ~4831, leaving ~60.7k.
# TASK.md is capped well below that: a big task file crowds out the source files the coder
# must read, and every token in it is re-sent on every iteration.
TASK_TOKEN_BUDGET = 6000
# Cap on the build/test log handed to the coder for a fix round, in characters. Raised from
# 3500 alongside the context increase: at 8192 n_ctx a 3.5k-char extract was all the room
# there was; at 65536 a bigger extract is affordable and far more useful.
LOG_CHAR_BUDGET = 12000

# The outer wall on ONE leg. clite's `--timeout` bounds a REQUEST, not the run --
# hetero_phase.py:607 says so out loud -- so a leg whose iterations each finish inside the
# per-request ceiling has NO ceiling at all. Measured 2026-11-22: a phase-0.6 planning leg
# ran 3 h 17 m and 130 tool calls and wrote ZERO bytes, context 89k/262k, GPU busy,
# iterations advancing -- not livelocked, just unbounded. A leg that is not writing is a leg
# to STOP, not a leg to watch. Override with HETERO_LEG_WALL_SECONDS; 0 disables the wall.
#
# THE CONSTANT IS A FLOOR, NOT A CEILING -- and it must never sit below the per-agent budget
# the manifest funds. Measured 2026-11-26, C2b: the manifest states TIMEOUT 5400 (the planner
# raised it 4800 -> 5400), hetero_phase.item_timeout() passes it as this leg's budget, and
# hetero_phase.py:744-753 documents that number as the PER-AGENT budget in words ("The
# orchestrator's default is 1800s -- 30 minutes per agent leg ... A round's budget has to come
# from the round, so the manifest states it"). Both leg call sites (:441 planner, :499 coder)
# pass timeout= and NO wall=, so the 2700 constant governed: the coder was killed at 2,700 s
# of a funded 5,400 s leg -- `LEG HIT ITS 2700s WALL (rc 124)`, 655,377 chars harvested,
# finish=no_run_result. The work was COMPLETE: postchecks 5/5 GREEN, gate True, tests 680->686,
# 6 source files landed. It scored FAIL on `coder_finished_clean` (no_run_result) and
# `scope_complete` (RESULT.md never written because the leg died writing it) and had to be
# RESCUED by hand at 5751d58. That is the B1a defect (killed at the 30-minute mark, work
# complete, thrown away) arriving through a SECOND door: the item_timeout cure raised the
# inner timeout and this outer wall silently kept the old ceiling under it. A wall that
# contradicts the funded budget does not protect the round, it cancels it.
#
# The raised wall adds NO exposure: the driver's wall clock bounds the round, and the launch
# arithmetic already funds 2 legs x 5400 + 900 gate reserve + 900 kill margin = 12,600 s
# (hetero_launch.sh:16-17). An explicit HETERO_LEG_WALL_SECONDS is honoured EXACTLY --
# including 0, which disables the wall -- so the operator can still clamp a leg hard.
_LEG_WALL_ENV = os.environ.get("HETERO_LEG_WALL_SECONDS")
LEG_WALL_SECONDS = int(_LEG_WALL_ENV or "2700")


def leg_wall_for(timeout: int) -> int:
    """The outer wall for ONE leg, given the per-agent budget the round funds for it.

    Default: the constant as a FLOOR, raised to the leg's own stated budget, so a manifest
    that funds 5,400 s for a leg is not killed at 2,700. Explicit env override wins
    verbatim (0 disables), because that is what an operator reaching for the knob means.
    """
    if _LEG_WALL_ENV is not None:
        return LEG_WALL_SECONDS
    try:
        return max(LEG_WALL_SECONDS, int(timeout or 0))
    except (TypeError, ValueError):
        return LEG_WALL_SECONDS



def wall_run(cmd: list, wall: int, cwd: str | None = None) -> subprocess.CompletedProcess:
    """Run `cmd` under an outer WALL, and RETURN (never raise) when the wall bites.

    rc 124 with the partial stdout preserved. Returning matters: the caller's tree
    preservation, metrics append and reporting all have to run on a walled leg, and the
    transcript is the harvest -- the leg's own text is where its plan lives, and re-running
    the research to get it back costs hours (measured: 3 h 17 m, 130 tool calls, 0 bytes).
    `wall <= 0` disables the wall (the pre-fix behaviour, kept reachable and tested).

    THE WALL KILLS THE WHOLE GROUP, NOT THE CHILD. `subprocess.run(timeout=)` SIGKILLs the
    direct child, and a leg's direct child is a launcher whose own children are the ones
    holding the GPU: control (ff) caught `sleep` surviving the death of the `sh -c` that
    spawned it, which is trap 29 in new code -- the stop script learned the same lesson the
    hard way, that a `clite` leg is a session leader in its own group and a signal aimed at
    the parent misses every tool child under it. So: `start_new_session=True`, then
    `killpg` on the wall.
    """
    if wall <= 0:
        return subprocess.run(cmd, text=True, capture_output=True, cwd=cwd)
    # Popen has no capture_output (that is a subprocess.run arg); the two PIPEs are the
    # equivalent, and communicate() below is what keeps them from deadlocking.
    proc = subprocess.Popen(cmd, text=True, stdout=subprocess.PIPE,
                            stderr=subprocess.PIPE, cwd=cwd, start_new_session=True)
    try:
        out, err = proc.communicate(timeout=wall)
        return subprocess.CompletedProcess(cmd, proc.returncode, out, err)
    except subprocess.TimeoutExpired:
        try:
            os.killpg(os.getpgid(proc.pid), signal.SIGKILL)
        except (ProcessLookupError, PermissionError, OSError):
            proc.kill()
        out, err = proc.communicate()
        if isinstance(out, bytes):
            out = out.decode("utf-8", "replace")
        if isinstance(err, bytes):
            err = err.decode("utf-8", "replace")
        print(f"[orchestrator] LEG HIT ITS {wall}s WALL (rc 124, group killed). clite's "
              f"--timeout bounds a request, not the run, so an unbounded leg can research "
              f"forever without writing. Harvest this leg's transcript before retrying: "
              f"{len(out or ''):,} chars captured.")
        return subprocess.CompletedProcess(cmd, 124, out, err)


def _run(role_config: str, model: str, provider: str, prompt: str, cwd: str,
         plan: bool = False, system: str | None = None, thinking: str | None = None,
         timeout: int = 1800, retries: int = 6, wall: int | None = None):
    """One `clite` run, pinned to a role's own config dir.

    `--auto-approve true` is NOT optional: in a non-TTY (piped) session Cline refuses every
    tool with "requires approval in a TTY session", so a run with the default approval
    setting aborts on its very first read_file. Read-only behaviour comes from `-p`, never
    from withholding approval.
    """
    cmd = [_CLINE_BIN or "clite",
           "--config", H.locate_settings_dir(role_config),
           "--data-dir", H.data_dir_for(role_config),
           "-c", cwd,
           "-P", provider, "-m", model,
           "--json", "--auto-approve", "true",
           "--retries", str(retries), "--timeout", str(timeout)]
    if plan:
        cmd.append("-p")
    if thinking:
        cmd += ["--thinking", thinking]
    if system:
        cmd += ["-s", system]
    cmd.append(prompt)
    # `wall=None` means "the caller stated a per-agent budget, no wall of its own" -- which is
    # BOTH leg call sites (:441 planner, :499 coder). Derive it from that budget; see
    # leg_wall_for for the C2b measurement that makes the constant a floor, not a ceiling.
    return wall_run(cmd, leg_wall_for(timeout) if wall is None else wall, cwd=cwd)


def parse_run_result(stdout: str) -> str | None:
    """Extract the final assistant reply from Cline's newline-delimited JSON (--json)."""
    last = None
    for raw in stdout.splitlines():
        line = raw.strip()
        if line.startswith("data:"):
            line = line[len("data:"):].strip()
        if not line:
            continue
        try:
            msg = json.loads(line)
        except json.JSONDecodeError:
            continue
        if isinstance(msg, dict) and msg.get("type") == "run_result":
            last = (msg.get("text") or "").strip()
    return last


def run_status(stdout: str) -> tuple[str, dict]:
    """Return (finishReason, usage) from the last run_result line, for loop diagnostics."""
    for raw in reversed(stdout.splitlines()):
        line = raw.strip()
        try:
            msg = json.loads(line)
        except json.JSONDecodeError:
            continue
        if isinstance(msg, dict) and msg.get("type") == "run_result":
            return msg.get("finishReason") or "?", msg.get("usage") or {}
    return "no_run_result", {}


def looks_like_context_overflow(stdout: str, stderr: str) -> bool:
    blob = (stdout + stderr).lower()
    return "exceeds the context" in blob or "context window" in blob


def normalize_task_text(text: str) -> tuple[str, int]:
    """Return (TASK.md body, chars of preamble stripped).

    The planner model habitually NARRATES before it answers. The TASK.md on disk when this
    was written opens with 667 characters of "I have everything I need. Verified state: ..."
    ahead of its own `# TASK:` heading. planner() wrote that text verbatim, and main()'s
    dispatch guard demands the plan start with '#', so four good rounds were logged in
    LEDGER.md as "planner produced no usable TASK.md" and the coder never ran -- the planner
    had in fact succeeded. Cut at the first line-level markdown heading (and unwrap a single
    outer code fence, which models also emit), so the handoff is exactly the markdown.

    Returns the text unchanged when there is no heading at all: that is a genuinely empty
    plan, and the guard is supposed to fire on it.
    """
    body = text.strip()
    fence = re.match(r"(?s)^```[a-zA-Z0-9_-]*[ \t]*\n(.*)\n[ \t]*```[ \t]*$", body)
    if fence:
        body = fence.group(1).strip()
    head = re.search(r"(?m)^[ \t]{0,3}#{1,6}[ \t]+\S", body)
    if not head:
        return body, 0
    return body[head.start():].strip(), head.start()


def trim_log(text: str, budget: int = LOG_CHAR_BUDGET) -> str:
    """Shrink a build/test log so it cannot crowd out the coder's working set.

    Keeps the lines that actually explain a failure (error/FAILED/Assertion/capture) plus the
    tail, in original order, capped at `budget` characters. The old code pasted
    `proc.stdout + proc.stderr` whole -- for a 452-test ctest run that is tens of thousands of
    tokens, and strata answers HTTP 400 before the coder sees anything. The budget is now
    generous (12k chars) because the coder's window is 65536, not 8192.
    """
    lines = text.splitlines()
    keep = set()
    pattern = re.compile(
        r"(error|failed|FAILED|Assertion|assert|fatal:|undefined reference|capture:|"
        r"Test #|ctest|No test matches|Segmentation|core dumped)", re.I)
    for i, ln in enumerate(lines):
        if pattern.search(ln):
            keep.add(i)
    for i in range(max(0, len(lines) - 25), len(lines)):
        keep.add(i)
    out = "\n".join(lines[i] for i in sorted(keep))
    if len(out) > budget:
        out = out[:budget] + f"\n... [truncated {len(out) - budget} chars; re-run the failing target alone]"
    return out

PLANNER_RULES = (
    "You are the PLANNER: the reasoning + vision model. The CODER is a separate, text-only "
    "model with a {coder_window}-token window that will read exactly ONE file first, "
    "{task_rel}. It has ~{coder_room} usable tokens: enough to read the source files it is "
    "pointed at, NOT enough to absorb the project ledger. Your job is SELECTION: decide what "
    "matters, put that in TASK.md, and let the coder read the code itself.\n\n"
    "You are in a read-only role: do NOT create, edit, delete or move any file, and do not run "
    "any build. Emit your answer as your final message text only.\n\n"
    "Your final message's FIRST character must be '#'. Its first line is exactly "
    "\"# TASK: <one line>\". The orchestrator dispatches your message verbatim to the coder and "
    "refuses anything that does not open with a heading, so ANY preamble -- \"I have everything "
    "I need\", a status recap, a restatement of this brief, a list of what you verified -- costs "
    "the entire round. Put the state you verified INSIDE the template below (under '## Do "
    "exactly' and '## Acceptance'), never in front of it.\n\n"
    "Read, in this order: {brief_rel} (the standing brief for this round), then the §11 status "
    "tracker and §5 decision list in CONTEXT.md, then the matching section of NEXT_STEPS.md. "
    "Target the specific defect with line ranges; never quote the ledger wholesale.\n\n"
    "Output ONLY the complete contents of TASK.md, in exactly this template:\n\n"
    "# TASK: <one line>\n"
    "## Files in scope\n- <paths the coder may touch; everything else is off-limits>\n"
    "## Read first\n- <path> lines <a-b> -- <why, one clause>\n"
    "- <the COMPLETE reading list for the coder, with line ranges. The coder reads NOTHING "
    "outside this list, so it must cover every file the work needs, and nothing it does not. "
    "Budget it under {read_budget_tokens} tokens (~{read_budget_chars} chars) of ranged "
    "reading: the coder has ~{coder_room} usable and re-sends every byte on every iteration. "
    "That cap is a project rule, not a fraction of the window -- a bigger window does not fix "
    "a reading round, it enlarges it (PHASE_A.md rule 1). For feature work cite ONE file under "
    ".summaries/0.5/ideas/ plus _rules.md, never .summaries/0.4/IDEAS.md.>\n"
    "## Do exactly\n1. Write the failing test FIRST and confirm it is red (name the test id).\n"
    "2. <the minimal change>\n3. <re-run the full suite>\n"
    "## Acceptance\n- <the observable, checkable outcome>\n"
    "## Guardrails\n- <the constraints from the brief that bind THIS task, restated>\n"
    "## Do NOT touch\n- <specific files/functions>\n"
    "## Carry over\n- <anything the next round must know, one line each>\n"
)

CODER_RULES = (
    "You are the CODER: a text-only model with a {coder_window} token window, ~{coder_room} "
    "usable after Cline's own 4,831-token prompt. That window is re-sent on EVERY iteration, "
    "so a file you read once costs you again on every later step. Read {task_rel} and do "
    "exactly that chunk.\n\n"
    "YOUR READING IS THE BUDGET, NOT THE TASK. The first A1 round opened 28 files, read "
    "863,170 tokens, wrote 5,784, and changed ZERO files in 24 minutes. Reading is not "
    "progress; a file on disk is. Rules:\n"
    "  1. Read ONLY the files named in TASK.md, at the line ranges it gives. Anything not "
    "named is off-limits -- the planner already read the long documents and selected for you.\n"
    "  2. Read a file, then EDIT it. Do not survey the tree first. Never open the same file "
    "twice when one ranged read would have covered it.\n"
    "  3. NEVER dump a whole file, and NEVER run `grep -n '' <file> | sed -n 'A,Bp'` -- that "
    "pattern cost 5-8k tokens a shot, five times, in the round that failed. Use `grep -n "
    "<pattern> <file>` for a few lines, or read_files with start_line/end_line.\n"
    "  4. NEVER open these, at any size: .summaries/0.4/CONTEXT.md (~75.4k tokens, the request "
    "dies with HTTP 400), .summaries/0.4/IDEAS.md (~34.4k), .summaries/0.5/NEXT_STEPS.md "
    "(~7.7k -- and it is the PLANNER's document, not yours: the planner already read it and "
    "selected for you), .summaries/0.5/context_concise.md (~12.1k), .summaries/0.5/PHASE_A.md "
    "(~8.9k), .summaries/0.5/handoff_prompt.md (~6.9k), .summaries/0.5/ORCHESTRATION.md "
    "(~6.7k). Any one of them spends most of your room before you write a line.\n"
    "  4b. NEVER open generated build output -- anything under build/, and especially "
    "`build/*_tests.cmake` (ctest's discovered test list). One round opened it WHOLE for "
    "233,389 chars = ~58,347 tokens, 13% of its entire read, to learn test names it can get "
    "from `ctest --test-dir build -N | grep -c 'Test *#'` in one line of output.\n"
    "  4c. NEVER read a big ENGINE source file WHOLE -- src/Game.cpp (~115k tok), "
    "src/GameRenderer.cpp (~115k), src/StatsDashboard.cpp (~92k), src/InputHandler.cpp "
    "(~91k), include/Game.hpp (~74k). Each is more than HALF your window on its own. Read "
    "them BY RANGE ONLY: `grep -n '<the exact symbol you need>' <file>` then read +/-40 "
    "lines around the hit. The D6a round opened Game.cpp + InputHandler.cpp + Game.hpp whole "
    "(108% of the window), livelocked, and died `finish=error` mid-fix with a build failure "
    "left unfixed. A drill that REUSES the engine must read the engine's SEAM -- the function "
    "signatures it calls, from the HEADER's declarations by range -- not the engine's .cpp. "
    "The manifest's READ_BUDGET lists these files as BY RANGE ONLY / NEVER open whole; that "
    "is not a suggestion, it is the difference between a round that lands and one that dies.\n"
    "  5. For feature work, TASK.md names ONE file under .summaries/0.5/ideas/ (1.4k-6.5k "
    "tokens) plus _rules.md. Read those, never the 0.4 archive.\n"
    "  6. If you catch yourself reading instead of editing, stop and make the next call an "
    "edit.\n"
    "  7. NEVER read a full test log. Redirect, then read only the verdict lines:\n"
    "     `cmake --build build -j{build_jobs} > /tmp/b.log 2>&1; tail -20 /tmp/b.log`\n"
    "     `ctest --test-dir build -j{test_jobs} --output-on-failure > /tmp/t.log 2>&1; grep -E "
    "'Failed|tests passed' /tmp/t.log`\n"
    "     Use the -j numbers above: they are sized to this box's cores AND its free RAM, so a\n"
    "     full-core build does not tip the box into swap (a leg that swaps runs slow, and a slow\n"
    "     leg hits its wall-clock deadline and is killed).\n"
    "     A measured round spent 27,973 tokens -- 96% of its entire read -- re-reading a "
    "109,298-character ctest log that ended in 461/461. The log is not the answer; the "
    "failing test names are.\n"
    "  8. NEVER mutate git. No `git commit`, `add`, `checkout`, `reset`, `restore`, "
    "`stash`, `amend` or `push` -- not even to clean up a file you made dirty. The DRIVER "
    "commits a round it has measured. A1a's coder committed its own work, and that "
    "blinded the measurement: `touched` is computed from `git status`, so the commit "
    "deleted the round's five real edits from the list the scope checks read, and the "
    "round was scored on the two files it wrote afterwards. Leave the tree dirty; a dirty "
    "tree is the evidence.\n"
    "  9. NEVER write TASK.md, and NEVER run the harness: no `hetero_phase.py`, no "
    "`hetero_orch.py`, no nested round, at any scope, with any flag. TASK.md is the work "
    "order YOU are executing -- overwriting it destroys the contract the acceptance layer "
    "parses, and a round that already finished its work then scores as a failure. A1b's "
    "coder wrote a one-line TASK.md to satisfy a DONE_WHEN smoke proof, ran a nested "
    "round, hit the driver's clean-tree preflight (a running round's tree is dirty by "
    "construction, so that nested round could NEVER pass), and burned 77k characters "
    "reading harness Python to debug an inevitable failure. If a DONE_WHEN asks you to "
    "prove something by running the harness, RUN NOTHING: record the proof in RESULT.md "
    "and name the command the operator should run.\n"
    "  10. NEVER call ask_question. NOBODY IS READING. This run is headless, and Cline "
    "auto-answers with the FIRST option, verbatim, every time. The B2b coder asked three "
    "questions and took three first options; one of them was a self-contradictory option it "
    "had written itself (\"Give enterReplayFork a defaulted ... parameter... no: instead add "
    "a public setRecordedShoesForTest() seam\"), and a load-bearing architectural decision -- "
    "how the mode obtains a ShoeRecord -- was made by a coin flip, mid-code, silently. "
    "Decide, write the decision and its reason into RESULT.md, and keep moving: the standing "
    "brief already requires open decisions to be answered in the opening report BEFORE the "
    "code, and a question you cannot ask is a decision you must record, not skip.\n"
    "  11. NEVER copy a document out of the repo in order to read it. `git show HEAD:path > "
    "/tmp/x.md`, `cp big.md /tmp/`, `sed -n '1,$p' big.md > /tmp/x` spend EXACTLY the window "
    "the original costs, and the read audit charges you for the copy anyway -- a copy is not a "
    "loophole, it is a SECOND READ of the same bytes. The B6b coder wrote `git show "
    "HEAD:.summaries/0.4/IDEAS.md > /tmp/ideas_head.md` to get around rule 4's ban on opening "
    "that file, read the copy whole, and was billed 150,363 chars for it on top of the 153,350 "
    "it had already spent on the file itself: 75,928 tokens, 31% of its entire read, on one "
    "document it had been told twice not to open. It scored FAIL on `read_budget` with every "
    "postcheck green, and the queue preserved work it had already finished. If a task needs a "
    "bounded edit inside a big file, `grep -n '<the exact line you must edit>' <file>` and "
    "read +/-25 lines around the hit -- that is the whole cost, and it is what the manifest's "
    "READ_BUDGET already told you to do.\n\n"
    "When done, write {result_rel} containing: what you changed (file:line), the test count "
    "before and after, the exact command you ran and its exit code, and anything still red. "
    "If you could not finish, say so plainly in RESULT.md rather than stopping silently -- a "
    "round that changes nothing and says nothing is scored as a failure, and a round that "
    "changes nothing and explains why is a usable result."
)


def _est_tokens(text: str) -> int:
    return len(text) // 4


def planner(role_config: str, task: str, provider: str, model: str, cwd: str,
            brief: str, evidence: list[str], thinking: str, timeout: int,
            task_out: str | None = None) -> tuple[str, dict]:
    """Reasoning model on GPU0: read the ledger + screenshots, emit the TASK.md body.

    Runs in ACT mode on purpose. Plan mode refuses read_file in a non-TTY session, which is
    exactly the failure the previous version hit; the read-only guarantee is carried by the
    prompt, and the orchestrator -- not the model -- writes TASK.md.

    `task_out` redirects WHERE that write lands. Default None keeps the live handoff
    TASK.md. A prefetch leg must pass a staging path: TASK.md is one shared file, and
    authoring item N+1's task straight into it would yank the contract out from under the
    coder of item N that is reading it at that moment.
    """
    handoff = Path(cwd) / HANDOFF_DIR
    handoff.mkdir(parents=True, exist_ok=True)
    task_rel = H.handoff_path(TASK_FILE)
    brief_rel = H.handoff_path(brief)

    ev_block = ""
    if evidence:
        ev_block = ("\nScreenshots you MUST look at before deciding (use read_files on each; "
                    "you have vision, the coder does not):\n"
                    + "".join(f"  - {p}\n" for p in evidence)
                    + "Record what they show in your answer under ## Evidence, one line per "
                      "screenshot, so the coder inherits the finding as text (it cannot see images).\n")

    # The LIVE window, not a constant -- the same fix already applied to CODER_RULES at :395.
    # PLANNER_RULES hard-coded "65,536-token window / ~60.7k usable", so the planner was told
    # the coder has HALF the room it has (the server serves 131,072 / 126,241) and sized its
    # `## Read first` list against a window this box stopped running weeks ago. The planner's
    # entire job is SELECTION: a planner lied to about the coder's fuel under-buys the read,
    # and `read_budget` only scores the overspend AFTER the round has spent it.
    room = int(os.environ.get("HETERO_CODER_ROOM") or H.CODER_HEADROOM)
    n_ctx = int(os.environ.get("HETERO_CODER_N_CTX") or (room + H.CLINE_BASELINE_TOKENS))
    # The reading cap is the project's own (PHASE_B.md rule 1: "<= 25k tokens at any window
    # size"), DERIVED from the live room so it cannot go stale the way the constant did:
    # room//5 reproduces the historical 12,000-token figure at the old 60.7k window and
    # lands on the 25,000 cap at the live one.
    read_tokens = min(25_000, room // 5)
    prompt = (PLANNER_RULES.format(task_rel=task_rel, brief_rel=brief_rel,
                                   coder_window=f"{n_ctx:,}", coder_room=f"{room:,}",
                                   read_budget_tokens=f"{read_tokens:,}",
                                   read_budget_chars=f"{read_tokens * 4 // 1000}k")
              + ev_block
              + f"\n\nOPERATOR TASK: {task}\n")
    t_leg = time.time()
    # LAYER 1: snapshot isolation. The planner leg reads the tree and writes nothing that
    # the harness keeps -- TASK.md is written by THIS function from the leg's stdout, into
    # `handoff`, which is built from the LIVE cwd below. So the leg can run in a copy of the
    # tree, and with HETERO_SNAPSHOT=1 it does: the reads come from a consistent snapshot,
    # any write the model makes against the prompt's instruction lands in the copy and is
    # thrown away, and the tree the coder is editing is untouchable from here.
    #
    # That last sentence is the real reason to want this. planner() runs in ACT mode on
    # purpose (see the docstring: plan mode refuses read_file in a non-TTY), with
    # --auto-approve true, so today the read-only guarantee is a PARAGRAPH IN A PROMPT. A
    # snapshot makes it a property of the filesystem.
    #
    # OFF by default. The context manager degrades to the live cwd when the copy cannot be
    # made, so a leg is never lost to a temp-dir problem. The coder leg is NOT snapshotted:
    # it is the writer, and its whole job is to change the tree.
    with S.isolated_cwd(cwd, tag="planner") as leg_cwd:
        out = _run(role_config, model, provider, prompt, leg_cwd, plan=False,
                   thinking=thinking, timeout=timeout)
    secs = round(time.time() - t_leg, 1)

    text = parse_run_result(out.stdout) or ""
    finish, usage = run_status(out.stdout)
    if not text:
        print(f"[planner] NO run_result text (finish={finish})")
        print(f"          stderr: {out.stderr.strip()[:400]}")
        return "", {"finish": finish, "secs": secs, "input": usage.get("inputTokens"),
                    "output": usage.get("outputTokens")}

    body, preamble = normalize_task_text(text)
    if preamble:
        print(f"[planner] stripped {preamble} chars of narration ahead of the first heading "
              f"(the model recaps before it answers; only the markdown is the handoff)")
    task_path = Path(task_out) if task_out else handoff / TASK_FILE
    task_path.parent.mkdir(parents=True, exist_ok=True)
    task_path.write_text(body + "\n", encoding="utf-8")
    est = _est_tokens(body)
    print(f"[planner] wrote {task_path} ({len(body)} chars, ~{est} tokens, "
          f"input={usage.get('inputTokens')} finish={finish})")
    if est > TASK_TOKEN_BUDGET:
        print(f"[planner] WARNING: TASK.md is ~{est} tokens, over the {TASK_TOKEN_BUDGET} "
              f"budget. The coder has ~{H.CODER_HEADROOM} usable tokens, so this is not fatal "
              f"-- but every TASK.md token is re-sent on every iteration and crowds out the "
              f"source files it must read. Tighten it if the coder starts thrashing.")
    return body, {"finish": finish, "secs": secs,
                  "input": usage.get("inputTokens"), "output": usage.get("outputTokens"),
                  "chars": len(body), "est_tokens": est,
                  "over_budget": est > TASK_TOKEN_BUDGET,
                  "preamble_stripped": preamble}


def coder(role_config: str, provider: str, model: str, cwd: str, extra: str = "",
           timeout: int = 1800, thinking: str | None = "low") -> tuple[str, str, dict]:
    """Text-only coder on GPU1: implement TASK.md, report into RESULT.md.

    `thinking` defaults to "low" and is NOT cosmetic. The coder leg used to inherit strata's
    uncapped default, and the first A1 round's last leg spent all 2,564 tokens of its
    remaining window thinking and answered nothing -- Cline still reported finish=completed,
    so the round's own metrics said "1 leg(s): completed" over a silent death. Reasoning
    belongs on the planner (262k window); the coder is a 1-bit model doing mechanical edits.
    """
    task_rel = H.handoff_path(TASK_FILE)
    result_rel = H.handoff_path(RESULT_FILE)
    # The LIVE window, not a constant. hetero_phase exports HETERO_CODER_ROOM from the
    # server before it launches this process. CODER_RULES used to hard-code "65,536 /
    # ~60.7k usable", and the B2b coder ran a 106,332-token prompt while its own
    # instructions described a window 45k tokens smaller -- a model cannot budget a window
    # it is lied to about, and `read_budget` only scores the overspend after the round.
    room = int(os.environ.get("HETERO_CODER_ROOM") or H.CODER_HEADROOM)
    n_ctx = int(os.environ.get("HETERO_CODER_N_CTX") or (room + H.CLINE_BASELINE_TOKENS))
    prompt = CODER_RULES.format(task_rel=task_rel, result_rel=result_rel,
                                coder_window=f"{n_ctx:,}", coder_room=f"{room:,}",
                                build_jobs=H.build_jobs(), test_jobs=H.test_jobs())
    if extra:
        prompt += "\n\n" + extra
    t_leg = time.time()
    out = _run(role_config, model, provider, prompt, cwd, plan=False, timeout=timeout,
               thinking=thinking)
    secs = round(time.time() - t_leg, 1)
    text = parse_run_result(out.stdout) or ""
    finish, usage = run_status(out.stdout)
    if not text:
        if looks_like_context_overflow(out.stdout, out.stderr):
            print(f"[coder] CONTEXT OVERFLOW -- the task did not fit in {H.CODER_N_CTX} tokens. "
                  f"Shrink TASK.md / read smaller line ranges, or raise --max-context on "
                  f"{H.CODER_URL}.")
        else:
            print(f"[coder] NO run_result text (finish={finish}); stderr: {out.stderr.strip()[:300]}")
    print(f"[coder] finished (finish={finish}, input={usage.get('inputTokens')}, "
          f"output={usage.get('outputTokens')})")
    return text, finish, {"finish": finish, "secs": secs,
                          "input": usage.get("inputTokens"),
                          "output": usage.get("outputTokens")}



def split_plan_chunks(plan_text: str, n: int) -> list[str]:
    """Split TASK.md on explicit '## Chunk N' headings the planner emits.

    The old splitter cut at the first (n-1) headings of ANY kind, so a plan containing
    '## Guardrails' produced chunks that overlapped and that dropped the guardrails from all
    but the first worker. Splitting on an explicit marker makes disjointness a contract the
    planner can satisfy, and returns the whole plan when the marker is absent (n <= 1).
    """
    if n <= 1:
        return [plan_text.strip()]
    heads = re.findall(r"(?m)^##\s*Chunk\b[^\n]*$", plan_text)
    if len(heads) < 2:
        return [plan_text.strip()]
    blocks = re.split(r"(?m)^##\s*Chunk\b[^\n]*$", plan_text)
    chunks = [b.strip() for b in blocks[1:] if b.strip()]
    return chunks[:n] or [plan_text.strip()]


def vision_capture(script: str, cwd: str, timeout: int = 600) -> list[str]:
    """Run a screen-check script headless and return the screenshots it just produced.

    The planner has vision and the coder does not, so every piece of on-screen evidence is
    gathered HERE and forwarded as text inside TASK.md. The 0.4 brief is explicit that a
    screenshot says WHAT is broken, not WHY -- so the planner converts pixels into a
    falsifiable instruction the coder can act on.
    """
    root = Path(cwd) / "tools" / "visual_check"
    before: dict[Path, float] = {}
    if root.exists():
        for p in root.rglob("*.png"):
            before[p] = p.stat().st_mtime
    print(f"[vision] running {script}")
    proc = subprocess.run(script, shell=True, cwd=cwd, text=True,
                          capture_output=True, timeout=timeout)
    print(f"[vision] exit={proc.returncode}")
    if proc.returncode != 0:
        tail = (proc.stdout + proc.stderr).strip().splitlines()[-12:]
        print("[vision] " + "\n[vision] ".join(tail))

    fresh: list[Path] = []
    if root.exists():
        for p in root.rglob("*.png"):
            if p.stat().st_mtime > before.get(p, 0):
                fresh.append(p)
    fresh.sort(key=lambda p: p.stat().st_mtime)
    if not fresh:
        print("[vision] no new screenshots found under tools/visual_check/ -- the planner "
              "will proceed on the ledger alone.")
    for p in fresh:
        print(f"[vision]   {p.relative_to(Path(cwd))}")
    return [str(p) for p in fresh]


def verify_loop(role_config: str, check_cmd: str, provider: str, model: str, cwd: str,
                max_rounds: int, timeout: int, thinking: str | None = "low",
                deadline: float | None = None) -> tuple[bool, str, int, float]:
    """Run the gate; on failure hand the coder a TRIMMED log and let it fix, bounded.

    The previous version pasted `proc.stdout + proc.stderr` into the prompt. A 452-test ctest
    run is tens of thousands of characters -- far past the coder's ceiling at the time -- so
    every verify round died with HTTP 400 and the loop reported a meaningless FAILED.

    `deadline` is the driver's own wall clock, handed down. The loop refuses to START a coder
    leg it cannot pay for: a leg cut off mid-write leaves the tree dirty, and that is exactly
    how the 2026-11-20 night ended -- 1 planner + 3 coder legs authorized (6 h) inside a 3 h
    kill, so the last leg was always going to be beheaded in the middle of a patch.
    """
    ok, last, rnd, t_leg = False, "", 0, time.time()
    for rnd in range(1, max_rounds + 1):
        proc = subprocess.run(check_cmd, shell=True, cwd=cwd, text=True, capture_output=True)
        print(f"[verify] round {rnd}: exit={proc.returncode}")
        if proc.returncode == 0:
            ok = True
            break
        if deadline and time.time() + timeout + H.GATE_RESERVE_SECONDS > deadline:
            left = deadline - time.time()
            print(f"[verify] round {rnd}: NOT STARTED -- {left:,.0f}s to the deadline cannot "
                  f"fund a coder leg at {timeout:,}s + {H.GATE_RESERVE_SECONDS}s gate. "
                  f"Stopping the loop with the gate RED: the work that landed is preserved "
                  f"for inspection, and no leg is started that would be killed mid-write.")
            break
        trimmed = trim_log(proc.stdout + "\n" + proc.stderr)
        print(f"[verify] round {rnd}: handing {len(trimmed)} chars of failure log to the coder")
        extra = (f"The gate command failed:\n```\n{check_cmd}\n```\n"
                 f"Failure extract (the full log is too large for your window -- re-run the "
                 f"single failing test yourself to see more):\n```\n{trimmed}\n```\n"
                 f"Fix ONLY these failures. Do not refactor, do not touch files outside the "
                 f"ones named above, and append what you did to {RESULT_FILE}.")
        last, _fin, _meta = coder(role_config, provider, model, cwd, extra=extra,
                                  timeout=timeout, thinking=thinking)
    return ok, last, rnd, round(time.time() - t_leg, 1)


def ledger(cwd: str, line: str) -> None:
    """Append one dated line to the round log (the durable half of the handoff)."""
    path = Path(cwd) / H.handoff_path(LEDGER_FILE)
    path.parent.mkdir(parents=True, exist_ok=True)
    stamp = datetime.now(timezone.utc).strftime("%Y-%m-%d %H:%MZ")
    with path.open("a", encoding="utf-8") as fh:
        fh.write(f"- {stamp} {line}\n")


def task_item_mismatch(task: str, plan: str) -> tuple[str, str] | None:
    """(dispatched_item, task_md_declared_item) when they DISAGREE, else None.

    `task` is the OPERATOR TASK hetero_phase.py builds from the manifest, shaped
    `C1c - TITLE -- ...`; the item id is its first token, so it is measured from the
    manifest rather than transcribed. `plan` is TASK.md's text, whose first heading is
    `# TASK: C3a -- ...`.

    Returns None when either side is unparseable: a manual `hetero_orch.py 'some prose'`
    run has no item id, and blocking it would be a gate that fires on nothing.
    """
    want = re.match(r"^\s*([A-Z]\d*[a-z]?)\s*[-:]", task or "")
    got = re.match(r"^\s*#\s*TASK[:\s]+([A-Z]\d*[a-z]?)", (plan or "").strip())
    if want and got and want.group(1) != got.group(1):
        return (want.group(1), got.group(1))
    return None


def main() -> int:
    ap = argparse.ArgumentParser(
        description="Heterogeneous Cline orchestrator: vision Planner -> text-only Coder, "
                    f"handing off through markdown in {H.handoff_dir()}/ (the default; "
                    "see --handoff-dir).")
    ap.add_argument("task", help="the round's goal, handed to the planner")
    ap.add_argument("--repo", default=".", help="working directory (default: cwd)")
    ap.add_argument("--handoff-dir", dest="handoff_dir", default=None, metavar="DIR",
                    help=f"the handoff directory, RELATIVE TO THE REPO ROOT -- every path "
                         f"hetero_metrics compares (git porcelain output, ALWAYS_ALLOWED, "
                         f"the read audit) is repo-relative, so an absolute path here "
                         f"breaks the comparison rather than fixing it. Default: "
                         f"{H.handoff_dir()} (also honoured via HETERO_HANDOFF_DIR)")
    ap.add_argument("--brief", default="handoff_prompt.md",
                    help=f"standing brief in {H.handoff_dir()}/ (defect default; use "
                         "ideas_handoff_prompt.md for a feature round)")
    ap.add_argument("--vision", metavar="SCRIPT", default=None,
                    help="run this screen-check script first, then feed its screenshots to the "
                         "planner (the coder cannot see images)")
    ap.add_argument("--planner-config", default=os.environ.get("HETERO_PLANNER_CONFIG", H.PLANNER_DIR))
    ap.add_argument("--coder-config", default=os.environ.get("HETERO_WORKER_CONFIG", H.CODER_DIR))
    ap.add_argument("--provider", default=os.environ.get("HETERO_PLANNER_PROVIDER", H.PLANNER_KEY),
                    help="planner provider KEY; must be a registered id, i.e. openai-native")
    ap.add_argument("--model", default=os.environ.get("HETERO_PLANNER_MODEL", H.SEED_PLANNER_ID))
    ap.add_argument("--provider-coder", dest="provider_coder",
                    default=os.environ.get("HETERO_WORKER_PROVIDER", H.CODER_KEY))
    ap.add_argument("--model-coder", dest="model_coder",
                    default=os.environ.get("HETERO_WORKER_MODEL", H.SEED_WORKER_ID))
    ap.add_argument("--thinking", default="high",
                    choices=["none", "low", "medium", "high", "xhigh"],
                    help="reasoning effort for the planner (default high)")
    ap.add_argument("--thinking-coder", dest="thinking_coder", default="low",
                    choices=["none", "low", "medium", "high", "xhigh"],
                    help="reasoning effort for the CODER (default low). The coder inherits "
                         "strata's thinking budget from the server config; an uncapped default "
                         "is what let a coder leg think itself out of the window and report "
                         "finish=completed while answering nothing")
    ap.add_argument("--workers", type=int, default=1,
                    help="concurrent coders. Keep 1: one server on a GPU already ~95%% full. "
                         ">1 needs '## Chunk N' headings in TASK.md")
    ap.add_argument("--skip-plan", action="store_true",
                    help="dispatch the TASK.md already on disk (edit it by hand, then resume)")
    # LAYER 3 (pipelining). --plan-only is the mirror of --skip-plan: --skip-plan runs the
    # coder and trusts the task on disk, --plan-only authors the task and stops. Together
    # they let the driver author item N+1's task DURING item N's coder leg and then dispatch
    # it with --skip-plan, with no change to the baseline, the gate, the verify loop, the
    # scope parser or the metrics row -- by the time the real leg runs, TASK.md is the
    # normal single file and nothing knows pipelining happened.
    ap.add_argument("--plan-only", dest="plan_only", action="store_true",
                    help="author TASK.md and stop: no baseline, no coder leg, no gate, no "
                         "metrics row. This is a prefetch leg for a LATER item.")
    ap.add_argument("--task-out", dest="task_out", default=None, metavar="PATH",
                    help="where to write the authored task (default: the handoff TASK.md). "
                         "A prefetch MUST use this: TASK.md is one shared path, and writing "
                         "it directly overwrites the file the CURRENT item's coder is "
                         "reading. Stage to TASK_<ITEM>.pending.md and let the driver "
                         "promote it at the item boundary.")
    ap.add_argument("--force", action="store_true", help="dispatch even if TASK.md looks unusable")
    ap.add_argument("--verify", action="store_true", help="run the gate and loop-fix failures")
    ap.add_argument("--check-cmd",
                    default=(f"cmake --build build -j{H.build_jobs()} && "
                             f"ctest --test-dir build -j{H.test_jobs()} --output-on-failure"),
                    help="command whose exit code gates the round. The -j counts are computed "
                         "from cores AND free RAM (hetero_lib.build_jobs/test_jobs); this "
                         "default used to be `-j4` with a SERIAL ctest, which left most of a "
                         "32-thread box idle. Override with HETERO_BUILD_JOBS / HETERO_TEST_JOBS")
    ap.add_argument("--max-rounds", type=int, default=3, help="max verify/fix rounds")
    ap.add_argument("--timeout", type=int, default=1800, help="per-agent timeout in seconds")
    ap.add_argument("--deadline-epoch", type=int, default=0,
                    help="epoch seconds this round must be finished inside -- the DRIVER's "
                         "own wall clock, handed down. The verify loop refuses to start a "
                         "coder leg it cannot pay for, so a leg is never cut off mid-write "
                         "and left dirty. NOTE: clite's own --timeout bounds a REQUEST, not "
                         "the run: the 2026-11-20 coder leg was handed --timeout 5400 and "
                         "ran 2h15m.")
    ap.add_argument("--build-dir", default=None,
                    help="where to count tests; default: parsed out of --check-cmd, so the "
                         "count is measured in the tree the gate actually gates on")
    ap.add_argument("--no-metrics", dest="no_metrics", action="store_true",
                    help=f"skip appending this round to {H.handoff_dir()}/METRICS.jsonl")
    ap.add_argument("--strict", action="store_true",
                    help="make a failed acceptance check change the exit code, not just the "
                         "LEDGER line. Off by default: the gate stays the authority, so "
                         "enabling measurement cannot by itself break a CI chain")
    args = ap.parse_args()

    if _CLINE_BIN is None:
        print("[orchestrator] clite not found. Run ./hetero_setup.py, or set CLINE_BIN.")
        return 2

    repo = Path(args.repo).resolve()
    repo.mkdir(parents=True, exist_ok=True)

    # Resolve the handoff dir ONCE, here, and propagate it to every consumer before the
    # first measurement: the environment (hetero_lib.handoff_dir() reads it at call time,
    # so hetero_metrics' own import-time default and any later subprocess agree) and the
    # module-level rebinding that planner(), coder() and ledger() build paths from. The
    # path is RELATIVE TO THE REPO ROOT -- that is the address hetero_metrics compares
    # git porcelain output against, and normalising it to absolute would break that.
    handoff_rel = args.handoff_dir or H.handoff_dir()
    os.environ["HETERO_HANDOFF_DIR"] = handoff_rel
    set_handoff_dir(handoff_rel)
    M.set_handoff_dir(handoff_rel)

    handoff = repo / HANDOFF_DIR
    handoff.mkdir(parents=True, exist_ok=True)

    if not (handoff / args.brief).exists():
        print(f"[orchestrator] brief not found: {handoff / args.brief}")
        print(f"               Pass --brief <file> that exists in {HANDOFF_DIR}/,"
              " or point --handoff-dir at the directory that holds the brief.")
        return 2

    t0 = time.time()
    ledger(repo, f"round start: {args.task!r}")

    # 1. Vision: the planner looks at the screen; the coder never will.
    evidence: list[str] = []
    if args.vision:
        evidence = vision_capture(args.vision, str(repo), timeout=min(args.timeout, 900))

    # 2. Plan: compress the ledger + evidence into one small TASK.md.
    planner_meta: dict = {"skipped": True}
    if args.skip_plan:
        task_path = handoff / TASK_FILE
        plan = task_path.read_text(encoding="utf-8") if task_path.exists() else ""
        print(f"[planner] --skip-plan: using the TASK.md on disk ({len(plan)} chars)")
    else:
        plan, planner_meta = planner(args.planner_config, args.task, args.provider,
                                     args.model, str(repo), args.brief, evidence,
                                     args.thinking, args.timeout, args.task_out)

    # The guard below demands a heading, and the planner narrates before it emits one. Cut
    # the narration first: this is what made four good rounds abort with "planner produced no
    # usable TASK.md" while a complete, well-formed TASK.md sat on disk. Applies to
    # --skip-plan too, so a TASK.md edited by hand (or written by an older run) also clears.
    plan, preamble = normalize_task_text(plan)
    if preamble:
        task_path = handoff / TASK_FILE
        task_path.write_text(plan + "\n", encoding="utf-8")
        print(f"[orchestrator] TASK.md re-written from its first heading "
              f"({preamble} chars of preamble dropped); dispatching the markdown only")

    if not args.force and (len(plan.strip()) < 120 or not plan.strip().startswith("#")):
        print("[orchestrator] Planner produced no usable TASK.md -- refusing to dispatch a coder.")
        print("               Likely causes: clite not on PATH, wrong -P/-m, server down, or a")
        print("               context overflow. Diagnose with ./hetero_healthcheck.py, then")
        print("               re-run with --force (or --skip-plan after editing TASK.md).")
        ledger(repo, "round aborted: planner produced no usable TASK.md")
        return 2

    # 2b. THE TASK MUST BE THIS ITEM'S TASK. `task_md_intact` proves nobody CHANGED TASK.md
    #     after the baseline; it proves nothing about WHOSE task it is. Measured 2026-11-24:
    #     C1c was dispatched twice, and the acceptance row printed
    #     `task_md_intact ... fingerprint 4888062e608b unchanged since baseline` -- green --
    #     while TASK.md on disk opened with `# TASK: C3a`. The coder faithfully built C3a
    #     (its RESULT.md is titled "# RESULT: C3a", the diff comments say "(C3a)"), touched
    #     src/GameRenderer.cpp which is in C1c's DO_NOT_TOUCH, and C1c scored FAIL on
    #     scope_complete + do_not_touch_clean + read_budget (157,840 tok = 125% of the
    #     coder window). Two hours of GPU burned, an item scored against the wrong contract,
    #     and a tree left dirty that then PREFLIGHT-halted C2a/C2b/C2c. A fingerprint
    #     equality check over a shared, overwritten handoff file is not an identity check.
    #     The item id is the first token of the OPERATOR TASK (`C1c - TITLE -- ...`), which
    #     hetero_phase.py builds from the manifest, so it is measured, not transcribed.
    _mm = task_item_mismatch(args.task, plan)
    if _mm:
        _w, _g = _mm
        print(f"[orchestrator] REFUSING TO DISPATCH: the item is {_w} but TASK.md declares "
              f"{_g}.")
        print("               TASK.md is one shared file that every round overwrites; a "
              "matching fingerprint\n               only proves it was not changed SINCE THE "
              "BASELINE -- and the baseline is taken\n               after the planner leg. A "
              "stale TASK.md from an earlier round passes it green,\n               which is "
              "exactly how C1c built C3a (see the comment above).")
        print("               Diagnose the planner leg with: python3 hetero/lib/hetero_trace.py planner "
              "--tools")
        ledger(repo, f"round aborted: TASK.md declares {_g}, the dispatched item is {_w}")
        return 2
    if re.match(r"^\s*[A-Z]\d*[a-z]?\s*[-:]", args.task or "") and not re.match(
            r"^\s*#\s*TASK[:\s]+[A-Z]\d*[a-z]?", plan.strip()):
        print("[orchestrator] NOTE: TASK.md has no `# TASK: <id>` heading, so its item "
              "identity cannot be checked.")

    # 2c. --plan-only: the task is authored and IDENTITY-CHECKED, and that is the whole job.
    #     Returning HERE is what makes a prefetch safe: the baseline, the gate, the coder
    #     leg, the verify loop and the metrics append all belong to the item that OWNS this
    #     task, and running them for the prefetch would double-count the item and dirty the
    #     tree the coder of the current item is working in.
    #
    #     Note that the identity guard above runs BEFORE this return. That is not incidental:
    #     it is the C1c-built-C3a guard, and it is what stops a prefetched task for R2 from
    #     being promoted if it actually declares R1 -- the exact failure a shared TASK.md
    #     produces, caught at authoring time rather than two hours of GPU later.
    if args.plan_only:
        print(f"[orchestrator] --plan-only: task authored ({len(plan)} chars), identity "
              "checked; no baseline, no coder leg, no gate, no metrics row")
        ledger(repo, "plan-only leg: a task was authored for a later item")
        return 0

    # 3. Baseline. Snapshot the tree BEFORE the coder touches it: every acceptance number
    #    below is a delta against this, which is what turns "one file changed" from a claim
    #    in RESULT.md into a measurement. The build dir is read out of --check-cmd, because
    #    counting tests in a tree the gate does not gate on is how a round "passes" at 458
    #    while the suite that ran had 461.
    build_dir = args.build_dir or M.build_dir_from_cmd(args.check_cmd)
    watch, _partial = M.not_touch_from_task(plan)
    # Hash the in-scope literals into the SAME baseline snapshot as the do-not-touch list.
    # `scope_complete` has to prove a declared file's CONTENT moved, and the porcelain set
    # difference cannot do that for a target that was already dirty when the round started --
    # a further edit to a pre-dirty file never enters the touched set, so the round would be
    # scored as having skipped a file it really did write.
    scope_lit, _scope_glob, _scope_nd = M.scope_required(str(repo), plan)
    # Baseline the contract from the FILE, not from the string planner() returned: acceptance
    # re-reads the file, and any difference between what was written and what is returned
    # (the appended newline, a preamble strip) would read as the coder rewriting its own work
    # order. Same artifact on both sides, so `task_md_intact` can only fire on a real rewrite.
    _task_disk = handoff / TASK_FILE
    try:
        task_contract = _task_disk.read_text(encoding="utf-8")
    except OSError:
        task_contract = plan
    base = M.baseline(str(repo), build_dir, watch=sorted(set(watch) | set(scope_lit)),
                      task_md=task_contract)
    print(f"[metrics] baseline: {base.get('tests')} tests in '{build_dir}', "
          f"{len(base['porcelain'])} pre-dirty path(s), md5 {str(base.get('md5'))[:12]}..., "
          f"{len(base['watch'])} path(s) hashed for the do-not-touch + in-scope checks "
          f"({len(scope_lit)} in-scope file(s) must be delivered)")

    # 4. Dispatch. Chunks must be disjoint by file; the planner marks them '## Chunk N'.
    chunks = split_plan_chunks(plan, args.workers)
    n_active = min(len(chunks), max(1, args.workers))
    print(f"[orchestrator] {len(chunks)} chunk(s) -> {n_active} coder(s)")

    def _one(i: int, chunk: str) -> tuple[int, str, dict]:
        extra = "" if len(chunks) == 1 else (
            f"You are coder {i} of {len(chunks)} in the same tree. Do ONLY this chunk and "
            f"touch ONLY the files it names:\n=== CHUNK {i} ===\n{chunk}\n=== END ===")
        text, _fin, meta = coder(args.coder_config, args.provider_coder, args.model_coder,
                                 str(repo), extra=extra, timeout=args.timeout)
        meta["coder"] = i
        return i, text, meta

    coder_t0 = time.time()
    with ThreadPoolExecutor(max_workers=n_active) as pool:
        futs = [pool.submit(_one, i + 1, c) for i, c in enumerate(chunks)]
        results = sorted(f.result() for f in as_completed(futs))
    coder_metas = [r[2] for r in results]
    coder_secs = round(time.time() - coder_t0, 1)

    # 5. Gate.
    gate = {"requested": bool(args.verify), "passed": True, "rounds": 0,
            "check_cmd": args.check_cmd}
    if args.verify:
        ok, _last, rounds, gate_secs = verify_loop(
            args.coder_config, args.check_cmd, args.provider_coder, args.model_coder,
            str(repo), args.max_rounds, args.timeout, args.thinking_coder,
            deadline=(float(args.deadline_epoch) if args.deadline_epoch else None))
        gate.update({"passed": ok, "rounds": rounds, "secs": gate_secs})
        print(f"[orchestrator] verification {'PASSED' if ok else 'FAILED'} "
              f"after <= {args.max_rounds} round(s)")
    else:
        print("[orchestrator] skipped verify (--verify to enable)")

    # 6. Measure the round. The plan on disk is the contract, so the scope and the
    #    do-not-touch list are read from it, not from what the coder says it did.
    task_path = handoff / TASK_FILE
    task_md = task_path.read_text(encoding="utf-8") if task_path.exists() else plan
    reads = M.audit_reads(args.coder_config, coder_t0, repo=str(repo))
    coder_summary = {"legs": coder_metas, "secs": coder_secs,
                     "input": sum(int(m.get("input") or 0) for m in coder_metas),
                     "output": sum(int(m.get("output") or 0) for m in coder_metas)}
    acc = M.acceptance(str(repo), base, task_md, build_dir, gate, reads, coder=coder_summary)

    for c in acc["checks"]:
        print(f"[acceptance] {'ok  ' if c['ok'] else 'FAIL'} {c['name']:<23} {c['detail']}"
              + ("" if c["hard"] else "  (soft)"))
    print(f"[acceptance] >> {'PASS' if acc['ok'] else 'FAIL'} | touched by this round: "
          f"{', '.join(acc['touched']) or 'nothing'}")
    for f in reads["forbidden"]:
        print(f"[reads] {f['severity'].upper()}: {f['file']} <- {f['evidence'][:110]}")

    record = {
        "ts": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "secs": round(time.time() - t0, 1), "task": args.task, "brief": args.brief,
        "workers": args.workers, "skip_plan": bool(args.skip_plan),
        "thinking": args.thinking, "strict": bool(args.strict),
        "models": {"planner": args.model, "coder": args.model_coder},
        "planner": planner_meta,
        "coder": coder_summary,
        "gate": gate,
        "reads": {k: v for k, v in reads.items() if k != "forbidden"},
        "forbidden_reads": reads["forbidden"],
        "acceptance": acc,
    }
    if not args.no_metrics:
        print(f"[metrics] appended {M.write_metrics(str(repo), record)}")
    ledger(repo, M.summary_line(acc))
    ledger(repo, f"round {'PASSED' if gate['passed'] else 'FAILED'}: {args.task!r} "
                 f"({len(results)} coder(s), {int(time.time() - t0)}s)")

    if args.verify:
        return 0 if (gate["passed"] and (acc["ok"] or not args.strict)) else 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
