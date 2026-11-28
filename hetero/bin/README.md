# The hetero queue — how it works and how to run it

Start here. This is the operator's guide to the folder you are standing in.
`hetero_README.md` (same folder) is the deep history: every break, what caused it, and the
measurement that fixed it. Read that when something behaves strangely and this file does not
explain it.

---

## What the framework is

One sentence: **a queue that has a vision-capable model write a contract for each task, a
text-only model implement it, and a measurement layer decide whether it actually landed —
unattended overnight, waking you to a report.**

The design is not "two chat agents in a loop". The load-bearing idea is that the coder is
**graded by checks it cannot move**. Every item ships as a manifest with a `SCOPE` (what it
may touch), a `DO_NOT_TOUCH` (what must stay byte-identical), a `READ_BUDGET` (what each file
costs, so the coder knows what it can afford to open), and `POSTCHECK` commands that are
**shell commands the harness runs itself** — never the coder's own report of what it did. A
round that claims success and fails a postcheck is a FAIL. That is the whole trick, and it is
why the harness, not the model, holds the pen on the verdict.

The second load-bearing idea: **every check must be able to go red.** A gate that prints `ok`
over an empty set is worse than no gate, because it looks like a pass. So the harness carries
controls that mutate the code and prove each check fires (`hetero_selftest.py`, ~400
controls), and several checks exist purely to report their own denominator —
`scope_parsable`, `dnt_declared` — because "nothing declared, nothing violated" is the failure
mode this project has been killed by more than once.

---

## The two roles, and the machines they run on

| Role | GPU | Port | Model | Context | Notes |
|---|---|---|---|---|---|
| **Planner** | 0 | `localhost:8080` | `swift-1.5-iq3_s` | 262,144 | vision + deep reasoning; authors the contract; **read-only by convention** |
| **Coder** | 1 | `localhost:8787` | `qwen3.8-flash-next-coder-iq1_m` | 131,072 (~126,241 usable) | text only; edits the tree; measured, not assumed |

Both are local Strata servers. Start them with **`~/Documents/strata/Strata/launch-both.sh`**
(one script, both servers, readiness probe, RAM/VRAM report, and guards that refuse to start
a second copy of a server that is already answering).

Two measured facts worth knowing before you tune anything:

- **The context ceiling is the real constraint.** Across 9,073 logged planner prompts the
  maximum is **262,131 tokens against a 262,144 ceiling** — 13 tokens of headroom, and the
  record grows every round. Keep the ledgers compacted (`hetero_compact.py`); that is where
  headroom comes from. A prompt over the ceiling is an HTTP 400.
- **System RAM is not what breaks the queue.** Measured 2026-11-26: zero CPU `oom-kill:`
  records, memory PSI ~0, and a full fresh configure + `cmake --build -j8` + the 662-test
  suite bottoms at 4.42 GB available and passes 662/662. The models' ~78 GB resident is by
  design (MoE experts stream from disk). Cutting it makes them page *more*. VRAM is the tight
  one: both cards at 94-95%. The harness now records RAM + swap + PSI + free VRAM **at the
  instant it kills a leg**, so the next launch answers this with data instead of argument.

## Tuning CPU parallelism — which files cap the cores

btop on this box showed a few cores busy while ~30 sat idle. Two independent knobs caused that,
and they live in **two different repos**:

| Knob | File | Was | Now | Change it with |
|---|---|---|---|---|
| Compile jobs (`-j`) | `lib/hetero_lib.py` → `build_jobs()`; used by `hetero_phase.py`'s `DEFAULT_CHECK_CMD` + `sync_build()`, `hetero_orch.py`'s `--check-cmd` default, `hetero_setup.py`'s printed command | typed: `-j8`, `-j8`, `-j4` | computed: `min(cores, (MemAvailable − headroom) / 512 MB)` | `HETERO_BUILD_JOBS=N` in `hetero/.hetero.env` |
| Test jobs (`ctest -j`) | same helper → `test_jobs()` | `-j8`, and **no `-j` at all** in the orchestrator default (the ~660-case suite ran serially) | computed, same rule at 200 MB/job | `HETERO_TEST_JOBS=N` |
| CPU expert pool (inference) | `~/Documents/strata/Strata/strata-swift-iq3_s.json` (planner) and `strata-coder-iq1_m.json` (coder), flag `--pool-workers` | **4** — the log said `4 pool workers on logical processors 2,4,6,8, the host thread on 0`, CPUs 10–31 idle | **15** each (the count this box's engine log recorded before: 7 P-core primaries + 8 E-cores + the host) | `~/Documents/strata/Strata/launch-both.sh --pool-workers N` (patches both JSONs, backs them up), then restart the servers |

Why the build jobs are **RAM-capped, not core-capped**: the two servers hold ~84 GB of the
94 GB, and a compile job peaks at **378 MB RSS** (measured, `/usr/bin/time -v` on
`src/GameRenderer.cpp`, the heaviest TU). `-j32` with both servers up is a swap storm; a leg
that swaps runs slow, and a slow leg hits its wall-clock deadline — the
`rc 124 / LEG HIT ITS WALL / no_run_result` line in the phase ledger. So the number tracks the
machine: with the servers stopped and ~90 GB free it sizes itself to the whole box on its own.
`hetero_phase.py` prints the arithmetic at gate time (`[phase] jobs=build -jN / test -jM …`).

The pool is the opposite case: workers are **threads**, not RAM, so raising it costs no memory.
`--pool-workers 0` is the engine's own default (every physical core except the host's — 23
here). This CPU is hybrid (8 P-cores + 16 E-cores = 24 physical, 32 logical), and the engine's
docs warn that on a hybrid CPU *fewer* workers can be faster, so measure it:
`~/Documents/strata/Strata/setup.sh --calibrate`, and watch the startup line
`strata generate: N pool workers on logical processors …`.
**Restarting a server kills any leg in flight** — check `launch-both.sh --status` and
`pgrep -fa 'hetero_launch06|hetero_orch|hetero_phase'` first.

`--workers` in `hetero_orch.py` is deliberately **1** and is *not* a CPU knob: the coder is one
server on a GPU at ~95 % full, so N coders means N streams against one card, not N cores.

---

## The pipeline, one item at a time

```
PHASE_X.md  ──►  PLANNER leg  ──►  TASK.md  ──►  CODER leg  ──►  POSTCHECKs
 (the manifest)    (authors the      (the shared     (edits the       (shell, run
  written by        contract, may      contract,      tree,            by the
  you/planner)      widen SCOPE)       one file)      writes RESULT)   harness)
                                                                    │
LEDGER.md  ◄──  NIGHT_REPORT_X.md  ◄──  acceptance metrics  ◄──────┘
 (append-only)   (per item)             (gate_passed, scope_respected,
                                          scope_complete, do_not_touch_clean,
                                          read_budget, coder_finished_clean, …)
```

Per item, in order:

1. **Preflight** (`hetero_phase.py` → `hetero_healthcheck.py` + `hetero_requote.py`): the
   tree must be clean of unexplained dirt, the servers must answer, and every `READ_BUDGET`
   number in the manifest is **re-measured from the tree** — a claim that rots (an item lands,
   grows a file, and the next manifest quotes the old size) is rewritten before the leg runs.
2. **Planner leg** reads the manifest and writes `TASK.md`, the coder's contract. It may
   *widen* SCOPE (add a file it needs) but **may not shrink its own gate** — removing a
   POSTCHECK or a DO_NOT_TOUCH entry widens what can pass, and it is the party being graded.
3. **Coder leg** implements it under a wall clock and a stall watchdog. Two clocks, because
   the CLI's own `--timeout` bounds a single request, not the run.
4. **Postchecks** run in the repo, by the harness.
5. **Acceptance metrics** score the round: did it stay in scope, did it deliver every declared
   file, did it leave the do-not-touch set byte-identical, did it stay inside its read budget,
   did the leg finish cleanly.
6. **Verdict** → `LEDGER.md` (append-only), `NIGHT_REPORT_X.md`, and the round's own
   `TASK.md`/`RESULT.md` are snapshotted into `~/.cache/hetero_phase/<timestamp>/`.

A round that dies mid-flight is **rescued, not discarded**: the tree is preserved and
committed as `rescue(...)` with a `NEEDS-REVIEW` label, because a green-postcheck FAIL from a
dead leg is not the same fact as a red-postcheck FAIL from a finished one.

---

## The folder

```
hetero/
  .hetero.env        ← role config: which model, which port, which provider. Sourced by
                       every launcher. One line here is the whole change when a port moves.
  bin/               ← THE OPERATOR'S FOLDER. Everything you run. START HERE.
    README.md              ← you are here. The operator's guide to the framework.
    hetero_README.md       ← the deep history: every break, cause, and fix.
    hetero_EXAMPLES.md     ← worked command examples, copy-pasteable.
    hetero_quickstartprompt.md
                           ← the prompt you paste to start an agent inside this framework.
    hetero_launch07.sh     the 0.7 queue: 6 gates, then launch. --check rehearses; --go A / B / C.
    hetero_launch06.sh     the 0.6 queue: 5 gates, then launch.  --check rehearses.
    hetero_launch.sh       the 0.5 slate launcher (same gates, hard-coded slate).
    hetero_stop.sh         stops a running queue AND every coder leg's own session.
  lib/               ← THE MACHINERY. What the agent runs; you rarely do.
    hetero_phase.py, hetero_orch.py, hetero_metrics.py, hetero_overnight.py,
    hetero_healthcheck.py, hetero_requote.py, hetero_replay.py, hetero_selftest.py,
    hetero_compact.py, hetero_setup.py, hetero_lib.py, hetero_trace.py,
    hetero_coder_ctx.py, hetero_ideas_split.py
```

**The repo root holds NO harness files.** Everything lives under `hetero/`. Run a module by
its path: `python3 hetero/lib/hetero_healthcheck.py`.

The harness moved out of the root on 2026-11-26, and for one commit ten 39-line forwarding
stubs stayed behind because the 0.6 record cites the old root paths — 72 citations,
`hetero_healthcheck.py` alone 25 times, in prose a coder reads and in POSTCHECK commands that
run verbatim. They are gone now, and the invariant is pinned by a control
(`hetero_selftest.py`, section xx): **the root must contain no `hetero_*.py`**, and the red half
proves the control fires when one appears.

What makes the citations safe without stubs is that the citation gate resolves a cited name by
**file name in `hetero/lib/` or `hetero/bin/`**, not by the literal path written in the prose.
So a ledger line that says "`hetero_healthcheck.py` exited 1" still resolves. The live
manifests, which are instructions to a coder rather than a record of the past, name the real
path: `hetero/lib/hetero_replay.py`. Historical documents — the 0.5 runbooks, the ledgers, the
night reports — keep the paths as they were written, because they are evidence of what
happened, not directions for what to do.

---

## How to run it

From the **repo root**, in this order:

```bash
# 0. start the two model servers (separate repo)
~/Documents/strata/Strata/launch-both.sh            # both, with readiness + RAM/VRAM report
~/Documents/strata/Strata/launch-both.sh --status   # what is up, right now

# 1. is the box safe to launch on?  (servers, ports, tree, budgets, vacuity)
python3 hetero/lib/hetero_healthcheck.py

# 2. rehearse: run all six gates, print the plan, launch NOTHING
hetero/bin/hetero_launch07.sh --check

# 3. launch, unattended (0.7 is three nights: A = 1-9, B = 10-17, C = 18-25)
hetero/bin/hetero_launch07.sh --go A

# 4. while it runs
python3 hetero/lib/hetero_overnight.py --status
tail -f /tmp/overnight.out

# 5. stop it (walks the tree: the queue AND every clite leg's session)
hetero/bin/hetero_stop.sh            # TERM, escalate to KILL on survivors
hetero/bin/hetero_stop.sh --hard     # KILL at once

# 6. prove the harness itself is honest (slow: ~15 min, spawns real rounds)
python3 hetero/lib/hetero_selftest.py
```

The launchers resolve the repo root from their own location, so they work from any cwd.

**Type `./script.sh`, not `sh script.sh` — and if you do use `sh`, it now works.** Every
script in `hetero/bin/` is bash (`#!/usr/bin/env bash`) and `/bin/sh` on this box is **dash**.
`sh hetero_stop.sh` printed `hetero_stop.sh: 66: set: Illegal option -o pipefail` and stopped
**nothing**: a failed builtin in dash is non-fatal, so the script kept going and died at
`declare -A`. The same hit landed on `launch-both.sh` (line 53), where the half-run died at
`EXTRA=()` having started and stopped nothing. Each bash script now re-execs itself under bash
when a POSIX sh invokes it, and `hetero_selftest.py` control (kk) pins that — the static half
(guard must precede the first `set -o pipefail`, because dash parses one command at a time) and
the dynamic half (a real `sh hetero_stop.sh` must reach its `VERDICT:` line).

---

## The six gates, and what each one catches

The launcher refuses to launch on a red gate. That is the point.

| Gate | Runs | What it catches |
|---|---|---|
| **0** | the orchestrator brief resolves | A handoff dir with no `handoff_prompt.md`. Every leg then exits 2 **before a coder starts**, the queue calls it "no source work to preserve", spends the retry, and moves on — a whole slate burns at ~26 s/item with zero code written. Measured 2026-11-28 on 0.7: gates 0-4 all green, launch died 15 times in six minutes, 15 junk commits. 0.6's brief is a symlink to `../0.5/handoff_prompt.md`; a new slate dir must make that link. |
| **1** | `hetero/lib/hetero_requote.py --check` | A `READ_BUDGET` claim that no longer matches the tree. A claim goes stale the day an item lands and grows a file a later manifest quotes. Measured: re-measured by hand at 17:40Z, re-rotted by 22:06Z, two items PREFLIGHT-halted with **no leg ever run**. |
| **2** | `hetero/lib/hetero_healthcheck.py` | Servers unreachable, a model id that does not match, a dirty tree with unexplained files, and — the important one — **a check whose denominator is zero**. A guard watching nothing prints `ok` forever. |
| **3** | `hetero/lib/hetero_replay.py --verify-rows --expect landed` | That "landed" is real. It re-runs each landed item's **own** POSTCHECK blocks. A row that says landed and fails its own checks is a lie in the ledger. |
| **4** | `hetero/lib/hetero_replay.py --item <unbuilt> --expect unlanded` | **Rule 0: can the gate go red at all?** It takes an item the audit says is *unbuilt* and demands its checks fail. An unbuilt item whose checks pass is a gate that passes everything. The item is derived from the slate, never hard-coded, so it cannot rot. |
| **5** | `--dry-run` funding slack | Arithmetic that funds a round it cannot finish. `rounds_fundable = (wall-900-leg)//leg`, so **raising** the item wall funds more legs, which re-consumes the wall. A `WILL RUN WITH NO GATE SLACK` line means the round will be funded, run, and killed mid-build. |

Gate 5 is the one that bites at launch time, and it is why `--check` is not optional. Gate 0 is the one that bites hardest when you forget it — and on 2026-11-28 it was forgotten, so it now exists.
---

## What every file does

### `bin/` — you run these

| File | What it is |
|---|---|
| `hetero_launch07.sh` | The 0.7 queue launcher (26 items, `.summaries/0.7/PHASE_D*.md`). Gates 0-5, then `hetero_overnight.py --cascade --retry-passes 1 --xvfb` under `systemd-inhibit`. `--check` rehearses; `--go A` (files 1-9), `--go B` (10-17), `--go C` (18-26) split the slate by FILENAME — the harness re-sorts each phase by ORDER — so a 72 h cap never cuts a night mid-slate. Measured 2026-11-28: 13,500 s is the slack-clean item wall for the 3,600/4,200/5,400 legs (all 26 rows); 12,600 is ZERO-slack on 15 of 26 and gate 5 halts on it (trap 26). Worst 2-pass per night: A 67.5 h, B 60.0 h, C 67.5 h. |
| `hetero_launch06.sh` | The 0.6 queue launcher. Gates 0-4, then `hetero_overnight.py --cascade --retry-passes 1 --xvfb` under `systemd-inhibit` so the box does not sleep mid-round. `--check` runs every gate and launches nothing. It states the item clock and the budget from measurements, not guesses. |
| `hetero_launch.sh` | The same shape for the 0.5 slate (hard-coded manifest, 12,600 s item wall). Kept because 0.5 is the slate that landed and is what gate 2 replays. |
| `hetero_stop.sh` | Stops a queue **and every coder leg's own session**. Killing the queue parent alone leaves legs running: they are separate process groups, and a leg that outlives its queue writes into a tree nobody is grading. TERM first, KILL on survivors; `--hard` skips TERM. |

### `lib/` — the machinery

| File | What it does |
|---|---|
| `hetero_phase.py` | **The round driver.** Parses a manifest, runs preflight, dispatches the planner leg then the coder leg, owns the two wall clocks (deadline + transcript-stall watchdog), snapshots the round's `TASK.md`/`RESULT.md` into the round cache, runs the postchecks, and forms the verdict. Also owns `unexplained_dirt` (the clean-tree gate) and the record fold. |
| `hetero_orch.py` | **One round.** Builds the planner and coder prompts, invokes the CLI, extracts the reply, and enforces the role rules (planner read-only by convention, coder allowed to edit). |
| `hetero_metrics.py` | **The measurement layer.** Scores a round from the diff and the transcript: `gate_passed`, `scope_respected`, `scope_complete`, `do_not_touch_clean`, `read_budget`, `whole_file_reads`, `forbidden_whole_reads`, `coder_finished_clean`, plus the vacuity guards `scope_parsable` / `dnt_declared`. Stdlib only. |
| `hetero_overnight.py` | **The queue.** Sequences items, funds each round from the wall clock, retries a failed item once, keeps the lock, writes `LEDGER.md` and the per-item night report. `--status`, `--dry-run`, `--cascade`. |
| `hetero_healthcheck.py` | **The preflight gate.** Servers, model ids, ports, the tree, the coder's context window, harness lint (a module referencing a name it never defines), and every zero-denominator guard. Prints `ALL GREEN — safe to launch` or refuses. |
| `hetero_requote.py` | Re-measures every `READ_BUDGET` size claim in a manifest **from the tree** and rewrites it. `--check` reports drift without writing. |
| `hetero_replay.py` | Re-verifies items by running their **own** step-0 POSTCHECK blocks. This is what makes a `landed` row mean something, and it is gate 2 and gate 3. |
| `hetero_selftest.py` | **The controls suite.** Scores the real historical round, then proves every check can go red — by mutating the code and re-running. ~400 controls, each with a written reason. `ALL CONTROLS PASS` is the harness's own gate. |
| `hetero_compact.py` | Keeps the append-only ledgers small enough to be read: moves old entries to `*.archive.md` and leaves an index pointer. This is the context-headroom lever. |
| `hetero_setup.py` | Populates the two per-role CLI provider configs and syncs the resolved ids and provider keys into `.hetero.env` so `-m` / `-P` never drift. |
| `hetero_lib.py` | Shared helpers, stdlib only: the role URLs (the single source of truth for the ports), the handoff dir, and the leg-funding arithmetic every launcher and the queue share. |
| `hetero_trace.py` | Shows what a role's agents **actually did**, from the CLI's own session log — not what it said it did. |
| `hetero_coder_ctx.py` | Raises/tunes the coder server's context ceiling. This is how the coder window went 65,536 → 131,072. |
| `hetero_ideas_split.py` | Splits the ideas file into one file per idea, for the queue to consume. |


---

## The rules the framework enforces (and why each exists)

These are not style preferences. Each one is a scar.

- **Scope is a two-way contract.** Touching a file outside `SCOPE` fails `scope_respected`.
  Skipping a declared file fails `scope_complete`. Both directions, because a round that
  wanders and a round that quietly does half the job are different failures.
- **`DO_NOT_TOUCH` is judged by content hash**, not by a porcelain diff — a file that was
  already dirty when the round started never enters the touched set, so a porcelain-based
  check calls a real edit "not delivered".
- **The read budget is real.** The coder's window is ~126k tokens. A manifest bills each file;
  reading whole a file that was billed *by range only*, or opening one the manifest says never
  to open, is billed and fails `read_budget` / `forbidden_whole_reads`.
- **Red first.** A test that passes before the fix proves nothing. The manifest demands the
  failing output be captured **while red**, and a report that claims red without the artifact
  is marked as unproven.
- **The record is a deliverable.** Each round writes its own `RESULT_<ITEM>.md`; the harness
  folds it into the root `RESULT.md` **before** postchecks run, so the greps keep working and
  no round can overwrite its predecessor's report. (Before this, `RESULT.md` was one shared
  file each round overwrote — two rounds' reports were destroyed that way.)
- **A dead leg is rescued, not discarded.** Preserve the tree, commit it, label it
  `NEEDS-REVIEW`. A green-postcheck FAIL from a killed leg and a red-postcheck FAIL from a
  finished one are not the same fact.

## Where the record lives

```
.summaries/<slate>/
  PHASE_<ITEM>.md        the manifest: SCOPE, DO_NOT_TOUCH, READ_BUDGET, POSTCHECK, DONE_WHEN
  LEDGER.md              append-only queue record   (+ LEDGER.archive.md)
  PHASE_LEDGER.md        append-only per-round record (+ .archive.md)
  NIGHT_REPORT_<ITEM>.md what the round delivered, per item
  METRICS.jsonl / PHASE_METRICS.jsonl   the machine-readable acceptance rows
  RESULT.md              the folded report (canonical; POSTCHECKs grep this)
~/.cache/hetero_phase/<timestamp>/       each round's TASK.md, RESULT.md, driver log
~/.cache/hetero_phase/halted/<ITEM>-<ts>/ a halted round, tree preserved
```

## When it halts

- **`PREFLIGHT HALT: unexplained dirt`** — the tree has files no round is declared to touch.
  The gate is deliberate: a round must not start on a tree someone else left half-edited.
  Commit the file, delete it, or if it is harness residue from a killed run, remove it. A
  killed `hetero_selftest.py` leaves its fixture behind; that is a known, harmless case.
- **A queue is already running** — the launcher refuses. `hetero_overnight.py --status`, then
  `hetero_stop.sh`. The lock is `/tmp/hetero_overnight.lock`, cleared by a clean stop.
- **A round was halted by the harness** — look in `~/.cache/hetero_phase/halted/`. The
  `MANIFEST.txt` there names the reason and preserves the tree.
- **A leg died mid-round** (`no_run_result`) — the tree is rescued and labelled
  `NEEDS-REVIEW`. Read the acceptance row before believing the label:
  `scope_complete: SKIPPED: ['RESULT.md']` names a missing **report**, not missing code. That
  distinction has cost hours to get wrong.
- **The selftest fails** — do not launch. The harness's own controls are the only reason the
  queue's verdicts mean anything.

## Read before you change anything

1. **Every check must be able to go red.** If you add one, add a control that mutates the code
   and proves it fires, and one in the opposite direction proving it does not fire on good
   work. A gate that fires on everything gets switched off; a gate that watches nothing prints
   `ok` forever.
2. **Isolate the mechanism.** Two mutations that both make a control pass are one control, not
   two. When a mutation fires zero controls, the control is not testing what it claims.
3. **Beware `__pycache__`.** A mutated source file of the same byte size matches the cached
   `.pyc` and `importlib` serves the cache — the mutation silently does nothing. Unlink
   `__pycache__` before any mutation test.
4. **Numbers must be measured, and re-measured when they do not reproduce.** Several gates
   exist because a transcribed number rotted. If you quote a size, a count, or a token figure,
   say how it was measured, and re-check it before you commit it.
5. **The manifests are the coder's contract.** Text in `PHASE_*.md` is read by a model on a
   token budget and grepped by POSTCHECKs. Editing it changes what a future round is told and
   what it is graded on.
6. **The harness moves slowly on purpose.** It is graded by whether it catches a real failure,
   so a change is only real when a control demonstrates the failure it claims to catch.
