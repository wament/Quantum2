#!/usr/bin/env python3
"""Think-stall watchdog (added 2026-12-05): alert-only, never kills.

The idle bug: the LLM produces narration/reasoning ("I'm about to go act"),
but never follows through with a tool_use. The transcript freezes after that
narration. This is a DIFFERENT signature from the existing watchdogs:

  transcript_empty_tail: last message is assistant with NO content blocks at all.
  --stall-minutes: transcript mtime frozen (silence).

This one: latest assistant turn has text/reasoning content but no tool_use,
AND the transcript mtime has been frozen for a threshold.

Alert-only per operator confirmation (2026-12-05): the heartbeat detects and
prints the signature; the phase driver's existing retry handles the actual
cancel/restart. No active kill from the heartbeat.
"""
from __future__ import annotations

import json
import os
import sys
import time
from pathlib import Path

# Session dirs (same pattern as hetero_phase.py / hetero_lib.py).
PLANNER_SESSIONS = os.environ.get("HETERO_PLANNER_SESSIONS") \
    or (Path(os.path.expanduser("~/.cline-planner")) / "state" / "sessions")
CODER_SESSIONS = os.environ.get("HETERO_CODER_SESSIONS") \
    or (Path(os.path.expanduser("~/.cline-worker")) / "state" / "sessions")

# Threshold: 600 seconds (10 minutes), tuned for the framework's false-positive
# history (B2c at 745s, R4 at 2042s). Alert-only, so no kill.
THINK_STALL_SECONDS = 600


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


def think_stall(path: str, threshold: float) -> bool:
    """True when the latest assistant turn has text/reasoning content but no tool_use,
    AND the transcript mtime has been frozen for threshold seconds."""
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
    # Latest assistant turn has content blocks (text/reasoning) — the model was thinking.
    # But no tool_use — the model said it would act but didn't.
    content = last.get("content") or []
    has_text = False
    has_tool = False
    for b in content:
        if isinstance(b, dict):
            t = b.get("type")
            if t == "text" or t == "thinking":
                has_text = True
            if t == "tool_use":
                has_tool = True
    # Signature: has text/reasoning, no tool_use.
    if has_text and not has_tool:
        # AND transcript mtime frozen for threshold seconds.
        try:
            m = Path(path).stat().st_mtime
        except OSError:
            return False
        now = time.time()
        if now - m > threshold:
            return True
    return False


def main() -> None:
    """Check both planner and coder transcripts for the think-stall signature.
    Prints an alert line when detected. Alert-only, never kills."""
    for role, base in (("planner", PLANNER_SESSIONS), ("coder", CODER_SESSIONS)):
        m, path = _newest_transcript(base)
        if m < 0:
            continue
        if think_stall(path, THINK_STALL_SECONDS):
            print(f"[think-stall] {role} transcript ({Path(path).name}) has been "
                  f"thinking without tool_use for {int(time.time() - m)}s — "
                  f"the model said it would act but never wrote the next tool call.")
        else:
            # No alert. Print nothing (or print "no think-stall" if verbose).
            pass
    # If no alert fired, print nothing. Alert-only.


if __name__ == "__main__":
    main()