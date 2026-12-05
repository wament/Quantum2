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
import glob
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

# THE ORPHAN SWEEP. 2026-12-04, measured on the R4 run: /tmp/hetero-snap-planner-y496lrpw and
# -p6kv4_i1 survived the sprint at 9,435 and 9,427 files -- 254 MB stranded, one per killed
# planner leg. WHY: atexit is registered in the process that IMPORTS this module, and the
# planner leg runs inside hetero_orch.py, a SUBPROCESS. The stall watchdog kills a livelocked
# leg with killpg on its own process group, the orch dies with it, and a SIGKILLed process
# runs no atexit. The snapshot is simply left. Two R4 attempts, two stranded copies.
#
# The fix is self-healing rather than signal-plumbing: sweep the orphans when making a new
# one. SWEEP_AGE_S is set far above any leg's wall (the longest leg the funding math can
# authorize is 12,600s of driver wall clock), so a sweep can never touch a snapshot a LIVE
# leg is reading -- including a prefetch leg's, which runs concurrently by design.
SWEEP_AGE_S = 6 * 3600


def _sweep_stale(verbose: bool = True) -> int:
    """Remove hetero-snap-* dirs older than SWEEP_AGE_S. Returns how many went.

    Age is read from the directory's own mtime, which a leg's reads do not move (a snapshot is
    read-only by contract), so it is a fair proxy for "created at".
    """
    root = Path(tempfile.gettempdir())
    now, gone = time.time(), 0
    try:
        cands = list(root.glob("hetero-snap-*"))
    except OSError:
        return 0
    for d in cands:
        if d in _LIVE:
            continue
        try:
            if now - d.stat().st_mtime < SWEEP_AGE_S:
                continue
        except OSError:
            continue
        shutil.rmtree(d, ignore_errors=True)
        if not d.exists():
            gone += 1
    if gone and verbose:
        print(f"[sched] swept {gone} orphan snapshot dir(s) older than "
              f"{SWEEP_AGE_S // 3600}h in {root}")
    return gone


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
    # Reclaim the orphans a killed leg strands, BEFORE paying for another 127 MB copy.
    _sweep_stale(verbose=verbose)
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


# --------------------------------------------------------------------------------------------
# THE SCOPE-SIZE GATE. 2026-12-04, R6.
#
# R6 declared a comment sweep over "the 0.5/0.6/0.7-touched src/*.cpp and include/*.hpp".
# Expanded, that is 106 files / 1,802,180 bytes = 450,545 tokens = 356% of the 126,241-token
# coder window. It was DISPATCHED. It read 179,583 tokens (142% of room), hit CONTEXT
# OVERFLOW, and died twice: 10,941s lost, 761 insertions / 870 deletions of good work
# discarded. Four files alone eat 95% of the room (StatsDashboard.cpp 33,256 tok = 26%).
#
# The harness knew the window and the scope. It never multiplied them.
#
# THE TRAP THIS CODE MUST NOT REPEAT: the first probe of this idea scored R6 at 0% of room,
# because SCOPE entries are PROSE and prose does not glob. A gate that reads 0% on the item
# that needs 356% is worse than no gate -- it converts "unmeasured" into "measured safe".
# So an entry with no extractable path token is UNBOUNDED, and unbounded is REFUSED, not 0.
# --------------------------------------------------------------------------------------------

# A path-ish token: a slash-separated path, or a bare name with a real source/markdown
# extension. `*` and `?` are allowed so `src/*.cpp` and `include/**` survive the extraction.
# The regex is deliberately loose; _is_pathish() is where the judgement lives, because prose
# produces fragments ("0.5/0.6" from "the 0.5/0.6/0.7-touched ...") that must be REJECTED,
# and a fragment that expands to nothing silently under-counts a scope.
PATH_TOKEN_RE = re.compile(r"[A-Za-z0-9_.\-*?]+(?:/[A-Za-z0-9_.\-*?]+)+"
                           r"|[A-Za-z0-9_\-.]+\.[A-Za-z]{1,5}")
SRC_EXT = r"cpp|hpp|h|cc|cxx|hh|md|json|jsonl|txt|py|sh|cmake"
# Words that read like paths and are not. Prose is full of them.
NOT_A_PATH = ("see", "and", "the", "of", "to", "in", "for", "with", "as", "per",
              "e.g.", "i.e.", "etc.", "vs.", "vs", "file", "files", "code", "line")


def _is_pathish(t: str) -> bool:
    """A token counts as a path only if BOTH ends of it look like names, not version numbers.

    "0.5/0.6" is a sprint label, not a directory. Accepting it costs nothing on its own (it
    globs to zero files), which is exactly why it is dangerous: a gate that accepts junk and
    reports 0 bytes is a gate that reports "safe".
    """
    t = t.strip(" ,.;:'\"`()[]")
    if not t or t.lower() in NOT_A_PATH or len(t) < 3:
        return False
    last = t.rsplit("/", 1)[-1]
    if not re.search(r"[A-Za-z*]", last):
        return False
    if "/" in t:
        return bool(re.search(r"[A-Za-z]", t.split("/")[0]))
    return bool(re.search(rf"\.(?:{SRC_EXT})$", t))


def scope_tokens(entries: list) -> tuple[list, list]:
    """(path-ish tokens, prose entries that yielded NONE).

    The second list is the dangerous one: an entry like "any CODE line, string literal,
    macro body" names no file, so it cannot be sized. Callers must treat that as UNBOUNDED.
    """
    toks, prose = [], []
    for e in entries or []:
        found = [t for t in (PATH_TOKEN_RE.findall(str(e)))]
        found = [t for t in found if _is_pathish(t)]
        if found:
            toks += found
        else:
            prose.append(str(e).strip()[:90])
    return toks, prose


def scope_files(entries: list, repo: str) -> tuple[set, list]:
    """Expand declared SCOPE entries to real files. (files, unbounded_entries).

    A token is expanded as a glob relative to `repo`. A token that expands to nothing is
    NOT an error: the planner widens SCOPE, and a file the round has not created yet is
    normal (RESULT_<ITEM>.md is written by the round). It is counted as 0 bytes.
    """
    toks, prose = scope_tokens(entries)
    files: set = set()
    for t in toks:
        p = t if os.path.isabs(t) else os.path.join(repo, t)
        hits = glob.glob(p, recursive=True)
        if not hits and os.path.exists(p):
            hits = [p]
        for h in hits:
            if os.path.isfile(h):
                files.add(os.path.realpath(h))
    return files, prose


def scope_size(manifest, item_id: str, repo: str, room: int,
               fill: float = 0.6) -> dict:
    """Can this item's declared SCOPE fit the coder's window? Refuse before dispatch.

    `fill` is the working ceiling, not the hard one: a leg needs room for the tool-call
    overhead, the transcript, and the writes it is about to make. 0.6 reproduces the shape
    of the items that LAND -- R5 (landed) is 29,345 tok = 23% of room; R6 (died twice) is
    450,545 tok = 356%.

    Returns {'files','bytes','tokens','pct','room','unbounded','split','verdict','why'}.
    `split` is the number of items this scope needs at the working ceiling.
    """
    import math
    entries, driver = [], ""
    blocks = parse_manifest_items(manifest)
    for it in blocks:
        if it.get("ITEM") == item_id:
            entries = it.get("scope") or []
            driver = str(it.get("driver") or it.get("DRIVER") or "").strip().lower()
            break
    else:
        # No block for this item at all. An empty scope list from a manifest we could not
        # read scores 0 tokens and 0%, i.e. "safe" -- and that is the exact failure mode this
        # gate exists to prevent. Unmeasured must never be reported as measured-safe.
        return {"files": 0, "bytes": 0, "tokens": 0, "pct": 0, "room": room,
                "unbounded": True, "split": 1, "verdict": "REFUSE",
                "why": (f"no step0 block for {item_id} in {Path(manifest).name}"
                        f"{' (manifest unreadable)' if not blocks else ''} -- an unreadable "
                        f"scope is not a small scope"),
                "prose": [f"no step0 block for {item_id}"]}
    # A `DRIVER: verify` item runs NO coder leg: the pre-audit found the work already in the
    # tree, so the round scores DONE in ~30s and dispatches nothing. R2 is a verify item that
    # PASSED (DONE, 29.8s, 5/5 green) and the first version of this gate refused it -- a false
    # positive on an item that cannot overflow a window it never opens. The gate sizes a CODER
    # leg; with no coder leg there is nothing to size.
    if driver.startswith("verify"):
        return {"files": 0, "bytes": 0, "tokens": 0, "pct": 0, "room": room,
                "unbounded": False, "split": 1, "verdict": "SKIP",
                "why": "DRIVER: verify -- no coder leg runs, so no window can overflow",
                "prose": []}
    files, prose = scope_files(entries, repo)
    b = sum(os.path.getsize(f) for f in files)
    tok = b // 4
    pct = int(round(100 * tok / max(room, 1)))
    unbounded = bool(prose)
    split = max(1, math.ceil(tok / max(fill * room, 1)))
    if unbounded:
        verdict, why = "REFUSE", (f"{len(prose)} SCOPE entr(ies) name no file and cannot be "
                                 f"sized: {prose[:2]}")
    elif pct > 100:
        verdict, why = "REFUSE", (f"scope is {tok:,} tok = {pct}% of the {room:,}-token "
                                  f"window over {len(files)} files")
    elif pct > int(fill * 100):
        verdict, why = "WARN", f"scope is {tok:,} tok = {pct}% of room (ceiling {int(fill*100)}%)"
    else:
        verdict, why = "OK", f"scope is {tok:,} tok = {pct}% of room over {len(files)} files"
    return {"files": len(files), "bytes": b, "tokens": tok, "pct": pct, "room": room,
            "unbounded": unbounded, "split": split, "verdict": verdict, "why": why,
            "prose": prose}


def parse_manifest_items(manifest) -> list:
    """The manifest's step0 blocks, via the harness's own parser when it is importable.

    Imported lazily and defensively: hetero_sched is imported by hetero_phase, which imports
    hetero_sched, so a module-level `import hetero_phase` is a cycle. The lazy import breaks
    it, and the fallback keeps the printer working standalone.
    """
    try:
        import hetero_phase as P
        return P.parse_manifest(Path(manifest))
    except (Exception, SystemExit):
        # SystemExit, not just Exception: parse_manifest raises SystemExit on a missing
        # manifest, and SystemExit is a BaseException -- `except Exception` lets it walk
        # straight through the gate and out of the launcher. A gate that kills the launch
        # on an unreadable manifest is worse than a gate that reports the manifest unreadable.
        return []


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

