#!/usr/bin/env python3
"""Re-verify a manifest's items by replaying their OWN step0 POSTCHECK blocks.

Why this exists. The phase ledger records "B1a landed". That is a CLAIM, and this project has
been burned by every kind of claim: B1a and B1b scored NEEDS-REVIEW (FAIL) with all four of
their postchecks green, because the CHECKER was wrong and the ledger recorded the score, not
the state; B2b landed by hand after its round was killed by funding arithmetic; and four
"landed" items were re-dispatched by `--part-b` for ~4.4 h because nothing in the manifests
declared them done. A ledger line is evidence of what a scorer printed. It is not evidence of
what the tree contains.

So the standing rule for this repo, and the first thing a fresh context window must do:
**a landed item is landed only if its own POSTCHECK block is green against the current tree.**
Replay the checks, do not read the verdict.

Two directions, both required:

  --expect landed     every selected item fully green. The "is it really landed" gate.
  --expect unlanded   every selected item has AT LEAST ONE red check. This is the control, and
                      it is the half that keeps the other half honest: PHASE_B.md rule 0 says a
                      feature-asserting check that is green BEFORE the feature exists is a
                      defect in the manifest. A gate nobody ever watches go red is not a gate.

An item with ZERO postchecks is reported as unverifiable and fails --expect landed: an item that
cannot be checked cannot be certified. (The old `STATUS: landed` key did exactly that -- it
scored DONE while printing postchecks it never ran, a manifest that lies about its rounds.)

Read-only by convention: postchecks are assert-style commands by contract, and this tool runs
exactly the same strings the phase driver runs at the end of a round -- nothing more. It builds
nothing and commits nothing.
"""
from __future__ import annotations

import argparse
import contextlib
import io
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parents[2]   # REPO ROOT: --repo default, manifest paths, handoff dir
sys.path.insert(0, str(Path(__file__).resolve().parent))   # the MODULE dir, where the siblings live

import hetero_lib as H          # noqa: E402
import hetero_phase as P        # noqa: E402

# The Part B slate, in dispatch order. Kept here (not re-typed into prompts) so the operator's
# copy-paste ritual cannot drift from what hetero_overnight.py --part-b dispatches.
PART_B = ["PHASE_B1.md", "PHASE_B2.md", "PHASE_B3.md",
          "PHASE_B4.md", "PHASE_B5.md", "PHASE_B6.md"]


def select(manifests: list[Path], want: list[str], verify_rows_only: bool) -> list[tuple[Path, dict]]:
    """Items across manifests, in manifest order, filtered by --item and/or DRIVER: verify."""
    picked: list[tuple[Path, dict]] = []
    for mf in manifests:
        for item in P.parse_manifest(mf):
            name = item["ITEM"]
            if not name:
                continue
            if want and name not in want:
                continue
            if verify_rows_only and P.driver_of(item) != "verify":
                continue
            picked.append((mf, item))
    return picked
def prior_attempt(repo: str, item_id: str, hist: dict) -> bool:
    """Was this item ATTEMPTED before? Two sources, because one of them goes missing.

    PHASE_METRICS.jsonl is the primary record, and it has a hole: a round that dies before
    scoring writes NO record. B4b ran twice, produced work, and never scored -- so the
    metrics say it has never run, and the audit would dispatch it blind and pay to rebuild
    what its two attempts already put in the tree. The preserved --cascade copies under
    ~/.cache/hetero_phase/halted/ are the second source, and they exist precisely for the
    rounds that died mid-write.
    """
    return item_id in hist or bool(P.halted_dir(repo, item_id))


def audit_rows(manifests: list[Path], repo: str, measure: bool = True) -> list[dict]:
    """Classify every item BEFORE a single agent leg runs.

    The queue used to know only what a round scored, never what the tree contains, so an
    item that landed by rescue was still described as a full round and a relaunch paid ~1 h
    to redo it. Six hours of that happened in one night (B3, B4a, B5a). This is the answer
    to "what is already done, and what would a relaunch burn?" -- asked before dispatch,
    not discovered at 04:00.

    Classes:
      VERIFY-ROW   marked DRIVER: verify -- costs 0.1 s, measures, dispatches nothing
      LANDED       all postchecks green AND a recorded prior attempt proves the checks
                   could be red -- a relaunch would be pure redo. Mark it.
      VACUOUS-GREEN all green, never dispatched. Green here means GUARDS, not features:
                   B6b shows 4/7 green and has never run. Must be dispatched.
      PARTIAL      some green, some red, with a prior attempt -- finish it, do not rebuild
                   it. The driver seeds the round with the green/red split.
      UNBUILT      nothing green that is a feature check -- dispatch blind.
      NO-CHECKS    declares no POSTCHECK block: nothing measures its own goal. It cannot be
                   verified, so it cannot be trusted as landed.
    """
    hist = P.history_items(repo)
    rows: list[dict] = []
    for mf in manifests:
        for item in P.parse_manifest(mf):
            name = item["ITEM"]
            if not name:
                continue
            leg = int((item.get("TIMEOUT") or "1800").strip().split()[0] or 1800)
            drv = P.driver_of(item)
            row = {"item": name, "title": item["TITLE"], "manifest": str(mf),
                   "driver": drv, "leg": leg, "green": 0, "total": len(item["postchecks"]),
                   "history": prior_attempt(repo, name, hist),
                   "halted": P.halted_dir(repo, name)}
            if drv == "verify":
                row["cls"], row["cost"] = "VERIFY-ROW", 0.0
            elif drv in ("manual", "none", "cline"):
                row["cls"], row["cost"] = "MANUAL", 0.0
            elif not item["postchecks"]:
                row["cls"], row["cost"] = "NO-CHECKS", 2 * leg
            elif not measure:
                row["cls"], row["cost"] = "UNMEASURED", 2 * leg
            else:
                with contextlib.redirect_stdout(io.StringIO()):
                    res = P.run_postchecks(item, repo)
                green = sum(1 for r in res if r["ok"])
                row["green"], row["total"] = green, len(res)
                if green == len(res):
                    row["cls"] = "LANDED" if row["history"] else "VACUOUS-GREEN"
                    row["cost"] = 2 * leg if row["cls"] == "LANDED" and drv != "verify" else 0.0
                elif green and row["history"]:
                    row["cls"], row["cost"] = "PARTIAL", 2 * leg
                else:
                    row["cls"], row["cost"] = "UNBUILT", 2 * leg
            rows.append(row)
    return rows


def print_audit(rows: list[dict]) -> float:
    print(f"\n{'item':6} {'class':14} {'checks':8} {'history':8} {'relaunch cost':16} title")
    print("-" * 96)
    redo = 0.0
    for r in rows:
        cost = (f"{r['cost'] / 3600:.1f}h" if r["cost"] else "0.1s")
        if r["cls"] == "LANDED" and r["driver"] != "verify":
            cost += " REDO"
            redo += r["cost"]
        checks = f"{r['green']}/{r['total']}"
        print(f"{r['item']:6} {r['cls']:14} {checks:8} "
              f"{('yes' if r['history'] else 'no'):8} {cost:16} {r['title'][:34]}")
    print("-" * 96)
    print(f"landed-but-unmarked work a naive relaunch would REDO: {redo / 3600:.1f} hours"
          + ("   -> mark it: python3 hetero/lib/hetero_replay.py --part-b --mark --yes" if redo else ""))
    return redo


def do_mark(rows: list[dict], root: Path, apply: bool) -> int:
    targets = [r for r in rows if r["cls"] == "LANDED" and r["driver"] != "verify"]
    if not targets:
        print("[replay] nothing to mark: no item is LANDED with proof and unmarked")
        return 0
    if not apply:
        print("[replay] would mark (dry run, nothing written):")
        for r in targets:
            print(f"  {r['item']:6} {r['green']}/{r['total']} green, prior attempt on record"
                  f"  ->  {r['manifest']}")
        print("[replay] re-run with --yes to write DRIVER: verify into those blocks")
        return 0
    bad = 0
    for r in targets:
        wrote, msg = P.mark_verify(root / r["manifest"], r["item"])
        print(f"[replay] {'MARKED ' if wrote else 'NOT MARKED'} {msg}")
        bad += 0 if wrote else 1
    print("[replay] commit the manifest change: every later run costs 0.1s per item, not ~1h")
    return 1 if bad else 0





def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--manifest", action="append", default=[],
                    help="a manifest to replay (repeatable)")
    ap.add_argument("--part-b", action="store_true",
                    help=f"the Part B slate: {', '.join(PART_B)}")
    ap.add_argument("--item", default="",
                    help="comma-separated item ids to restrict to (B1a,B2b)")
    ap.add_argument("--verify-rows", action="store_true",
                    help="only items carrying DRIVER: verify (the landed set)")
    ap.add_argument("--expect", choices=["landed", "unlanded"], default="",
                    help="landed: all green. unlanded: at least one red each (the control). "
                         "omit for a report that cannot certify anything.")
    ap.add_argument("--audit", action="store_true",
                    help="classify EVERY item before any agent leg runs: VERIFY-ROW / LANDED / "
                         "VACUOUS-GREEN / PARTIAL / UNBUILT / NO-CHECKS, with the relaunch "
                         "cost of each. This is the 'what is already built, and what would a "
                         "relaunch burn?' question, asked before dispatch")
    ap.add_argument("--mark", action="store_true",
                    help="write DRIVER: verify into every item the audit proved LANDED (needs "
                         "--yes to write; without --yes it prints what it would do). Never "
                         "writes STATUS: landed")
    ap.add_argument("--yes", action="store_true", help="confirm a --mark write")
    ap.add_argument("--repo", default=str(HERE), help="working directory (default: repo root)")
    args = ap.parse_args()

    root = H.handoff_dir()
    manifests = [Path(m) for m in args.manifest]
    if args.part_b:
        manifests += [HERE / root / n for n in PART_B]
    if not manifests:
        print("[replay] nothing to do: pass --manifest PATH and/or --part-b")
        return 2

    want = [w.strip() for w in args.item.split(",") if w.strip()]

    if args.audit or args.mark:
        repo_root = str(Path(args.repo).resolve())
        rows = audit_rows(manifests, repo_root)
        print_audit(rows)
        if args.mark:
            # Resolve against the REAL repo root, not the default 0.5 handoff dir: --mark
            # must reach 0.6/0.7 manifests too. r["manifest"] is the path as passed
            # (repo-relative), so repo_root / it is the manifest. The old form pinned the
            # root to handoff_dir() (0.5) and joined the basename, so marking a 0.7 item
            # looked in .summaries/0.5/<name> and crashed (FileNotFoundError).
            return do_mark(rows, Path(args.repo).resolve(), args.yes)
        return 0

    picked = select(manifests, want, args.verify_rows)
    if not picked:
        # Selecting nothing is not passing: a filter that matches no item certifies every item.
        print(f"[replay] NO ITEMS SELECTED (manifests={len(manifests)} "
              f"item={want or 'all'} verify_rows={args.verify_rows}) -- refusing to certify "
              f"an empty selection")
        return 1

    repo = str(Path(args.repo).resolve())
    print(f"[replay] {len(picked)} item(s), repo={repo}")
    print("[replay] replaying each item's OWN postchecks -- the ledger's verdict is not evidence")

    rows: list[tuple[str, int, int, int]] = []   # name, green, red, total
    for mf, item in picked:
        name, title = item["ITEM"], item["TITLE"]
        checks = item["postchecks"]
        print("\n" + "=" * 74)
        print(f"### {name}: {title}   ({mf.name}, {len(checks)} check(s), "
              f"DRIVER={P.driver_of(item) or '-'} STATUS={item['STATUS'] or '-'})")
        print("=" * 74)
        if not checks:
            print("[replay] NO POSTCHECKS -- this item cannot be verified in either direction")
            rows.append((name, 0, 0, 0))
            continue
        results = P.run_postchecks(item, repo)
        green = sum(1 for r in results if r["ok"])
        red = len(results) - green
        rows.append((name, green, red, len(results)))
        print(f"--- {name}: {green}/{len(results)} green, {red} red")
        if args.expect == "unlanded" and green:
            print(f"[replay] SUSPECT (rule 0): {green} check(s) green on an item expected "
                  f"UNBUILT -- a feature-asserting check that passes before the feature is a "
                  f"defect in the manifest")

    print("\n" + "=" * 74)
    print("### SUMMARY")
    print("=" * 74)
    for name, green, red, total in rows:
        if total == 0:
            verdict = "UNVERIFIABLE (no postchecks)"
        elif green == total:
            verdict = "ALL GREEN"
        elif red == total:
            verdict = "ALL RED"
        else:
            verdict = "MIXED"
        print(f"  {name:6s} {green:2d}/{total:<2d} green  {red:2d} red   {verdict}")

    if not args.expect:
        print("\n[replay] report only -- no --expect, so this run certifies NOTHING")
        return 0
    if args.expect == "landed":
        bad = [n for n, g, r, t in rows if t == 0 or g != t]
        if bad:
            print(f"\n[replay] NOT LANDED (checks red or missing): {', '.join(bad)}")
            return 1
        print(f"\n[replay] LANDED -- {len(rows)} item(s) green under their own postchecks")
        return 0
    bad = [n for n, g, r, t in rows if t == 0 or r == 0]
    if bad:
        print(f"\n[replay] CONTROL FAILED -- expected UNBUILT, fully green: {', '.join(bad)} "
              f"(rule 0: a green gate over an unbuilt feature is a lie in the manifest)")
        return 1
    print(f"\n[replay] CONTROL PASSED -- every expected-unbuilt item has at least one red check")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

