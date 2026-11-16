#!/usr/bin/env python3
"""Show what a role's agents ACTUALLY did, from Cline's own session log.

RESULT.md is the coder's claim; the gate's exit code is the proof; this is the transcript in
between -- the tool calls, in order, with their inputs. Use it when a round "succeeded" but
the tree does not look touched, or when you want to know which files a coder really read.

  ./hetero_trace.py                 # newest coder session
  ./hetero_trace.py planner         # newest planner session
  ./hetero_trace.py coder -n 40     # more events
  ./hetero_trace.py coder --tools   # tool calls only
  ./hetero_trace.py coder --last 3  # the 3 most recent sessions

Layout: --data-dir D stores sessions at D/sessions/<id>/<id>.messages.json, whose "messages"
array carries the conversation. `clite history` cannot show these: it has --config but no
--data-dir, so it only ever reads the shared ~/.cline state.
"""
from __future__ import annotations

import argparse
import glob
import json
import os
import sys
from pathlib import Path

import hetero_lib as H

ROLE_DIRS = {"coder": H.CODER_DIR, "worker": H.CODER_DIR, "planner": H.PLANNER_DIR}


def newest_sessions(role_dir: str, count: int) -> list[Path]:
    base = Path(H.data_dir_for(role_dir)) / "sessions"
    if not base.exists():
        return []
    dirs = [p for p in base.iterdir() if (p / f"{p.name}.messages.json").exists()]
    return sorted(dirs, key=lambda p: p.stat().st_mtime, reverse=True)[:count]


def events(path: Path) -> list[dict]:
    """Flatten one session file into (role, kind, text) triples in order."""
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except Exception as exc:  # noqa: BLE001
        return [{"role": "?", "kind": "unreadable", "text": str(exc)}]
    out = []
    for msg in data.get("messages") or []:
        role = msg.get("role") or "?"
        content = msg.get("content")
        blocks = content if isinstance(content, list) else [{"type": "text", "text": str(content or "")}]
        for b in blocks:
            if not isinstance(b, dict):
                continue
            kind = b.get("type") or "?"
            # Verified block shapes: {"type":"tool_use","name":...,"input":{...}} and
            # {"type":"tool_result","content":...}. Older Cline builds used toolName/output.
            if kind == "tool_use":
                text = f"{b.get('name') or b.get('toolName') or '?'} " \
                       f"{json.dumps(b.get('input') or {}, ensure_ascii=False)[:150]}"
            elif kind == "tool_result":
                text = str(b.get("content") or b.get("output") or b.get("result") or "")[:200]
            else:
                text = str(b.get("text") or "")
            out.append({"role": role, "kind": kind, "text": text.strip()})
    return out


def main() -> int:
    ap = argparse.ArgumentParser(description="Dump a role's newest Cline session.")
    ap.add_argument("role", nargs="?", default="coder", choices=sorted(ROLE_DIRS))
    ap.add_argument("-n", "--num", type=int, default=20, help="events to show (default 20)")
    ap.add_argument("--tools", action="store_true", help="tool calls/results only")
    ap.add_argument("--last", type=int, default=1, help="how many recent sessions to list")
    args = ap.parse_args()

    role_dir = ROLE_DIRS[args.role]
    sessions = newest_sessions(role_dir, max(1, args.last))
    if not sessions:
        print(f"[trace] no sessions under {Path(H.data_dir_for(role_dir)) / 'sessions'}")
        print("        run a round first (./hetero_orch.py \"...\"), and check --planner-config/--coder-config")
        return 1

    for i, sess in enumerate(sessions):
        sid = sess.name
        print(f"=== {args.role} session {sid}"
              f"  (mtime {int(sess.stat().st_mtime)}) ===" if i == 0
              else f"=== {args.role} session {sid} ===")
        evs = events(sess / f"{sid}.messages.json")
        if args.tools:
            evs = [e for e in evs if e["kind"].startswith("tool")]
        shown = evs[-args.num:]
        for e in shown:
            line = e["text"].replace("\n", " ")[:170]
            print(f"  [{e['role']}/{e['kind']}] {line}")
        total = len(evs)
        print(f"  ({len(shown)} of {total} events shown"
              f"{f'; {total - len(shown)} earlier omitted' if total > len(shown) else ''})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
