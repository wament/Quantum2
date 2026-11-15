#!/usr/bin/env python3
"""Heterogeneous Cline orchestration: a vision-capable Planner directs a text-only Coder.

Roles (both are local Strata servers; see hetero_setup.py / hetero_healthcheck.py)

  Planner : GPU0, localhost:8080, "swift-1.5-iq3_s"
            n_ctx 262144, VISION (mmproj). Runs plan mode (-p): reads, reasons, screenshots,
            decides. Writes the handoff. Edits no source.
  Coder   : GPU1, localhost:8989, "qwen3.8-flash-next-coder-iq1_m"
            n_ctx 8192, text only. Runs act mode: edits files, builds, runs tests.

Why two isolated config dirs
  Cline's -P/-m are run-level overrides and there is no per-agent model switch inside one CLI
  run, so each role gets its OWN config dir (`--config` + `--data-dir`) pinning it to exactly
  one endpoint. Note the provider KEY must be a registered provider id ("openai-native"), not
  a label -- that is what made the previous version answer "Unknown or disabled provider".

The communication medium is MARKDOWN, in .summaries/0.4/
  handoff_prompt.md / ideas_handoff_prompt.md   the standing brief (you author these)
  CONTEXT.md  NEXT_STEPS.md  IDEAS.md           ledger: planner reads, coder must not
  TASK.md     planner -> coder    the ONE chunk to do, self-contained
  RESULT.md   coder -> planner    what landed, test delta, what is still red
  EVIDENCE.md planner's vision findings + screenshot paths
  LEDGER.md   append-only round log

Why file-based and not model-to-model: the handoff stays inspectable, resumable, and -- the
decisive constraint -- the coder's 8192-token window cannot hold CONTEXT.md (302 KB). The
planner's job is COMPRESSION: TASK.md must carry everything the coder needs in one screen.

Usage
  ./hetero_healthcheck.py && ./hetero_orch.py "Fix B9: Logger flush on summary overlay"
  ./hetero_orch.py "Build idea #7" --brief ideas_handoff_prompt.md --verify
  ./hetero_orch.py "Fix the mojibake in U13" --vision tools/visual_check/check_u3_u11.py
  ./hetero_orch.py "..." --workers 2 --verify --check-cmd "cmake --build build -j4 && ctest --test-dir build -j4"

Keep --workers at 1 (default). The coder is ONE 8192-context server on a GPU already ~94%
full; N concurrent coders means N request streams against that one card.
"""
from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor, as_completed
from datetime import datetime, timezone
from pathlib import Path

import hetero_lib as H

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

HANDOFF_DIR = Path(".summaries") / "0.4"
TASK_FILE = "TASK.md"
RESULT_FILE = "RESULT.md"
EVIDENCE_FILE = "EVIDENCE.md"
LEDGER_FILE = "LEDGER.md"

# The coder has n_ctx 8192 and Cline's system prompt costs ~4831, leaving ~3.3k. One tool
# result (a source file) eats most of that, so TASK.md must be short and self-contained.
TASK_TOKEN_BUDGET = 1100
# Cap on the build/test log handed to the coder for a fix round, in characters.
LOG_CHAR_BUDGET = 3500


def _run(role_config: str, model: str, provider: str, prompt: str, cwd: str,
         plan: bool = False, system: str | None = None, thinking: str | None = None,
         timeout: int = 1800, retries: int = 6) -> subprocess.CompletedProcess:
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
    return subprocess.run(cmd, text=True, capture_output=True)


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


def trim_log(text: str, budget: int = LOG_CHAR_BUDGET) -> str:
    """Shrink a build/test log so it cannot blow the coder's 8k window.

    Keeps the lines that actually explain a failure (error/FAILED/Assertion/capture) plus the
    tail, in original order, capped at `budget` characters. The old code pasted
    `proc.stdout + proc.stderr` whole -- for a 452-test ctest run that is far past 8192 tokens,
    and strata answers HTTP 400 before the coder sees anything.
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
    "model with an 8192-token window that will read exactly ONE file, {task_rel}, and nothing "
    "else. It cannot open CONTEXT.md, IDEAS.md or NEXT_STEPS.md -- they will not fit. Your job "
    "is COMPRESSION: put into TASK.md everything the coder needs, and nothing it does not.\n\n"
    "You are in a read-only role: do NOT create, edit, delete or move any file, and do not run "
    "any build. Emit your answer as your final message text only.\n\n"
    "Read, in this order: {brief_rel} (the standing brief for this round), then the §11 status "
    "tracker and §5 decision list in CONTEXT.md, then the matching section of NEXT_STEPS.md. "
    "Skim for the specific defect; never quote the ledger wholesale.\n\n"
    "Output ONLY the complete contents of TASK.md, in exactly this template:\n\n"
    "# TASK: <one line>\n"
    "## Files in scope\n- <paths the coder may touch; everything else is off-limits>\n"
    "## Do exactly\n1. Write the failing test FIRST and confirm it is red (name the test id).\n"
    "2. <the minimal change>\n3. <re-run the full suite>\n"
    "## Acceptance\n- <the observable, checkable outcome>\n"
    "## Guardrails\n- <the constraints from the brief that bind THIS task, restated>\n"
    "## Do NOT touch\n- <specific files/functions>\n"
)

CODER_RULES = (
    "You are the CODER: a text-only model with an 8192-token window. Read {task_rel} and do "
    "exactly that chunk. Never open CONTEXT.md, IDEAS.md or NEXT_STEPS.md -- they do not fit "
    "and reading them is how runs die with a context overflow. Read only the source files "
    "listed under 'Files in scope'. Keep each tool result small: read files by line range, not "
    "whole, when a file is long.\n\n"
    "When done, write {result_rel} containing: what you changed (file:line), the test count "
    "before and after, the exact command you ran and its exit code, and anything still red. "
    "If you could not finish, say so plainly in RESULT.md rather than stopping silently."
)


def _est_tokens(text: str) -> int:
    return len(text) // 4


def planner(role_config: str, task: str, provider: str, model: str, cwd: str,
            brief: str, evidence: list[str], thinking: str, timeout: int) -> str:
    """Reasoning model on GPU0: read the ledger + screenshots, emit the TASK.md body.

    Runs in ACT mode on purpose. Plan mode refuses read_file in a non-TTY session, which is
    exactly the failure the previous version hit; the read-only guarantee is carried by the
    prompt, and the orchestrator -- not the model -- writes TASK.md.
    """
    handoff = Path(cwd) / HANDOFF_DIR
    handoff.mkdir(parents=True, exist_ok=True)
    task_rel = str(HANDOFF_DIR / TASK_FILE)
    brief_rel = str(HANDOFF_DIR / brief)

    ev_block = ""
    if evidence:
        ev_block = ("\nScreenshots you MUST look at before deciding (use read_files on each; "
                    "you have vision, the coder does not):\n"
                    + "".join(f"  - {p}\n" for p in evidence)
                    + "Record what they show in your answer under ## Evidence, one line per "
                      "screenshot, so the coder inherits the finding as text (it cannot see images).\n")

    prompt = (PLANNER_RULES.format(task_rel=task_rel, brief_rel=brief_rel) + ev_block
              + f"\n\nOPERATOR TASK: {task}\n")
    out = _run(role_config, model, provider, prompt, cwd, plan=False,
               thinking=thinking, timeout=timeout)

    text = parse_run_result(out.stdout) or ""
    finish, usage = run_status(out.stdout)
    if not text:
        print(f"[planner] NO run_result text (finish={finish})")
        print(f"          stderr: {out.stderr.strip()[:400]}")
        return ""

    body = text.strip()
    task_path = handoff / TASK_FILE
    task_path.write_text(body + "\n", encoding="utf-8")
    est = _est_tokens(body)
    print(f"[planner] wrote {task_path} ({len(body)} chars, ~{est} tokens, "
          f"input={usage.get('inputTokens')} finish={finish})")
    if est > TASK_TOKEN_BUDGET:
        print(f"[planner] WARNING: TASK.md is ~{est} tokens, over the {TASK_TOKEN_BUDGET} "
              f"budget. The coder has ~3.3k usable tokens; a long TASK.md starves it of room "
              f"for source files. Re-run with a tighter task, or trim TASK.md by hand.")
    return body


def coder(role_config: str, provider: str, model: str, cwd: str, extra: str = "",
           timeout: int = 1800) -> tuple[str, str]:
    """Text-only coder on GPU1: implement TASK.md, report into RESULT.md."""
    task_rel = str(HANDOFF_DIR / TASK_FILE)
    result_rel = str(HANDOFF_DIR / RESULT_FILE)
    prompt = CODER_RULES.format(task_rel=task_rel, result_rel=result_rel)
    if extra:
        prompt += "\n\n" + extra
    out = _run(role_config, model, provider, prompt, cwd, plan=False, timeout=timeout)
    text = parse_run_result(out.stdout) or ""
    finish, usage = run_status(out.stdout)
    if not text:
        if looks_like_context_overflow(out.stdout, out.stderr):
            print("[coder] CONTEXT OVERFLOW -- the task did not fit in 8192 tokens. "
                  "Shrink TASK.md / read smaller line ranges, or raise --max-context on :8989.")
        else:
            print(f"[coder] NO run_result text (finish={finish}); stderr: {out.stderr.strip()[:300]}")
    print(f"[coder] finished (finish={finish}, input={usage.get('inputTokens')}, "
          f"output={usage.get('outputTokens')})")
    return text, finish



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
                max_rounds: int, timeout: int) -> tuple[bool, str]:
    """Run the gate; on failure hand the coder a TRIMMED log and let it fix, bounded.

    The previous version pasted `proc.stdout + proc.stderr` into the prompt. A 452-test ctest
    run is tens of thousands of characters -- far past the coder's 8192-token ceiling -- so
    every verify round died with HTTP 400 and the loop reported a meaningless FAILED.
    """
    ok, last = False, ""
    for rnd in range(1, max_rounds + 1):
        proc = subprocess.run(check_cmd, shell=True, cwd=cwd, text=True, capture_output=True)
        print(f"[verify] round {rnd}: exit={proc.returncode}")
        if proc.returncode == 0:
            ok = True
            break
        trimmed = trim_log(proc.stdout + "\n" + proc.stderr)
        print(f"[verify] round {rnd}: handing {len(trimmed)} chars of failure log to the coder")
        extra = (f"The gate command failed:\n```\n{check_cmd}\n```\n"
                 f"Failure extract (the full log is too large for your window -- re-run the "
                 f"single failing test yourself to see more):\n```\n{trimmed}\n```\n"
                 f"Fix ONLY these failures. Do not refactor, do not touch files outside the "
                 f"ones named above, and append what you did to {RESULT_FILE}.")
        last, _ = coder(role_config, provider, model, cwd, extra=extra, timeout=timeout)
    return ok, last


def ledger(cwd: str, line: str) -> None:
    """Append one dated line to the round log (the durable half of the handoff)."""
    path = Path(cwd) / HANDOFF_DIR / LEDGER_FILE
    path.parent.mkdir(parents=True, exist_ok=True)
    stamp = datetime.now(timezone.utc).strftime("%Y-%m-%d %H:%MZ")
    with path.open("a", encoding="utf-8") as fh:
        fh.write(f"- {stamp} {line}\n")


def main() -> int:
    ap = argparse.ArgumentParser(
        description="Heterogeneous Cline orchestrator: vision Planner -> text-only Coder, "
                    "handing off through markdown in .summaries/0.4/.")
    ap.add_argument("task", help="the round's goal, handed to the planner")
    ap.add_argument("--repo", default=".", help="working directory (default: cwd)")
    ap.add_argument("--brief", default="handoff_prompt.md",
                    help="standing brief in .summaries/0.4/ (defect default; use "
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
    ap.add_argument("--workers", type=int, default=1,
                    help="concurrent coders. Keep 1: one 8192-context server on a GPU already "
                         "~94%% full. >1 needs '## Chunk N' headings in TASK.md")
    ap.add_argument("--skip-plan", action="store_true",
                    help="dispatch the TASK.md already on disk (edit it by hand, then resume)")
    ap.add_argument("--force", action="store_true", help="dispatch even if TASK.md looks unusable")
    ap.add_argument("--verify", action="store_true", help="run the gate and loop-fix failures")
    ap.add_argument("--check-cmd",
                    default="cmake --build build -j4 && ctest --test-dir build --output-on-failure",
                    help="command whose exit code gates the round")
    ap.add_argument("--max-rounds", type=int, default=3, help="max verify/fix rounds")
    ap.add_argument("--timeout", type=int, default=1800, help="per-agent timeout in seconds")
    args = ap.parse_args()

    if _CLINE_BIN is None:
        print("[orchestrator] clite not found. Run ./hetero_setup.py, or set CLINE_BIN.")
        return 2

    repo = Path(args.repo).resolve()
    repo.mkdir(parents=True, exist_ok=True)
    handoff = repo / HANDOFF_DIR
    handoff.mkdir(parents=True, exist_ok=True)

    if not (handoff / args.brief).exists():
        print(f"[orchestrator] brief not found: {handoff / args.brief}")
        print("               Pass --brief <file> that exists in .summaries/0.4/.")
        return 2

    t0 = time.time()
    ledger(repo, f"round start: {args.task!r}")

    # 1. Vision: the planner looks at the screen; the coder never will.
    evidence: list[str] = []
    if args.vision:
        evidence = vision_capture(args.vision, str(repo), timeout=min(args.timeout, 900))

    # 2. Plan: compress the ledger + evidence into one small TASK.md.
    if args.skip_plan:
        task_path = handoff / TASK_FILE
        plan = task_path.read_text(encoding="utf-8") if task_path.exists() else ""
        print(f"[planner] --skip-plan: using the TASK.md on disk ({len(plan)} chars)")
    else:
        plan = planner(args.planner_config, args.task, args.provider, args.model, str(repo),
                       args.brief, evidence, args.thinking, args.timeout)

    if not args.force and (len(plan.strip()) < 120 or not plan.strip().startswith("#")):
        print("[orchestrator] Planner produced no usable TASK.md -- refusing to dispatch a coder.")
        print("               Likely causes: clite not on PATH, wrong -P/-m, server down, or a")
        print("               context overflow. Diagnose with ./hetero_healthcheck.py, then")
        print("               re-run with --force (or --skip-plan after editing TASK.md).")
        ledger(repo, "round aborted: planner produced no usable TASK.md")
        return 2

    # 3. Dispatch. Chunks must be disjoint by file; the planner marks them '## Chunk N'.
    chunks = split_plan_chunks(plan, args.workers)
    n_active = min(len(chunks), max(1, args.workers))
    print(f"[orchestrator] {len(chunks)} chunk(s) -> {n_active} coder(s)")

    def _one(i: int, chunk: str) -> tuple[int, str]:
        extra = "" if len(chunks) == 1 else (
            f"You are coder {i} of {len(chunks)} in the same tree. Do ONLY this chunk and "
            f"touch ONLY the files it names:\n=== CHUNK {i} ===\n{chunk}\n=== END ===")
        text, _ = coder(args.coder_config, args.provider_coder, args.model_coder, str(repo),
                        extra=extra, timeout=args.timeout)
        return i, text

    with ThreadPoolExecutor(max_workers=n_active) as pool:
        futs = [pool.submit(_one, i + 1, c) for i, c in enumerate(chunks)]
        results = sorted(f.result() for f in as_completed(futs))

    # 4. Gate.
    if args.verify:
        ok, _ = verify_loop(args.coder_config, args.check_cmd, args.provider_coder,
                            args.model_coder, str(repo), args.max_rounds, args.timeout)
        print(f"[orchestrator] verification {'PASSED' if ok else 'FAILED'} "
              f"after <= {args.max_rounds} round(s)")
        ledger(repo, f"round {'PASSED' if ok else 'FAILED'}: {args.task!r} "
                     f"({len(results)} coder(s), {int(time.time() - t0)}s)")
        return 0 if ok else 1

    print("[orchestrator] skipped verify (--verify to enable)")
    ledger(repo, f"round dispatched (no gate): {args.task!r} "
                 f"({len(results)} coder(s), {int(time.time() - t0)}s)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
