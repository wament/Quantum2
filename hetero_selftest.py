#!/usr/bin/env python3
"""Self-test for hetero_metrics: score the real B9 round, then prove every check CAN go red.

Run it after touching hetero_metrics.py:  ./hetero_selftest.py

Every control names a path that is ACTUALLY dirty in the tree. A control that removes a
clean path from the baseline is a no-op that "passes" for the wrong reason -- which is
exactly how the first version of this file was wrong, and how the checker's own
re.escape(title) bug (spaces escaped into `\\ `, a regex that cannot match a space) hid
until the controls were written.
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import hetero_metrics as M
import hetero_lib as H

REPO = str(Path(__file__).resolve().parent)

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

# ---- 2. reconstruct the B9 round's baseline and score it
live = M.baseline(REPO, "build")
HARD = M.not_touch_from_task(tmd)[0]
base = {"ts": "2026-11-16T12:13:43Z", "tests": 458, "md5": live["md5"],
        "porcelain": [p for p in live["porcelain"] if p != "tests/test_logger.cpp"],
        "watch": {p: M.file_hash(str(Path(REPO) / p)) for p in HARD}}
gate = {"requested": True, "passed": True, "rounds": 1,
        "check_cmd": "cmake --build build -j4 && ctest --test-dir build --output-on-failure"}
acc = M.acceptance(REPO, base, tmd, "build", gate, reads)
print("\n=== acceptance for the real B9 round ===")
for c in acc["checks"]:
    print(f"  {'ok  ' if c['ok'] else 'FAIL'} {c['name']:<23} {c['detail']}"
          + ("" if c["hard"] else "  (soft)"))
print("  touched:", acc["touched"])
print("  scope allowed:", acc["scope_allowed"])
print("  scope required:", acc["scope_required"],
      "-> undelivered:", acc["scope_undelivered"])
print("  verdict:", M.summary_line(acc))
assert acc["ok"], "the real B9 round must PASS"
assert acc["touched"] == ["tests/test_logger.cpp"], acc["touched"]

# ---- 3. prove the checks can go red (synthetic, in-memory only; no repo mutation)
# A control is only real if the file it names is ACTUALLY dirty in the tree: removing a
# clean path from the baseline is a no-op, and the first version of this test "passed" for
# exactly that reason. Every control below uses a path from live['porcelain'].
DIRTY = live["porcelain"]
print("\n=== negative controls ===")
print("dirty paths available:", len(DIRTY))
bad = []

# (a) a file touched outside the plan's scope: hetero_lib.py is dirty and NOT in scope
b2 = dict(base, porcelain=[p for p in DIRTY if p != "hetero_lib.py"])
a2 = M.acceptance(REPO, b2, tmd, "build", gate, reads)
bad.append(("out-of-scope edit", not a2["ok"], M.summary_line(a2)))

# (b) the gate red
a3 = M.acceptance(REPO, base, tmd, "build", dict(gate, passed=False, rounds=3), reads)
bad.append(("gate failed", not a3["ok"], M.summary_line(a3)))

# (c) test count went DOWN
b4 = dict(base, tests=470)
a4 = M.acceptance(REPO, b4, tmd, "build", gate, reads)
bad.append(("count dropped 470->461", not a4["ok"], M.summary_line(a4)))

# (d) a forbidden read
r5 = dict(reads, forbidden_hard=1)
a5 = M.acceptance(REPO, base, tmd, "build", gate, r5)
bad.append(("CONTEXT.md read", not a5["ok"], M.summary_line(a5)))

# (e) a do-not-touch file left dirty, isolated from the scope check: the synthetic plan
#     ALLOWS the path (so scope passes) and forbids touching it. The baseline hash for it
#     is deliberately wrong, so the round "changed" it -> state=changed -> FAIL.
iso_task = ("# TASK: isolation probe\n\n## Files in scope\n- `hetero_README.md`\n\n"
            "## Do NOT touch\n- `hetero_README.md`\n")
b6 = dict(base, porcelain=[p for p in DIRTY if p != "hetero_README.md"],
          watch={**base["watch"], "hetero_README.md": "deadbeef"})
a6 = M.acceptance(REPO, b6, iso_task, "build", gate, reads)
scope_c = [c for c in a6["checks"] if c["name"] == "scope_respected"][0]
dnt_c = [c for c in a6["checks"] if c["name"] == "do_not_touch_clean"][0]
bad.append(("probe left in tree", (not a6["ok"]) and scope_c["ok"] and not dnt_c["ok"],
            f"scope ok={scope_c['ok']} dnt ok={dnt_c['ok']}"))

# (h) the inverse, and the bug this exists to avoid: a do-not-touch path that was ALREADY
#     dirty at baseline and is untouched by the round must NOT fail it. CONTEXT.md is
#     routinely pre-dirty; blaming the coder for it is a false FAIL.
homo = M.file_hash(str(Path(REPO) / "hetero_README.md"))
b9 = dict(base, porcelain=[p for p in DIRTY if p != "hetero_README.md"],
          watch={**base["watch"], "hetero_README.md": homo})
a9 = M.acceptance(REPO, b9, iso_task, "build", gate, reads)
dnt9 = [c for c in a9["checks"] if c["name"] == "do_not_touch_clean"][0]
states = [c["state"] for c in a9["do_not_touch_hard"]]
bad.append(("pre-existing dirt tolerated", dnt9["ok"] and "predirty" in states,
            f"dnt ok={dnt9['ok']} states={states}"))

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
PIN_SKIP, PIN_WRITE = "hetero_lib.py", "hetero_trace.py"
two_task = ("# TASK: two declared files\n\n## Files in scope\n"
            f"- `{PIN_SKIP}`\n- `{PIN_WRITE}`\n\n"
            "## Do NOT touch\n- `CMakeLists.txt`\n")
b16 = dict(base, porcelain=list(DIRTY),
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
b17 = dict(base, porcelain=list(DIRTY),
           watch={**base["watch"], PIN_WRITE: "deadbeef"})
a13 = M.acceptance(REPO, b17, one_task, "build", gate, reads)
c13 = [c for c in a13["checks"] if c["name"] == "scope_complete"][0]
bad.append(("delivered file tolerated", c13["ok"], c13["detail"]))

# (l) the false-FAIL direction, and the reason delivered_check HASHES against the baseline
#     instead of diffing porcelain: an in-scope target that was ALREADY dirty when the round
#     started and is edited again never enters `after.porcelain - base.porcelain`. A
#     completeness check built on the porcelain diff would call that real work a skip.
pre_task = ("# TASK: edit a pre-dirty file\n\n## Files in scope\n- `hetero_lib.py`\n\n"
            "## Do NOT touch\n- `CMakeLists.txt`\n")
b14 = dict(base, porcelain=list(DIRTY), watch={**base["watch"], "hetero_lib.py": "deadbeef"})
a14 = M.acceptance(REPO, b14, pre_task, "build", gate, reads)
c14 = [c for c in a14["checks"] if c["name"] == "scope_complete"][0]
bad.append(("pre-dirty re-edit counts as delivered",
            c14["ok"] and a14["touched"] == [],
            f"complete ok={c14['ok']} touched={a14['touched']} :: {c14['detail']}"))

# (m) ...and its inverse, which is the whole point: a pre-dirty in-scope file left
#     byte-identical IS a skip, even though the tree looks dirty and the touched list is empty.
now_hl = M.file_hash(str(Path(REPO) / "hetero_lib.py"))
b15 = dict(base, porcelain=list(DIRTY), watch={**base["watch"], "hetero_lib.py": now_hl})
a15 = M.acceptance(REPO, b15, pre_task, "build", gate, reads)
c15 = [c for c in a15["checks"] if c["name"] == "scope_complete"][0]
bad.append(("pre-dirty skip caught", (not a15["ok"]) and not c15["ok"], c15["detail"]))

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

for name, detected, detail in bad:
    print(f"  {'DETECTED' if detected else 'MISSED  '} {name:<24} {detail}")
assert all(d for _, d, _ in bad), [n for n, d, _ in bad if not d]
print("\nALL CONTROLS PASS")