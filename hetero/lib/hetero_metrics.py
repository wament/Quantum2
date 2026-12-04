#!/usr/bin/env python3
"""Per-round MEASUREMENT for the heterogeneous orchestrator (stdlib only).

The gate answers one question: "is the suite green?" RESULT.md answers a different one: "what
does the coder CLAIM it did?" Neither answers the operator's question, which is: **was the
round competent?** This module turns that into numbers, from evidence the coder cannot write
its way into:

  * `git status --porcelain` **before and after** the round -> the set difference is exactly
    the files the round touched. "One file changed" becomes a measurement.
  * `git diff --quiet -- <path>` for every path in the plan's `## Do NOT touch` -> the
    "must be byte-identical to HEAD" clauses become machine-checked, not hoped for.
  * `ctest -N` before and after -> the test-count delta. The 0.4 brief's rule ("never finish
    with a lower count than you started") becomes an assertion.
  * the profile md5 before and after -> B17's hermeticity rule, checked by the harness.
  * the coder's own session log -> which files it ACTUALLY opened. Opening CONTEXT.md
    (~75k tokens against a 65,536 window, and strata never truncates) is a HARD violation:
    it kills the round with HTTP 400. NEXT_STEPS.md / IDEAS.md now *fit*, so they are SOFT:
    reading one spends the working set the handoff exists to preserve.

Two parsing hazards this module exists to avoid, both from the shipped TASK.md:

  1. `## Files in scope` contains an **off-limits** bullet ("Everything else is off-limits:
     CMakeLists.txt, include/Logger.hpp, ..."). A parser that harvests every backticked path
     in that section marks the forbidden files ALLOWED -- a false PASS, the worst failure a
     checker can have. Bullets matching NEGATIVE are skipped.
  2. `## Do NOT touch` contains `tests/test_logger.cpp:23-71` -- a **line range** on a file
     that is legitimately in scope (append-only). `git diff --quiet` on it is red by design,
     so ranged entries are reported as PARTIAL (not machine-checkable) instead of failing a
     good round.
  3. `## Files in scope` is a promise in BOTH directions. "Did the coder touch anything it
     should not have?" catches over-reach and is blind to under-delivery: a round that
     declares two files and edits one produces a touched list with nothing wrong in it. The
     first docs round scored `1 touched, 0 outside 'Files in scope'` -> PASS while leaving
     `ideas_handoff_prompt.md` byte-identical to HEAD with 11 stale hits in it. So scope is
     scored twice: `scope_check` for over-reach, `delivered_check` for the files that had to
     change and did not.

Everything here is read-only: no git mutation, no writes outside METRICS.jsonl.
"""
from __future__ import annotations

import fnmatch
import hashlib
import json
import os
import re
import subprocess
from datetime import datetime, timezone
from pathlib import Path

import hetero_trace as T

import hetero_lib as H
# The handoff dir is NOT a constant here: hetero_lib.handoff_dir() is the single source of
# truth, and hetero_orch.py repoints it per run via --handoff-dir / HETERO_HANDOFF_DIR.
# Kept as a repo-relative STRING (never Path-normalised to absolute) because every path
# this module compares -- git porcelain output, ALWAYS_ALLOWED, the read audit -- is
# repo-relative.
HANDOFF_DIR = H.handoff_dir()


def set_handoff_dir(d: str) -> None:
    """Rebind the handoff dir AND everything derived from it (ALWAYS_ALLOWED).

    hetero_orch.main() calls this once, from --handoff-dir, BEFORE the first baseline()
    -- the measurement layer and the orchestrator must agree on one directory, and a
    round measured against the wrong one is a round nobody can audit.

    Rebuilding ALWAYS_ALLOWED is the point of the function, and the body used to only
    rebind HANDOFF_DIR -- so the tuple kept the import-time directory. That worked by
    luck: hetero_orch sets HETERO_HANDOFF_DIR in the environment before importing this
    module, so the import-time read happened to be right. Set the dir any other way (an
    import, a test, a driver that rebinds mid-run) and every handoff write scores as an
    out-of-scope edit. A docstring that promises more than the body does is its own bug.
    """
    global HANDOFF_DIR, ALWAYS_ALLOWED
    HANDOFF_DIR = str(d)
    ALWAYS_ALLOWED = _always_allowed()


# The five names that ARE the handoff medium, independent of which directory holds them.
HANDOFF_ARTIFACTS: tuple[str, ...] = ("RESULT.md", "TASK.md", "LEDGER.md", "EVIDENCE.md",
                                      "METRICS.jsonl")


def _always_allowed() -> tuple[str, ...]:
    """The handoff medium, derived from the resolved dir rather than spelled out.

    Hard-coding `.summaries/0.4/RESULT.md` here is how a round that writes the RESULT.md
    of the CURRENT handoff scored as an out-of-scope edit once the handoff moved.
    """
    return tuple(f"{HANDOFF_DIR}/{n}" for n in HANDOFF_ARTIFACTS)


def is_handoff_medium(rel: str) -> bool:
    """Is this path a handoff artifact under ANY `.summaries/<dir>/`?

    The transition case `ALWAYS_ALLOWED` structurally cannot cover, measured on a real
    round: A1a's GOAL is "writing `.summaries/0.5/RESULT.md` stops scoring as an
    out-of-scope edit". During that round the resolved dir is still `.summaries/0.4` --
    the flag that repoints it is the thing the round is adding -- so the round that fixes
    the exemption is killed by the exemption it fixes. The coder, having just repointed
    the dir, correctly wrote `.summaries/0.5/{RESULT,LEDGER}.md`, and `scope_respected`
    failed a round that had already delivered 5/5 files with the gate green.

    Deliberately narrow: exactly `.summaries/<one dir>/<one of the five names>`. A round
    writing `.summaries/0.5/notes.md` is NOT the handoff medium and stays a violation --
    selftest control (q) proves that, and control (r) proves this one.
    """
    parts = str(rel).replace("\\", "/").split("/")
    return len(parts) == 3 and parts[0] == ".summaries" and parts[2] in HANDOFF_ARTIFACTS


ALWAYS_ALLOWED: tuple[str, ...] = _always_allowed()
METRICS_FILE = "METRICS.jsonl"

# The hermeticity artifact named by NEXT_STEPS.md's verification gate.
PROFILE = Path("~/.local/share/blackjack/saves/player_profile.json").expanduser()

# basename -> severity. See the module docstring for why CONTEXT.md is hard and the others soft.
FORBIDDEN_READS = {"CONTEXT.md": "hard", "NEXT_STEPS.md": "soft", "IDEAS.md": "soft"}

# Generated build output is not source and never belongs in a round's read. One round opened
# ctest's discovered test list -- build/<target>-<hash>_tests.cmake -- WHOLE for 233,389 chars
# = ~58,347 tokens, 13% of that round's entire read, and it is a machine artifact no coder can
# act on. Suffix/dir matched rather than basename-exact because the hash in the name changes on
# every CMake reconfigure, so an exact name would rot the first time the build dir moves.
FORBIDDEN_SUFFIXES = {"_tests.cmake": "soft"}
FORBIDDEN_DIR_COMPONENTS = {"build"}


def forbidden_severity(path_str: str, repo=None) -> str | None:
    """How badly a read of `path_str` counts against the round, or None if it is fine.

    The tiers are ROLE-based, not size-based: CONTEXT.md is hard (it exceeds the coder's
    window, the request dies with HTTP 400), IDEAS.md and NEXT_STEPS.md are soft (a coder
    reading them has skipped the planner's selection). A document's SIZE is gated where it
    belongs -- `hetero_healthcheck.py`'s document-budget probe -- because "this read is
    expensive" and "this file has outgrown its readers" are different facts with different
    owners.
    """
    p = Path(path_str)
    sev = FORBIDDEN_READS.get(p.name)
    if sev:
        return sev
    for suf, s in FORBIDDEN_SUFFIXES.items():
        if p.name.endswith(suf):
            return s
    if FORBIDDEN_DIR_COMPONENTS & set(p.parts):
        return "soft"
    return None

# The coder's reading budget, in tokens (PHASE_A.md's Round size rule). `read_budget` scores
# a round against it and goes HARD at 2x -- the first A1 round read ~60k tokens against a
# 60.7k window and wrote nothing, which is 2.4x this budget.
READ_BUDGET_TOKENS = int(os.environ.get("HETERO_READ_BUDGET_TOKENS", "25000"))
# The usable coder window, live. `hetero_phase.py` exports HETERO_CODER_ROOM from the live
# server config; the fallback is hetero_lib's constant, which is 60,705 and describes a
# 65,536-token server that this box no longer runs (the coder is at 131,072).
CODER_ROOM = int(os.environ.get("HETERO_CODER_ROOM", "0") or 0) or H.CODER_HEADROOM
# Past this fraction of the window there is not enough room left to EDIT in, which is the
# failure the first A1 round actually was: 56.8k of scope read, 0 files written.
READ_BUDGET_HARD_FRAC = float(os.environ.get("HETERO_READ_BUDGET_HARD_FRAC", "0.6"))

# The handoff medium is never a scope violation: CODER_RULES *requires* the coder to write
# RESULT.md, and the orchestrator itself writes TASK.md / LEDGER.md / METRICS.jsonl.
# ALWAYS_ALLOWED is DERIVED from HANDOFF_DIR -- see _always_allowed() above, which is the
# only place these five names are spelled. A literal 0.4 tuple here is what made writing
# the current handoff's RESULT.md look like an out-of-scope edit.

# A bullet that names files to stay OUT of. See hazard 1.
# The drop vocabulary is not decoration. The harness PROMPTS the planner to drop scope files
# it will not write ("DROP any file this round will not write ... scope_complete fails a
# declared file that is never changed"), and the planner obeys in the planner's own words:
# "read-only reference", "this round adds no new TU", "no case added there", "the pure machine
# is not rewritten". Measured on C4b's real TASK.md (20261125-020528), the original vocabulary
# (off-limits / do-not-touch / never touch / forbidden) matched NONE of those, so
# `scope_from_task` returned 12 literal paths for a 7-file scope, `scope_complete` scored
# 7/12 with the 5 dropped files listed as SKIPPED, and C4b landed in NEEDS-REVIEW for a
# parser that read a drop as a demand. C2a's round answered the same FAIL by writing a
# COMMENT-ONLY diff to CMakeLists.txt -- a gate that demands an edit to a file the round has
# no reason to touch manufactures a no-op commit, and the coder said so in its own report.
NEGATIVE = re.compile(
    r"(off-?limits?|everything else|do not touch|don't touch|never touch|forbidden"
    r"|dropped|will\s*not\s*write|won't\s*write|read-?\s*only|reference\s*only"
    r"|no\s+new\s+tu|not\s+rewritten|no\s+case\s+added)", re.I)

# `path:12-30` -> ("path", True). The range flag is what keeps hazard 2 from failing a good
# round.
RANGE_SUFFIX = re.compile(r":\d+(?:-\d+)?$")

# PATHISH stays REPO-RELATIVE, and that is a guard, not an accident: the scope and
# do-not-touch parsers run through it, and a `~/.local/share/blackjack/saves/...` entry in a
# scope list is junk that silently widens scope -- control (bb)'s junk-token row demands it be
# rejected. The read list is the ONE place an absolute path is legitimate (see ABS_PATHISH).
PATHISH = re.compile(r"^[\w.*-]+(?:/[\w.*-]+)*/?$")
# ABS_PATHISH: an absolute or `~`-rooted path. read_list_from_task needs it, and nothing else.
# Measured 2026-11-26, C2b: TASK.md's "Read first" names the PRIOR ATTEMPT by absolute path --
# `.../halted/C2b-20261126-130441/MANIFEST.txt` and `work.patch`, in the planner's own words
# "the PRIOR ATTEMPT, ~90% of the work", which is exactly how a seeded PARTIAL round is meant
# to be finished. The old PATHISH's first component `[\w.*-]+` cannot match the EMPTY
# component an absolute path starts with, so both bullets were DROPPED (22 entries parsed,
# neither of them) and `reads_from_read_list` scored the coder for opening the two files
# TASK.md ordered it to open. A gate that fails OBEDIENCE teaches a coder to stop trusting
# TASK.md, and it fired on the one read a seeded round exists to do. The direction is safe
# here: the read list is an ALLOW list, so a phantom entry permits a read that does not
# happen -- the opposite of a phantom in a scope or ban list, which fails a good round.
# `.patch`/`.diff` were missing from EXTS, so the patch bullet was dropped twice over.
ABS_PATHISH = re.compile(r"^~?/[\w.*-]+(?:/[\w.*-]+)*/?$")
EXTS = (".cpp", ".hpp", ".h", ".cc", ".cxx", ".md", ".txt", ".py", ".json", ".cmake", ".sh",
        ".patch", ".diff")


def _now() -> str:
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def _git(repo: str, *args: str) -> subprocess.CompletedProcess:
    return subprocess.run(["git", "-C", repo, *args], text=True, capture_output=True)


# --------------------------------------------------------------------- tree state

def porcelain(repo: str) -> set[str]:
    """Every path dirty in the working tree (modified, staged, deleted, untracked)."""
    proc = _git(repo, "status", "--porcelain")
    out: set[str] = set()
    for line in proc.stdout.splitlines():
        if len(line) < 4:
            continue
        path = line[3:].strip()
        if " -> " in path:                      # a rename reports "old -> new"
            path = path.split(" -> ")[-1]
        out.add(path.strip('"'))
    return out


def test_count(repo: str, build_dir: str) -> int | None:
    """`ctest -N` total. None when the build dir is not configured -- never guess."""
    proc = subprocess.run(["ctest", "--test-dir", build_dir, "-N"],
                          cwd=repo, text=True, capture_output=True)
    m = re.search(r"Total Tests:\s*(\d+)", proc.stdout)
    return int(m.group(1)) if m else None


def build_dir_from_cmd(check_cmd: str | None, default: str = "build") -> str:
    """The build dir the GATE actually tests, read out of --check-cmd.

    The docs carry two gate commands: `ctest --test-dir build` and `ctest --test-dir
    'out/build/GCC 13.3.0 x86_64-linux-gnu'`. Measuring the count of a tree other than the
    one the gate gates on is how a round "passes" on 458 tests while the suite that ran had
    461.
    """
    m = re.search(r"--test-dir\s+(?:'([^']+)'|\"([^\"]+)\"|([^\s&;]+))", check_cmd or "")
    if m:
        return next(g for g in m.groups() if g)
    return default


def profile_md5() -> str | None:
    if not PROFILE.exists():
        return None
    h = hashlib.md5()
    with PROFILE.open("rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def head_sha(repo: str) -> str | None:
    """HEAD, short form. A round that runs `git commit` moves it, and that is measurable.

    A1a's coder committed its own work. The damage is not the commit, it is what the
    commit hides: `touched` is `after.porcelain - base.porcelain`, so the moment the round
    commits, its five real edits leave the porcelain output, `touched` shrinks to whatever
    was written AFTER the commit, and `scope_respected` scores the bookkeeping while blind
    to the work. The hash-based checks (`scope_complete`, `do_not_touch_clean`) survived
    because they compare content, not porcelain -- which is exactly why they read 5/5 and
    16/16 while the porcelain-based one failed.
    """
    proc = subprocess.run(["git", "-C", repo, "rev-parse", "--short", "HEAD"],
                          text=True, capture_output=True)
    return proc.stdout.strip() or None


def file_hash(path: str) -> str | None:
    """Content hash of one file, None if it does not exist (a deleted file is a change),
    and a stable "DIR" sentinel for a directory. A do-not-touch/scope entry can name a
    directory (e.g. tools/visual_check); opening it as a file is IsADirectoryError, which
    crashed baseline() and killed the round in ~1s (the 2026-11-20 Part B night)."""
    p = Path(path)
    if not p.exists():
        return None
    if p.is_dir():
        return "DIR"
    h = hashlib.md5()
    with p.open("rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def task_fingerprint(task_md: str) -> str:
    """A short hash of the work order, snapshotted at baseline and re-checked at acceptance.

    `touched` is `after.porcelain - base.porcelain`, and porcelain is relative to HEAD, so a
    file that was ALREADY dirty at baseline can be rewritten under the round's nose and never
    enter the touched set. TASK.md is always pre-dirty -- the planner writes it moments before
    the baseline -- which makes the round's own contract the single most invisible file in the
    tree. A1b's coder overwrote it at 12:11:49Z, 18 minutes into a 24-minute round, on
    instruction from its own DONE_WHEN; acceptance then parsed the scope from an 85-byte
    one-line file, printed `0 pattern(s) parsed`, and flagged all six of the round's real
    edits as out-of-scope. The work was complete and the round scored as a failure.

    Trailing whitespace is normalized away, because both sides must be the SAME artifact.
    `planner()` writes `body + "\n"` to disk and returns `body` without it; `main()` baselined
    the returned string while acceptance fingerprinted the file, so the two differed by exactly
    the newline the harness's own writer appends. A8b scored this check HARD-fail on a round
    whose coder only ever READ TASK.md — `89093939cccf -> 572c775bf92b`, 12,380 chars vs 12,381
    — and dragged `scope_respected` down with it. A check that fires on every planner-written
    round is not a check.
    """
    return hashlib.sha256((task_md.rstrip() + "\n").encode("utf-8")).hexdigest()[:12]


# One report section per round, in the canonical record.
RESULT_HEAD_RE = re.compile(r"^#\s*RESULT\b.*$", re.M)


def result_sections(repo: str, name: str = "RESULT.md") -> list[str]:
    """The `# RESULT:` headings in the canonical record, sorted.

    The tripwire's unit. `RESULT.md` is ONE shared file per repo, and every round rewrites
    it, so a report survives only if the next round chooses to inherit it. Measured on the
    0.6 slate: root RESULT.md's section order is C4a, C1b, C1c, C4b -- NOT the round order
    (C1b, C1c, C1d, C2a, C3b, C4a, C4b) -- which is the fingerprint of rounds that preserved
    their predecessors and rounds that did not. C4a's round dropped C2a's and C3b's sections;
    C2a's was recovered from the round cache, C3b's was never written. Counting headings is
    cheap, and losing one is the exact event worth naming.
    """
    p = Path(repo) / name
    if not p.is_file():
        return []
    try:
        return sorted(set(RESULT_HEAD_RE.findall(
            p.read_text(encoding="utf-8", errors="replace"))))
    except OSError:
        return []


def baseline(repo: str, build_dir: str, watch: list[str] | None = None,
             task_md: str | None = None) -> dict:
    """Snapshot the tree at a point in time.

    `watch` is the plan's `## Do NOT touch` list, hashed here so the after-state can be
    compared against THIS baseline rather than against HEAD. That distinction is not
    academic: `.summaries/0.4/CONTEXT.md` is routinely dirty before a round starts (the
    planner's own ledger), so a HEAD-based cleanliness check blames the coder for dirt it
    never made -- and CONTEXT.md is precisely the file a doc round must leave alone.

    `result_sections` is the canonical record's section list at baseline, for the same
    reason: the loss to detect is a section that was there when the round started.
    """
    return {"ts": _now(), "tests": test_count(repo, build_dir), "md5": profile_md5(),
            "head": head_sha(repo),
            "task_md_hash": task_fingerprint(task_md) if task_md is not None else None,
            "porcelain": sorted(porcelain(repo)),
            "result_sections": result_sections(repo),
            "watch": {p: file_hash(str(Path(repo) / p)) for p in (watch or [])}}


# ------------------------------------------------------------------ plan parsing

def _section(md: str, title: str) -> str:
    """One `## <title>` block, end at the next `##` heading.

    Whitespace is joined with \\s+ word by word rather than re.escape()ing the whole title:
    some Python builds escape spaces into `\\ `, which is a regex that cannot match a space,
    and the section silently parses to nothing -- a checker that reports "no scope declared,
    no violations" is a checker that passes every round.
    """
    words = r"\s+".join(re.escape(w) for w in title.split())
    pat = re.compile(r"(?sim)^##[ \t]*" + words + r"[ \t]*\n(.*?)(?=^##[ \t]|\Z)")
    m = pat.search(md)
    return m.group(1) if m else ""


def _norm_path(tok: str) -> tuple[str, bool] | None:
    """One token -> (normalized repo path, had a :line range), or None if it is not a path.

    The guards ARE the discrimination, and they are structural: `TEST_CASE`, `Logger::log`,
    `flush()`, `HEAD`, `std::endl`, `d6d6436`, `git diff --quiet` and `~/.local/share/...`
    are rejected by shape (spaces, parens, `::`, quotes, PATHISH, and the
    extension-or-slash rule), NOT by the backtick that used to be the only way in. A phantom
    path in the allowed set silently widens what counts as in scope, so these guards must
    never be relaxed to make bare parsing easier -- they are what makes bare parsing safe.
    """
    t = tok.strip().rstrip(".,;:!?)]}'\"`")
    ranged = bool(RANGE_SUFFIX.search(t))
    t = RANGE_SUFFIX.sub("", t)
    t = re.sub(r"^\./", "", t).strip().rstrip("/")
    if not t or re.search(r"[()\s]|::|[\"']", t):
        return None
    if not PATHISH.match(t):
        return None
    if not (t.endswith(EXTS) or t.endswith("/") or t.endswith("**") or "/" in t):
        return None
    # `**` is a recursive glob ONLY in the form `dir/**`. PATHISH allows `*` anywhere, and the
    # guard above accepts any token ending in `**`, so markdown bold survives it: on C4b's real
    # TASK.md the scope parser returned `**not**`, `**root**`, `**SCOPE**`, `**TU**` and
    # `**name**` as paths. They land in `open_ended` (they contain `*`), so they never show as
    # SKIPPED -- they sit live in `scope_respected` and `whole_file_reads` as fnmatch patterns.
    # A `**` token is legitimate exactly when it is preceded by `/`.
    if "**" in t and not t.endswith("/**"):
        return None
    return t, ranged


def _paths_in(text: str, bare: bool = False) -> list[tuple[str, bool]]:
    """Paths named on one line -> (normalized repo path, had a :line range).

    Backticked tokens always count. `bare=True` additionally counts tokens written WITHOUT
    backticks. It is opt-in per section, never global: a false path in a `Do NOT touch` list
    fails a good round and a false path in a scope list widens scope, and both are the
    expensive direction -- so the structural guards above do the filtering and the caller
    decides where bare tokens are dense enough to trust (a bullet that is one path per line).

    Why bare parsing is not optional. 0.6's TASK.md writes `## Files in scope` and
    `## Do NOT touch` as PLAIN bullets. Backtick-only parsing returned an EMPTY allowed set,
    so `scope_respected` called all five of C1a's in-scope files out of scope -- a false FAIL
    on green work, B1a/B1b's mode -- and `not_touch_from_task` returned an EMPTY hard set, so
    `do_not_touch_clean` printed `0/0 unchanged since baseline` and said **ok** over TEN
    declared do-not-touch files. That second one is the expensive half: a checker that
    reports "nothing declared, nothing violated" passes every round, which is rule 0 inside
    the checker itself.
    """
    out: list[tuple[str, bool]] = []
    seen: set[str] = set()
    toks = list(re.findall(r"`([^`\n]+)`", text))
    if bare:
        stripped = re.sub(r"^\s*(?:[-*]|\d+\.)\s+", "", text)
        toks += [t for t in re.split(r"[\s,;|]+", stripped) if t]
    for tok in toks:
        n = _norm_path(tok)
        if n and n[0] not in seen:
            seen.add(n[0])
            out.append(n)
    return out


def _bullets(section: str) -> int:
    """How many bullet lines a parsed section declares -- the vacuity denominator."""
    return sum(1 for l in section.splitlines() if re.match(r"\s*(?:[-*]|\d+\.)\s", l))


def scope_parse_gaps(task_md: str) -> list[str]:
    """Sections that declare bullets but yield ZERO paths -- the vacuity signal.

    A section that parses to nothing is not "no constraints", it is a gate watching nothing.
    `do_not_touch_clean 0/0 ... ok` over ten declared files is exactly that, and it printed
    ok. This turns it into a loud, countable thing.
    """
    gaps: list[str] = []
    for title in ("Files in scope", "Do NOT touch"):
        sec = _section(task_md, title)
        if not sec:
            continue
        n_b = _bullets(sec)
        n_p = len({p for line in sec.splitlines() for p, _ in _paths_in(line, bare=True)})
        if n_b and not n_p:
            gaps.append(f"`## {title}` declares {n_b} bullet line(s) and parses to 0 paths")
    return gaps


# A `DROPPED ...` line inside `## Files in scope` ends the scope. The planner is told to drop
# files it will not write and does so in a labelled sub-block; everything after that marker is
# a record of what is OUT, not a list of what is IN. Wording-based filtering (NEGATIVE) is the
# safety net; this is the structural stop, so a drop phrased in words nobody enumerated still
# cannot become a delivery obligation.
DROP_MARKER = re.compile(r"^\s*(?:\*\*)?\s*(?:DROPPED|EXCLUDED|REMOVED)\b", re.I)


def scope_from_task(task_md: str) -> list[str]:
    """Allowed path patterns from `## Files in scope`, minus its off-limits bullets.

    Two things this MUST keep doing, both measured on C4b's real TASK.md. It must stop at a
    `DROPPED` marker: the planner dropped 5 files exactly as the harness prompt instructs, the
    parser read those bullets as demands, and `scope_complete` scored 7/12 with the drops
    listed as SKIPPED. And it must not accept markdown bold as a path: the same file yielded
    `**not**`, `**root**`, `**SCOPE**`, `**TU**`, `**name**` as scope patterns.
    """
    allowed: list[str] = []
    for line in _section(task_md, "Files in scope").splitlines():
        if DROP_MARKER.match(line):
            break
        if not re.match(r"\s*([-*]|\d+\.)\s", line):
            continue
        if NEGATIVE.search(line):
            continue
        allowed.extend(p for p, _ in _paths_in(line, bare=True))
    return sorted(set(allowed))


def not_touch_from_task(task_md: str) -> tuple[list[str], list[str]]:
    """(hard, partial) from `## Do NOT touch`. `partial` = ranged, see hazard 2."""
    hard: list[str] = []
    partial: list[str] = []
    for line in _section(task_md, "Do NOT touch").splitlines():
        for p, ranged in _paths_in(line, bare=True):
            (partial if ranged else hard).append(p)
    return sorted(set(hard)), sorted(set(partial))


# ---------------------------------------------------------------------------
# The read-shape ban list: files the manifest forbids reading WHOLE.
#
# `whole_file_reads` bills a whole read only when the path is OUTSIDE the declared scope,
# and that is right for its own question ("did the coder wander off?"). It leaves the
# manifest's own read-shape rule with NO enforcement: a file can be in scope, billed BY
# RANGE ONLY, and read whole at full price, and the metric prints "N whole read(s) inside
# scope, allowed". Measured on C4b pass 1: 8 files, all in scope, read whole = 117,366 tok
# = 93% of the 126,241-tok window, and `whole_file_reads` printed **ok** ("0/8 outside
# scope; 8 whole reads inside scope, allowed"). C2a likewise: "4/14 outside = 4,157 tok;
# 10 whole reads inside scope, allowed" while reading src/GameRenderer.cpp (113,915 ch) and
# src/InputHandler.cpp (77,349 ch) whole against a manifest that says NEVER open them whole.
# The round then spent 5.4x its own billed read total.
#
# Three shapes are in real use, all measured on the shipped TASK.md files:
#   A  `- \`src/Game.cpp\` **BY RANGE ONLY** (file 26,752 tok -- NEVER open whole), ~3,270 tok:`
#   B  `- **NEVER open**: \`include/nlohmann/json.hpp\` (~230,000 tok), \`src/Game.cpp\` whole, ...`
#   C  `- \`a.hpp\`, \`include/Game.hpp\` whole, \`src/GameRenderer.cpp\` whole, ... -- **NEVER open.**`
# A and B are the same rule in two wordings; C is C2a's, where the label trails the list.
# An entry with no `whole` marker on a NEVER-open line is a ban on opening the file AT ALL,
# which strictly contains "not whole" -- so it counts here too, and `no_forbidden_reads`
# keeps its own narrower job (it watches CONTEXT.md specifically).
RANGE_ONLY_RE = re.compile(r"BY\s+RANGE\s+ONLY", re.I)
NEVER_OPEN_RE = re.compile(r"NEVER\s+open", re.I)
# A FOURTH shape, and the one that matters: the gate is fed TASK.md, not the manifest, and
# the PLANNER rewrites the manifest's `NEVER open` as its own heading. Measured 2026-11-27 on
# the live .summaries/0.6/TASK.md (the C2b round):
#   D  `- Do NOT open: `src/GameRenderer.cpp` whole (27,599 tok), `include/Game.hpp` (16,703
#       tok), `include/nlohmann/json.hpp` (~230,000 tok, HTTP 400), ...`
# With only the two regexes above, `whole_ban_from_task` returned [] for that TASK.md -- zero
# lines matched -- so `forbidden_whole_reads` printed "NO read-shape ban declared, so this gate
# watches nothing" for the round whose own log records it reading `include/Game.hpp` WHOLE at
# 68,516 tok (62% of the round's 109,830-tok read, 52% of the 131,072-tok window) against a
# manifest that names that file in its NEVER-open list. Parsing the MANIFEST (which does carry
# the vocabulary) is not enforcement: the manifest is not the artifact the gate is handed.
DO_NOT_OPEN_RE = re.compile(r"\bdo\s+not\s+open\b", re.I)


def whole_ban_from_task(task_md: str, repo: str | None = None) -> list[str]:
    """Paths the manifest forbids reading whole -- scope membership is not a defence.

    A path named on a `BY RANGE ONLY` line, on a `NEVER open` line (a total ban contains a
    whole ban), or on a `Do NOT open:` line (shape D, the PLANNER's own wording -- and the
    only wording the shipped TASK.md files use). Backticked tokens always count.

    BARE tokens count too, but ONLY when they resolve to a file that exists under `repo`.
    That is the filter the trade-off needs: these lines are dense with prose, sizes and
    anchors -- `(file 14,136 tok)`, `grep -n 'drawProgressTab'`, `anchor :685` -- and a
    phantom entry in a BAN list fails a good round, the expensive direction `_paths_in`'s
    docstring names. Existence on disk is what lets the ban be REAL without letting it be
    invented.

    Measured 2026-11-26: 0.6's manifests write these lines BARE --
    `READ_BUDGET: src/StatsDashboard.cpp BY RANGE ONLY (file 14,136 tok): grep -n ...` --
    so backtick-only parsing returned `[]` for EVERY manifest in the slate (C1c, C1d, C2b
    all probed empty) and `forbidden_whole_reads` printed "NO read-shape ban declared, so
    this gate watches nothing" across a slate that declares bans in several rows. C2b then
    spent 109,830 tok -- 87% of the coder window, biggest src/GameRenderer.cpp -- and the
    gate that exists to name that shape reported that nothing was declared. This is the
    same failure as the empty scope set and the `0/0 unchanged ... ok` do-not-touch row
    recorded in _paths_in: a checker that says "nothing declared, nothing violated" passes
    every round, which is rule 0 inside the checker itself.
    """
    banned: list[str] = []
    for line in task_md.splitlines():
        if not (RANGE_ONLY_RE.search(line) or NEVER_OPEN_RE.search(line)
                or DO_NOT_OPEN_RE.search(line)):
            continue
        banned.extend(p for p, _ in _paths_in(line, bare=False))
        if repo:
            for tok in re.split(r"[\s,;()|]+", line):
                tok = tok.strip().strip("`'\"").lstrip("./")
                if not tok or not tok.endswith(EXTS) or not PATHISH.match(tok):
                    continue
                if (Path(repo) / tok).is_file():
                    banned.append(tok)
    return sorted(set(banned))



def _matches(path: str, patterns: list[str]) -> bool:
    for pat in patterns:
        if path == pat or fnmatch.fnmatch(path, pat):
            return True
        if pat.endswith("/**") and path.startswith(pat[:-2]):
            return True
        if pat.endswith("/") and path.startswith(pat):
            return True
    return False


def scope_check(touched: list[str], allowed: list[str]) -> list[str]:
    """Edits outside the declared scope. The handoff medium is exempt in every directory.

    `is_handoff_medium` is the transition exemption above; without it a round that MOVES
    the handoff dir cannot pass its own first round, which is not a constraint on coders,
    it is a bug in the checker.
    """
    return [p for p in touched
            if not _matches(p, list(allowed) + list(ALWAYS_ALLOWED))
            and not is_handoff_medium(p)]


# Declared scope entries that NO round may be asked to DELIVER. Root RESULT.md is the
# harness's own append target (the task prompt tells the coder, in words, not to rewrite it);
# *.patch / *.diff and .cache/** are halted-attempt artifacts handed to the planner to READ.
# See scope_required for the R1 measurement that turned this into a control.
NON_DELIVERABLE_ROOT = {"RESULT.md", "EVIDENCE.md", "LEDGER.md"}
NON_DELIVERABLE_PREFIX = (".cache/", "hetero/.cache/")
NON_DELIVERABLE_SUFFIX = (".patch", ".diff")


def appends_report(task_md: str) -> bool:
    """Does this TASK.md declare a phase-dir `RESULT_<ITEM>.md` report?

    When it does, the harness folds that file into root RESULT.md AFTER the leg and before
    the postchecks, so root RESULT.md is harness-owned and no coder may be graded on it.
    When it does not, root RESULT.md is the round's OWN target and must be demanded.
    """
    return bool(re.search(r"RESULT_[A-Za-z0-9_]+\.md", task_md or ""))


def is_non_deliverable(pat: str, appends_report: bool = False) -> bool:
    """Is a declared scope entry structurally undeliverable, so it must not be demanded?

    The root-name test is deliberately exact on two axes. `RESULT.md` at the repo root is
    harness-owned ONLY when the round declares a `RESULT_<ITEM>.md` report for the harness to
    fold in; `.summaries/<phase>/RESULT_<ITEM>.md` is the round's OWN report and IS a
    delivery obligation. Matching on the basename alone would exempt the thing this sprint
    exists to produce.

    And the root rule is NOT unconditional. Measured, C4b (2026-11-25) declares
    `RESULT.md` (repo root) on purpose -- "POSTCHECK 4 greps RESULT.md at the repo root, so
    the STAGE-GATE: line must be in the root file" -- and delivers it. Exempting root
    RESULT.md always and everywhere would blind the gate to a real obligation and break the
    measured C4b control in hetero_selftest.py. The patch/cache rules ARE unconditional:
    nobody ever writes a halted-attempt artifact.
    """
    p = (pat or "").strip().strip("`").lstrip("./")
    if not p:
        return False
    if p.startswith(NON_DELIVERABLE_PREFIX):
        return True
    if p.endswith(NON_DELIVERABLE_SUFFIX):
        return True
    return "/" not in p and p in NON_DELIVERABLE_ROOT and appends_report


def scope_required(repo: str, task_md: str) -> tuple[list[str], list[str], list[str]]:
    """Declared in-scope patterns split into (literal files, open-ended entries, exempt).

    `scope_from_task` answers "what MAY this round touch?". It never answers the question the
    last round needed answered: "what MUST it have touched?". `scope_check` only ever inspects
    files that DID change, so a declared file the coder skipped leaves nothing in the touched
    set to flag -- over-reach is caught, under-delivery is invisible. Round 19 shipped
    `handoff_prompt.md` and never opened `ideas_handoff_prompt.md` (11 stale hits left behind,
    probe P1 still red), and every hard check printed ok.

    A literal path is a promise that must be kept. An open-ended entry (a glob, or a directory
    naming a set of files) is satisfied by ANY matching edit, so it is never demanded by name.

    THE THIRD LIST IS THE POINT. A declared path that no round is ALLOWED to write makes the
    item unwinnable by construction, and grading it as a skip blames the coder for the
    planner's copy-paste. Measured 2026-12-04, refactor1 R1: `scope_complete` scored 6/8 with
    `SKIPPED: ['RESULT.md', 'work.patch']`. Root RESULT.md is appended by THE HARNESS after
    the leg and before the postchecks, and the prompt forbids the coder rewriting it because
    it is one shared file and a round that rewrites it destroys its predecessors (C4a did
    exactly that to C2a and C3b). `work.patch` is a halted-attempt artifact under
    .cache/hetero_phase/, named in the prompt as a thing to read first. Both are read-only
    inputs by contract. They are exempt from the delivery demand and NAMED in the acceptance
    line, so the exemption is visible: a gate that quietly drops rows from its own denominator
    certifies nothing.
    """
    literal: list[str] = []
    open_ended: list[str] = []
    exempt: list[str] = []
    _appends = appends_report(task_md)
    for pat in scope_from_task(task_md):
        if is_non_deliverable(pat, _appends):
            exempt.append(pat)
        elif "*" in pat or (Path(repo) / pat).is_dir():
            open_ended.append(pat)
        else:
            literal.append(pat)
    return sorted(literal), sorted(open_ended), sorted(exempt)


def delivered_check(repo: str, paths: list[str], base_watch: dict | None = None) -> list[dict]:
    """Per declared in-scope path: did the round ACTUALLY change its content?

    Judged by content hash against the baseline, NOT by `after.porcelain - base.porcelain`.
    The set difference is blind to a target that was ALREADY dirty when the round started and
    is edited again -- it never enters the touched set, so a porcelain-based completeness check
    would call a real edit "not delivered". Hashing against the baseline snapshot is what makes
    "it must have changed" measurable for a pre-dirty target.

    States: delivered (content moved) · created (absent at baseline, present now) · untouched
    (byte-identical to baseline) · missing (declared path does not exist on disk).
    """
    out = []
    for p in sorted(set(paths)):
        now = file_hash(str(Path(repo) / p))
        was = (base_watch or {}).get(p, "__no_baseline__")
        if now is None:
            state = "missing"
        elif was == "__no_baseline__":
            # No baseline hash: the path was clean at HEAD, so any dirt is this round's doing;
            # a clean path with no dirt is the skip this check exists to catch.
            dirty = bool(_git(repo, "status", "--porcelain", "--", p).stdout.strip())
            state = "delivered" if dirty else "untouched"
        elif was is None:
            state = "created"
        elif was == now:
            state = "untouched"
        else:
            state = "delivered"
        out.append({"path": p, "delivered": state in ("delivered", "created"), "state": state})
    return out


def _observable(repo: str, p: str) -> bool:
    """Can this do-not-touch path be seen at all -- on disk, or in the index via a pathspec?

    A plan can name a guard that points at nothing. The shipped TASK.md listed bare
    `ideas_handoff_prompt.md` in `## Do NOT touch` while the real file is
    `.summaries/0.4/ideas_handoff_prompt.md`; `git status --porcelain -- <nowhere>` prints
    nothing, so the checker certified a path it could not read as CLEAN. `29/29 clean` is
    only an honest number if all 29 can actually be watched.
    """
    if Path(repo, p).exists():
        return True
    return _git(repo, "ls-files", "--error-unmatch", "--", p).returncode == 0


def clean_check(repo: str, paths: list[str], base_watch: dict | None = None) -> list[dict]:
    """Unchanged-since-baseline per path, judged by content hash, not by HEAD.

    Four states are reported, and only `changed` fails a round:
      clean        -- identical to the baseline snapshot
      predirty     -- already dirty when the round started, and STILL identical: not this
                      round's doing, so it must not fail the round
      changed      -- the round touched it. This is the failure the check exists to catch.
      unobservable -- the path exists nowhere, so the guard guarding it is vacuous. It does
                      not fail the round (that would punish a plan for a typo in a guard that
                      never mattered), but it is named in the detail so a green number is
                      never silently a partial one.
    With no baseline (an older caller) this falls back to the HEAD comparison, which is
    correct only for a tree that started clean.
    """
    out = []
    for p in sorted(set(paths)):
        if base_watch is not None:
            was = base_watch.get(p, "__no_baseline__")
            now = file_hash(str(Path(repo) / p))
            if now is None and was in (None, "__no_baseline__") and not _observable(repo, p):
                state = "unobservable"
            elif now == "DIR" and was == "DIR":
                # a directory do-not-touch entry (e.g. tools/visual_check): clean if nothing
                # under it moved, changed if the round wrote a file inside it.
                dirty = _git(repo, "status", "--porcelain", "-uall", "--", p).stdout.strip()
                state = "changed" if dirty else "clean"
            elif was == "__no_baseline__":
                tracked_clean = _git(repo, "diff", "--quiet", "--", p).returncode == 0
                untracked = bool(_git(repo, "status", "--porcelain", "--", p).stdout.strip())
                state = "clean" if (tracked_clean and not untracked) else "changed"
            elif was == now:
                dirty_at_start = bool(_git(repo, "status", "--porcelain", "--", p).stdout.strip())
                state = "predirty" if dirty_at_start else "clean"
            else:
                state = "changed"
        else:
            tracked_clean = _git(repo, "diff", "--quiet", "--", p).returncode == 0
            untracked = bool(_git(repo, "status", "--porcelain", "--", p).stdout.strip())
            state = "clean" if (tracked_clean and not untracked) else "changed"
        out.append({"path": p, "clean": state != "changed", "state": state})
    return out


# ---------------------------------------------------------------- session audit

def _tool_calls(session_dir: Path):
    """Yield (tool_name, input_dict) for every tool_use in a session, UNTRUNCATED.

    hetero_trace truncates each event to 150 chars, which is right for a human and wrong for
    an audit: a multi-file read_files can name CONTEXT.md past char 150, and the audit would
    then certify as clean exactly the round that dies of HTTP 400.
    """
    path = session_dir / f"{session_dir.name}.messages.json"
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except Exception:  # noqa: BLE001
        return
    for msg in data.get("messages") or []:
        content = msg.get("content")
        if not isinstance(content, list):
            continue
        for b in content:
            if not isinstance(b, dict):
                continue
            if (b.get("type") or b.get("kind")) != "tool_use":
                continue
            yield (b.get("name") or b.get("toolName") or "?",
                   b.get("input") or b.get("args") or {})


def read_list_from_task(task_md: str) -> list[str]:
    """The paths under TASK.md's `## Read first` section -- the coder's allowed reading.

    The planner writes it; this makes it enforceable. A prompt that says "read only what
    TASK.md names" is a request; a check that names the files the coder opened outside that
    list is a measurement.
    """
    out: list[str] = []
    in_sec = False
    for line in (task_md or "").splitlines():
        s = line.strip()
        if s.lower().startswith("## read first"):
            in_sec = True
            continue
        if in_sec and s.startswith("##"):
            break
        if not in_sec or not (s.startswith("-") or s.startswith("*")):
            continue
        for tok in re.split(r"[\s,;]+", s.lstrip("-* ").strip()):
            tok = tok.strip().strip("`'\"()[]").rstrip(":").split(":")[0]
            if tok.endswith(EXTS) and (PATHISH.match(tok) or ABS_PATHISH.match(tok)):
                out.append(tok)
    return sorted(set(out))


def _readable_paths(target: str, repo: str) -> list[Path]:
    """Existing files named by a tool target: a path argument, or a path inside a command.

    A shell `grep -n '' FILE | sed -n '276,345p'` spends the coder's window exactly like an
    open, so the command line is mined for path-like tokens that exist on disk. Tokens that
    are not files (flags, `build`, `&&`) are dropped, which is what keeps `cmake --build
    build -j8` from scoring as a 4-character read.
    """
    out: list[Path] = []
    cands = [target] + [t for t in re.split(r"[\s|;&]+", target)]
    for c in cands:
        c = c.strip().strip("'\"`,;()[]{}")
        if not c or len(c) > 200 or not c.endswith(EXTS):
            continue
        p = Path(c) if Path(c).is_absolute() else Path(repo) / c
        try:
            if p.is_file():
                out.append(p)
        except OSError:
            continue
    return out


def _line_slice(text: str, a, b) -> int:
    """Chars in lines [a, b] (1-based, inclusive, None = open-ended).

    Coerced: session payloads are JSON from a model, so `end_line` arrives as "120" as often
    as it arrives as 120, and a string bound crashed the audit mid-round.
    """
    def _n(v):
        try:
            return int(v)
        except (TypeError, ValueError):
            return None
    a, b = _n(a), _n(b)
    lines = text.splitlines(keepends=True)
    lo = 0 if not a else max(0, a - 1)
    hi = len(lines) if not b else min(len(lines), b)
    return sum(len(l) for l in lines[lo:hi])


# A command that COUNTS, COMPARES or FLAGS is not a read: it puts a number, a filename or a
# boolean into the window, never the file's bytes. `wc -l F`, `grep -c`, `grep -q`,
# `git diff --quiet -- F`, `md5sum F`, `ls -la F`, `test -f F` all cost a few tokens.
# A command that PRINTS costs the slice it prints: `cat F` the file, `sed -n 'A,Bp' F` lines
# A..B, `head -n N F` the first N, `grep PAT F` the matching lines.
_META_ONLY = re.compile(
    r"\b(wc\s+-[lwcm]+|md5sum|sha256sum|stat\s|du\s|ls\s|test\s+-[fdesx]|find\s|sort\s|uniq\s|"
    r"cut\s|tr\s|chmod|touch|mkdir|rm\s|cmake\s+--build|ctest\b|py_compile|"
    r"git\s+(diff\s+--quiet|status|add|commit|checkout|rev-parse|log|show\s+--stat))\b")
_GREP_COUNTY = re.compile(r"\bgrep\b[^|;&]*\s-[a-z]*[cql][a-z]*\b|\bgrep\s+-[a-z]*[cql]\b")
_SED_RANGE = re.compile(r"sed\s+-n\s+'?(\d+)(?:,(\d+))?p")
_HEAD_TAIL = re.compile(r"\b(head|tail)\s+(?:-n\s*)?(\d+)")


def _segment_containing(cmd: str, token: str) -> str:
    """The `&&`/`;`/`|`-delimited segment of `cmd` that mentions `token`."""
    for seg in re.split(r"&&|;|\||\n", cmd):
        if token and token in seg:
            return seg
    return cmd


def _grep_lines(text: str, seg: str):
    """1-based line numbers a printing `grep PATTERN FILE` emits; None if not a grep."""
    m = re.search(r"\bgrep\b((?:\s+[-]{1,2}[A-Za-z-]+(?:=\S+)?)+)\s+(?:-e\s+)?(['\"])(.+?)\2",
                  seg, re.S)
    if not m:
        return None
    opts, pat = m.group(1), m.group(3)
    if re.search(r"[-]{1,2}[a-zA-Z]*[cql]\b", opts) or "--count" in opts or "--quiet" in opts:
        return set()
    try:
        rx = re.compile(pat, re.I if re.search(r"[-]{1,2}i\b", opts) else 0)
    except re.error:
        return None
    return {i for i, l in enumerate(text.splitlines(), 1) if rx.search(l)}


def _sed_pat_lines(text: str, seg: str):
    """1-based line numbers a `sed -n '/A/,/B/p' FILE` emits; None if that is not the form."""
    m = re.search(r"sed\s+-n\s+['\"]?/([^/]+)/\s*,\s*/([^/]+)/p", seg)
    if not m:
        return None
    try:
        a, b = re.compile(m.group(1)), re.compile(m.group(2))
    except re.error:
        return None
    lines = text.splitlines()
    start = next((i for i, l in enumerate(lines) if a.search(l)), None)
    if start is None:
        return set()
    end = next((j for j in range(start + 1, len(lines)) if b.search(lines[j])), len(lines) - 1)
    return set(range(start + 1, end + 2))


def _span_for(p: Path, spec, cmd: str | None):
    """Which LINES of `p` this call admits into the coder's window.

    Returns `None` for "the whole file" and a set of 1-based line numbers for a slice. The
    audit unions these per file, because the window holds the UNION of what was read: reading
    the same 40 lines twice does not grow it, and the re-send cost of doing so is already
    measured by the coder's input-token count (A1a: 9,779,921).

    Two earlier models were both wrong. Charging `st_size` for every path MENTIONED in any
    payload billed A8b 301,823 chars for `git diff --quiet -- CONTEXT.md`, a command that
    prints nothing. Summing per call then billed 746,107 chars for IDEAS.md across fifteen
    `grep -n '<row label>'` calls that each printed two lines. The union of the lines actually
    admitted is the only one of the three that tracks the context wall.
    """
    try:
        text = p.read_text(encoding="utf-8", errors="replace")
    except (OSError, MemoryError):
        return set()
    nlines = len(text.splitlines())
    if isinstance(spec, dict):                      # read_files: whole file, or a range
        a, b = spec.get("start_line"), spec.get("end_line")
        try:
            lo = 1 if a is None else max(1, int(a))
            hi = nlines if b is None else min(nlines, int(b))
        except (TypeError, ValueError):
            return None                             # unparseable bound: assume the file
        return set() if lo > hi else set(range(lo, hi + 1)) if a or b else None
    if not cmd:
        return None
    seg = _segment_containing(cmd, p.name)
    if _META_ONLY.search(seg) or _GREP_COUNTY.search(seg):
        return set()                                # counts/compares/flags: prints no content
    m = _SED_RANGE.search(seg)
    if m:
        lo = max(1, int(m.group(1)))
        hi = nlines if not m.group(2) else min(nlines, int(m.group(2)))
        return set(range(lo, hi + 1))
    lines = _sed_pat_lines(text, seg)
    if lines is not None:
        return lines
    lines = _grep_lines(text, seg)
    if lines is not None:
        return lines
    m = _HEAD_TAIL.search(seg)
    if m:
        n = int(m.group(2))
        rng = range(1, n + 1) if m.group(1) == "head" else range(max(1, nlines - n + 1), nlines + 1)
        return set(rng)
    return None                                     # cat / nl / awk / unknown: assume the file


def _span_chars(text: str, span) -> int:
    """Chars covered by a span (None = whole file, else a set of 1-based line numbers)."""
    if span is None:
        return len(text)
    lines = text.splitlines(keepends=True)
    return sum(len(lines[i - 1]) for i in span if 1 <= i <= len(lines))


def audit_reads(coder_config: str, since_ts: float, max_sessions: int = 20,
                repo: str = ".", until_ts: float | None = None) -> dict:
    """Which files the coder ACTUALLY opened, every forbidden read, and what it cost.

    A shell `grep ... CONTEXT.md` counts too: the coder's window is the constraint, and a
    grep that prints a slice of a 302 KB ledger spends it just like an open.

    `read_chars` is the number the first A1 round needed: 11 real files, 284,188 chars on
    disk = ~71k tokens against a 60.7k window, and zero files changed. `files_opened: 28`
    looked like activity; nothing named the window.

    `until_ts` bounds the window at the top. Without it the audit means "everything since",
    so scoring the 2026-11-16 B9 round in `hetero_selftest.py` also swept in the 2026-11-17
    A1 round and charged B9 for A1's 71k tokens of reading. A round's measurement must cover
    that round.
    """
    sessions = [s for s in T.newest_sessions(coder_config, max_sessions)
                if s.stat().st_mtime >= since_ts - 120.0
                and (until_ts is None or s.stat().st_mtime <= until_ts + 2.0)]
    files: set[str] = set()
    spans: dict[str, dict] = {}        # rel -> {"full": bool, "lines": set[int]}
    forbidden: list[dict] = []
    calls = 0
    for s in sessions:
        for _name, inp in _tool_calls(s):
            calls += 1
            targets: list[tuple[str, object]] = []
            if isinstance(inp, dict):
                for key in ("path", "filePath", "absolutePath", "file_path"):
                    v = inp.get(key)
                    if isinstance(v, str):
                        targets.append((v, None))
                for f in (inp.get("files") or []):
                    if isinstance(f, dict) and isinstance(f.get("path"), str):
                        targets.append((f["path"], f))
                cmds = inp.get("commands") or inp.get("command") or []
                if isinstance(cmds, str):
                    cmds = [cmds]
                if isinstance(cmds, list):
                    targets.extend((c, c) for c in cmds if isinstance(c, str))
            for t, spec in targets:
                files.add(t)
                base = Path(t).name
                sev = forbidden_severity(t)
                if sev:
                    forbidden.append({"file": base, "severity": sev,
                                      "session": s.name, "evidence": t[:200]})
                cmd = spec if isinstance(spec, str) else None
                rd = spec if isinstance(spec, dict) else None
                for p in _readable_paths(t, repo):
                    try:
                        rel = str(p.resolve().relative_to(Path(repo).resolve()))
                    except (ValueError, OSError):
                        rel = str(p)
                    span = _span_for(p, rd, cmd)
                    acc = spans.setdefault(rel, {"full": False, "lines": set()})
                    if span is None:
                        acc["full"] = True          # a whole-file read covers every line
                    else:
                        acc["lines"] |= span
    hard = sum(1 for f in forbidden if f["severity"] == "hard")

    def _covered(rel: str, acc: dict) -> int:
        p = Path(repo) / rel
        if not p.is_file():
            p = Path(rel)
        try:
            text = p.read_text(encoding="utf-8", errors="replace")
        except (OSError, MemoryError):
            return 0
        return _span_chars(text, None if acc["full"] else acc["lines"])

    opened = {rel: _covered(rel, acc) for rel, acc in spans.items() if _covered(rel, acc)}
    chars = sum(opened.values())
    biggest = sorted(opened.items(), key=lambda kv: -kv[1])[:5]
    # Which of that spend was a WHOLE-FILE read -- the SHAPE, not just the total. The audit
    # already knows: spans[rel]["full"] is set when a call admitted a file with no range (a
    # read_files with no start_line/end_line, a bare cat, an unparseable bound). The total
    # alone cannot tell a planner what to change. B6b read 242,328 tokens, and 238,334 of
    # them -- 98% -- came from 29 files read whole, while the total-only check named three
    # paths and said nothing about the pattern CODER_RULES rule 3 already bans.
    whole = sorted(({"path": rel, "chars": opened[rel]} for rel in spans
                    if spans[rel].get("full") and opened.get(rel)),
                   key=lambda w: -w["chars"])
    return {"sessions": [s.name for s in sessions], "tool_calls": calls,
            "files_opened": len(files), "forbidden": forbidden,
            "forbidden_hard": hard, "forbidden_soft": len(forbidden) - hard,
            "opened": opened, "opened_files": len(opened), "read_chars": chars,
            "read_tokens": chars // 4,
            "whole_file_reads": whole,
            "whole_read_chars": sum(w["chars"] for w in whole),
            "whole_read_tokens": sum(w["chars"] for w in whole) // 4,
            "biggest_reads": [{"path": p, "chars": n} for p, n in biggest]}


# ------------------------------------------------------------------- the verdict

def acceptance(repo: str, base: dict, task_md: str, build_dir: str,
               gate: dict, reads: dict, coder: dict | None = None) -> dict:
    """Score a finished round. `ok` is the AND of every HARD check."""
    after = baseline(repo, build_dir)
    touched = sorted(set(after["porcelain"]) - set(base["porcelain"]))
    repaired = sorted(set(base["porcelain"]) - set(after["porcelain"]))
    allowed = scope_from_task(task_md)
    violations = scope_check(touched, allowed)
    scope_lit, scope_glob, scope_nd = scope_required(repo, task_md)
    delivered = delivered_check(repo, scope_lit, base.get("watch"))
    undelivered = [d["path"] for d in delivered if not d["delivered"]]
    hard_dnt, partial_dnt = not_touch_from_task(task_md)
    clean = clean_check(repo, hard_dnt, base.get("watch"))
    changed_dnt = [c["path"] for c in clean if c["state"] == "changed"]
    predirty_dnt = [c["path"] for c in clean if c["state"] == "predirty"]
    unobs_dnt = [c["path"] for c in clean if c["state"] == "unobservable"]

    checks: list[dict] = []

    def add(name: str, ok: bool, detail: str, hard: bool = True) -> None:
        checks.append({"name": name, "ok": ok, "detail": detail, "hard": hard})

    b, a = base.get("tests"), after.get("tests")
    add("gate_passed", bool(gate.get("passed")),
        f"gate green after {gate.get('rounds', '?')} round(s)")
    add("test_count_not_lower", b is not None and a is not None and a >= b, f"tests {b} -> {a}")
    add("test_count_measured", a is not None,
        f"ctest -N read from '{build_dir}', the dir --check-cmd tests", hard=False)
    add("scope_declared", bool(allowed),
        f"{len(allowed)} pattern(s) parsed from '## Files in scope'"
        + ("" if allowed else " -- the scope check below is VACUOUS, read the touched list"),
        hard=False)
    # The reason a vacuous scope happens at all, named where it is visible. TASK.md is
    # pre-dirty at every baseline, so porcelain cannot see it being rewritten; only a content
    # fingerprint can. HARD whenever the baseline recorded one.
    base_tm, now_tm = base.get("task_md_hash"), task_fingerprint(task_md)
    tm_moved = base_tm is not None and base_tm != now_tm
    add("task_md_intact", not tm_moved,
        (f"TASK.md fingerprint {base_tm} -> {now_tm}: the round OVERWROTE ITS OWN WORK ORDER. "
         "Every scope check below is parsed from the destroyed contract, so scope_declared "
         "goes vacuous and scope_respected then flags EVERY touched file -- including the "
         "work that was already finished. A1b did this on instruction from its own DONE_WHEN, "
         "which told the coder to write a one-line TASK.md and run a nested round."
         if tm_moved else
         f"TASK.md fingerprint {now_tm} unchanged since baseline"
         + ("" if base_tm is not None else " (baseline recorded none, so this is soft)")),
        hard=base_tm is not None)
    # A round that commits mid-flight blinds `touched`: porcelain is relative to HEAD, so
    # the commit erases the round's own edits from the list every scope check reads. A1a's
    # coder ran `git add` + `git commit` + two `--amend`s, and the acceptance layer scored
    # only the two files written AFTER the commit. HARD on purpose: the driver owns the
    # commit policy, and a commit a halt cannot revert is not a small thing.
    moved = after.get("head") != base.get("head")
    add("head_unchanged", not moved,
        (f"HEAD {base.get('head')} -> {after.get('head')}: the coder committed mid-round. "
         "`touched` is porcelain-based, so the commit erased the round's own edits from it "
         "and the scope checks scored the bookkeeping written after the commit. The DRIVER "
         "commits; a coder commit is unreviewed and a halt cannot undo it."
         if moved else f"HEAD {after.get('head')} unchanged since baseline"))
    handoff_exempt = [p for p in touched
                      if is_handoff_medium(p) and not _matches(p, list(ALWAYS_ALLOWED))]
    add("scope_respected", not violations,
        f"{len(touched)} touched, {len(violations)} outside 'Files in scope'"
        + (f": {violations}" if violations else "")
        + (f"; {len(handoff_exempt)} handoff artifact(s) under a MOVED dir exempt: "
           f"{handoff_exempt}" if handoff_exempt else ""))
    # The reverse of the check above, and the one this repo was missing. `scope_respected`
    # proves the coder stayed inside the lines; it says nothing about whether it filled them
    # in. A round that declares two files and edits one is under-delivery, and the gate used
    # to call it PASS ("1 touched, 0 outside scope"). Under-delivery is the failure mode of a
    # coder that runs out of context, loses the plot, or quietly skips the hard half -- and a
    # docs round's gate cannot see it, because the suite never moves.
    add("scope_complete", not undelivered,
        f"{len(delivered) - len(undelivered)}/{len(delivered)} declared in-scope file(s) "
        f"delivered" + (f"; SKIPPED: {undelivered}" if undelivered else "")
        + (f"; {len(scope_nd)} declared entry(ies) are NON-DELIVERABLE by contract and are "
           f"NOT demanded: {scope_nd} (root RESULT.md is appended by the harness after the "
           f"leg; a .patch under .cache/ is a halted-attempt artifact the round is told to "
           f"READ, not write)" if scope_nd else "")
        + (f"; {len(scope_glob)} glob/dir scope entry(ies) satisfied by any matching edit"
           if scope_glob else ""))
    add("do_not_touch_clean", not changed_dnt,
        f"{len(clean) - len(changed_dnt)}/{len(clean)} unchanged since baseline"
        + (f"; CHANGED: {changed_dnt}" if changed_dnt else "")
        + (f"; {len(predirty_dnt)} were already dirty at baseline (not this round's doing)"
           if predirty_dnt else "")
        + (f"; {len(unobs_dnt)} UNOBSERVABLE (path exists nowhere, guard is vacuous): {unobs_dnt}"
           if unobs_dnt else "")
        + (f"; {len(partial_dnt)} ranged entries not machine-checkable" if partial_dnt else ""))
    # THE RECORD TRIPWIRE. `RESULT.md` is one shared file that every round rewrites, so a
    # report survives only if the next round inherits it -- and on the 0.6 slate it did not:
    # C4a's round destroyed C2a's and C3b's sections, and the only reason C2a's is readable
    # today is that `snapshot_trail` copied the shared file mid-flight. The structural fix is
    # the harness appending each round's own fragment (see `fold_result_fragment` in
    # hetero_phase.py), which makes loss impossible for the common path. This row is the
    # tripwire for what that does not cover: a round that rewrites the canonical file
    # directly, or a section lost to anything other than the harness's own append. HARD --
    # a destroyed report is the loss this whole module exists to prevent, and it is silent:
    # every other check can pass over it, as they did for C2a and C3b.
    base_secs = (base or {}).get("result_sections") or []
    now_secs = result_sections(repo)
    lost_secs = [s for s in base_secs if s not in now_secs]
    add("result_history_preserved", not lost_secs,
        f"{len(base_secs)} `# RESULT:` section(s) at baseline, {len(now_secs)} now"
        + (f"; LOST: {lost_secs[:3]}" + (f" (+{len(lost_secs) - 3} more)"
           if len(lost_secs) > 3 else "") if lost_secs else "")
        + ("" if base_secs else " -- no prior sections in the canonical record, nothing to preserve"))
    # The twin of `scope_declared`, and the one that was missing. C1a's TASK.md declares TEN
    # do-not-touch files; the backtick-only parser returned an empty set, and the row above
    # printed `0/0 unchanged since baseline` and said **ok**. `scope_declared` existed and
    # printed its vacuity SOFT, so the round still scored. A guard that points at nothing
    # watches nothing, and the count of what it watches is the only way to see that.
    add("dnt_declared", bool(hard_dnt) or bool(partial_dnt),
        f"{len(hard_dnt)} hard + {len(partial_dnt)} ranged do-not-touch pattern(s) parsed"
        + ("" if (hard_dnt or partial_dnt) else
           " -- the do-not-touch gate above is VACUOUS: it reports 0/0 and passes every round"),
        hard=False)
    gaps = scope_parse_gaps(task_md)
    add("scope_parsable", not gaps,
        ("; ".join(gaps) + " -- the parser and this TASK.md disagree, so BOTH scope gates "
         "watch nothing; the format uses bullets the parser cannot read")
        if gaps else "both scope sections parse to paths", hard=False)
    # A guard that points at nothing watches nothing. Not hard: a plan is allowed a typo in a
    # path that never mattered, and failing a good round for that is the false-FAIL direction
    # this module has already been burned by. But it must be LOUD -- an all-green
    # `do_not_touch_clean 29/29` that contains 5 unwatchable paths is a partial number, and
    # the bare `ideas_handoff_prompt.md` entry is exactly the in-scope file the guard meant to
    # protect, listed at a path that cannot be seen.
    add("do_not_touch_observable", not unobs_dnt,
        f"{len(clean) - len(unobs_dnt)}/{len(clean)} do-not-touch path(s) actually resolvable"
        + (f"; vacuous: {unobs_dnt}" if unobs_dnt else ""),
        hard=False)
    add("profile_md5_stable",
        base.get("md5") is not None and base.get("md5") == after.get("md5"),
        f"{str(base.get('md5'))[:12]}... -> {str(after.get('md5'))[:12]}...", hard=False)
    add("no_forbidden_reads", reads.get("forbidden_hard", 0) == 0,
        f"{reads.get('forbidden_hard', 0)} hard (CONTEXT.md) / "
        f"{reads.get('forbidden_soft', 0)} soft (NEXT_STEPS, IDEAS) "
        f"of {reads.get('tool_calls', 0)} tool calls")

    # Reading discipline, measured. The first A1 round opened 28 files, read ~60k tokens of
    # them, and changed zero -- `files_opened: 28` looked like activity and nothing named the
    # window. `read_budget` is that number; `reads_from_read_list` names what was opened
    # outside the list TASK.md gave. Both are soft until they are egregious: a coder that
    # discovers it must open one more file is doing the job the handoff asks for, and a hard
    # check there would push it to work from memory instead.
    rtok = reads.get("read_tokens", 0)
    big = "; ".join(f"{b['path']} {b['chars']:,}"
                    for b in (reads.get("biggest_reads") or [])[:3])
    # The hard line is a FRACTION OF THE WINDOW, not a multiple of the target. The old
    # `> 2x budget` rule was calibrated on the pre-union measure and on a 60.7k window; with
    # the coder at 131,072 it failed rounds that had plenty of room left. A1 read ~84k tokens
    # into a 60.7k window and died at the wall; A8b read ~87k into a 126.2k window and shipped.
    # Same number, opposite outcomes — so the threshold has to be the window's, not a constant.
    frac = rtok / CODER_ROOM if CODER_ROOM else 0.0
    add("read_budget", rtok <= READ_BUDGET_TOKENS,
        f"{reads.get('read_chars', 0):,} chars ~= {rtok:,} tokens of window content across "
        f"{reads.get('opened_files', 0)} file(s) = {frac * 100:.0f}% of the "
        f"{CODER_ROOM:,}-token coder window (target {READ_BUDGET_TOKENS:,} tok"
        + (f"; biggest: {big}" if big else "") + ")",
        hard=rtok > READ_BUDGET_HARD_FRAC * CODER_ROOM)
    # WHOLE-FILE READS -- the SHAPE of the spend, which is the part a planner can act on.
    # `read_budget` says how much; it cannot say what to change. B6b: 242,328 tokens read,
    # 238,334 of them (98%) from 29 files read WHOLE, including three the manifest named with
    # a size and the words "by range ONLY" (GameRenderer.cpp 110,374 of 110,396 chars;
    # Game.cpp 107,441 of 107,486; Game.hpp 66,790 of 66,810) and the two docs CODER_RULES
    # rule 4 bans at any size (IDEAS.md whole, plus a copy of it written to /tmp and read
    # again -- 150,363 chars that obey the letter of the rule and spend the whole window).
    # Only whole reads OUTSIDE the declared scope count: the manifests authorize whole reads
    # of small in-scope files in so many words ("include/Constants.hpp whole (small)"), and a
    # test file the round is writing is not a defect. Soft below the same fraction of the
    # window read_budget uses -- a wide read is a warning, not a failed round.
    whole = reads.get("whole_file_reads") or []
    out_whole = [w for w in whole if isinstance(w, dict) and w.get("path")
                 and not _matches(w["path"], allowed)
                 and not _matches(w["path"], list(ALWAYS_ALLOWED))]
    wtok = sum(int(w.get("chars") or 0) for w in out_whole) // 4
    wbig = "; ".join(f"{w['path']} {int(w['chars']):,}" for w in out_whole[:3])
    add("whole_file_reads", wtok <= READ_BUDGET_TOKENS,
        f"{len(out_whole)}/{len(whole)} whole-file read(s) are OUTSIDE the declared scope "
        f"= {wtok:,} tok of the {rtok:,} this round read"
        + (f"; {len(whole) - len(out_whole)} whole read(s) inside scope, allowed"
           if len(whole) > len(out_whole) else "")
        + (f"; biggest: {wbig}" if wbig else ""),
        hard=wtok > READ_BUDGET_HARD_FRAC * CODER_ROOM)
    # FORBIDDEN WHOLE READS -- the manifest's own read-shape rule, ENFORCED. The row above
    # asks "did the coder read whole OUTSIDE scope?"; this asks "did the coder read whole
    # something the manifest told it to read by range?" Scope membership is not a defence
    # here, which is the whole point: the expensive in-scope whole reads are exactly the
    # ones the row above waves through. See `whole_ban_from_task` for the measurement.
    ban = whole_ban_from_task(task_md, repo)
    hits = [w for w in whole if isinstance(w, dict) and w.get("path")
            and _matches(w["path"], ban)]
    ftok = sum(int(w.get("chars") or 0) for w in hits) // 4
    fbig = "; ".join(f"{w['path']} {int(w['chars']):,}" for w in hits[:3])
    add("forbidden_whole_reads", not hits,
        f"{len(ban)} path(s) banned whole by the manifest (BY RANGE ONLY / NEVER open): "
        + (f"{len(hits)} read WHOLE = {ftok:,} tok; {fbig}" if hits
           else "none of them read whole")
        + ("" if ban else " -- NO read-shape ban declared, so this gate watches nothing"),
        hard=ftok > READ_BUDGET_HARD_FRAC * CODER_ROOM)
    read_list = read_list_from_task(task_md)
    if read_list:
        allow = set(read_list) | set(allowed) | {Path(p).name for p in ALWAYS_ALLOWED}
        off = sorted(p for p in (reads.get("opened") or {})
                     if not any(p == a or p.endswith("/" + a)
                                or Path(p).name == Path(a).name for a in allow))
        add("reads_from_read_list", not off,
            f"{len(read_list)} path(s) in 'Read first'; "
            + (f"opened outside it: {off[:6]}" if off
               else "every read was on the list"), hard=False)
    else:
        add("reads_from_read_list", False,
            "TASK.md has no '## Read first' section, so the coder's reading has no list to "
            "be measured against -- the planner template requires one", hard=False)

    # The check this repo needed and did not have. A coder that dies at the context wall
    # (finish=error, the 65,536 signature in hetero_README.md) leaves a HALF-DONE tree, and
    # a docs/config round's gate is blind to it: the suite is untouched by a markdown edit,
    # so the gate goes green over an unfinished job. Agent liveness is the one thing the
    # gate structurally cannot see, so it must be asserted here.
    legs = (coder or {}).get("legs") or []
    dead = [f"{l.get('coder', '?')}:{l.get('finish')}" for l in legs
            if l.get("finish") not in ("completed", None)]
    add("coder_finished_clean", not dead,
        f"{len(legs)} leg(s): " + (", ".join(str(l.get("finish")) for l in legs) or "none")
        + (f" -- DIED mid-round ({dead}); the gate cannot see an unfinished job" if dead else ""))

    return {"ok": all(c["ok"] for c in checks if c["hard"]),
            "baseline": base, "after": after, "touched": touched, "repaired": repaired,
            "scope_allowed": allowed, "scope_violations": violations,
            "scope_required": scope_lit, "scope_delivered": delivered,
            "scope_non_deliverable": scope_nd,
            "scope_undelivered": undelivered,
            "do_not_touch_hard": clean, "do_not_touch_partial": partial_dnt,
            "checks": checks}


def summary_line(acc: dict) -> str:
    """One human line for LEDGER.md: the verdict plus the numbers behind it."""
    tests = f"{acc['baseline'].get('tests')}->{acc['after'].get('tests')}"
    dnt = acc["do_not_touch_hard"]
    dnt_bad = sum(1 for c in dnt if not c["clean"])
    n_bad = len(acc["scope_violations"])
    n_skip = len(acc.get("scope_undelivered", []))
    failed = [c["name"] for c in acc["checks"] if c["hard"] and not c["ok"]]
    return (f"acceptance {'PASS' if acc['ok'] else 'FAIL'}: tests {tests}, "
            f"{len(acc['touched'])} file(s) touched"
            + (f" ({n_bad} out of scope)" if n_bad else "")
            + (f" ({n_skip} declared file(s) SKIPPED: {acc['scope_undelivered']})" if n_skip else "")
            + f", do-not-touch {len(dnt) - dnt_bad}/{len(dnt)} clean"
            + (f" [FAILED: {', '.join(failed)}]" if failed else ""))


def write_metrics(repo: str, record: dict) -> Path:
    """Append one JSON line. JSONL, not a table: comparing two models honestly means keeping
    every raw number, and a benchmark run is a scatter of rounds, not a row per round."""
    path = Path(repo) / HANDOFF_DIR / METRICS_FILE
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("a", encoding="utf-8") as fh:
        fh.write(json.dumps(record, ensure_ascii=False, sort_keys=True) + "\n")
    return path

