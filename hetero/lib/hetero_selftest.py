#!/usr/bin/env python3
"""Self-test for hetero_metrics: score the real B9 round, then prove every check CAN go red.

Run it after touching hetero_metrics.py:  ./hetero_selftest.py

Every control names a path that is ACTUALLY dirty in the tree. A control that removes a
clean path from the baseline is a no-op that "passes" for the wrong reason -- which is
exactly how the first version of this file was wrong, and how the checker's own
re.escape(title) bug (spaces escaped into `\\ `, a regex that cannot match a space) hid
until the controls were written.
"""
import ast
import atexit
import contextlib
import io
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import hetero_metrics as M
import hetero_lib as H

REPO = str(Path(__file__).resolve().parents[2])   # the REPO ROOT, not hetero/lib

# The harness sources live HERE, not at REPO: the repo root holds NO harness files at all
# (they all moved under hetero/{bin,lib} on 2026-11-26, and the ten forwarding stubs that
# briefly stayed behind are gone). A control that reads harness SOURCE through REPO therefore
# reads a file that does not exist, and a `.index()` on it raises -- which is exactly how this
# suite died on 2026-11-26, when the root still held 1.6 KB stubs (`ValueError: substring not
# found` at the STATUS-before-DRIVER precedence control, a real trap, silently disarmed).
# Use _src(). Section xx pins the root-clean invariant so the layout cannot rot back.
_SRCDIR = Path(__file__).resolve().parent


def _src(name: str) -> str:
    """The REAL harness source, by file name (the repo root has none)."""
    p = _SRCDIR / name
    if not p.is_file():
        raise AssertionError(f"selftest: harness source missing: {p}")
    return p.read_text(encoding="utf-8")

# The fixture's dirty-path set, SYNTHESISED IN MEMORY. The first version read it off
# live["porcelain"] and then named those paths in the controls -- true only while those
# files happened to be dirty, which stopped being true the moment a round committed its
# work (B9's tests/test_logger.cpp at 9a29148), and at a clean tree every control then
# "passed" because its path resolved to nothing. BASE_DIRTY is the fixture's own claim
# about what was already dirty when the round started; controls that need a path to be
# genuinely dirty CREATE it on disk (_fixture_touch) and remove it after (_fixture_clear),
# because `git status --porcelain -- <nowhere>` prints nothing and an absent path proves
# nothing. A control that passes because its path resolves to nothing is a failure, not a
# pass -- so the controls that name a dirty path also assert that path is OBSERVABLE.
BASE_DIRTY: list[str] = []

# Transient fixtures are created by a control and undone by that same control; PERMANENT
# fixtures exist BEFORE the baseline snapshot is taken, which is what makes a path
# honestly pre-dirty at a clean tree. Both are cleared at the end of the run.
FIXTURES: list[tuple[str, str | None]] = []
PERMANENT: list[tuple[str, str | None]] = []

# The only content a fixture is allowed to write. Named so `_fixture_undo` can recognise a
# synthetic file left behind by a crashed run and delete it, rather than preserving it.
SYNTH = "synthetic selftest fixture -- not a real round's output\n"


def _deleted_tracked() -> set[str]:
    """Tracked paths currently deleted in the working tree."""
    try:
        out = subprocess.run(["git", "-C", REPO, "status", "--porcelain"],
                             text=True, capture_output=True).stdout
    except Exception:
        return set()
    return {l[3:].strip() for l in out.splitlines() if l[:2] == " D"}


# The selftest must not leave a TRACKED file deleted. Control (cc) proved write_master creates
# the night report by DELETING it -- and never put it back, so every run destroyed the real
# report. Snapshotting at start turns that into a control failure instead of tree damage the
# operator finds in git status: only deletions NOT already present at start count, so a
# pre-existing deletion never fails the run spuriously.
_START_DELETED = _deleted_tracked()


def _fixture_touch(rel: str) -> str:
    """Create one fixture path so the control that names it is OBSERVABLE, not vacuous.

    A path that already has content (a real round wrote it) is appended to rather than
    overwritten; _fixture_clear puts the original bytes back either way, so the selftest
    never destroys a round's output and never leaves the tree dirty.
    """
    p = Path(REPO) / rel
    p.parent.mkdir(parents=True, exist_ok=True)
    if p.exists():
        original = p.read_text(encoding="utf-8")
        p.write_text(original + SYNTH,
                     encoding="utf-8")
    else:
        original = None
        p.write_text(SYNTH,
                     encoding="utf-8")
    FIXTURES.append((rel, original))
    return rel


def _fixture_touch_permanent(rel: str) -> str:
    """Same as _fixture_touch, but kept until the very end of the run."""
    p = Path(REPO) / rel
    p.parent.mkdir(parents=True, exist_ok=True)
    if p.exists():
        original = p.read_text(encoding="utf-8")
        p.write_text(original + SYNTH,
                     encoding="utf-8")
    else:
        original = None
        p.write_text(SYNTH,
                     encoding="utf-8")
    PERMANENT.append((rel, original))
    return rel


def _fixture_undo(entries: list[tuple[str, str | None]]) -> None:
    """Undo one fixture list: the selftest must not leave the tree dirty.

    Restoring `original` is not enough. If an EARLIER selftest run crashed between
    `_fixture_touch` and its undo, the synthetic file is left in the tree; the next run
    then sees it as pre-existing content, records it as `original`, and "restores" the
    synthetic bytes forever -- a leak that outlives the crash that caused it. Measured:
    `.summaries/0.4/pre_dirty_probe.md` sat untracked in the tree through a full round.
    So a file whose whole content is the synthetic marker is DELETED, whoever wrote it.
    """
    for rel, original in entries:
        p = Path(REPO) / rel
        try:
            if original is None:
                p.unlink()
            else:
                p.write_text(original, encoding="utf-8")
                if p.read_text(encoding="utf-8") == SYNTH:
                    p.unlink()   # a leak from a crashed run, not a real round's output
        except FileNotFoundError:
            pass
    entries.clear()


def _fixture_clear() -> None:
    """Undo the transient fixtures."""
    _fixture_undo(FIXTURES)


def _base_clean_at(rel: str) -> dict:
    """A copy of the fixture baseline that CLAIMS `rel` was clean when the round started.

    The fixture's own claim, not the tree's: whether the path happens to be dirty now is
    irrelevant, and `after.porcelain - base.porcelain` is blind to a path that was already
    dirty at baseline -- so a control that relies on the tree for its premise rots the
    moment a round writes the file it probes. The path is created on disk by _fixture_touch,
    so the after-state is real and the edit is genuinely OBSERVABLE.
    """
    return dict(base, porcelain=[p for p in base["porcelain"] if p != rel])

# The B9 round's work order, SNAPSHOTED INLINE. Reading TASK.md off disk couples this fixture
# to whichever round ran last: TASK.md is overwritten every round, so "the real B9 round must
# PASS" is guaranteed to rot the moment a new round lands -- and it did. The docs round that
# followed B9 declares two .md briefs as its scope, which made B9's tests/test_logger.cpp score
# as OUT of scope and turned this file red on a metrics bug that did not exist. The fixture is
# inline so the assertion tests hetero_metrics, not the luck of the last round.
B9_TASK = """# TASK: B9 - lock the StreamLog half of the logger flush-per-record contract

## Files in scope
- `tests/test_logger.cpp` - append-only; the existing helpers and cases stay byte-identical.

## Do exactly
1. Append three `[Logger][B9]` stream cases. No production-code change in the final state.

## Do NOT touch
- `.summaries/0.4/CONTEXT.md`, `first_handoff.md`, `LEDGER.md`
- `CMakeLists.txt`
"""
tmd = B9_TASK

# ---- 1. the forbidden-read audit, against the coder sessions from the real B9 round
# B9's coder session id 1794831224160_kdjve -> epoch 1794831224.160 (2026-11-16 ~12:13Z)
CODER_T0 = 1794831224.0
# B9 ran ~12:13Z on 2026-11-16 and finished well inside an hour. The bound matters: without
# `until_ts` the audit means "everything since T0", so this control swept in the 2026-11-17
# A1 round and charged B9 for A1's 71k tokens of reading -- a control that fails for a
# reason that has nothing to do with what it controls.
reads = M.audit_reads(H.CODER_DIR, CODER_T0, repo=REPO, until_ts=CODER_T0 + 3600)
print("=== forbidden-read audit (real coder sessions) ===")
print("sessions:", reads["sessions"])
print("tool_calls:", reads["tool_calls"], "| files_opened:", reads["files_opened"],
      "| read:", format(reads["read_chars"], ","), "chars ~=",
      format(reads["read_tokens"], ","), "tokens (budget",
      format(M.READ_BUDGET_TOKENS, ","), ")")
print("forbidden hard:", reads["forbidden_hard"], "soft:", reads["forbidden_soft"])
for f in reads["forbidden"][:6]:
    print("   ", f["severity"], f["file"], "<-", f["evidence"][:90])

# ---- 2. the B9 fixture, SYNTHESISED IN MEMORY
# The first version rebuilt the baseline from live["porcelain"] and asserted
# `touched == ["tests/test_logger.cpp"]` -- true only while that file happened to be dirty,
# which stopped being true the moment B9's work was committed (9a29148). The fixture now
# carries its own state: the declared file's baseline hash is PINED to a wrong value, so
# `delivered_check` reads it as DELIVERED by content -- the measurement B9 really made --
# whatever the tree looks like, and the pre-existing-dirt controls name a fixture file that
# is CREATED BEFORE the baseline snapshot, so it is honestly pre-dirty at a clean tree.
PRE_DIRTY = _fixture_touch_permanent(".summaries/0.4/pre_dirty_probe.md")
live = M.baseline(REPO, "build")
HARD = M.not_touch_from_task(tmd)[0]
B9_FILE = "tests/test_logger.cpp"
base = {"ts": "2026-11-16T12:13:43Z", "tests": 458, "md5": live["md5"],
        # B9 committed nothing, so its fixture claims the HEAD it is measured against --
        # the same rule as `porcelain`: the fixture owns its own premise rather than
        # inheriting the luck of the tree. A literal here would fail `head_unchanged` the
        # moment any commit lands, for a reason that has nothing to do with B9.
        "head": live["head"],
        "porcelain": sorted(set(live["porcelain"]) | set(BASE_DIRTY)),
        "watch": {p: M.file_hash(str(Path(REPO) / p)) for p in HARD}}
base["watch"][B9_FILE] = "deadbeef"   # pinned: the round moved the file's content
gate = {"requested": True, "passed": True, "rounds": 1,
        "check_cmd": "cmake --build build -j4 && ctest --test-dir build --output-on-failure"}
acc = M.acceptance(REPO, base, tmd, "build", gate, reads)
print("\n=== acceptance for the B9 fixture ===")
for c in acc["checks"]:
    print(f"  {'ok  ' if c['ok'] else 'FAIL'} {c['name']:<23} {c['detail']}"
          + ("" if c["hard"] else "  (soft)"))
print("  touched:", acc["touched"])
print("  scope allowed:", acc["scope_allowed"])
print("  scope required:", acc["scope_required"],
      "-> undelivered:", acc["scope_undelivered"])
print("  verdict:", M.summary_line(acc))
b9_delivered = [d for d in acc["scope_delivered"] if d["path"] == B9_FILE]
assert acc["ok"], "the B9 fixture must PASS"
assert b9_delivered and b9_delivered[0]["delivered"], (
    f"the B9 fixture's declared file must be judged DELIVERED, got: {acc['scope_delivered']}")

# ---- 3. prove the checks can go red (synthetic; the fixture owns its own state)
# A control is only real if the path it names is OBSERVABLE. The first version sourced
# every path from live['porcelain'] -- true only while those files happened to be dirty,
# which stopped being true the moment a round committed its work (B9's file at 9a29148),
# and at a clean tree each control would "pass" because its path resolves to nothing.
# The baseline dirty set is therefore SYNTHETIC (BASE_DIRTY: an honestly clean tree), the
# baseline hashes are PINED (controls (e),(h),(j),(k),(l),(m) already do), and the two
# controls that need a path to be genuinely dirty CREATE it on disk and remove it after --
# `git status --porcelain -- <nowhere>` prints nothing, so an absent path proves nothing.

print("\n=== negative controls ===")
print("baseline dirty paths (synthetic, clean tree):", len(BASE_DIRTY))
bad = []

# (a) a file touched outside the plan's scope. The path is CREATED here -- an out-of-scope
#     edit that is only "detected" because the path resolves to nothing is the bug this
#     project has hit three times. The archive dir is NOT exempt: ALWAYS_ALLOWED is derived
#     from the RESOLVED handoff dir, so a .summaries/0.4/ edit must be named.
ARCHIVE_NOTE = ".summaries/0.4/notes.md"
_fixture_touch(ARCHIVE_NOTE)
b2 = _base_clean_at(ARCHIVE_NOTE)
a2 = M.acceptance(REPO, b2, tmd, "build", gate, reads)
bad.append(("out-of-scope edit",
            not a2["ok"] and ARCHIVE_NOTE in a2["touched"],
            f"{M.summary_line(a2)} :: touched={a2['touched']}"))
_fixture_clear()

# (b) the gate red
a3 = M.acceptance(REPO, base, tmd, "build", dict(gate, passed=False, rounds=3), reads)
bad.append(("gate failed", not a3["ok"], M.summary_line(a3)))

# (c) test count went DOWN. The baseline must exceed what acceptance is about to MEASURE:
#     it re-counts the suite live, so a fixture literal rots. This control hard-coded 470
#     against a fixture baseline of 458 while the live suite was 461, passed for months, and
#     broke the day A5 added 46 tests -- 470 -> 508 is an INCREASE, so the check went green,
#     the control stopped testing anything, and the selftest went red on a healthy harness.
#     Same rule as a postcheck threshold: derive it from the live tree, in the session that
#     runs it. M.test_count is the SAME counter acceptance uses, so fixture and check agree.
live_tests = M.test_count(REPO, "build") or base["tests"]
b4 = dict(base, tests=live_tests + 9)
a4 = M.acceptance(REPO, b4, tmd, "build", gate, reads)
bad.append((f"count dropped {live_tests + 9}->{live_tests}", not a4["ok"],
            M.summary_line(a4)))

# (d) a forbidden read
r5 = dict(reads, forbidden_hard=1)
a5 = M.acceptance(REPO, base, tmd, "build", gate, r5)
bad.append(("CONTEXT.md read", not a5["ok"], M.summary_line(a5)))

# (e) a do-not-touch file left dirty, isolated from the scope check: the synthetic plan
#     ALLOWS the path (so scope_respected must pass) and forbids touching it. The path is
#     a fixture created BEFORE the baseline snapshot, so it is honestly pre-dirty; its
#     baseline hash is deliberately wrong, so the round "changed" it -> state=changed ->
#     do_not_touch_clean FAILS. Nothing here depends on which files happen to be dirty.
iso_task = ("# TASK: isolation probe\n\n## Files in scope\n"
            f"- `{PRE_DIRTY}`\n\n## Do NOT touch\n- `{PRE_DIRTY}`\n")
b6 = dict(base, porcelain=list(base["porcelain"]),
          watch={**base["watch"], PRE_DIRTY: "deadbeef"})
a6 = M.acceptance(REPO, b6, iso_task, "build", gate, reads)
scope_c = [c for c in a6["checks"] if c["name"] == "scope_respected"][0]
dnt_c = [c for c in a6["checks"] if c["name"] == "do_not_touch_clean"][0]
bad.append(("probe left in tree",
            (not a6["ok"]) and scope_c["ok"] and not dnt_c["ok"],
            f"scope ok={scope_c['ok']} dnt ok={dnt_c['ok']} :: {dnt_c['detail']}"))

# (h) the inverse, and the bug this exists to avoid: a do-not-touch path that was ALREADY
#     dirty at baseline and is untouched by the round must NOT fail it. The path is the
#     fixture created before the baseline, so it is OBSERVABLY pre-dirty at a clean tree --
#     blaming the coder for dirt that predates the round is the false FAIL this guards.
homo = M.file_hash(str(Path(REPO) / PRE_DIRTY))
b9 = dict(base, porcelain=list(base["porcelain"]),
          watch={**base["watch"], PRE_DIRTY: homo})
a9 = M.acceptance(REPO, b9, iso_task, "build", gate, reads)
dnt9 = [c for c in a9["checks"] if c["name"] == "do_not_touch_clean"][0]
states = [c["state"] for c in a9["do_not_touch_hard"]]
bad.append(("pre-existing dirt tolerated",
            dnt9["ok"] and "predirty" in states and PRE_DIRTY not in a9["touched"],
            f"dnt ok={dnt9['ok']} states={states} touched={a9['touched']}"))

# (f) a plan with no parseable scope must be LOUD, not silently permissive
a7 = M.acceptance(REPO, base, "# TASK: x\n## Do exactly\n1. do the thing\n", "build", gate, reads)
sc = [c for c in a7["checks"] if c["name"] == "scope_declared"][0]
bad.append(("undeclared scope flagged", sc["ok"] is False, sc["detail"]))

# (g) the AUDIT itself must catch a CONTEXT.md read. Fabricate a coder session.
import json as _json
fake = Path("/tmp/fake_coder_role/state/sessions/probe_sess")
fake.mkdir(parents=True, exist_ok=True)
(fake / "probe_sess.messages.json").write_text(_json.dumps({"messages": [
    {"role": "assistant", "content": [
        {"type": "tool_use", "name": "read_files",
         "input": {"files": [{"path": "/repo/.summaries/0.4/CONTEXT.md"}]}}]},
    {"role": "assistant", "content": [
        {"type": "tool_use", "name": "run_commands",
         "input": {"commands": ["grep -n B9 /repo/.summaries/0.4/NEXT_STEPS.md"]}}]},
    {"role": "assistant", "content": [
        {"type": "tool_use", "name": "read_files",
         "input": {"files": [{"path": "/repo/.summaries/0.4/TASK.md"},
                             {"path": "/repo/.summaries/0.4/IDEAS.md"}]}}]},
]}), encoding="utf-8")
r8 = M.audit_reads("/tmp/fake_coder_role", 0.0)
bad.append(("audit catches CONTEXT.md", r8["forbidden_hard"] == 1,
            f"hard={r8['forbidden_hard']} soft={r8['forbidden_soft']} "
            f"calls={r8['tool_calls']} files={r8['files_opened']}"))
bad.append(("audit catches shell grep", any(f["file"] == "NEXT_STEPS.md" for f in r8["forbidden"]),
            str([f["file"] for f in r8["forbidden"]])))

# (gg) WHOLE-FILE READS -- the SHAPE of the read, not just its total. B6b read 242,328
#     tokens and 238,334 of them (98%) came from 29 files read WHOLE, three of them files the
#     manifest named with a size and the words "by range ONLY" (GameRenderer.cpp 110,374 of
#     110,396 chars; Game.cpp 107,441 of 107,486; Game.hpp 66,790 of 66,810). `read_budget`
#     named three paths and said nothing about the pattern CODER_RULES rule 3 already bans,
#     so the number was unactionable.
#     HALF ONE: the audit must SEE a whole read and the check must fire on the ones outside
#     scope. HALF TWO: a ranged read must not count, an in-scope whole read must not count
#     (the manifests say "include/Constants.hpp whole (small)"), and a round that reads
#     nothing whole must never be failed by this check.
_whole_src = "src/GameRenderer.cpp"                 # 110,396 bytes: unaffordable whole
# The audit bills CHARACTERS, not bytes: it reads with errors="replace" and takes len(text).
# GameRenderer.cpp carries 33 non-ASCII bytes, so 110,396 bytes = 110,374 chars -- which is
# exactly the number B6b's record shows for it. Asserting against st_size here would be a
# control that fails for a reason that has nothing to do with what it controls.
_whole_chars = len((Path(REPO) / _whole_src).read_text(encoding="utf-8", errors="replace"))
_fake2 = Path("/tmp/fake_coder_role/state/sessions/probe_whole")
_fake2.mkdir(parents=True, exist_ok=True)
_fake_tx = _fake2 / "probe_whole.messages.json"
_fake_tx.write_text(_json.dumps({"messages": [{"role": "assistant", "content": [
    {"type": "tool_use", "name": "read_files",
     "input": {"files": [{"path": f"{REPO}/{_whole_src}"}]}}]}]}), encoding="utf-8")
_r_whole = M.audit_reads("/tmp/fake_coder_role", 0.0)
bad.append(("audit names a whole-file read",
            _whole_src in [w["path"] for w in _r_whole["whole_file_reads"]],
            str([w["path"] for w in _r_whole["whole_file_reads"]][:3])))
bad.append(("a whole read's chars are the whole file",
            any(w["chars"] == _whole_chars for w in _r_whole["whole_file_reads"]),
            str([w["chars"] for w in _r_whole["whole_file_reads"]][:3])))
# HALF TWO: the SAME file at a range must not appear. Without this half the detector is
# "everything is a whole read", which goes green over a disciplined round and red over a
# healthy one -- the false-FAIL direction this module has been burned by twice.
_fake_tx.write_text(_json.dumps({"messages": [{"role": "assistant", "content": [
    {"type": "tool_use", "name": "read_files",
     "input": {"files": [{"path": f"{REPO}/{_whole_src}", "start_line": 10,
                          "end_line": 40}]}}]}]}), encoding="utf-8")
_r_range = M.audit_reads("/tmp/fake_coder_role", 0.0)
bad.append(("a ranged read is NOT a whole read",
            _whole_src not in [w["path"] for w in _r_range["whole_file_reads"]],
            str([w["path"] for w in _r_range["whole_file_reads"]][:3])))
# The acceptance layer: out-of-scope whole reads past target FAIL, and HARD past the same
# fraction of the window read_budget uses (GameRenderer + Game + IDEAS = 93k tok > 75,744).
_w_over = [{"path": "src/GameRenderer.cpp", "chars": _whole_chars},
           {"path": "src/Game.cpp",
            "chars": len((Path(REPO) / "src/Game.cpp").read_text(encoding="utf-8",
                                                                  errors="replace"))},
           {"path": ".summaries/0.4/IDEAS.md",
            "chars": len((Path(REPO) / ".summaries/0.4/IDEAS.md").read_text(
                encoding="utf-8", errors="replace"))}]
_cw = lambda a: next((c for c in a["checks"] if c["name"] == "whole_file_reads"), None)
_a_w = M.acceptance(REPO, base, tmd, "build", gate, dict(reads, whole_file_reads=_w_over))
_c_w = _cw(_a_w)
# A control must go RED, not CRASH. The first version indexed _cw(_a_w)[0] unconditionally, so
# relaxation A (the check deleted from the acceptance layer) raised IndexError and the selftest
# died with exit 1 and ZERO MISSED lines -- a crash reports nothing, and a control that cannot
# report is a control nobody can read. Every access below goes through the None guard.
bad.append(("the whole_file_reads check is EMITTED", _c_w is not None,
            "the check is not in the acceptance layer -- a control over a check that never "
            "runs is a control over nothing"))
bad.append(("whole reads outside scope FAIL the check",
            _c_w is not None and not _c_w["ok"],
            _c_w["detail"][:90] if _c_w else "check not emitted"))
bad.append(("a whole-read overspend past the line is HARD",
            _c_w is not None and _c_w["hard"],
            _c_w["detail"][:90] if _c_w else "check not emitted"))
# HALF TWO: whole reads INSIDE the declared scope are ALLOWED. The manifests authorize them
# in so many words ("include/Constants.hpp whole (small)"), and a test file the round is
# writing is not a defect. The fixture declares the three big files IN scope and feeds those
# same three whole reads: with the scope filter working, out_whole is empty and the check
# passes; with the filter deleted (relaxation B) all three count -- 371,165 chars = 92,791 tok,
# past the HARD line -- and it fails.
# The FIRST version of this control fed a 10k-char in-scope file, so deleting the filter
# changed nothing and relaxation B ESCAPED (measured: selftest exit 0, 0 MISSED). A half-two
# control must be built so the relaxation it guards CANNOT pass it: size the fixture so the
# relaxation crosses the line the control is watching.
_w_task = ("# TASK: whole-read scope probe\n\n## Files in scope\n"
           "- `src/GameRenderer.cpp`\n- `src/Game.cpp`\n- `.summaries/0.4/IDEAS.md`\n\n"
           "## Do exactly\n1. probe only; the acceptance layer is read, the tree is not.\n")
_c_in = _cw(M.acceptance(REPO, base, _w_task, "build", gate,
                         dict(reads, whole_file_reads=_w_over)))
bad.append(("whole reads INSIDE declared scope are ALLOWED",
            _c_in is not None and _c_in["ok"],
            _c_in["detail"][:120] if _c_in else "check not emitted"))
_c_none = _cw(M.acceptance(REPO, base, tmd, "build", gate, dict(reads, whole_file_reads=[])))
bad.append(("no whole reads at all is clean", _c_none is not None and _c_none["ok"],
            _c_none["detail"][:90] if _c_none else "check not emitted"))
shutil.rmtree(_fake2, ignore_errors=True)

# (i) the check this repo was missing: a coder that DIED at the context wall (finish=error)
#     must never be reported as PASS. The gate is blind to it on a docs round, because a
#     markdown edit leaves the suite untouched -- so green + unfinished is the failure mode.
dead_legs = {"legs": [{"coder": 1, "finish": "error", "input": 1728017, "output": 51359}],
             "secs": 1566.1, "input": 1728017, "output": 51359}
a10 = M.acceptance(REPO, base, tmd, "build", gate, reads, coder=dead_legs)
c10 = [c for c in a10["checks"] if c["name"] == "coder_finished_clean"][0]
bad.append(("coder finish=error caught", (not a10["ok"]) and not c10["ok"], c10["detail"]))

a11 = M.acceptance(REPO, base, tmd, "build", gate, reads,
                   coder={"legs": [{"coder": 1, "finish": "completed"}]})
c11 = [c for c in a11["checks"] if c["name"] == "coder_finished_clean"][0]
bad.append(("healthy coder tolerated", c11["ok"], c11["detail"]))

# (j) the reverse of control (a), and the hole the first docs round fell through. (a) proves
#     an edit OUTSIDE scope is caught; nothing proved that a declared file which is NEVER
#     EDITED is caught. `scope_respected` is structurally blind to it: the touched list holds
#     only the file that WAS written, and nothing in that list is out of bounds. The real
#     round declared handoff_prompt.md + ideas_handoff_prompt.md, wrote one, and scored
#     "1 touched, 0 outside 'Files in scope'" -> PASS, with 11 stale hits left in the other.
#
#     Built SYNTHETICALLY, not from live tree state. The first version named
#     ideas_handoff_prompt.md as the skipped file, and the gauge round that closed that very
#     gap made the control pass for the wrong reason -- a control that reads the live tree
#     rots the moment a round writes the file it probes. Here one declared file's baseline
#     hash is pinned to its CURRENT bytes (provably untouched) and the other's to a wrong
#     value (provably delivered), so the control measures the checker, not the tree.
# Pinned on files that EXIST as real repo paths. They were `hetero_lib.py` / `hetero_trace.py`
# until the 2026-11-26 move: those two modules are cited 0 times in the manifests, so they got
# NO root stub and moved clean -- the fixture then pinned a path that does not exist,
# `delivered_check` returned state="missing", and a control that proves under-delivery is
# CAUGHT went red for a reason that had nothing to do with the check. They were then pinned on
# two repo-root STUB names, which the 2026-11-26 root cleanup deleted. Pin the real paths under
# hetero/lib: they are the modules themselves, they are repo-relative, and they are not going
# anywhere. A pin that resolves to a stub, a moved file, or nothing is a pin that proves
# nothing -- see the "missing" trap in control (m).
PIN_SKIP, PIN_WRITE = "hetero/lib/hetero_metrics.py", "hetero/lib/hetero_phase.py"
two_task = ("# TASK: two declared files\n\n## Files in scope\n"
            f"- `{PIN_SKIP}`\n- `{PIN_WRITE}`\n\n"
            "## Do NOT touch\n- `CMakeLists.txt`\n")
b16 = dict(base, porcelain=list(base["porcelain"]),
           watch={**base["watch"],
                  PIN_SKIP: M.file_hash(str(Path(REPO) / PIN_SKIP)),
                  PIN_WRITE: "deadbeef"})
a12 = M.acceptance(REPO, b16, two_task, "build", gate, reads)
c12 = [c for c in a12["checks"] if c["name"] == "scope_complete"][0]
r12 = [c for c in a12["checks"] if c["name"] == "scope_respected"][0]
bad.append(("under-delivery caught",
            (not a12["ok"]) and not c12["ok"] and r12["ok"] and PIN_SKIP in c12["detail"],
            f"respected ok={r12['ok']} complete ok={c12['ok']} :: {c12['detail']}"))

# (k) the positive direction: every declared file delivered must be tolerated, with the same
#     synthetic pinning so it cannot rot.
one_task = ("# TASK: one declared file\n\n## Files in scope\n"
            f"- `{PIN_WRITE}`\n\n"
            "## Do NOT touch\n- `CMakeLists.txt`\n")
b17 = dict(base, porcelain=list(base["porcelain"]),
           watch={**base["watch"], PIN_WRITE: "deadbeef"})
a13 = M.acceptance(REPO, b17, one_task, "build", gate, reads)
c13 = [c for c in a13["checks"] if c["name"] == "scope_complete"][0]
bad.append(("delivered file tolerated", c13["ok"], c13["detail"]))

# (l) the false-FAIL direction, and the reason delivered_check HASHES against the baseline
#     instead of diffing porcelain: an in-scope target that was ALREADY dirty when the round
#     started and is edited again never enters `after.porcelain - base.porcelain`. A
#     completeness check built on the porcelain diff would call that real work a skip.
pre_task = ("# TASK: edit a pre-dirty file\n\n## Files in scope\n"
            f"- `{PIN_WRITE}`\n\n"
            "## Do NOT touch\n- `CMakeLists.txt`\n")
b14 = dict(base, porcelain=list(base["porcelain"]), watch={**base["watch"], PIN_WRITE: "deadbeef"})
a14 = M.acceptance(REPO, b14, pre_task, "build", gate, reads)
c14 = [c for c in a14["checks"] if c["name"] == "scope_complete"][0]
bad.append(("pre-dirty re-edit counts as delivered",
            c14["ok"] and a14["touched"] == [],
            f"complete ok={c14['ok']} touched={a14['touched']} :: {c14['detail']}"))

# (m) ...and its inverse, which is the whole point: a pre-dirty in-scope file left
#     byte-identical IS a skip, even though the tree looks dirty and the touched list is empty.
# Pin the SAME file pre_task declares, and pin it to its CURRENT root hash, so the state is
# "untouched". Pinning a path that does not exist yields state="missing", which also makes
# scope_complete fail -- the control passes, for a reason that has nothing to do with the trap.
# That is why the assertion names the file: a pass must be the pass it claims to be.
now_hl = M.file_hash(str(Path(REPO) / PIN_WRITE))
b15 = dict(base, porcelain=list(base["porcelain"]),
           watch={**base["watch"], PIN_WRITE: now_hl})
a15 = M.acceptance(REPO, b15, pre_task, "build", gate, reads)
c15 = [c for c in a15["checks"] if c["name"] == "scope_complete"][0]
bad.append(("pre-dirty skip caught",
            (not a15["ok"]) and not c15["ok"] and PIN_WRITE in c15["detail"]
            and now_hl is not None,
            f"complete ok={c15['ok']} baseline_hash={str(now_hl)[:8]} :: {c15['detail']} -- "
            "a baseline hash of None means the pinned path is absent, so the state is "
            "'missing' and this control proves nothing"))

# (n) an open-ended scope entry is a promise about a SET, not about one file: `tests/**` is
#     satisfied by any matching edit and must never be demanded by name.
glob_task = ("# TASK: add a test\n\n## Files in scope\n- `tests/**`\n\n"
             "## Do NOT touch\n- `CMakeLists.txt`\n")
a16 = M.acceptance(REPO, base, glob_task, "build", gate, reads)
c16 = [c for c in a16["checks"] if c["name"] == "scope_complete"][0]
bad.append(("glob scope not demanded by name", c16["ok"], c16["detail"]))

# (o) a guard that points at nothing must be LOUD, not a silent clean vote. The TASK.md the
#     gauge round shipped lists bare `ideas_handoff_prompt.md` in `## Do NOT touch` while the
#     real file is `.summaries/0.4/ideas_handoff_prompt.md` -- the guard names the very file
#     the round must WRITE, at a path that exists nowhere. `git status --porcelain -- <nowhere>`
#     prints nothing, so it was certified CLEAN inside `29/29 clean`.
ghost_task = ("# TASK: ghost guard\n\n## Files in scope\n"
              "- `.summaries/0.4/handoff_prompt.md`\n\n"
              "## Do NOT touch\n- `ideas_handoff_prompt.md`\n- `CMakeLists.txt`\n")
a17 = M.acceptance(REPO, base, ghost_task, "build", gate, reads)
obs17 = [c for c in a17["checks"] if c["name"] == "do_not_touch_observable"][0]
dnt17 = [c for c in a17["checks"] if c["name"] == "do_not_touch_clean"][0]
st17 = [c["state"] for c in a17["do_not_touch_hard"]]
bad.append(("vacuous guard named",
            not obs17["ok"] and dnt17["ok"] and "unobservable" in st17,
            f"obs ok={obs17['ok']} dnt ok={dnt17['ok']} states={st17}"))

# (p) the handoff dir is DERIVED, not spelled: a round scoped to a code file that also
#     writes the CURRENT handoff's RESULT.md -- the file the protocol REQUIRES it to write,
#     and which is NOT in the plan's declared scope -- must be tolerated by
#     `scope_respected`, because ALWAYS_ALLOWED is built from the resolved dir. With the
#     literal `.summaries/0.4/...` tuple this is MISSED: `.summaries/0.5/RESULT.md` is not
#     exempt, so the required write scores as an out-of-scope edit and fails the round.
#     The path is CREATED on disk, so it is genuinely dirty and genuinely OBSERVABLE --
#     naming it in `touched` is the proof; a control that passes because the path resolves
#     to nothing is a failure, not a pass.
HANDOFF_RESULT = _fixture_touch(f"{M.HANDOFF_DIR}/RESULT.md")
p_task = ("# TASK: edit the selftest and report\n\n## Files in scope\n"
          "- `hetero_selftest.py`\n\n## Do NOT touch\n- `CMakeLists.txt`\n")
b18 = _base_clean_at(HANDOFF_RESULT)
b18["watch"]["hetero_selftest.py"] = "deadbeef"   # pinned: the in-scope file was delivered
a18 = M.acceptance(REPO, b18, p_task, "build", gate, reads)
c18 = [c for c in a18["checks"] if c["name"] == "scope_respected"][0]
bad.append(("0.5 handoff scope exempt",
            c18["ok"] and HANDOFF_RESULT in a18["touched"] and not a18["scope_violations"],
            f"respected ok={c18['ok']} touched={a18['touched']} violations={a18['scope_violations']}"))
_fixture_clear()

# (q) the inverse, and the bug this project has hit three times: an out-of-scope edit under
#     the handoff dir must be NAMED by `scope_respected`, and the path must be OBSERVABLE --
#     a control that passes because its path resolves to nothing is a failure, not a pass.
#     The path is created on disk and named in `## Do NOT touch`, so `do_not_touch_observable`
#     must certify it as resolvable (state=changed, never unobservable).
OUT5 = _fixture_touch(f"{M.HANDOFF_DIR}/notes.md")
q_task = ("# TASK: edit the selftest\n\n## Files in scope\n- `hetero_selftest.py`\n\n"
          "## Do NOT touch\n- `CMakeLists.txt`\n"
          f"- `{OUT5}`\n")
b19 = _base_clean_at(OUT5)
b19["watch"][OUT5] = "deadbeef"   # pinned: the fixture moved the path's content
a19 = M.acceptance(REPO, b19, q_task, "build", gate, reads)
c19 = [c for c in a19["checks"] if c["name"] == "scope_respected"][0]
obs19 = [c for c in a19["checks"] if c["name"] == "do_not_touch_observable"][0]
st19 = {c["path"]: c["state"] for c in a19["do_not_touch_hard"]}
bad.append(("0.5 out-of-scope edit caught",
            not c19["ok"] and OUT5 in c19["detail"] and obs19["ok"]
            and st19.get(OUT5) == "changed",
            f"respected ok={c19['ok']} obs ok={obs19['ok']} states={st19}"))
_fixture_clear()

# (r) the transition case, measured on the round that actually died of it. A1a's job is to
#     MOVE the handoff dir, so during that round the resolved dir is `.summaries/0.5` while
#     the round's own TASK/RESULT/LEDGER land in the OLD `.summaries/0.4`. `ALWAYS_ALLOWED`
#     is derived from the resolved dir and structurally cannot name 0.4, so the writes the
#     protocol REQUIRES scored as out-of-scope and the round was failed after delivering
#     5/5 declared files with the gate green and every postcheck passing. The handoff medium
#     is exempt under ANY `.summaries/<dir>/` -- and only the five artifact names, which is
#     what control (q) above proves. The path is created on disk, so it is genuinely dirty
#     and genuinely OBSERVABLE: naming it in `touched` is the proof.
OLD_HANDOFF = _fixture_touch(".summaries/0.4/RESULT.md")
r_task = ("# TASK: repoint the handoff dir and report\n\n## Files in scope\n"
          "- `hetero_selftest.py`\n\n## Do NOT touch\n- `CMakeLists.txt`\n")
b20 = _base_clean_at(OLD_HANDOFF)
b20["watch"]["hetero_selftest.py"] = "deadbeef"   # pinned: the in-scope file was delivered
a20 = M.acceptance(REPO, b20, r_task, "build", gate, reads)
c20 = [c for c in a20["checks"] if c["name"] == "scope_respected"][0]
bad.append(("moved-handoff exempt",
            c20["ok"] and OLD_HANDOFF in a20["touched"] and not a20["scope_violations"],
            f"respected ok={c20['ok']} touched={a20['touched']} "
            f"violations={a20['scope_violations']}"))
_fixture_clear()

# (s) a round that commits mid-flight must be NAMED, not silently rescored. A1a's coder ran
#     `git add` + `git commit` + two `--amend`s. `touched` is `after.porcelain -
#     base.porcelain` and porcelain is relative to HEAD, so the commit erased the round's
#     five real edits from the list every scope check reads -- the acceptance layer scored
#     the two files written AFTER the commit and called the work's own scope a violation.
#     The commit is measurable as HEAD moving between baseline and acceptance.
b21 = dict(base, head="deadbeef")   # pinned: HEAD moved under the round
a21 = M.acceptance(REPO, b21, r_task, "build", gate, reads)
c21 = [c for c in a21["checks"] if c["name"] == "head_unchanged"][0]
bad.append(("mid-round commit caught",
            not c21["ok"] and not a21["ok"] and "->" in c21["detail"],
            f"head ok={c21['ok']} round ok={a21['ok']} :: {c21['detail'][:110]}"))
# ...and its inverse, so the control is not a tautology: an unchanged HEAD must pass.
a22 = M.acceptance(REPO, base, r_task, "build", gate, reads)
c22 = [c for c in a22["checks"] if c["name"] == "head_unchanged"][0]
bad.append(("unchanged HEAD passes", c22["ok"], c22["detail"][:110]))

# (t) the handoff paths must be buildable BY THE CODE THAT BUILDS THEM, and no `/`-on-a-str
#     division on the dir may survive anywhere in the harness. A1a converted HANDOFF_DIR
#     from Path to str -- deliberately, because every path hetero_metrics compares is
#     repo-relative -- and left four `HANDOFF_DIR / X` expressions in hetero_orch.planner()
#     and coder(). A1b died 26 seconds in on the FIRST LINE of planner(). Nothing caught
#     it: the 461-test C++ suite never imports hetero_orch, this file imports
#     hetero_metrics, A1a's postcheck greps --help for a flag string, and A1a's DONE_WHEN
#     probe called ledger() -- which builds `Path(cwd) / HANDOFF_DIR` and so survived.
#     Probing 1 of N call sites proves 1/N of a change, so this control builds every name
#     and then scans every harness file statically for the pattern.
import hetero_healthcheck as HC
import hetero_overnight as Q
import hetero_orch as O
import hetero_phase as P

names = (O.TASK_FILE, O.RESULT_FILE, O.LEDGER_FILE, O.EVIDENCE_FILE)
paths = {n: H.handoff_path(n) for n in names}
bad.append(("handoff paths buildable",
            all(isinstance(p, str) and p.startswith(M.HANDOFF_DIR + "/")
                and Path(p).name == n for n, p in paths.items())
            and O.HANDOFF_DIR == M.HANDOFF_DIR == H.handoff_dir(),
            f"metrics={M.HANDOFF_DIR!r} orch={O.HANDOFF_DIR!r} lib={H.handoff_dir()!r} "
            f"paths={sorted(paths.values())}"))
sites = HC._handoff_div_sites(sorted(_SRCDIR.glob("hetero_*.py")))
bad.append(("no /-on-a-str left", not sites, f"{len(sites)} site(s): {sites}"))
# The inverse of the scan, so it is not a scanner that finds nothing: the pattern A1a
# shipped must be DETECTED when it is present. Proven end to end in /tmp/negtest_handoff.py,
# which copies the harness, re-introduces the bug and asserts the healthcheck goes BLOCKED.
decoy = Path("/tmp/hetero_decoy_scan/hetero_decoy.py")
decoy.parent.mkdir(parents=True, exist_ok=True)
decoy.write_text("HANDOFF_DIR = '.summaries/0.5'\n"
                 "def f(TASK_FILE):\n    return str(HANDOFF_DIR / TASK_FILE)\n"
                 "def g(cwd, LEDGER_FILE):\n    return Path(cwd) / HANDOFF_DIR / LEDGER_FILE\n",
                 encoding="utf-8")
decoy_sites = HC._handoff_div_sites([decoy])
bad.append(("scan detects the bug",
            len(decoy_sites) == 1 and ":3:" in decoy_sites[0],
            f"expected exactly the unsafe line 3, got {decoy_sites}"))
decoy.unlink()

# (v) AN UNFILLED OPERATOR PLACEHOLDER MUST BLOCK THE LAUNCH. Some decisions are the
#     operator's words, not the model's: B2c's study label is an HONESTY label -- a fork
#     reveals the dealer's hole card -- and the drift caveat decides what the app tells a
#     player about fate. Ship the token unfilled and the planner invents the wording, the
#     coder renders it verbatim, and the app says out loud what the operator never wrote.
#     The probe lives in the healthcheck because hetero_phase runs THAT in every item's
#     preflight, so it gates the launch and each item at once.
#     It asserts RED and that the fixture is NAMED. It deliberately does not assert
#     green-when-clean: PHASE_B2.md legitimately carries a token right now, waiting for
#     the operator, so a clean tree is not the current state of this repo.
_ctl_ph = Path(REPO) / ".summaries" / "0.5" / "PHASE_CTL_PLACEHOLDER.md"
_ctl_ph.write_text('```step0\nITEM: CTL-PH\nTITLE: unfilled token\n'
                   'OPEN_DECISIONS: STUDY_LABEL = "<FILL ME>"\n```\n', encoding="utf-8")
_buf = io.StringIO()
with contextlib.redirect_stdout(_buf):
    _ph_red = HC._probe_manifest_placeholders()
_ctl_ph.unlink()
_named = "PHASE_CTL_PLACEHOLDER.md" in _buf.getvalue()
bad.append(("unfilled operator placeholder BLOCKS",
            _ph_red is False and _named,
            f"red={_ph_red} fixture_named={_named} -- a model inventing an honesty label "
            f"must not be able to start"))

# (v2) THE RECORD OF A FIX MUST NOT RE-BLOCK THE LAUNCH IT RECORDS. The probe globs
#     PHASE_*.md, and that glob matches PHASE_LEDGER.md -- append-only PROSE, not a manifest.
#     Every ledger entry that records an operator filling a token QUOTES that token, so
#     scanning the ledger gates on the record of the fix. It bit exactly that way on
#     2026-11-20: a ledger entry reading "0 FILL ME tokens left" was written to record the
#     fill, and re-blocked a launch that had printed ALL GREEN minutes earlier. Asserts GREEN
#     when the only token in the tree sits in a ledger entry, and RED when the same token
#     sits in a manifest assignment -- both halves, because a filter that only ever relaxes
#     is how this gate would quietly stop existing.
with tempfile.TemporaryDirectory() as _td_ph2:
    _root_ph2 = Path(_td_ph2) / ".summaries" / "0.5"
    _root_ph2.mkdir(parents=True)
    (_root_ph2 / "PHASE_LEDGER.md").write_text(
        '- 2026-11-20 06:00Z **B2c strings FILLED.** Verified **0 FILL ME tokens left** in '
        'any manifest; the token that was filled read STUDY_LABEL = "<FILL ME>".\n',
        encoding="utf-8")
    _here_save = HC.HERE
    HC.HERE = Path(_td_ph2)
    try:
        _led_green = HC._probe_manifest_placeholders()
        (_root_ph2 / "PHASE_CTL_LEDGER.md").write_text(
            '```step0\nITEM: CTL-LDG\nTITLE: ledger filter must not relax manifests\n'
            'OPEN_DECISIONS: DRIFT_CAVEAT = "<FILL ME>"\n```\n', encoding="utf-8")
        _led_red = HC._probe_manifest_placeholders()
    finally:
        HC.HERE = _here_save
bad.append(("ledger prose quoting a token does NOT re-block",
            _led_green is True and _led_red is False,
            f"ledger_only_green={_led_green} manifest_still_red={_led_red} -- the record of a "
            f"fill must not block the launch it records, and the manifest gate must stay shut"))
# (v3) A `DRIVER: verify` MARKER MUST BE BACKED BY A RECORDED LANDING. The marker tells the
#      driver to run ZERO agent legs (hetero_phase.py:2376), so a marker with no landing
#      behind it does not slow a slate down -- it DELETES the slate. Measured 2026-12-07 on
#      0.8: all 21 PHASE_E*.md shipped carrying it (authored in at 50ab4e0 / f6baeac, not by
#      a rescue), `--go ALL` ran 42 rows / 0 legs / 0 commits / 16 s of wall clock for a
#      slate funded at 71.6-142.1 h, and every launch gate printed green because the marker
#      ALSO makes a manifest invisible -- gate 4's rule-0 control found no UNBUILT item and
#      live_blocks() skips verify blocks, so 408 READ_BUDGET sizes went unmeasured.
#      Asserts RED for a marker with only 0.1 s FAIL rows behind it (the 0.8 signature) and
#      GREEN for a marker with a recorded DONE round -- both halves, because a gate that
#      only ever fires is as useless as one that never fires. Everything lives in a temp
#      .summaries: the live slates are never touched, and the probe runs no postcheck.
with tempfile.TemporaryDirectory() as _td_vm:
    _root_vm = Path(_td_vm) / ".summaries" / "0.9"
    _root_vm.mkdir(parents=True)
    _blk_vm = ("```step0\nITEM: {it}\nTITLE: verify-marker control\n"
               "DRIVER: verify\nPOSTCHECK:\n  - bash -c 'true'\n```\n")
    (_root_vm / "PHASE_CTL_UNLANDED.md").write_text(_blk_vm.format(it="CTLVU"),
                                                    encoding="utf-8")
    (_root_vm / "PHASE_CTL_LANDED.md").write_text(_blk_vm.format(it="CTLVL"),
                                                  encoding="utf-8")
    (_root_vm / "PHASE_METRICS.jsonl").write_text(
        _json.dumps({"item": "CTLVL", "verdict": "DONE", "ts": "2026-12-08T00:00:00Z",
                     "secs": 4034.1, "gate": True, "commit": "deadbeefcafe"}) + "\n"
        + _json.dumps({"item": "CTLVU", "verdict": "FAIL", "ts": "2026-12-07T16:48:49Z",
                       "secs": 0.1, "gate": False, "commit": None}) + "\n", encoding="utf-8")
    _here_vm = HC.HERE
    HC.HERE = Path(_td_vm)
    try:
        _vm_hits, _vm_checked, _vm_unrec = HC._verify_marker_hits()
    finally:
        HC.HERE = _here_vm
    _vm_txt = "\n".join(_vm_hits)
bad.append(("verify-marker gate fires on an unlanded row, passes a landed one",
            _vm_checked == 2 and "CTLVU" in _vm_txt and "CTLVL" not in _vm_txt,
            f"checked={_vm_checked} unlanded_flagged={'CTLVU' in _vm_txt} "
            f"landed_flagged={'CTLVL' in _vm_txt} -- 21 markers shaped like CTLVU cost the "
            f"0.8 night its entire slate"))


# (w) hetero_replay.py -- the "replay the item's OWN postchecks" ritual -- must be able to fail.
#     The ritual is the answer to "the ledger says it landed"; if the replay tool can certify an
#     empty selection, an item with no checks, or an unbuilt item, then the ritual certifies
#     claims again and the ledger is back in charge. Four directions, one fixture manifest:
#     CTLA all-green, CTLG mixed, CTLZ zero checks.
with tempfile.TemporaryDirectory() as _td_rp:
    _mf_rp = Path(_td_rp) / "PHASE_CTL_REPLAY.md"
    _mf_rp.write_text(
        "```step0\nITEM: CTLA\nTITLE: all green\nPOSTCHECK:\n  - bash -c 'true'\n"
        "  - bash -c 'true'\n```\n"
        "```step0\nITEM: CTLG\nTITLE: mixed\nPOSTCHECK:\n  - bash -c 'true'\n"
        "  - bash -c 'exit 1'\n```\n"
        "```step0\nITEM: CTLZ\nTITLE: zero checks\n```\n", encoding="utf-8")
    _rp = str(_SRCDIR / "hetero_replay.py")

    def _rp_run(*extra: str) -> tuple[int, str]:
        p = subprocess.run([sys.executable, _rp, "--manifest", str(_mf_rp), "--repo", _td_rp,
                            *extra], text=True, capture_output=True, cwd=REPO)
        return p.returncode, p.stdout + p.stderr

    _rc_a_land, _ = _rp_run("--item", "CTLA", "--expect", "landed")
    _rc_z_land, _ = _rp_run("--item", "CTLZ", "--expect", "landed")
    _rc_a_unland, _ = _rp_run("--item", "CTLA", "--expect", "unlanded")
    _rc_g_unland, _out_g = _rp_run("--item", "CTLG", "--expect", "unlanded")
    _rc_none, _out_n = _rp_run("--item", "NOSUCH", "--expect", "landed")
    _rc_report, _out_r = _rp_run("--item", "CTLG")
bad.append(("hetero_replay certifies only what it measured",
            _rc_a_land == 0 and _rc_z_land == 1 and _rc_a_unland == 1 and _rc_g_unland == 0
            and _rc_none == 1 and _rc_report == 0
            and "SUSPECT" in _out_g and "NO ITEMS SELECTED" in _out_n
            and "certifies NOTHING" in _out_r,
            f"land={_rc_a_land} zero_checks_land={_rc_z_land} green_as_unbuilt={_rc_a_unland} "
            f"mixed_unbuilt={_rc_g_unland} empty_select={_rc_none} report_only={_rc_report} "
            "-- the replay ritual must not certify an empty selection, a checkless item, "
            "or an unbuilt item"))



# (u) the round's own contract must survive the round. TASK.md is pre-dirty at every
#     baseline -- the planner writes it moments before the snapshot -- so porcelain's set
#     difference is structurally blind to it being rewritten: it never enters `touched`.
#     A1b's coder overwrote it 18 minutes in, on instruction from its own DONE_WHEN, and
#     acceptance then parsed the scope from an 85-byte one-line file: `0 pattern(s)
#     parsed`, `scope_complete 0/0`, and `scope_respected` flagging all six of the round's
#     finished edits as out-of-scope. Only a content fingerprint can see this.
tm_fp = M.task_fingerprint(tmd)
b23 = dict(base, task_md_hash="deadbeefdead")   # pinned: TASK.md moved under the round
a23 = M.acceptance(REPO, b23, tmd, "build", gate, reads)
c23 = [c for c in a23["checks"] if c["name"] == "task_md_intact"][0]
bad.append(("TASK.md rewrite caught",
            not c23["ok"] and c23["hard"] and not a23["ok"] and "->" in c23["detail"],
            f"intact ok={c23['ok']} hard={c23['hard']} round ok={a23['ok']} "
            f":: {c23['detail'][:90]}"))
# ...and its inverse: an intact contract must pass, and must be HARD when the baseline
# recorded a fingerprint (a soft pass here is how the A1b round would have been caught).
b24 = dict(base, task_md_hash=tm_fp)
a24 = M.acceptance(REPO, b24, tmd, "build", gate, reads)
c24 = [c for c in a24["checks"] if c["name"] == "task_md_intact"][0]
bad.append(("intact TASK.md passes", c24["ok"] and c24["hard"],
            f"intact ok={c24['ok']} hard={c24['hard']} :: {c24['detail'][:90]}"))
# The A1b signature, reproduced: a destroyed contract AND a scope-less work order. That is
# the pair that made a finished round score as a failure -- the fingerprint must go HARD, the
# vacuous-scope warning must be LOUD, and the round must not pass.
empty_task = "# TASK: docs only -- update the four harness docs\n\n## Do exactly\n" \
             "1. Rewrite the stale handoff claims.\n"
b25 = dict(base, task_md_hash="deadbeefdead")
a25 = M.acceptance(REPO, b25, empty_task, "build", gate, reads)
c25 = [c for c in a25["checks"] if c["name"] == "task_md_intact"][0]
d25 = [c for c in a25["checks"] if c["name"] == "scope_declared"][0]
bad.append(("A1b signature loud",
            not c25["ok"] and c25["hard"] and not d25["ok"] and "VACUOUS" in d25["detail"]
            and not a25["ok"],
            f"intact ok={c25['ok']} hard={c25['hard']} declared ok={d25['ok']} "
            f"round ok={a25['ok']} :: {d25['detail'][:80]}"))

# (v) the contract fingerprint must be INVARIANT to the newline the writer appends. A8b
#     scored task_md_intact HARD-fail on a round whose coder only READ TASK.md: planner()
#     writes `body + "\n"` and returns `body`, main() baselined the returned string, and
#     acceptance fingerprinted the file. 12,380 chars vs 12,381 -- a check that fires on
#     every planner-written round. The fix normalizes trailing whitespace on both sides.
fp_a = M.task_fingerprint(tmd)
fp_b = M.task_fingerprint(tmd + "\n")
fp_c = M.task_fingerprint(tmd.rstrip() + "\n\n\n")
fp_moved = M.task_fingerprint(tmd + "\n- the coder appended a line\n")
bad.append(("fingerprint ignores the writer's newline",
            fp_a == fp_b == fp_c and fp_moved != fp_a,
            f"a={fp_a} b={fp_b} c={fp_c} moved={fp_moved}"))

# (w) read accounting: charge the LINES a call admits, not the file's size, and not the sum
#     of events. A8b was billed 301,823 chars for `git diff --quiet -- CONTEXT.md` (prints
#     nothing) and 746,107 for fifteen greps that each printed two lines. Both are lies about
#     the window; the union of admitted lines is the only honest measure of it.
with tempfile.TemporaryDirectory() as td:
    fx = Path(td) / "fixture.md"
    fx.write_text("".join(f"line {i} of the fixture file, padded out to a realistic length\n"
                          for i in range(1, 101)), encoding="utf-8")
    full = len(fx.read_text(encoding="utf-8"))
    span_all = M._span_chars(fx.read_text(encoding="utf-8"), None)
    span_none = M._span_chars(fx.read_text(encoding="utf-8"), set())
    span_meta = M._span_for(fx, None, f"git diff --quiet -- {fx} && echo 'byte-identical'")
    span_wc = M._span_for(fx, None, f"wc -l {fx}")
    span_sed = M._span_for(fx, None, f"sed -n '10,20p' {fx}")
    span_grep = M._span_for(fx, None, f"grep -n 'line 7 of' {fx}")
    span_cnt = M._span_for(fx, None, f"grep -c 'line' {fx}")
    span_rf = M._span_for(fx, {"start_line": 1, "end_line": 5}, None)
    span_cat = M._span_for(fx, None, f"cat {fx}")
    n = lambda s: M._span_chars(fx.read_text(encoding="utf-8"), s)
    bad.append(("read: metadata commands cost nothing",
                n(span_meta) == 0 and n(span_wc) == 0 and n(span_cnt) == 0,
                f"diff={n(span_meta)} wc={n(span_wc)} grep-c={n(span_cnt)}"))
    bad.append(("read: ranged reads cost the range",
                n(span_sed) < full * 0.2 and n(span_rf) < full * 0.1 and n(span_grep) < full * 0.05,
                f"sed10-20={n(span_sed)} rf1-5={n(span_rf)} grep={n(span_grep)} full={full}"))
    bad.append(("read: a whole-file read costs the file",
                span_all == full and n(span_cat) == full and span_none == 0,
                f"all={span_all} cat={n(span_cat)} full={full} none={span_none}"))
    # The union property: reading the same range twice must not double the window's content.
    acc: dict = {}
    for cmd in (f"sed -n '10,20p' {fx}",) * 5:
        s = M._span_for(fx, None, cmd)
        a = acc.setdefault("fx", {"full": False, "lines": set()})
        a["lines"] |= (s or set())
    bad.append(("read: repeats do not grow the window",
                M._span_chars(fx.read_text(encoding="utf-8"), acc["fx"]["lines"]) == n(span_sed),
                f"5x the same range charged {M._span_chars(fx.read_text(), acc['fx']['lines'])} "
                f"vs {n(span_sed)} once"))

# (x) the ideas mirror must be byte-idempotent. Its provenance header carried
#     `strftime('%Y-%m-%d')`, so the A8b round -- obeying the header's own "re-run the split"
#     instruction -- dirtied all 19 mirror files with a one-character date change, and
#     scope_respected scored 19 out-of-scope edits. A derived artifact must be reproducible.
import hetero_ideas_split as IS
p1 = IS.provenance("The rules every idea inherits", Path(".summaries/0.4/IDEAS.md"), "8213eaf", 5877)
p2 = IS.provenance("The rules every idea inherits", Path(".summaries/0.4/IDEAS.md"), "8213eaf", 5877)
bad.append(("ideas mirror is byte-idempotent",
            p1 == p2 and not re.search(r"\b\d{4}-\d{2}-\d{2}\b", p1)
            and not re.search(r"\b[0-9a-f]{7,40}\b", p1),
            f"stable={p1 == p2} :: {[l for l in p1.splitlines() if 'Generated' in l][:1]}"))

# (y) the latent-NameError class: a module referencing a name it never defines. The decoy
#     carries BOTH the safe forms (param attribute, module subscript, imported module,
#     with/for/except/comprehension bindings) and the unsafe one, so the scan is proven to
#     flag the bug WITHOUT crying on the forms that are fine -- the same inverse test the
#     `/`-on-a-str scan gets.
decoy_lint = _SRCDIR / "hetero_decoy_lint.py"
decoy_lint.write_text(
    "import os\n"
    "CONST = {}\n"
    "def safe(obj, k):\n"
    "    obj.attr = 1\n"
    "    CONST[k] = 2\n"
    "    os.environ['K'] = str(1)\n"
    "    with open('f') as fh:\n"
    "        pass\n"
    "    for i in [1]:\n"
    "        pass\n"
    "    try:\n"
    "        pass\n"
    "    except ValueError as e:\n"
    "        pass\n"
    "    y = [x.n for x in [obj]]\n"
    "    return y, fh, i, e\n"
    "def broken():\n"
    "    missing.attr = 1\n"
    "    return missing\n",
    encoding="utf-8")
lint_sites = HC._undefined_attr_roots([decoy_lint])
bad.append(("lint finds the latent NameError",
            len(lint_sites) == 1 and ":18:" in lint_sites[0]
            and "missing." in lint_sites[0],
            f"{len(lint_sites)} site(s): {lint_sites}"))
decoy_lint.unlink()
# ...and the scan must be CLEAN on the real harness, which is what the healthcheck gate asserts.
real_sites = HC._undefined_attr_roots(
    sorted(_SRCDIR.glob("hetero_*.py")))
bad.append(("harness has no undefined references", not real_sites, f"{real_sites}"))

# (z) the overnight queue's rescue rule: the policy that decides, with no human awake, what
#     gets committed. It must rescue a FAIL whose postchecks are ALL green (the A1a/A1b/A8b
#     shape: complete work, harness-caused FAIL) and refuse every shape that means the work
#     did NOT land. Validated against all 8 real records in PHASE_METRICS.jsonl: the three
#     genuinely-incomplete rounds (A1's context-wall death, A1b's 26 s crash, and A1's own
#     red postchecks) STOP; the three genuinely-complete rounds RESCUE.
def _pc(ok):
    return {"cmd": "x", "exit": "0" if ok else "1", "ok": str(ok), "tail": ""}

_good = {"verdict": "FAIL", "postchecks": [_pc(True), _pc(True)], "gate": True,
         "record_seen": True, "tests": "461->461", "touched": ["a.cpp"]}
bad.append(("rescue: green postchecks + green gate", Q.rescue_rule(_good)[0],
            Q.rescue_rule(_good)[1]))
for label, mut in (
        ("red postcheck", {"postchecks": [_pc(True), _pc(False)]}),
        ("gate not True", {"gate": None}),
        ("NO-OP, 0 touched", {"touched": []}),
        ("no postchecks at all", {"postchecks": []}),
        ("no measurement record", {"record_seen": False}),
        ("test count FELL", {"tests": "461->455"})):
    case = dict(_good)
    case.update(mut)
    ok, why = Q.rescue_rule(case)
    bad.append((f"rescue refuses: {label}", not ok and bool(why), why))
# the rule must be non-vacuous: it says WHY it refuses, never a bare False
ok, why = Q.rescue_rule({"verdict": "FAIL"})
bad.append(("rescue explains itself", not ok and len(why) == 1, why))

# (aa) the cascade policy: the queue's answer to "a job halted, do the others get a chance".
_good_pc = {"verdict": "FAIL", "postchecks": [_pc(True)], "gate": True,
            "record_seen": True, "tests": "461->462", "touched": ["a.cpp"]}
_red_pc = {"verdict": "FAIL", "postchecks": [_pc(False)], "gate": True,
           "record_seen": True, "tests": "461->462", "touched": ["a.cpp"]}
bad.append(("cascade: green round ships", Q.decide_action({"verdict": "DONE"}, True)[0] == "ship", ""))
bad.append(("cascade: rescued round commits", Q.decide_action(_good_pc, False)[0] == "commit", ""))
bad.append(("cascade: halt STOPS without --cascade",
            Q.decide_action(_red_pc, False)[0] == "stop", Q.decide_action(_red_pc, False)))
bad.append(("cascade: halt PRESERVES with --cascade",
            Q.decide_action(_red_pc, True)[0] == "preserve", Q.decide_action(_red_pc, True)))
bad.append(("cascade: stop explains the halt",
            bool(Q.decide_action(_red_pc, False)[1]), ""))
# the keep-set: harness + handoff + report are protected; round work is fair game
_pl = [" M hetero_selftest.py", "?? hetero_overnight.py", "?? .summaries/0.5/TASK.md",
       "?? .summaries/0.5/NIGHT_REPORT.md", " M src/Replay.cpp",
       "?? tools/visual_check/check_replay_sizes.py", " M .summaries/0.5/LEDGER.md"]
_keep = Q._keep_paths(_pl)
bad.append(("cascade keeps the harness", "hetero_selftest.py" in _keep and "hetero_overnight.py" in _keep, _keep))
bad.append(("cascade keeps the handoff", ".summaries/0.5/TASK.md" in _keep
            and ".summaries/0.5/LEDGER.md" in _keep, _keep))
bad.append(("cascade keeps the report", ".summaries/0.5/NIGHT_REPORT.md" in _keep, _keep))
bad.append(("cascade does NOT protect round work",
            "src/Replay.cpp" not in _keep and "tools/visual_check/check_replay_sizes.py" not in _keep,
            _keep))

# (cc) the two overnight bugs that killed the first Part B night (2026-11-20):
#     (1) write_master called started.isoformat() on a STRING -- main() sets
#     `started = now()`, and now() returns an ISO-Z string -- so the queue crashed after
#     the first item and wrote NO master report; (2) preserve_and_clean returned None when
#     a halted round's dirt was ALL keep-listed bookkeeping (a NO-OP round that touched
#     only RESULT.md), which run_passes read as a fatal "cascade could not
#     preserve-and-clean" STOP -- poisoning the whole night on a no-op. Both must be green.
_started_str = Q.now()                       # the exact string main() hands to write_master
_wm_master = Path(REPO) / ".summaries" / "0.5" / "NIGHT_MASTER_REPORT.md"
# The control must DELETE the master report to prove write_master creates it -- so it must put
# it back. The first version unlinked the tracked file and never restored it, so every selftest
# run destroyed the real night report (found as ` D .summaries/0.5/NIGHT_MASTER_REPORT.md` in
# the tree). A control that measures creation has to snapshot the prior bytes first.
_wm_saved = _wm_master.read_text(encoding="utf-8") if _wm_master.exists() else None
_wm_master.unlink(missing_ok=True)
try:
    Q.write_master([{"item": "X", "pass": 0, "verdict": "FAIL", "postchecks": [],
                     "tests": "508->508", "gate": True, "commit_sha": None, "secs": 1}],
                   None, _started_str, [Path(REPO) / ".summaries" / "0.5" / "PHASE_B1.md"])
    _wm_ok, _wm_detail = _wm_master.exists(), "master report written from a string 'started'"
except Exception as exc:
    _wm_ok, _wm_detail = False, repr(exc)
bad.append(("write_master survives a string started", _wm_ok, _wm_detail))
if _wm_saved is None:
    _wm_master.unlink(missing_ok=True)
else:
    _wm_master.write_text(_wm_saved, encoding="utf-8")
bad.append(("the write_master control leaves the real report where it found it",
            _wm_master.exists() == (_wm_saved is not None),
            "a control that creates a tracked file must restore the prior bytes -- the first "
            "version deleted the night report on every selftest run"))

# preserve_and_clean, porcelain injected so the control cannot mutate the live tree: a
# bookkeeping-only dirt set (a NO-OP round) must return a Path (continue + retry), NOT
# None (fatal STOP), and its record must say NO SOURCE WORK. Real source work must take
# the preserve branch (a Path) WITHOUT that marker.
_book = [" M .summaries/0.5/RESULT.md", " M .summaries/0.5/TASK.md",
         " M .summaries/0.5/LEDGER.md", " M .summaries/0.5/METRICS.jsonl",
         " M .summaries/0.5/EVIDENCE.md"]
_noop = Q.preserve_and_clean("SELFTEST_NOOP",
                             {"verdict": "FAIL", "reasons": ["NO-OP: 0 source files"],
                              "postchecks": [], "gate": True, "tests": "508->508"},
                             porcelain_lines=_book)
_noop_txt = (_noop / "MANIFEST.txt").read_text(encoding="utf-8") if isinstance(_noop, Path) else ""
bad.append(("preserve_and_clean continues on a no-op (Path, not None)",
            isinstance(_noop, Path), f"got {type(_noop).__name__}"))
bad.append(("no-op preserve records NO SOURCE WORK", "NO SOURCE WORK" in _noop_txt, _noop_txt[:60]))
if isinstance(_noop, Path):
    shutil.rmtree(_noop, ignore_errors=True)
_work = [" M .summaries/0.5/RESULT.md", "?? src/SELFTEST_untracked_fixture.cpp"]
_wd = Q.preserve_and_clean("SELFTEST_WORK",
                           {"verdict": "FAIL", "reasons": [], "postchecks": [],
                            "gate": True, "tests": "508->508"},
                           porcelain_lines=_work)
_work_txt = (_wd / "MANIFEST.txt").read_text(encoding="utf-8") if isinstance(_wd, Path) else ""
bad.append(("real work is preserved, not the no-op branch",
            isinstance(_wd, Path) and "NO SOURCE WORK" not in _work_txt, _work_txt[:60]))
if isinstance(_wd, Path):
    shutil.rmtree(_wd, ignore_errors=True)

# (dd) the three bugs that halted the 2026-11-20 Part B cascade after B1 committed:
#   (1) preflight's dirty filter was `p not in _is_phase_own(p)` -- _is_phase_own returns a
#       bool, so `p not in <bool>` raised TypeError the moment porcelain was non-empty,
#       crashing hetero_phase and halting every round in ~1s. It must be `not _is_phase_own(p)`.
#   (2) _is_phase_own's pattern matched NIGHT_REPORT_*.md but NOT NIGHT_MASTER_REPORT.md, so
#       the master report (written once write_master stopped crashing) was treated as dirt.
#   (3) file_hash opened a directory (tools/visual_check in a do-not-touch list) ->
#       IsADirectoryError crashed baseline() and killed the round in ~1s.
def _preflight_dirty(dirt):
    return [p for p in dirt
            if not P._is_phase_own(p) and not P._is_harness(p)
            and p not in P.IGNORABLE_DIRT | P.HANDOFF_ARTIFACTS]
_dirt = [".summaries/0.5/NIGHT_MASTER_REPORT.md", ".summaries/0.5/NIGHT_REPORT_B1.md",
         ".summaries/0.5/PHASE_METRICS.jsonl", ".summaries/0.5/TASK.md",
         ".summaries/0.5/RESULT.md", "src/Game.cpp"]
try:
    _pd = _preflight_dirty(_dirt)
    _pf_ok = True
except TypeError as exc:
    _pd, _pf_ok = [], False
bad.append(("preflight filter survives a dirty tree (no TypeError)", _pf_ok, str(_pd)))
bad.append(("preflight tolerates master report + bookkeeping, flags real source",
            _pd == ["src/Game.cpp"], _pd))
bad.append(("_is_phase_own matches NIGHT_MASTER_REPORT.md",
            P._is_phase_own(".summaries/0.5/NIGHT_MASTER_REPORT.md"), ""))
bad.append(("_is_phase_own matches NIGHT_REPORT_B1.md",
            P._is_phase_own(".summaries/0.5/NIGHT_REPORT_B1.md"), ""))
bad.append(("_is_phase_own rejects RESULT.md / NEXT_STEPS.md",
            not P._is_phase_own(".summaries/0.5/RESULT.md")
            and not P._is_phase_own(".summaries/0.5/NEXT_STEPS.md"), ""))
_fh = M.file_hash(str(Path(REPO) / "tools/visual_check"))
bad.append(("file_hash returns DIR sentinel for a directory (no IsADirectoryError)",
            _fh == "DIR", repr(_fh)))
_cc = M.clean_check(REPO, ["tools/visual_check"], {"tools/visual_check": "DIR"})
# The premise of this control is "nothing under the directory moved", and the first version
# asserted the clean half UNCONDITIONALLY -- so it went red the day a legitimate change
# landed under tools/visual_check (adding _TEMPLATE.py, the on-screen-check template, did
# exactly that). Same rule as the test-count control above: derive the premise from the live
# tree in the session that runs it, and assert the direction the tree actually sets up.
# Both halves are asserted, never both at once.
_moved = subprocess.run(["git", "status", "--porcelain", "--", "tools/visual_check"],
                        cwd=REPO, text=True, capture_output=True).stdout.strip()
if _moved:
    bad.append(("clean_check: a MOVED directory DNT entry is reported changed",
                bool(_cc) and not _cc[0]["clean"] and _cc[0]["state"] == "changed",
                f"dirt: {_moved.splitlines()[:2]} :: {_cc}"))
else:
    bad.append(("clean_check: a directory do-not-touch entry is clean when nothing under it moved",
                bool(_cc) and _cc[0]["clean"] and _cc[0]["state"] == "clean", _cc))

# (bb) the Part B manifest plumbing. Two silent-failure classes in one control:
#     _is_phase_own is a PATTERN, and a pattern that is too broad makes the driver tolerate
#     the coder's own artifacts (RESULT.md, NEXT_STEPS.md) and stop measuring them; and
#     configure() must give each manifest its own report, or a Part B run overwrites A's.
own_cases = [(".summaries/0.5/PHASE_B1.md", True), (".summaries/0.5/PHASE_A.md", True),
             (".summaries/0.5/PHASE_LEDGER_B1.md", True),
             (".summaries/0.5/NIGHT_REPORT_B1.md", True),
             (".summaries/0.5/RESULT.md", False), (".summaries/0.5/NEXT_STEPS.md", False),
             (".summaries/0.5/TASK.md", False), (".summaries/0.4/PHASE_A.md", False),
             (".summaries/0.5/PHASE_B1.md.bak", False)]
own_bad = [p for p, want in own_cases if P._is_phase_own(p) != want]
bad.append(("phase-own pattern is exact", not own_bad, f"wrong: {own_bad}"))

b1 = Path(REPO) / ".summaries/0.5/PHASE_B1.md"
Q.configure(b1)
b1_ok = (Q.REL_REPORT == ".summaries/0.5/NIGHT_REPORT_B1.md"
         and Q.MANIFEST == b1
         and ".summaries/0.5/PHASE_B1.md" in Q.HARNESS_ALLOW)
Q.configure(Path(REPO) / ".summaries/0.5/PHASE_A.md")
a_ok = Q.REL_REPORT == ".summaries/0.5/NIGHT_REPORT.md"
bad.append(("configure() isolates each manifest's report", b1_ok and a_ok,
            f"B1 report={Q.REL_REPORT if not b1_ok else 'ok'} A restored={Q.REL_REPORT}"))
# (cc) --dry-run must be a pure observation. The multi-manifest refactor moved
#     prequeue_commit() above the manifest loop, and a --part-b --dry-run then COMMITTED
#     the harness file being edited at the time. A dry run that mutates the repo makes
#     the next real run's baseline a lie, so this is asserted end to end.
head0 = subprocess.run(["git", "rev-parse", "HEAD"], cwd=REPO,
                       text=True, capture_output=True).stdout.strip()
por0 = subprocess.run(["git", "status", "--porcelain"], cwd=REPO,
                      text=True, capture_output=True).stdout
# timeout=900, not 180. Measured 2026-11-23: landing B4b made `--part-b --dry-run` SLOWER than
# this control's timeout, and the selftest CRASHED (TimeoutExpired) rather than reporting. The
# dry-run's audit replays each item's OWN postchecks, and B4b's 6th RUNS `ctest -R "^Simulator:"`
# (151 s solo, ~1,000 s when the two model servers are at 311%/46% CPU). A control whose timeout
# is shorter than the thing it observes is a control that destroys the run it belongs to, so the
# number is set from the measured audit wall, not from convenience.
dr = subprocess.run([sys.executable, str(_SRCDIR / "hetero_overnight.py"),
                     "--part-b", "--dry-run"],
                    cwd=REPO, text=True, capture_output=True, timeout=900)
head1 = subprocess.run(["git", "rev-parse", "HEAD"], cwd=REPO,
                       text=True, capture_output=True).stdout.strip()
por1 = subprocess.run(["git", "status", "--porcelain"], cwd=REPO,
                      text=True, capture_output=True).stdout
planned = sum(1 for l in dr.stdout.splitlines() if l.startswith("  B") and ": " in l)
bad.append(("--dry-run is pure (no commit, no tree change)",
            dr.returncode == 0 and head0 == head1 and por0 == por1 and planned == 13,
            f"exit={dr.returncode} head {head0[:7]}->{head1[:7]} "
            f"porcelain_same={por0 == por1} rounds_planned={planned} (want 13)"))

# (dd) the report's verdict rule. The B1a night is the fixture: B1a FAILed and was
#     PRESERVED, B1b and both retries never ran (0.4-0.6s each), `stopped` was None -- and
#     the old rule printed "QUEUE FINISHED -- every queued item reached DONE or was
#     rescued and committed". A morning report that says all-done when nothing shipped is
#     the worst failure this system can have, because it is the one that is believed.
b1a_night = [
    {"item": "B1a", "pass": 0, "verdict": "FAIL", "preserved": True,
     "halt_reason": "acceptance FAIL: scope_respected"},
    {"item": "B1b", "pass": 0, "verdict": "SKIPPED", "reasons": "prior item halted"},
]
tail_b1a = "\n".join(Q._verdict_tail(b1a_night, None, "resume-cmd"))
bad.append(("night with nothing shipped says NOT FINISHED",
            "NOT FINISHED" in tail_b1a and "QUEUE FINISHED" not in tail_b1a
            and "B1a" in tail_b1a,
            (tail_b1a.splitlines()[0] if tail_b1a else "empty")[:70]))
# ...and the INVERSE: a genuinely finished night must still say FINISHED, so the rule is
#    not a tautology that cries NOT FINISHED at everything. B1b here is the A5 shape --
#    FAILed by acceptance, rescued and committed by the operator.
good_night = [
    {"item": "B1a", "pass": 0, "verdict": "DONE", "commit_sha": "deadbeef"},
    {"item": "B1b", "pass": 0, "verdict": "FAIL", "commit_sha": "cafe1234"},
]
tail_good = "\n".join(Q._verdict_tail(good_night, None, "resume-cmd"))
bad.append(("finished night says QUEUE FINISHED",
            "QUEUE FINISHED" in tail_good and "NOT FINISHED" not in tail_good,
            (tail_good.splitlines()[0] if tail_good else "empty")[:70]))
# ...and a stopped night names STOPPED plus the resume command, in both reports.
tail_stop = "\n".join(Q._verdict_tail(b1a_night, "HALT after B1a",
                                      "python3 hetero_overnight.py --part-b"))
bad.append(("stopped night says STOPPED + resume",
            "STOPPED" in tail_stop and "hetero_overnight.py --part-b" in tail_stop,
            (tail_stop.splitlines()[0] if tail_stop else "empty")[:70]))
# (ee) the preserve dir must live OUTSIDE the tree. In-tree it is untracked dirt that
#     fails the NEXT item's clean-tree preflight (one preserve poisoned every later dispatch
#     in the B1a night: B1b and both retries ran in 0.4-0.6s each) and gets swept into the
#     following preserve, nesting the tree inside itself -- the archive reached
#     halted/B1b/untracked/.summaries/0.5/halted/B1a/untracked/src/ActionEV.cpp, and
#     b21757c committed 348K of it.
pd = Path(Q.PRESERVE_DIR).resolve()
repo_path = Path(REPO).resolve()          # REPO is a str; `str in Path.parents` is vacuous
bad.append(("preserve dir is outside the repo",
            repo_path not in pd.parents,
            f"{pd}"))
bad.append(("preserve dir is not the old in-tree path",
            not str(pd).endswith(".summaries/0.5/halted"),
            f"{pd}"))

# (ff) the stale-build-count class. Catch2 registers CTest tests at BUILD time, so a build
#     dir's test count is a snapshot of the last build, not of the tree. B1a's round built
#     14 tests, its work was preserved, and build/ kept reporting 522 while the tree had
#     508 -- the next round's baseline would read 522, its gate would rebuild to 508, and
#     the HARD `test_count_not_lower` check would fail a round that did nothing wrong.
bogus = P.sync_build(REPO, "/tmp/hetero_bogus_build_dir")
bad.append(("sync_build refuses an unbuildable dir",
            isinstance(bogus, str) and "does not build" in bogus,
            str(bogus)[:70]))
ok_sync = P.sync_build(REPO, "build")
cnt = P.test_count(REPO, "build")
bad.append(("sync_build passes on the real build dir",
            ok_sync is None and isinstance(cnt, int) and cnt > 0,
            f"reason={ok_sync!r} count={cnt}"))
# ...and the ORDER is the regression guard: the count must be read AFTER the sync. Move the
#    read above the call and this control fires -- that is the whole defect.
tree_ff = ast.parse(_src("hetero_phase.py"))
sync_ln = read_ln = None
for node in ast.walk(tree_ff):
    if isinstance(node, ast.Call) and getattr(node.func, "id", "") == "sync_build":
        sync_ln = node.lineno
    if isinstance(node, ast.Assign):
        for t in node.targets:
            if isinstance(t, ast.Name) and t.id == "t_before":
                read_ln = node.lineno
bad.append(("count is read after the build is synced",
            sync_ln is not None and read_ln is not None and sync_ln < read_ln,
            f"sync={sync_ln} read={read_ln}"))

# (gg) manifest integrity. My own TIMEOUT-insertion script did `body.splitlines()` +
#     `'\n'.join()`, which dropped each block's trailing newline, glued every closing ```
#     fence onto the previous line, and made all six Part B manifests UNPARSEABLE -- 13 items
#     became 0. Nothing noticed until the driver was asked to build a command. A manifest
#     that advertises rounds it cannot parse is the same class as a report that says
#     FINISHED on a night that dispatched nothing.
FENCE = '`' * 3
manifests = sorted(Path(REPO, '.summaries/0.5').glob('PHASE_*.md'))
mismatch = []
for mp in manifests:
    dec = len([l for l in mp.read_text(encoding='utf-8').splitlines()
               if l.startswith('ITEM:')])
    got = len(P.parse_manifest(mp))
    if dec and dec != got:
        mismatch.append(f'{mp.name}: declares {dec}, parsed {got}')
bad.append(("every manifest parses what it declares", not mismatch,
            f"{len(manifests)} manifests; {mismatch}"))
# ...and the guard is real: glue a closing fence onto the previous line and require the
#    parser to refuse, not to quietly return the surviving subset.
corrupt = Path('/tmp/hetero_selftest_corrupt.md')
lines = Path(REPO, '.summaries/0.5/PHASE_B1.md').read_text(encoding='utf-8').splitlines(keepends=True)
for n, l in enumerate(lines):
    if l.strip() == FENCE:
        lines[n - 1] = lines[n - 1].rstrip('\n') + l
        lines[n] = ''
        break
corrupt.write_text(''.join(lines), encoding='utf-8')
refused = None
try:
    partial = P.parse_manifest(corrupt)
    refused = f'no guard: parsed {len(partial)} of 2'
except SystemExit as exc:
    refused = str(exc)
corrupt.unlink()
bad.append(("parser refuses a fence-broken manifest",
            'MANIFEST DEFECT' in refused, refused[:80]))

# (hh) LEG FUNDING. The 2026-11-20 night lost B2b to 1 planner + 3 coder legs at
#     `TIMEOUT: 5400` (6 h of authorized legs) inside `--item-timeout 10800` (3 h). The
#     queue SIGKILLed the driver mid-write, the tree stayed dirty, and the 10 items behind
#     it died in the clean-tree preflight in 9 seconds while the report said "PRESERVED"
#     for trees it never touched. The driver must REFUSE that item, not start it.
_f_fatal = H.rounds_fundable(10800 - Q.QUEUE_KILL_MARGIN, 5400)   # the case that killed B2b
_f_fixed = H.rounds_fundable(12600 - Q.QUEUE_KILL_MARGIN, 5400)   # the new default
bad.append(("funding refuses the B2b wall clock", _f_fatal < 1,
            f"10800s - {Q.QUEUE_KILL_MARGIN}s margin, leg 5400s -> {_f_fatal} rounds (must be 0)"))
bad.append(("funding accepts the new default", _f_fixed >= 1,
            f"12600s -> {_f_fixed} rounds (must be >=1)"))
bad.append(("funding of no time is no rounds", H.rounds_fundable(0, 5400) == 0,
            H.rounds_fundable(0, 5400)))
bad.append(("legs_for_item counts planner+coder", H.legs_for_item(3) == 4,
            f"3 verify rounds -> {H.legs_for_item(3)} legs (1 planner + 3 coder)"))
# ...and the queue must say so AT LAUNCH, not in a 04:00 morning report.
# timeout=900: this call had NONE, so a hung audit would hang the whole selftest forever. The
# dry-run's audit replays each item's own postchecks, and one of those RUNS ctest (B4b's 6th).
_dr = subprocess.run([sys.executable, str(_SRCDIR / "hetero_overnight.py"), "--manifest",
                      ".summaries/0.5/PHASE_B2.md", "--item-timeout", "10800", "--dry-run"],
                     cwd=REPO, text=True, capture_output=True, timeout=900)
bad.append(("queue blocks an unfundable launch at launch",
            "WILL NOT RUN" in _dr.stdout and "B2b" in _dr.stdout,
            _dr.stdout.strip().splitlines()[0][:78] if _dr.stdout.strip() else "no output"))

# (ii) THE CODER'S FUEL GAUGE. CODER_RULES hard-coded "65,536-token window, ~60.7k usable"
#     while the coder server served 131,072. The B2b coder ran a 106,332-token prompt against
#     instructions describing a 60,705-token budget, and hetero_lib.CODER_HEADROOM said the
#     same. A model cannot budget a window it is lied to about.
_rules = O.CODER_RULES
_stale = ("65,536-token window" in _rules) or ("60.7k" in _rules)
# The format call must pass EVERY placeholder CODER_RULES carries. The -j sizing work added
# {build_jobs}/{test_jobs} to the template (hetero_orch.py:341) and updated the PRODUCTION
# call site (hetero_orch.py:495) but not this one, so `python3 hetero/lib/hetero_selftest.py`
# died right here with `KeyError: 'build_jobs'` -- and a selftest that dies at line 1262 runs
# NOTHING after it: controls (x), (y), (z) and every stop-script control silently stopped
# running, with a traceback where the verdict should be. Measured 2026-11-26. Mirror the
# production kwargs, derived the same way, so the two call sites cannot drift again.
_fmt = _rules.format(task_rel='T.md', result_rel='R.md',
                     coder_window='131,072', coder_room='126,241',
                     build_jobs=H.build_jobs(), test_jobs=H.test_jobs())
bad.append(("CODER_RULES carries no stale window", not _stale,
            "the literal 65,536 / 60.7k wording is back in the coder's own prompt"))
bad.append(("CODER_RULES quotes the live window",
            "131,072 token window" in _fmt and "126,241" in _fmt, _fmt[:70]))
bad.append(("hetero_lib CODER_N_CTX is not 65536", H.CODER_N_CTX != 65536,
            f"{H.CODER_N_CTX} (headroom {H.CODER_HEADROOM:,})"))

# (jj) ask_question IN A HEADLESS RUN. The B2b coder called ask_question 3 times; Cline
#     auto-answered with the FIRST option verbatim each time, including a self-contradictory
#     option it had written itself, so a load-bearing design decision got made by coin flip
#     mid-code. CODER_RULES rule 10 bans it.
bad.append(("CODER_RULES bans ask_question", "NEVER call ask_question" in _rules,
           "rule 10 is gone -- a headless coder that asks gets option 1 auto-answered"))

# (mm) THE PLANNER'S COPY OF THE CODER'S FUEL GAUGE. CODER_RULES was fixed to the live
#     window at :395, but PLANNER_RULES kept hard-coding "65,536-token window / ~60.7k
#     usable". The planner's entire job is SELECTION -- it sizes the coder's `## Read first`
#     list -- so it was budgeting against HALF the room (the server serves 131,072 /
#     126,241), and `read_budget` only scores the overspend after the round has spent it.
#     The existing control above scans CODER_RULES only; it stayed green through the whole
#     defect, which is the lesson: a control over one prompt is a control over one prompt.
_pr = O.PLANNER_RULES
_stale_p = "65,536" in _pr or "60.7k" in _pr
bad.append(("PLANNER_RULES carries no stale window", not _stale_p,
            "the literal 65,536 / 60.7k wording is back in the PLANNER's prompt"))
_pf = _pr.format(task_rel='T.md', brief_rel='B.md', coder_window='131,072',
                 coder_room='126,241', read_budget_tokens='25,000', read_budget_chars='100k')
bad.append(("PLANNER_RULES quotes the live window",
            "131,072-token window" in _pf and "126,241" in _pf, _pf[:70]))
bad.append(("PLANNER read cap is derived, not a constant",
            "12,000 tokens" not in _pr and "{read_budget_tokens}" in _pr,
            "the read cap is a hard-coded literal again -- it must come from the live room"))

# (oo) THE /tmp-COPY LOOPHOLE. CODER_RULES rule 11 bans copying a document out of the repo in
#     order to read it. B6b is the invoice: `git show HEAD:.summaries/0.4/IDEAS.md >
#     /tmp/ideas_head.md`, read whole, billed 150,363 chars ON TOP OF the 153,350 already
#     spent on the file itself -- 75,928 tokens, 31% of the round's entire read, on one
#     document rule 4 had already banned at any size. It obeyed the letter of rule 4 ("do not
#     open IDEAS.md") and spent the window anyway. That is Goodhart with a name on it, and the
#     round scored FAIL on read_budget with all 7 postchecks green.
#     HALF ONE: the rule exists in the RENDERED prompt. HALF TWO: the rule is ENFORCEABLE --
#     the audit bills the copy, so the number exists and the rule is not a dead string.
_fmt_rules = O.CODER_RULES.format(task_rel="T.md", result_rel="R.md",
                                  coder_window="131,072", coder_room="126,241",
                                  build_jobs=H.build_jobs(), test_jobs=H.test_jobs())
bad.append(("CODER_RULES bans copying a doc out to read it",
            "NEVER copy a document out of the repo" in _fmt_rules,
            "rule 11 is gone -- the /tmp loophole is open again"))
bad.append(("the rule names a copy as a SECOND read", "SECOND READ" in _fmt_rules,
            "the rule bans one syntax without naming the principle: a copy is a second read"))
bad.append(("the rule gives the bounded alternative", "grep -n '<the exact line you must edit>'"
            in _fmt_rules, "a ban with no replacement sends the coder back to the whole file"))
_copy = Path("/tmp/hetero_ctl_copy/ideas_head.md")
_copy.parent.mkdir(parents=True, exist_ok=True)
shutil.copyfile(Path(REPO) / ".summaries/0.4/IDEAS.md", _copy)
_fake3 = Path("/tmp/fake_coder_role/state/sessions/probe_copy")
_fake3.mkdir(parents=True, exist_ok=True)
(_fake3 / "probe_copy.messages.json").write_text(_json.dumps({"messages": [
    {"role": "assistant", "content": [{"type": "tool_use", "name": "run_commands",
      "input": {"commands": ["git show HEAD:.summaries/0.4/IDEAS.md "
                             "> /tmp/hetero_ctl_copy/ideas_head.md"]}}]},
    {"role": "assistant", "content": [{"type": "tool_use", "name": "read_files",
      "input": {"files": [{"path": str(_copy)}]}}]},
]}), encoding="utf-8")
_r_copy = M.audit_reads("/tmp/fake_coder_role", 0.0)
bad.append(("the audit BILLS a /tmp copy of a doc",
            any(k.endswith("ideas_head.md") and v > 100_000
                for k, v in _r_copy["opened"].items()),
            str({k: v for k, v in list(_r_copy["opened"].items())[:4]})))
bad.append(("a /tmp copy counts as a WHOLE read too",
            any("ideas_head.md" in w["path"] for w in _r_copy["whole_file_reads"]),
            str([w["path"] for w in _r_copy["whole_file_reads"]][:3])))
shutil.rmtree(_fake3, ignore_errors=True)
shutil.rmtree("/tmp/hetero_ctl_copy", ignore_errors=True)

# (pp) THE ZERO-SLACK FUNDING WARNING. funding_warnings covered two cases: "cannot fund a
#     round" (fatal) and "funds fewer rounds than the ceiling" (a note). It said NOTHING about
#     the third, which is the one B4b lived in: the wall funds the legs EXACTLY and leaves
#     NOTHING for the gate. B4b at the default --item-timeout 12,600 gives an 11,700s wall;
#     1 round at TIMEOUT 5,400 costs 5,400 + 5,400 + 900 = 11,700, slack 0s. The driver
#     accepts the round, the legs consume the whole clock, the build+test gate (a full -j8
#     build of 608 tests, ~10 min) runs past the wall into the queue's SIGKILL, the round
#     appends nothing to METRICS.jsonl, and the item scores NO-MEASUREMENT for arithmetic.
#     B2b could not fund a round; B4b could fund a round it could not FINISH.
#     HALF ONE: the warning fires at the default, names the item, and quotes the slack.
#     HALF TWO: it is SILENT once the slack exists -- a warning that fires at every setting
#     is noise the operator learns to ignore, and the relaxation "warn always" must be caught.
from types import SimpleNamespace as _NS
_b4 = Path(REPO) / ".summaries/0.5/PHASE_B4.md"
_slack_lo = Q.funding_warnings([_b4], _NS(item_timeout=12600, max_rounds=3))
_slack_hi = Q.funding_warnings([_b4], _NS(item_timeout=16200, max_rounds=3))
_slack = [w for w in _slack_lo if "NO GATE SLACK" in w]
bad.append(("zero slack is WARNED at the default", any("B4b" in w for w in _slack),
            str(_slack_lo)[:160]))
bad.append(("the warning quotes the slack in seconds",
            any("leaving 0s" in w for w in _slack), str(_slack)[:200]))
bad.append(("the warning is a NOTE, not fatal (a runnable launch is not blocked)",
            all("WILL NOT RUN" not in w for w in _slack), str(_slack)[:200]))
# HALF TWO: silent at a funded setting, and the number the warning itself prints must clear it.
bad.append(("a funded wall clock is SILENT on slack",
            not [w for w in _slack_hi if "NO GATE SLACK" in w],
            str([w for w in _slack_hi if "SLACK" in w])[:200]))
_fix = int([w for w in _slack if "at least" in w][0].split("at least")[1]
           .replace("s.", "").replace(",", "").strip()) if _slack else 0
_after = Q.funding_warnings([_b4], _NS(item_timeout=_fix, max_rounds=3))
bad.append(("the number the warning prints CLEARS the warning",
            _fix > 12600 and not [w for w in _after if "NO GATE SLACK" in w],
            f"raised to {_fix:,}s :: {str([w for w in _after if 'SLACK' in w])[:160]}"))

# (kk) decide_action must cite the CAUSE. rescue_rule's "no postchecks ran -- nothing
#     measures this item's own goal" is true of PREFLIGHT / DEADLINE / TIMEOUT and explains
#     none of them; it is what made 10 never-started items read as 10 dispatched failures.
for _v in ("PREFLIGHT", "DEADLINE", "TIMEOUT"):
    _rec = {"verdict": _v, "reasons": [f"{_v}: the actual cause"], "postchecks": [],
            "gate": None, "tests": "-", "touched": []}
    _act, _why = Q.decide_action(_rec, True)
    bad.append((f"decide_action {_v} cites the cause",
                _act == "preserve" and _v in _why and "no postchecks ran" not in _why,
                f"{_act}: {_why[:66]}"))

# (nn) THE QUEUE MUST CITE THE DRIVER'S CAUSE, not rescue_rule's SYMPTOM.
#     B4b, 2026-11-21 23:22Z: the queue killed it twice in 0.8s and the report read "no
#     postchecks ran -- nothing measures this item's own goal" for a round that was NEVER
#     STARTED. Measured cause: PREFLIGHT/DEADLINE rows are appended to the driver's summary
#     table and printed, and appended to NOTHING the queue reads -- metrics_append fires at
#     1285 (verify) / 1306 (manual) / 1356 (pre-audit DONE) / 1482 (a dispatched round),
#     NEVER on the halt paths at 1402/1413/1424 -- so newest_record() returned None, rec was
#     {}, and run_item kept only lines starting with "[postcheck]" out of the driver's
#     stdout. The sentence the driver printed at 17:22:31 is in no record on disk, so the
#     next window inherits a mystery where the harness left an answer.
#     HALF ONE (here): the cause must be CARRIED. HALF TWO (below): it must never be
#     INVENTED, and must never overwrite a round that ran.
_HALT_LINE = ("[phase] HALT before B4b: tree is not clean at this item's start: src/Game.cpp "
              "-- a dirty tree makes the round's scope delta unreadable")
_hv, _hw = Q.driver_cause(_HALT_LINE, "")
bad.append(("driver_cause reads a HALT line as PREFLIGHT",
            _hv == "PREFLIGHT" and any("tree is not clean" in x for x in _hw),
            f"{_hv}: {(_hw or ['-'])[0][:70]}"))
bad.append(("a carried cause cites the CAUSE, not rescue_rule's symptom",
            all("no postchecks ran" not in x for x in _hw), str(_hw)[:70]))
_DLINE = ("[phase] DEADLINE before B4b: wall clock left 0s cannot fund 1 planner leg + 1 "
          "coder leg at 5,400s each (+900s gate reserve) -- refusing to start a leg that "
          "would be killed mid-write")
_v, _w = Q.driver_cause(_DLINE, "")
bad.append(("driver_cause reads a DEADLINE line as DEADLINE",
            _v == "DEADLINE" and any("cannot fund" in x for x in _w),
            f"{_v}: {(_w or ['-'])[0][:70]}"))
# --only / --from raise SystemExit, which lands on STDERR. A queue that reads only stdout
# loses the sentence entirely -- this is the control that proves stderr is read.
_v, _w = Q.driver_cause("", "[phase] not in the manifest: B4b")
bad.append(("driver_cause reads stderr, where SystemExit goes",
            _v == "NO-SELECTION" and any("B4b" in x for x in _w),
            f"{_v}: {(_w or ['-'])[0][:70]}"))
_v, _w = Q.driver_cause("[phase] nothing selected", "")
bad.append(("driver_cause reads 'nothing selected'", _v == "NO-SELECTION", f"{_v}"))
_v, _w = Q.driver_cause("", "Traceback (most recent call last)\n  File x\nValueError: boom")
bad.append(("driver_cause names a traceback CRASH",
            _v == "CRASH" and any("ValueError" in x for x in _w), f"{_v}"))
# The real B4b stdout was not a bare halt line -- it was funding notes, postcheck lines and
# a summary table around it. The filter that kept ONLY "[postcheck]" lines is what lost the
# cause, so the parser must find it amid that exact noise.
_noisy = ("[phase] repo=/repo\n[phase] wall clock 11,700s\n[postcheck] ok $ bash -c 'x'\n"
          + _HALT_LINE + "\n=== SUMMARY ===\n")
bad.append(("driver_cause finds the halt amid postcheck noise",
            (Q.driver_cause(_noisy, "") or [""])[0] == "PREFLIGHT",
            "the parser must not need the line to arrive alone"))
# END TO END: the rec run_item builds for a halted driver ({} + the queue's own keys) must
# reach decide_action, the report, and the NOT FINISHED table citing the driver's sentence.
bad.append(("cause_applies is True for the empty rec run_item hands back",
            Q.cause_applies({"item": "B4b", "queue_exit": 1, "queue_secs": 0.8,
                             "queue_stdout_tail": []}),
            "a rec carrying only the queue's own keys says NOTHING and must be eligible"))
_hrec = {"item": "B4b", "pass": 0, "verdict": _hv, "reasons": list(_hw),
         "driver_cause": _hw[0], "postchecks": [], "tests": "-", "gate": None,
         "commit_sha": None, "secs": 0.8, "queue_exit": 1, "queue_secs": 0.8,
         "halt_reason": _hw[0]}
_act, _why = Q.decide_action(_hrec, True)
bad.append(("decide_action cites the driver's PREFLIGHT cause (cascade)",
            _act == "preserve" and "tree is not clean" in _why
            and "no postchecks ran" not in _why, f"{_act}: {_why[:70]}"))
_act, _why = Q.decide_action(_hrec, False)
bad.append(("decide_action cites the driver's PREFLIGHT cause (no cascade)",
            _act == "stop" and "tree is not clean" in _why, f"{_act}: {_why[:70]}"))
for _nv in Q.DRIVER_NAMED_VERDICTS:
    _a, _r = Q.decide_action({"verdict": _nv, "reasons": [f"{_nv}: the real cause"],
                              "postchecks": [], "gate": None, "tests": "-",
                              "touched": []}, True)
    bad.append((f"DRIVER_NAMED_VERDICTS covers {_nv}",
                _a == "preserve" and _nv in _r and "no postchecks ran" not in _r,
                f"{_a}: {_r[:70]}"))
# THE REPORT prints the driver's sentence, not only the rule that fired on its absence.
# Q.REPORT is REDIRECTED, so no tracked report is touched at all (the write_master control
# above deletes and restores the real one; a redirect cannot lose a file).
_rp = Q.REPORT
_rdir = Path(tempfile.mkdtemp(prefix="hetero_ctl_report_"))
_tmp = _rdir / "NIGHT_REPORT_B4.md"
Q.REPORT = _tmp
try:
    Q.write_report([_hrec], None, _started_str)
    _txt = _tmp.read_text(encoding="utf-8")
except Exception as exc:
    _txt = repr(exc)
finally:
    Q.REPORT = _rp
    shutil.rmtree(_rdir, ignore_errors=True)
bad.append(("the report prints the driver's own line",
            "the driver's own line" in _txt and "tree is not clean" in _txt, _txt[:70]))
bad.append(("the NOT FINISHED table cites the cause",
            "tree is not clean" in _txt.split("## NOT FINISHED")[-1], _txt[-120:]))

# HALF TWO -- the fix must not become a blanket claim. A queue that GUESSES turns a crash
# into a PREFLIGHT, and the operator spends the night fixing a tree that was never the
# problem. Every control below is the relaxation that would silently delete the gate.
bad.append(("driver_cause invents NOTHING when the driver named nothing",
            Q.driver_cause("", "") is None,
            "no cause line must mean no verdict, not a confident one"))
bad.append(("driver_cause ignores 'HALT after' (a round that RAN)",
            Q.driver_cause("[phase] HALT after B6b -- the tree is left exactly as the round "
                           "left it, for inspection. Resume with --from B6b", "") is None,
            "HALT after follows a DISPATCHED round; claiming it launders a real FAIL into a "
            "halt that never happened"))
_ran = {"verdict": "FAIL", "reasons": ["orchestrator exit 1"], "postchecks": [{"ok": True}],
        "record_seen": True, "gate": True, "tests": "600->608", "touched": ["src/x.cpp"]}
bad.append(("cause_applies is False for a round that RAN", not Q.cause_applies(_ran),
            "a real FAIL must keep its own verdict -- the record is the authority, and "
            "renaming it PREFLIGHT is how a genuine failure disappears"))
bad.append(("cause_applies is False for a TIMEOUT the queue named",
            not Q.cause_applies({"verdict": "TIMEOUT",
                                 "reasons": ["queue wall clock 12,600s exhausted"]}),
            "the rc==124 branch owns that verdict; a second owner would fight it"))
bad.append(("cause_applies is False for a verify row with its own reason",
            not Q.cause_applies({"verdict": "FAIL", "postchecks": [], "record_seen": False,
                                 "reasons": ["DRIVER: verify -- the item declares "
                                             "NO postchecks, so there is nothing to "
                                             "measure"]}),
            "a verify item that declares no checks already has the honest sentence; "
            "overwriting it with NO-MEASUREMENT LOSES information, which is the bug class"))
_ok, _why2 = Q.rescue_rule({"postchecks": [], "gate": True, "tests": "508->508",
                            "record_seen": True, "touched": ["src/x.cpp"]})
bad.append(("rescue_rule STILL refuses an item with no postchecks",
            not _ok and any("no postchecks ran" in x for x in _why2),
            "the gate this fix must NOT relax: an item nothing measures cannot be rescued "
            "into a commit (rule 0) -- citing the cause is not a licence to ship it"))
_a, _r = Q.decide_action({"verdict": "FAIL", "reasons": [], "postchecks": [], "gate": True,
                          "tests": "508->508", "record_seen": True,
                          "touched": ["src/x.cpp"]}, False)
bad.append(("a real FAIL with no postchecks still stops, never commits",
            _a == "stop", f"{_a}: {_r[:70]}"))
# THE PARSER'S LITERALS must match what hetero_phase.py ACTUALLY prints. A regex written
# from memory is how the first re.escape(title) control hid its own bug (spaces escaped into
# `\ `, a pattern that cannot match a space) -- a control over a literal the source stopped
# emitting goes green over a parser that can never fire.
_ps = _src("hetero_phase.py")
for _lit in ("[phase] HALT before ", "[phase] DEADLINE before ", "[phase] nothing selected",
             "[phase] not in the manifest:", "is not in the manifest"):
    bad.append((f"the driver still prints {_lit!r}", _lit in _ps,
                "the parser greps a literal the driver no longer prints"))
_qs = _src("hetero_overnight.py")
bad.append(("run_item captures the driver's STDERR", "proc.stderr" in _qs,
            "SystemExit goes to stderr; reading only stdout loses --only/--from forever"))
bad.append(("run_item consults driver_cause", "driver_cause(out, err)" in _qs,
            "the parser exists and is never called -- the control would pass on a dead "
            "function, which is the exact shape of an unbuilt gate"))
bad.append(("decide_action reads DRIVER_NAMED_VERDICTS, not a private tuple",
            "verdict in DRIVER_NAMED_VERDICTS" in _qs,
            "a second hard-coded list is how a new verdict silently falls back to the "
            "vacuous rescue_rule sentence"))

# (ll) THE LIVENESS WATCHDOG. The B2b coder livelocked client-side for 73 minutes: clite at
#     57% CPU, the coder server idle, the transcript frozen at 05:14:57. Nothing noticed,
#     because hetero_orch._run passes NO timeout to subprocess.run and run_stream called
#     proc.wait() with none. A leg whose coder transcript stops advancing must be killed.
#
#     ...AND THE WATCHDOG MUST NOT FIRE ON A ROUND WHOSE CODER HAS NOT STARTED. The first
#     version baselined "last move" at leg start, so during the PLANNER leg -- which runs
#     first and spends 10-15 min authoring TASK.md while the newest coder transcript on disk
#     is the PREVIOUS round's, frozen for hours -- it measured that stale age and killed B2c
#     at 745s on its first live run. `--retry-passes 1` would have done it twice per item,
#     to every item in the queue. A watchdog with a false positive is a guaranteed FAIL.
_ctl = Path('/tmp/hetero_ctl_sessions')
_ctl_live = _ctl / 'ctl_live'
_ctl_live.mkdir(parents=True, exist_ok=True)
_ctl_tx = _ctl_live / 'ctl_live.messages.json'
_ctl_tx.write_text('[]', encoding='utf-8')
# The PLANNER fixture mirrors it: base dir, one session subdir, one transcript inside it.
_ctl_pl = _ctl / 'ctl_planner'
_ctl_pl_tx = _ctl_pl / 'pl1' / 'ctl_pl.messages.json'
_ctl_pl_tx.parent.mkdir(parents=True, exist_ok=True)
_ctl_pl_tx.write_text('[]', encoding='utf-8')
os.environ['HETERO_CODER_SESSIONS'] = str(_ctl)          # the watchdog reads this in-process
os.environ['HETERO_PLANNER_SESSIONS'] = str(_ctl_pl)
try:
    # (ll-1) a transcript that belongs to this leg and then stops moving -> STALL kill.
    #        The LEG creates the transcript itself, so its mtime is AFTER leg_start; a
    #        fixture touched before the call would be older than the leg and correctly
    #        ignored -- that is the gate under test, not a bug.
    _sl = Path('/tmp/hetero_selftest_stall.log')
    _rc, _why = P.run_stream(
        [sys.executable, '-c',
         f'import pathlib, time; pathlib.Path({str(_ctl_tx)!r}).touch(); time.sleep(120)'],
        '/tmp', _sl, stall_seconds=1, label='ctl')
    bad.append(("watchdog kills a stalled leg",
                _rc == 128 + 9 and 'STALL' in (_why or ''),
                f"rc={_rc} why={(_why or 'None')[:60]}"))
    _sl.unlink(missing_ok=True)

    # (ll-2) THE FALSE-POSITIVE NET: no coder session for this leg at all (the planner-leg
    #        case) -> the stall clock must not run, so a 20s leg finishes green.
    _ctl_empty = _ctl / 'empty'
    _ctl_empty.mkdir(parents=True, exist_ok=True)
    os.environ['HETERO_CODER_SESSIONS'] = str(_ctl_empty)
    _fp = Path('/tmp/hetero_selftest_falsepositive.log')
    _rc2, _why2 = P.run_stream([sys.executable, '-c',
                                'import time; time.sleep(20); print("planner leg")'],
                               '/tmp', _fp, stall_seconds=1, label='ctl')
    bad.append(("watchdog does NOT fire during the planner leg",
                _rc2 == 0 and _why2 is None,
                f"rc={_rc2} why={(_why2 or 'None')[:60]} -- the B2c false positive is back"))
    _fp.unlink(missing_ok=True)

    # (ll-3) a leg that finishes normally is left alone.
    os.environ['HETERO_CODER_SESSIONS'] = str(_ctl_live)
    _ctl_tx.touch()
    _ok = Path('/tmp/hetero_selftest_ok.log')
    _rc3, _why3 = P.run_stream([sys.executable, '-c', 'print("healthy")'], '/tmp', _ok,
                               stall_seconds=600, label='ctl')
    bad.append(("watchdog leaves a healthy leg alone", _rc3 == 0 and _why3 is None,
                f"rc={_rc3} why={_why3}"))
    _ok.unlink(missing_ok=True)

    # (ll-4) a leg past its own deadline dies, so a leg can never outlive the driver's budget.
    _dl = Path('/tmp/hetero_selftest_deadline.log')
    _rc4, _why4 = P.run_stream([sys.executable, '-c', 'import time; time.sleep(60)'],
                               '/tmp', _dl, deadline=time.time() - 1, label='ctl')
    bad.append(("watchdog kills a leg past its deadline",
                _rc4 == 128 + 9 and 'DEADLINE' in (_why4 or ''),
                f"rc={_rc4} why={(_why4 or 'None')[:60]}"))
    _dl.unlink(missing_ok=True)

    # (ll-5) A HUNG PLANNER LEG. run_stream wraps the WHOLE round, planner leg first, so a
    #        watchdog that reads only the coder transcript is blind for the first 10-15 min
    #        of every item. Measured 2026-11-20: clite sat 62 min at 0% CPU in
    #        poll_schedule_timeout with the planner server idle and the round wrote nothing.
    _pl = Path('/tmp/hetero_selftest_planner.log')
    _rc5, _why5 = P.run_stream(
        [sys.executable, '-c',
         f'import pathlib, time; pathlib.Path({str(_ctl_pl_tx)!r}).touch(); time.sleep(120)'],
        '/tmp', _pl, stall_seconds=1, label='ctl')
    bad.append(("watchdog kills a stalled PLANNER leg",
                _rc5 == 128 + 9 and 'STALL' in (_why5 or '') and 'planner' in (_why5 or ''),
                f"rc={_rc5} why={(_why5 or 'None')[:60]} -- the 62-min B2c hang is back"))
    _pl.unlink(missing_ok=True)

    # (ll-6) THE FALSE-POSITIVE NET, BOTH ROLES: neither transcript belongs to this leg, so
    #        the clock must not arm and a 20s leg finishes green.
    _e1 = _ctl / 'empty_c'; _e1.mkdir(parents=True, exist_ok=True)
    _e2 = _ctl / 'empty_p'; _e2.mkdir(parents=True, exist_ok=True)
    os.environ['HETERO_CODER_SESSIONS'] = str(_e1)
    os.environ['HETERO_PLANNER_SESSIONS'] = str(_e2)
    _fp2 = Path('/tmp/hetero_selftest_bothidle.log')
    _rc6, _why6 = P.run_stream([sys.executable, '-c', 'import time; time.sleep(20)'],
                               '/tmp', _fp2, stall_seconds=1, label='ctl')
    bad.append(("watchdog does NOT fire when neither role has started",
                _rc6 == 0 and _why6 is None,
                f"rc={_rc6} why={(_why6 or 'None')[:60]} -- every item in the queue would "
                f"become a guaranteed FAIL"))
    _fp2.unlink(missing_ok=True)

    # (ll-7) a PLANNER transcript from a PREVIOUS round (mtime before leg start) must not
    #        arm the clock. This is the exact trap that killed B2c at 745s: the newest
    #        transcript on disk was the last round's, frozen for hours.
    os.environ['HETERO_PLANNER_SESSIONS'] = str(_ctl_pl)
    _ctl_pl_tx.write_text('[]', encoding='utf-8')   # ensure present: the ll-5 leg's SIGKILL can leave it absent
    _old = time.time() - 3600
    os.utime(_ctl_pl_tx, (_old, _old))
    _st = Path('/tmp/hetero_selftest_staleplanner.log')
    _rc7, _why7 = P.run_stream([sys.executable, '-c', 'import time; time.sleep(20)'],
                               '/tmp', _st, stall_seconds=1, label='ctl')
    bad.append(("watchdog ignores a STALE planner transcript",
                _rc7 == 0 and _why7 is None, f"rc={_rc7} why={(_why7 or 'None')[:60]}"))
    _st.unlink(missing_ok=True)
finally:
    os.environ.pop('HETERO_CODER_SESSIONS', None)
    os.environ.pop('HETERO_PLANNER_SESSIONS', None)
    shutil.rmtree(_ctl, ignore_errors=True)

# (nn) DRIVER: verify -- a queue item that MEASURES an already-landed item at zero agent cost.
#     `STATUS: landed` scores DONE while PRINTING the postchecks it never runs (its own reason
#     string says "which the driver did not run"), so a full Part B run from B1 reports four
#     landed items it has never measured -- the "manifest that cannot lie about its rounds"
#     class, fixed for a round at 1298c88 and never closed for a landed item.
_ctl_mf = Path('/tmp/hetero_ctl_verify.md')
_ctl_mf.write_text(
    "```step0\nORDER: 1\nITEM: CTLV-OK\nTITLE: verify green\nDRIVER: verify\n"
    "POSTCHECK:\n  - bash -c 'true'\n  - bash -c 'echo hi'\n```\n\n"
    "```step0\nORDER: 2\nITEM: CTLV-RED\nTITLE: verify red\nDRIVER: verify\n"
    "POSTCHECK:\n  - bash -c 'test -f /definitely/not/a/file'\n```\n", encoding='utf-8')
_vi = P.parse_manifest(_ctl_mf)
bad.append(("DRIVER: verify parses as a driver",
            [i.get("DRIVER") for i in _vi] == ["verify", "verify"],
            f"{[i.get('DRIVER') for i in _vi]}"))
# The trap that was ACTUALLY hit while writing this: a manifest annotates DRIVER the way it
# annotates TIMEOUT ("verify  # landed ..."), and a bare `== "verify"` reads the comment as
# the value -- the dry-run then printed a full planner+coder command for a landed item.
bad.append(("DRIVER: verify survives a manifest comment",
            P.driver_of({"DRIVER": "verify  # landed 2026-11-20 (8763a33)"}) == "verify"
            and P.driver_of({"DRIVER": "verify"}) == "verify"
            and P.driver_of({}) == "",
            "the comment is read as the value, so a landed item runs as a full round"))
_okp = P.run_postchecks(_vi[0], '/tmp')
_redp = P.run_postchecks(_vi[1], '/tmp')
bad.append(("verify tells green from red",
            all(p["ok"] for p in _okp) and all(not p["ok"] for p in _redp),
            f"{sum(p['ok'] for p in _okp)} green / {sum(not p['ok'] for p in _redp)} red"))
_vsrc = _src('hetero_phase.py')
bad.append(("DRIVER: verify RUNS the postchecks, not just prints them",
            'driver == "verify"' in _vsrc and 'posts = run_postchecks(item, repo)' in _vsrc,
            "the verify branch is gone, so a landed item scores DONE unmeasured"))
# The precedence trap: STATUS is tested BEFORE DRIVER, so a verify row must NOT carry STATUS.
bad.append(("STATUS: landed is tested before DRIVER: verify",
            _vsrc.index('status.startswith') < _vsrc.index('driver == "verify"'),
            "the precedence flipped, so STATUS rows swallow the DRIVER: verify rows"))
_ctl_mf.unlink(missing_ok=True)

# ---- control (x): the pre-dispatch landed audit + the manifest-amendment guard ----
# The harness knew what a round SCORED and never what the tree CONTAINED. One real night
# ended with 6.0h of LANDED work (B3, B4a, B5a) still declared as full rounds, and the
# round that landed 5/6 green was dispatched to rebuild all 6. These are the opposite
# halves: the audit must mark proven work, must NOT mark green guards on an item that
# never ran, and the amendment guard must allow widening and block narrowing.
import hetero_replay as _R  # noqa: E402

_x = Path(tempfile.mkdtemp(prefix="hetero_ctl_x_"))
_xmf = _x / "PHASE_X.md"
_xmf.write_text(
    "# fixture -- the landed audit and the amendment guard\n\n"
    "```step0\nITEM: XG\nTITLE: green, proven by a prior attempt\nTIMEOUT: 1800\n"
    "SCOPE:\n  - src/A.cpp\nDO_NOT_TOUCH:\n  - src/B.cpp\nPOSTCHECK:\n  - test -f src/A.cpp\n"
    "```\n\n"
    "```step0\nITEM: XU\nTITLE: green guards, never dispatched\nTIMEOUT: 1800\n"
    "SCOPE:\n  - src/A.cpp\nDO_NOT_TOUCH:\n  - src/B.cpp\nPOSTCHECK:\n  - test -f src/A.cpp\n"
    "```\n\n"
    "```step0\nITEM: XP\nTITLE: partial\nTIMEOUT: 1800\nSCOPE:\n  - src/A.cpp\n"
    "DO_NOT_TOUCH:\n  - src/B.cpp\nPOSTCHECK:\n  - test -f src/A.cpp\n  - test -f src/GONE.cpp\n"
    "```\n\n"
    "```step0\nITEM: XN\nTITLE: declares no postchecks\nTIMEOUT: 1800\nSCOPE:\n  - src/A.cpp\n"
    "DO_NOT_TOUCH:\n  - src/B.cpp\n```\n", encoding="utf-8")
(_x / "src").mkdir()
(_x / "src" / "A.cpp").write_text("// built\n", encoding="utf-8")
(_x / "src" / "B.cpp").write_text("// hands off\n", encoding="utf-8")

# History is derived from the REPO's own record, not passed in -- so the fixture writes a
# real PHASE_METRICS.jsonl. XG and XP have prior attempts; XU and XN have none, which is
# what makes XU's green a guard and XN unmeasurable.
(_x / ".summaries" / "0.5").mkdir(parents=True)
(_x / ".summaries" / "0.5" / "PHASE_METRICS.jsonl").write_text(
    '{"item": "XG", "verdict": "FAIL", "postchecks": [{"cmd": "test -f src/A.cpp",'
    ' "ok": true}]}\n'
    '{"item": "XP", "verdict": "FAIL", "postchecks": [{"cmd": "test -f src/A.cpp",'
    ' "ok": true}, {"cmd": "test -f src/GONE.cpp", "ok": false}]}\n', encoding="utf-8")
_rows = _R.audit_rows([_xmf], str(_x))
_by = {r["item"]: r for r in _rows}
bad.append(("proven-green item is LANDED, not UNBUILT",
            _by["XG"]["cls"] == "LANDED" and _by["XG"]["cost"] > 0,
            f"XG classified {_by['XG']['cls']}"))
bad.append(("green guards on an item that never ran are NOT landed (rule 0)",
            _by["XU"]["cls"] == "VACUOUS-GREEN",
            f"XU classified {_by['XU']['cls']} -- a green guard would be trusted as a feature"))
bad.append(("partial item is seeded, not rebuilt", _by["XP"]["cls"] == "PARTIAL",
            f"XP classified {_by['XP']['cls']}"))
bad.append(("an item with no postchecks cannot certify itself",
            _by["XN"]["cls"] == "NO-CHECKS", f"XN classified {_by['XN']['cls']}"))

# mark_verify: writes the key, is idempotent, never writes STATUS, keeps the fence.
_wrote, _msg = P.mark_verify(_xmf, "XG")
_xtxt = _xmf.read_text(encoding="utf-8")
bad.append(("mark_verify writes DRIVER: verify", _wrote and "\nDRIVER: verify\n" in _xtxt, _msg))
bad.append(("mark_verify never writes STATUS", "STATUS:" not in _xtxt,
            "STATUS: landed is tested BEFORE DRIVER and scores an unmeasured DONE"))
bad.append(("mark_verify keeps the closing fence alone on its line",
            len(P.parse_manifest(_xmf)) == 4,
            "the fence moved, so BLOCK_RE lost a block -- the phase runs fewer rounds than "
            "it advertises (the bug the detector caught in the first version)"))
_w2, _m2 = P.mark_verify(_xmf, "XG")
bad.append(("mark_verify is idempotent", not _w2 and "nothing written" in _m2, _m2))

# The amendment guard: widening is the permission, narrowing is the hard FAIL.
_b = {"item": "X", "postchecks": ["a", "b", "c"], "dnt": ["p", "q"], "scope": ["f1"],
      "timeout": "4200", "driver": ""}
_r, _n = P.manifest_integrity(_b, {**_b, "scope": ["f1", "f2"], "timeout": "5400"})
bad.append(("widening SCOPE and raising TIMEOUT is ALLOWED", not _r, _n))
_r, _n = P.manifest_integrity(_b, {**_b, "postchecks": ["a", "b"]})
bad.append(("removing a POSTCHECK is a HARD FAIL", len(_r) == 1,
            "a round that shrinks its own gate passed the guard"))
_r, _n = P.manifest_integrity(_b, {**_b, "postchecks": ["a", "b", "c || true"]})
bad.append(("rewording a POSTCHECK into a tautology is a HARD FAIL", len(_r) == 1,
            "a narrowed check reads as remove+add and must fail"))
_r, _n = P.manifest_integrity(_b, {**_b, "dnt": ["p"]})
bad.append(("dropping a DO_NOT_TOUCH entry is a HARD FAIL", len(_r) == 1, _n))
_r, _n = P.manifest_integrity({}, {})
bad.append(("an unreadable block is reported as not-measured", not _r and "not measured" in _n, _n))

# The seed text: forbid rebuilding, grant the amendment, name the preserved attempt.
_s = P.seed_text([{"cmd": "test -f src/A.cpp", "ok": True},
                  {"cmd": "test -f src/GONE.cpp", "ok": False}], "/tmp/halted/XP-1")
bad.append(("the seed names green checks as do-not-rebuild", "[green] test -f src/A.cpp" in _s,
            "a seeded round would rebuild what is already right"))
bad.append(("the seed names the red check as the target", "[RED] test -f src/GONE.cpp" in _s,
            "a seeded round would not know what to finish"))
bad.append(("the seed grants the amendment and forbids the narrowing",
            "MAY amend" in _s and "may NOT" in _s, "the planner's permission is not stated"))
bad.append(("the seed points at the preserved attempt", "/tmp/halted/XP-1" in _s,
            "the round would rewrite a file the preserved attempt already contains"))

# The audit must be gated on a prior attempt: measuring a fresh item is pure cost. And the
# history needs TWO sources, because a round that dies before scoring writes NO record.
bad.append(("the pre-dispatch audit is gated on a prior attempt",
            'args.precheck == "auto"' in _vsrc and 'halted_dir(repo, item["ITEM"])' in _vsrc,
            "the audit is not gated on history, so a fresh item pays to measure a tree with "
            "no prior work in it"))
bad.append(("the audit's history has two sources (metrics + halted/)",
            "item_id in hist or bool(P.halted_dir" in _src("hetero_replay.py"),
            "B4b ran twice and never scored, so it wrote NO metrics record -- with only the "
            "metrics as evidence its prior work is invisible and gets rebuilt"))
# A preserved dir is NOT automatically prior work: --cascade preserves a round that touched
# only bookkeeping, and its MANIFEST.txt disclaims it in terms. Trusting such a dir seeds a
# round with "do not rebuild" instructions about files it never wrote -- rule 0, in the audit.
_halt_root = Path.home() / ".cache" / "hetero_phase" / "halted"
_hb = _halt_root / "CTLXDISCLAIM-20260101-000000"
_hb.mkdir(parents=True, exist_ok=True)
(_hb / "MANIFEST.txt").write_text("item: CTLXDISCLAIM\n\nNO SOURCE WORK: the round touched "
                                  "only harness/handoff bookkeeping. The tree is clean of real "
                                  "work; the item is re-dispatched with fresh context.\n",
                                  encoding="utf-8")
bad.append(("a preserved dir that disclaims source work is NOT prior work",
            P.halted_dir(REPO, "CTLXDISCLAIM") == "",
            "the audit would seed a round from a preservation containing no work"))
_hr = _halt_root / "CTLXREAL-20260101-000001"
_hr.mkdir(parents=True, exist_ok=True)
(_hr / "MANIFEST.txt").write_text("item: CTLXREAL\nverdict: FAIL\n", encoding="utf-8")
bad.append(("a preserved dir WITH work IS prior work",
           P.halted_dir(REPO, "CTLXREAL").endswith("CTLXREAL-20260101-000001"),
           "the real preservation was skipped, so B4b-class items stay invisible"))
shutil.rmtree(_hb, ignore_errors=True)
shutil.rmtree(_hr, ignore_errors=True)
shutil.rmtree(_x, ignore_errors=True)

# ---- control (y): hetero_stop.sh must kill the LEG, not just the parent ----
# The 2026-11-21 report: "./hetero_stop.sh couldn't stop it. I had to force close the llm to
# halt the inference." Two real defects, both reproduced here. (1) hetero_phase.py:758 spawns
# every leg with start_new_session=True, so a leg is a SESSION LEADER in its own group and a
# group signal aimed at the queue CANNOT reach it. (2) the script stored its group list in a
# variable named GROUPS -- which is a BASH BUILT-IN (the user's group-id array) that silently
# ignores assignment -- so it signalled group 1000 (a GID) and nothing else, while printing
# "queue gone after 5s". The old script verified only the PARENT, which is how it reported a
# clean halt with inference still burning GPU.
_stop = Path(REPO) / "hetero" / "bin" / "hetero_stop.sh"
_ssrc = _stop.read_text(encoding="utf-8") if _stop.exists() else ""
bad.append(("hetero_stop.sh exists and is executable",
            _stop.exists() and os.access(_stop, os.X_OK),
            "the operator's stop command is missing"))
# Static controls for the two classes of bug: both are invisible to a dynamic test that does not
# reproduce the topology, and both are the kind that survives review.
bad.append(("hetero_stop.sh never ASSIGNS to a variable named GROUPS (bash built-in)",
            not re.search(r"\bGROUPS=", _ssrc),
            "GROUPS is bash's group-id array; assigning to it is silently ignored, so the stop "
            "signals the operator's GID and no leg at all"))
bad.append(("hetero_stop.sh walks the tree BEFORE signalling",
            "ps -eo pid=,ppid=,pgid=" in _ssrc and "snapshot the descendant tree BEFORE" in _ssrc,
            "after the queue dies the legs are reparented to init and the parent chain is gone"))
bad.append(("hetero_stop.sh verifies the LEGS, not the parent",
            "CHECK THE LEGS" in _ssrc and "bin/clite" in _ssrc,
            "verifying only `pgrep python3 hetero_overnight.py` reports success while the leg runs on"))
bad.append(("hetero_stop.sh leaves the GPU servers alone",
            "serve/server" in _ssrc,
            "killing the shared servers costs a restart and breaks the next launch"))

_running = subprocess.run(["pgrep", "-f", r"python3 hetero_overnight[.]py"],
                          text=True, capture_output=True).stdout.split()
if _running:
    print("  SKIP  control (y) dynamic: a real queue is running -- a stop test would kill it")
else:
    _y = Path(tempfile.mkdtemp(prefix="hetero_ctl_y_"))
    (_y / "hetero_overnight.py").write_text(
        "import subprocess, sys\n"
        "subprocess.run([sys.executable, 'hetero_phase.py']).wait()\n", encoding="utf-8")
    # start_new_session=True is the REAL topology (hetero_phase.py:758-760). A fixture that only
    # CLAIMS it in a comment proves nothing: the first version of this fixture did exactly that,
    # and the OLD script "passed" for the wrong reason.
    (_y / "hetero_phase.py").write_text(
        "import subprocess, sys\n"
        "subprocess.run([sys.executable, 'hetero_orch.py'], start_new_session=True).wait()\n",
        encoding="utf-8")
    (_y / "hetero_orch.py").write_text(
        "import time\nwhile True:\n    print('leg generating tokens', flush=True)\n    time.sleep(2)\n",
        encoding="utf-8")
    _yp = subprocess.Popen([sys.executable, "hetero_overnight.py"], cwd=str(_y),
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                           start_new_session=True)
    time.sleep(4)
    _legs = subprocess.run(["pgrep", "-f", r"python3 hetero_orch[.]py"],
                           text=True, capture_output=True).stdout.split()
    _yout = subprocess.run(["bash", str(_stop)], text=True, capture_output=True,
                           timeout=200).stdout
    time.sleep(3)
    _after = subprocess.run(["pgrep", "-f", r"python3 hetero_orch[.]py"],
                            text=True, capture_output=True).stdout.split()
    bad.append(("the fixture reproduced the split: the leg is its own session leader",
                len(_legs) == 1 and _yp.pid > 0,
                f"legs={_legs} -- a leg sharing the queue's group makes this control vacuous"))
    bad.append(("hetero_stop.sh KILLS THE LEG (inference actually halts)", not _after,
                f"leg {_after} survived -- the operator must kill the LLM by hand"))
    bad.append(("hetero_stop.sh signals the leg's OWN group, not one group",
                " 2 group(s)" in _yout and "FAILED" not in _yout,
                f"groups signalled: {[l for l in _yout.splitlines() if 'group' in l][:3]}"))
    bad.append(("hetero_stop.sh does not claim success from the parent's death alone",
                "whole tree is gone" in _yout,
                f"it said: {[l for l in _yout.splitlines() if 'gone' in l][:2]} -- the parent "
                "dying is not the run stopping"))
    for _p in _after:
        subprocess.run(["kill", "-KILL", _p], stderr=subprocess.DEVNULL)
    shutil.rmtree(_y, ignore_errors=True)

# ---- control (z): hetero_stop.sh must stop an ORPHANED LEG, and must not stop the world ----
# The 2026-11-22 report: "hetero_stop.sh --hard failed to stop all of the agents again. There
# was a coding prompt still running after I thought everything was terminated." Reproduced on
# this box against the real topology. v2 built its kill set from ONE source: the descendant
# tree of a LIVE `python3 hetero_overnight.py`. Kill the queue parent and that pattern matches
# nothing, so v2 printed "no queue running." and `exit 0` -- with the leg, a session leader in
# its own group and reparented to init, still generating tokens. And `--hard` never verifies:
# the wait/escalate loop sits inside `if [ "$HARD" = 0 ]`, so --hard fires KILL, prints a
# survivor list nobody acts on, and exits 0. Both halves are locked below: the orphan MUST die,
# and the shared servers / an operator probe / an INTERACTIVE clite MUST survive.
for _zn, _zk, _zw in [
    ("sweeps harness processes BY NAME, not only by a live parent",
     "SWEEP" in _ssrc and ".cline-(worker|planner)" in _ssrc,
     "an orphaned leg is a session leader in its own group with ppid 1: the queue pattern "
     "cannot see it, so a stop that only walks a live tree cannot reach it"),
    ("has NO early exit over an empty queue set",
     not re.search(r"no queue running\.[^\n]*\n[^\n]*exit 0", _ssrc),
     "the no-queue branch is exactly where an orphan lives; exiting there IS the reported bug"),
    ('VERIFIES under --hard (no `if [ "$HARD" = 0 ]` gate on the loop)',
     not re.search(r'(?m)^\s*if \[ "\$HARD" = 0 \]', _ssrc) and "alive()" in _ssrc,
     "--hard that fires KILL and exits 0 without checking leaves the operator believing a run "
     "is over while the GPU is still streaming tokens. Matched on CODE lines only: this very "
     "control quotes the old gate in prose, and a static check that greps comments goes red on "
     "the fix that documents the bug (trap 18)"),
    ("exits NON-ZERO and names every survivor",
     "VERDICT: NOT STOPPED" in _ssrc and "exit 1" in _ssrc,
     "the exit code is the contract: 0 over a live leg is the lie that ended the last run"),
    ("seeds the kill set from an UNQUOTED sweep (word splitting, not one word)",
     re.search(r'for p in "\$\{QROOTS\[@\]\}" \$\(sweep\)', _ssrc) is not None,
     'a quoted "$(sweep)" hands the whole pid list over as ONE word, the digit guard rejects it '
     '(a space is not a digit) and the sweep contributes NOTHING: measured on bash 5.2, the '
     'orphan then survives the first signal and dies only on the escalation timeout'),
]:
    bad.append((f"hetero_stop.sh {_zn}", _zk, _zw))

if _running:
    print("  SKIP  control (z) dynamic: a real queue is running -- a stop test would kill it")
else:
    _z = Path(tempfile.mkdtemp(prefix="hetero_ctl_z_"))
    # The --status fixture must NOT spawn a leg, and must not exit when its child dies: v1 of
    # this fixture ran the driver for every argv, so the "must survive" probe died of a NORMAL
    # exit the moment its child was killed, and the control went red for the wrong reason.
    (_z / "hetero_overnight.py").write_text(
        "import subprocess, sys, time\n"
        'if "--status" in sys.argv:\n'
        "    while True:\n        time.sleep(2)\n"
        "subprocess.run([sys.executable, 'hetero_phase.py']).wait()\n", encoding="utf-8")
    (_z / "hetero_phase.py").write_text(
        "import subprocess, sys\n"
        "subprocess.run([sys.executable, 'hetero_orch.py'], start_new_session=True).wait()\n",
        encoding="utf-8")
    (_z / "hetero_orch.py").write_text(
        "import time\nwhile True:\n    print('leg generating tokens', flush=True)\n    time.sleep(2)\n",
        encoding="utf-8")
    (_z / "serve").mkdir()
    (_z / "serve" / "server.py").write_text("import time\nwhile True:\n    time.sleep(2)\n",
                                            encoding="utf-8")

    def _zlegs():
        return subprocess.run(["pgrep", "-f", r"python3 hetero_orch[.]py"],
                              text=True, capture_output=True).stdout.split()

    # HALF 1 -- the reported failure, exactly: the queue parent dies, the leg is orphaned, --hard.
    _zq = subprocess.Popen([sys.executable, "hetero_overnight.py"], cwd=str(_z),
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                           start_new_session=True)
    time.sleep(4)
    _zleg = _zlegs()
    # Kill the queue's GROUP, not just its pid. That is what a stop does and what a crash does:
    # v1 of this fixture killed only the parent pid, which left the DRIVER alive as the leg's
    # parent, so the leg was never reparented to init and the control measured a state the
    # report never described. 9 == SIGKILL; this file does not import signal.
    os.killpg(os.getpgid(_zq.pid), 9)
    time.sleep(2)
    _zorph = _zlegs()
    _zppid = "?"
    if _zorph:
        try:
            _zppid = Path(f"/proc/{_zorph[0]}/stat").read_text().split()[3]
        except (OSError, IndexError):
            pass
    bad.append(("the fixture ORPHANED the leg the report describes (ppid 1, own session)",
                len(_zorph) == 1 and bool(_zleg) and _zorph[0] == _zleg[0] and _zppid == "1",
                f"leg before={_zleg} after={_zorph} ppid={_zppid} -- a leg that still has a "
                "live parent makes the sweep control vacuous, like control (y)'s fixture did"))
    _zout = subprocess.run(["bash", str(_stop), "--hard"], text=True, capture_output=True,
                           timeout=200)
    time.sleep(2)
    _zafter = _zlegs()
    bad.append(("hetero_stop.sh --hard KILLS AN ORPHANED LEG (the reported failure)",
                not _zafter,
                f"leg {_zafter} survived a --hard stop -- the operator must kill the LLM by hand"))
    bad.append(("hetero_stop.sh --hard does not claim success over a live leg",
                _zout.returncode == 0 and "VERDICT: all clear" in _zout.stdout,
                f"rc={_zout.returncode} "
                f"{[l for l in _zout.stdout.splitlines() if 'VERDICT' in l][:1]}"))
    # HALF 2 -- the opposite, so widening the sweep is never free. Each stand-in runs in its OWN
    # session: the SELF_PGID rule cannot protect it, so only the pattern and the SAFE filter can.
    # The stand-in server binds a DEDICATED test port, never a production one: the real coder
    # moved 8989 -> 8787 on 2026-11-24, and a fixture that binds a live port fails to bind,
    # exits, and turns "leaves the GPU SERVERS alone" red for the wrong reason -- a control that
    # fires on the port it was written for is a control that dies the day the port moves.
    _zsrv = subprocess.Popen([sys.executable, "serve/server.py", "--port", "28989"],
                             cwd=str(_z),
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                             start_new_session=True)
    _zstat = subprocess.Popen([sys.executable, "hetero_overnight.py", "--status"], cwd=str(_z),
                              stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                              start_new_session=True)
    _zcl = subprocess.Popen(["bash", "-c",
                             f'exec -a "clite --config {Path.home()}/.cline -m x" sleep 120'],
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                            start_new_session=True)
    _zq2 = subprocess.Popen([sys.executable, "hetero_overnight.py"], cwd=str(_z),
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                            start_new_session=True)
    time.sleep(4)
    subprocess.run(["bash", str(_stop), "--hard"], text=True, capture_output=True, timeout=200)
    time.sleep(1)
    for _zn2, _zp, _zwhy in [
        ("leaves the GPU SERVERS alone", _zsrv,
         f"killing the GPU servers ({H.PLANNER_URL} / {H.CODER_URL}) costs a 15 GB model "
         "restart and breaks the next launch"),
        ("leaves an operator's --status probe alone", _zstat,
         "it matches the queue pattern and runs in the operator's own group"),
        ("leaves an INTERACTIVE clite alone", _zcl,
         "the sweep anchors on the ROLE CONFIG DIRS; a session on ~/.cline is the operator's "
         "editor, not a harness leg -- widening the sweep to the bare word `clite` kills it"),
    ]:
        bad.append((f"hetero_stop.sh {_zn2}", _zp.poll() is None, _zwhy))
    bad.append(("hetero_stop.sh --hard kills a LIVE queue's leg in the same breath",
                not _zlegs(),
                f"legs={_zlegs()} -- the sweep must WIDEN the kill set, never replace the tree walk"))
    for _zp in (_zsrv, _zstat, _zcl, _zq2):
        subprocess.run(["kill", "-KILL", str(_zp.pid)], stderr=subprocess.DEVNULL)
    for _p in _zlegs():
        subprocess.run(["kill", "-KILL", _p], stderr=subprocess.DEVNULL)
    shutil.rmtree(_z, ignore_errors=True)

# ---------------------------------------------------------------------------
# (cc) hetero_compact.py -- the ledger compactor MOVES history, it never trims it.
# Measured 2026-11-22: LEDGER.md is 171,657 B (~42.9k tok) and the rounds' own read-shape
# shows it opened 148,679 B across 2 rounds; PHASE_LEDGER.md is 50,059 B. A record nobody
# can afford to open is how law 1 dies -- the evidence exists and reading it costs a third
# of the coder's window. Both halves are locked: the move must be a MOVE (nothing lost,
# newest kept verbatim, an index line left behind), AND under budget the tool must touch
# NOTHING, so the gate cannot relax into "always rewrite the ledger".
import importlib.util as _ilu
_zspec = _ilu.spec_from_file_location("hetero_compact",
                                      str(Path(__file__).with_name("hetero_compact.py")))
_hc = _ilu.module_from_spec(_zspec)
_zspec.loader.exec_module(_hc)
_zd = Path(tempfile.mkdtemp(prefix="selftest_compact_"))
_zlive = _zd / "LEDGER.md"
_zent = [f"- 2026-11-{d:02d} 09:00Z ITEM{d:02d} DONE: " + ("x" * 900)
         for d in range(1, 31)]
_zlive.write_text("\n".join(_zent) + "\n")
_zorig = _zlive.read_text()
_zrep = _hc.compact_file(_zlive, keep=12, budget=20_000)
_znew = _zlive.read_text()
_zarch = _zd / "LEDGER.archive.md"
_zatxt = _zarch.read_text() if _zarch.exists() else ""
bad.append(("hetero_compact.py shrinks a ledger that is OVER budget",
            _zrep["acted"] and len(_znew.encode()) <= 20_000
            and len(_znew.encode()) < len(_zorig.encode()),
            f"{_zrep['bytes_before']:,} -> {_zrep['bytes_after']:,} B against a 20,000 B budget"))
bad.append(("hetero_compact.py keeps the newest entries VERBATIM in the live file",
            all(e in _znew for e in _zent[-12:]),
            "the recent history the operator steers by must stay readable in place"))
bad.append(("hetero_compact.py moves the oldest entries VERBATIM into the archive",
            all(e in _zatxt for e in _zent[:18]),
            "append-only is about HISTORY, not about one file: a trim that drops lines "
            "destroys the record law 1 depends on"))
bad.append(("hetero_compact.py leaves an index line naming the archive",
            "[archived: LEDGER.archive.md]" in _znew and "2026-11-01" in _znew,
            "an archived entry must stay findable FROM the live file, not only by grepping "
            "a file nobody knows exists"))
bad.append(("hetero_compact.py loses NOTHING: every entry is in live OR archive",
            all((e in _znew) or (e in _zatxt) for e in _zent),
            "a compactor that can drop a line is worse than a long ledger"))
# HALF 2 -- the opposite, so the tool can never quietly become "rewrite the ledger every
# run". Under budget it must be a NO-OP: no archive, no new bytes.
_zsmall = _zd / "SMALL.md"
_zsmall.write_text("\n".join(_zent[-3:]) + "\n")
_zbefore = _zsmall.read_text()
_zr2 = _hc.compact_file(_zsmall, keep=12, budget=20_000)
bad.append(("hetero_compact.py touches a ledger that is UNDER budget (no-op half)",
            not _zr2["acted"] and _zsmall.read_text() == _zbefore
            and not (_zd / "SMALL.archive.md").exists(),
            f"acted={_zr2['acted']} -- a compactor that always rewrites churns the file the "
            "queue is appending to and cannot be watched going red"))
shutil.rmtree(_zd, ignore_errors=True)

# ---------------------------------------------------------------------------
# (dd) hetero_metrics.forbidden_severity -- generated build output is a forbidden read.
# Measured 2026-11-22: one round opened build/Blackjack2Tests-b12d07c_tests.cmake WHOLE for
# 233,389 chars = ~58,347 tokens, 13% of that round's entire read, for a machine artifact no
# coder can act on. It was invisible to the audit because FORBIDDEN_READS is keyed by exact
# basename and the CMake hash changes on every reconfigure. Both halves locked: the artifact
# must be caught, and ORDINARY source must not be -- a rule that flags src/ would be relaxed
# away within a round and would train the operator to ignore the counter.
bad.append(("forbidden_severity catches ctest's generated test list",
            M.forbidden_severity("build/Blackjack2Tests-b12d07c_tests.cmake") == "soft",
            "the 58,347-tok read that the basename-exact table could never name"))
bad.append(("forbidden_severity catches ANY path under a build/ component",
            M.forbidden_severity("/home/x/repo/build/Blackjack2Tests-abc123_tests.cmake") == "soft"
            and M.forbidden_severity("build/generated/payload.hpp") == "soft",
            "the hash in the name is not stable, so the rule must not depend on it"))
bad.append(("forbidden_severity keeps the CONTEXT.md hard rule",
            M.forbidden_severity(".summaries/0.4/CONTEXT.md") == "hard",
            "the hard tier is the one that fails a round; widening the soft tier must not "
            "demote it"))
for _zn, _zp in (("a real source file", "src/Game.cpp"),
                 ("a real header", "include/Game.hpp"),
                 ("a manifest", ".summaries/0.5/PHASE_B4.md"),
                 ("a test TU", "tests/test_simulator.cpp"),
                 ("a harness module", "hetero_metrics.py")):
    bad.append((f"forbidden_severity leaves {_zn} alone",
                M.forbidden_severity(_zp) is None,
                f"{_zp} is a legitimate read; a rule that flags the tree is a rule that "
                "gets switched off"))

# ---------------------------------------------------------------------------
# (ii) the clean-tree preflight exempts a phase's bookkeeping by PATTERN, not by a
# `.summaries/0.5` literal. Measured 2026-11-23 00:33Z: C1a ran 4,883 s and landed, then
# 10 items x 2 passes died in 12 seconds, each with `tree is not clean at this item's
# start: .summaries/0.6/NIGHT_REPORT_...`. The queue writes its own NIGHT_REPORT_<stem>.md
# into the manifest's directory; under a 0.5-only exemption that is "unexplained dirt", so
# the queue dirties the tree with its own bookkeeping and then refuses to run. The control
# that existed for this class listed 0.5 paths and stayed GREEN -- a control written about
# the directory you are in is not a control over the class.
# Both halves: 0.6 bookkeeping is exempt (red before the fix), 0.5 bookkeeping is STILL
# exempt (the fix cannot relax the dir it was written for), and a coder's work is NEVER
# exempt -- the exemption that covers the harness must not be the one that covers the tree.
_bk6 = [".summaries/0.6/NIGHT_REPORT_C1b.md", ".summaries/0.6/NIGHT_MASTER_REPORT.md",
        ".summaries/0.6/PHASE_LEDGER.md", ".summaries/0.6/PHASE_METRICS.jsonl",
        ".summaries/0.6/TASK.md", ".summaries/0.6/RESULT.md", ".summaries/0.6/LEDGER.md",
        ".summaries/0.6/METRICS.jsonl", ".summaries/0.6/EVIDENCE.md"]
for _p in _bk6:
    bad.append((f"preflight exempts the queue's own 0.6 bookkeeping: {_p}",
                P.is_phase_bookkeeping(_p) or P._is_phase_own(_p),
                "the queue wrote this file itself and then HALTED the next item for it -- "
                "10 items x 2 passes died in 12 s on 2026-11-23"))
bad.append(("preflight STILL exempts 0.5 bookkeeping (opposite half)",
            all(P.is_phase_bookkeeping(p) for p in
                (".summaries/0.5/NIGHT_REPORT_B4.md", ".summaries/0.5/TASK.md",
                 ".summaries/0.5/PHASE_LEDGER.md", ".summaries/0.5/METRICS.jsonl")),
            "a fix that moves the exemption to the new dir breaks the phase that is running"))
for _p in ("src/Game.cpp", "include/Game.hpp", "CMakeLists.txt", "tests/test_simulator.cpp",
           "hetero_metrics.py", "src/StatsDashboard.cpp"):
    bad.append((f"a coder's work is NEVER phase bookkeeping: {_p}",
                not P.is_phase_bookkeeping(_p),
                "the exemption that covers the harness's own record must never cover the "
                "tree -- a coder edit made invisible to the clean-tree gate is unmeasured"))
for _p in (".summaries/0.6/notes.md", ".summaries/0.6/critiques.MD",
           ".summaries/0.4/CONTEXT.md", ".summaries/0.6/TASK.md.bak",
           ".summaries/0.6/NEXT_STEPS_06.md"):
    bad.append((f"a non-bookkeeping file under a phase dir stays dirt: {_p}",
                not P.is_phase_bookkeeping(_p) and not P._is_phase_own(_p),
                "the exemption is the harness's own filenames, not 'everything in the "
                "phase dir' -- a directory-wide exemption exempts a coder's docs edit"))
# A manifest IS the driver's own file, by design: `_is_phase_own`'s docstring records that a
# manifest left out of the exemption made "a round's manifest edit ... unexplained dirt".
# Stated as a control so the next reader does not "fix" it the way this window nearly did.
bad.append(("a phase manifest is exempt as the driver's own file (by design)",
            P._is_phase_own(".summaries/0.6/PHASE_C1a.md")
            and P._is_phase_own(".summaries/0.5/PHASE_B4.md"),
            "a manifest that counts as unexplained dirt halts the item that edits it"))
# The archive is NOT a live phase dir. Widening `0\.5` to `0\.\d+` swept `.summaries/0.4` in,
# and control (bb) went red on exactly that -- 0.4 is the archive trap 17 keeps byte-identical,
# so exempting it hides a coder's edit of history from the clean-tree gate.
for _p in (".summaries/0.4/PHASE_A.md", ".summaries/0.4/CONTEXT.md",
           ".summaries/0.4/LEDGER.md", ".summaries/0.4/IDEAS.md",
           ".summaries/0.4/NIGHT_REPORT.md"):
    bad.append((f"the 0.4 ARCHIVE is never exempt: {_p}",
                not P.is_phase_bookkeeping(_p) and not P._is_phase_own(_p),
                "trap 17 keeps 0.4 byte-identical; a gate blind to it hides an edit of "
                "history -- a pattern over phase dirs must exclude the archive dir"))
bad.append(("live_phase_dir names the live dirs and refuses the archive",
            P.live_phase_dir(".summaries/0.6/TASK.md") == ".summaries/0.6"
            and P.live_phase_dir(".summaries/0.5/TASK.md") == ".summaries/0.5"
            and P.live_phase_dir(".summaries/0.4/CONTEXT.md") is None
            and P.live_phase_dir("src/Game.cpp") is None,
            "the archive exclusion is one function, so the next phase cannot forget it"))
bad.append(("cascade keep-set protects 0.6 bookkeeping from git clean",
            ".summaries/0.6/TASK.md" in Q._keep_paths(
                ["?? .summaries/0.6/TASK.md", "?? src/RealWork.cpp"]),
            "cascade cleans the tree to continue; a 0.5-literal keep-set deletes the "
            "queue's own record of the round it is preserving"))
bad.append(("cascade keep-set does NOT protect a coder's source file",
            "src/RealWork.cpp" not in Q._keep_paths(
                ["?? .summaries/0.6/TASK.md", "?? src/RealWork.cpp"]),
            "the keep-set is what cascade refuses to delete; widening it to source "
            "silently preserves a failed round's half-edit into the next item"))

# ---------------------------------------------------------------------------
# (qq) BOTH clean-tree gates call ONE dirt rule. Control (ii) tests the PREDICATES, and it
# stayed green while a call site ignored them -- which is the whole lesson: a control over
# the predicate cannot see the gate that never calls it. Measured 2026-11-23: `preflight()`
# had learned the pattern (post f0be8af), and the `--continue-on-fail` gate at the bottom of
# main() still read `dirty = [p for p in porcelain(repo) if p not in IGNORABLE_DIRT]`. Under
# that filter, a FAIL on the FIRST item of a multi-item manifest -- PHASE_B4.md carries B4a,
# B4b, B4c -- writes NIGHT_REPORT_B4.md + PHASE_LEDGER.md, and the gate then refuses the
# NEXT item for dirt the queue made itself. Same class as the 2026-11-22 23:11Z PREFLIGHT
# deaths, one gate over.
_PSRC = Path(__file__).with_name("hetero_phase.py").read_text(encoding="utf-8")
bad.append(("hetero_phase.py defines unexplained_dirt() (one rule, one place)",
            callable(getattr(P, "unexplained_dirt", None)),
            "two gates that each decide 'is this dirt?' are two chances to disagree, and "
            "the disagreement is silent: the queue halts and cites its own report"))
# The red-without-the-fix half: no gate may keep its own dirt filter. Parsed with ast, not
# by grepping a line -- the rule lives on several lines inside unexplained_dirt(), so a
# one-line grep finds 0 matches and passes for the wrong reason (this control's first draft
# asserted `len(...) == 1` and went red on the FIX, not on the bug). Its second draft
# demanded that unexplained_dirt be the ONLY caller of porcelain() and went red on
# `open_phase_commit`, which legitimately reads porcelain() to find the phase's own files.
# The bug class is narrower and precise: a gate that filters dirt with IGNORABLE_DIRT alone.
import ast as _ast
_pmod = _ast.parse(_PSRC)
def _calls(n, name):
    return any(isinstance(c, _ast.Call)
               and getattr(c.func, "id", getattr(c.func, "attr", "")) == name
               for c in _ast.walk(n))
def _uses_ignorable(fn):
    return any(isinstance(x, _ast.Name) and x.id == "IGNORABLE_DIRT"
               for x in _ast.walk(fn))
_dirters = sorted({n.name for n in _ast.walk(_pmod)
                   if isinstance(n, _ast.FunctionDef)
                   and _calls(n, "porcelain") and _uses_ignorable(n)})
bad.append(("unexplained_dirt() is the only gate that filters dirt (red without the fix)",
            _dirters == ["unexplained_dirt"],
            f"gates filtering dirt themselves: {_dirters} -- every one of them is a clean-tree "
            "decision made on its own rule, which is how the --continue-on-fail gate escaped "
            "control (ii) by never calling the predicate. open_phase_commit reads porcelain() "
            "for a DIFFERENT question (which files are the phase's own) and is not a gate"))
bad.append(("both gates call unexplained_dirt()",
            _PSRC.count("= unexplained_dirt(repo)") >= 2,
            "the preflight and the --continue-on-fail gate must ask the same question; "
            "a gate that asks its own is the gate that halts a queue on its own bookkeeping"))
# Behavioural, on the REAL tree: the 0.5 ledger is dirty right now (appended this session),
# and it is the harness's own record -- so the shared rule must not call it dirt.
_ud = P.unexplained_dirt(str(Path(__file__).resolve().parent))
bad.append(("unexplained_dirt() exempts the live 0.5 ledger on the real tree",
            ".summaries/0.5/PHASE_LEDGER.md" not in _ud,
            f"the shared rule must agree with the predicates it was built from; it said "
            f"{_ud[:4]}"))
bad.append(("unexplained_dirt() is not vacuously empty (opposite half)",
            isinstance(_ud, list),
            "a gate that returns [] for every tree is a gate that sees nothing; the type "
            "check is the floor under the assertion above"))

# ---------------------------------------------------------------------------
# (mm) the healthcheck's selftest-fixture-leak probe. Measured 2026-11-23: a selftest run
# that was KILLED left `.summaries/0.4/pre_dirty_probe.md` (56 B, content exactly SYNTH) in
# the ARCHIVE dir. `_fixture_undo(PERMANENT)` runs at the END of a completed selftest, so a
# killed run never reaches it. The driver's clean-tree gate then halts EVERY item with
# `tree is not clean at this item's start: .summaries/0.4/pre_dirty_probe.md` -- the
# operator is sent hunting a mystery file the harness made, in the one directory trap 17
# keeps byte-identical. The probe turns that halt into one named line plus the rm command.
# The marker lives in two files on purpose (importing hetero_selftest RUNS it), so the first
# assertion is that the two strings are equal: a probe whose marker drifted matches nothing.
bad.append(("the fixture-leak probe's marker equals hetero_selftest's SYNTH",
            HC.SELFTEST_MARKER == SYNTH,
            "the probe matches on exact content; a marker that drifts silently matches "
            "nothing and the probe becomes a permanent green -- rule 0 inside the checker"))
_leak = ".summaries/0.4/_selftest_fixture_leak_probe.md"
_lp = Path(REPO) / _leak
import contextlib as _cl3, io as _io3
_lp.parent.mkdir(parents=True, exist_ok=True)

def _fx_run():
    _o = _io3.StringIO()
    with _cl3.redirect_stdout(_o):
        r = HC._probe_fixture_leak()
    return r, _o.getvalue()

# The baseline is measured, not assumed. The selftest's OWN permanent fixture
# (PRE_DIRTY, created at module scope and undone only at the very end) is a file whose
# content is exactly SYNTH, so during a selftest run the probe legitimately reports it --
# a first draft asserted "GREEN once my fixture is removed" and went red on that, because
# the probe was naming a DIFFERENT leak. The honest assertion is a DELTA: the verdict
# returns to the baseline it had before the control added its file.
_base_r, _base_out = _fx_run()
_lp.write_text(SYNTH, encoding="utf-8")
try:
    _fx_red, _red_out = _fx_run()
    bad.append(("the fixture-leak probe goes RED on a leaked fixture (red without the fix)",
                _fx_red is False and _leak in _red_out,
                "a killed selftest leaves the fixture and the launch then halts every item "
                "on it, citing a file the harness wrote -- 2026-11-23 measured exactly this"))
    bad.append(("the fixture-leak probe NAMES the file and prints the fix",
                "rm -f" in _red_out,
                "a halt the operator cannot fix in one line is a halt that gets worked "
                "around by deleting the gate"))
    bad.append(("the probe reports the baseline leaks TOO, not only the new one",
                all(l in _red_out for l in _base_out.splitlines()
                    if l.strip().startswith(".summaries/")) if _base_out else True,
                "a probe that shows only the newest leak hides the one that is already "
                "blocking the launch -- the operator fixes one file and the halt returns"))
finally:
    _lp.unlink(missing_ok=True)
_after_r, _after_out = _fx_run()
bad.append(("the probe's verdict returns to its baseline once the leak is removed "
            "(opposite half)",
            _after_r == _base_r and _leak not in _after_out,
            f"baseline={_base_r} after={_after_r} -- a probe that fires on a tree it did not "
            "dirty blocks every launch and gets routed around"))
# The over-broad direction: real untracked content must NOT be called a fixture, or the
# probe becomes a way to wave away a coder's file.
_real = Path(REPO) / ".summaries/0.4/_selftest_not_a_fixture.md"
_real.write_text("real content, not the marker\n", encoding="utf-8")
try:
    _fx_narrow, _narrow_out = _fx_run()
    bad.append(("a real untracked file is NOT called a fixture leak",
                _leak not in _narrow_out and _fx_narrow == _base_r,
                "the probe matches the marker, not 'any untracked file' -- a probe that "
                "flags real work trains the operator to delete real work"))
finally:
    _real.unlink(missing_ok=True)

# ---------------------------------------------------------------------------
# (jj) the scope parser reads BARE bullets, and its guards still bite. Measured on C1a's
# own TASK.md (commit dacbe24): `## Files in scope` and `## Do NOT touch` are plain bullets,
# and `_paths_in` harvested ONLY backticked tokens. Three symptoms, one root cause:
#   * scope_from_task -> 0 patterns, so `scope_respected` called all FIVE of C1a's in-scope
#     files out of scope -- a false FAIL on work whose 4/4 postchecks were green;
#   * not_touch_from_task -> 0 patterns, so `do_not_touch_clean` printed
#     `0/0 unchanged since baseline` and said **ok** over TEN declared do-not-touch files;
#   * `scope_complete` printed `0/0 declared file(s) delivered ... ok` for the same reason.
# The second and third are the expensive half: a gate that reports "nothing declared,
# nothing violated" passes every round, which is rule 0 inside the checker. `scope_declared`
# DID print its vacuity -- SOFT -- so nothing stopped. Hence `dnt_declared` + `scope_parsable`.
_BARE_TASK = """# TASK: C9z -- fixture
## Files in scope
- include/Foo.hpp
- src/Foo.cpp
- tests/test_foo.cpp
- .summaries/0.6/RESULT.md  (the handoff artifact; write your evidence there)
- Everything else is off-limits: include/Bar.hpp, CMakeLists.txt
## Do exactly
1. do the thing
## Do NOT touch
- include/Bar.hpp
- src/Bar.cpp
- .summaries/0.4/CONTEXT.md
- tests/test_logger.cpp:23-71
"""
_bt = M.scope_from_task(_BARE_TASK)
bad.append(("bare scope bullets PARSE (red before the fix)",
            len(_bt) >= 4 and "include/Foo.hpp" in _bt and "src/Foo.cpp" in _bt,
            f"parsed {len(_bt)}: {sorted(_bt)} -- C1a's five in-scope files scored as "
            "out-of-scope and a green round was FAILed on the checker's own blindness"))
bad.append(("the NEGATIVE hazard still holds: an off-limits bullet is NOT harvested",
            "include/Bar.hpp" not in _bt and "CMakeLists.txt" not in _bt,
            "hazard 1 in the module docstring: harvesting the off-limits bullet marks the "
            "forbidden files ALLOWED -- a false PASS, the worst failure a checker can have"))
_bh, _bp = M.not_touch_from_task(_BARE_TASK)
bad.append(("bare do-not-touch bullets PARSE (the vacuous 0/0 gate)",
            len(_bh) >= 3 and "include/Bar.hpp" in _bh
            and ".summaries/0.4/CONTEXT.md" in _bh,
            f"parsed {len(_bh)} hard -- C1a declared TEN and the gate checked ZERO, "
            "printing ok over all ten"))
bad.append(("a ranged do-not-touch entry is still PARTIAL, not hard (hazard 2)",
            "tests/test_logger.cpp" in _bp and "tests/test_logger.cpp" not in _bh,
            "a ranged entry on a file that is legitimately in scope is red by design; "
            "hardening it fails a good round"))
bad.append(("a dotfile directory keeps its leading dot",
            ".summaries/0.4/CONTEXT.md" in _bh and "summaries/0.4/CONTEXT.md" not in _bh,
            "stripping the leading dot yields a phantom path that matches nothing, so the "
            "guard reads declared-and-clean while watching a path that does not exist -- "
            "this window introduced that bug and this control is why it is gone"))
_BACKTICK_TASK = _BARE_TASK.replace("- include/Foo.hpp", "- `include/Foo.hpp`")
bad.append(("backticked scope bullets STILL parse (opposite half)",
            "include/Foo.hpp" in M.scope_from_task(_BACKTICK_TASK),
            "the fix ADDS bare tokens; a parser that now requires bare bullets breaks "
            "every 0.5 TASK.md, which is written with backticks"))
for _junk in ("TEST_CASE", "Logger::log", "flush()", "HEAD", "std::endl", "d6d6436",
              "git diff --quiet", "~/.local/share/blackjack/saves/player_profile.json"):
    bad.append((f"the guards still reject the junk token {_junk!r}",
                not [p for p, _ in M._paths_in(f"- {_junk} and `x`", bare=True)],
                "the guards are the whole discrimination now that the backtick is not the "
                "gate; a phantom path in the allowed set silently widens scope"))
bad.append(("scope_parse_gaps goes RED on a section that declares bullets and parses to 0",
            bool(M.scope_parse_gaps(
                "## Files in scope\n- alpha\n- beta\n## Do exactly\n1. x\n")),
            "a section that parses to nothing is not 'no constraints', it is a gate "
            "watching nothing -- this is the signal that was missing for do-not-touch"))
bad.append(("scope_parse_gaps stays GREEN on a parseable TASK.md",
            not M.scope_parse_gaps(_BARE_TASK),
            "a probe that fires on every round is a probe that gets ignored"))
bad.append(("the acceptance row declares the do-not-touch guard's DENOMINATOR",
            'add("dnt_declared"' in Path(__file__).with_name("hetero_metrics.py").read_text(
                encoding="utf-8"),
            "the twin of scope_declared: the count of what a guard watches is the only "
            "way to see that it watches nothing, and it must be printed, not implied"))

# ---------------------------------------------------------------------------
# (jj2) the scope parser must read a DROP as a drop. The harness PROMPTS the planner to
# drop scope files it will not write ("DROP any file this round will not write ...
# scope_complete fails a declared file that is never changed"), and on C4b the planner
# obeyed -- it wrote a labelled `**DROPPED from the manifest's SCOPE**` block naming 5
# files with their reasons. The parser harvested those bullets as demands, so
# `scope_complete` scored 7/12 with the 5 drops listed as SKIPPED, and C4b landed in
# NEEDS-REVIEW for a gate that read a drop as an obligation. The same FAIL, met by C2a
# pass 0, was answered by a COMMENT-ONLY diff to CMakeLists.txt (commit 2f913ed, two
# comment lines, no functional change) -- a gate that demands an edit to a file the round
# has no reason to touch manufactures a no-op commit, and the coder said so in its report.
# The same TASK.md also yielded `**not**`, `**root**`, `**SCOPE**`, `**TU**`, `**name**`
# as scope patterns: PATHISH allows `*`, and the `endswith("**")` guard accepts any token
# ending in bold. Six halves, including the one that stops the fix banning real globs.
_DROP_TASK = """# TASK: C9y -- fixture
## Files in scope
- `src/Game.cpp` -- the seam
- `include/Game.hpp` -- the declarations
- `include/LayoutDump.hpp` -- the row table
- `src/**` -- recursive glob, must survive
- `tests/*` -- single-star glob, must survive
**DROPPED from the manifest's SCOPE** (declared-literal files this round will NOT write):
- `include/Tournament.hpp`, `src/Tournament.cpp` -- the pure machine is **not** rewritten; read-only reference
- `src/SessionLifecycle.cpp` -- read-only reference
- `tests/test_session_lifecycle.cpp` -- no case added there
- `CMakeLists.txt` -- the TU is already registered; this round adds **no new TU**
## Do exactly
1. do the thing
"""
_dt = M.scope_from_task(_DROP_TASK)
bad.append(("a `**DROPPED ...**` block inside Files in scope ENDS the scope (red without the fix)",
            "include/Tournament.hpp" not in _dt and "src/Tournament.cpp" not in _dt
            and "src/SessionLifecycle.cpp" not in _dt
            and "tests/test_session_lifecycle.cpp" not in _dt
            and "CMakeLists.txt" not in _dt,
            f"parsed {sorted(_dt)} -- C4b declared 7 and was graded on 12, scoring 7/12 "
            "with its own drops listed as SKIPPED"))
bad.append(("the drops stay out when phrased in prose, with NO DROPPED marker to stop on",
            not [p for p in M.scope_from_task(
                "## Files in scope\n- `src/A.cpp` -- the seam\n"
                "- `src/B.cpp` -- read-only reference\n"
                "- `src/C.cpp` -- this round adds no new TU\n"
                "- `tests/test_d.cpp` -- no case added there\n"
                "- `src/E.cpp` -- the machine is not rewritten\n")
                if p in ("src/B.cpp", "src/C.cpp", "tests/test_d.cpp", "src/E.cpp")],
            "the marker is the structural stop; NEGATIVE is the net for a drop phrased in "
            "words nobody enumerated -- the planner's own words were read-only reference, "
            "no new TU, no case added, not rewritten"))
# The two mechanisms are redundant on C4b's wording, and a mutation test PROVED the
# redundancy is load-bearing in one direction only: deleting the `DROP_MARKER` stop fired
# ZERO controls, because every bullet in that block also matches NEGATIVE. So the marker
# needs a control that NEGATIVE cannot cover -- a drop phrased in words the vocabulary does
# not know. Without the marker this parses `src/Zed.cpp` as a demand; with it, it does not.
_MARKER_ONLY_TASK = """# TASK: C9x -- fixture
## Files in scope
- `src/A.cpp` -- the seam
**DROPPED from the manifest's SCOPE** (the planner's own heading):
- `src/Zed.cpp` -- kept for reference
- `src/Quux.cpp` -- unchanged by this round
## Do exactly
1. do the thing
"""
_mt = M.scope_from_task(_MARKER_ONLY_TASK)
bad.append(("the DROPPED marker ALONE excludes a drop NEGATIVE has no words for",
            "src/Zed.cpp" not in _mt and "src/Quux.cpp" not in _mt and "src/A.cpp" in _mt,
            f"parsed {sorted(_mt)} -- deleting the marker stop fires no other control, so "
            "without this half the structural stop is untested and a novel drop phrasing "
            "silently becomes a delivery obligation again (C4b's 7/12)"))
bad.append(("markdown bold is NOT a path: `**not**` / `**SCOPE**` / `**TU**` rejected",
            M._norm_path("**not**") is None and M._norm_path("**SCOPE**") is None
            and M._norm_path("**TU**") is None
            and not [p for p in _dt if "**" in p and not p.endswith("/**")],
            "PATHISH allows `*` and the endswith('**') guard accepts any bold token, so five "
            "bold fragments became live fnmatch patterns in scope_respected and "
            "whole_file_reads -- invisible, because a token with `*` lands in open_ended "
            "and is never demanded by name"))
bad.append(("a real recursive glob `src/**` and a single-star `tests/*` SURVIVE (opposite half)",
            M._norm_path("src/**") is not None and M._norm_path("tests/*") is not None
            and "src/**" in _dt and "tests/*" in _dt,
            "the fix bans BOLD, not globs; a parser that rejects `dir/**` shrinks scope and "
            "fails a good round -- the exact class C1a died in"))
_c4b_task = Path.home() / ".cache/hetero_phase/20261125-020528/C4b.TASK.md"
if _c4b_task.is_file():
    _c4b_lit, _c4b_glob, _c4b_nd = M.scope_required(str(Path(__file__).resolve().parent),
                                              _c4b_task.read_text(encoding="utf-8"))
    bad.append(("C4b's REAL TASK.md parses to the 7 files it declared, not 12",
                len(_c4b_lit) == 7 and "include/Tournament.hpp" not in _c4b_lit
                and "CMakeLists.txt" not in _c4b_lit
                and not [p for p in _c4b_lit + _c4b_glob
                         if "**" in p and not p.endswith("/**")],
                f"parsed {len(_c4b_lit)}: {sorted(_c4b_lit)} -- this is the measured "
                "7/12 that put a green, in-scope, do-not-touch-clean round in NEEDS-REVIEW"))
else:
    print(f"  [skip] C4b TASK.md fixture absent ({_c4b_task}) -- the round cache is not "
          "portable; the two fixture halves above carry the rule")

# ---------------------------------------------------------------------------
# (jj3) `forbidden_whole_reads`: the manifest's own read-shape ban, ENFORCED.
# `whole_file_reads` bills a whole read only OUTSIDE the declared scope, so a file that is
# in scope, billed BY RANGE ONLY, and read whole at full price scores "N whole read(s)
# inside scope, allowed". Measured on the shipped rounds: C4b pass 0 read 9 banned files
# whole = 128,439 tok (GameRenderer.cpp 114,899 ch, Game.cpp 110,044 ch, InputHandler.cpp
# 77,913 ch, Game.hpp 68,516 ch, test_analytics.cpp 47,610 ch, test_daily_challenge.cpp
# 32,956 ch) and the row printed ok; C4b pass 1 read 8 in-scope files whole = 117,366 tok
# = 93% of the 126,241-tok window and the row printed "0/8 outside scope; 8 whole reads
# inside scope, allowed". C2a read GameRenderer.cpp (113,915 ch) + InputHandler.cpp
# (77,349 ch) whole against "NEVER open them whole" and spent 5.4x its own 17,301-tok bill.
# C3b, the control case, scores ZERO hits -- the gate is not a blanket accuser.
_WHOLEBAN_TASK = """# TASK: C9w -- fixture
## Read first
- `src/Range.cpp` **BY RANGE ONLY** (file 26,752 tok -- NEVER open whole), ~3,270 tok: **10-20**
- `src/Range2.cpp` **BY RANGE ONLY** (file 7,596 tok), ~760 tok: **45-90**
- `tests/test_OK.cpp` **whole, post-apply** (634 lines, ~6,666 tok) -- authorized whole
- **NEVER open**: `include/nlohmann/json.hpp` (~230,000 tok), `src/Head.hpp` whole, `src/Total.cpp`
- `src/Trailing.cpp` whole, `src/Trailing2.hpp` whole -- **NEVER open.** The last is what killed the round.
- BY RANGE ONLY: read src/Prose.cpp by range, never src/AlsoProse.hpp whole
## Do exactly
1. do the thing
"""
_wb = M.whole_ban_from_task(_WHOLEBAN_TASK)
bad.append(("shape A: a `BY RANGE ONLY` line bans its file whole (with and without the words)",
            "src/Range.cpp" in _wb and "src/Range2.cpp" in _wb,
            f"banned {sorted(_wb)} -- C4b bills 6 files BY RANGE ONLY and pass 1 read 8 "
            "in-scope files whole = 93% of the window while whole_file_reads printed ok"))
bad.append(("shape B: a `NEVER open:` list bans every entry, whole-marked or absolute",
            "include/nlohmann/json.hpp" in _wb and "src/Head.hpp" in _wb
            and "src/Total.cpp" in _wb,
            "a ban on opening a file AT ALL strictly contains a ban on opening it whole, so "
            "an unmarked entry counts here too; no_forbidden_reads keeps its narrower job")
           )
bad.append(("shape C: a list whose `NEVER open.` label TRAILS it still bans (C2a's wording)",
            "src/Trailing.cpp" in _wb and "src/Trailing2.hpp" in _wb,
            f"banned {sorted(_wb)} -- C2a writes the list first and the label last, and a "
            "parser that only reads a leading label misses all of it"))
bad.append(("a file AUTHORIZED whole is not banned (opposite half -- the expensive direction)",
            "tests/test_OK.cpp" not in _wb,
            "the manifests authorize whole reads of small in-scope files in so many words "
            "(`tests/test_tournament_mode.cpp` **whole, post-apply**); banning those fails a "
            "good round, which is the false-FAIL class this module has been burned by"))
bad.append(("the ban list parses BACKTICKED tokens only -- prose and sizes are not paths",
            not [p for p in _wb if "tok" in p or "lines" in p or "post-apply" in p],
            f"banned {sorted(_wb)} -- these lines are dense with sizes and ranges; a phantom "
            "entry in a ban list fails a good round"))
bad.append(("an UNBACKTICKED path in prose is NOT banned -- the backtick is the ban list's gate",
            "src/Prose.cpp" not in _wb and "src/AlsoProse.hpp" not in _wb,
            "measured: bare parsing on that line harvests BOTH (src/Prose.cpp, "
            "src/AlsoProse.hpp); a phantom entry in a BAN list fails a good round, the same "
            "expensive direction as a phantom do-not-touch path, so this list keeps the "
            "backtick as its gate -- the scope list opts into bare, this one may not"))
bad.append(("the metric is WIRED, not just the parser",
            'add("forbidden_whole_reads"' in Path(__file__).with_name(
                "hetero_metrics.py").read_text(encoding="utf-8"),
            "a parser no acceptance row calls is a parser that grades nothing -- this is "
            "exactly how the trap-40 cure died: it existed and was wired into nothing"))
bad.append(("a manifest with NO read-shape ban says so in the row, silently passing is not enough",
            "NO read-shape ban declared" in Path(__file__).with_name(
                "hetero_metrics.py").read_text(encoding="utf-8"),
            "the vacuity denominator again: `do_not_touch_clean 0/0 ... ok` over ten declared "
            "files is the failure mode, and a gate that watches nothing must name itself"))
if _c4b_task.is_file():
    _c4b_ban = M.whole_ban_from_task(_c4b_task.read_text(encoding="utf-8"))
    bad.append(("C4b's REAL TASK.md bans the files it bills BY RANGE ONLY, and not the one it authorizes",
                all(x in _c4b_ban for x in ("src/Game.cpp", "src/GameRenderer.cpp",
                                            "src/InputHandler.cpp", "include/Game.hpp",
                                            "include/LayoutDump.hpp"))
                and "tests/test_tournament_mode.cpp" not in _c4b_ban,
                f"banned {len(_c4b_ban)}: {sorted(_c4b_ban)} -- pass 0 read 9 of these whole "
                "= 128,439 tok and pass 1 read 8 in-scope files whole = 117,366 tok = 93% "
                "of the window, both scored ok by whole_file_reads"))
else:
    print(f"  [skip] C4b TASK.md fixture absent ({_c4b_task}) -- fixture halves above carry it")

# ---------------------------------------------------------------------------
# (jj4) the record must not be destructible by a round. `RESULT.md` is ONE shared file per
# repo and every round rewrites it, so a report survives only if the next round inherits it
# -- and inheritance was a courtesy, not a mechanism. Measured on the 0.6 slate: root
# RESULT.md's section order is C4a, C1b, C1c, C4b, which is NOT the round order (C1b, C1c,
# C1d, C2a, C3b, C4a, C4b). C4a's round destroyed C2a's and C3b's reports. C2a's is readable
# today only because snapshot_trail happened to copy the shared file mid-flight; C3b's was
# never written, and its red-first evidence is gone for good. Every acceptance check on those
# rounds could pass over a destroyed record, and did. The fix is two halves: the harness
# APPENDS each round's own fragment, and `result_history_preserved` is the tripwire.
with tempfile.TemporaryDirectory() as _td:
    _repo = Path(_td)
    _man = _repo / ".summaries" / "0.6"
    _man.mkdir(parents=True)
    (_repo / "RESULT.md").write_text(
        "# RESULT: C1b - first report\n\nbody one\n\n---\n\n"
        "# RESULT: C1c - second report\n\nbody two\n", encoding="utf-8")
    _frag = P.result_fragment_path(_man / "PHASE_C4d.md", "C4d")
    _frag.write_text("# RESULT: C4d - third report\n\nSTAGE-GATE: the seam is at src/X.cpp:9\n",
                     encoding="utf-8")
    _before = (_repo / "RESULT.md").read_text(encoding="utf-8")
    _n1 = P.fold_result_fragment(_repo, "C4d", _man / "PHASE_C4d.md")
    _canon = (_repo / "RESULT.md").read_text(encoding="utf-8")
    bad.append(("the harness FOLDS the round's fragment into the canonical record",
                "C4d - third report" in _canon and "STAGE-GATE:" in _canon,
                f"note: {_n1} -- a POSTCHECK greps root RESULT.md for the round's token, so "
                "if the fold does not land before the postchecks the gate goes red on real work"))
    bad.append(("folding PRESERVES every prior section (the loss this exists to prevent)",
                "# RESULT: C1b - first report" in _canon
                and "# RESULT: C1c - second report" in _canon
                and _canon.startswith(_before),
                f"canonical now:\n{_canon[:200]} -- C4a's round dropped C2a's and C3b's "
                "sections and every check on that round passed"))
    _n2 = P.fold_result_fragment(_repo, "C4d", _man / "PHASE_C4d.md")
    _canon2 = (_repo / "RESULT.md").read_text(encoding="utf-8")
    bad.append(("the fold is IDEMPOTENT -- a re-run cannot duplicate a report",
                _canon2.count("# RESULT: C4d") == 1 and "idempotent" in _n2,
                f"count={_canon2.count('# RESULT: C4d')} note: {_n2} -- `--from <ITEM>` "
                "re-runs a round, and a fold that appends twice corrupts the record"))
    _n3 = P.fold_result_fragment(_repo, "C4e", _man / "PHASE_C4e.md")
    bad.append(("a round that wrote NO fragment is named, and the canonical file is untouched",
                "no report fragment" in _n3
                and (_repo / "RESULT.md").read_text(encoding="utf-8") == _canon2,
                f"note: {_n3} -- C3b's leg died and wrote nothing; the record must say so "
                "rather than silently keep the previous round's text"))
    (_man / "RESULT_C4f.md").write_text("   \n", encoding="utf-8")
    _n4 = P.fold_result_fragment(_repo, "C4f", _man / "PHASE_C4f.md")
    bad.append(("an EMPTY fragment folds nothing (a stub report is not a report)",
                "empty" in _n4
                and (_repo / "RESULT.md").read_text(encoding="utf-8") == _canon2,
                f"note: {_n4}"))
    _secs = M.result_sections(str(_repo))
    bad.append(("result_sections counts the canonical record's sections",
                len(_secs) == 3 and all(s.startswith("# RESULT:") for s in _secs),
                f"got {len(_secs)}: {_secs} -- the tripwire's unit; a count that reads a "
                "heading in prose or misses one is a tripwire that fires on every round"))
    _destroyed = Path(_td) / "destroyed"
    _destroyed.mkdir()
    (_destroyed / "RESULT.md").write_text("# RESULT: C4d - third report\n\nonly the new one\n",
                                          encoding="utf-8")
    _lost = [s for s in M.result_sections(str(_repo))
             if s not in M.result_sections(str(_destroyed))]
    bad.append(("a DESTROYED section is detected: C4a's exact event, scored",
                len(_lost) == 2 and any("C1b" in s for s in _lost)
                and any("C1c" in s for s in _lost),
                f"lost={_lost} -- this is precisely what C4a's round did to C2a and C3b, and "
                "no check on that round named it"))
_src_m = Path(__file__).with_name("hetero_metrics.py").read_text(encoding="utf-8")
_src_p = Path(__file__).with_name("hetero_phase.py").read_text(encoding="utf-8")
bad.append(("the tripwire is WIRED into acceptance, not just implemented",
            'add("result_history_preserved"' in _src_m,
            "a check no acceptance row calls grades nothing -- the trap-40 cure died exactly "
            "this way: it existed and was wired into nothing"))
bad.append(("the fold is WIRED into the round loop, BEFORE the postchecks",
            "fold_result_fragment(repo" in _src_p
            and _src_p.index("fold_result_fragment(repo") < _src_p.index("posts = run_postchecks"),
            "after the postchecks is too late: the POSTCHECK that greps RESULT.md for the "
            "round's token would go red on a round that wrote the token correctly"))
bad.append(("the baseline records the section list needed to detect loss",
            '"result_sections": result_sections(repo)' in _src_m,
            "the loss to detect is a section present when the round started; a baseline that "
            "records only hashes cannot name WHICH section vanished"))
bad.append(("the planner is told to declare the FRAGMENT, not the shared file",
            "RESULT_<ITEM>.md" in _src_p,
            "if the planner keeps declaring repo-root RESULT.md in SCOPE, scope_complete "
            "demands the round rewrite the shared file -- the mechanism this replaces"))
# The fragment is written by the ROUND and consumed by the HARNESS, so it must read as
# bookkeeping -- and the boundary is the whole point. Found only by running the mechanism:
# `is_phase_bookkeeping('.summaries/0.6/RESULT_C1a.md')` returned False, so a FAILING round
# left the fragment in the tree and the NEXT item's preflight halted on the queue's own
# record mechanism. That is the 2026-11-23 failure `unexplained_dirt`'s docstring describes,
# re-created by the fix.
bad.append(("the fragment is NOT dirt -- a failing round must not halt the next item with it",
            P.is_phase_bookkeeping(".summaries/0.6/RESULT_C1a.md")
            and P.is_phase_bookkeeping(".summaries/0.6/RESULT_C4b.md"),
            "the round writes it, the harness folds it -- same shape as NIGHT_REPORT_*.md. "
            "As dirt it halts the next preflight, and the queue cites its own record "
            "mechanism as the reason"))
for _dirt in (".summaries/0.6/notes.md", "RESULT.md", "src/Game.cpp",
              ".summaries/0.4/RESULT_C1a.md", ".summaries/0.6/RESULT_.md",
              ".summaries/0.6/RESULT_C1a.md.bak"):
    bad.append((f"the exemption stays narrow: {_dirt!r} is STILL dirt",
                not P.is_phase_bookkeeping(_dirt),
                "control (ii)'s boundary in the other direction -- a coder's work must never "
                "be exempted by the rule that exempts the harness's own, and a pattern wide "
                "enough to swallow `RESULT_*.md` anywhere is a licence to hide dirt in "
                "`.summaries/`"))


# ---------------------------------------------------------------------------
# (kk) the READ_BUDGET honesty probe. A manifest's READ_BUDGET is the coder's map of
# what a file costs, and the coder TRUSTS it: it decides what to open whole, what to
# read by range, and what never to open. The numbers are transcribed once by the
# planner and nothing re-measured them, so they rotted. Measured 2026-11-23 on the
# shipped 0.6 slate -- four claims were already false, and one is dangerous:
#   * `include/nlohmann/json.hpp (56k)` in TEN manifests. It is 229,993 tok: 4x the
#     label, and LARGER THAN THE CODER'S WHOLE WINDOW (131,072). "56k in a 126k
#     window" reads as survivable. It is not -- HTTP 400, the CONTEXT.md failure.
#   * `src/Game.cpp (16,703)` -- that is include/Game.hpp's number (16,697), copied
#     onto the .cpp, which is 26,860.
#   * `include/PresentationLayout.hpp (4,047)` in SIX manifests -- C1a landed
#     `leakLayout` into it; it is 5,771.
#   * `tests/test_leak_report.cpp (2,197)` -- C1a created that file; it is 4,915.
# The general rule: an item that LANDS grows a file, and every later manifest quoting
# that file is then under-billing. A re-measure rots the same way, so the fix is a probe.
import contextlib as _cl2, io as _io2, tempfile as _tf
_rbd = Path(_tf.mkdtemp())
(_rbd / ".summaries" / "0.9").mkdir(parents=True)
def _mkman(name, body):
    (_rbd / ".summaries" / "0.9" / name).write_text(body, encoding="utf-8")
    return _rbd / ".summaries" / "0.9" / name
_live = ("```step0\nITEM: T1\nREAD_BUDGET: include/Deck.hpp whole (900 tok)\n```\n")
_under = ("```step0\nITEM: T1\nREAD_BUDGET: include/Deck.hpp whole (100 tok)\n```\n")
_over = ("```step0\nITEM: T1\nREAD_BUDGET: include/Deck.hpp whole (90000 tok)\n```\n")
_verify = ("```step0\nITEM: T1\nDRIVER: verify\n"
           "READ_BUDGET: include/Deck.hpp whole (100 tok)\n```\n")
_phantom = ("```step0\nITEM: T1\nREAD_BUDGET: include/NoSuchFileXYZ.hpp whole (10 tok)\n```\n")
_m_under = _mkman("PHASE_T1.md", _under)
_m_live = _mkman("PHASE_T2.md", _live)
_m_over = _mkman("PHASE_T3.md", _over)
_m_verify = _mkman("PHASE_T4.md", _verify)
_m_phantom = _mkman("PHASE_T5.md", _phantom)
def _rb(man, window=131_072):
    _o = _io2.StringIO()
    with _cl2.redirect_stdout(_o):
        r = HC._probe_read_budget(coder_window=window, manifests=[man])
    return r, _o.getvalue()
_ok_under, _txt_under = _rb(_m_under)
bad.append(("the read-budget probe goes RED on an UNDER-billed claim (red without the fix)",
            _ok_under is False and "include/Deck.hpp" in _txt_under,
            "an under-billed file is one the coder budgets too cheaply -- B6b read "
            "242,328 tok this way (trap 27), and a 230k-tok header billed at 56k gets "
            "opened against a 131k window"))
_ok_live, _ = _rb(_m_live)
bad.append(("the read-budget probe goes GREEN when the number matches (opposite half)",
            _ok_live is True,
            "a probe that fires on every manifest is a probe that gets switched off, "
            "and a gate that blocks every launch is a gate that gets routed around"))
_ok_over, _txt_over = _rb(_m_over)
bad.append(("the read-budget probe does NOT block an OVER-billed claim",
            _ok_over is True and "over-billed" in _txt_over,
            "over-billing wastes headroom; blocking a launch on it trains the operator "
            "to bypass the gate, and the dangerous direction is under-billing"))
_ok_v, _txt_v = _rb(_m_verify)
bad.append(("the read-budget probe ignores a DRIVER: verify row's numbers",
            _ok_v is True,
            "a verify row never dispatches a leg, so its READ_BUDGET is history; "
            "blocking on it is trap 18's family -- a gate firing on a record it "
            "cannot act on"))
_ok_ph, _txt_ph = _rb(_m_phantom)
bad.append(("the read-budget probe RED-flags a quoted path that is NOT in the tree",
            _ok_ph is False and "include/NoSuchFileXYZ.hpp" in _txt_ph,
            "a NEVER-open ban on a phantom path bans nothing, and a coder told to open "
            "a path that is not there burns a tool call finding out"))
# The window note fires on `actual > window >= claimed`: a file the manifest bills as
# affordable that in fact cannot be opened. Deck.hpp is ~900 tok, so a 500-tok window
# reproduces the json.hpp shape (billed 56k, actual 229,993, window 131,072) exactly.
_ok_win, _txt_win = _rb(_m_under, window=500)
bad.append(("the probe NAMES the window when a billed file exceeds it",
            "CODER WINDOW" in _txt_win,
            "the json.hpp case: the ban was in every manifest and only the number was "
            "wrong, so the report must say WHY the number is dangerous, not just that "
            "it differs"))
bad.append(("live_blocks() skips verify and landed rows and keeps dispatching rows",
            HC.live_blocks(_m_verify) == [] and len(HC.live_blocks(_m_live)) == 1,
            "the scope-awareness is one function, so a new phase cannot forget it"))
# The shipped slate, measured on the real tree: this is the assertion that keeps the
# 0.6 numbers honest from here on. It went red on the day C1a landed.
_o = _io2.StringIO()
with _cl2.redirect_stdout(_o):
    _shipped_ok = HC._probe_read_budget(coder_window=131_072)
bad.append(("the SHIPPED 0.6 slate's READ_BUDGET numbers match the tree",
            _shipped_ok is True,
            "measured 2026-11-23: json.hpp billed 56k against 229,993 tok in 10 manifests, "
            "Game.cpp billed at Game.hpp's number, PresentationLayout.hpp stale in 6 -- "
            "the coder plans its read from these"))
shutil.rmtree(_rbd, ignore_errors=True)

# ---------------------------------------------------------------------------
# (ar) the read-budget probe's SCOPING. The probe blocks, and `preflight()` runs the
# healthcheck per item -- so an unscoped probe hands one manifest's stale quote veto
# power over every item in the slate. Measured 2026-11-23: C1b landed `055c3cd`, which
# grew `tests/test_leak_report.cpp` 4,915 -> 8,132 tok; PHASE_C1b.md still claimed
# 4,915; the probe blocked; and **10 items x 2 passes died at PREFLIGHT in ~1 s each**
# -- 20 halts, 144,582 s of budget idle, zero rounds dispatched. An item that LANDS
# rots every later manifest quoting a file it grew (trap 40), so the block must stay
# and must be aimed at the manifest the round will actually read. Four assertions,
# including the two that stop the fix from becoming a bypass.
_HERE = Path(__file__).resolve().parents[2]   # REPO ROOT (fixtures, preflight cwd, git ls-files)
_LIB = Path(__file__).resolve().parent        # where the harness sources live
_scope_tmp = _HERE / ".summaries" / "0.99"
_scope_tmp.mkdir(parents=True, exist_ok=True)
_scope_bad = _scope_tmp / "PHASE_ZZ.md"
_scope_bad.write_text("```step0\nITEM: Z1\nREAD_BUDGET: include/Deck.hpp whole (100 tok)\n```\n",
                      encoding="utf-8")
_scope_good = _scope_tmp / "PHASE_ZG.md"
_scope_good.write_text("```step0\nITEM: Z2\nREAD_BUDGET: include/Deck.hpp whole (900 tok)\n```\n",
                       encoding="utf-8")
# Assert on the PROBE's verdict and the CLI parser, NOT on the whole healthcheck's exit
# code. The exit code is the AND of every probe, and mid-selftest the fixture-leak probe is
# legitimately RED (the selftest's own pre_dirty_probe.md is undone only at the END of the
# run), so an exit-code assertion fails on an unrelated probe. My first draft did exactly
# that and went red on the fix, not the bug -- the same class as trap 41's "parse, don't
# grep" note. The unit under test is `_probe_read_budget` + `_scope_manifests`.
_verdict = lambda mans: HC._probe_read_budget(coder_window=131_072, manifests=mans)
_parsed = HC._scope_manifests(["--manifest", str(_scope_bad)])
bad.append(("`--manifest PATH` parses into the probe's scope (the CLI half)",
            [Path(p) for p in _parsed] == [_scope_bad],
            f"parsed {_parsed} -- preflight forwards the manifest through argv, so argv "
            "parsing is the wire that carries the scope"))
bad.append(("scoping to a STALE manifest still BLOCKS (the fix is not a bypass)",
            _verdict([_scope_bad]) is False,
            "scoping that relaxes the gate turns a gate into a comment -- under-billing "
            "is the dangerous direction and must stay red for the manifest that pays for it"))
bad.append(("scoping to a CLEAN manifest PASSES while a stale one sits on disk "
            "(the 20-halt failure mode, red without the fix)",
            _verdict([_scope_good]) is True,
            "this is the measured failure: one 3,217-tok stale quote halted 10 items x 2 "
            "passes in ~1 s each with 144,582 s of budget idle"))
bad.append(("the UNSCOPED probe still sees the whole slate",
            HC._probe_read_budget(coder_window=131_072) is False,
            "the operator's pre-launch gate must stay whole-slate; scoping is for the "
            "per-item preflight, and weakening the operator's view is how a bad slate "
            "launches"))
_seen_cmd: dict = {}
def _fake_run(cmd, **_kw):
    _seen_cmd["cmd"] = cmd
    _seen_cmd.setdefault("cmds", []).append([str(a) for a in cmd])
    class _R:
        returncode = 0
    return _R()
_orig_run, _orig_dirt = P.subprocess.run, P.unexplained_dirt
P.subprocess.run, P.unexplained_dirt = _fake_run, lambda repo: []
try:
    P.preflight(str(_HERE), "x/PHASE_Q.md")
    _fwd = list(_seen_cmd.get("cmd", []))[-2:]
    _scoped_cmds = list(_seen_cmd.get("cmds", []))
    _seen_cmd["cmds"] = []
    P.preflight(str(_HERE))
    _bare = _seen_cmd.get("cmd", [])
    _bare_cmds = list(_seen_cmd.get("cmds", []))
finally:
    P.subprocess.run, P.unexplained_dirt = _orig_run, _orig_dirt
bad.append(("preflight() FORWARDS the item's manifest to the healthcheck",
            _fwd == ["--manifest", "x/PHASE_Q.md"],
            f"got {_fwd} -- the probe can scope all it likes; nothing passed it, which "
            "is exactly the state the slate died in"))
bad.append(("preflight() with NO manifest invents no --manifest",
            "--manifest" not in _bare,
            "an empty scope would silently mean 'check nothing' at the operator's gate"))
# The cure must run BEFORE the gate, per item. hetero_requote.py has existed since
# 2026-11-24 and the operator ran it BY HAND at 17:40Z; the slate re-rotted as items
# landed, and at 22:06Z C2b and C2c died at PREFLIGHT in ~0.7 s each with NO leg ever
# run. A gate whose cure is a manual step halts the queue the gate is meant to protect.
_is_rq = lambda c: len(c) >= 2 and c[1].endswith("hetero_requote.py")
_is_hc = lambda c: len(c) >= 2 and c[1].endswith("hetero_healthcheck.py")
_rq_scoped = [c for c in _scoped_cmds if _is_rq(c)]
_hc_at = [i for i, c in enumerate(_scoped_cmds) if _is_hc(c)]
bad.append(("preflight() re-measures the manifest's READ_BUDGET BEFORE the probe runs "
            "(the cure is wired in, not remembered)",
            len(_rq_scoped) == 1 and _rq_scoped[0][-1] == "x/PHASE_Q.md"
            and bool(_hc_at) and _scoped_cmds.index(_rq_scoped[0]) < min(_hc_at),
            f"{_scoped_cmds} -- requote after the probe is a fix the gate already "
            "halted on; requote unscoped is a per-item preflight rewriting manifests "
            "this round will never read"))
_rq_bare = [c for c in _bare_cmds if _is_rq(c)]
bad.append(("preflight() with NO manifest runs NO requote",
            not _rq_bare,
            f"{_rq_bare} -- requote with no arguments defaults to EVERY PHASE_*.md in "
            "the tree, so a per-item preflight would rewrite the whole slate on every "
            "dispatch, including manifests whose rows are landed history"))
_scope_bad.unlink(missing_ok=True)
_scope_good.unlink(missing_ok=True)
(_scope_tmp / "PHASE_ZZ.md").unlink(missing_ok=True)
try:
    _scope_tmp.rmdir()
except OSError:
    pass

# ---------------------------------------------------------------------------
# (as) the lint probe must not CRASH on a legal module. `_bound_names` matched
# FunctionDef | AsyncFunctionDef | ClassDef in one branch, then read `n.args` --
# which exists only on a function. Line 259 guarded it; line 262 did not, so the
# probe died with `'ClassDef' object has no attribute 'args'` on any module with a
# class nested inside a function. Measured 2026-11-23: control (ar)'s own fixture
# (`class _R:` inside a function) killed the whole selftest at line 864, so the
# suite that exists to catch the latent-NameError class died with one of its own --
# and a crashed probe is a blocked launch with no diagnosis, which is worse than a
# red one. Both halves: a nested class scans, and an unbound root is still found.
_lint_tmp = Path(_tf.mkdtemp())
(_lint_tmp / "nested_ok.py").write_text(
    "def outer(a, *rest, **kw):\n"
    "    class Inner:\n"
    "        def m(self, x):\n"
    "            return x\n"
    "    return Inner\n", encoding="utf-8")
(_lint_tmp / "unbound_root.py").write_text(
    "def f():\n    return ghost_module.thing.x\n", encoding="utf-8")
_crash = None
try:
    HC._undefined_attr_roots([_lint_tmp / "nested_ok.py"])
except Exception as _e:
    _crash = f"{type(_e).__name__}: {_e}"
bad.append(("the lint probe scans a class NESTED IN A FUNCTION without crashing",
            _crash is None,
            f"{_crash} -- the probe that catches the latent-NameError class died with "
            "one of its own, and a crash blocks the launch while naming no defect"))
_found = HC._undefined_attr_roots([_lint_tmp / "unbound_root.py"])
bad.append(("the lint probe STILL finds an unbound attribute root (opposite half)",
            any("ghost_module" in str(x) for x in _found),
            f"found {_found} -- guarding the crash by disabling the scan is the "
            "relaxation half: hetero_phase.py shipped `os.environ[...]` with no "
            "`import os` and only this probe sees that class of bug"))
for _p in sorted(_LIB.glob("hetero_*.py")):
    _e2 = None
    try:
        HC._undefined_attr_roots([_p])
    except Exception as _x:
        _e2 = f"{type(_x).__name__}: {_x}"
    bad.append((f"the lint probe scans {_p.name} without crashing",
                _e2 is None,
                f"{_e2} -- a live module the gate cannot read is a gate that blocks "
                "every launch on a file it cannot describe"))
shutil.rmtree(_lint_tmp, ignore_errors=True)

# ---------------------------------------------------------------------------
# (at) the launcher's CLOCK must fund every dispatch row TWICE inside its own BUDGET.
# The operator asked for 72 h so that every phase gets a retry. The budget alone does
# NOT buy that: slack is a SAWTOOTH, because rounds_fundable(wall,leg) =
# (wall-900-leg)//leg -- RAISING the item wall funds MORE coder legs, which re-consumes
# the wall and collapses the slack. Measured 2026-11-23 on the shipped 0.6 slate
# (9 dispatch rows, TIMEOUT 3,000-5,400):
#   19,800 -> slack-clean, but 9 x 2 passes = 356,400 s = 99 h, so a 72 h budget cuts
#             off the LATE items -- the opposite of what was asked for.
#   14,400 -> the 4,200 s rows fund 2 legs = 13,500 s = the whole wall, SLACK 0 (trap 26);
#             the queue's own funding_warnings printed "WILL RUN WITH NO GATE SLACK".
#   13,500 -> all 9 rows slack >=900 s, and 9 x 2 = 243,000 s = 67.5 h inside 72 h.
# The real gate was measured the same day at 307 s for 622 tests (100% passed), so the
# 900 s reserve is honest. Lock both halves: the shipped slate fits, and a slate with a
# fatter TIMEOUT must be REJECTED -- a budget check that always passes is a comment.
_L06 = Path(__file__).resolve().parents[1] / "bin" / "hetero_launch06.sh"
_lsrc = _L06.read_text(encoding="utf-8") if _L06.exists() else ""
_m_it = re.search(r'ITEM_TIMEOUT="\$\{ITEM_TIMEOUT:-(\d+)\}"', _lsrc)
_m_tb = re.search(r'TOTAL_BUDGET="\$\{TOTAL_BUDGET:-(\d+)\}"', _lsrc)
bad.append(("hetero_launch06.sh declares its clock and budget as overridable defaults",
            bool(_m_it and _m_tb),
            "the operator must be able to raise the cap from the command line; a hard-coded "
            "number in a launch line is one nobody re-measures"))
_l_ito = int(_m_it.group(1)) if _m_it else 0
_l_tb = int(_m_tb.group(1)) if _m_tb else 0
def _slate_rows(txt_by_item):
    return [(i, to) for i, to in txt_by_item]
def _slack_clean(rows, item_to, max_rounds=3, reserve=H.GATE_RESERVE_SECONDS,
                 kill=900):
    """(ok, detail): every row funds >=1 round and leaves >=reserve for the gate."""
    wall = item_to - kill
    for it, leg in rows:
        r = min(max_rounds, H.rounds_fundable(wall, leg))
        if r < 1:
            return False, f"{it} funds 0 rounds"
        if H.legs_for_item(r) * leg + reserve > wall - reserve:
            return False, f"{it} slack {wall - (H.legs_for_item(r)*leg+reserve):,}s at {r} round(s)"
    return True, ""
_c16 = []
for _mf in sorted((_HERE / ".summaries" / "0.6").glob("PHASE_C*.md")):
    _t = _mf.read_text(encoding="utf-8")
    if "DRIVER: verify" in _t:
        continue
    _c16.append((re.search(r"^ITEM: (\S+)", _t, re.M).group(1),
                 int(re.search(r"^TIMEOUT: (\d+)", _t, re.M).group(1))))
_ok06, _why06 = _slack_clean(_c16, _l_ito)
bad.append((f"the launcher's item-timeout ({_l_ito:,}s) is SLACK-CLEAN for all "
            f"{len(_c16)} 0.6 dispatch rows",
            _ok06,
            f"{_why06} -- a row funded with 0 s for its gate is killed mid-build and scored "
            "NO-MEASUREMENT for arithmetic, not for the model (trap 26, the B4b mode)"))
_worst = len(_c16) * 2 * _l_ito
bad.append((f"every 0.6 dispatch row gets its retry pass inside the launcher's budget "
            f"({_l_tb:,}s = {_l_tb/3600:.0f} h)",
            _worst <= _l_tb and _l_tb <= 72 * 3600,
            f"9 rows x 2 passes = {_worst:,}s = {_worst/3600:.1f} h vs a {_l_tb/3600:.1f} h "
            "budget -- the operator asked for every phase to get a chance; a budget that "
            "runs out at item 7 is a queue that halts, which is what was asked against"))
# Pin the premise to the launcher's 9 dispatch rows, NOT the live _c16 set: the live set
# shrinks to 0 as 0.6 items land and are marked `DRIVER: verify`, and _slack_clean([])
# returns True -- so the "must be REJECTED" assertion goes red on the EMPTY premise, not on
# a regression. Same rot as _too_big (hetero_selftest.py:2976-2981), which pins to _c16_9.
_c16_9 = [(f"C{i}", 5400) for i in range(1, 10)]      # the launcher's 9 dispatch rows
_fat = [(i, to + 1800) for i, to in _c16_9]
_ok_fat, _why_fat = _slack_clean(_fat, _l_ito)
bad.append(("a fatter TIMEOUT slate is REJECTED by the slack check (opposite half)",
            _ok_fat is False,
            f"{_why_fat} -- a budget check that passes for any TIMEOUT is a comment; this "
            "is the check that catches a manifest edit that silently breaks the clock"))
_too_big = len(_c16) * 2 * 19800
# The premise of this control is the 9-DISPATCH-ROW slate the launcher documents
# (hetero_launch06.sh:62-63: "19,800 -> every row slack-clean, BUT worst case 9 items x 2
# passes = 356,400 s = 99 h, so a 72 h budget CUTS OFF the late items"). It was computed off
# the LIVE dispatch set, and that set SHRINKS every time an item lands and is marked
# `DRIVER: verify` -- measured 2026-11-26 it is ONE row (C2b), so the product fell to
# 39,600 s = 11 h and the control went red on its own rotted premise, not on a regression.
# A control whose premise is a moving set measures the calendar, not the claim. Pin the
# premise to the slate the claim is about; the live set stays under control (above), where
# shrinking is the point.
_c16_9 = [(f"C{i}", 5400) for i in range(1, 10)]      # the launcher's 9 dispatch rows
_too_big_9 = len(_c16_9) * 2 * 19800
bad.append(("the 19,800s clock is named as INCOMPATIBLE with a 72 h cap",
            _too_big_9 > 72 * 3600,
            f"9 x 2 x 19,800 = {_too_big_9:,}s = {_too_big_9/3600:.1f} h -- the old default "
            "leaves late items unfunded; the control must know that, not just the new value. "
            f"The premise is the launcher's 9-row slate, NOT the live dispatch set (1 row, "
            f"{_too_big:,}s = {_too_big/3600:.1f} h today), which shrinks as items land and "
            "would rot this control into a false red"))



# ---------------------------------------------------------------------------
# (ll) the suite gate excludes [Bench] by TAG. Measured 2026-11-23: B4b's 1,000,000-hand
# observation case is registered as an ordinary ctest test, so the harness's default gate
# (`ctest --test-dir build -j8`) ran it as the LAST test of the suite -- 5:50 and climbing at
# ~10% CPU under -j8 contention, i.e. ~20-27 min added to EVERY verify round. The operator had
# explicitly ruled that runtime out of the gate; the Simulator postcheck excluded Bench, and
# that was not enough, because the postcheck is not the gate. Both halves locked: the gate
# must exclude the tag, and must not exclude the suite.
_PHASE_SRC = Path(__file__).with_name("hetero_phase.py").read_text(encoding="utf-8")
# The gate's -j counts are now COMPUTED (`-j{H.build_jobs()}`), not typed, so a regex over the
# source text is the wrong instrument: `[^)]*` stops at the `)` inside `{H.build_jobs()}` and
# hands back half a string, which would make the [Bench] check below fire for the wrong reason.
# Parse it instead -- ast.unparse returns the WHOLE value, computed holes included.
_gate = ""
for _nd in ast.parse(_PHASE_SRC).body:
    if isinstance(_nd, ast.Assign) and any(getattr(_t, "id", "") == "DEFAULT_CHECK_CMD"
                                           for _t in _nd.targets):
        _gate = ast.unparse(_nd.value)
        break
bad.append(("the suite gate excludes [Bench]",
            '-E "Bench' in _gate,
            "a [Bench] case is an observation instrument, not a gate; unfiltered it costs "
            "20+ min of every verify round and the suite becomes the thing nobody runs"))
bad.append(("the suite gate excludes [Slow] (the 100k convergence tier)",
            '-E "Bench|Slow"' in _gate,
            "a [Slow] case is a real capability test whose runtime is too big for every gate "
            "round (the 100k-hand convergence is ~96s); it runs in special testing via "
            'ctest -R "Slow". A gate that drops Slow from the -E regex re-adds ~96s to every '
            "verify round -- the operator ruled that out on 2026-12-03"))
bad.append(("the suite gate still BUILDS and still RUNS the suite (opposite half)",
            "cmake --build" in _gate and "ctest --test-dir" in _gate
            and bool(re.search(r"-j(\d+|\{)", _gate)),
            "an exclusion that also drops the build, the suite, or the parallelism turns "
            "the gate into a no-op that passes every round -- the relaxation half of this "
            "gate is the one that silently deletes the check"))
bad.append(("the gate's parallelism comes from the shared sizing helper, not a typed number",
            "build_jobs()" in _gate and "test_jobs()" in _gate,
            "the -j counts were hard-coded in four files at three values (-j8, -j8, -j4, and a "
            "SERIAL ctest), which is how a 32-thread box ran 8 compile jobs and one test at a "
            "time; hetero_lib.build_jobs()/test_jobs() is now the one place that sizes them "
            "from cores AND free RAM, and a gate that stops calling it is a gate that quietly "
            "goes back to the hard-coded number"))
bad.append(("the exclusion is by TAG, not by a hard-coded test name",
            "Bench" in _gate and "Simulator" not in _gate,
            "naming the test pins it to B4b; the next long observation case is excluded "
            "by writing [Bench], which is why the tag is the contract"))


# ---------------------------------------------------------------------------
# (ee) the healthcheck's document-budget probe. A budget with no probe is a comment.
# Measured 2026-11-22: LEDGER.md 175,748 B (~44k tok) opened 148,679 B across 2 rounds;
# NEXT_STEPS.md 79,128 B opened in 18 of 27 rounds = 530,815 B. Both were compacted /
# split. This probe is what stops them regrowing, so it must be watched going RED.
# Both halves: over-budget -> red (with the fix named), within-budget -> green.
import contextlib as _cl, io as _io
_saved_budgets = dict(HC.DOC_BUDGETS)
try:
    HC.DOC_BUDGETS = {".summaries/0.5/PHASE_LEDGER.md": 1}
    _red = _io.StringIO()
    with _cl.redirect_stdout(_red):
        _rv = HC._probe_doc_budget()
    bad.append(("the doc-budget probe goes RED when a record is over budget",
                _rv is False,
                "a budget nobody has seen fail is not a budget -- law 1 dies the day a "
                "ledger outgrows its readers and nothing says so"))
    _txt = _red.getvalue()
    bad.append(("the doc-budget probe NAMES the fix, not just the failure",
                "hetero_compact.py" in _txt and "archive" in _txt,
                "an operator told 'over budget' with no command routes around the gate"))
    HC.DOC_BUDGETS = _saved_budgets
    _grn = _io.StringIO()
    with _cl.redirect_stdout(_grn):
        _gv = HC._probe_doc_budget()
    bad.append(("the doc-budget probe is GREEN at the measured state",
                _gv is True,
                "the compacted LEDGER.md 31,278 B / PHASE_LEDGER.md 19,571 B / split "
                "NEXT_STEPS.md 30,750 B must all clear their ceilings"))
    for _rel, _b in HC.DOC_BUDGETS.items():
        _p = Path(_rel)
        if _p.is_file():
            bad.append((f"{_rel} is within its declared {_b:,} B budget",
                        _p.stat().st_size <= _b,
                        f"{_rel} is {_p.stat().st_size:,} B -- the record regrew past the "
                        "ceiling the 2026-11-22 compaction set"))
finally:
    HC.DOC_BUDGETS = _saved_budgets

# ---------------------------------------------------------------------------
# (ff) the leg WALL. clite's --timeout bounds a REQUEST, not the run, so a leg whose
# iterations each land inside it has NO ceiling: a 0.6 planning leg ran 3h17m / 130 tool
# calls / 0 bytes written. wall_run is the outer wall, and it must RETURN rc 124 with the
# partial transcript -- raising would skip the caller's tree preservation and lose the
# harvest, which is the whole value of a stopped leg.
import subprocess as _sp
import hetero_orch as _OR
_w = wall = None
try:
    _w = _OR.wall_run(["sh", "-c", "echo FIRST; echo SECOND; sleep 30"], 1)
    bad.append(("wall_run returns rc 124 when a leg outlives its wall",
                _w.returncode == 124,
                "an unbounded leg is a leg that never ends -- measured 3h17m with 0 output"))
    bad.append(("wall_run PRESERVES the partial transcript (the harvest)",
                isinstance(_w.stdout, str) and "FIRST" in _w.stdout,
                "the stopped leg's own text is where its plan lives; losing it costs the "
                "3h17m of research a second time"))
    _w2 = _OR.wall_run(["sh", "-c", "echo quick"], 20)
    bad.append(("wall_run passes a leg that finishes inside the wall",
                _w2.returncode == 0 and "quick" in _w2.stdout,
                "a wall that fires on normal legs kills every round"))
    _w3 = _OR.wall_run(["sh", "-c", "echo noWall"], 0)
    bad.append(("wall 0 disables the wall (the pre-fix path stays reachable)",
                _w3.returncode == 0,
                "the escape hatch must be tested, not assumed -- HETERO_LEG_WALL_SECONDS=0 "
                "is how an operator runs a genuinely long leg"))
    bad.append(("the default wall is a real bound, not 0 and not absurd",
                300 <= _OR.LEG_WALL_SECONDS <= 14400,
                f"LEG_WALL_SECONDS={_OR.LEG_WALL_SECONDS} -- 0 means no wall at all, and a "
                "wall longer than the item timeout is not a wall"))
    # A pgrep -f pattern can match the TESTER's own command line (the string is in the
    # python -c source), so liveness is proven by a HEARTBEAT: a child that ticks a file
    # once a second. If the group died, the last tick stays the last tick.
    _hb = "/tmp/selftest_wall_heartbeat.txt"
    try:
        os.remove(_hb)
    except OSError:
        pass
    _w4 = _OR.wall_run(["sh", "-c",
                        f"for i in 1 2 3 4 5 6 7 8 9 10 11 12; do echo $i >> {_hb}; sleep 1; done"],
                       3)
    _n1 = _n2 = ""
    try:
        _n1 = open(_hb).read().split()[-1]
        time.sleep(4)
        _n2 = open(_hb).read().split()[-1]
        bad.append(("a walled leg leaves NO orphan behind (group killed, not just the child)",
                    _n1 == _n2,
                    f"heartbeat stopped at tick {_n1} and reached {_n2} four seconds later -- "
                    "killing the parent and leaving the child is trap 29 in new code, and a "
                    "leg's children are the ones holding the GPU"))
    except (OSError, IndexError) as _he:
        bad.append(("a walled leg leaves NO orphan behind (heartbeat readable)",
                    False, f"{type(_he).__name__}: {_he}"))
    finally:
        try:
            os.remove(_hb)
        except OSError:
            pass
except Exception as _we:
    bad.append(("wall_run is callable and behaves", False, f"{type(_we).__name__}: {_we}"))

# ---------------------------------------------------------------------------
# (gg) a manifest's records land BESIDE the manifest. hetero_overnight.configure() and
# hetero_phase.resolve_handoff_dir() both hard-coded ".summaries/0.5", so a phase-0.6 slate
# would have written its TASK.md, RESULT.md, round metrics, night report and phase ledger
# into 0.5 -- one record growing across two phases, the exact defect the 2026-11-22
# compaction fixed, re-created on day one of the new phase. Both halves: 0.5 must resolve
# EXACTLY as before (no regression in the phase that is finishing), and 0.6 must resolve to
# 0.6 with NO code change (which is the point of deriving rather than adding a case).
import hetero_phase as _PH
import hetero_overnight as _OV
_mdir5 = _PH.manifest_dir_rel(".summaries/0.5/PHASE_B4.md", REPO)
_mdir6 = _PH.manifest_dir_rel(".summaries/0.6/PHASE_C1a.md", REPO)
bad.append(("a 0.5 manifest resolves to .summaries/0.5 (no regression)",
            _mdir5 == ".summaries/0.5", f"got {_mdir5!r}"))
bad.append(("a 0.6 manifest resolves to .summaries/0.6 with no code change",
            _mdir6 == ".summaries/0.6", f"got {_mdir6!r}"))
_c5 = _PH.resolve_handoff_dir({"ITEM": "B4b"}, REPO, {"handoff_flag": True}, _mdir5)
_c6 = _PH.resolve_handoff_dir({"ITEM": "C1a"}, REPO, {"handoff_flag": True}, _mdir6)
bad.append(("a round's handoff dir defaults to ITS MANIFEST'S dir, not to 0.5",
            _c6 == ".summaries/0.6" and _c5 == ".summaries/0.5",
            f"0.6 -> {_c6!r}, 0.5 -> {_c5!r} -- a 0.6 round writing TASK.md into 0.5 "
            "shares one handoff medium with a phase that is finished"))
_bad = _PH.resolve_handoff_dir({"ITEM": "C1a", "HANDOFF_DIR": ".summaries/0.7"},
                               REPO, {"handoff_flag": True}, _mdir6)
bad.append(("an explicit HANDOFF_DIR key still beats the derived default",
            _bad == ".summaries/0.7", f"got {_bad!r} -- the derivation must not become a cage"))
_saved_ov = (_OV.MANIFEST, _OV.REPORT, _OV.REL_REPORT, _OV.PHASE_LEDGER, _OV.PHASE_METRICS, _OV.HARNESS_ALLOW)
try:
    _OV.configure(Path(".summaries/0.6/PHASE_C1a.md"))
    _in6 = all(str(_OV.REL_REPORT).startswith(".summaries/0.6")
               and str(_OV.PHASE_LEDGER).startswith(str(Path(REPO) / ".summaries/0.6"))
               and str(_OV.PHASE_METRICS).startswith(str(Path(REPO) / ".summaries/0.6"))
               for _ in (0,))
    bad.append(("configure() puts a 0.6 queue's report, ledger and metrics in 0.6",
                _in6, f"report={_OV.REL_REPORT} ledger={_OV.PHASE_LEDGER} "
                      f"metrics={_OV.PHASE_METRICS}"))
    bad.append(("a 0.6 queue may commit ITS OWN manifest (preserve step must not refuse it)",
                ".summaries/0.6/PHASE_C1a.md" in _OV.HARNESS_ALLOW
                and all(not str(a).startswith(".summaries/0.5/") for a in _OV.HARNESS_ALLOW
                        if a != "hetero_*.py"),
                f"allow-list: {_OV.HARNESS_ALLOW} -- a 0.5 path in a 0.6 allow-list lets a "
                "0.6 round rewrite 0.5's ledger"))
    _OV.configure(Path(".summaries/0.5/PHASE_B4.md"))
    bad.append(("configure() keeps 0.5's paths byte-identical",
                _OV.REL_REPORT == ".summaries/0.5/NIGHT_REPORT_B4.md"
                and str(_OV.PHASE_LEDGER) == str(Path(REPO) / ".summaries/0.5/PHASE_LEDGER_B4.md"),
                f"report={_OV.REL_REPORT} ledger={_OV.PHASE_LEDGER} -- the 0.5 slate is "
                "mid-flight; moving its records would orphan the ledger it appends to"))
finally:
    (_OV.MANIFEST, _OV.REPORT, _OV.REL_REPORT, _OV.PHASE_LEDGER, _OV.PHASE_METRICS,
     _OV.HARNESS_ALLOW) = _saved_ov

# ---------------------------------------------------------------------------
# (hh) phase_dir derivation + the ledger's newline guard. Two defects the FIRST 0.6 ROUND
# found in production, which no amount of reading the code found:
#   * hetero_phase.phase_dir() hard-coded .summaries/0.5, so the round appended its
#     NO-MEASUREMENT record to .summaries/0.5/PHASE_METRICS.jsonl while its own record
#     said "handoff": ".summaries/0.6" -- control (gg) covered configure() and
#     resolve_handoff_dir() and MISSED this one. A gate that covers two of three sites is
#     a gate that says "derived" while one hard-code survives.
#   * ledger_append appended with no newline guard. When the ledger's last line has no
#     trailing newline, the append CONCATENATES: the C1a row landed inside the end of a
#     3,886-byte harness entry, so `tail -1` showed a round buried in prose and the
#     ledger stopped being a table of lines.
_saved_pdir = _PH._PHASE_DIR_REL
try:
    bad.append(("phase_dir defaults to .summaries/0.5 (no regression)",
                str(_PH.phase_dir(REPO)) == str(Path(REPO) / ".summaries/0.5"),
                f"got {_PH.phase_dir(REPO)}"))
    _PH.set_phase_dir(".summaries/0.6")
    bad.append(("set_phase_dir moves the ledger/metrics to 0.6",
                str(_PH.phase_dir(REPO)) == str(Path(REPO) / ".summaries/0.6"),
                f"got {_PH.phase_dir(REPO)} -- a 0.6 record in 0.5 is one record growing "
                "across two phases, the defect the 2026-11-22 compaction fixed"))
    _PH.set_phase_dir("")
    bad.append(("set_phase_dir('') does not blank the path",
                str(_PH.phase_dir(REPO)) == str(Path(REPO) / ".summaries/0.6"),
                "an empty rebind must not resolve the ledger to the repo root"))
finally:
    _PH.set_phase_dir(_saved_pdir)

_zd2 = Path(tempfile.mkdtemp(prefix="hetero_ctl_ledger_"))
try:
    _lp = _zd2 / ".summaries" / "0.5" / "PHASE_LEDGER.md"
    _lp.parent.mkdir(parents=True, exist_ok=True)
    _lp.write_text("- 2026-01-01 00:00Z FIRST ENTRY, no newline at EOF")
    _PH.ledger_append(str(_zd2), "SECOND ROUND")
    _ls = _lp.read_text().splitlines()
    bad.append(("ledger_append starts a NEW line when the file lacks a trailing newline",
                len(_ls) == 2 and "FIRST ENTRY" in _ls[0] and _ls[1].startswith("- 20"),
                f"{len(_ls)} line(s): {[_l[:48] for _l in _ls]} -- the C1a row landed "
                "glued inside a 3,886-byte harness entry; a ledger is a table of lines"))
    _lp.write_text("- entry one ends with a newline\n")
    _PH.ledger_append(str(_zd2), "SECOND")
    _ls2 = _lp.read_text().splitlines()
    bad.append(("ledger_append adds no blank line when the file is well-formed (opposite half)",
                len(_ls2) == 2 and "" not in _ls2,
                f"{_ls2!r} -- a guard that always writes a newline turns the ledger into "
                "double-spaced prose and breaks every `tail -1` reader"))
    _lp.write_text("")
    _PH.ledger_append(str(_zd2), "FIRST INTO EMPTY")
    bad.append(("ledger_append works on an empty file",
                len(_lp.read_text().splitlines()) == 1,
                "a guard that reads the last byte of an empty file must not crash"))
except Exception as _le:
    bad.append(("ledger_append's newline guard behaves", False, f"{type(_le).__name__}: {_le}"))
finally:
    shutil.rmtree(_zd2, ignore_errors=True)

# ---------------------------------------------------------------------------
# (ss) THE ITEM-IDENTITY GUARD. `task_md_intact` proves TASK.md was not CHANGED since the
# baseline -- and the baseline is taken AFTER the planner leg, so a TASK.md that arrives
# already declaring a DIFFERENT ITEM passes it green. Measured 2026-11-24: C1c dispatched,
# TASK.md on disk opening `# TASK: C3a`, acceptance printing `task_md_intact ...
# 4888062e608b unchanged since baseline`, and the coder faithfully building C3a. Cost: ~2 h
# of GPU, C1c scored FAIL on scope_complete + do_not_touch_clean (src/GameRenderer.cpp is
# in C1c's DO_NOT_TOUCH) + read_budget at 157,840 tok = 125% of the coder window, and the
# dirty tree it left PREFLIGHT-halted C2a/C2b/C2c. A fingerprint-equality check over one
# shared, overwritten handoff file is not an identity check.
_mm = O.task_item_mismatch
bad.append(("the guard FIRES on the real C1c/C3a pair (red without the fix)",
            _mm("C1c - PROGRESS-TAB MEANING INVESTIGATION -- explain the graphs",
                "# TASK: C3a -- split the review-history copy into FULL-replay")
            == ("C1c", "C3a"),
            "the exact pair from the 2026-11-24 driver log; the fingerprint gate called it "
            "intact and the round ran"))
bad.append(("the guard is SILENT when TASK.md declares the dispatched item (opposite half)",
            _mm("C1c - PROGRESS-TAB MEANING INVESTIGATION",
                "# TASK: C1c -- explain the graphs") is None,
            "a guard that fires on every round is a guard the operator disables"))
bad.append(("the guard is SILENT for prose with no item id (a manual hetero_orch run)",
            _mm("make the leaks screen legible", "# TASK: C3a -- anything") is None,
            "hetero_orch.py takes a free-text task; a gate that fires on nothing is a gate "
            "that gets routed around"))
bad.append(("the guard is SILENT when TASK.md has no `# TASK:` heading",
            _mm("C1c - TITLE", "## Files in scope\n- src/x.cpp") is None,
            "the missing heading is reported by its own note; two gates on one fact is two "
            "alerts for one cause"))
bad.append(("the guard fires on a 0.5-style id too (ids are not 0.6-shaped)",
            _mm("B4b - Simulator module", "# TASK: B4a -- the seam") == ("B4b", "B4a"),
            "the harness drives 0.5 and 0.6; a guard that only understands C-ids rots the "
            "day a new phase letter appears"))

# ---------------------------------------------------------------------------
# (tt) THE TRAIL. TASK.md and RESULT.md are ONE shared file per handoff dir, overwritten by
# every round. When C1c's round was triaged the round cache held only the driver's .log, so
# the contract the coder was given -- the thing that would have named the mis-dispatch on
# day one -- was gone. Every round must leave its contract and its report behind.
_td = Path(tempfile.mkdtemp())
_th = _td / "handoff"; _th.mkdir(); _tl = _td / "cache"; _tl.mkdir()
(_th / "TASK.md").write_text("# TASK: C1c -- the contract\n", encoding="utf-8")
(_th / "RESULT.md").write_text("# RESULT: C1c -- the report\n", encoding="utf-8")
_tr = P.snapshot_trail(_tl, _th, "C1c")
bad.append(("snapshot_trail puts TASK.md and RESULT.md in the round cache, named by item",
            sorted(p.name for p in _tr) == ["C1c.RESULT.md", "C1c.TASK.md"]
            and (_tl / "C1c.TASK.md").read_text().startswith("# TASK: C1c"),
            "the round cache held only the .log, so C1c's contract was unprovable after the "
            "next round started"))
(_th / "TASK.md").write_text("# TASK: C2c -- OVERWRITTEN by the next round\n",
                             encoding="utf-8")
bad.append(("the snapshot SURVIVES the live file being overwritten (the point of it)",
            (_tl / "C1c.TASK.md").read_text().startswith("# TASK: C1c")
            and (_th / "TASK.md").read_text().startswith("# TASK: C2c"),
            "a trail that stores a path or a symlink is not a trail: the live file is "
            "overwritten by every round, and that overwrite IS the failure"))
(_th / "RESULT.md").unlink()
_tr2 = P.snapshot_trail(_tl, _th, "C2c")
bad.append(("snapshot_trail skips a missing handoff file without raising (opposite half)",
            [p.name for p in _tr2] == ["C2c.TASK.md"],
            "a round that writes no RESULT.md must not crash the driver AFTER the leg ran "
            "-- losing the round's result is worse than losing its trail"))
shutil.rmtree(_td, ignore_errors=True)

# ---------------------------------------------------------------------------
# (uu) hetero_requote -- the CURE beside the read-budget GATE. The probe BLOCKS a launch on
# an under-billed claim (correct: the coder plans its read from these numbers), and control
# (kk) locks the gate. A gate with no cure is a launch that cannot start: measured
# 2026-11-24, 30 stale claims across 7 live 0.6 manifests PREFLIGHT-halted C2a, C2b and C2c
# at ~0.7 s each with NO leg ever run (trap 40). The numbers are mechanically knowable, so
# they must be measured, not transcribed.
import hetero_requote as RQ  # noqa: E402
_rq = Path(tempfile.mkdtemp())
(_rq / ".summaries" / "0.9").mkdir(parents=True)
def _rqman(name, body):
    p = _rq / ".summaries" / "0.9" / name
    p.write_text(body, encoding="utf-8")
    return p
_rreal = "include/ShoeShare.hpp"
_rsz = len(Path(_rreal).read_text(encoding="utf-8", errors="replace")) // 4
_m1 = _rqman("PHASE_R1.md", f"```step0\nITEM: T1\nREAD_BUDGET: {_rreal} whole (7 tok)\n```\n")
_rows = RQ.plan(_m1)
bad.append(("requote.plan finds a stale claim in a DISPATCHING row (red without the fix)",
            len(_rows) == 1 and _rows[0]["direction"] == "under",
            "the 30 claims that halted the 0.6 launch were invisible to the launcher"))
_applied = RQ.rewrite(_m1)
bad.append(("requote.rewrite fixes it, and the claim is then CLEAN (opposite half)",
            len(_applied) == 1 and RQ.plan(_m1) == [] and f"{_rsz:,}" in _m1.read_text(),
            "a re-measure that leaves the probe red blocks the launch twice, which is "
            "strictly worse than not measuring"))
_fresh_txt = f"```step0\nITEM: T1\nREAD_BUDGET: {_rreal} whole ({_rsz:,})\n```\n"
_m2 = _rqman("PHASE_R2.md", _fresh_txt)
bad.append(("requote leaves an ACCURATE manifest alone -- no churn, no rewrite",
            RQ.plan(_m2) == [] and RQ.rewrite(_m2) == []
            and _m2.read_text() == _fresh_txt,
            "a tool that rewrites every manifest every run churns the file the queue is "
            "reading and cannot be watched going red"))
_vtxt = f"```step0\nITEM: T1\nDRIVER: verify\nREAD_BUDGET: {_rreal} whole (7 tok)\n```\n"
_m3 = _rqman("PHASE_R3.md", _vtxt)
bad.append(("requote never rewrites a DRIVER: verify row's numbers",
            RQ.plan(_m3) == [] and RQ.rewrite(_m3) == [] and _m3.read_text() == _vtxt,
            "a verify row dispatches no leg, so its READ_BUDGET is history; rewriting a "
            "landed manifest rewrites the record (trap 18's family)"))
_m4 = _rqman("PHASE_R4.md",
             "```step0\nITEM: T1\nREAD_BUDGET: include/NopeXYZ.hpp whole (7 tok)\n```\n")
bad.append(("requote refuses to invent a number for a path not in the tree",
            RQ.plan(_m4) == [] and RQ.rewrite(_m4) == [],
            "a phantom path is a manifest defect for a human; a tool that 'fixes' it hides "
            "the defect behind a number that measures nothing"))
# ONE PARSER, NOT TWO (trap 41): the tool must find exactly what the probe finds.
bad.append(("requote and the probe share ONE claim parser",
            RQ.HC.RB_CLAIM_RE is HC.RB_CLAIM_RE and RQ.TOL == HC.RB_TOLERANCE,
            "if the cure and the gate disagree about what a claim is, the cure 'fixes' "
            "numbers the gate never measured and the launch still halts"))
# The case the single-row fixture above did NOT catch, found by running the tool for real.
_b1 = _HERE / ".summaries" / "0.5" / "PHASE_B1.md"
bad.append(("requote leaves an ALL-VERIFY manifest byte-identical (the real 0.5 slate)",
            _b1.exists() and HC.live_blocks(_b1) == [] and RQ.plan(_b1) == []
            and RQ.rewrite(_b1, apply=False) == [],
            "the first version fell back to the WHOLE TEXT when live_blocks() returned 0 and "
            "rewrote `CMakeLists.txt whole (8,986)` -> `(3,385)` in a landed 0.5 verify row; "
            "a single verify row inside a fixture is not the same shape as a manifest whose "
            "every row is verify -- that is the shape 0.5 actually is"))
# The hand-written `Estimated read` total, raised to the floor it can PROVE and no
# higher. A manifest whose estimate sits below the sum of its own declared whole-reads
# tells the coder to buy a read its own file list forbids, and `read_budget` scores the
# overspend only AFTER the round has spent it. Measured 2026-11-24: C1d 15,684 < 21,700,
# C2a 12,446 < 17,301, C2b 12,060 < 16,049, C2c 7,757 < 13,336 -- and C4b scored FAIL on
# `read_budget` with all 5 of its postchecks green, landing in NEEDS-REVIEW.
_r2 = "include/Constants.hpp"
_r2sz = len(Path(_r2).read_text(encoding="utf-8", errors="replace")) // 4
_m5 = _rqman("PHASE_R5.md",
             f"```step0\nITEM: T1\nREAD_BUDGET: {_rreal} whole ({_rsz:,}) and {_r2} "
             f"whole ({_r2sz:,}). Estimated read 10 tok.\n```\n")
_floor = RQ.whole_read_sum(HC.live_blocks(_m5)[0])
bad.append(("requote raises an `Estimated read` under its own whole-read sum to the floor",
            len([r for r in RQ.plan(_m5) if r.get("kind") == "estimate"]) == 1
            and bool(RQ.rewrite(_m5)) and f"Estimated read {_floor:,} tok" in _m5.read_text(),
            f"floor {_floor:,} vs the manifest's 10 -- the true total is the whole-read "
            "set PLUS the prose range allowances, so the sum is a provable LOWER bound: "
            "raising to it can only make the number less wrong, never an overstatement"))
bad.append(("requote leaves an `Estimated read` AT the floor alone -- it never inflates",
            RQ.plan(_m5) == [] and RQ.rewrite(_m5) == []
            and f"Estimated read {_floor:,} tok" in _m5.read_text(),
            "a tool that raises the budget every run has no budget: it inflates the "
            "number until the round is licensed to read the whole window, which is "
            "B6b's death (242,328 tok read, leg died mid-round, work discarded)"))
shutil.rmtree(_rq, ignore_errors=True)

# ---------------------------------------------------------------------------
# (vv) NO LIVE FILE MAY NAME A DEAD ENDPOINT. The coder moved 8989 -> 8787 on 2026-11-24 and
# the literal was living in TWELVE places: the harness, .hetero.env, the coder role's own
# providers.json, the strata launcher, and eight docs. A role config that names a dead port
# makes every coder leg die on a connection error; a doc that names one sends the next window
# curling a socket that answers nothing. The scan covers ENDPOINT SHAPES ONLY --
# `localhost:N`, `://h:N`, `--port N`, `"port": N`, `:N/v1`. A bare `:N` was tried and matches
# source line numbers (`src/Replay.cpp:1033`): 15 false positives across 68 files, and a gate
# with that noise rate is a gate that gets switched off. History is excluded by name (trap 17).
_EP_RE = re.compile(r'localhost:(\d{4,5})|://[^\s:/"]+:(\d{4,5})|--port\s+(\d{4,5})'
                    r'|"port":\s*(\d{4,5})|:(\d{4,5})/v1')
_EP_HISTORY = (".summaries/0.4/",)
_EP_APPENDONLY = {".summaries/0.5/LEDGER.md", ".summaries/0.5/LEDGER.archive.md",
                  ".summaries/0.5/PHASE_LEDGER.md", ".summaries/0.5/PHASE_LEDGER.archive.md",
                  ".summaries/0.5/METRICS.jsonl", ".summaries/0.5/PHASE_METRICS.jsonl"}
def _ep_allowed():
    """The ports a live file may name -- derived, so moving the port moves the gate."""
    return {str(H.CODER_URL.rsplit(":", 1)[-1].split("/")[0]),
            str(H.PLANNER_URL.rsplit(":", 1)[-1].split("/")[0]),
            "28989",     # the selftest's dedicated fixture port; never a production one
            "1234"}      # LM Studio, named only in prose about the RETIRED design
def _ep_live_files():
    out = subprocess.run(["git", "--no-pager", "ls-files"], cwd=str(_HERE),
                         capture_output=True, text=True).stdout.splitlines()
    return [f for f in out
            if not f.startswith(_EP_HISTORY) and f not in _EP_APPENDONLY
            and (f.startswith("hetero_") or f.startswith("hetero/")   # the harness moved into
                 or f == ".hetero.env"                                # hetero/{bin,lib} on
                 or f == "hetero/.hetero.env"                         # 2026-11-26; a filter that
                 or f.startswith(".summaries/0.5/"))                  # matched only the old root
            and f.endswith((".py", ".sh", ".md", ".env"))]
def _ep_scan(files, allowed=None):
    allowed = _ep_allowed() if allowed is None else allowed
    hits = []
    for rel in files:
        p = _HERE / rel
        if not p.exists():
            continue
        for n, line in enumerate(p.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
            for m in _EP_RE.finditer(line):
                port = next(g for g in m.groups() if g)
                if port not in allowed:
                    hits.append((rel, n, port))
    return hits
_dead = "8989"
_live_port = str(H.CODER_URL.rsplit(":", 1)[-1].split("/")[0])
_epd = Path(tempfile.mkdtemp(dir=str(_HERE)))
_ep_shapes = [
    ("a curl to a dead host", f"curl -s localhost:{_dead}/v1/models"),
    ("a baseUrl to a dead host", f'"baseUrl": "http://localhost:{_dead}/v1"'),
    ("a launcher --port that is dead", f"serve/server.py --port {_dead}"),
    ("a config port field that is dead", f'"port": {_dead},'),
]
for _i, (_nm, _body) in enumerate(_ep_shapes):
    _f = _epd / f"hetero_stale{_i}.py"
    _f.write_text(_body + "\n", encoding="utf-8")
    _rel = str(_f.relative_to(_HERE))
    bad.append((f"the endpoint scan flags a dead port in {_nm} (red without the gate)",
                [h[2] for h in _ep_scan([_rel])] == [_dead],
                "the 8989 -> 8787 move left the literal in 12 files; a role config naming a "
                "dead port kills every coder leg on a connection error"))
    _f.write_text(_body.replace(_dead, _live_port) + "\n", encoding="utf-8")
    bad.append(("the endpoint scan passes the same shape on the LIVE port (opposite half)",
                _ep_scan([_rel]) == [],
                "a scan that fires on every file is a scan that gets bypassed; the fix must "
                "be green when the port is right, not merely red when it is wrong"))
bad.append(("the endpoint scan's allow-list is DERIVED from hetero_lib.CODER_URL",
            _live_port in _ep_allowed() and _dead not in _ep_allowed(),
            "a hard-coded allow-list rots the day the port moves -- the gate must follow the "
            "source of truth, which is the whole point of making CODER_URL env-overridable"))
_ep_hist = [f for f in (".summaries/0.4/handoff_prompt.md", ".summaries/0.4/LEDGER.md")
            if (_HERE / f).exists() and _dead in (_HERE / f).read_text(encoding="utf-8")]
# The exclusion is non-vacuous in the ONLY direction that means anything: scanning history
# WOULD flag it (so something real is being skipped), and the live list really skips it.
# Asserting `_ep_scan(history) == []` was my first attempt and is backwards -- it demands the
# history be clean, which is the opposite of why it is excluded.
_ep_hist_hits = _ep_scan(_ep_hist)
bad.append(("the endpoint scan EXCLUDES history, and the exclusion is NON-VACUOUS",
            bool(_ep_hist) and all(f not in _ep_live_files() for f in _ep_hist)
            and [h[2] for h in _ep_hist_hits] and all(h[2] == _dead for h in _ep_hist_hits),
            f"{_ep_hist} contain :{_dead} (measured {len(_ep_hist_hits)} hits) so the skip is "
            "real, not vacuous (trap 17: the 0.4 ledger quotes :8989 inside a quoted prompt, "
            "and rewriting it would be correcting history)"))
_ep_repo = _ep_scan(_ep_live_files())
bad.append(("the endpoint scan finds NO dead endpoint in the live tree",
            _ep_repo == [],
            f"{_ep_repo[:6]} -- a live file names a port that is not the planner's, the "
            "coder's, or the fixture's"))
bad.append(("the live file set the scan covers is BIG enough to matter",
            len(_ep_live_files()) >= 40,
            f"{len(_ep_live_files())} files -- a scan over 3 files proves nothing about the "
            "docs, which is where 8 of the 12 stale literals were"))
shutil.rmtree(_epd, ignore_errors=True)

_ctl_mf.unlink(missing_ok=True)

# ---------------------------------------------------------------------------
# (ww) the kill must record the machine's state. The queue's interruptions have recorded
# causes (DEADLINE, STALL, no_run_result) and a standing hypothesis -- "the model servers
# eat the RAM, so the leg swaps, so it hits its wall" -- that has been argued for days and
# NEVER TESTED, because the ledger records only WHY the harness killed a leg, never what
# the box looked like at that instant. Measured 2026-11-26 the hypothesis is unsupported:
# 0 CPU oom-kill records, PSI memory avg300 0.00, and a full fresh configure + `cmake
# --build -j8` + 662-test suite bottoms at 4.42 GB MemAvailable (mean 6.72 GB, 143 samples)
# and passed 662/662. So the fix is not "tune the RAM", it is "stop guessing": sample at
# the kill, in the reason string, so the next launch answers this with data.
_ms = P.mem_sample()
bad.append(("mem_sample returns a line, not an exception, on the real box",
            isinstance(_ms, str) and len(_ms) > 20 and "RAM avail" in _ms,
            f"got {_ms!r} -- a probe that raises inside the watchdog would replace the "
            "kill reason with a traceback and lose the reason it exists to record"))
bad.append(("mem_sample reports NUMBERS, not just labels (non-vacuous)",
            any(ch.isdigit() for ch in _ms.replace("GPU", "")) and "GB" in _ms,
            f"got {_ms!r} -- a probe that prints 'RAM avail ? GB, swap ?' every time is a "
            "probe that records nothing and looks alive"))
bad.append(("mem_sample survives a box with NO nvidia-smi (the portability half)",
            (lambda real_which: (setattr(P.shutil, "which", lambda n: None),
                                 (lambda s: isinstance(s, str) and "RAM avail" in s)(P.mem_sample()),
                                 setattr(P.shutil, "which", real_which))[1])(P.shutil.which),
            "the queue runs on boxes without NVIDIA tooling; a watchdog probe that raises "
            "there kills the leg's record, not the leg"))
bad.append(("the kill site APPENDS the sample to the reason, so it reaches the ledger",
            'killed["why"] += f"  [{mem_sample()}]"' in
            Path(__file__).with_name("hetero_phase.py").read_text(encoding="utf-8"),
            "recording it only in the printed line loses it: the reason string is what "
            "verdict_of puts in the acceptance row and what the ledger keeps"))
bad.append(("the sample is taken at the KILL, not at leg start (the point of the probe)",
            Path(__file__).with_name("hetero_phase.py").read_text(encoding="utf-8")
            .split('if killed.get("why"):')[1].split("os.killpg")[0].count("mem_sample()") == 1,
            "a sample taken at leg start records the state BEFORE the pressure built, which "
            "is the one moment that proves nothing -- the whole value is the instant of death"))

# ---------------------------------------------------------------------------
# (yy) server downtime accounting (2026-12-03). The layer split's ONLY cost is the reload at
# a handover -- --idle-unload gives the idle server's VRAM back and each server's
# --before-load hook unloads the peer, so the model is absent for tens of seconds. The split
# cannot be traded against one-model-per-card without that number, and the ledger recorded
# only leg seconds, which hides a 40 s reload inside a 4,883 s leg. Same class as (ww):
# stop guessing, sample. The probes inherit mem_sample's contract -- return, never raise,
# report numbers -- because a probe that raises inside the watchdog replaces the leg's record
# with a traceback, and the queue runs with the servers down.
_av = P.server_availability()
bad.append(("server_availability returns BOTH roles as bools, never raises",
            isinstance(_av, dict) and set(_av) == {"planner", "coder"}
            and all(isinstance(v, bool) for v in _av.values()),
            f"got {_av!r} -- a role missing from the dict is downtime that is never counted"))
bad.append(("server_availability reads a DEAD server as down, not as an exception",
            # The dead ports are COMPUTED, not literals: the endpoint gate at (xx) scans the
            # live tree for a URL naming a port off hetero_lib's allow-list, and this file is
            # in that tree. A hard-coded loopback URL on an off-list port here is a dead
            # endpoint the gate is right to flag -- it is exactly the stale-literal class the
            # gate exists to catch. Deriving it from the live port keeps the test's meaning
            # and keeps the gate green.
            (lambda op, oc, dp, dc: (setattr(P.H, "PLANNER_URL", f"http://127.0.0.1:{dp}"),
                                     setattr(P.H, "CODER_URL", f"http://127.0.0.1:{dc}"),
                                     (lambda d: isinstance(d, dict) and set(d) == {"planner", "coder"}
                                      and all(v is False for v in d.values()))(P.server_availability()),
                                     (setattr(P.H, "PLANNER_URL", op), setattr(P.H, "CODER_URL", oc))
                                     )[-1])(P.H.PLANNER_URL, P.H.CODER_URL,
                                            int(H.PLANNER_URL.rsplit(":", 1)[-1].split("/")[0]) + 1,
                                            int(H.CODER_URL.rsplit(":", 1)[-1].split("/")[0]) + 1),
            "the queue runs legs while a server is mid-reload and on boxes where one is "
            "dead; a probe that raises there loses the leg's record"))
bad.append(("duty_sample returns a non-empty line, never raises",
            isinstance(P.duty_sample(), str) and len(P.duty_sample()) > 5,
            f"got {P.duty_sample()!r}"))
bad.append(("duty_sample reports STATE, not just labels (non-vacuous)",
            any(w in P.duty_sample() for w in ("resident", "UNLOADED")),
            f"got {P.duty_sample()!r} -- 'planner ?; coder ?' every time is a probe that "
            "records nothing and looks alive"))
# The sum-vs-max trap: summing both roles and dividing by the leg produced "199.53% of an
# 8s leg" in the first live run. A percentage over 100 is a number that means nothing, and
# a metric nobody can read is a metric that gets ignored.
_fd = P.format_downtime({"planner": 8.0, "coder": 8.0}, {"planner": 4, "coder": 4, "_total": 4}, 8.0)
bad.append(("format_downtime never reports a percentage above 100 (sum-vs-max)",
            "100.00%" in _fd and float(_fd.split("%")[0].split()[-1]) <= 100.0,
            f"got {_fd!r} -- summing both roles over a leg reads as >100%, which is the "
            "number that gets the metric thrown out"))
bad.append(("format_downtime separates wall impact from server-seconds",
            "wall impact" in _fd and "server-seconds" in _fd,
            f"got {_fd!r} -- the leg loses the MAX role, not the sum; conflating them "
            "overstates the cost of the split and kills the comparison it exists to make"))
bad.append(("format_downtime survives a zero-length leg (no ZeroDivisionError)",
            "%" in P.format_downtime({}, {}, 0.0),
            "a probe that raises on a 0 s leg kills the record of a leg that never started"))
bad.append(("run_stream ACCUMULATES downtime in a thread, not in the watchdog loop",
            "def _duty()" in Path(__file__).with_name("hetero_phase.py").read_text(encoding="utf-8")
            and "stop_duty.wait(DOWNTIME_SAMPLE_S)" in
            Path(__file__).with_name("hetero_phase.py").read_text(encoding="utf-8"),
            "the watchdog's 15 s loop shipped a false positive that killed B2c's leg at 745 s; "
            "instrumentation that perturbs its timing risks that failure mode again"))
bad.append(("the downtime reaches the LEDGER row, not only stdout",
            '"server_downtime"' in
            Path(__file__).with_name("hetero_phase.py").read_text(encoding="utf-8"),
            "the split's cost has to survive the run: the printed line is gone by morning, "
            "the metrics row is what the next comparison is made from"))
bad.append(("the mem_sample kill-site append is UNTOUCHED by the new append",
            Path(__file__).with_name("hetero_phase.py").read_text(encoding="utf-8")
            .split('if killed.get("why"):')[1].split("os.killpg")[0].count("mem_sample()") == 1,
            "the control above pins it; a refactor that folds the two appends into one "
            "silently deletes the memory record"))

# ---------------------------------------------------------------------------
# (zz) snapshot isolation for the read-only leg (2026-12-03, layer 1). planner() runs in
# ACT mode with --auto-approve true, so its read-only guarantee is a PARAGRAPH IN A PROMPT.
# Pointing the leg at a copy of the tree makes it a property of the filesystem, and it is
# what lets the planner of item N+1 run during the coder leg of item N: measured on this
# repo's 51 manifests, 57% of the 61 pipelining windows have the planner reading a file the
# coder is writing (src/StatsDashboard.cpp, src/GameRenderer.cpp, include/PresentationLayout
# .hpp -- the hot files the designed chains are built on), and a snapshot dissolves all 61
# without reordering a single item.
#
# THE CONTROL THAT MATTERS IS THE HARDLINK TRAP. `cp -al` is 47 ms and near-zero disk and it
# is WRONG: it shares inodes, and `echo >> f` / `open(f,"w")` / `open(f,"a")` write THROUGH
# the shared inode into the original. Measured on this box, appending to a hardlinked
# snapshot appended to src/StatsDashboard.cpp in the LIVE repo. Only new-file-then-rename
# writers (`sed -i`, most editors) break the link, so a hardlink snapshot leaks on some tools
# and not others -- a silent intermittent corruptor in a harness that grades a tree. The
# control below writes through the snapshot with open(f,"a") and pins the live tree clean.
_SX = Path(tempfile.mkdtemp(prefix="hetero-selftest-sched-"))
(_SX / "src").mkdir(parents=True)
(_SX / "build").mkdir()
(_SX / "out").mkdir()
(_SX / ".summaries" / "0.9").mkdir(parents=True)
(_SX / "src" / "Hot.cpp").write_text("int main(){return 0;}\n", encoding="utf-8")
(_SX / "build" / "junk.o").write_bytes(b"\0" * 4096)
(_SX / "out" / "junk.bin").write_bytes(b"\0" * 4096)
(_SX / ".summaries" / "0.9" / "PHASE_LEDGER.md").write_text("# ledger\n", encoding="utf-8")
import hetero_sched as Z  # noqa: E402

bad.append(("HETERO_SNAPSHOT is OFF by default (layer 1 is inert until asked for)",
            Z.enabled() is False,
            "a default-on snapshot changes the cwd of every planner leg on the box; it has "
            "to be opt-in until it has earned a run"))
with Z.isolated_cwd(str(_SX)) as _zc:
    bad.append(("OFF yields the live repo, byte for byte (zero behaviour change)",
                _zc == str(_SX), f"got {_zc!r}"))
os.environ["HETERO_SNAPSHOT"] = "1"
try:
    bad.append(("the flag reads as ON", Z.enabled() is True, "the env parse is the switch"))
    _snapdir = None
    with Z.isolated_cwd(str(_SX), tag="ctl") as _zc:
        _snapdir = Path(_zc)
        bad.append(("the snapshot carries the source the planner must read",
                    (_snapdir / "src" / "Hot.cpp").is_file(), f"got {_zc!r}"))
        bad.append(("the snapshot carries .summaries (the planner reads the ledger there)",
                    (_snapdir / ".summaries" / "0.9" / "PHASE_LEDGER.md").is_file(),
                    "excluding .summaries to shrink the copy would blind the planner"))
        bad.append(("build/ and out/ are EXCLUDED (755 MB of the 882 MB repo, regenerated)",
                    not (_snapdir / "build").exists() and not (_snapdir / "out").exists(),
                    "copying the build tree makes the snapshot 7x the cost for no benefit"))
        # THE hardlink control. open(f,"a") writes through a shared inode; a real copy cannot.
        with open(_snapdir / "src" / "Hot.cpp", "a") as _f:
            _f.write("// selftest wrote through\n")
        bad.append(("a write THROUGH the snapshot does NOT reach the live tree "
                    "(the `cp -al` trap: open(f,'a') writes through a shared inode)",
                    "// selftest wrote through" not in
                    (_SX / "src" / "Hot.cpp").read_text(encoding="utf-8"),
                    "hardlinks share inodes, so the cheap snapshot corrupts the tree it is "
                    "supposed to protect; only a real copy is safe"))
        bad.append(("the write DID land in the snapshot (the control is non-vacuous)",
                    "// selftest wrote through" in
                    (_snapdir / "src" / "Hot.cpp").read_text(encoding="utf-8"),
                    "a control that passes because nothing was written anywhere proves nothing"))
    bad.append(("the snapshot is DELETED when the leg ends (no /tmp creep across 62 items)",
                _snapdir is not None and not _snapdir.exists(),
                "62 items a sprint, 127 MB each, kept forever, fills the disk by morning"))
finally:
    os.environ.pop("HETERO_SNAPSHOT", None)

bad.append(("a repo that cannot be snapshotted DEGRADES to the path it was given",
            (lambda g: g == "/definitely/not/a/repo")(
                Z.isolated_cwd("/definitely/not/a/repo").__enter__()),
            "a leg that refuses to run because a temp dir failed is worse than a leg with a "
            "read-write conflict -- the harness must never lose a leg to this"))

# The handoff must survive the snapshot: TASK.md is written by planner() from the LIVE cwd,
# not from the leg's cwd. If it were built from the leg's cwd, TASK.md would be written into
# the copy and deleted with it, and the coder would run on the PREVIOUS item's task -- a
# silent, plausible, catastrophic failure. Pinned on source, because showing it needs a real
# leg and a real leg costs 10-15 minutes of GPU.
_O = Path(__file__).with_name("hetero_orch.py").read_text(encoding="utf-8")
_pl = _O.split("def planner(")[1].split("\ndef ")[0]
bad.append(("planner() builds `handoff` from the LIVE cwd, not from the snapshot cwd",
            "handoff = Path(cwd) / HANDOFF_DIR" in _pl and "Path(leg_cwd)" not in _pl,
            "TASK.md written into the snapshot is deleted with it, and the coder silently "
            "runs the previous item's task"))
bad.append(("the snapshot cwd reaches ONLY the leg's own command",
            _pl.count("leg_cwd") == 2 and "prompt, leg_cwd" in _pl,
            f"got {_pl.count('leg_cwd')} uses -- it may appear only as the context manager's "
            "target and the _run argument; anywhere else and a live path is being swapped"))
bad.append(("the CODER leg is NOT snapshotted (it is the writer)",
            "isolated_cwd" not in _O.split("def coder(")[1].split("\ndef ")[0],
            "the coder's whole job is to change the tree; snapshotting it loses the work"))

# The layer-2 gate: soft files are safe to read while written, hot files are not.
bad.append(("the gate calls CMakeLists.txt SOFT and src/* HOT",
            Z.is_soft("CMakeLists.txt") and not Z.is_soft("src/Game.cpp"),
            "A5->B1a collides ONLY on CMakeLists.txt and is a safe window; calling it hard "
            "serializes a window that is free"))
bad.append(("the gate serializes a hot collision and NAMES the file",
            Z.window_is_safe({"ITEM": "W", "scope": ["src/Game.cpp"], "READ_BUDGET": ""},
                             {"ITEM": "R", "scope": [], "READ_BUDGET": "src/Game.cpp whole"})
            == (False, ["src/Game.cpp"]),
            "an unsafe window that names nothing cannot be argued with, and 'unsafe' with no "
            "reason is a flag that gets turned off"))
bad.append(("the gate passes a soft-only collision",
            Z.window_is_safe({"ITEM": "W", "scope": ["CMakeLists.txt"], "READ_BUDGET": ""},
                             {"ITEM": "R", "scope": [], "READ_BUDGET": "CMakeLists.txt whole"})
            [0] is True,
            "reading the build graph while a TU is added sees a list one line short, which is "
            "what the next configure does anyway"))
bad.append(("plan() is TOTAL: one row per consecutive pair, no dropped windows",
            len(Z.plan([{"ITEM": s, "scope": [], "READ_BUDGET": ""}
                        for s in ("A", "B", "C", "D")])) == 3,
            "a plan that silently drops a window pipelines something nobody reviewed"))

# ---- layer 3: the prefetch, the promotion, and the funding math (2026-12-03) ----
# The overlap only pays if four things are all true at once: the prefetch writes a task and
# NOTHING ELSE, the promotion refuses a task for the wrong item, the funding math notices
# that a leg was saved, and the whole thing is inert while the flag is off. Each of those is
# a separate control, because each fails independently and three of the four fail silently.
_S3 = Path(tempfile.mkdtemp(prefix="st-l3-"))
(_S3 / ".summaries" / "0.9").mkdir(parents=True)
os.environ["HETERO_HANDOFF_DIR"] = ".summaries/0.9"
_saved_pdir3 = P._PHASE_DIR_REL          # the house pattern: save, repoint, restore
P.set_phase_dir(".summaries/0.9")
_hd3 = _S3 / ".summaries" / "0.9"


def _stage(item_id: str, body: str) -> Path:
    p = _hd3 / P.pending_name(item_id)
    p.write_text(body, encoding="utf-8")
    return p


# The promotion is the one moment a SHARED TASK.md can carry the wrong contract. Measured
# 2026-11-24: C1c was dispatched with a TASK.md declaring C3a, the coder faithfully built
# C3a, and C1c scored FAIL on scope_complete + do_not_touch_clean + read_budget after two
# hours of GPU, leaving a tree that PREFLIGHT-halted C2a, C2b and C2c.
_stage("R2", "# TASK: R1 -- the PREVIOUS item\n" + ("y" * 300))
bad.append(("promotion REFUSES a staged task declaring the wrong item",
            P.promote_pending(str(_S3), "R2", verbose=False) is False
            and not (_hd3 / "TASK.md").exists(),
            "the C1c-built-C3a class: a prefetched task for the wrong item sends the coder "
            "to build a different feature, and the round is scored on the wrong SCOPE"))
bad.append(("a refused stage is LEFT for a human, not deleted",
            (_hd3 / P.pending_name("R2")).exists(),
            "deleting it destroys the evidence of what the planner actually authored"))
_stage("R2", "# TASK: R2\n" + ("z" * 40))
bad.append(("promotion REFUSES a task below the orchestrator's 120-char floor",
            P.promote_pending(str(_S3), "R2", verbose=False) is False,
            "a one-line TASK.md is the A1b class: it satisfies a smoke proof and destroys "
            "the contract the acceptance layer parses"))
_stage("R2", "# TASK: R2 -- shared text helper\n" + ("x" * 300))
bad.append(("a valid staged task PROMOTES, and the stage is CONSUMED",
            P.promote_pending(str(_S3), "R2", verbose=False) is True
            and (_hd3 / "TASK.md").read_text(encoding="utf-8").startswith("# TASK: R2")
            and not (_hd3 / P.pending_name("R2")).exists(),
            "a stage left behind is the next item's contract: promotion must be one-shot"))
bad.append(("promoting the same item twice is False",
            P.promote_pending(str(_S3), "R2", verbose=False) is False,
            "a second promotion means something re-staged a consumed task"))
# What a prefetch must NOT do. --verify builds the tree; the tree is the CURRENT item's
# coder's mid-edit tree. --vision spawns Xvfb and drives the app, contending the display
# and the GPU for a screenshot the running round does not need.
_L3LIB = Path(REPO) / "hetero" / "lib"
_it3 = {"ITEM": "R2", "TITLE": "t", "GOAL": "g", "BRIEF": "", "OPEN_DECISIONS": "",
        "postchecks": ["true"], "scope": [], "do_not_touch": [], "MILESTONES": [],
        "TIMEOUT": "", "VISION": "qa.py", "CHECK_CMD": "true", "COMMIT": "",
        "DRIVER": "", "STATUS": "", "READ_BUDGET": "", "DONE_WHEN": "",
        "FIRST_RED_TEST": "", "HANDOFF_DIR": ""}


class _A3:
    check_cmd = "true"
    max_rounds = 3
    timeout = 1800
    thinking = "high"
    verify = True
    strict = False
    skip_plan = False
    force = False
    stall_minutes = 15


_cmd3 = P.prefetch_cmd(_it3, _A3(), str(_S3), ".summaries/0.9", {}, "PHASE_R2.md",
                       P.pending_path(str(_S3), "R2"))
bad.append(("prefetch_cmd adds --plan-only and --task-out",
            "--plan-only" in _cmd3
            and _cmd3[_cmd3.index("--task-out") + 1] == str(P.pending_path(str(_S3), "R2")),
            "the prefetch must write a task and stop; without --plan-only it runs a full "
            "round, and a full round is a second coder leg on the tree"))
bad.append(("prefetch_cmd STRIPS --verify (it would build a mid-edit tree)",
            "--verify" not in _cmd3,
            "the baseline gate builds and tests the working tree, which during a coder leg "
            "is a tree under construction -- a prefetch that fails it reports a red gate the "
            "real round did not earn"))
bad.append(("prefetch_cmd STRIPS --vision (it spawns Xvfb during a coder leg)",
            "--vision" not in _cmd3,
            "vision_capture drives the app for screenshots; that contends the GPU and the "
            "display with the leg the round is actually scored on"))
bad.append(("--plan-only and --task-out exist in the orchestrator's CLI",
            "--plan-only" in (_L3LIB / "hetero_orch.py").read_text(encoding="utf-8")
            and "--task-out" in (_L3LIB / "hetero_orch.py").read_text(encoding="utf-8"),
            "prefetch_cmd emits flags the CLI must accept; a flag the parser rejects kills "
            "the prefetch at rc 2, silently, every sprint, and the pipeline never engages"))
# THE SEED. The contention rule "prefetch only when THIS item was prefetched" is self-
# defeating, and it passes every other control in this file: item 1 is never prefetched, so
# it prefetches nothing, so item 2 is never prefetched, so NOTHING EVER PIPELINES. A 6-item
# sprint simulates to 0 pipelined and 1.00x, forever, with every unit test green. The rule
# needs item 1 seeded, and only a control over the CHAIN catches a dead start.
def _chain(n, seed_first):
    pref, pipelined = False, 0
    for i in range(n):
        if pref:
            pipelined += 1
        pref = pref or (seed_first and i == 0)
    return pipelined


bad.append(("the pipeline chain REACHES STEADY STATE (the dead-start bug)",
            _chain(6, True) == 5 and _chain(6, False) == 0,
            "the contention rule without the item-1 seed pipelines nothing and every "
            "function-level control still passes -- the only thing that catches a dead "
            "start is a control over the chain"))
bad.append(("the item loop SEEDS the first item's prefetch",
            "allow=(_prefetched or _idx == 0)"
            in (_L3LIB / "hetero_phase.py").read_text(encoding="utf-8"),
            "the seed lives at the call site; if it is dropped the chain dies at item 1 "
            "and the layer silently becomes a no-op that still pays the snapshot cost"))

# The funding arithmetic. A promoted item pays NO planner leg, so it funds MORE rounds in
# the same wall clock; a prefetch pays a planner leg, so it must be CHARGED. Get either
# sign wrong and the item that was supposed to be faster is SIGKILLed mid-write -- the B2b
# class, where the manifest authorized 6 h of legs into a 3 h window.
bad.append(("a prefetched item PAYS FEWER legs and FUNDS MORE rounds",
            H.legs_for_item(3, prefetched=True) < H.legs_for_item(3)
            and H.rounds_fundable(3600, 1800, prefetched=True)
            > H.rounds_fundable(3600, 1800, prefetched=False),
            "the planner leg is already spent, so the item's remaining cost is max_rounds "
            "coder legs, not 1+max_rounds -- and the wall clock it saves buys a round back. "
            "If the funding math does not see it, a promoted item is capped at yesterday's "
            "round count and the pipeline buys nothing"))
bad.append(("the prefetch leg is CHARGED, and charging it never INCREASES the funding",
            H.prefetch_leg_seconds(1800) > 0
            and H.rounds_fundable(3600, 1800, prefetched=True)
            >= H.rounds_fundable(3600, 1800, prefetched=False),
            "the prefetch costs a planner leg on the PREVIOUS item's clock; charging it "
            "nowhere is how a funded round turns into a SIGKILL mid-write"))
bad.append(("the item loop passes prefetched= to BOTH funding calls",
            (_L3LIB / "hetero_phase.py").read_text(encoding="utf-8")
            .count("prefetched=_prefetched") >= 2,
            "rounds_fundable and legs_for_item must agree; if only one sees the promotion, "
            "the printed leg budget and the enforced one disagree -- the arithmetic that "
            "killed B2b"))
bad.append(("--skip-plan is appended ONLY on a promoted item",
            (_L3LIB / "hetero_phase.py").read_text(encoding="utf-8")
            .count('if _prefetched:\n            # The task is on disk') == 1,
            "the promotion must be the ONLY thing that sets --skip-plan. build_cmd already "
            "passes --skip-plan through from the operator's own flag, and an unconditional "
            "append there dispatches every item on whatever TASK.md happens to be on disk -- "
            "the shared-file class this whole layer exists to avoid"))

bad.append(("the prefetch is BOUNDED by the current item's deadline",
            "deadline=run_deadline)"
            in (_L3LIB / "hetero_phase.py").read_text(encoding="utf-8")
            and "deadline=deadline,"
            in (_L3LIB / "hetero_phase.py").read_text(encoding="utf-8"),
            "join_prefetch runs at the item boundary, so an unbounded prefetch that "
            "outlives the coder leg blocks the boundary and pushes the item past its own "
            "wall clock -- the B2b class: a leg killed mid-write dirties the tree and "
            "self-cancels every item behind it"))

# Gating: no plan, no pipeline. A plan from an older sprint, or one never written, must not
# license an overlap.
bad.append(("an EMPTY plan approves NOTHING, and a missing plan loads as []",
            Z.window_approved([], "R1", "R2") is None
            and Z.load_plan(_S3 / "absent.jsonl") == [],
            "the safe direction: a missing plan costs overlap, never correctness"))
bad.append(("a hot window is never prefetchable",
            P.prefetchable({"ITEM": "R1", "scope": ["src/Game.cpp"], "READ_BUDGET": ""},
                           {"ITEM": "R2", "scope": [], "READ_BUDGET": "src/Game.cpp whole",
                            "DRIVER": "", "STATUS": ""}, str(_S3)) is False,
            "the read-write conflict is the reason this gate exists; a window that trips it "
            "must serialize, which is exactly what ran yesterday"))
bad.append(("a verify/manual item starts no prefetch (it has no planner leg)",
            P.prefetchable({"ITEM": "R1", "scope": [], "READ_BUDGET": ""},
                           {"ITEM": "R2", "scope": [], "READ_BUDGET": "",
                            "DRIVER": "verify", "STATUS": "done"}, str(_S3)) is False,
            "a verify item runs no planner leg, so a prefetch for it is a full round "
            "against a tree under construction"))

# 2026-12-04, the sprint that pipelined NOTHING. The plan printed "2 window(s), 2 safe
# (100%)", layer 3 declined every window, no `prefetch STARTED` line existed in any log, and
# the run could not say which gate closed. These controls pin the DIAGNOSIS, not just the
# outcome: a gate that cannot name the gate it failed is not debuggable, and a plan that
# reports one of two conditions is a plan that lies.
bad.append(("prefetch_why NAMES the driver gate (a silent bool cannot be debugged)",
            "verify" in P.prefetch_why(
                {"ITEM": "R1", "scope": [], "READ_BUDGET": ""},
                {"ITEM": "R2", "scope": [], "READ_BUDGET": "",
                 "DRIVER": "verify", "STATUS": "done"}, str(_S3)),
            "refactor1 phase A is ALL `DRIVER: verify` (R1/R2/R3 each declare it), so phase A "
            "cannot pipeline at all; the plan claimed 100% safe and the sprint delivered no "
            "speedup and no reason. Phase B (R4-R6, no DRIVER) is where overlap is available"))
_vrow = Z.plan([{"ITEM": "R1", "scope": [], "READ_BUDGET": ""},
                {"ITEM": "R2", "scope": [], "READ_BUDGET": "", "DRIVER": "verify",
                 "STATUS": "done"}])[0]
bad.append(("plan() marks a verify-driven window UNSAFE and names the reason",
            _vrow["safe"] is False and _vrow["conflict_free"] is True
            and "verify" in _vrow["reason"],
            "conflict-freedom is ONE of two conditions. The old plan reported only it, so it "
            "printed a 100% green light for a slate with nothing to overlap -- and the launch "
            "gate prints that plan to the operator"))
bad.append(("an APPROVED, conflict-free round->round window is allowed, by the empty string",
            (lambda _p: (_p.parent.mkdir(parents=True, exist_ok=True),
                         Z.write_plan(_p, [{"pair": "R1->R2", "safe": True, "hard": []}]),
                         P.prefetch_why(
                             {"ITEM": "R1", "scope": ["src/a.cpp"], "READ_BUDGET": ""},
                             {"ITEM": "R2", "scope": ["src/b.cpp"], "READ_BUDGET": "src/c.cpp",
                              "DRIVER": "", "STATUS": ""}, str(_S3)) == "")[-1])(
                P.sprint_plan_path(str(_S3))),
            "the allowed case must be allowed, and by \"\" -- not by absence, not by None"))

# The scope trap that made R1 unwinnable: 6/8 delivered, SKIPPED ['RESULT.md','work.patch'].
bad.append(("root RESULT.md is exempt ONLY when a RESULT_<ITEM>.md report is folded in",
            M.is_non_deliverable("RESULT.md", True) is True
            and M.is_non_deliverable("RESULT.md", False) is False
            and M.is_non_deliverable("work.patch", False) is True
            and M.is_non_deliverable(".cache/hetero_phase/x/work.patch", False) is True,
            "R1 scored scope_complete 6/8 SKIPPED ['RESULT.md','work.patch'] -- refactor1 "
            "declares RESULT_R1.md, so root RESULT.md is harness-appended and the prompt "
            "forbids the coder rewriting it. C4b declares NO report and DOES owe root "
            "RESULT.md to a POSTCHECK, so the rule must be conditional or it blinds the gate"))
bad.append(("the exemption does NOT reach a phase-dir RESULT_<ITEM>.md (the sprint's product)",
            not M.is_non_deliverable(".summaries/refactor1/RESULT_R3.md")
            and not M.is_non_deliverable("RESULT_R3.md")
            and not M.is_non_deliverable("src/StatsDashboard.cpp"),
            "the round's OWN report IS a delivery obligation. A basename match would exempt "
            "the very file this sprint exists to write, and the gate would certify nothing"))
_nd_lit, _nd_glob, _nd_ex = M.scope_required(
    str(_S3), "## Files in scope\n- `src/a.cpp` — real work\n- `RESULT.md` — harness-owned\n"
              "- `work.patch` — halted artifact\n\nWrite `.summaries/0.9/RESULT_R1.md` — the "
              "harness folds it into root RESULT.md after the leg\n")
bad.append(("scope_required splits the undeliverable OUT of the demand, and REPORTS it",
            _nd_lit == ["src/a.cpp"] and sorted(_nd_ex) == ["RESULT.md", "work.patch"]
            and M.appends_report("Write `.summaries/0.9/RESULT_R1.md`") is True
            and M.appends_report("write root RESULT.md only") is False,
            "the denominator must shrink AND the exemption must be named in the acceptance "
            "line: a gate that quietly drops rows from its own denominator certifies nothing"))

# 2026-12-04, the run I BROKE. The queue dispatches `hetero_phase.py --only <ITEM>`, so the
# driver's slate is ONE item. `items[idx + 1]` in start_prefetch therefore raised IndexError
# on EVERY real round: R4, R5 and R6 each died twice (pass0 + retry pass1) in ~1s and never
# ran. R1-R3 survived only because `DRIVER: verify` returns before the prefetch is reached.
# The bounds check must precede the indexing, and the control must cover the SINGLE-item
# slate the queue ACTUALLY builds -- not only the multi-item slate the unit tests imagine.
_one_item_slate = [{"ITEM": "R1", "scope": [], "READ_BUDGET": "", "DRIVER": "",
                    "STATUS": "", "TIMEOUT": "", "GOAL": "", "title": "",
                    "manifest": "PHASE_R1.md"}]
_saved_pipe = os.environ.get("HETERO_PIPELINE")
os.environ["HETERO_PIPELINE"] = "1"          # exercise the bounds gate, not the off gate
try:
    _sp_last = P.start_prefetch(0, _one_item_slate, None, str(_S3), str(_S3), {},
                                Path(_S3), allow=True)
    _sp_raised = False
except IndexError:
    _sp_last, _sp_raised = None, True
finally:
    if _saved_pipe is None:
        os.environ.pop("HETERO_PIPELINE", None)
    else:
        os.environ["HETERO_PIPELINE"] = _saved_pipe
bad.append(("start_prefetch on a SINGLE-item slate returns None -- it does not raise",
            _sp_last is None and _sp_raised is False,
            "len(items)==1 is the NORMAL case, not an edge case: the queue dispatches one "
            "item per driver. A print that needs items[idx+1] must sit behind the guard, and "
            "the crash cost R4, R5 and R6 a full pass each (6 driver deaths, 2026-12-04)"))
bad.append(("start_prefetch on the LAST item of a multi-item slate returns None too",
            P.start_prefetch(1, [{"ITEM": "R1"}, {"ITEM": "R2"}], None, str(_S3), str(_S3),
                             {}, Path(_S3), allow=True) is None,
            "the same guard, the case the unit tests would have imagined on their own"))

# --------------------------------------------------------------------------- postcheck memo
# The launch gate's audit replays EVERY item's postchecks over ONE unchanged tree, and the
# manifests share commands: on the refactor1 slate, 32 invocations for 26 unique commands,
# and the full suite `ctest -E "Bench|Slow"` ran FIVE times (76.9 s each, measured). The memo
# collapses that, and its whole safety case is the tree signature -- so the controls below are
# about the signature, not about the speed. Two real bugs were caught here while writing it:
# git that "succeeds" with EMPTY output yields the sha1 of nothing (a CONSTANT key), and
# `git status --porcelain` reports PATHS, never CONTENT, so an in-place edit of a tracked file
# leaves the key unchanged and serves the previous round's green verdict.
_memo_repo = Path(tempfile.mkdtemp(prefix="hetero_memo_"))
for _a in (["git", "init", "-q"], ["git", "config", "user.email", "t@t"], ["git", "config", "user.name", "t"]):
    subprocess.run(_a, cwd=str(_memo_repo), check=False)
_memo_tracked = _memo_repo / "a.txt"
_memo_tracked.write_text("x\n", encoding="utf-8")
(_memo_repo / ".gitignore").write_text("build/\n", encoding="utf-8")
subprocess.run(["git", "add", "-A"], cwd=str(_memo_repo), check=False)
subprocess.run(["git", "commit", "-qm", "base"], cwd=str(_memo_repo), check=False)
_memo_cnt = Path(tempfile.gettempdir()) / "hetero_memo_count.txt"
_memo_cnt.write_text("0", encoding="utf-8")
_memo_cmd = f"bash -c 'echo $(( $(cat {_memo_cnt}) + 1 )) > {_memo_cnt}; true'"
_memo_item = {"postchecks": [_memo_cmd]}


def _memo_runs() -> int:
    return int(_memo_cnt.read_text(encoding="utf-8"))


def _memo_baseline(tag: str) -> None:
    """A tracked CONTENT edit makes the next call a guaranteed miss, so the counter reads 1.
    Counting from a reset counter WITHOUT changing the tree would score a legitimate cache
    hit as a failure -- the arithmetic bug in the first two drafts of this control."""
    _memo_tracked.write_text(f"# phase {tag}\n", encoding="utf-8")
    _memo_cnt.write_text("0", encoding="utf-8")
    P.run_postchecks(_memo_item, str(_memo_repo))


_memo_baseline("A")
P.run_postchecks(_memo_item, str(_memo_repo))
bad.append(("postcheck memo: same command + same tree runs ONCE, later rows are cache hits",
            _memo_runs() == 1 and P.run_postchecks(_memo_item, str(_memo_repo))[0]["cached"],
            f"runs={_memo_runs()}"))
_memo_baseline("B")
(_memo_repo / "build").mkdir(exist_ok=True)
(_memo_repo / "build" / "x.o").write_text("o", encoding="utf-8")
P.run_postchecks(_memo_item, str(_memo_repo))
bad.append(("gitignored build output does NOT invalidate the memo (ctest writes there every run)",
            _memo_runs() == 1, f"runs={_memo_runs()} -- >1 means the gate re-pays the suite"))
_memo_baseline("C")
_memo_tracked.write_text("# phase C\n# an in-place edit, same path, same porcelain flag\n",
                         encoding="utf-8")
P.run_postchecks(_memo_item, str(_memo_repo))
bad.append(("an IN-PLACE edit of a tracked file invalidates the memo -- porcelain alone does not",
            _memo_runs() == 2,
            f"runs={_memo_runs()} -- porcelain reports ` M a.txt` before AND after this edit; "
            "a key built from it serves the previous round's green verdict (the real bug)"))
_memo_baseline("D")
bad.append(("tree_sig on a NON-repo is UNREUSABLE, never the sha1 of nothing",
            P.tree_sig("/no/such/repo/xyzzy").startswith("untracked-")
            and P.tree_sig("/no/such/repo/xyzzy") != P.tree_sig("/no/such/repo/xyzzy"),
            "git exits non-zero with EMPTY stdout and subprocess.run does not raise; a "
            "constant key would share verdicts across every non-repo path on the box"))
bad.append(("tree_sig on a real repo carries a real HEAD",
            len(P.tree_sig(str(_memo_repo)).split("|")[0]) >= 7,
            "the key must be anchored to a commit, not to a guess"))
_os_pc = os.environ.get("HETERO_POSTCHECK_S")
os.environ["HETERO_POSTCHECK_S"] = "2"
_pc_hang = P.run_postchecks({"postchecks": ["bash -c 'sleep 30'"]}, str(_memo_repo))
bad.append(("a HANGING postcheck is recorded RED inside the ceiling, not left to hang",
            _pc_hang[0]["ok"] is False and _pc_hang[0]["exit"] == 124,
            f"exit={_pc_hang[0]['exit']} -- the manifests write `ctest -R \"Simulator:\"` with "
            "NO -j; measured 2026-12-04 it sat 7.5 min in the gate with nothing bounding it"))
if _os_pc is None:
    os.environ.pop("HETERO_POSTCHECK_S", None)
else:
    os.environ["HETERO_POSTCHECK_S"] = _os_pc
_pc_f1 = P.run_postchecks({"postchecks": ["bash -c 'false'"]}, str(_memo_repo))
_pc_f2 = P.run_postchecks({"postchecks": ["bash -c 'false'"]}, str(_memo_repo))
bad.append(("a FAILING postcheck is cached and stays RED on reuse",
            _pc_f1[0]["ok"] is False and _pc_f2[0]["ok"] is False and _pc_f2[0]["cached"],
            "memoizing only the green answers would make a red check re-run every item"))

# THE MEMO MUST CROSS THE PROCESS BOUNDARY. The launch gate runs SIX separate
# hetero_replay.py processes over one tree (gate 3: 0.5, 0.6, 0.7; gate 4: the audit and its
# control), so an in-process dict shares nothing between them. Measured on this repo: 290
# postcheck invocations across gates 3+4, 238 unique, and 4 of the repeats are the full suite
# at ~77 s each. The controls below run the check in a CHILD process, because a control that
# only exercises the in-process dict would have passed the first version, which did exactly
# nothing across processes.
_xp_cnt = Path(tempfile.gettempdir()) / "hetero_xproc_count.txt"
_xp_cnt.write_text("0", encoding="utf-8")
_xp_cmd = f"bash -c 'echo $(( $(cat {_xp_cnt}) + 1 )) > {_xp_cnt}; true'"
_xp_snip = (f"import sys,os;sys.path.insert(0,{str(_SRCDIR)!r});import hetero_phase as P;"
            f"r=P.run_postchecks({{'postchecks':[{_xp_cmd!r}]}},{str(_memo_repo)!r});"
            "print('CACHED' if r[0].get('cached') else 'RAN')")


def _xp_child() -> tuple[str, int]:
    o = subprocess.run([sys.executable, "-c", _xp_snip], capture_output=True, text=True,
                       timeout=120).stdout.strip()
    return ("CACHED" if "CACHED" in o else "RAN"), int(_xp_cnt.read_text(encoding="utf-8"))


_xp_state = _memo_repo / "a.txt"
_xp_state.write_text("# fresh phase\n", encoding="utf-8")   # guarantee a cold key
_xp_r1, _xp_n1 = _xp_child()
_xp_r2, _xp_n2 = _xp_child()
bad.append(("the postcheck memo crosses the PROCESS boundary (the gate runs six processes)",
            _xp_r1 == "RAN" and _xp_n1 == 1 and _xp_r2 == "CACHED" and _xp_n2 == 1,
            f"{_xp_r1} n={_xp_n1} then {_xp_r2} n={_xp_n2} -- n>1 means the child re-ran it"))
_xp_state.write_text("# a tracked edit between processes\n", encoding="utf-8")
_xp_r3, _xp_n3 = _xp_child()
bad.append(("a tracked edit between processes invalidates the DISK memo",
            _xp_r3 == "RAN" and _xp_n3 == 2, f"{_xp_r3} n={_xp_n3}"))
bad.append(("the memo file lives OUTSIDE the repo tree (a cache file in the tree is dirt, "
            "and dirt halts the clean-tree preflight)",
            not str(P.pc_cache_path(str(_memo_repo))).startswith(str(_memo_repo))
            and str(P.pc_cache_path(str(_memo_repo))).endswith(".json"),
            str(P.pc_cache_path(str(_memo_repo)))))

# The staged file must not halt the next item's preflight, and the exemption must be narrow.
bad.append(("TASK_<ITEM>.pending.md is bookkeeping, and TASK_<ITEM>.md is NOT",
            P.is_phase_bookkeeping(".summaries/0.9/TASK_R2.pending.md") is True
            and P.is_phase_bookkeeping(".summaries/0.9/TASK_R2.md") is False,
            "the stage is written into the handoff dir DURING a leg; if it is not exempt, "
            "every item after the first PREFLIGHT-halts on it -- the NIGHT_REPORT class"))
bad.append(("the Layer-2 plan file is exempt, and only under the name the writer emits",
            P.is_phase_bookkeeping(".summaries/0.9/SPRINT_PLAN.jsonl") is True
            and P.is_phase_bookkeeping(".summaries/0.9/SPRINT_PLAN.json") is False,
            "the exemption is written to match the emitted name; a plan named .json halts "
            "preflight and the sprint dies at item 2"))

# Inertness. The flag is off by default, and off must mean byte-for-byte yesterday.
bad.append(("the pipeline is OFF by default",
            os.environ.pop("HETERO_PIPELINE", None) is None
            and P.pipeline_enabled() is False,
            "this changes the ORDER legs run in; it must be opted into, and a default of on "
            "means every future sprint inherits an unreviewed scheduler"))
bad.append(("with the flag off, the promotion is never consulted",
            (_L3LIB / "hetero_phase.py").read_text(encoding="utf-8")
            .count("pipeline_enabled() and promote_pending") == 1,
            "the promotion is guarded by the flag AT THE CALL SITE, not only inside the "
            "function -- a promotion that runs while the flag is off consumes a stage "
            "nobody staged"))
# ---- the layer split makes an UNLOADED server the steady state; the gates must not block on it ----
# Two models spanning both cards cannot both be resident, so --idle-unload pages the idle
# server out and the before_load hook ping-pongs the cards. Measured 2026-12-03: the coder
# answered GET /models with HTTP 200 and {"data": []}, hetero_lib.fetch_models RAISED on the
# empty list, and hetero_healthcheck printed "Coder ... UNREACHABLE" and BLOCKED a sprint
# launch on a box that was perfectly healthy. A gate that fires on the state the design
# intends is trap 18's family. The fix must keep the gate REAL, so the controls below pin the
# dead-server case and the too-small-window case, not just the happy one.
_real_fetch, _real_meta, _real_health = H.fetch_models, H.fetch_model_meta, H.server_health
bad.append(("a DEAD server is still NOT 'answering' -- the gate keeps its teeth",
            H.server_answering("http://127.0.0.1:1") is False,
            "the whole point of the three-way probe is that DOWN must block; a probe that "
            "returns True for a dead port turns the healthcheck into a rubber stamp"))
H.fetch_model_meta = lambda *a, **k: (None, None)
try:
    H.server_health = lambda *a, **k: {"status": "ok", "max_context": 131072,
                                       "model": "coder", "loaded": False, "images": False}
    _n, _r, _ok, _note = H.context_headroom("http://127.0.0.1:1", "coder")
    bad.append(("an UNLOADED engine resolves n_ctx from /health and PASSES",
                _ok is True and _n == 131072 and "UNLOADED" in _note,
                "the coder's window drives coder_window(), the read budget and "
                "HETERO_CODER_ROOM; if the probe cannot answer while paged out, every "
                "launch blocks on a healthy box"))
    H.server_health = lambda *a, **k: {"status": "ok", "max_context": 4096,
                                       "model": "coder", "loaded": False}
    _n2, _r2, _ok2, _ = H.context_headroom("http://127.0.0.1:1", "coder")
    bad.append(("the /health fallback still FAILS a window too small for Act mode",
                _ok2 is False,
                "the fallback must not weaken the gate: a 4,096-token window cannot carry a "
                "source file plus a plan chunk, and it must block loaded OR unloaded"))
    H.server_health = lambda *a, **k: {}
    _n3, _r3, _ok3, _ = H.context_headroom("http://127.0.0.1:1", "coder")
    bad.append(("no /health and no meta block is still a FAIL",
                _ok3 is False,
                "the fallback is a fallback, not an amnesty: a server that reports nothing "
                "must not certify a context window it never showed"))
finally:
    H.fetch_models, H.fetch_model_meta, H.server_health = _real_fetch, _real_meta, _real_health
bad.append(("_probe_server consults server_answering before declaring UNREACHABLE",
            "if H.server_answering(url)"
            in (_L3LIB / "hetero_healthcheck.py").read_text(encoding="utf-8"),
            "the three-way verdict lives in the probe; without it an idle-unloaded server "
            "blocks every launch, which is the bug this block pins"))

os.environ.pop("HETERO_HANDOFF_DIR", None)
P.set_phase_dir(_saved_pdir3)
shutil.rmtree(_S3, ignore_errors=True)
shutil.rmtree(_SX, ignore_errors=True)

# ---------------------------------------------------------------------------
# (xx) the harness layout must RESOLVE, and the repo root must be CLEAN of harness files.
# The harness moved into hetero/{bin,lib} on 2026-11-26. The 0.6 record cites the old root
# paths 72 times -- in prose a coder reads and in POSTCHECK commands that run verbatim -- so
# the citations must keep resolving after the move. They resolve by FILE NAME in hetero/lib
# (or hetero/bin for a script), not by the literal path written in the prose, which is what
# lets a historical ledger line stay true while the file moves under it.
# The suite dying of `ValueError: substring not found` on its first run after the move is the
# proof that this class of break is real: a control reading harness SOURCE from the root read a
# 1.6 KB stub. Ten stubs bridged that gap for one commit and are now deleted, so the root is
# clean and THIS section pins it clean, red half included.
_LIBDIR = Path(REPO) / "hetero" / "lib"
_BINDIR = Path(REPO) / "hetero" / "bin"
_CITE_RE = re.compile(r"hetero_([a-z_]+)\.(py|sh)")
_live_manifests = sorted((Path(REPO) / ".summaries" / "0.6").glob("*.md"))


def _citations(files):
    """(cited-name, citing-file) for every harness path a live file names."""
    out = []
    for f in files:
        for nm, kind in _CITE_RE.findall(f.read_text(encoding="utf-8", errors="replace")):
            out.append((f"hetero_{nm}.{kind}", f.name))
    return out


def _resolves(cname):
    """A cited harness path resolves if the real file is in hetero/lib, or hetero/bin for a
    script. There is deliberately NO repo-root branch: the root holds no harness files, and a
    resolver that accepted one would silently bless a file that reappears there -- the layout
    control below is what owns that rule now."""
    return (_LIBDIR / cname).is_file() or (_BINDIR / cname).is_file()


_cited = _citations(_live_manifests)
_unresolved = sorted({c for c, _ in _cited if not _resolves(c)})
bad.append(("every harness path the 0.6 record cites RESOLVES under hetero/",
            bool(_cited) and not _unresolved,
            f"{len(_cited)} citations, unresolved: {_unresolved} -- a manifest citing a "
            "missing path sends a coder leg hunting for a file mid-round, on its read budget"))
bad.append(("the citation scan is NON-VACUOUS: it really reads the manifests",
            len(_cited) >= 40 and any(n == "hetero_healthcheck.py" for n, _ in _cited),
            f"scanned {len(_cited)} citations -- a scan that finds nothing reports a clean "
            "layout for a tree it never looked at (the 0/0 gate, in a new costume)"))


def _root_harness_files():
    """Every harness-named .py sitting at the repo root. Must be empty."""
    return sorted(p.name for p in Path(REPO).glob("hetero_*.py"))


bad.append(("the repo root holds NO harness files (everything is under hetero/)",
            not _root_harness_files(),
            f"found at root: {_root_harness_files()} -- a split layout is the worst version of "
            "this: two copies of a module, one of them stale, and a control that reads one "
            "while the queue runs the other. The 2026-11-26 move proved the cost -- five "
            "controls were silently disarmed by reading a root stub instead of the module"))


def _root_clean_red_half():
    """Put a harness-named file at the root and confirm the control names exactly that one.
    A def, not a lambda: the harness lint probe (`_undefined_attr_roots`) does not treat a
    lambda parameter as a binding, so `tmp.` reads as an undefined reference."""
    tmp = Path(REPO) / "hetero_ZZrootclean.py"
    tmp.write_text("# selftest fixture, deleted in the same breath\n", encoding="utf-8")
    try:
        return _root_harness_files() == ["hetero_ZZrootclean.py"]
    finally:
        tmp.unlink(missing_ok=True)


bad.append(("a harness file reappearing at the root IS caught (the red half)",
            _root_clean_red_half(),
            "the control must fire on a real break; a layout gate that only ever prints ok is "
            "the zero-denominator failure this project keeps dying of"))


# ---- the signature/invocation coupling -------------------------------------------------
# The move broke hetero_stop.sh SILENTLY. Its sweep signature was
#   `python3? (hetero_overnight|hetero_phase|hetero_orch)\.py`
# which demands the bare module name immediately after the interpreter. The launchers invoke
# `python3 "$LIB/hetero_overnight.py"`, so the real command line is
# `python3 /abs/hetero/lib/hetero_overnight.py` and the signature matched NOTHING. Measured
# here: old pattern 0 hits, fixed pattern 1 hit, on the launcher's own invocation. The operator
# would have run the stop script, been told there was no queue, and the queue would have kept
# running on the GPU -- a safety tool that silently stops matching is worse than none, because
# the operator believes the machine is stopped. The existing stop controls (it walks the tree,
# it signals the leg's own group, it leaves the servers alone, it kills inference for real) all
# passed, because they spawn their own fixture process. Nothing coupled the signature to the
# command line the launchers EMIT. That is the gap this closes: derive the invocation from the
# launcher source, never hard-code it, so the coupling cannot rot.
_DRIVERS = ("hetero_overnight.py", "hetero_phase.py", "hetero_orch.py")


def _stop_sweep_regex():
    m = re.search(r"^SWEEP='(.+)'$",
                  (_BINDIR / "hetero_stop.sh").read_text(encoding="utf-8"), re.M)
    return m.group(1) if m else ""


def _launcher_invocations():
    """The driver command lines the launchers actually emit, rebuilt from their own source."""
    out = []
    for name in ("hetero_launch06.sh", "hetero_launch.sh"):
        for line in (_BINDIR / name).read_text(encoding="utf-8").splitlines():
            m = re.match(r'\s*python3 "\$LIB/(hetero_[a-z_]+\.py)"', line)
            if m and m.group(1) in _DRIVERS:
                out.append(f"python3 {REPO}/hetero/lib/{m.group(1)} --manifest x --cascade")
    return out


_sweep_re = _stop_sweep_regex()
_inv = _launcher_invocations()
bad.append(("hetero_stop.sh's SWEEP matches the driver command lines the launchers EMIT",
            bool(_sweep_re) and len(_inv) >= 3 and all(re.search(_sweep_re, c) for c in _inv),
            f"regex={_sweep_re[:60]!r} invocations={len(_inv)} -- the operator's stop tool "
            "must find the queue the launcher starts, or the queue runs after a 'successful' stop"))
bad.append(("the `[^ ]*` in SWEEP is load-bearing: the bare-only signature matches NOTHING (red half)",
            bool(_inv) and not any(
                re.search(r"python3? (hetero_overnight|hetero_phase|hetero_orch)\.py", c)
                for c in _inv),
            "this is the exact pre-2026-11-26 pattern; if it ever matches the launcher's "
            "invocation again the coupling control has gone vacuous and is reporting a "
            "safety tool it never tested"))
bad.append(("SWEEP's own exclusions are present and name the right targets",
            # The exclusions are PROCEDURAL, not regex: the sweep reads each pid's cmd and
            # `case`-skips it. Asserting the regex excludes them would be asserting a rule the
            # script does not implement -- `python3 .../hetero_overnight.py --status` DOES match
            # SWEEP, and is dropped by the case, which is what protects the operator's shell.
            all(pat in (_BINDIR / "hetero_stop.sh").read_text(encoding="utf-8")
                for pat in ("*serve/server.py*", "*--status*", "*--dry-run*", "*hetero_stop.sh*"))
            # ...and the regex itself must never reach the servers or the script by name.
            and not re.search(_sweep_re, f"python3 {REPO}/hetero/lib/hetero_stop.sh")
            and not re.search(_sweep_re, "python3 /x/serve/server.py --serve"),
            "signalling serve/server.py kills the models; terminating a --status probe's "
            "process group kills the operator's terminal -- the ledger records exactly that "
            "self-kill from a hand-written pkill"))


# ---- every inter-module dispatch must point at a file that EXISTS ----------------------
# THE LAUNCH THAT DIED IN 3 SECONDS. After the root cleanup deleted the stubs, the queue
# dispatched all 11 items x 2 passes in ~3 s and every row read
# `NO-MEASUREMENT -- the driver exited 2 in 0.0s, appended no record ... and printed no cause
# line`. The models never received a request -- which is why the operator saw an idle GPU and
# asked. Cause, at hetero_overnight.py: `cmd = [sys.executable, "hetero_phase.py", ...]`: a
# BARE name, resolved against the queue's cwd, which is the repo root, where the file no
# longer exists. Python exits 2 on a missing script, and exit 2 with no output is exactly the
# signature the queue reports. Six sites had it: the queue's driver dispatch, the driver's
# CODER dispatch (hetero_phase.py:761), the driver's preflight gate (:1166), its requote call
# (:1133), an orch --help probe (:631), and two process signatures.
# WHY NOTHING CAUGHT IT: the suite's stop controls spawn their own fixture; the citation gate
# resolves names in prose, not argv; and the launcher's gates never exec the driver, because
# the launcher stops at --dry-run. The one path that runs the real dispatch chain is a real
# launch -- which is where it surfaced. This control closes that: it reads every module's
# SOURCE and demands that any harness module handed to an interpreter is built from a module
# directory, not a bare name.
_BARE_DISPATCH = re.compile(r"sys\.executable,\s*[\"'](hetero_[a-z_]+\.(?:py|sh))[\"']")
# The filter needs a WINDOW and it needs to skip prose. Measured 2026-11-26, the scan named
# 5 "bare dispatch sites", all in this file, all false: four are string literals inside the
# control (y)/(z) FIXTURE builders -- the files they write are dispatched with
# `cwd=str(_y)`/`cwd=str(_z)`, where the decoy file exists, which the control's own comment
# calls legitimate -- and the line-local `"cwd=str(_" not in l` test missed it because the
# cwd sits on the Popen several lines away from the literal. The fifth is a COMMENT quoting
# the old defect (`cmd = [sys.executable, "hetero_phase.py", ...]`) in the prose that
# explains why this control exists. A scan that fires on prose and on its own fixtures is a
# scan the operator switches off, and the red half below proves the real site is still named.
_bare = []
for _bf in _LIBDIR.glob("*.py"):
    _blines = _bf.read_text(encoding="utf-8").splitlines()
    for _bi, _bl in enumerate(_blines, 1):
        for _bn in _BARE_DISPATCH.findall(_bl):
            if _bl.lstrip().startswith("#"):
                continue                                    # prose is not a dispatch site
            if _bl.lstrip()[:1] in ("\"", "'"):
                # The bare name lives inside a STRING LITERAL being written INTO a fixture file
                # (the control (y)/(z) builders emit `subprocess.run([sys.executable,
                # 'hetero_phase.py'])` as the fixture's own source). That text runs with
                # cwd=<the temp fixture dir>, where the decoy file exists -- a real dispatch
                # site is CODE, never a quoted literal being emitted, so the quote is the
                # precise discriminator. The ±4-line cwd window below cannot reach it: the
                # Popen's `cwd=str(_y)` sits ~14 lines from the literal it writes.
                continue
            _bwin = "\n".join(_blines[max(0, _bi - 5):min(len(_blines), _bi + 4)])
            if "cwd=str(_" in _bwin:
                continue                                    # a fixture with its own decoy file
            _bare.append((_bf.name, _bi, _bn))
_bare = sorted(set(_bare))
bad.append(("no harness module dispatches a BARE harness filename (the 3-second-death bug)",
            not _bare,
            f"{len(_bare)} bare dispatch site(s): {_bare[:6]} -- a bare name resolves against "
            "the CALLER's cwd. After the root cleanup that file does not exist, python exits 2 "
            "with no output, and the queue reports NO-MEASUREMENT for every item in 0.0s while "
            "the models sit idle. Build the path from the module dir (HERE / LIBDIR)."))


def _bare_dispatch_red_half():
    """Write a scratch module in lib/ containing a bare dispatch, and confirm the scan names
    exactly it. A def, not a lambda: the harness lint probe (`_undefined_attr_roots`) does not
    treat a lambda parameter as a binding, so `tmp.` reads as an undefined reference."""
    tmp = _LIBDIR / "hetero_ZZbareshape.py"
    tmp.write_text("import sys, subprocess\nsubprocess.run([sys.executable, \"hetero_phase.py\"])\n",
                   encoding="utf-8")
    try:
        found = [n for l in tmp.read_text(encoding="utf-8").splitlines()
                 for n in _BARE_DISPATCH.findall(l)]
        return found == ["hetero_phase.py"]
    finally:
        tmp.unlink(missing_ok=True)


bad.append(("a bare dispatch introduced anywhere in lib IS caught (the red half)",
            _bare_dispatch_red_half(),
            "the scan must fire on a real break; a layout gate that only ever prints ok is the "
            "zero-denominator failure this project keeps dying of"))
def _cite_red_half():
    """Write a manifest that cites a module that exists nowhere, and confirm the scan names
    exactly that one. A def, not a lambda: the harness lint probe (`_undefined_attr_roots`)
    does not treat a lambda parameter as a binding, so `tmp.` reads as an undefined reference
    and the control trips the very gate it is testing."""
    tmp = Path(REPO) / ".summaries" / "0.6" / "PHASE_ZZscan.md"
    tmp.write_text("run `hetero_nosuchmod.py` and `hetero_phase.py`\n", encoding="utf-8")
    try:
        return [c for c, _ in _citations([tmp]) if not _resolves(c)] == ["hetero_nosuchmod.py"]
    finally:
        tmp.unlink(missing_ok=True)


bad.append(("a citation to a module that exists nowhere IS caught (the red half)",
            _cite_red_half(),
            "the check must fire on a real break; a layout gate that only ever prints ok is "
            "the zero-denominator failure this project keeps dying of"))
bad.append(("the launchers anchor the repo from their own location, not from cwd",
            all('REPO="$(cd "$SELF_DIR/../.." && pwd)"' in (_BINDIR / s).read_text(encoding="utf-8")
                for s in ("hetero_launch.sh", "hetero_launch06.sh")),
            "a launcher that cds to its own directory lands in hetero/bin, which is not a git "
            "root, has no .summaries and no CMakeLists -- every gate would run in the wrong "
            "tree, and a green gate would mean nothing"))
# ---- control (kk): a bash script run by a POSIX sh must still RUN ----
# The 2026-11-26 report: `sh hetero_stop.sh` printed
#     hetero_stop.sh: 66: set: Illegal option -o pipefail
# and stopped NOTHING. /bin/sh on this box is dash, and a failed builtin in dash is NOT
# fatal -- the script kept going and died later at `declare -A`, so the operator read one
# error line over a leg that was still generating tokens. That is the same reported
# failure (controls y, z) reached by a different door: not a wrong kill set, a script
# that never ran. The sibling launcher took the same hit (`sh launch-both.sh`, line 53),
# where the half-run died at `EXTRA=()` having started and stopped nothing.
#
# Locked both ways. Static: the re-exec guard must exist AND must PRECEDE the first
# `set -o pipefail` -- dash parses one command at a time, so a guard written after the
# bash-only line is decoration, it never executes. Dynamic: a real `sh` invocation of the
# stop script must reach its VERDICT line with no "Illegal option" anywhere, because a
# stop tool that reports silence is a stop tool that lies.
for _kn in ("hetero_stop.sh", "hetero_launch.sh", "hetero_launch06.sh"):
    _ksrc = (_BINDIR / _kn).read_text(encoding="utf-8")
    _kguard = re.search(r'if \[ -z "\$\{BASH_VERSION:-\}" \]; then', _ksrc)
    _kset = re.search(r"^set -\S+ pipefail", _ksrc, re.M)
    bad.append((f"{_kn} re-execs under bash when a POSIX sh runs it",
                _kguard is not None and _kset is not None
                and _kguard.start() < _kset.start()
                and 'exec bash "$0" "$@"' in _ksrc,
                "the script is bash-only (set -o pipefail, mapfile, declare -A, arrays, "
                "${BASH_SOURCE[0]}) and /bin/sh is dash: dash dies at the first of them, "
                "and a failed builtin there is non-fatal, so the script half-runs. The "
                "guard must sit BEFORE that line -- dash parses one command at a time, "
                "and `exec` replaces the shell before it reaches bash syntax"))
if _running:
    print("  SKIP  control (kk) dynamic: a real queue is running -- a stop test would kill it")
else:
    _kout = subprocess.run(["sh", str(_BINDIR / "hetero_stop.sh")], text=True,
                           capture_output=True, timeout=200)
    _kboth = _kout.stdout + _kout.stderr
    bad.append(("`sh hetero_stop.sh` reaches the VERDICT (the reported failure)",
                _kout.returncode == 0 and "VERDICT:" in _kout.stdout
                and "Illegal option" not in _kboth,
                f"rc={_kout.returncode} {_kboth.splitlines()[:2]} -- the operator's `sh` "
                "invocation has to stop the run, not print a dash error and leave the leg "
                "streaming tokens from the GPU server"))
# ---- control (yy): a leg's outer wall must never sit UNDER the budget the manifest funds ----
# Measured 2026-11-26, C2b: the manifest funds TIMEOUT 5400 per agent leg (hetero_phase.py:744
# says it in words: "The per-agent timeout for THIS item"), and hetero_orch's LEG_WALL_SECONDS
# constant -- 2700 -- governed, because BOTH leg call sites pass timeout= and no wall=. The
# coder was killed at 2,700 s of a funded 5,400 s leg: `LEG HIT ITS 2700s WALL (rc 124)`,
# 655,377 chars harvested, finish=no_run_result -- and the work was COMPLETE: postchecks 5/5
# GREEN, gate True, tests 680->686, 6 source files landed. It scored FAIL on
# `coder_finished_clean` (the harness's own kill) and `scope_complete` (RESULT.md never
# written, because the leg died writing it) and had to be RESCUED by hand at 5751d58. That is
# the B1a defect -- killed at the 30-minute mark, work complete, thrown away -- arriving
# through a SECOND door: the item_timeout cure raised the INNER timeout and this OUTER wall
# silently kept the old ceiling under it. A control over one of two clocks is a control over
# one of two clocks.
bad.append(("leg_wall_for raises the wall to the funded per-agent budget",
            O.leg_wall_for(5400) >= 5400 and O.leg_wall_for(1800) >= 2700,
            "a manifest that funds 5,400 s for a leg must not be killed at 2,700 -- C2b's "
            "COMPLETE round was, and the harness then scored its own kill as the coder's failure"))
bad.append(("leg_wall_for keeps a FLOOR when no budget is stated (the wall survives)",
            O.leg_wall_for(0) >= 2700 and O.leg_wall_for(None) >= 2700,
            "the wall exists to stop an UNBOUNDED leg (measured 2026-11-22: 3h17m, 130 tool "
            "calls, ZERO bytes written); raising it for funded legs must not delete it for the "
            "rest -- the raise is a floor, not a removal"))
_ow_all, _ow_wall = O._LEG_WALL_ENV, O.LEG_WALL_SECONDS
try:
    O._LEG_WALL_ENV, O.LEG_WALL_SECONDS = "600", 600
    _ow_clamp = O.leg_wall_for(5400)
    O._LEG_WALL_ENV, O.LEG_WALL_SECONDS = "0", 0
    _ow_off = O.leg_wall_for(5400)
finally:
    O._LEG_WALL_ENV, O.LEG_WALL_SECONDS = _ow_all, _ow_wall
bad.append(("an explicit HETERO_LEG_WALL_SECONDS is honoured EXACTLY (600 clamps, 0 disables)",
            _ow_clamp == 600 and _ow_off == 0,
            f"clamp gave {_ow_clamp}, 0 gave {_ow_off} -- the operator's knob is the one path "
            "that must keep the old hard behaviour, including the documented 0 = no wall"))
bad.append(("the leg call sites ROUTE THROUGH the helper (a fix they do not pass through fixes nothing)",
            re.search(r"wall_run\(cmd, leg_wall_for\(timeout\)", _src("hetero_orch.py")) is not None
            and "LEG_WALL_SECONDS if wall is None" not in _src("hetero_orch.py"),
            "the constant governed precisely BECAUSE the call sites passed timeout= and no "
            "wall=; a correct helper behind an unchanged call site is the same bug, green"))

# ---- control (zz): the read list must contain EVERY bullet TASK.md writes ----
# Measured 2026-11-26, C2b: TASK.md's "Read first" names the PRIOR ATTEMPT by ABSOLUTE path --
# `.../halted/C2b-20261126-130441/MANIFEST.txt` and `work.patch`, in the planner's own words
# "the PRIOR ATTEMPT, ~90% of the work", which is exactly how a seeded PARTIAL round is meant
# to be finished. The parser returned 22 entries and NEITHER of those two: PATHISH's first
# component `[\w.*-]+` cannot match the EMPTY component an absolute path starts with, and
# `.patch` was not in EXTS -- so the patch bullet was dropped twice over. `reads_from_read_list`
# then scored the coder for opening the two files TASK.md ordered it to open. A gate that fails
# OBEDIENCE teaches a coder to stop trusting TASK.md, and it fires on the one read a seeded
# round exists to do.
_zt = ("## Read first\n"
       "- `.summaries/0.6/PHASE_Z.md` lines 1-69 (whole, 7,556 B) -- the manifest.\n"
       "- `/home/x/.cache/hetero_phase/halted/Z-20261126-120000/MANIFEST.txt` lines 1-15 (1,850 B) -- prior verdict.\n"
       "- `/home/x/.cache/hetero_phase/halted/Z-20261126-120000/work.patch` lines 1-456 (whole, 24,302 B) -- the PRIOR ATTEMPT.\n"
       "- `include/Z.hpp` lines 30-60 (1,556 B) -- the idiom.\n")
_zrl = M.read_list_from_task(_zt)
bad.append(("read_list_from_task keeps ABSOLUTE bullets (the C2b shape)",
            any(p.endswith("MANIFEST.txt") for p in _zrl),
            f"{len(_zrl)} entries parsed: {_zrl[:3]} -- an absolute path starts with an empty "
            "component, which the old PATHISH could not match, so the bullet vanished silently"))
bad.append(("read_list_from_task keeps a `.patch` bullet (the second half of the same drop)",
            any(p.endswith("work.patch") for p in _zrl),
            f"{len(_zrl)} entries parsed -- `.patch` was not in EXTS, so the prior attempt's "
            "patch, the most load-bearing read of a seeded round, was invisible to the gate"))
bad.append(("the RED half: the old PATHISH really did reject an absolute path",
            re.match(r"^[\w.*-]+(?:/[\w.*-]+)*/?$",
                     "/home/x/.cache/hetero_phase/halted/Z-1/MANIFEST.txt") is None,
            "a control that cannot go red measures nothing -- this is the exact pattern that "
            "dropped the bullet, so the fix is provably the thing that closed it"))
_ztask = Path(REPO) / ".summaries/0.6/TASK.md"
_ztxt = _ztask.read_text(encoding="utf-8") if _ztask.exists() else ""
_znames = re.findall(r"`(/[^`]*halted/[^`]*)`", _ztxt)
_zreal = M.read_list_from_task(_ztxt)
bad.append(("the LIVE TASK.md's halted bullets are on the parsed list (real tree, not a fixture)",
            all(any(p == n for p in _zreal) for n in _znames),
            f"{len(_znames)} halted-path bullet(s) named in the live TASK.md, {len(_zreal)} "
            "entries parsed -- the gate must stop scoring obedience as a violation on the very "
            "tree that produced the report"))

bad.append(("the read-list fix does NOT widen the SCOPE guards (the junk token stays rejected)",
            not M._paths_in("~/.local/share/blackjack/saves/player_profile.json", bare=True)
            and not M._paths_in("/etc/passwd", bare=True),
            "PATHISH is the scope / do-not-touch guard. Widening IT to absolute paths -- the "
            "first draft of the read-list fix -- silently widens scope and lets a `~/.local/"
            "share/blackjack/saves/...` entry into a guard list. The fix belongs in "
            "read_list_from_task (ABS_PATHISH); control (bb)'s junk-token row is what caught "
            "the global version of this patch, which is why both halves are locked here"))

# ---- control (zzb): a declared `BY RANGE ONLY` ban must actually reach the gate ----
# Measured 2026-11-26: 0.6's manifests write the ban BARE --
#   `READ_BUDGET: src/StatsDashboard.cpp BY RANGE ONLY (file 14,136 tok): grep -n ...`
# and whole_ban_from_task took BACKTICKED TOKENS ONLY, so it returned [] for EVERY manifest
# probed (C1b, C1c, C1d, C2b) and `forbidden_whole_reads` printed "NO read-shape ban declared,
# so this gate watches nothing" across a slate that declares 8-11 bans per row. C2b then spent
# 109,830 tok -- 87% of the coder window, biggest src/GameRenderer.cpp, a file its own manifest
# names BY RANGE ONLY -- and the gate built to name that shape reported that NOTHING was
# declared. Same class as the empty scope set and the `0/0 unchanged ... ok` do-not-touch row in
# _paths_in's docstring: "nothing declared, nothing violated" passes every round, which is
# rule 0 inside the checker. Bare tokens are accepted ONLY when they resolve to a file under
# the repo, because a phantom in a BAN list fails a good round -- existence on disk is the
# filter that makes the ban real without letting it be invented.
_zz_repo = Path(tempfile.mkdtemp(prefix="hetero_ctl_zzb_"))
(_zz_repo / "src").mkdir(parents=True, exist_ok=True)
(_zz_repo / "src" / "Real.cpp").write_text("// real\n", encoding="utf-8")
_zz_txt = ("READ_BUDGET: src/Real.cpp BY RANGE ONLY (file 14,136 tok): grep -n 'drawProgressTab' then +/-60\n"
           "READ_BUDGET: src/Phantom.cpp BY RANGE ONLY (file 9 tok): grep -n 'x'\n")
_zz_parsed = M.whole_ban_from_task(_zz_txt, str(_zz_repo))
bad.append(("a BARE `BY RANGE ONLY` path that EXISTS reaches the gate (the vacuous gate goes live)",
            "src/Real.cpp" in _zz_parsed,
            f"parsed {_zz_parsed} -- the manifests write these lines bare, so backtick-only "
            "parsing returned [] for the whole slate while C2b spent 87% of the window"))
bad.append(("a BARE `BY RANGE ONLY` path that does NOT exist is NOT a ban (no phantom bans)",
            "src/Phantom.cpp" not in _zz_parsed,
            f"parsed {_zz_parsed} -- a phantom entry in a ban list fails a good round, the "
            "expensive direction _paths_in names; existence is the only safe filter"))
# The artifact the GATE is fed is TASK.md, NOT the manifest: acceptance() calls
# whole_ban_from_task(task_md, repo) (hetero_metrics.py:1220), and the PLANNER rewrites the
# manifest's `NEVER open` in its own words. Measured 2026-11-27 on the LIVE .summaries/0.6/TASK.md:
# the two manifest regexes matched ZERO lines of it, so `forbidden_whole_reads` printed "NO
# read-shape ban declared, so this gate watches nothing" for the very round whose own log
# records it reading `include/Game.hpp` WHOLE (68,516 ch) against a manifest that names that
# file in its NEVER-open list. Probing the MANIFEST is not enough -- a control that checks the
# file the gate is NOT fed goes green while production stays blind, which is this module's own
# rule 0. The gate's input is the artifact a control must probe.
_zz_task = ("- Do NOT open: `src/Real.cpp` whole (27,599 tok), include/Phantom.hpp (16,703 tok),\n"
            "  `include/nlohmann/json.hpp` (~230,000 tok, HTTP 400), anything under `build/`.\n")
_zz_task_parsed = M.whole_ban_from_task(_zz_task, str(_zz_repo))
bad.append(("a TASK.md-worded `Do NOT open:` path reaches the gate (shape D, the planner's wording)",
            "src/Real.cpp" in _zz_task_parsed,
            f"parsed {_zz_task_parsed} -- the shipped TASK.md writes the ban as `Do NOT open:` and\n"
            "  acceptance() parses TASK.md; a parser that knows only the manifest's wording watches\n"
            "  nothing, which is what let C2b read include/Game.hpp whole at 68,516 ch"))
bad.append(("a BARE `Do NOT open:` path that does NOT exist is NOT a ban (no phantom bans, shape D)",
            "include/Phantom.hpp" not in _zz_task_parsed,
            f"parsed {_zz_task_parsed} -- existence under the repo is the only safe filter; a\n"
            "  phantom in a BAN list fails a good round, the expensive direction _paths_in names"))
_zz_live = M.whole_ban_from_task((Path(REPO) / ".summaries/0.6/PHASE_C1c.md").read_text(encoding="utf-8"), REPO)
bad.append(("the LIVE slate declares real bans (the gate is not watching an empty set)",
            len(_zz_live) >= 3 and "src/StatsDashboard.cpp" in _zz_live,
            f"{len(_zz_live)} ban(s) parsed from PHASE_C1c.md -- an empty parse means the gate "
            "went silent again, and a silent gate is the defect, not a pass"))
_zz_gate = M.whole_ban_from_task((Path(REPO) / ".summaries/0.6/TASK.md").read_text(encoding="utf-8"), REPO)
bad.append(("the LIVE TASK.md -- the file acceptance() actually feeds the gate -- yields bans",
            len(_zz_gate) >= 3 and "include/Game.hpp" in _zz_gate,
            f"{len(_zz_gate)} ban(s) parsed from .summaries/0.6/TASK.md: {_zz_gate} -- this is the\n"
            "  artifact the gate reads, so it is the artifact that must be non-empty"))
shutil.rmtree(_zz_repo, ignore_errors=True)

# ---- control (cc): an on-screen check must measure the binary the GATES build ----
# Measured 2026-11-27 while reviewing the rescued C2b commit (5751d58). harness.py's BIN default
# was ONE hard-coded path -- `out/build/GCC 13.3.0 x86_64-linux-gnu/Blackjack2`, VS Code's dir --
# while every POSTCHECK, every `--check-cmd` and every harness gate builds `build/Blackjack2`. The
# README-documented invocation (`DISPLAY=:97 python3 tools/visual_check/check_challenges.py`)
# therefore measured a binary stamped 06:13 against code written 10:54-11:14: check_challenges.py
# reported 5/15 FAILED (C2 title ink 0, C4a/C4b gold 0, C9a AE 0) on work that is 15/15 GREEN
# against the binary the round built. A check pointed at a stale artifact reports on code that no
# longer exists -- the number is real and the conclusion is false, the same family as control (zzb)'s
# gate fed the wrong FILE. Newest-wins plus a printed path+mtime is the fix; the resolution is RUN
# here on a temp repo, because a control that only greps the source certifies the words, not the
# behaviour. (harness.py cannot be imported: it opens an X display at line 42.)
_hv_path = Path(REPO) / "tools" / "visual_check" / "harness.py"
_hv = _hv_path.read_text(encoding="utf-8") if _hv_path.is_file() else ""
bad.append(("the visual_check harness names `build/Blackjack2` -- the dir the gates build",
            '"build", "Blackjack2"' in _hv,
            "BIN defaulted to the single VS Code path, so the documented invocation measured a "
            "06:13 binary against 11:15 code and called green work 5/15 FAILED"))
bad.append(("the harness picks the NEWEST candidate and prints the path + mtime it measured",
            "getmtime" in _hv and "BIN=%s" in _hv,
            "a stale binary must be visible in the run's own output, not inferred after a FAIL"))
_hv_repo = Path(tempfile.mkdtemp(prefix="hetero_ctl_cc_"))
(_hv_repo / "build").mkdir(parents=True)
(_hv_repo / "out/build/GCC 13.3.0 x86_64-linux-gnu").mkdir(parents=True)
_hv_b = _hv_repo / "build" / "Blackjack2"
_hv_o = _hv_repo / "out/build/GCC 13.3.0 x86_64-linux-gnu/Blackjack2"
_hv_b.write_text("x\n", encoding="utf-8")
_hv_o.write_text("x\n", encoding="utf-8")
os.utime(_hv_b, (1_700_000_000, 1_700_000_000))
os.utime(_hv_o, (1_600_000_000, 1_600_000_000))
_hv_fn = re.search(r"def _default_bin\(\):.*?\n(?=\nBIN =)", _hv, re.S)
_hv_ns = {"os": os, "REPO": str(_hv_repo)}
if _hv_fn:
    exec(_hv_fn.group(0), _hv_ns)
    _hv_pick = _hv_ns["_default_bin"]()
    bad.append(("the NEWER binary wins (build/ newer than out/build/)",
                _hv_pick.endswith(os.path.join("build", "Blackjack2")),
                f"picked {_hv_pick} -- the gates build build/, so a stale VS Code dir must never win"))
    os.utime(_hv_b, (1_500_000_000, 1_500_000_000))
    os.utime(_hv_o, (1_900_000_000, 1_900_000_000))
    bad.append(("the newer out/build/ binary wins when it IS newer (no hard-coded preference)",
                _hv_ns["_default_bin"]().endswith("Blackjack2")
                and "out" in _hv_ns["_default_bin"](),
                f"picked {_hv_ns['_default_bin']()} -- the rule is newest, not a fixed dir"))
else:
    bad.append(("the harness exposes its binary resolution as a function (so it can be tested)",
                False, "no `def _default_bin()` found -- the choice is inline at import, untestable"))
shutil.rmtree(_hv_repo, ignore_errors=True)

bad.append(("no control reads harness SOURCE through REPO (a stub is 1.6 KB, not the module)",
            not re.search(r'Path\(REPO[,)]\s*[,/]\s*[\'"]hetero_[a-z_]+\.(py|sh)[\'"]',
                          _src("hetero_selftest.py")),
            "the move made this class of bug silent: a control reading source from the root "
            "reads a stub, so its substring test either raises or passes vacuously"))

# --------------------------------------------------------------------------------------------
# (zz) THE 2026-12-04 CRASH PREVENTION: the scope-size gate and the empty-completion fuse.
# R4 and R6 died of the same disease -- the task exceeded the model's capacity -- and the
# harness had the numbers for both and never multiplied them.
# --------------------------------------------------------------------------------------------
_REPO_ROOT = _SRCDIR.parent.parent
_ROOM = 126241
_ZDIR = Path(tempfile.mkdtemp(prefix="hetero-crash-"))
# Registered, not inline: the first two runs of this block CRASHED (NameError, then
# AssertionError from `_src` on a bin/ path) and left /tmp/hetero-crash-* behind, because an
# inline rmtree at the end of the block never runs when the block raises. hetero_sched uses
# atexit for exactly this reason.
atexit.register(shutil.rmtree, _ZDIR, True)


def _mkz(name, body):
    """A fixture file under a temp dir the block removes. The selftest leaves nothing behind."""
    p = _ZDIR / name
    p.write_text(body, encoding="utf-8")
    return p

# ---- B: the empty-completion detector, against the REAL transcripts that died ----
_r4p0 = Path.home() / ".cline-planner/state/sessions/1796395603360_2scgi/1796395603360_2scgi.messages.json"
_r4p1 = Path.home() / ".cline-planner/state/sessions/1796397713316_aj7et/1796397713316_aj7et.messages.json"
if _r4p0.exists() and _r4p1.exists():
    bad.append(("R4 pass0's real transcript IS detected: 36 tool turns, then content: []",
                P.transcript_empty_tail(str(_r4p0)) is True,
                "the signature that cost 2,042s; the detector must fire on the artifact that "
                "died, not only on a fixture shaped like it"))
    bad.append(("R4 pass1's real transcript is NOT detected: it froze MID-TOOL_CALL",
                P.transcript_empty_tail(str(_r4p1)) is False,
                "pass1's last turn carries tool_use, so it is the 2026-11-20 silent-stall "
                "signature and the 12-minute long fuse is the right answer. A detector that "
                "fires here is the B2c false positive that killed a live leg at 745s"))
bad.append(("a torn/partial transcript read returns False -- never a kill",
            P.transcript_empty_tail(str(_mkz("torn.json", "{trunca"))) is False,
            "the transcript is written by another process; a torn read is normal, and a "
            "control that fires on one is the false-positive class this watchdog died of"))
bad.append(("an assistant turn carrying tool_use is LIVE, not empty",
            P.transcript_empty_tail(str(_mkz("busy.json", _json.dumps(
                [{"role": "assistant", "content": [{"type": "tool_use"}]}])))) is False,
            "clite is working; only a turn with NO blocks at all is terminal"))
bad.append(("the watchdog gives the empty tail its OWN short fuse, not stall_seconds",
            "empty_seconds" in _src("hetero_phase.py")
            and "EMPTY-COMPLETION" in _src("hetero_phase.py")
            and "empty_seconds=args.empty_seconds" in _src("hetero_phase.py"),
            "one number cannot serve both signatures: 12 minutes suits the silent livelock "
            "and costs a whole 2,042s leg on a terminal empty completion"))

# ---- A: the scope-size gate, against the REAL manifests and their measured outcomes ----
_m6 = _REPO_ROOT / ".summaries/refactor1/PHASE_R6.md"
if _m6.exists():
    _d6 = Z.scope_size(_m6, "R6", str(_REPO_ROOT), _ROOM)
    bad.append(("R6's declared SCOPE is REFUSED: 106 files, 357% of the coder window",
                (_d6["verdict"], _d6["files"], _d6["pct"], _d6["split"]) ==
                ("REFUSE", 106, 357, 6),
                f"got {(_d6['verdict'], _d6['files'], _d6['pct'], _d6['split'])} -- R6 was "
                "dispatched at 357% of a window it cannot fit, overflowed, and died twice "
                "(10,941s, 761/870 lines of good work discarded)"))
    bad.append(("R6's scope is BOUNDED (its globs expand) -- not the prose escape hatch",
                _d6["unbounded"] is False,
                "the gate must size real globs; calling a computable scope 'unbounded' would "
                "let it hide behind the refusal path"))
bad.append(("a SCOPE entry naming no file is UNBOUNDED, and unbounded is REFUSED, never 0%",
            Z.scope_size(_m6, "NOPE", str(_REPO_ROOT), _ROOM)["verdict"] == "REFUSE"
            and bool(Z.scope_files(["any CODE line, string literal, macro body"],
                                   str(_REPO_ROOT))[1]) is True,
            "THE TRAP: the first probe of this gate scored R6 at 0% of room, because SCOPE "
            "entries are prose and prose does not glob. A gate reading 0% on the item that "
            "needs 357% converts 'unmeasured' into 'measured safe' -- worse than no gate"))
bad.append(("an unreadable manifest REFUSES rather than reporting a 0-token scope",
            Z.scope_size("/nonexistent/PHASE_X.md", "Z9", str(_REPO_ROOT), _ROOM)["verdict"]
            == "REFUSE",
            "parse_manifest raises SystemExit, which is a BaseException: `except Exception` "
            "lets it walk out of the launcher. Catching it must not fall through to 'OK'"))
bad.append(("'0.5/0.6' is a sprint label, not a directory -- rejected as a path",
            Z._is_pathish("0.5/0.6") is False and Z._is_pathish("src/*.cpp") is True,
            "the fragment came from 'the 0.5/0.6/0.7-touched src/*.cpp'. A fragment that "
            "globs to zero files silently under-counts a scope"))
for _ph in ("R1", "R2", "R3"):
    _mp = _REPO_ROOT / f".summaries/refactor1/PHASE_{_ph}.md"
    if _mp.exists():
        bad.append((f"{_ph} (DRIVER: verify, PASSED) is SKIPPED by the scope gate",
                    Z.scope_size(_mp, _ph, str(_REPO_ROOT), _ROOM)["verdict"] == "SKIP",
                    "a verify item runs NO coder leg, so no window can overflow. The first "
                    "version of this gate refused R2, which passed in 29.8s -- a false "
                    "positive on an item that cannot overflow a window it never opens"))
# `_src()` resolves under lib/ ONLY -- the launcher lives in bin/, so `_src` raises
# "harness source missing" on it. The suite caught exactly that on the first run of this
# control. `_BINDIR` (line 4195) is the house handle for bin/.
_lsrc = (_BINDIR / "hetero_launch_refactor1.sh").read_text(encoding="utf-8")
bad.append(("the launcher runs the scope gate as gate 6 and HALTs on REFUSE",
            "gate 6/6" in _lsrc and "scope_size" in _lsrc
            and "cannot fit the coder's window" in _lsrc,
            "a gate that computes a verdict nobody reads is a report, not a gate"))

# ---- the orphan sweep: a SIGKILLed leg strands its snapshot (262 MB measured) ----
_orph = Path(tempfile.gettempdir()) / "hetero-snap-ctl-orph"
_fresh = Path(tempfile.gettempdir()) / "hetero-snap-ctl-live"
for _d in (_orph, _fresh):
    shutil.rmtree(_d, ignore_errors=True)
    (_d / "src").mkdir(parents=True, exist_ok=True)
    (_d / "src" / "f.cpp").write_text("// x", encoding="utf-8")
import os as _os
_old = time.time() - (Z.SWEEP_AGE_S + 3600)
_os.utime(_orph, (_old, _old))
bad.append(("an ORPHANED snapshot older than the sweep age is reclaimed",
            Z._sweep_stale(verbose=False) >= 1 and not _orph.exists(),
            "measured on the R4 run: /tmp/hetero-snap-planner-y496lrpw and -p6kv4_i1 survived "
            "a whole sprint at 9,435 and 9,427 files -- 262 MB stranded, one per killed planner "
            "leg. atexit is registered in the orch SUBPROCESS, and the watchdog kills the leg's "
            "process group, so a SIGKILLed orch runs no atexit and the copy is simply left"))
bad.append(("a FRESH snapshot SURVIVES the sweep -- a live leg is never swept out from under",
            _fresh.exists(),
            "a prefetch leg's snapshot runs CONCURRENTLY by design; a sweep keyed on nothing "
            "would delete a snapshot a leg is reading, which is a corrupted planner leg, not a "
            "tidy /tmp. The age bound sits above the longest leg the funding math can authorize"))
shutil.rmtree(_orph, ignore_errors=True)
shutil.rmtree(_fresh, ignore_errors=True)

shutil.rmtree(_ZDIR, ignore_errors=True)

# ---------------------------------------------------------------------------
# (zz) THE R6 SPLIT. PHASE_R6.md's SCOPE expands to ~450,545 tok = 357% of the coder's
# 126,241-token window; it killed two legs (5,351s + 5,590s) and left 761/870 lines of
# gate-green work in a halted dir. It is now the dc420b1 salvage (10 files) plus six sized
# slices. These controls pin the properties that make the split correct, in the order the
# split can silently go wrong.
_REPO_R6 = _SRCDIR.parent.parent
_MANS_R6 = sorted(_REPO_R6.glob(".summaries/refactor1/PHASE_R6?.md"))
bad.append(("the parent PHASE_R6.md is out of the launcher's glob",
            not (_REPO_R6 / ".summaries/refactor1/PHASE_R6.md").exists(),
            "the parent scope is 357% of the window. If it stays in .summaries/refactor1/ "
            "as PHASE_R6.md the launcher's PHASE_R*.md glob picks it up and dispatches the "
            "impossible item alongside its six slices. It is archived as "
            "PHASE_R6.md.superseded -- a name the glob cannot match, history kept"))
_scoped, _prose = set(), []
for _m in _MANS_R6:
    for _b in P.parse_manifest(_m):
        for _e in (_b.get("scope") or []):
            if not any(c in _e for c in ("/", ".")):
                _prose.append(f"{_b.get('ITEM')}:{_e}")
            _scoped.add(_e)
bad.append(("no slice declares a PROSE scope entry", not _prose,
            f"prose entries: {_prose[:4]}. PHASE_R6.md's scope WAS prose -- 'the 0.5/0.6/0.7-"
            "touched src/*.cpp and include/*.hpp (see FINDINGS.md...)' -- and prose does not "
            "glob, so scope_size scored it 0 tokens = 0% of room = SAFE. The item that needed "
            "357% measured as the safest item on the slate. A gate that reads 0% on the "
            "impossible item is worse than no gate"))
# The universe the sweep owes: every src/*.cpp and include/*.hpp, minus nlohmann, minus the
# 10 files the dc420b1 salvage already swept.
_SWEEPED_R6 = {"include/GameKeyDispatch.hpp", "include/PresentationLayout.hpp",
               "include/Simulator.hpp", "include/TextDraw.hpp", "src/GameRenderer.cpp",
               "src/InputHandler.cpp", "src/Simulator.cpp", "src/StatsDashboard.cpp",
               "src/StrategyTrainer.cpp", "tests/test_simulator.cpp"}
_universe = {str(p.relative_to(_REPO_R6))
             for pat in ("src/*.cpp", "include/*.hpp") for p in _REPO_R6.glob(pat)
             if "nlohmann" not in str(p)} - _SWEEPED_R6
bad.append(("the six slices cover EVERY remaining file, exactly once",
            _scoped - {f".summaries/refactor1/RESULT_R6{c}.md" for c in "abcdef"} == _universe,
            f"slices cover {len(_scoped)} entries, universe is {len(_universe)} files. A file "
            "in no slice is a file the comment sweep never touches, and nothing downstream "
            "will notice -- the suite stays green over an unswept comment"))
_sizes = {}
for _m in _MANS_R6:
    _it = _m.stem[6:]                       # "PHASE_R6a".stem[6:] == "R6a" -- already the id
    _r = Z.scope_size(_m, _it, str(_REPO_R6), P.coder_window()[1])
    _sizes[_it] = _r
bad.append(("every slice fits the working ceiling, and none is scored unbounded",
            all(r["verdict"] == "OK" and not r["unbounded"] for r in _sizes.values()),
            " ".join(f"{k}={r['pct']}%" for k, r in sorted(_sizes.items()))
            + f" (ceiling 60% of {P.coder_window()[1]:,.0f} tok). Asking the gate for an item "
            "id the manifest has no block for must return REFUSE, not 0% -- this control's "
            "first version prefixed 'R6' onto 'R6a' and asked for R6R6a; the gate refused, "
            "which is the behavior the gate exists to have"))
# The vacuity trap: the salvage put `COMMENT-SWEEP:` in root RESULT.md. If a slice's
# postcheck greps that token, it passes off ANOTHER round's work, forever.
_salvage_tok = "COMMENT-SWEEP:"
_tok_per_slice = {}
for _m in _MANS_R6:
    _it = _m.stem[6:]
    for _l in _m.read_text(encoding="utf-8").splitlines():
        if "grep -q \"^COMMENT-SWEEP" in _l:
            _tok_per_slice[_it] = _l.split('grep -q "^')[1].split('"')[0]
bad.append(("each slice's postcheck token is its OWN, never the salvage's",
            len(_tok_per_slice) == 6 and all(v != _salvage_tok for v in _tok_per_slice.values()),
            f"tokens: {sorted(set(_tok_per_slice.values()))}. Root RESULT.md carries "
            "`COMMENT-SWEEP:` from the dc420b1 salvage, so a slice grepping that token goes "
            "GREEN BEFORE IT DOES ANY WORK -- a postcheck that cannot fail is not a postcheck"))
bad.append(("the launcher's phase D selects ALL slices, by pattern not by index",
            "PHASE_R6*.md" in (_SRCDIR.parent / "bin/hetero_launch_refactor1.sh")
            .read_text(encoding="utf-8"),
            "phase D was `${ALL_SLATE[@]:5:1}` -- a fixed offset. Splitting R6 into six files "
            "made it select ONE slice and silently drop five. An index slice is a promise "
            "about the future shape of a directory"))

_leaked = _deleted_tracked() - _START_DELETED
bad.append(("the selftest leaves no tracked file deleted", not _leaked,
            f"deleted by this run: {sorted(_leaked)} -- a control that creates a tracked file "
            "must restore the prior bytes, or a test run destroys real work"))

for name, detected, detail in bad:
    print(f"  {'DETECTED' if detected else 'MISSED  '} {name:<24} {detail}")
# Every fixture path must be gone: the selftest measures the checker, it must not leave
# anything in the tree.
_fixture_clear()
_fixture_undo(PERMANENT)
assert all(d for _, d, _ in bad), [n for n, d, _ in bad if not d]
print("\nALL CONTROLS PASS")