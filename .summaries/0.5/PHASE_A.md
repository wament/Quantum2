# PHASE A — the Part A phase definition

**What this file is.** The definition of one autonomous phase: the four actionable items `NEXT_STEPS.md`
Part A leaves open, written as filled-in **Step 0** blocks so `hetero_phase.py` can dispatch each one
straight into `hetero_orch.py` without a planner re-deriving it. It is the phase's contract, not a
transcript: what is written here is what the rounds are judged against.

**Read order:** `context_concise.md` → `NEXT_STEPS.md` (Verification gate, then Part A) → **this file** →
`handoff_prompt.md` (the standing brief) → `ORCHESTRATION.md` §1/§4/§5/§7.

**Phase posture.** 0.5 is the feature phase, and Part A is the ground it needs. Two of these items (**A1**,
**A8**) are harness and citation work and gate everything else; **A3** must land before B2 because the
Decision Fork and 4b both live in `Replay`; **A5** must land before B1 because every Part B feature draws a
new screen and A5 is how a new screen becomes testable.

---

## Scope of this phase — decided 2026-11-17

**In:** **A1a → A1b → A8a → A8b → A3 → A5**, in that order. A1a, A1b, A8b, A3 and A5 are orchestrator
rounds; **A8a is `DRIVER: manual`** — the driver prints it and skips it, because the audit needs the 257k
window and a coder round that opens `IDEAS.md` (34.4k tokens) is the A1 failure mode. (A1 was split into
A1a/A1b on 2026-11-17 after the first run died at the context wall, and A8 into A8a/A8b for the same
reason — see *Round size rule*.)

**Out, with the reason recorded so nobody re-litigates it:**

| Item | Why it is not in this phase |
|---|---|
| **A2** (milestone 4b, two-replay comparison) | **Blocked on B2.** The fork builds the divergence machinery 4b reuses; starting it now pays for that machinery twice. |
| **A4** (five retired visual-check scripts) | **Scheduled post-slate** by 0.4's own README. Menu rows move during the slate, so rewriting them now aims them at rows that are about to move again. |
| **A6** (B9's intermittent crash) | **Not work.** Closed by attribution; standing rule is to reopen as a *new ID with a clean capture* if it reappears from ordinary play. |
| **A7** (`ChartPrimitives`, no live consumer) | **Not work — do not touch, do not delete.** The row exists so a future window does not "helpfully" delete shipped UI. |
| **A9** (open `IDEAS.md` decisions) | **Not a round.** Each decision belongs to the round that builds that idea, and must be answered in that round's opening report. Recorded below, unanswered on purpose. |
| **A10** (`.clineignore` and 0.4) | **Not a round.** A one-time decision, answered below. |

---

## How to run it

```bash
cd ~/Documents/Quantum2
export PATH="$HOME/.local/bin:$PATH"
set -a; source .hetero.env; set +a

./hetero_healthcheck.py                      # preflight, always
python3 hetero_phase.py --dry-run            # print the plan and the exact commands, run nothing
python3 hetero_phase.py --xvfb               # the real phase: A1a → A1b → A8b → A3 → A5 (A8a is manual)
python3 hetero_phase.py --only A1a           # one item
python3 hetero_phase.py --from A3            # resume after a halt
python3 hetero_phase.py --no-commit          # rounds run, nothing is committed
python3 hetero_phase.py --continue-on-fail   # do not halt on the first red item
```

The driver does, per item: preflight (healthcheck, clean tree, `ctest -N` baseline, profile md5, HEAD) →
`hetero_orch.py "<goal>" --brief handoff_prompt.md --verify --strict` → read the round's record back out of
`METRICS.jsonl` → run the item's `POSTCHECK` commands → commit if and only if all of it is green → append a
line to `PHASE_LEDGER.md` and one JSON record to `PHASE_METRICS.jsonl`.

**Round logs go outside the repo** (`~/.cache/hetero_phase/<ts>/`), never inside it. A log written into the
tree during a round lands in `after.porcelain`, shows up in the round's `touched` set, and fails
`scope_respected` — the driver would break the gate it is driving.

## Stop conditions (the driver halts, and says why)

1. `hetero_healthcheck.py` exits non-zero — a round cannot start broken.
2. The tree is **not clean** at an item's start. Every 0.4 round ran dirty and made the scope delta the only
   way to isolate a round's work; at `9a29148` that debt was paid. Keep it paid. Two kinds of dirt are
   tolerated, and only those two: the phase's own files (`PHASE_A.md`, `hetero_phase.py`, `PHASE_LEDGER.md`,
   `PHASE_METRICS.jsonl`), and `Testing/Temporary/` — this repo **tracks** `Testing/`, and every `ctest -N`,
   including the driver's own test-count baseline, rewrites `LastTest.log`. A clean-tree gate that the
   driver's own measuring trips is a gate that halts every phase.
3. The orchestrator exits non-zero (with `--strict` that means the gate is red **or** a hard acceptance
   check failed).
4. No new `METRICS.jsonl` record appeared — the round did not run, so nothing was measured.
5. A `POSTCHECK` command exits non-zero — the item's own done-when is not met.
6. The commit fails.

With `--no-commit` the phase runs **one** item and stops, leaving the work in the tree for a human: the
next item's start requires a clean tree, and that requirement is the point.

On a halt the driver **does not revert anything**: the tree is left exactly as the round left it, for
inspection. `--continue-on-fail` downgrades 3–6 to a recorded FAIL and moves on (never with a dirty tree —
it refuses, because a dirty tree makes the next item's scope unreadable).

## Commit policy

One commit per item, message from the item's `COMMIT:` line, made **only** when the gate is green, every
hard acceptance check passed, and every `POSTCHECK` passed. `--no-commit` leaves the work staged for a human.
The driver's own files (`PHASE_A.md`, `hetero_phase.py`, `PHASE_LEDGER.md`, `PHASE_METRICS.jsonl`) are
committed as the phase's opening commit if they are untracked at start, so round 1 begins from a clean tree.

## Known findings at phase open — measured 2026-11-17, not inherited

- **`./hetero_selftest.py` is RED at a clean tree.** Measured: `AssertionError: the real B9 round must PASS`
  with `acceptance FAIL: tests 458->461, 0 file(s) touched (1 declared file(s) SKIPPED:
  ['tests/test_logger.cpp']) ... [FAILED: scope_complete]`. Cause: control #1 rebuilds the B9 round's
  baseline by *removing* `tests/test_logger.cpp` from `live["porcelain"]`, so it only passes while that file
  is dirty — and it was committed at `9a29148`. The negative controls (line 77: `DIRTY = live["porcelain"]`)
  have the same coupling: at a clean tree every control is a no-op that "passes" for the wrong reason, which
  is the exact defect this file was written to prevent. **A1 owns this**: its "Test" clause says the selftest
  stays green, and it cannot be green at a clean tree as written.
- Baseline re-measured today: branch `3.1`, HEAD `ceffbee`, **code** baseline `9a29148`, suite **461/461** in
  `build/` (`ctest --test-dir build -N` → 461), tree clean, profile md5
  `ac722a6ae5db5ebbde28fac94239fb09`. Both Strata servers answer `/health` 200; `clite` resolves to
  `~/.local/bin/clite`.
- **A3's nine sites are confirmed at the current tree**: `src/Replay.cpp:769`, `:1033`;
  `src/ReplayView.cpp:108`, `:134`, `:164`, `:255`, `:449`, `:525`, `:618` — all `window.getSize()`.
- **A8's table is confirmed stale**: `.summaries/0.4/IDEAS.md:1544` (`## Verified reference table`) carries
  **23** `file:line` citations, checked at `8a1ae19` / suite 416; the tree is `9a29148` / suite 461.

## Round size rule — the arithmetic that killed the first A1 round (measured 2026-11-17)

The first phase run dispatched A1 as one round. The planner wrote a good work order — 9,114 chars
≈ 2,263 tokens, well inside the 6,000 cap. The coder then ran **22 tool calls, opened 28 files, read
863,170 cumulative prompt tokens, wrote 5,784, and touched nothing.** The server log ends at
`62,964 of 65,536 tokens`, where the last generation spent all 2,564 remaining tokens *thinking* and
answered nothing: `done: 2564 tokens ... (length, cancel=False)` — *"the reply reached max tokens
while still thinking, so it has no answer."* No `RESULT.md` was written; its mtime is still the
previous round's.

The finding is arithmetic, not model quality:

| Set | Chars | ≈ tokens |
|---|---|---|
| A1's five Python files | 93,461 | 23.4k |
| A1's four documents | 133,851 | 33.5k |
| **A1 as one round** | **227,312** | **56.8k** |
| The coder's usable window (`n_ctx 65,536 − 4,831`) | — | **60.7k** |

Reading the declared scope is **94% of the window** before a single token is written, and every
token is re-sent on every iteration. That round could not have succeeded, and it is why A1 is now
**A1a (code) + A1b (docs)**: each half fits alone. The coder server has since been raised to
`--max-context 131072 --kv q4_0` (~126.2k usable), which buys headroom — it does **not** fix the
failure mode: at 131k a coder reads 56.8k, feels fine, keeps reading, and drifts for an hour
instead of 24 minutes. Keep the ≤25k scope rule at any n_ctx.

**Rules that follow, binding on every item in this phase:**

1. **A round's scope must be readable in ≤ ~25k tokens (≈ 100k chars).** Above that, split it. Code
   and prose are separate rounds, because a docs round re-reads none of the code.
2. **Read by line range, never whole,** for any file over ~400 lines — and never
   `grep -n '' FILE | sed -n 'X,Yp'`: the line numbers inflate the token cost of every read.
3. **The coder does not open `NEXT_STEPS.md`, `IDEAS.md` or `CONTEXT.md`.** The planner already read
   them and selected. A1's round opened `NEXT_STEPS.md` three times (logged as soft forbidden reads)
   on documents it was never going to edit. Feature work reads **one file under
   `.summaries/0.5/ideas/`** (1.4k–6.5k tokens each, generated by `hetero_ideas_split.py`) plus
   `_rules.md` — never the 34.4k-token 0.4 archive.
4. **`TASK.md` carries the reading list.** The planner's template has a `## Read first` section: every
   file the coder may open, with line ranges, budgeted under 12k tokens. The coder reads nothing outside
   it. A round whose work needs a file the list omits is a planner bug, not a licence to explore.
5. **The coder thinks little; the planner thinks a lot.** The coder leg runs `--thinking-coder low` and
   the server caps thinking at `reasoning_budget_tokens` (1024). A1's last leg spent all 2,564 tokens of
   its remaining room thinking and answered nothing. Reasoning belongs on the 257k planner; the coder is
   a 1-bit model doing mechanical edits. Watch the **write-call count**, not the thinking: A1's coder
   made 22 tool calls, 12 of them `run_commands`, and **zero** writes.
6. **A green gate over an empty tree is not a pass.** `gate_passed` went green in 11.9 s on a round
   that touched 0 files, and `coder_finished_clean` reported `completed` for a leg strata had killed
   at the context wall — Cline's `run_result.finish` says `completed` even when the server answered
   `length` with no answer. What caught the round was `scope_complete` (0/8 delivered) plus the
   driver's NO-OP and CONTEXT STARVED rules.
7. **Watch the ratio, and the read total.** `coder.input` ≫ `coder.output` with `touched: []`
   means the coder spent the window reading. A1: 863,170 in / 5,784 out ≈ **149:1**. The driver
   now fails on it. `hetero_metrics` now measures it directly, per round: **`read_budget`**
   (files the coder opened, sized on disk — A1's round scored 284,188 chars ≈ **71,047 tokens**
   against a 25,000-token budget and goes HARD past 2×; the real B9 round scores 10,685 and
   passes) and **`reads_from_read_list`** (names every file opened outside `TASK.md`'s
   `## Read first`, and fails soft when that section is missing). Both are soft until they are
   egregious, because a coder that discovers one more file is doing the job the handoff asks
   for. `audit_reads` takes `until_ts`: a round's measurement must cover that round and not
   every session since.
8. **The coder never touches git, and a commit it makes is a measured failure.** A1a's coder
   ran `git add`, `git commit` and two `--amend`s. `touched` is `after.porcelain −
   base.porcelain`, and porcelain is relative to HEAD — so the commit deleted the round's five
   real edits from the list every scope check reads, and the acceptance layer scored the two
   files written *after* the commit. The hash-based checks (`scope_complete` 5/5,
   `do_not_touch_clean` 16/16) survived because they compare content, not porcelain; the
   porcelain-based one failed. `head_unchanged` is now a HARD check (baseline records
   `git rev-parse --short HEAD`, acceptance compares), CODER_RULES rule 8 bans every mutating
   git command, and selftest control (s) proves the check goes red on a moved HEAD and green
   on an unchanged one. The driver commits; a commit a halt cannot undo is not a small thing.
9. **The handoff medium is exempt under *any* `.summaries/<dir>/`, and only the five artifact
   names.** A1a's GOAL is "writing `.summaries/0.5/RESULT.md` stops scoring as an out-of-scope
   edit" — and during that round the resolved dir is still `.summaries/0.4`, because the flag
   that repoints it is the thing the round is adding. `ALWAYS_ALLOWED` is derived from the
   resolved dir and structurally cannot name 0.4, so the round that fixes the exemption was
   killed by the exemption it fixes: `scope_respected` failed a round that had already delivered
   5/5 files with the gate green and every postcheck passing. `is_handoff_medium` closes it,
   narrowly — `.summaries/<one dir>/<one of RESULT|TASK|LEDGER|EVIDENCE|METRICS.jsonl>` — so
   control (q) still catches `.summaries/0.5/notes.md` and control (r) proves the transition
   case passes. `set_handoff_dir` also now rebuilds `ALWAYS_ALLOWED`, which its docstring always
   promised and its body never did (it worked only because the env var is set before import).
10. **A red selftest at a clean tree is a phase blocker, not a background task.** A1a's own
    milestone list owned it and A1a shipped it: the fixture set is synthesised in memory,
    control #1 stopped rebuilding the B9 baseline from `live["porcelain"]`, and the negative
    controls source their own paths. 20 controls, every one printing DETECTED.
11. **A probe that touches 1 of N call sites proves 1/N of the change.** A1a converted
    `HANDOFF_DIR` from `Path` to `str` and left four `HANDOFF_DIR / X` expressions in
    `planner()`/`coder()`. Its `DONE_WHEN` probe called `ledger()` — which builds
    `Path(cwd) / HANDOFF_DIR` and survived — so the item shipped green and A1b died 26 s in
    on the first line of `planner()`. The C++ suite never imports `hetero_orch`; the selftest
    imports `hetero_metrics`; the postcheck greps `--help` for a string. When a change alters
    a **type**, the check must exercise **every** consumer of that type: `hetero_healthcheck`
    probe 7 now builds all four handoff names through the single `handoff_path()` helper and
    AST-scans every `hetero_*.py` for a surviving `/`, and selftest control (t) proves the
    scan's inverse on a decoy. 23 controls, all DETECTED.

12. **A round never runs the harness, and never writes `TASK.md`.** A1b's `DONE_WHEN` told
    the coder to "write a one-line `.summaries/0.5/TASK.md`, run
    `python3 hetero_phase.py --only A8 --skip-plan --max-items 1 --no-commit`" as a smoke
    proof. It obeyed, precisely: it overwrote its own live work order at 12:11:49Z, launched
    a nested round, hit the driver's clean-tree preflight — **a running round's tree is dirty
    by construction, so that nested round could never pass** — and spent 77k characters
    reading `hetero_phase.py` and `hetero_orch.py` debugging an inevitable failure. Acceptance
    then parsed the scope from the 85-byte stub: `0 pattern(s) parsed`, `scope_complete 0/0`,
    and `scope_respected` flagging all six finished edits as out-of-scope. Two rules follow.
    **A `DONE_WHEN` proof must be a thing the coder RECORDS, never a thing it EXECUTES** — if
    the proof needs the harness, name the command for the operator in `RESULT.md`. And
    `task_md_intact` (HARD, selftest control (u)) fingerprints `TASK.md` at baseline, because
    `touched` is porcelain-based and `TASK.md` is pre-dirty at every baseline, so the round's
    own contract is the single most invisible file in the tree.

13. **A derived mirror is in scope with the file it mirrors, and every postcheck threshold
    must be MEASURED in the session that writes it.** Two more A8b findings, both mine.
    **(a)** The `.summaries/0.5/ideas/` mirror's provenance header carried
    `strftime('%Y-%m-%d')`, and its own header instructs "edit `IDEAS.md` and re-run the split".
    The coder obeyed that instruction, `--force` dirtied all 19 mirror files with a
    one-character date change, and `scope_respected` scored **19 out-of-scope edits** out of a
    round that had done nothing wrong. A derived artifact must be **byte-idempotent** — same
    source, same bytes, no generation date (selftest control (x)) — and any directory generated
    from a file in scope is **itself in scope**, which is why `.summaries/0.5/ideas/` is now
    listed in A8b's `SCOPE`. **(b)** A8b's postcheck 1 required `≤ 23` `file:line` citations,
    annotated "phase open: 23". The file was at **35** the day that check was written — the 23
    came from a narrower pattern run over the table region only. **The check could not have
    passed on an unedited file**, and the round would have failed after doing its work. Run
    every threshold against the live tree in the same session that writes it, and put the
    measured number and its HEAD in the check's own text (`measured at 7fd9e4b before A8b: 35`).
    A threshold you remember is a claim; a threshold you ran is a measurement.

14. **A fix is not verified until the line that was broken has EXECUTED.** `hetero_phase.py`
    shipped `os.environ["HETERO_CODER_ROOM"] = ...` at line 762 with no `import os`. The file is
    pathlib-only by design, so nothing else in it needed `os`; `py_compile` accepts the line, the
    selftest imports the module without running that branch, and every dry-run stopped before it.
    It died on the **first execution** — on the way into A3, the first item to reach the line.
    Rule 11 is the same class one level up: a probe that touches 1 of N call sites proves 1/N, and
    a check that never *executes* the changed line proves 0/N. `py_compile` proves parseability,
    nothing more.
    **`hetero_healthcheck` probe 8 is the durable gate**: it AST-scans every `hetero_*.py` for
    `X.attr` where `X` is never imported, assigned, passed or bound, and the driver runs the
    healthcheck before every item, so this class now costs 0 seconds to find. Selftest control (y)
    proves the scan's inverse on a decoy carrying the unsafe form *and* the safe forms (param
    attribute, module subscript, `with`/`for`/`except`/comprehension bindings): it flags exactly the
    unsafe line and none of the safe ones.
    **Write the scanner where it survives.** The AST check that would have caught this was a `/tmp`
    script, and `/tmp` gets cleaned up — it was gone when it was needed.
15. **The SHAPE of the read is the part you can act on, and it is now measured.** B6b
    (2026-11-21) read **242,328 tokens** and scored FAIL on `read_budget` with **all 7 postchecks
    green** — the work landed, the reading did not. The total named three paths and said nothing
    about what to change. The shape: **238,334 of those tokens (98 %) came from 29 files read
    WHOLE**, in a manifest that named each of the three big ones with a size and the words
    *"by range ONLY"* (`src/GameRenderer.cpp` 110,374 of 110,396 chars; `src/Game.cpp` 107,441 of
    107,486; `include/Game.hpp` 66,790 of 66,810). Three causes, in order of cost:
    **(a) the `/tmp` copy** — the coder wrote `git show HEAD:.summaries/0.4/IDEAS.md >
    /tmp/ideas_head.md` to get around rule 3's ban, read the copy whole, and paid **75,928 tokens
    (31 % of the round) for a document it had already paid 38,338 for**. A copy is not a loophole,
    it is a second read of the same bytes, and the audit bills it.
    **(b) docs bookkeeping in scope** — "Mark IDEAS.md #7 Built in place" put a 38,588-token file
    inside a 25,000-token budget: one in-scope file at **154 % of the whole budget**. The mark
    stays in the 0.4 archive (the `ideas/` split is a *generated mirror* — its own header says do
    not edit it, and `hetero_ideas_split.py --check` proves it), so the fix is the **range**, not
    the target: `grep -n '^### 7' IDEAS.md` then ±25 lines is ~1k tokens, not 38.6k.
    **(c) breadth** — B6b was four features in one item (toast queue + feeder wiring + screen +
    docs). One item is one module; the B6b shape splits as *module → wiring → surface+docs*, each
    with its own red-first test and its own postchecks.
    **What enforces it now:** `hetero_metrics` reports `whole_file_reads` (the files read with no
    range, sized), and the acceptance layer scores **`whole_file_reads`** — whole reads *outside
    the declared scope*, soft past the 25k target, **HARD past 0.6 × the window (75,744 tok)**.
    Whole reads *inside* scope are allowed: the manifests authorize them in so many words
    (`include/Constants.hpp whole (small)`). On B6b's own record the check reads
    **16 whole reads outside scope = 86,706 tokens = 36 % of the round → HARD FAIL**.
    **Read the template, not the peers:** an on-screen check ships from
    `tools/visual_check/_TEMPLATE.py` (**1,589 tokens**) plus at most one peer. B6b read the README
    and **four** peer scripts whole — 23,340 tokens, 10 % of its read — to learn a pattern that
    fits in one file.

## Decisions recorded once

**A10 — `.clineignore` and the 0.4 folder. ANSWERED: keep 0.4 visible.** `.clineignore` ignores
`.summaries/0.0/`…`.summaries/0.3/` and deliberately does not ignore `0.4/` (the live handoff medium) or
`0.5/` (new, visible by default). After A1 repoints the harness, **0.4 stays visible**: the planner needs
`.summaries/0.4/CONTEXT.md` and `IDEAS.md`, and the coder is kept out of them by **measurement**, not by the
ignore file — `hetero_metrics.py`'s `FORBIDDEN_READS` is keyed by **basename** (`CONTEXT.md` hard,
`NEXT_STEPS.md`/`IDEAS.md` soft), so it works across folders for free. **Never add a blanket
`.summaries/` rule** — it blinds both agents to the handoff, and `hetero_healthcheck.py` fails the preflight
on it. No `.clineignore` change is made by this phase.

**A9 — the open `IDEAS.md` decisions. DELIBERATELY UNANSWERED here.** Each is a fork in one Part B idea and
must be answered in that idea's opening report, not in a phase that builds none of them: **#3 Leak Report**
(where it lives), **#1 Decision Fork** (fork depth, and the cut-card question — `Deck::draw()` consumes two
cards at the cut), **#2 Simulation Lab** (decision #5), **#8 Practice Tool** (decision #10), **#7
Achievements & Challenges** (decisions #7/#8/#9). **#4b's #13/#14 are already answered**; **#12 is deferred
with the postponed #10** and must not be answered early.

---

## The items — Step 0 blocks (parsed by `hetero_phase.py`)

Each block is a filled-in Step 0 in the standing brief's shape. The **planner** reads this file and authors
`TASK.md` from the block; the **coder** sees only `TASK.md`. `SCOPE` and `DO_NOT_TOUCH` are written as
backticked paths because `hetero_metrics.py` harvests scope and guards from backticked tokens only, and a
`DO_NOT_TOUCH` entry must be a **file that exists** — `file_hash()` on a directory raises, and a guard
pointing at nothing votes CLEAN and inflates `do_not_touch_clean`.

**`SCOPE` is a starting point, not a mandate.** `scope_complete` fails a declared **literal** file that the
round never changes, so the planner drops any listed file it will not write and adds any file the round
discovers it must write. `DO_NOT_TOUCH` is the opposite: it is a floor, and every entry must resolve.


### A1a — Repoint the harness at `.summaries/0.5/` — **code only** ✅ DONE at `07cf679`

**Why A1 is split.** A1 as one round asks the coder to read and write 227,312 chars — **~56.8k
tokens of reading inside a 60,705-token window**, before it writes a token, and every token is
re-sent on every iteration. It was arithmetically impossible, and it died that way (see *Round size
rule* above). A1a is the 93,461 chars of Python (~23.4k tokens); A1b is the 133,851 chars of prose
(~33.5k tokens). Neither fits together; each fits alone.

```step0
ORDER: 1
ITEM: A1a
DRIVER: verify
# landed, history: done — shipped at 07cf679 (5 files, +306/−54), all five postchecks green. Verify, do not redo.
TITLE: Repoint the harness's handoff dir at .summaries/0.5/ (the code)
HANDOFF_DIR: .summaries/0.4
BRIEF: handoff_prompt.md
GOAL: Move the harness's handoff directory off .summaries/0.4/ and onto .summaries/0.5/ with a single source of truth, so a 0.5 round's TASK.md, RESULT.md, LEDGER.md and METRICS.jsonl land under .summaries/0.5/ and writing .summaries/0.5/RESULT.md stops scoring as an out-of-scope edit. CODE ONLY — the four documents that quote the old path are A1b's job, and reading them is what killed the first attempt.
CHECK_CMD: cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure
VISION:
COMMIT: tools(0.5 A1a): repoint the orchestrator's handoff dir at .summaries/0.5
READ_BUDGET: hetero_lib.py whole (13.7k chars — the only whole read). Every other file by grep -n then ±40 lines around each named site. Open NO .md file at all. Target: ≤25k tokens read, leaving ≥30k to edit.
SCOPE:
  - `hetero_lib.py`
  - `hetero_orch.py`
  - `hetero_metrics.py`
  - `hetero_healthcheck.py`
  - `hetero_selftest.py`
DO_NOT_TOUCH:
  - `.summaries/0.4/CONTEXT.md`
  - `.summaries/0.4/first_handoff.md`
  - `.summaries/0.4/IDEAS.md`
  - `.summaries/0.4/NEXT_STEPS.md`
  - `.summaries/0.4/hist_proof.cpp`
  - `main.cpp`
  - `CMakeLists.txt`
  - `src/GameRenderer.cpp`
  - `src/Replay.cpp`
  - `src/ReplayView.cpp`
  - `tests/test_logger.cpp`
  - `hetero_README.md`
  - `.summaries/0.5/ORCHESTRATION.md`
  - `.summaries/0.5/handoff_prompt.md`
  - `.summaries/0.5/NEXT_STEPS.md`
MILESTONES:
  - Add HETERO_HANDOFF_DIR to hetero_lib.py: default .summaries/0.5, overridable by the HETERO_HANDOFF_DIR env var, plus a resolver helper so orch and metrics read the same value.
  - hetero_orch.py: drop its module constant, add a --handoff-dir DIR flag, and derive the module docstring, the --brief help, the startup line, the --no-metrics help and the coder's forbidden-read rule text from the resolved dir.
  - hetero_metrics.py: drop its module constant, build ALWAYS_ALLOWED from the resolved dir (HANDOFF_DIR / name) instead of literal .summaries/0.4/... strings, and keep FORBIDDEN_READS keyed by BASENAME (CONTEXT.md hard, NEXT_STEPS.md / IDEAS.md soft) — do not key it by path.
  - hetero_healthcheck.py: derive the .clineignore failure message from the resolved dir and probe the resolved dir rather than 0.4.
  - hetero_selftest.py: make it green at a CLEAN tree. Control #1 must stop rebuilding the B9 baseline from live["porcelain"] (it only passes while tests/test_logger.cpp is dirty, and that file was committed at 9a29148); the negative controls must stop sourcing their paths from live["porcelain"]. Synthesize the fixture's dirty-path set in memory so every control is non-vacuous with a clean tree.
  - Add the control NEXT_STEPS.md A1 asks for: prove the checker goes RED on an out-of-scope edit in the 0.5 folder, and prove .summaries/0.5/RESULT.md is exempt through the derived ALWAYS_ALLOWED. Assert the path is OBSERVABLE — a control that passes because the path resolves to nothing is the bug this project has hit three times.
  - Do NOT open, read, or edit the four documents named in Do NOT touch (`hetero_README.md`, `.summaries/0.5/ORCHESTRATION.md`, `.summaries/0.5/handoff_prompt.md`, `.summaries/0.5/NEXT_STEPS.md`). A1b owns every word of that prose. In the first attempt the coder opened NEXT_STEPS.md three times with `grep -n '' FILE | sed -n 'X,Yp'` — a numbered-line dump that costs ~5-8k tokens a time — and spent the window on documents it was never going to edit.
FIRST_RED_TEST: The new 0.5-scope control in hetero_selftest.py. Before the fix it must fail, because ALWAYS_ALLOWED is built from literal .summaries/0.4/... paths, so .summaries/0.5/RESULT.md is not exempt and an out-of-scope .summaries/0.4/... edit is not named. Record the red output in RESULT.md.
OPEN_DECISIONS: A9's decisions belong to the Part B ideas, not here. One to state in the opening report: --handoff-dir takes a path RELATIVE TO THE REPO ROOT (recommended — every path hetero_metrics compares is repo-relative).
POSTCHECK:
  - ./hetero_selftest.py
  - ./hetero_healthcheck.py
  - python3 -c "import hetero_metrics as M; d=str(M.HANDOFF_DIR); assert d == '.summaries/0.5', d; assert '.summaries/0.5/RESULT.md' in M.ALWAYS_ALLOWED, M.ALWAYS_ALLOWED; print('handoff dir', d, '- ALWAYS_ALLOWED derived')"
  - python3 hetero_orch.py --help | grep -q -- '--handoff-dir'
  - python3 -c "import hetero_metrics as M; assert set(M.FORBIDDEN_READS) == {'CONTEXT.md','NEXT_STEPS.md','IDEAS.md'}, M.FORBIDDEN_READS; print('forbidden reads still keyed by basename')"
DONE_WHEN: hetero_healthcheck.py exits 0; hetero_selftest.py is green at a CLEAN tree with every control printing DETECTED; `python3 hetero_orch.py --help` shows --handoff-dir; `M.HANDOFF_DIR == '.summaries/0.5'` with `.summaries/0.5/RESULT.md` in the derived ALWAYS_ALLOWED; and `python3 -c "import hetero_orch as O; O.ledger('.', 'A1a probe')"` creates `.summaries/0.5/LEDGER.md` while `git status --porcelain -- .summaries/0.4` shows nothing new. Suite 461/461, clean tree.
```
### A1b — Update the four documents that quote the old path — **docs only** ✅ DONE at 665ea41

```step0
ORDER: 2
ITEM: A1b
DRIVER: verify
# landed, history: done — the four documents are updated and all five postchecks are green (both greps that were RED at 665ea41 now pass, healthcheck ALL GREEN, selftest ALL CONTROLS PASS, suite 461/461). The round scored FAIL only because its DONE_WHEN made it destroy TASK.md; see rule 12. Verify, do not redo.
TITLE: Update the harness docs to the .summaries/0.5 handoff
HANDOFF_DIR: .summaries/0.5
BRIEF: handoff_prompt.md
GOAL: A1a has landed: the harness defaults to .summaries/0.5 and accepts --handoff-dir. Four documents still describe .summaries/0.4/ as the handoff medium and state that the flag does not exist. Update them, and strike A1 from NEXT_STEPS.md. NO Python changes — the five harness files are guarded, and re-reading them is what starved the first attempt.
CHECK_CMD: cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure
VISION:
COMMIT: docs(0.5 A1b): the harness docs describe .summaries/0.5 and the --handoff-dir flag
READ_BUDGET: grep -n each stale string, read ±20 lines around it, edit. Never read a whole .md. Target: ≤15k tokens read.
SCOPE:
  - `hetero_README.md`
  - `.summaries/0.5/ORCHESTRATION.md`
  - `.summaries/0.5/handoff_prompt.md`
  - `.summaries/0.5/NEXT_STEPS.md`
DO_NOT_TOUCH:
  - `hetero_lib.py`
  - `hetero_orch.py`
  - `hetero_metrics.py`
  - `hetero_healthcheck.py`
  - `hetero_selftest.py`
  - `.summaries/0.4/CONTEXT.md`
  - `.summaries/0.4/first_handoff.md`
  - `.summaries/0.4/LEDGER.md`
  - `.summaries/0.4/IDEAS.md`
  - `.summaries/0.4/NEXT_STEPS.md`
  - `.summaries/0.4/hist_proof.cpp`
  - `main.cpp`
  - `CMakeLists.txt`
MILESTONES:
  - Read by RANGE, never whole: NEXT_STEPS.md is 59,621 chars (~15k tokens), ORCHESTRATION.md 27,096, handoff_prompt.md 27,609, hetero_README.md 19,525 — 133,851 chars together. Locate each site with grep -n, then read ±20 lines around it. Never use `grep -n '' FILE | sed -n 'X,Yp'`: the line numbers inflate the token cost of every read.
  - hetero_README.md: the `## The handoff files (.summaries/0.4/)` heading, the METRICS.jsonl sentence, and the flags table — add --handoff-dir.
  - .summaries/0.5/ORCHESTRATION.md: delete the `⚠ --handoff-dir does not exist yet` block, add the flag to the §5 table, rewrite the §6 handoff-file rows and §12-A.
  - .summaries/0.5/handoff_prompt.md: rewrite the "the harness is still hard-wired to .summaries/0.4/" bullet, and replace Step 0's paste-ready A1 block with the A8 block.
  - .summaries/0.5/NEXT_STEPS.md: strike A1 (both halves), record what shipped and what was deliberately not built. Name the FUNCTION, not the line, in anything you write down.
  - Keep every legitimate reference to .summaries/0.4/CONTEXT.md and .summaries/0.4/IDEAS.md: A10 decided 0.4 stays visible to the planner. This round removes the stale HANDOFF claims, not the history.
FIRST_RED_TEST: No C++ test — the gate cannot see a docs round (the suite never moves). The enforcement is scope_complete: all four declared files must actually change. The non-vacuity proof is postcheck 1, which is RED today (it finds 1 hit in hetero_README.md, 3 in ORCHESTRATION.md, 1 in handoff_prompt.md) and must be run and its red output recorded BEFORE the edits.
OPEN_DECISIONS: None. A9's decisions belong to the Part B ideas; answer none here.
POSTCHECK:
  - bash -c '! grep -qE "does not exist yet|hard-wired to|The handoff files" hetero_README.md .summaries/0.5/ORCHESTRATION.md .summaries/0.5/handoff_prompt.md .summaries/0.5/NEXT_STEPS.md'
  - bash -c 'for f in hetero_README.md .summaries/0.5/ORCHESTRATION.md .summaries/0.5/handoff_prompt.md .summaries/0.5/NEXT_STEPS.md; do grep -q "summaries/0.5" "$f" || { echo "no 0.5 handoff reference in $f"; exit 1; }; done; echo "all four name 0.5"'
  - ./hetero_healthcheck.py
  - ./hetero_selftest.py
  - python3 hetero_orch.py --help | grep -q -- '--handoff-dir'
DONE_WHEN: All four documents describe .summaries/0.5 as the handoff and list --handoff-dir; A1 is struck in NEXT_STEPS.md; both greps pass. The 0.5 handoff round-trip is ALREADY PROVEN at 665ea41 — a real round wrote .summaries/0.5/TASK.md and RESULT.md and appended .summaries/0.5/LEDGER.md and METRICS.jsonl — so CITE THAT COMMIT IN RESULT.md AND RUN NOTHING. Do NOT run hetero_phase.py or hetero_orch.py, and do NOT write TASK.md: TASK.md is this round's own work order, overwriting it destroys the contract the acceptance layer parses, and a nested round can never pass the driver's clean-tree preflight because a running round's tree is dirty by construction. CODER_RULES rule 9; the task_md_intact check (HARD) enforces it.

```


### A8a — Audit the `IDEAS.md` reference table — **driven by hand, not a coder round** 🔴

The audit must read the whole table and check 28 claims against source. `IDEAS.md` is 34.4k
tokens — a coder round that opens it is the A1 failure mode in miniature. So the audit runs
**here, in VS Code** (257k planner window, no coder leg to starve), and its output is a
**patch list**. A8b is the coder round, and it reads nothing but that list.

```step0
ORDER: 3
ITEM: A8a
# landed, history: done
DRIVER: verify
TITLE: Audit every row of the IDEAS.md Verified reference table at the current HEAD
HANDOFF_DIR: .summaries/0.5
GOAL: For every row of the `## Verified reference table` in .summaries/0.4/IDEAS.md (heading at line 1544, 28 content rows), check the claim against source at the current HEAD, record the verdict TRUE / DRIFTED / FALSE, name the current location BY FUNCTION, and write the exact replacement text A8b is to apply. The table was checked at 8a1ae19 with suite 416; the tree is 9a29148 with suite 461.
CHECK_CMD: true
VISION:
COMMIT: docs(0.5 A8a): audit the IDEAS.md reference table at HEAD — 28 verdicts + the patch list
READ_BUDGET: Read .summaries/0.4/IDEAS.md lines 1544-1580 ONCE (the table, ~1.6k tokens). For each cited symbol run `grep -n '<symbol>' src include` and read ±10 lines at each hit. Never read a whole src/ file; never open .summaries/0.4/CONTEXT.md, NEXT_STEPS.md, context_concise.md, or IDEAS.md outside the table region.
SCOPE:
  - `.summaries/0.5/EVIDENCE.md`
DO_NOT_TOUCH:
  - `.summaries/0.4/IDEAS.md`
  - `.summaries/0.4/CONTEXT.md`
  - `.summaries/0.4/first_handoff.md`
  - `.summaries/0.4/LEDGER.md`
  - `.summaries/0.4/NEXT_STEPS.md`
  - `src/`
  - `include/`
  - `tests/`
MILESTONES:
  - Append `## A8a — Verified reference table audit at <HEAD> (<date>)` to .summaries/0.5/EVIDENCE.md, recording the HEAD, the suite count, and the table's row count (28).
  - Under it, one table row per audited row: `| row | claim as written | verdict | current location, named by function | replacement text |`. Every DRIFTED and FALSE row must carry replacement text that is paste-ready — the exact words A8b writes.
  - Name every location by function, never by line: a file:line citation in these docs has a half-life of one feature.
  - Flag the row that is flatly false (not merely moved) in its own line under the table.
FIRST_RED_TEST: No C++ test — this is an audit, not a build. The non-vacuity proof is the postcheck: the audit must carry 28 verdict rows, so an audit that reports three rows and calls it done FAILS.
OPEN_DECISIONS: None. A8a is a verification, not a design: do not answer any A9 decision here, and do not re-scope any idea while the table is open.
POSTCHECK:
  - bash -c 'n=$(sed -n "/## A8a —/,/^## /p" .summaries/0.5/EVIDENCE.md | grep -c "^|"); echo "audit rows: $n (table has 28 content rows)"; test "$n" -ge 30'
  - bash -c 'sed -n "/## A8a —/,/^## /p" .summaries/0.5/EVIDENCE.md | grep -qE "DRIFTED|FALSE" && echo "the audit records drift, not just agreement"'
  - bash -c 'git diff --quiet -- .summaries/0.4/IDEAS.md && echo "A8a wrote no corrections: A8b owns them"'
DONE_WHEN: .summaries/0.5/EVIDENCE.md carries a `## A8a` section at the current HEAD with 28 verdict rows, every DRIFTED and FALSE row carrying paste-ready replacement text, and the flatly-false row called out. Nothing under src/, include/, tests/ or .summaries/0.4/ is touched by A8a.

```

### A8b — Apply the A8a patch list to `IDEAS.md` — **coder round** 🔴

```step0
ORDER: 4
ITEM: A8b
DRIVER: verify
# landed, history: done
TITLE: Apply the audited row corrections to IDEAS.md and repoint the docs that cite it
HANDOFF_DIR: .summaries/0.5
BRIEF: handoff_prompt.md
GOAL: A8a has landed: .summaries/0.5/EVIDENCE.md carries the audited verdict for every row of the Verified reference table in .summaries/0.4/IDEAS.md, with paste-ready replacement text. Apply every DRIFTED and FALSE row in place, rewrite each citation to NAME THE FUNCTION rather than the line, and update the rows .summaries/0.5/context_concise.md §16 and handoff_prompt.md's "State right now" numbers point at. Strike A8 in NEXT_STEPS.md.
CHECK_CMD: cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure
VISION:
COMMIT: docs(0.5 A8b): apply the A8a audit to IDEAS.md — drift corrected, citations name functions
READ_BUDGET: THE PATCH LIST IS THE TASK. Read .summaries/0.5/EVIDENCE.md's `## A8a` section ONCE (the row list with replacement text), then in .summaries/0.4/IDEAS.md read ONLY ±10 lines around each row you edit, located with `grep -n '<row label>' .summaries/0.4/IDEAS.md`. NEVER read IDEAS.md whole (137k chars / ~34.4k tokens), NEVER open .summaries/0.4/CONTEXT.md (~75.4k tokens, HTTP 400), NEXT_STEPS.md, context_concise.md, handoff_prompt.md, PHASE_A.md whole, or anything under src/ — the audit already read the source. Target: ≤12k tokens read.
SCOPE:
  - `.summaries/0.4/IDEAS.md`
  - `.summaries/0.5/EVIDENCE.md`
  - `.summaries/0.5/NEXT_STEPS.md`
  - `.summaries/0.5/context_concise.md`
  - `.summaries/0.5/handoff_prompt.md`
  - `.summaries/0.5/ideas/`
DO_NOT_TOUCH:
  - `.summaries/0.4/CONTEXT.md`
  - `.summaries/0.4/first_handoff.md`
  - `.summaries/0.4/LEDGER.md`
  - `.summaries/0.4/NEXT_STEPS.md`
  - `.summaries/0.4/hist_proof.cpp`
  - `main.cpp`
  - `CMakeLists.txt`
  - `src/GameRenderer.cpp`
  - `src/Replay.cpp`
  - `src/ReplayView.cpp`
  - `tests/test_logger.cpp`
MILESTONES:
  - Apply every DRIFTED and FALSE row from the A8a table in .summaries/0.4/IDEAS.md, using the replacement text as written. Do not re-audit: if a row's replacement text contradicts what is on the line, write the replacement text and record the disagreement in EVIDENCE.md — do not improvise a new verdict.
  - Do not correct history: CONTEXT.md, first_handoff.md and LEDGER.md stay byte-identical. IDEAS.md is the design record and is the file that gets fixed.
  - Rewrite every citation in the table as a function name (and file), never a bare line number. Where a row genuinely needs a line, name the function and the enclosing section.
  - Append `## A8b — applied <HEAD>` to .summaries/0.5/EVIDENCE.md: the rows applied, the rows skipped and why.
  - Update the rows .summaries/0.5/context_concise.md §16 points at, and handoff_prompt.md's "State right now" numbers, in the same commit. Strike A8 in NEXT_STEPS.md.
FIRST_RED_TEST: No C++ test — this is a docs round, and the gate is structurally blind to it (the suite never moves). The enforcement is hetero_metrics' scope_complete: every declared in-scope file must ACTUALLY change, so a round that reads the patch list and reports without writing the corrections into IDEAS.md FAILS. The non-vacuity proof is the citation-count postcheck below: it must not rise.
OPEN_DECISIONS: None. Do not answer any A9 decision in this round, and do not re-scope any idea while the table is open.
POSTCHECK:
  - bash -c 'n=$(grep -E -o "[A-Za-z0-9_./]+\\.(cpp|hpp):[0-9]+" .summaries/0.4/IDEAS.md | wc -l); echo "file:line citations in IDEAS.md: $n (measured at 7fd9e4b before A8b: 35)"; test "$n" -le 35'
  - bash -c 'n=$(sed -n "/## Verified reference table/,/## Open decisions/p" .summaries/0.4/IDEAS.md | grep -oE "[:][0-9]+" | wc -l); echo "line numbers left in the table: $n (A8a found 51; naming functions means it must FALL)"; test "$n" -le 5'
  - bash -c 'git diff --quiet -- .summaries/0.4/CONTEXT.md .summaries/0.4/first_handoff.md .summaries/0.4/LEDGER.md && echo "history files byte-identical"'
  - bash -c '! git diff --quiet 19a32c5 -- .summaries/0.4/IDEAS.md && echo "IDEAS.md was edited (measured against 19a32c5, the commit A8b started from)"'
DONE_WHEN: Every DRIFTED and FALSE row from the A8a audit is corrected in .summaries/0.4/IDEAS.md, no citation in the table names a bare line number, the whole-file file:line count has not risen above 35 AND the table region's line-number count has fallen from 51 to 5 or fewer, CONTEXT.md / first_handoff.md / LEDGER.md are byte-identical, and EVIDENCE.md records what was applied.

```

### A3 — The U14 coordinate defect, live in `Replay.cpp` / `ReplayView.cpp` 🟠 before B2

```step0
ORDER: 5
ITEM: A3
DRIVER: verify
TITLE: Convert the Replay layout reads from window pixels to world units
HANDOFF_DIR: .summaries/0.5
BRIEF: handoff_prompt.md
GOAL: Fix the U14 defect class that 0.4 recorded as still live in Replay: nine window-pixel reads (src/Replay.cpp 2, src/ReplayView.cpp 7) lay the Replay screens out against window.getSize() while drawing into the fixed 1600x900 gameView, so at 900x560 the panel draws at 56% scale into the window's top-left. Route every Replay layout read through the renderer's world-size rule and derive every position from the view size, then prove it at three window sizes.
CHECK_CMD: cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure
VISION: DISPLAY=:97 python3 tools/visual_check/check_replay_sizes.py
COMMIT: fix(0.5 A3): the Replay screens lay out in world units and survive 1600x900 / 1280x800 / 900x560
READ_BUDGET: grep -n 'window.getSize()' in the two src files and read ±40 lines around each of the 9 sites — do NOT read Replay.cpp (large) whole. Read include/ReplayLayout.hpp and tests/test_replay_layout.cpp whole (both small), tools/visual_check/harness.py by range (its layout() / print-layout reader and the letterbox crop). Strike NEXT_STEPS.md's A3 section by range only (±50 lines). Target: ≤25k tokens read. **Xvfb :97 is ONE fixed 1600x1024 screen: randr mode-setting raises `Xlib.ext.randr.BadRRModeError` (measured in A3 round 1, three occurrences) — resize the APP WINDOW with Xlib `ConfigureWindow`, never the screen. The geometry rule is provable headlessly with `--print-layout=WxH`, measured at this HEAD: PlayGame y=220.00 at 1600x900 → 136.89 at 900x560 (= ×560/900), DailyChallenge 260.00 → 161.78, PlayerCount 300.00 → 186.67. Assert the scaling there, where it is exact, and keep pixel sampling as the on-screen half.**
SCOPE:
  - `src/Replay.cpp`
  - `src/ReplayView.cpp`
  - `include/ReplayLayout.hpp`
  - `tests/test_replay_layout.cpp`
  - `tools/visual_check/check_replay_sizes.py`
  - `tools/visual_check/README.md`
  - `.summaries/0.5/NEXT_STEPS.md`
DO_NOT_TOUCH:
  - `.summaries/0.4/CONTEXT.md`
  - `.summaries/0.4/first_handoff.md`
  - `.summaries/0.4/LEDGER.md`
  - `.summaries/0.4/IDEAS.md`
  - `.summaries/0.4/hist_proof.cpp`
  - `main.cpp`
  - `CMakeLists.txt`
  - `src/StatsDashboard.cpp`
  - `src/GameRenderer.cpp`
  - `include/ChartPrimitives.hpp`
  - `tests/test_logger.cpp`
MILESTONES:
  - Pure helper first: ReplayLayout takes the WORLD size (the gameView size via the renderer's rule, never window.getSize()) and returns the geometry. Extend tests/test_replay_layout.cpp with a case that asserts the geometry at 1600x900, 1280x800 and 900x560 is the SAME world layout — it must fail before the conversion exists, because today the numbers come from the window.
  - Convert the nine sites: src/Replay.cpp (the windowHeight read and the size pair) and src/ReplayView.cpp (the track height, the full-window table rect, and the five size pairs). Draw in world units; convert the cursor with window.mapPixelToCoords before any hit-test.
  - Author tools/visual_check/check_replay_sizes.py BEFORE the fix lands: run at 1600x900, 1280x800 and 900x560, resolve every row BY NAME from Blackjack2 --print-layout[=WxH] (never a hard-coded pixel), crop in WORLD units through resizeView's letterbox, and assert the window is alive (baseline ink) before trusting any 0 diff. Record its red output at the unfixed tree in RESULT.md.
  - Prove the harness non-vacuous: revert the conversion (stash the src hunk), watch check_replay_sizes.py go RED at 900x560, restore, watch it go green. A check that has only ever reported 0 is indistinguishable from one pointed at empty space.
  - List the new script in tools/visual_check/README.md's table, and strike A3 in NEXT_STEPS.md.
FIRST_RED_TEST: The three-size case in tests/test_replay_layout.cpp. It fails before the fix because the geometry is derived from window.getSize(), so the 900x560 numbers differ from the 1600x900 ones; after the fix the world layout is identical at all three sizes.
OPEN_DECISIONS: None for A3. Do NOT build any Decision Fork (B2) or comparison (A2) surface in this round — A3 moves the coordinate space those features will be drawn into, and nothing else.
POSTCHECK:
  - bash -c 'a=$(grep -c "window[.]getSize()" src/Replay.cpp); b=$(grep -c "window[.]getSize()" src/ReplayView.cpp); echo "window.getSize() reads left: Replay.cpp=$a ReplayView.cpp=$b"; test "$a" -eq 0 -a "$b" -eq 0'
  - ctest --test-dir build -R 'Replay' --output-on-failure
  - bash -c 'test -f tools/visual_check/check_replay_sizes.py && DISPLAY=:97 python3 tools/visual_check/check_replay_sizes.py'
DONE_WHEN: All nine window-pixel reads are gone from the two files, the Replay screens survive 1600x900 / 1280x800 / 900x560 under a harness that resolves rows by name, and that harness has been shown to go RED at 900x560 when the conversion is reverted.

```

### A5 — The two test seams 0.4 named and never built 🟡 before B1

```step0
ORDER: 6
ITEM: A5
DRIVER: verify
TITLE: Build the layout-overlap seam and the state-field-reset sweep
HANDOFF_DIR: .summaries/0.5
BRIEF: handoff_prompt.md
GOAL: Build the two test seams 0.4's testing strategy named and never shipped. (1) A per-screen layout-overlap assertion — the class that catches U3 — asserting no rect overlaps at both 1600x900 and 900x560. (2) A sweep for "state field written but never cleared" — the class that catches B2 and B25 — run as a TEST with a named case per field, not as a grep. Both must land before B1 (#3 Leak Report) so the first feature is written against them, not around them.
CHECK_CMD: cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure
VISION:
COMMIT: test(0.5 A5): per-screen layout-overlap seam and the state-field reset sweep, as tests
READ_BUDGET: read tests/test_hud_layout.cpp and tests/test_presentation_layout.cpp whole (they are the shape to extend), include/HUDState.hpp and include/LayoutDump.hpp by range, CMakeLists.txt's test list by range. Strike NEXT_STEPS.md's A5 section by range only. NEVER read context_concise.md (48.7k chars) whole — the planner quotes into TASK.md the handful of lines the seams must satisfy. Target: ≤25k tokens read.
SCOPE:
  - `tests/test_hud_layout.cpp`
  - `tests/test_presentation_layout.cpp`
  - `tests/test_state_resets.cpp`
  - `CMakeLists.txt`
  - `.summaries/0.5/NEXT_STEPS.md`
  - `.summaries/0.5/context_concise.md`
DO_NOT_TOUCH:
  - `.summaries/0.4/CONTEXT.md`
  - `.summaries/0.4/first_handoff.md`
  - `.summaries/0.4/LEDGER.md`
  - `.summaries/0.4/IDEAS.md`
  - `.summaries/0.4/hist_proof.cpp`
  - `main.cpp`
  - `src/Replay.cpp`
  - `src/ReplayView.cpp`
  - `include/ChartPrimitives.hpp`
  - `tests/test_logger.cpp`
MILESTONES:
  - Seam 1, overlap: extend tests/test_hud_layout.cpp and tests/test_presentation_layout.cpp with a case per screen the 0.5 slate touches (Menu, Game, Replay, Daily, Progress), each asserting NO pair of layout rects overlaps at 1600x900 AND at 900x560. Name the cases "Layout overlap <screen>" so the postcheck can select them. Use the world size, never window pixels (A3's rule).
  - Seam 2, resets: add tests/test_state_resets.cpp with one named case per HUDState field — "State field reset <field>" — each asserting the field is written on some path and returns to its default on the screen-exit / new-shoe reset path. The sweep must be a test that enumerates the fields, so a field added later without a reset path goes red.
  - Register tests/test_state_resets.cpp in CMakeLists.txt's test list. An unregistered Catch2 file runs zero tests and the suite count never moves — that is how a seam "ships" while testing nothing.
  - Prove both seams non-vacuous: break one rect pair and one reset path, watch the named cases go RED, restore. Record the red output in RESULT.md.
  - Record the two seams as contracts in .summaries/0.5/context_concise.md (the shape a new screen must satisfy), and strike A5 in NEXT_STEPS.md.
FIRST_RED_TEST: "Layout overlap Replay" and one "State field reset <field>" case. The overlap case fails before the seam exists because no assertion of that shape exists at all; the reset case fails on the first field that has no reset path — name the field it catches.
OPEN_DECISIONS: None for A5. Do NOT build any Leak Report (B1) surface here: the seams are the testable ground B1 is written against, and a feature built inside them makes a red run name two suspects.
POSTCHECK:
  - bash -c 'n=$(ctest --test-dir build -N | sed -n "s/Total Tests: //p"); echo "suite: $n (phase open: 461)"; test "$n" -gt 461'
  - ctest --test-dir build -R 'Layout overlap' --output-on-failure
  - ctest --test-dir build -R 'State field reset' --output-on-failure
  - bash -c 'grep -q "test_state_resets.cpp" CMakeLists.txt && echo "new test file registered"'
DONE_WHEN: A layout-overlap case exists for every AppMode screen the slate touches at both 1600x900 and 900x560, the state-field sweep runs as a test with a named case per field, the new file is registered in CMakeLists.txt, the suite count is HIGHER than 461, and both seams have been shown to go red when the thing they check is broken.

```

---

## After the phase

The driver prints a summary table and appends one line per item to `PHASE_LEDGER.md` plus one JSON record per
item to `PHASE_METRICS.jsonl`. Then, in the same tree:

1. **Strike the landed items** in `NEXT_STEPS.md` Part A (A1, A8, A3, A5) and record what shipped and what
   was deliberately not built. The rounds are told to do this; verify it, because a doc that lies is how a
   stale claim survives.
2. **Re-measure the baseline** (branch, code HEAD, `ctest -N`, tree clean, profile md5) and write the new
   numbers into `handoff_prompt.md`'s "State right now".
3. **Open Part B** with `#3 Leak Report` (B1) — unblocked by A5 — and `#1 Decision Fork` (B2), unblocked by
   A3. A9's decisions get answered in those rounds' opening reports, one per idea.
4. **A4 stays parked** until the slate is done, then the five retired scripts get rewritten against the row
   tables the features moved, each proven red by breaking the code it checks.

**What the phase does NOT do:** it does not touch `.clineignore`, does not delete `ChartPrimitives` or the
Progress tab (A7), does not reopen B9 (A6), does not start 4b (A2), and does not answer A9's design forks.


