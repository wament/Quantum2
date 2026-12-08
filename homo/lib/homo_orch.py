#!/usr/bin/env python3
"""HOMO orchestrator: hetero's two-role framework virtualized onto ONE model.

Pipeline (mirrors hetero_orch, single endpoint throughout):

    probe :1234 -> measure window -> write role config
      -> PLANNER leg (fresh clite session, [[role:planner]] prompt)
      -> normalize + guard the plan into TASK.md
      -> CODER leg(s) (fresh clite sessions, [[role:coder]] prompt)
      -> acceptance checks -> METRICS.jsonl -> LEDGER

Role identity is a PROMPT BUNDLE, nothing else. Both legs hit the same model on
the same port with the same provider id; what differs is homo_orch.PLANNER_RULES
vs CODER_RULES and the [[role:*]] marker line each leg's prompt opens with. No
conversation memory crosses roles: every leg is a new clite session assembling
context from disk artifacts (brief, TASK.md, ledger), which is exactly hetero's
fresh-context-pull property -- kept structural here by construction.

Window numbers quoted inside role prompts are MEASURED at round start via
homo_lib.live_window() and injected through str.format; the templates contain no
hard-coded context sizes (selftest control S5 enforces that).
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
from datetime import datetime, timezone
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import homo_lib as L  # noqa: E402
import homo_metrics as M  # noqa: E402

try:
    sys.stdout.reconfigure(line_buffering=True)
except Exception:  # noqa: BLE001
    pass


def _now() -> str:
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
# --------------------------------------------------------------- role bundles

PLANNER_RULES = (
    "[[role:planner]]\n"
    "You are the PLANNER leg of HOMO, a single-model orchestration. The CODER leg is the SAME\n"
    "model and the SAME weights as you -- the only difference between the roles is this prompt.\n"
    "There is no shared conversation memory: every leg starts fresh from what is on disk, so any\n"
    "decision of yours that is not written into TASK.md does not exist for the coder.\n"
    "\n"
    "The CODER leg runs with a {coder_window}-token window and roughly {coder_room} usable tokens\n"
    "after Cline's own system prompt, re-sent on EVERY one of its iterations. Your job is SELECTION:\n"
    "decide what matters, put exactly that in TASK.md, and let the coder read the source itself.\n"
    "\n"
    "You are in a READ-ONLY role: do NOT create, edit, delete or move any file, and run no build.\n"
    "Emit your answer as final message text only -- the orchestrator, not you, writes TASK.md.\n"
    "\n"
    "Your final message's FIRST character must be '#'. Its first line is exactly\n"
    "\"# TASK: <one line>\". Do NOT preface it with \"Here is ...\", a code fence, or any prose:\n"
    "the orchestrator strips leading chatter, but every stray token risks tripping its guards.\n"
    "\n"
    "Read in this order, ranged where possible: {brief_rel}; then the ledger files named there;\n"
    "then only the source TASK.md must name. Never quote a document wholesale into your answer.\n"
    "Budget all reading under {read_budget_tokens} tokens (~{read_budget_chars} chars) of ranged reads.\n"
    "\n"
    "Output ONLY the complete contents of TASK.md, in exactly this template:\n"
    "\n"
    "# TASK: <one line>\n"
    "## Files in scope\n"
    "- <path>: <what must change or be verified>\n"
    "## Read first\n"
    "- <path> lines <a>-<b>: <why, one clause>\n"
    "## Do exactly\n"
    "- <numbered steps; each step names the file and the edit>\n"
    "## Acceptance\n"
    "- <checkable criterion per step; the harness scores these>\n"
    "## Guardrails\n"
    "- <invariants that must not break>\n"
    "## Do NOT touch\n"
    "- <path or glob>: <why it is off limits>\n"
    "## Carry over\n"
    "- <open questions / deferred items from the brief, if any>\n"
)

CODER_RULES = (
    "[[role:coder]]\n"
    "You are the CODER leg of HOMO, a single-model orchestration. The PLANNER leg is the SAME\n"
    "model as you; it ran first, read the long documents and selected for you. Your window is\n"
    "{coder_window} tokens, ~{coder_room} usable after Cline's own prompt, re-sent on EVERY\n"
    "iteration. Read {task_rel} and do exactly that chunk.\n"
    "\n"
    "YOUR READING IS THE BUDGET, NOT THE TASK. Rules:\n"
    "  1. Read ONLY the files named in TASK.md, at the line ranges it gives. A file not named is\n"
    "     off limits unless a named file points you at it.\n"
    "  2. Read a file, then EDIT it. If two consecutive reads touch the same concern, stop reading\n"
    "     and make the edit.\n"
    "  3. NEVER dump a whole file into context; use grep -n <pattern> or ranged reads.\n"
    "  4. NEVER open generated build output (build/, *_tests.cmake, logs). Get test names with\n"
    "     `ctest --test-dir {build_dir} -N`, never by reading the generator's files.\n"
    "  5. Redirect long command output to a file and read only verdict lines; use -j{build_jobs}\n"
    "     for compiles and -j{test_jobs} for ctest.\n"
    "  6. NEVER mutate git (no add/commit/checkout/stash/reset/clean). Leave the tree dirty --\n"
    "     a dirty tree is the evidence the harness scores.\n"
    "  7. NEVER write TASK.md and NEVER run the orchestrator nested (no homo_orch.py, no\n"
    "     hetero_phase.py): you are one leg, not the pipeline.\n"
    "  8. NEVER call ask_question. NOBODY IS READING IN REAL TIME -- decide, record the decision\n"
    "     in {result_rel}, and keep moving.\n"
    "\n"
    "When done, write {result_rel} containing: what you changed (file:line), test count before/after,\n"
    "the exact commands you ran with their exit codes, and anything still red. Then stop.\n"
)
# --------------------------------------------------------------- run plumbing

TASK_FILE = "TASK.md"
RESULT_FILE = "RESULT.md"
LEDGER_FILE = "LEDGER.md"

# TASK.md cap in tokens. hetero used 6000 against a ~60.7k room; homo's live room is
# ~195k (measured 2026-12-08), but the cap stays a PROJECT rule, not a fraction of
# the window -- a bigger window does not fix a reading round, it enlarges it. Override:
TASK_TOKEN_BUDGET = int(os.environ.get("HOMO_TASK_TOKEN_BUDGET", "6000"))
LOG_CHAR_BUDGET = int(os.environ.get("HOMO_LOG_CHAR_BUDGET", "12000"))

_LEG_WALL_ENV = os.environ.get("HOMO_LEG_WALL_SECONDS")
LEG_WALL_SECONDS = int(_LEG_WALL_ENV or "2700")

_CLINE_BIN: str | None = None


def leg_wall_for(timeout: int) -> int:
    """Outer wall for ONE leg given its funded per-agent budget (ported from hetero).

    The constant is a FLOOR, not a ceiling: a round that funds 5400 s per leg must not
    be killed at 2700 (hetero's C2b scar -- work complete, thrown away). Explicit env
    override wins verbatim, including 0 which disables the wall.
    """
    if _LEG_WALL_ENV is not None:
        return LEG_WALL_SECONDS
    try:
        return max(LEG_WALL_SECONDS, int(timeout or 0))
    except (TypeError, ValueError):
        return LEG_WALL_SECONDS


def wall_run(cmd: list, wall: int, cwd: str | None = None) -> subprocess.CompletedProcess:
    """Run `cmd` under an outer WALL and RETURN (never raise) when it bites.

    rc 124 with partial stdout preserved -- the transcript is the harvest. The wall kills
    the whole PROCESS GROUP (start_new_session + killpg), because a clite leg's tool
    children outlive a signal aimed at the direct child (hetero trap 29). wall <= 0 disables.
    """
    if wall <= 0:
        return subprocess.run(cmd, text=True, capture_output=True, cwd=cwd)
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
              f"--timeout bounds a request, not the run. Harvest this leg's transcript: "
              f"{len(out or ''):,} chars captured.", flush=True)
        return subprocess.CompletedProcess(cmd, 124, out, err)


def _run(role_config: str, model: str, provider: str, prompt: str, cwd: str,
         plan: bool = False, system: str | None = None, thinking: str | None = None,
         timeout: int = 1800, retries: int = 6, wall: int | None = None):
    """One `clite` run against the SINGLE homo endpoint.

    Both roles pass the same provider/model; role identity lives in `prompt` (the
    [[role:*]] marker is its first line). `--auto-approve true` is NOT optional: a
    non-TTY session refuses every tool without it. Read-only behaviour comes from the
    prompt + snapshot isolation, never from withholding approval.
    """
    cmd = [_CLINE_BIN or "clite",
           "--config", str(L.locate_settings_dir(role_config)),
           "--data-dir", str(L.data_dir_for(role_config)),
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
    """(finishReason, usage) from the last run_result line; ('no_run_result', {}) when absent."""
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


def _est_tokens(text: str) -> int:
    return len(text) // 4
def normalize_task_text(text: str) -> tuple[str, int]:
    """Return (TASK.md body, chars of preamble stripped). Ported from hetero verbatim in spirit.

    The planner model habitually NARRATES before it answers ("I have everything I need...").
    Cut at the first line-level markdown heading and unwrap a single outer code fence, so the
    handoff is exactly the markdown. Returns text unchanged when there is no heading at all:
    that is a genuinely empty plan, and main()'s guard is supposed to fire on it.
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
    """Shrink a build/test log so it cannot crowd out the coder's working set (ported from hetero).

    Keeps failure-explaining lines plus the tail, in original order, capped at `budget` chars.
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
        # Keep BOTH ends: failure lines usually sit at the tail of a ctest/build log, and
        # head-only truncation would drop exactly what explains them (selftest S4).
        head = out[: budget // 2]
        tail = out[-(budget - len(head)):] if budget > len(head) else ""
        out = head + f"\n... [truncated {len(out) - len(head) - len(tail)} chars; re-run the failing target alone]\n" + tail
    return out


_ITEM_ID = re.compile(r"\b([A-Z]\d+[a-z]?)\b")


def item_ids(text: str) -> list[str]:
    """Queue-item ids (C1c, B2a, ...) mentioned in a text, order-preserving and de-duplicated."""
    seen = set()
    out = []
    for m in _ITEM_ID.finditer(text or ""):
        if m.group(1) not in seen:
            seen.add(m.group(1))
            out.append(m.group(1))
    return out


def task_item_mismatch(plan_text: str, expect: str | None) -> bool:
    """True when the plan's own '# TASK:' heading names a DIFFERENT item than expected.

    hetero's C1c-vs-C3a scar: a prefetch leg authored item N+1's TASK.md into the shared
    handoff file while item N's coder was reading it, and the round scored against the wrong
    contract. v1 homo has no manifest queue, so `expect` comes from --expect-item; when None
    or unparseable this returns False (no claim to check).
    """
    if not expect:
        return False
    head = re.search(r"(?m)^#[ \t]+TASK:[^\n]*", plan_text or "")
    scope = head.group(0) if head else (plan_text or "").splitlines()[0] if plan_text else ""
    ids = item_ids(scope)
    return bool(ids) and expect not in ids


def split_plan_chunks(plan_text: str, n: int) -> list[str]:
    """Split TASK.md on explicit '## Chunk N' headings (ported from hetero).

    Disjointness is a contract the planner can satisfy; returns the whole plan when the
    marker is absent or n <= 1.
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
    """Run a screen-check script headless and return the screenshots it produced.

    The served homo variant is type vlm (measured 2026-12-08), so vision MAY work through
    clite -- unproven until a smoke leg confirms it. Until then, on-screen evidence is
    gathered HERE and forwarded as text inside the planner prompt; the planner converts
    pixels into falsifiable instructions (hetero's property, kept).
    """
    if not script:
        return []
    root = Path(cwd) / "tools" / "visual_check"
    cand = Path(script) if os.path.isabs(script) else root / script
    if not cand.exists():
        print(f"[vision] capture script {cand} not found; skipping", flush=True)
        return []
    try:
        r = subprocess.run([str(cand)], cwd=cwd, text=True, capture_output=True, timeout=timeout)
        if r.returncode != 0:
            print(f"[vision] capture script exited {r.returncode}: {(r.stderr or '').strip()[:200]}", flush=True)
    except Exception as exc:  # noqa: BLE001
        print(f"[vision] capture failed ({exc}); continuing without screenshots", flush=True)
        return []
    shots = sorted(str(p) for p in root.glob("*.png")) if root.is_dir() else []
    print(f"[vision] {len(shots)} screenshot(s) captured", flush=True)
    return shots


def ledger_append(repo: str, line: str) -> None:
    """Append one markdown line to <handoff>/LEDGER.md (the round's durable memory)."""
    p = Path(L.handoff_path(LEDGER_FILE))
    if not p.is_absolute():
        p = Path(repo) / p
    p.parent.mkdir(parents=True, exist_ok=True)
    with open(p, "a", encoding="utf-8") as fh:
        fh.write(line.rstrip() + "\n")
# --------------------------------------------------------------- the two legs

def planner(role_config: str, task: str, provider: str, model: str, cwd: str,
            brief: str | None = None, evidence: list[str] | None = None,
            thinking: str = "high", timeout: int = 1800,
            task_out: str | None = None) -> tuple[str, dict]:
    """PLANNER leg: read the ledger + screenshots, emit the TASK.md body.

    Runs in ACT mode on purpose (plan mode refuses read_file in a non-TTY session). The
    read-only guarantee is carried by the prompt AND -- with HOMO_SNAPSHOT=1 -- by the
    filesystem: the leg runs inside a throwaway copy of the tree, so any write it makes
    against its instructions lands in the copy and is discarded. TASK.md itself is written
    by THIS function from the leg's stdout into the LIVE handoff dir.

    Window numbers are injected from the env (HOMO_CODER_N_CTX / HOMO_CODER_ROOM), which
    main() sets from the LIVE probe -- never from a constant in this file.
    """
    evidence = evidence or []
    hd = L.handoff_dir()
    handoff = Path(hd) if os.path.isabs(hd) else Path(cwd) / hd
    handoff.mkdir(parents=True, exist_ok=True)
    task_rel = L.handoff_path(TASK_FILE)
    brief_rel = L.handoff_path(brief) if brief else "(no brief this round)"

    ev_block = ""
    if evidence:
        ev_block = ("\nScreenshots you MUST look at before deciding (use read_files on each;\n"
                    "the served variant is type vlm, so vision may work -- if an image does not\n"
                    "come through, say so and proceed from text):\n"
                    + "".join(f"  - {p}\n" for p in evidence)
                    + "Record what they show under ## Evidence, one line per screenshot.\n")

    room = int(os.environ.get("HOMO_CODER_ROOM") or "0")
    n_ctx = int(os.environ.get("HOMO_CODER_N_CTX") or "0")
    if not room:
        raise SystemExit("[homo] HOMO_CODER_ROOM unset -- main() must probe the live window first")
    read_tokens = min(25_000, max(1, room // 5))
    prompt = (PLANNER_RULES.format(task_rel=task_rel, brief_rel=brief_rel,
                                   coder_window=f"{n_ctx:,}", coder_room=f"{room:,}",
                                   read_budget_tokens=f"{read_tokens:,}",
                                   read_budget_chars=f"{read_tokens * 4 // 1000}k")
              + ev_block
              + f"\n\nOPERATOR TASK: {task}\n")
    t_leg = time.time()
    with L.isolated_cwd(cwd, tag="planner") as leg_cwd:
        out = _run(role_config, model, provider, prompt, leg_cwd, plan=False,
                   thinking=thinking, timeout=timeout)
    secs = round(time.time() - t_leg, 1)

    text = parse_run_result(out.stdout) or ""
    finish, usage = run_status(out.stdout)
    if not text:
        print(f"[planner] NO run_result text (finish={finish})\n"
              f"          stderr: {out.stderr.strip()[:400]}", flush=True)
        return "", {"finish": finish, "secs": secs, "input": usage.get("inputTokens"),
                    "output": usage.get("outputTokens")}

    body, preamble = normalize_task_text(text)
    if preamble:
        print(f"[planner] stripped {preamble} chars of narration ahead of the first heading", flush=True)
    task_path = Path(task_out) if task_out else handoff / TASK_FILE
    task_path.parent.mkdir(parents=True, exist_ok=True)
    task_path.write_text(body + "\n", encoding="utf-8")
    est = _est_tokens(body)
    print(f"[planner] wrote {task_path} ({len(body)} chars, ~{est} tokens, "
          f"input={usage.get('inputTokens')} finish={finish})", flush=True)
    if est > TASK_TOKEN_BUDGET:
        print(f"[planner] WARNING: TASK.md is ~{est} tokens, over the {TASK_TOKEN_BUDGET} budget; "
              f"every token is re-sent on every coder iteration.", flush=True)
    return body, {"finish": finish, "secs": secs,
                  "input": usage.get("inputTokens"), "output": usage.get("outputTokens"),
                  "chars": len(body), "est_tokens": est,
                  "over_budget": est > TASK_TOKEN_BUDGET, "preamble_stripped": preamble}
def coder(role_config: str, provider: str, model: str, cwd: str, extra: str = "",
          timeout: int = 1800, thinking: str | None = "low") -> tuple[str, str, dict]:
    """CODER leg: implement TASK.md, report into RESULT.md.

    `thinking` defaults to "low" and is NOT cosmetic (hetero's scar: an uncapped coder leg
    spent its entire remaining window thinking and answered nothing while Cline still
    reported finish=completed). Reasoning belongs on the planner; the coder does mechanical
    edits under a reading budget. Window numbers again come from the LIVE probe via env.
    """
    task_rel = L.handoff_path(TASK_FILE)
    result_rel = L.handoff_path(RESULT_FILE)
    room = int(os.environ.get("HOMO_CODER_ROOM") or "0")
    n_ctx = int(os.environ.get("HOMO_CODER_N_CTX") or "0")
    if not room:
        raise SystemExit("[homo] HOMO_CODER_ROOM unset -- main() must probe the live window first")
    prompt = CODER_RULES.format(task_rel=task_rel, result_rel=result_rel,
                                coder_window=f"{n_ctx:,}", coder_room=f"{room:,}",
                                build_jobs=L.build_jobs(), test_jobs=L.test_jobs())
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
            print(f"[coder] CONTEXT OVERFLOW -- the task did not fit in {n_ctx} tokens. "
                  f"Shrink TASK.md / read smaller line ranges.", flush=True)
        else:
            print(f"[coder] NO run_result text (finish={finish}); stderr: {out.stderr.strip()[:300]}", flush=True)
    print(f"[coder] finished (finish={finish}, input={usage.get('inputTokens')}, "
          f"output={usage.get('outputTokens')})", flush=True)
    return text, finish, {"finish": finish, "secs": secs,
                          "input": usage.get("inputTokens"), "output": usage.get("outputTokens")}


def verify_loop(role_config: str, provider: str, model: str, cwd: str, check_cmd: str,
                max_rounds: int = 1, timeout: int = 1800, thinking: str | None = "low",
                build_dir: str = "build") -> dict:
    """Run the harness; on failure hand a TRIMMED log back to another coder leg.

    v1 is single-threaded (both roles serialize on one server anyway -- that is homo's main
    throughput risk vs hetero, and pretending otherwise would be a lie in a config file).
    Returns {"rounds": n, "gate_ok": bool, "last_log": str, "leg_stats": [...]}.
    """
    stats = []
    gate_ok = False
    last_log = ""
    rounds = 0
    for i in range(max(1, max_rounds)):
        rounds += 1
        t0 = time.time()
        proc = subprocess.run(check_cmd, shell=True, cwd=cwd, text=True,
                              capture_output=True, timeout=timeout * 4)
        last_log = trim_log((proc.stdout or "") + "\n" + (proc.stderr or ""))
        gate_ok = proc.returncode == 0
        stats.append({"round": i + 1, "rc": proc.returncode, "secs": round(time.time() - t0, 1),
                      "log_chars": len(last_log)})
        print(f"[verify] round {i}/{max_rounds}: gate {'GREEN' if gate_ok else 'RED'} "
              f"(rc={proc.returncode}, {stats[-1]['secs']}s)", flush=True)
        if gate_ok:
            break
        if i + 1 < max_rounds:
            extra = ("The harness is RED after your last attempt. Trimmed log follows -- fix the\n"
                     "cause, do not re-read what it already shows:\n\n" + last_log)
            coder(role_config, provider, model, cwd, extra=extra, timeout=timeout, thinking=thinking)
    return {"rounds": rounds, "gate_ok": gate_ok, "last_log": last_log, "leg_stats": stats}
# --------------------------------------------------------------- entry point

def _probe_or_die(args) -> dict:
    """Measure the live window; refuse to run legs unmeasured unless explicitly allowed."""
    probe = L.live_window(model_id=args.model or None, seed=L.MODEL_SEED)
    print(f"[homo] {probe['note']}", flush=True)
    if not probe["ok"]:
        allow = os.environ.get("HOMO_ALLOW_UNMEASURED_WINDOW", "").strip() in ("1", "true", "yes")
        if not allow:
            raise SystemExit(
                f"[homo] live window probe FAILED ({probe['note']}). Refusing to run legs with\n"
                f"transcribed numbers -- that is the stale-number scar rule. Fix the endpoint or set\n"
                f"HOMO_ALLOW_UNMEASURED_WINDOW=1 (offline selftest only).")
        os.environ.setdefault("HOMO_CODER_N_CTX", "0")
        os.environ.setdefault("HOMO_CODER_ROOM", "2048")
    else:
        os.environ["HOMO_CODER_N_CTX"] = str(probe["n_ctx"])
        os.environ["HOMO_CODER_ROOM"] = str(probe["room"])
    return probe


def main(argv: list[str] | None = None) -> int:
    global _CLINE_BIN
    ap = argparse.ArgumentParser(description="HOMO: hetero's two-role framework on ONE model")
    ap.add_argument("task", nargs="?", default="", help="operator task string (the round's ask)")
    ap.add_argument("--repo", default=".", help="working tree the legs run in (default cwd)")
    ap.add_argument("--handoff-dir", default=None, help="override HOMO_HANDOFF_DIR")
    ap.add_argument("--brief", default=None, help="brief file NAME under the handoff dir")
    ap.add_argument("--provider", default=L.PROVIDER_ID)
    ap.add_argument("--model", default=None, help="pin the model id (default: resolved live from seed)")
    ap.add_argument("--thinking", default="high", help="planner thinking level")
    ap.add_argument("--thinking-coder", default="low", dest="thinking_coder")
    ap.add_argument("--timeout", type=int, default=1800, help="per-leg request timeout (s)")
    ap.add_argument("--max-rounds", type=int, default=1, help="coder legs per round (verify/fix loop)")
    ap.add_argument("--skip-plan", action="store_true", help="use the TASK.md already on disk")
    ap.add_argument("--plan-only", action="store_true", help="run the planner leg and stop")
    ap.add_argument("--task-out", default=None, help="write TASK.md elsewhere (prefetch staging)")
    ap.add_argument("--expect-item", default=None, help="queue item id the plan must name (mismatch guard)")
    ap.add_argument("--check-cmd", default=None, help="harness command; default: cmake build+ctest when a build dir exists")
    ap.add_argument("--build-dir", default="build")
    ap.add_argument("--vision", default=None, help="screen-check script to run before the planner leg")
    ap.add_argument("--snapshot", action="store_true", help="force HOMO_SNAPSHOT=1 for the planner leg")
    ap.add_argument("--deadline-epoch", type=float, default=None)
    ap.add_argument("--probe", action="store_true", help="measure and report the live window, then exit")
    args = ap.parse_args(argv)

    if args.handoff_dir:
        os.environ["HOMO_HANDOFF_DIR"] = args.handoff_dir
    if args.snapshot:
        os.environ["HOMO_SNAPSHOT"] = "1"
    repo = os.path.abspath(args.repo)
    _CLINE_BIN = L.bootstrap_path() or L.resolve_cline()
    print(f"[homo] clite={_CLINE_BIN or 'NOT FOUND'} version={L.cline_version(_CLINE_BIN)}", flush=True)
    print(f"[homo] endpoint={L.HOMO_URL} provider={args.provider} seed={L.MODEL_SEED}", flush=True)

    probe = _probe_or_die(args)
    if args.probe:
        print(f"[homo] {L.jobs_note()}", flush=True)
        return 0 if probe["ok"] else 2

    model_id = args.model or probe.get("model_id") or ""
    if not model_id and not os.environ.get("HOMO_ALLOW_UNMEASURED_WINDOW"):
        raise SystemExit("[homo] no model id resolved; pass --model or bring :1234 up")
    # Idempotent per round: the provider payload is rewritten so a moved endpoint cannot
    # leave a stale baseUrl behind (hetero's original scar was an unregistered provider KEY).
    cfg_dir = L.write_role_config(L.ROLE_CONFIG_DIR, args.provider, L.HOMO_URL, model_id)
    print(f"[homo] role config at {cfg_dir} (provider={args.provider}, model={model_id or '?'})", flush=True)

    hd = L.handoff_dir()
    handoff = Path(hd) if os.path.isabs(hd) else Path(repo) / hd
    handoff.mkdir(parents=True, exist_ok=True)
    task_path = args.task_out or str(handoff / TASK_FILE)

    evidence = vision_capture(args.vision, repo) if args.vision else []

    plan_body, pstats = "", {}
    if not args.skip_plan:
        if not args.task:
            raise SystemExit("[homo] a task string is required unless --skip-plan")
        plan_body, pstats = planner(L.ROLE_CONFIG_DIR, args.task, args.provider, model_id, repo,
                                     brief=args.brief, evidence=evidence, thinking=args.thinking,
                                     timeout=args.timeout, task_out=task_path)
        # GUARD: the dispatch contract -- a usable plan opens with '#' and is not empty.
        if not plan_body or len(plan_body.strip()) < 120 or not plan_body.lstrip().startswith("#"):
            ledger_append(repo, f"- {_now()} ROUND ABORTED: planner produced no usable TASK.md "
                                f"(finish={pstats.get('finish')}, chars={len(plan_body)})")
            print("[homo] planner produced no usable TASK.md; round aborted (see LEDGER)", flush=True)
            return 3
        if task_item_mismatch(plan_body, args.expect_item):
            ledger_append(repo, f"- {_now()} ROUND ABORTED: plan names item(s) {item_ids(plan_body)[:4]} "
                                f"but --expect-item={args.expect_item} (hetero C1c-vs-C3a scar)")
            print(f"[homo] TASK.md does not name expected item {args.expect_item}; round aborted", flush=True)
            return 4
        if args.plan_only:
            print(f"[homo] plan-only: TASK.md at {task_path}", flush=True)
            return 0

    base = M.baseline(repo, args.build_dir, watch=[], task_md=task_path)
    # ---- coder leg(s): chunks are disjoint by contract when the planner emits '## Chunk N'
    chunks = split_plan_chunks(Path(task_path).read_text(encoding="utf-8") if os.path.exists(task_path) else "", 1)
    cstats, last_text, finish = {}, "", "no_run_result"
    for ci, chunk in enumerate(chunks):
        extra = "" if len(chunks) == 1 else f"This leg implements CHUNK {ci + 1} of {len(chunks)} only."
        last_text, finish, cstats = coder(L.ROLE_CONFIG_DIR, args.provider, model_id, repo,
                                          extra=extra, timeout=args.timeout, thinking=args.thinking_coder)
    # Fallback RESULT.md: the prompt asks the leg to write one; if it died first, its final
    # message text is still the harvest (hetero's lesson -- a silent death must at least explain).
    result_path = handoff / RESULT_FILE
    if last_text and not result_path.exists():
        result_path.write_text(last_text + "\n", encoding="utf-8")

    check_cmd = args.check_cmd
    if check_cmd is None and os.path.isdir(os.path.join(repo, args.build_dir)):
        check_cmd = (f"cmake --build {args.build_dir} -j{L.build_jobs()} && "
                     f"ctest --test-dir {args.build_dir} -j{L.test_jobs()} --output-on-failure")
    verify = {"rounds": 0, "gate_ok": None, "last_log": "", "leg_stats": []}
    if check_cmd:
        verify = verify_loop(L.ROLE_CONFIG_DIR, args.provider, model_id, repo, check_cmd,
                             max_rounds=args.max_rounds, timeout=args.timeout,
                             thinking=args.thinking_coder, build_dir=args.build_dir)

    acc = M.acceptance(repo, base, task_md=task_path if os.path.exists(task_path) else None,
                       build_dir=args.build_dir, gate_ok=verify["gate_ok"], coder_summary=last_text)
    record = {
        "roles": {"planner": f"{model_id}@{L.HOMO_URL}", "coder": f"{model_id}@{L.HOMO_URL}"},
        "role_marker": "[[role:planner]] / [[role:coder]]",
        "window": {"n_ctx": probe.get("n_ctx"), "room": probe.get("room"),
                   "type": probe.get("type"), "state": probe.get("state")},
        "jobs": L.jobs_note(),
        "planner": pstats, "coder": cstats, "verify": {k: v for k, v in verify.items() if k != "last_log"},
        "acceptance": acc, "touched_count": len(acc["touched"]),
    }
    mp = M.write_metrics(repo, record)
    line = (f"- {_now()} round: planner finish={pstats.get('finish', 'skipped')} "
            f"coder finish={finish} gate={'GREEN' if verify['gate_ok'] else ('RED' if verify['gate_ok'] is False else 'n/a')} "
            f"| {M.summary_line(acc)} | metrics={mp}")
    ledger_append(repo, line)
    print(f"[homo] {line}", flush=True)

    if args.deadline_epoch:
        left = args.deadline_epoch - time.time()
        fundable = L.rounds_fundable(int(left), float(pstats.get("secs") or 0) + float(cstats.get("secs") or 0),
                                      args.max_rounds)
        print(f"[homo] deadline funding: {fundable} more round(s) fit in {int(left)}s "
              f"(reserve {L.GATE_RESERVE_SECONDS}s)", flush=True)
    return 0 if acc["ok"] else 1


if __name__ == "__main__":
    sys.exit(main())
