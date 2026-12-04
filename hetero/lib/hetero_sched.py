"""Scheduling layer 1: snapshot isolation for the READ-ONLY leg.

WHY THIS EXISTS. The harness runs one item as planner leg -> coder leg, serially, so exactly
one GPU generates at a time. Overlapping them (planner for item N+1 during the coder leg of
item N) is worth 1.51-2.02x on this box, measured off 178 logged items: the median item is
1,779 s, of which the planner leg is 600-900 s (hetero_phase.py's own docstring: "spends
10-15 minutes authoring TASK.md") and the coder leg is 879-1,179 s.

The blocker is a read-write conflict: the planner reads the working tree, and the coder is
editing it. Measured on this repo's 51 manifests, 57% of the 61 pipelining windows conflict
that way, and they are structured -- adjacent items in designed chains sharing hot files
(src/StatsDashboard.cpp, src/GameRenderer.cpp, include/PresentationLayout.hpp).

Scheduling alone cannot fix that: the conflicts sit on edges you are not allowed to cut,
because the chains are deliberate (PHASE_R1.md's GOAL: "Publish the contract in RESULT_R1.md
so R4's extracted draw helpers call it"). Ordering only recovers the 43% already clean.

SNAPSHOT ISOLATION RECOVERS 100%. Copy the tree, run the planner in the copy. The planner
reads a consistent snapshot; the coder writes the live tree; the two cannot collide, and no
reordering is required.

THE COST IS SMALL AND MEASURED. The source tree is 26 MB / 514 files. A tar copy of the repo
excluding the build tree (205 MB) and out/ (550 MB) is 127 MB in 1.14 s, and `git status`
works inside it -- so a leg that shells out to git sees the same HEAD and the same dirty
state it would have seen in place. Against a leg that runs for tens of minutes, 1.1 s is
noise.

HARDLINKS ARE A TRAP, AND THIS IS WHY THE COPY IS A COPY. `cp -al` is 47 ms and near-zero
disk, and it is WRONG here. It shares inodes, and `echo >> f`, `open(f, "w")` and
`open(f, "a")` write THROUGH the shared inode into the original file. Measured on this box:
appending to a hardlinked snapshot appended to src/StatsDashboard.cpp in the live repo. Only
tools that write new-file-then-rename (`sed -i`, most editors) break the link. A snapshot
that leaks writes on some tools and not others is a silent, intermittent corruptor -- the
worst class of bug in a harness that grades a tree. So: a real copy.

IT ALSO HARDENS A PROMISE THAT WAS ONLY A PROMISE. planner() runs in ACT mode on purpose
("Plan mode refuses read_file in a non-TTY session"), so the planner's read-only guarantee
is carried by the PROMPT, with --auto-approve true. A model that ignores the prompt writes
into its cwd. Pointed at a snapshot, that write lands in the snapshot and is thrown away.
Read-only by construction, not by request.

TASK.md NEEDS NO COPY-BACK. The orchestrator -- not the model -- writes TASK.md
(hetero_orch.py:510, `task_path.write_text(body)`), and it builds that path from the LIVE
cwd, which the caller passes unchanged. The model's TASK.md comes back as stdout text. So the
snapshot is write-only-from-the-model's-side and is discarded wholesale.

LAYER 2 AND 3 ARE NOT WIRED HERE. The gate below (reads_of / writes_of / window_is_safe /
plan) is the analysis that decides WHEN two legs may overlap; it ships as a printer only.
Overlapping the legs is layer 3, gated behind HETERO_PIPELINE, which this module ignores.

    HETERO_SNAPSHOT=1  run the planner leg in a tree snapshot (default 0 = today's behaviour)
    python hetero_sched.py <manifest...>   print the sprint's conflict plan; changes nothing
"""
from __future__ import annotations

import atexit
import contextlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

# The build tree and out/ are excluded: 755 MB of the 882 MB repo, both regenerated. The
# .git dir (95 MB) is KEPT on purpose -- a leg that shells out to git must see the same HEAD,
# and .summaries (6.2 MB) is KEPT because the planner's job is to read the ledger, CONTEXT.md
# and RESULT.md, which live there.
EXCLUDES = ("./build", "./out")

# Snapshots currently alive, so release() and atexit can clean up after a crash.
_LIVE: list[Path] = []


def enabled(env: str = "HETERO_SNAPSHOT") -> bool:
    """Layer 1's switch. OFF by default: the snapshot changes nothing until it is asked to."""
    return (os.environ.get(env) or "").strip().lower() in {"1", "true", "yes", "on"}
def make(repo: str, tag: str = "planner", verbose: bool = True) -> Path | None:
    """A real copy of `repo` minus EXCLUDES, in a temp dir. None when it could not be made.

    A tar pipe, not shutil.copytree: measured 1.14 s for 127 MB here, and `tar -p` preserves
    mtimes, which matters because the harness's watchdogs read file mtimes.
    """
    src = Path(repo).resolve()
    if not src.is_dir():
        return None
    dest = Path(tempfile.mkdtemp(prefix=f"hetero-snap-{tag}-"))
    t0 = time.time()
    excl = [f"--exclude={e}" for e in EXCLUDES]
    try:
        p1 = subprocess.Popen(["tar", "-cf", "-"] + excl + ["."], cwd=str(src),
                              stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        p2 = subprocess.Popen(["tar", "-xpf", "-"], cwd=str(dest),
                              stdin=p1.stdout, stderr=subprocess.DEVNULL)
        if p1.stdout is not None:
            p1.stdout.close()
        rc2 = p2.wait()
        rc1 = p1.wait()
    except OSError as e:
        if verbose:
            print(f"[sched] snapshot FAILED to start ({e}); the leg runs in place")
        shutil.rmtree(dest, ignore_errors=True)
        return None
    if rc1 != 0 or rc2 != 0:
        if verbose:
            print(f"[sched] snapshot FAILED (tar rc {rc1}/{rc2}); the leg runs in place")
        shutil.rmtree(dest, ignore_errors=True)
        return None
    _LIVE.append(dest)
    if verbose:
        print(f"[sched] snapshot for the {tag} leg: {dest} in {time.time() - t0:.1f}s "
              f"(excludes {', '.join(EXCLUDES)})")
    return dest


def release(path, verbose: bool = True) -> None:
    """Delete a snapshot made by make(). Idempotent; never raises."""
    p = Path(path)
    if p in _LIVE:
        _LIVE.remove(p)
    shutil.rmtree(p, ignore_errors=True)


@contextlib.contextmanager
def isolated_cwd(repo: str, tag: str = "planner"):
    """Yield the directory to run a read-only leg in: a snapshot when enabled, else `repo`.

    Degrades, never breaks: when the snapshot cannot be made the leg runs in place, exactly
    as it does today, with a line on the log. A leg that refuses to run because a temp dir
    could not be made is a worse outcome than a leg with a read-write conflict.
    """
    if not enabled():
        yield repo
        return
    snap = make(repo, tag)
    if snap is None:
        yield repo
        return
    try:
        yield str(snap)
    finally:
        release(snap)


def _cleanup() -> None:
    for p in list(_LIVE):
        shutil.rmtree(p, ignore_errors=True)
# ---------------------------------------------------------------------------
# The layer-2 gate. ANALYSIS ONLY: nothing in this section is called by the harness,
# and importing it changes no behaviour. It exists so the plan can be printed and
# argued over before anything is allowed to overlap.
#
# The window is planner(N+1) running DURING coder(N). WRITES(N) is the manifest's SCOPE
# list -- the harness already extracts it in hetero_phase.manifest_sets(). READS(N+1) is
# the path set declared in its READ_BUDGET. A window is safe when they do not meet.
# ---------------------------------------------------------------------------

SRC_EXT = r"(?:cpp|hpp|h|cc|hh|md|json|txt|py|cmake|in)"
PATH_RE = re.compile(rf"[A-Za-z0-9_.\-/]*[A-Za-z0-9_\-/]+\.{SRC_EXT}")

# Files a planner reading while a coder writes is BENIGN. CMakeLists.txt is the build
# graph: reading it while a TU is added sees a list one line short, which is what the
# next configure does anyway. tests/* is read for contract, not compiled by the planner.
# Measured: PHASE_A.md:A5 -> PHASE_B1.md:B1a conflicts ONLY on CMakeLists.txt, and that
# window is safe. Everything under src/ and include/ is HARD -- those are the hot files
# the chains are built on.
SOFT = ("CMakeLists.txt", "CMakePresets.json", ".clang-tidy", "README.md")
SOFT_PREFIX = ("tests/", "docs/", ".summaries/")


def _paths(text: str) -> set:
    out = set()
    for m in PATH_RE.finditer(text or ""):
        t = m.group(0).strip().lstrip("./")
        out.add(t)
    return out


def is_soft(p: str) -> bool:
    return p in SOFT or any(p.startswith(s) for s in SOFT_PREFIX)


def writes_of(item: dict) -> set:
    """The item's write set: its declared SCOPE, cleaned the way manifest_sets() cleans it."""
    import hetero_phase as P
    return {P._clean(p) for p in item.get("scope") or [] if P._clean(p)}


def reads_of(item: dict) -> set:
    """The item's declared read set, from READ_BUDGET. Undeclared survey reads are NOT here;
    that is exactly why layer 1 isolates by construction instead of trusting this list."""
    return _paths(item.get("READ_BUDGET") or "")


def window_is_safe(prev: dict, nxt: dict) -> tuple[bool, list]:
    """Can `nxt`'s planner run while `prev`'s coder runs? Returns (safe, hard collisions)."""
    shared = writes_of(prev) & reads_of(nxt)
    hard = sorted(p for p in shared if not is_soft(p))
    return (not hard), hard


def plan(items: list) -> list:
    """Per consecutive pair: {"pair", "safe", "hard", "conflict_free", "next_driver",
    "reason"}. A plan is advisory, never enforced.

    A window is `safe` only when BOTH hold: no read/write conflict, AND the next item has a
    planner leg to prefetch at all. Measured 2026-12-04: the plan reported "2 window(s), 2
    safe (100%)" for refactor1 phase A, layer 3 then declined EVERY window because R1, R2 and
    R3 all carry `DRIVER: verify` and run no planner leg, and the sprint delivered no
    speedup while the plan had claimed a 100% green light. A plan that approves windows the
    executor can never use is not advisory, it is misleading -- and the operator reads the
    plan, and the launch gate prints it. Conflict-freedom is one of two conditions, so it is
    kept separately (`conflict_free`) and the blocking one is named in `reason`.
    """
    import hetero_phase as P
    rows = []
    for a, b in zip(items, items[1:]):
        ok, hard = window_is_safe(a, b)
        drv = P.driver_of(b)
        has_leg = drv not in ("verify", "manual")
        if not ok:
            reason = f"read/write conflict: {sorted(hard)[:4]}"
        elif not has_leg:
            reason = (f"{b['ITEM']} is DRIVER: {drv} -- it runs no planner leg, so there is "
                      "nothing to overlap")
        else:
            reason = ""
        rows.append({"pair": f"{a['ITEM']}->{b['ITEM']}", "safe": bool(ok and has_leg),
                     "hard": hard, "conflict_free": bool(ok), "next_driver": drv,
                     "reason": reason})
    return rows


SPRINT_PLAN_NAME = "SPRINT_PLAN.jsonl"


def plan_manifests(manifest_paths: list, phase_key=None) -> list:
    """The plan for a WHOLE sprint: every item of every manifest, in sprint order.

    Sprint order matters and is not alphabetical. The 0.6 and 0.7 slates are ONE ITEM PER
    FILE (PHASE_C1a.md, PHASE_C1b.md ...), so the pipelining window crosses a FILE boundary
    for most of the sprint -- planning each manifest in isolation would report 0 windows for
    those slates and hide the whole problem.
    """
    import hetero_phase as P
    items = []
    for mp in sorted(manifest_paths, key=phase_key or (lambda p: str(p))):
        for it in P.parse_manifest(Path(mp)):
            it["_manifest"] = Path(mp).name
            items.append(it)
    rows = plan(items)
    for r, (a, b) in zip(rows, zip(items, items[1:])):
        r["from_manifest"] = a.get("_manifest", "")
        r["to_manifest"] = b.get("_manifest", "")
    return rows


def write_plan(path, rows: list) -> Path:
    """Write the plan as JSON LINES -- one row per window.

    .jsonl, not .json, for two reasons: it is genuinely a list of independent rows, and
    `is_phase_bookkeeping` exempts `.md`/`.jsonl` in a live phase dir. A `.json` file there
    would be DIRT, and the next item's clean-tree preflight would halt on the harness's own
    plan file -- the NIGHT_REPORT failure mode that killed the 2026-12-03 run, reproduced by
    a file this change introduces.
    """
    p = Path(path)
    p.parent.mkdir(parents=True, exist_ok=True)
    with p.open("w", encoding="utf-8") as fh:
        for r in rows:
            fh.write(json.dumps(r, sort_keys=True) + "\n")
    return p


def load_plan(path) -> list:
    """Read a plan written by write_plan(). [] when absent: a missing plan means
    'no window is approved', which is the safe direction for the caller."""
    p = Path(path)
    if not p.exists():
        return []
    rows = []
    for line in p.read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if not line:
            continue
        try:
            rows.append(json.loads(line))
        except json.JSONDecodeError:
            continue
    return rows


def window_approved(rows: list, a: str, b: str) -> bool | None:
    """Is the a->b window approved by a loaded plan? None when the plan says nothing about
    it -- the caller must treat None as 'serialize', never as 'pipeline'. A plan written by
    an older sprint, or one that does not cover this pair, must not license an overlap."""
    for r in rows:
        if r.get("pair") == f"{a}->{b}":
            return bool(r.get("safe"))
    return None


def _main(argv: list) -> int:
    """Print the conflict plan for the manifests named on the command line. Reads only."""
    import hetero_phase as P
    if not argv:
        print("usage: python hetero_sched.py <PHASE_*.md> [...]")
        return 2
    items = []
    for a in argv:
        items += P.parse_manifest(Path(a))
    rows = plan(items)
    safe = sum(1 for r in rows if r["safe"])
    print(f"\nitems: {len(items)}   windows: {len(rows)}   "
          f"safe: {safe} ({100*safe/max(len(rows),1):.0f}%)")
    for r in rows:
        mark = "PIPELINE" if r["safe"] else "SERIALIZE"
        print(f"  {mark:<10} {r['pair']:<16} "
              + (r.get("reason") or ", ".join(r["hard"][:4])))
    return 0


if __name__ == "__main__":
    sys.exit(_main(sys.argv[1:]))

    _LIVE.clear()


atexit.register(_cleanup)

