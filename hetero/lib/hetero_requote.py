#!/usr/bin/env python3
"""hetero_requote.py -- rewrite every READ_BUDGET size in a manifest from the tree.

WHY THIS EXISTS. A manifest's READ_BUDGET is the coder's map of what each file costs,
and the coder TRUSTS it: it decides what to open whole, what to read by range, and what
never to open. The planner transcribes those numbers ONCE. Then an item LANDS, grows a
file, and every later manifest quoting that file is under-billed (trap 40). Measured
2026-11-24, the second 0.6 night: 13 quoted sizes across 6 of the 9 live manifests were
stale -- `include/PresentationLayout.hpp` claimed 5,771 tok against an actual 7,836
(grown by C1c's rescue commit 81e1303), `tests/test_progress_tab.cpp` claimed 2,023
against 6,014, `src/StatsDashboard.cpp` 10,316 against 14,136. The read-budget probe
BLOCKS on under-billing, so C2c, C2b, C2a and C1d each died at PREFLIGHT in ~0.7 s with
**no leg ever run**. That is the gate working -- and it is also a queue that cannot
start, on numbers nobody chose. The probe is the diagnosis; this is the cure: the
numbers are mechanically knowable, so measure them at launch and at item start instead
of transcribing them and hoping.

ONE PARSER, NOT TWO. Claims are found with `hetero_healthcheck.RB_CLAIM_RE` and scoped
with `hetero_healthcheck.live_blocks`, IMPORTED, not re-implemented. Trap 41: when a
rule lives in two places, a control over one cannot see the other; if this tool and the
probe disagreed about what a claim is, the tool would "fix" numbers the probe never
measured and the launch would still halt.

WHAT IT REFUSES TO DO
  * Never touches a `DRIVER: verify` / `STATUS: landed` row -- no leg reads those
    numbers (trap 18's family), and rewriting a landed manifest rewrites history.
  * Never invents a number for a path not in the tree: the probe calls those `missing`,
    and they are a manifest defect for a human, not a re-measure.
  * Never INVENTS an `Estimated read N tok.` total. It raises one that has fallen below
    the sum of the item's own whole-read claims up to that sum, and no higher. That
    total is the whole-read set PLUS range allowances stated in prose ("then +/-40 ...
    ~= 600 tok"), which no regex recovers -- so the true number is unknowable here and
    the tool sets only the floor it can PROVE. A manifest whose estimate sits under its
    own declared reads (measured 2026-11-24: C1d 15,684 < 21,700; C2b 12,060 < 16,049)
    tells the coder to buy a read its own file list forbids, and the coder spends the
    round discovering that -- which is the `read_budget` FAIL that put C4b in the
    NEEDS-REVIEW column on 2026-11-24 with all 5 of its postchecks green.

Usage:
  ./hetero_requote.py --check [files...]   # report; exit 1 if any live claim is stale
  ./hetero_requote.py [files...]           # rewrite in place (atomic, mode preserved)
  ./hetero_requote.py --json ...           # machine-readable, for the launcher
Default files: every .summaries/0.*/PHASE_*.md.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import sys
from pathlib import Path

import hetero_healthcheck as HC

HERE = Path(__file__).resolve().parents[2]   # REPO ROOT (see hetero_healthcheck.HERE)
TOL = HC.RB_TOLERANCE


def _actual(path: Path) -> int:
    """Tokens, measured exactly as the probe measures them: bytes // 4."""
    return len(path.read_text(encoding="utf-8", errors="replace")) // 4


EST_RE = re.compile(r"Estimated read\s*~?([\d,]+)\s*tok")


def whole_read_sum(blk: str) -> int:
    """What the item's declared `whole` reads cost in the tree TODAY.

    This is the honest predictor of the round's spend, and the floor of its own
    estimate: the true `Estimated read` total is this set PLUS the prose range
    allowances, so it is provably >= whole_read_sum. Only files that exist count --
    a phantom path is the probe's `missing`, never a number to sum.
    """
    total = 0
    for m in HC.RB_CLAIM_RE.finditer(blk):
        head = blk[max(0, m.start()):m.end() + 12].lower()
        if "whole" not in head:
            continue
        p = HERE / m.group(1)
        if p.is_file():
            total += _actual(p)
    return total


def plan(man: Path) -> list[dict]:
    """Every claim in a manifest's DISPATCHING rows that no longer matches the tree.

    NO LIVE BLOCKS == NOTHING TO DO. A manifest whose every row is `DRIVER: verify` /
    `STATUS: landed` dispatches no leg, so nobody reads its numbers. Falling back to the
    whole text in that case -- which the first version did -- rewrites landed history:
    measured 2026-11-24, running the cure over the default file set rewrote
    `CMakeLists.txt whole (8,986)` -> `(3,385)` in `.summaries/0.5/PHASE_B1.md`, a landed
    0.5 verify row, because `live_blocks()` returns 0 blocks for that manifest. Rewriting a
    record is trap 18's family, and the record here is the number a past round was
    dispatched with.
    """
    text = man.read_text(encoding="utf-8")
    blocks = HC.live_blocks(man)
    if not blocks:
        return []
    out: list[dict] = []
    for blk in blocks:
        for m in HC.RB_CLAIM_RE.finditer(blk):
            path, num, suffix = m.group(1), m.group(2).replace(",", ""), m.group(3)
            claimed = int(num) * (1000 if suffix.lower() == "k"
                                  else 1000 * 1000 if suffix.lower() == "m" else 1)
            p = HERE / path
            if not p.is_file():
                continue                    # `missing` is the probe's call, not ours
            act = _actual(p)
            if abs(act - claimed) / max(act, 1) > TOL:
                out.append({"file": path, "claimed": claimed, "actual": act,
                            "span": m.span(2), "suffix": suffix,
                            "direction": "under" if act > claimed else "over"})
        # The hand-written total, reported as an edit at its provable floor. Spans are
        # per BLOCK, matching rewrite(): spans over a JOINED string do not address the
        # file, and a plan whose spans lie about position is a plan rewrite() cannot use.
        est = EST_RE.search(blk)
        total = whole_read_sum(blk)
        if est and total:
            claimed = int(est.group(1).replace(",", ""))
            if claimed < total:
                out.append({"file": "Estimated read", "claimed": claimed, "actual": total,
                            "span": est.span(1), "suffix": "",
                            "direction": "under", "kind": "estimate"})
    return out


def estimates(man: Path) -> list[dict]:
    """Hand-written `Estimated read N tok.` lines now BELOW the sum of the item's own
    whole-read claims. These ARE rewritten, up to that sum and no higher: the true total
    is the whole-read set PLUS the planner's prose range allowances, so the sum is a
    provable lower bound. The number can still be too low after the fix; it can no
    longer contradict the manifest's own file list."""
    out = []
    for blk in HC.live_blocks(man):
        total = whole_read_sum(blk)
        est = EST_RE.search(blk)
        if est and total:
            claimed = int(est.group(1).replace(",", ""))
            if claimed < total:
                out.append({"claimed": claimed, "whole_sum": total})
    return out

def rewrite(man: Path, *, apply: bool = True) -> list[dict]:
    """Replace every stale claim in the manifest's DISPATCHING rows with the measured
    number, preserving the text shape (comma-grouped, same suffix style).

    Spans are computed per BLOCK, not over the joined text: `live_blocks` returns block
    bodies, and a span inside a joined string does not address the file. Each block is
    located with a forward-moving cursor so two identical blocks cannot both map to the
    first occurrence and rewrite one region twice.
    """
    text = man.read_text(encoding="utf-8")
    blocks = HC.live_blocks(man)
    if not blocks:
        return []                      # see plan(): no live rows, nothing to rewrite
    edits: list[tuple[int, int, str, dict]] = []
    cur = 0
    for blk in blocks:
        off = text.find(blk, cur)
        if off < 0:
            off = text.find(blk)
            if off < 0:
                continue
        cur = max(cur, off + len(blk))
        for m in HC.RB_CLAIM_RE.finditer(blk):
            path, num, suffix = m.group(1), m.group(2).replace(",", ""), m.group(3)
            claimed = int(num) * (1000 if suffix.lower() == "k"
                                  else 1000 * 1000 if suffix.lower() == "m" else 1)
            p = HERE / path
            if not p.is_file():
                continue
            act = _actual(p)
            if abs(act - claimed) / max(act, 1) > TOL:
                s, e = m.span(2)
                new = (f"{round(act / 1000)}k" if suffix.lower() == "k"
                       else f"{act / 1_000_000:.1f}m" if suffix.lower() == "m"
                       else f"{act:,}")
                edits.append((off + s, off + e, new,
                              {"file": path, "claimed": claimed, "actual": act,
                               "direction": "under" if act > claimed else "over"}))
        # The hand-written total, raised to the measured floor and no higher. The true
        # total is this set PLUS the prose range allowances, so whole_read_sum() is a
        # provable LOWER bound: raising to it can only make the number less wrong, and
        # it can never overstate what the round will read.
        est = EST_RE.search(blk)
        total = whole_read_sum(blk)
        if est and total:
            claimed = int(est.group(1).replace(",", ""))
            if claimed < total:
                s, e = est.span(1)
                edits.append((off + s, off + e, f"{total:,}",
                              {"file": "Estimated read", "claimed": claimed,
                               "actual": total, "direction": "under",
                               "kind": "estimate"}))
    if not edits:
        return []
    if apply:
        out = text
        for s, e, new, _ in sorted(edits, key=lambda x: -x[0]):
            out = out[:s] + new + out[e:]
        mode = os.stat(man).st_mode
        tmp = man.with_name(man.name + ".requote.tmp")
        tmp.write_text(out, encoding="utf-8")
        os.chmod(tmp, mode)          # open()/mkstemp ships 0600; keep the manifest readable
        os.replace(tmp, man)
    return [e[3] for e in edits]


def main() -> int:
    ap = argparse.ArgumentParser(prog="hetero_requote.py",
                                 description=__doc__.splitlines()[0])
    ap.add_argument("files", nargs="*",
                    help="manifests (default: every .summaries/0.*/PHASE_*.md)")
    ap.add_argument("--check", action="store_true",
                    help="report only; exit 1 if any live claim is stale")
    ap.add_argument("--json", dest="as_json", action="store_true",
                    help="machine-readable report, for the launcher")
    args = ap.parse_args()

    if args.files:
        mans = [Path(f).resolve() for f in args.files]
    else:
        mans = sorted(HERE.glob(".summaries/0.*/PHASE_*.md"))
    mans = [m for m in mans if m.is_file() and "LEDGER" not in m.name]

    report: list[dict] = []
    total = 0
    for man in mans:
        rows = plan(man)
        if not rows:
            continue
        total += len(rows)
        applied = rewrite(man, apply=not args.check)
        rel = str(man.relative_to(HERE))
        report.append({"manifest": rel, "stale": len(rows),
                       "applied": len(applied), "rows": rows})
        if not args.as_json:
            tail = " -> rewritten" if applied and not args.check else " (check only)"
            print(f"{rel}: {len(rows)} stale claim(s){tail}")
            for r in rows:
                print(f"    {r['file']:34} {r['claimed']:>8,} -> {r['actual']:,} tok"
                      f"  ({r['direction']})")

    ests: list[dict] = []
    for man in mans:
        for e in estimates(man):
            ests.append({"manifest": str(man.relative_to(HERE)), **e})
    if ests:
        print("[requote] NOTE: hand-written `Estimated read` line(s) were BELOW the sum of")
        print("          that item's own whole-read claims, and are raised to that floor:")
        print("          the true total is the whole-read set PLUS the planner's prose")
        print("          range allowances, so the floor is a provable lower bound -- the")
        print("          number can still be too low, it can no longer be self-contradictory.")
        for e in ests:
            print(f"          {e['manifest']:34} estimated {e['claimed']:,} < whole-reads"
                  f" {e['whole_sum']:,} tok")

    if args.as_json:
        print(json.dumps({"stale_total": total, "manifests": report,
                          "estimates": ests}, indent=1))

    if args.check and total:
        print(f"[requote] {total} stale claim(s). Run ./hetero_requote.py to fix them, then")
        print("          ./hetero_healthcheck.py -- the read-budget probe BLOCKS the launch")
        print("          on under-billing, and a PREFLIGHT halt runs NO leg (trap 40).")
        return 1
    if not args.as_json:
        print("[requote] OK" if not total
              else f"[requote] {total} claim(s) re-measured from the tree")
    return 0


if __name__ == "__main__":
    sys.exit(main())
