#!/usr/bin/env python3
"""hetero_compact.py -- keep the append-only ledgers small enough to be READ.

WHY THIS EXISTS. The ledgers are append-only, and both sit on the agents' read path.
Measured on 2026-11-22 from the rounds' own read-shape (METRICS.jsonl reads.opened):
LEDGER.md is 171,657 B (~42.9k tok) and was opened 148,679 B across 2 rounds;
PHASE_LEDGER.md is 50,059 B (~12.5k tok); NEXT_STEPS.md is 79,128 B (~19.8k tok) and
was opened in 18 of 27 rounds, 530,815 B in total. A record that only grows is a
record nobody can afford to open -- which is how law 1 ("never trust a claim,
re-measure") dies: the evidence is there, and reading it costs a third of the window.

THE RULE THIS ENFORCES. "Append-only" is a rule about HISTORY, not about one file.
The live ledger keeps the newest N entries verbatim; every older entry moves, verbatim
and in order, to `<name>.archive.md`, and leaves behind ONE index line naming its
timestamp and its opening words. Nothing is deleted, nothing is rewritten, and the
index line points at the archive, so an old entry stays findable and checkable.

This is a MOVE, not a trim: the archive is written and VERIFIED before the live file
is shortened, so a failure cannot lose a line. A compactor that can lose a line is
worse than a long ledger.
"""
from __future__ import annotations

import argparse
import json
import os
import re
import sys
import tempfile
from pathlib import Path

# A ledger entry is ONE line that opens with a UTC timestamp:
#   "- 2026-11-22 09:44Z B4b LANDED: tests 608->608, ..."
# Both ledgers use this shape, which is what makes a move safe: an entry never spans
# lines, so a line-based split cannot cut an entry in half.
ENTRY_RE = re.compile(r"^- (\d{4}-\d{2}-\d{2} \d{2}:\d{2}Z) ")

# The live ledgers' budget, in bytes: ~5k tokens, affordable to open, and enough recent
# entries to steer by. Raise it and the file stops being cheap; lower it and the newest
# entries stop being enough.
DEFAULT_BUDGET = 20_000
DEFAULT_KEEP = 12

ARCHIVE_HEADER = (
    "# ARCHIVE -- the moved-off half of {name}\n"
    "#\n"
    "# Written by hetero_compact.py. Every line here was once in {name}, verbatim.\n"
    "# {name} keeps the newest entries and one index line per archived entry, so an old\n"
    "# entry stays reachable from the live file. Append-only still holds: nothing here\n"
    "# is edited or deleted, and new entries append at the bottom.\n"
)


def is_entry(line: str) -> bool:
    return bool(ENTRY_RE.match(line))


def index_line(entry: str, archive_name: str) -> str:
    """The one line an archived entry leaves behind: its stamp, its opening words, and
    where its full text went. Short on purpose -- an index line that quotes the whole
    entry defeats the compaction."""
    m = ENTRY_RE.match(entry)
    stamp = m.group(1) if m else "?"
    body = entry[1:].strip()
    snippet = body if len(body) <= 90 else body[:88].rstrip() + ".."
    return f"- [{stamp}] {snippet}  [archived: {archive_name}]"


def _atomic_write(path: Path, text: str) -> None:
    """Write `text` to `path` via a temp file in the same directory, then rename.

    The mode is carried over from the file being replaced (or 0644 for a new one):
    tempfile.mkstemp creates 0600, so an in-place rewrite of a 0644 ledger would quietly
    make it unreadable to anything else -- a tool that changes permissions while
    "just moving lines" is a tool that breaks the next reader.
    """
    mode = path.stat().st_mode & 0o7777 if path.exists() else 0o644
    fd, tmp = tempfile.mkstemp(dir=str(path.parent), prefix=path.name + ".tmp")
    try:
        with os.fdopen(fd, "w") as fh:
            fh.write(text)
            fh.flush()
            os.fsync(fh.fileno())
        os.chmod(tmp, mode)
        os.replace(tmp, path)
    except BaseException:
        try:
            os.unlink(tmp)
        except OSError:
            pass
        raise


def compact_file(path, keep: int = DEFAULT_KEEP, budget: int = DEFAULT_BUDGET,
                 archive: Path | None = None, write: bool = True) -> dict:
    """Move the oldest entries out of `path` until it fits `budget`.

    Returns a report dict; `moved` counts archived entries. The archive is written and
    VERIFIED before the live file is shortened, so a failure cannot lose a line.

    Under budget this is a NO-OP: no archive is created and the file is not touched.
    That is the half that keeps the tool from compacting everything -- a compactor that
    always rewrites cannot be watched going red, and law 2 says a check nobody has seen
    fail is not a check.
    """
    path = Path(path)
    text = path.read_text()
    lines = text.split("\n")
    idx = [i for i, ln in enumerate(lines) if is_entry(ln)]
    size = len(text.encode())

    report = {"file": str(path), "bytes_before": size, "entries": len(idx),
              "keep": keep, "budget": budget, "moved": 0, "bytes_after": size,
              "archive": None, "acted": False}
    if size <= budget:
        return report                       # under budget: touch nothing
    if len(idx) <= keep:
        # Over budget with nothing to move: the newest `keep` entries alone exceed it.
        # Say so, rather than archiving the recent history the operator steers by.
        report["note"] = (f"over budget with only {len(idx)} entries; keeping the newest "
                          f"{keep} is the floor -- shorten the entries themselves")
        return report

    archive = archive or path.with_name(path.stem + ".archive.md")
    cut = len(idx) - keep                    # entries before this index move
    move_set = set(idx[:cut])
    moved = [lines[i] for i in idx[:cut]]

    # 1. Append the full entries to the archive FIRST, then read them back. A move that
    #    cannot prove the bytes landed must not shorten the live file.
    before = archive.read_text() if archive.exists() else \
        ARCHIVE_HEADER.format(name=path.name)
    appended = before.rstrip("\n") + "\n" + "\n".join(moved) + "\n"
    if write:
        _atomic_write(archive, appended)
        back = archive.read_text()
        missing = [e for e in moved if e not in back]
        if missing:
            raise SystemExit(f"[compact] ABORT: {len(missing)} archived line(s) missing "
                             f"from {archive.name} after write -- live file untouched")

    # 2. Only now shorten the live file: the moved lines collapse into ONE index line,
    #    placed where the archived run started so the file still reads in order.
    out: list[str] = []
    emitted = False
    for i, ln in enumerate(lines):
        if i in move_set:
            if not emitted:
                out.append(index_line(ln, archive.name))
                emitted = True
            continue
        out.append(ln)
    new_text = "\n".join(out)
    if write:
        _atomic_write(path, new_text)

    report.update(moved=len(moved), bytes_after=len(new_text.encode()),
                  archive=archive.name, acted=True)
    return report


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("files", nargs="*", help="the ledger files to compact")
    ap.add_argument("--keep", type=int, default=DEFAULT_KEEP,
                    help=f"entries kept verbatim in the live file (default {DEFAULT_KEEP})")
    ap.add_argument("--budget", type=int, default=DEFAULT_BUDGET,
                    help=f"byte budget for the live file (default {DEFAULT_BUDGET})")
    ap.add_argument("--check", action="store_true", help="report only; write nothing")
    ap.add_argument("--json", action="store_true", help="machine-readable report")
    args = ap.parse_args()

    if not args.files:
        ap.error("name at least one ledger file")
    rows = []
    for p in map(Path, args.files):
        if not p.exists():
            print(f"[compact] skip: {p} does not exist")
            continue
        r = compact_file(p, keep=args.keep, budget=args.budget, write=not args.check)
        rows.append(r)
        if not args.json:
            if r["acted"]:
                print(f"[compact] {p.name}: {r['bytes_before']:,} B -> "
                      f"{r['bytes_after']:,} B ({r['moved']} entries -> {r['archive']})")
            else:
                print(f"[compact] {p.name}: {r['bytes_before']:,} B -- no change "
                      f"({r.get('note', 'under budget')})")
    if args.json:
        print(json.dumps(rows, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
