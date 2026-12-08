#!/usr/bin/env python3
"""Slim measurement layer for HOMO (stdlib only; mirrors hetero_metrics' contract, not its size).

hetero's hetero_metrics.py is 1359 lines of accumulated scar-tissue for a specific
repo (Strata) and phase queue. homo v1 keeps the CONTRACT -- baseline before a
round, acceptance after it, one JSON line per round in METRICS.jsonl -- without
importing anything from hetero/ (that directory stays byte-for-byte untouched).

Deliberately deferred to a later parity pass: read-audit of clite session logs
(hetero's M.audit_reads), test-count deltas via ctest when the build dir is absent,
and phase-manifest queueing. The checks below are the ones that can go red on their
own merits; homo_selftest proves each one fires.
"""
from __future__ import annotations

import hashlib
import json
import os
import re
import subprocess
from datetime import datetime, timezone
from pathlib import Path


def _now() -> str:
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def porcelain(repo: str) -> list[str]:
    """Repo-relative paths git reports dirty (renames resolved to the new path)."""
    try:
        r = subprocess.run(["git", "-C", repo, "status", "--porcelain=v1"],
                           capture_output=True, text=True, timeout=30)
        out = []
        for line in r.stdout.splitlines():
            if len(line) < 4:
                continue
            path = line[3:].strip()
            if " -> " in path:  # rename: keep the destination
                path = path.split(" -> ")[-1].strip()
            out.append(path.strip('"'))
        return sorted(out)
    except Exception:  # noqa: BLE001 - a repo without git simply reports nothing dirty
        return []


def build_dir_from_cmd(check_cmd: str, default: str = "build") -> str:
    """Extract the cmake build dir from a check command (ported idea from hetero_metrics)."""
    m = re.search(r"--test-dir\s+(\S+)", check_cmd or "")
    if not m:
        m = re.search(r"cmake\s+--build\s+(\S+)", check_cmd or "")
    if m:
        return m.group(1).strip("'\"")
    return default


def count_tests(build_dir: str, repo: str = ".", timeout: int = 180) -> int | None:
    """ctest -N test count when a build dir exists; None otherwise (never raises)."""
    bd = Path(repo) / build_dir if not os.path.isabs(build_dir) else Path(build_dir)
    if not bd.is_dir():
        return None
    try:
        r = subprocess.run(["ctest", "--test-dir", str(bd), "-N"],
                           capture_output=True, text=True, timeout=timeout)
        n = len(re.findall(r"^\s*Test\s+#\d+", r.stdout, re.M))
        return n if n else None
    except Exception:  # noqa: BLE001
        return None


def _md5(path: str | Path) -> str | None:
    try:
        return hashlib.md5(Path(path).read_bytes()).hexdigest()
    except OSError:
        return None
# --------------------------------------------------------------- TASK.md parsing

_PATHISH = re.compile(r"[\w./+-]*[/][\w./+-]+|[\w.+-]+\.(?:py|c|h|cpp|hpp|md|json|txt|sh|cmake)\b")


def task_sections(plan: str) -> dict:
    """Parse the TASK.md contract sections homo_metrics + selftest rely on.

    Returns {"scope": [...], "do_not_touch": [...]} as path-ish tokens extracted
    from the "## Files in scope" and "## Do NOT touch" bullet lists. Tolerant of
    missing sections (empty lists) -- a malformed plan must not crash the round,
    it must make acceptance report fewer checks.
    """
    out: dict[str, list[str]] = {"scope": [], "do_not_touch": []}
    if not plan:
        return out
    current = None
    for line in plan.splitlines():
        s = line.strip()
        low = s.lower().lstrip("#").strip()
        if s.startswith("#"):
            if "files in scope" in low or "read first" in low and "scope" not in low:
                current = "scope" if "files in scope" in low else None
            elif "do not touch" in low or "don't touch" in low:
                current = "do_not_touch"
            else:
                current = None
            continue
        if current and s.startswith(("-", "*", "+")):
            tokens = _PATHISH.findall(s)
            out[current].extend(t for t in tokens if "/" in t or "." in t)
    # de-dup, keep order
    for k in out:
        seen = set()
        out[k] = [t for t in out[k] if not (t in seen or seen.add(t))]
    return out


def baseline(repo: str, build_dir: str | None = None, watch: list[str] | None = None,
            task_md: str | None = None) -> dict:
    """Snapshot the tree BEFORE a round: dirty set, test count, watched-file hashes."""
    bd = build_dir or "build"
    return {
        "at": _now(),
        "porcelain": porcelain(repo),
        "tests": count_tests(bd, repo) if os.path.isdir(os.path.join(repo, bd)) else None,
        "watch_hashes": {w: _md5(os.path.join(repo, w)) for w in (watch or [])},
        "task_md5": _md5(task_md) if task_md and os.path.exists(task_md) else None,
    }


def acceptance(repo: str, base: dict, task_md: str | None = None, build_dir: str | None = None,
               gate_ok: bool | None = None, coder_summary: str = "") -> dict:
    """Score the tree AFTER a round against its baseline. Returns {ok, checks, touched}.

    Checks (hard ones decide `ok`):
      task_md_intact     -- TASK.md unchanged since baseline (coder must not rewrite the contract)
      scope_moved         -- at least one in-scope file moved OR gate passed (informational when plan empty)
      do_not_touch_clean  -- every watched path still hashes identical to baseline
      tests_delta          -- ctest count now vs before (soft: None when no build dir)
      coder_finished       -- the leg reported a finish reason, not silence/timeout
    """
    checks = []
    after_porc = porcelain(repo)
    touched = sorted(set(after_porc) - set(base.get("porcelain", [])))

    if base.get("task_md5") is not None and task_md:
        intact = _md5(task_md) == base["task_md5"]
        checks.append({"name": "task_md_intact", "ok": intact, "hard": True,
                       "detail": "" if intact else "TASK.md changed during the round"})

    sections = task_sections(Path(task_md).read_text(encoding="utf-8")) if task_md and os.path.exists(task_md or "") else {"scope": [], "do_not_touch": []}
    scope = [t for t in sections["scope"]]
    moved_scope = [t for t in touched if any(t.endswith(s) or s.endswith(t) for s in scope)] if scope else []
    checks.append({"name": "scope_moved", "ok": bool(moved_scope) or gate_ok is True,
                   "hard": False,
                   "detail": f"moved={moved_scope[:8]}" if moved_scope else "no in-scope file changed"})

    dirt = []
    for w, h0 in (base.get("watch_hashes") or {}).items():
        p = os.path.join(repo, w)
        if h0 is not None and _md5(p) != h0:
            dirt.append(w)
        elif h0 is None and os.path.exists(p):
            pass  # file appeared; only a violation if it was supposed to stay absent -- skip in v1
    checks.append({"name": "do_not_touch_clean", "ok": not dirt, "hard": True,
                   "detail": f"changed: {dirt}" if dirt else ""})

    tests_now = count_tests(build_dir or "build", repo) if os.path.isdir(os.path.join(repo, build_dir or "build")) else None
    tests_before = base.get("tests")
    delta = (tests_now - tests_before) if (tests_now is not None and tests_before is not None) else None
    checks.append({"name": "tests_delta", "ok": True, "hard": False,
                   "detail": f"{tests_before} -> {tests_now} ({delta:+d})" if delta is not None else "n/a"})

    finished = bool(coder_summary and coder_summary.strip()) or gate_ok is True
    checks.append({"name": "coder_finished", "ok": finished, "hard": False,
                   "detail": "" if finished else "no RESULT.md / finish signal from the leg"})

    ok = all(c["ok"] for c in checks if c.get("hard"))
    return {"ok": ok, "checks": checks, "touched": touched}


def summary_line(acc: dict) -> str:
    """One-line human summary of an acceptance result (for the ledger)."""
    parts = [f"acc={'PASS' if acc['ok'] else 'FAIL'}"]
    for c in acc.get("checks", []):
        mark = "ok" if c["ok"] else ("RED" if c.get("hard") else "soft")
        detail = f":{c['detail']}" if c.get("detail") else ""
        parts.append(f"{c['name']}={mark}{detail}")
    return " ".join(parts)


def write_metrics(repo: str, record: dict) -> str:
    """Append one JSON line to <handoff>/METRICS.jsonl; returns the path written."""
    import homo_lib as L
    d = Path(L.handoff_dir())
    if not d.is_absolute():
        d = Path(repo) / d
    d.mkdir(parents=True, exist_ok=True)
    record = {"at": _now(), **record}
    p = d / "METRICS.jsonl"
    with open(p, "a", encoding="utf-8") as fh:
        fh.write(json.dumps(record, ensure_ascii=False) + "\n")
    return str(p)
