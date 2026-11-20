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
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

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

