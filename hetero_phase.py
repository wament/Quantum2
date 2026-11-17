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
import re
import subprocess
import sys
import time
from datetime import datetime, timezone
from pathlib import Path

import hetero_lib as H

HERE = Path(__file__).resolve().parent
MANIFEST_DEFAULT = Path(".summaries") / "0.5" / "PHASE_A.md"
LEDGER_FILE = "PHASE_LEDGER.md"
METRICS_FILE = "PHASE_METRICS.jsonl"
LEGACY_HANDOFF = ".summaries/0.4"

# The gate that counts: the full suite, in the tree the gate gates on.
DEFAULT_CHECK_CMD = "cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure"

# The driver's own files. Untracked at start, they get one opening commit so round 1 begins
# from a clean tree (a dirty tree at an item's start is a halt condition).
PHASE_OWN = {".summaries/0.5/PHASE_A.md", "hetero_phase.py",
             f".summaries/0.5/{LEDGER_FILE}", f".summaries/0.5/{METRICS_FILE}"}

# ctest's own scratch log. This repo TRACKS Testing/, and every `ctest -N` -- including the
# driver's own test-count baseline -- rewrites LastTest.log. A clean-tree gate that the
# driver's own measuring trips is a gate that halts every phase, so this dirt is tolerated.
# It is not work, and it is not the coder's doing.
IGNORABLE_DIRT = {"Testing/Temporary/LastTest.log", "Testing/Temporary/LastTestsFailed.log",
                  "Testing/Temporary/CTestCostData.txt", "Testing/Temporary/CTestCache.json"}

SCALAR_KEYS = ("ORDER", "ITEM", "TITLE", "HANDOFF_DIR", "BRIEF", "GOAL", "CHECK_CMD",
               "VISION", "COMMIT", "FIRST_RED_TEST", "OPEN_DECISIONS", "DONE_WHEN")
LIST_KEYS = ("SCOPE", "DO_NOT_TOUCH", "MILESTONES", "POSTCHECK")
KEY_RE = re.compile(r"^([A-Z][A-Z_]*):\s*(.*)$")
BULLET_RE = re.compile(r"^\s*[-*]\s+(.*)$")
BLOCK_RE = re.compile(r"(?ms)^```step0[ \t]*\n(.*?)^```[ \t]*$")


def _clean(value: str) -> str:
    """Strip the backticks the manifest uses so hetero_metrics can harvest the path."""
    return value.strip().strip("`").strip()


def parse_manifest(path: Path) -> list[dict]:
    """Every ```step0 block in the manifest, as a dict (list keys -> list of strings).

    A block with no ITEM is skipped loudly: a silently-dropped item is how a phase ends up
    shipping four of five things and reporting five.
    """
    if not path.exists():
        raise SystemExit(f"[phase] manifest not found: {path}")
    items: list[dict] = []
    for block in BLOCK_RE.finditer(path.read_text(encoding="utf-8")):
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
    return Path(repo) / handoff_dir / METRICS_FILE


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


def build_cmd(item: dict, args, repo: str, handoff_dir: str, goal: str,
              cache: dict, vision_ok: bool) -> list[str]:
    cmd = [sys.executable, "hetero_orch.py", goal,
           "--repo", repo,
           "--brief", item["BRIEF"] or "handoff_prompt.md",
           "--check-cmd", item["CHECK_CMD"] or args.check_cmd,
           "--max-rounds", str(args.max_rounds),
           "--timeout", str(args.timeout),
           "--thinking", args.thinking]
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


def run_stream(cmd: list[str], cwd: str, log_path: Path) -> int:
    """Run a leg, streaming live AND teeing to a log OUTSIDE the repo.

    The log location is not cosmetic: a file written inside the tree during a round enters
    after.porcelain, enters the round's `touched` set, and fails scope_respected. The driver
    would break the gate it is driving.
    """
    log_path.parent.mkdir(parents=True, exist_ok=True)
    printable = " ".join(repr(c) if re.search(r"[\s|;&]", c) else c for c in cmd)
    with log_path.open("w", encoding="utf-8") as fh:
        fh.write(f"$ {printable}\n")
        fh.flush()
        print(f"[phase] running ({len(cmd)} args) -- full command in {log_path}")
        proc = subprocess.Popen(cmd, cwd=cwd, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True)
        for line in (proc.stdout or []):
            sys.stdout.write(line)
            sys.stdout.flush()
            fh.write(line)
            fh.flush()
        proc.wait()
    return proc.returncode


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
    path = phase_dir(repo) / LEDGER_FILE
    path.parent.mkdir(parents=True, exist_ok=True)
    stamp = datetime.now(timezone.utc).strftime("%Y-%m-%d %H:%MZ")
    with path.open("a", encoding="utf-8") as fh:
        fh.write(f"- {stamp} {line}\n")


def metrics_append(repo: str, record: dict) -> Path:
    path = phase_dir(repo) / METRICS_FILE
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
    dirty = [p for p in porcelain(repo) if p not in PHASE_OWN and p not in IGNORABLE_DIRT]
    if dirty:
        return ("tree is not clean at this item's start: " + ", ".join(dirty[:8])
                + (" ..." if len(dirty) > 8 else "")
                + " -- a dirty tree makes the round's scope delta unreadable")
    return None


def open_phase_commit(repo: str) -> None:
    """Commit the phase's own files so round 1 starts from a clean tree."""
    own = [p for p in porcelain(repo) if p in PHASE_OWN]
    if not own:
        return
    print(f"[phase] opening commit for the phase's own files: {', '.join(own)}")
    # Add ONLY the phase's own paths: `git add -A` here would sweep in any unrelated dirt the
    # tree arrived with, and the phase would silently commit work it did not do.
    _git(repo, "add", "--", *own)
    c = _git(repo, "commit", "-m",
             "chore(0.5 A): open the Part A phase -- PHASE_A.md and hetero_phase.py")
    if c.returncode != 0:
        print("[phase] WARNING: opening commit failed: "
              + (c.stdout + c.stderr).strip()[:200])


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


def verdict_of(rc: int, rec: dict | None, posts: list[dict]) -> list[str]:
    """Why this item is NOT done. Empty means every measured fact says it is."""
    reasons: list[str] = []
    if rc != 0:
        reasons.append(f"orchestrator exit {rc}")
    if rec is None:
        reasons.append("no new METRICS.jsonl record -- the round never ran, so nothing was measured")
    else:
        if not (rec.get("gate") or {}).get("passed"):
            reasons.append("gate red")
        acc = rec.get("acceptance") or {}
        if not acc.get("ok"):
            reasons.append("acceptance FAIL: " + (",".join(hard_failures(rec)) or "unknown"))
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
    ap.add_argument("--thinking", default="high",
                    choices=["none", "low", "medium", "high", "xhigh"],
                    help="planner reasoning effort")
    ap.add_argument("--xvfb", metavar="DISPLAY", nargs="?", const=":97", default=None,
                    help="start this Xvfb display if it is not up (bare --xvfb means :97) -- "
                         "the visual-check harness needs one")
    ap.set_defaults(commit=True, verify=True, strict=True)
    args = ap.parse_args()

    repo = str(Path(args.repo).resolve())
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
          f"tests={test_count(repo, root_bd)}  profile_md5={str(profile_md5())[:12]}")
    print(f"[phase] manifest={manifest}")
    print("[phase] items: " + " -> ".join(i["ITEM"] for i in items))
    print(f"[phase] gate={args.check_cmd}\n[phase] commit={'on' if args.commit else 'OFF'}  "
          f"verify={args.verify}  strict={args.strict}  thinking={args.thinking}")

    if args.dry_run:
        cache: dict = {}
        for item in items:
            handoff = resolve_handoff_dir(item, repo, cache)
            cmd = build_cmd(item, args, repo, handoff,
                            goal_text(item, str(args.manifest)), cache,
                            vision_available(item, repo))
            print(f"\n--- {item['ITEM']} {item['TITLE']} (handoff -> {handoff}) ---")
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
        open_phase_commit(repo)

    cache = {}
    log_root = (Path("~/.cache/hetero_phase").expanduser()
                / datetime.now(timezone.utc).strftime("%Y%m%d-%H%M%S"))
    results: list[dict] = []
    for item in items:
        print(f"\n=== {item['ITEM']} -- {item['TITLE']} ===")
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
        t_before = test_count(repo, bd)
        cmd = build_cmd(item, args, repo, handoff,
                        goal_text(item, str(args.manifest)), cache,
                        vision_available(item, repo))
        log_path = log_root / f"{item['ITEM']}.log"
        t0 = time.time()
        rc = run_stream(cmd, repo, log_path)
        rec = last_record(mpath) if count_records(mpath) > before else None
        posts = run_postchecks(item, repo)
        reasons = verdict_of(rc, rec, posts)
        committed = None
        if not reasons and args.commit:
            committed = commit_item(item, repo)
            if not committed["ok"]:
                reasons.append("commit failed: " + committed["why"])
        t_after = test_count(repo, bd)
        acc = (rec or {}).get("acceptance") or {}
        row = {"item": item["ITEM"], "title": item["TITLE"],
               "verdict": "DONE" if not reasons else "FAIL",
               "tests": f"{t_before}->{t_after}",
               "gate": (rec or {}).get("gate", {}).get("passed"),
               "commit": (committed or {}).get("hash"), "reasons": reasons,
               "secs": round(time.time() - t0, 1), "handoff": handoff, "log": str(log_path),
               "orchestrator_exit": rc, "record_seen": rec is not None,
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
    print(f"[phase] ledger: {phase_dir(repo) / LEDGER_FILE}")
    done = sum(1 for r in results if r["verdict"] == "DONE")
    print(f"[phase] {done}/{len(items)} item(s) DONE")
    return 0 if done == len(items) else 1


if __name__ == "__main__":
    sys.exit(main())

