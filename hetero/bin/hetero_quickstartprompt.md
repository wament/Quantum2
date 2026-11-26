# HETERO QUICKSTART — scripts, modes, flags

> **What this is.** The copy-paste layer. Scripts you can run without thinking, what each of the
> six work modes is for, and what every flag on every tool actually does (and what it will bite
> you with). For the *discipline* — the laws, the traps, the measure-before-touching ritual —
> read **`.summaries/0.5/hetero_maintainer_prompt.md`**. For the design rationale, read
> **`hetero_README.md`**. This file is the one to keep open while you type.
>
> **Every number in here is a snapshot from 2026-11-20.** Re-measure before you trust one.

---

## 0. Environment — paste this first, every session

```bash
cd ~/Documents/Quantum2
export PATH="$HOME/.local/bin:$PATH"          # clite is NOT on a non-login shell's PATH
set -a; source hetero/.hetero.env; set +a
```

Two servers must be up: **planner** `localhost:8080` (vision, 262,144 ctx) and **coder**
`localhost:8787` (text-only, 131,072 ctx ≈ **126,241 usable**). Configs live in
`~/.cline-planner/` and `~/.cline-worker/`. `--xvfb` brings up display **`:97`** for the
visual-check harness.

---

## 1. The scripts

### 1a. Measure — the preflight ritual (run this before touching anything)

```bash
cd ~/Documents/Quantum2
export PATH="$HOME/.local/bin:$PATH"; set -a; source hetero/.hetero.env; set +a

git --no-pager log --oneline -5; git status --porcelain
hetero/lib/hetero_healthcheck.py; echo "healthcheck exit=$?"
python3 hetero/lib/hetero_replay.py --part-b --verify-rows --expect landed | tail -8
python3 hetero/lib/hetero_replay.py --part-b --item B2c --expect unlanded | tail -4
python3 hetero/lib/hetero_overnight.py --part-b --dry-run | grep -E '^  B'
ctest --test-dir build -N 2>/dev/null | tail -1
md5sum ~/.local/share/blackjack/saves/player_profile.json
ps -eo pid,pgid,etime,pcpu,cmd | grep -Ei 'hetero|clite' | grep -v grep
setsid nohup hetero/lib/hetero_selftest.py > /tmp/selftest.txt 2>&1 < /dev/null & disown   # ~4 min
```

### 1b. Launch the whole slate, unattended

```bash
hetero/bin/hetero_launch.sh 10          # REHEARSE: runs every gate, prints the command, launches nothing
hetero/bin/hetero_launch.sh 10 --go     # LAUNCH a ~10 h dispatch window
```

The script runs the gates **in front of** the launch and refuses on a red one: healthcheck,
`hetero_replay --expect landed`, the rule-0 control, the dry-run plan (it fails if any item prints
`WILL NOT RUN`), and "is a queue already running". It backgrounds under `systemd-inhibit` so it
survives the terminal closing, and prints the log path, the watch commands, and the stop command.

### 1c. Launch phase 0.6 (the `PHASE_C*` slate)

```bash
hetero/bin/hetero_launch06.sh --check   # REHEARSE: four gates + the plan, launches NOTHING
hetero/bin/hetero_launch06.sh --go      # LAUNCH the 11-item 0.6 slate (42 h budget, 5.5 h per item)
```

`hetero_launch.sh` is **0.5's** slate and 0.5's clock; `hetero_launch06.sh` is 0.6's. The clock
matters: 0.5's default `--item-timeout 12600` is B4b's **zero-slack** value, and at 12600 every
0.6 item is zero-slack — the round gets funded, runs, and is killed mid-build for arithmetic
(trap 26). 19800 funds the slate's largest `TIMEOUT` (5400) with real gate slack, and the
launcher **halts** on any `WILL RUN WITH NO GATE SLACK` line rather than launching it.

Its four gates: healthcheck; the **0.5** verify rows (a 0.6 round must not un-land a 0.5 item —
that is exactly how trap 31 blocked a launch); the rule-0 control with the UNBUILT item
**derived** from `--audit`, never hard-coded; and the funding-slack dry-run.

Watch it (the operator's job, not the maintainer's — trap 28):

```bash
tail -f /tmp/overnight_06.out
python3 hetero/lib/hetero_overnight.py --status
ls -la --time-style=+%H:%M:%S ~/.cache/hetero_phase/<ts>/
hetero/bin/hetero_stop.sh                    # safe stop; --hard sweeps every process group
```

What it runs, if you want to run it by hand:

```bash
systemd-inhibit --what=idle:sleep --who=hetero-overnight --why="Part B slate" \
  python3 hetero/lib/hetero_overnight.py --part-b \
    --cascade --retry-passes 1 --xvfb \
    --item-timeout 12600 --total-budget 36000 --yes \
    > /tmp/overnight.out 2>&1 &
```

**`--item-timeout 12600` is the floor, not a preference:** B4b's `TIMEOUT: 5400` needs
`2×5400 + 900 gate reserve + 900 kill margin = 12600`. Lower it and B4b prints `WILL NOT RUN`.
**`--total-budget` is a dispatch gate, not a clock** — checked before each dispatch, never
interrupting one — so a 10 h window can run up to 3.5 h past the 10th hour. Use `43200` (12 h) to
clear the whole slate in one night.

`--part-b` is shorthand for the six `PHASE_B{1..6}.md` manifests in slate order. Passing all six
together is safe **only** because the landed items carry `DRIVER: verify` (seconds each) — without
it this launch re-dispatches committed work at ~4,000 s a pop.

### 1c. Launch a prefix, or start mid-slate

```bash
# a prefix (no operator-token items, no open product decisions):
python3 hetero/lib/hetero_overnight.py --manifest .summaries/0.5/PHASE_B3.md \
  --manifest .summaries/0.5/PHASE_B4.md --only B3,B4a,B4b,B4c \
  --cascade --xvfb --item-timeout 12600 --total-budget 21600 --yes

# resume from an item: --from takes ONE manifest, not several (several + --from exits 1)
python3 hetero/lib/hetero_phase.py --manifest .summaries/0.5/PHASE_B4.md --from B4b --dry-run
```

### 1c-bis. Resume after a partial night — the audit does this now

**The harness used to know only what a round SCORED, never what the tree CONTAINS.** So an item
that landed by rescue (B3, B5a) or by a committed round (B4a) was still declared a full round, and
a relaunch paid ~1 h each to redo it — **6.0 hours** of already-finished work after one real
night. And an item that finished 5/6 built was dispatched to rebuild all 6.

That is now automatic, in three places:

```bash
# ASK: what is built, and what would a relaunch burn? (no agent legs; ~2-3 min)
python3 hetero/lib/hetero_replay.py --part-b --audit

# MARK: write DRIVER: verify into every item the audit PROVED landed
python3 hetero/lib/hetero_replay.py --part-b --mark          # dry run, prints what it would do
python3 hetero/lib/hetero_replay.py --part-b --mark --yes    # writes it; then commit the manifests

# LAUNCH: hetero_launch.sh runs the audit as gate 4/4, and hetero_overnight.py prints the
# same table at launch. The driver also audits each item with a prior attempt BEFORE
# dispatching it, and marks it itself.
hetero/bin/hetero_launch.sh 10 --go
```

**The six classes, and why each one matters:**

| Class | Meaning | Action |
|---|---|---|
| `VERIFY-ROW` | marked `DRIVER: verify` | 0.1 s, measures, dispatches nothing |
| `LANDED` | all green **and** a prior attempt proves the checks could be red | **mark it** — a relaunch is pure redo |
| `VACUOUS-GREEN` | all green, **never dispatched** | **must dispatch** — those greens are *guards*, not features |
| `PARTIAL` | some green, some red, prior attempt on record | **seeded, not rebuilt** — the round is told which checks to finish |
| `UNBUILT` | no feature check green | dispatch blind |
| `NO-CHECKS` | declares no `POSTCHECK` block | nothing measures its own goal — never trust it as done |

`VACUOUS-GREEN` is the class that keeps the audit honest. **B6b shows 4/7 green and has never
run.** B4b shows 3/5, of which **two pass vacuously on a missing file** (`! grep -rn "SFML"
include/Simulator.hpp` is true when the header does not exist) and one is a suite floor — so
**zero feature checks are green** and it is `UNBUILT`. A green check on an unbuilt item is a
guard, never a feature (rule 0).

**The planner may amend its own manifest** — widen `SCOPE` for a file the round discovers it
must write, add a `POSTCHECK`, raise `TIMEOUT`, record the repair. That is the permission that
lets a `PARTIAL` item be *finished* instead of rebuilt. **It may not shrink its own gate:**
`hetero_phase.py` snapshots the item's claim sets before the round and compares them after —
removing a `POSTCHECK`, rewording one into a tautology, or dropping a `DO_NOT_TOUCH` entry is a
**hard FAIL**. Sets, not text, so a reword reads as remove+add.

Green under its own postchecks **+ a FAIL score = the checker was wrong, not the work.** Do not
"fix" working code to satisfy a broken check.

### 1d. Watch it live

```bash
python3 hetero/lib/hetero_overnight.py --status          # where it got to, no dispatch
python3 hetero/lib/hetero_trace.py coder --tools -n 40   # what the coder ACTUALLY did
ls -lat ~/.cache/hetero_phase/ | head         # newest round's dir
```

**Blocking — one per terminal, they never return:**

```bash
tail -f /tmp/overnight.out
watch -n 60 'ctest --test-dir build -N | tail -1; git --no-pager log --oneline -3'
```

`--status` is the one to script; it prints the last items with their scores, the coder's tool
call count, the newest ledger line, and the report path.

### 1e. Stop it cleanly — end the run early

```bash
hetero/bin/hetero_stop.sh
```

It walks the queue's **whole descendant tree** *and* sweeps every harness process **by its own
name**, signals **every group and every recorded pid**, then verifies the **legs** are gone,
shows the tree, lists what `--cascade` preserved under `~/.cache/hetero_phase/halted/`, and
**prints the resume recipe**. `hetero/bin/hetero_stop.sh --hard` skips the TERM grace — it does **not**
skip the verification, and it exits **non-zero** naming every survivor. Read the `VERDICT:` line.

**Why a sweep and not only the tree (v3, 2026-11-22):** the tree walk needs a **live** queue.
Kill the queue parent and `pgrep -f 'python3 hetero/lib/hetero_overnight.py'` matches nothing, so v2 printed
*"no queue running."* and **exited 0** — with the leg, reparented to init and a session leader in
its own group, still generating tokens. The sweep matches the three drivers by argv and a **leg by
the role config dir it is pinned to** (`--config …/.cline-worker` / `.cline-planner`), so an
orphan is in the kill set by its own name. It is anchored on those dirs, **not** on the bare word
`clite`: your own IDE Cline session runs on `~/.cline` and is never a target.

**Why the tree and not one group:** `hetero_phase.py:758` spawns every `clite` leg with
`start_new_session=True`, so each leg is a **session leader in its own process group** — a group
signal aimed at the queue **cannot reach it**. That split is deliberate (the driver's watchdog
needs its own group to `os.killpg` the node subtree), but it means the queue's group is not the
run. The snapshot must happen **before** signalling: once the queue dies the legs are reparented
to init and the parent chain is gone, so they cannot be found afterwards. The first version of
this script killed only the queue's group, printed *"queue gone after 5s"*, and left the leg
generating tokens — the operator had to close the LLM by hand.

**Why a script and not `pkill`:** `pkill -f 'python3 hetero/lib/hetero_overnight.py'` matches its **own**
command line, and a `--status` / `--dry-run` invocation matches the pattern with the operator's
**interactive shell** as its process group. Both have happened on this box: a hand-written
`pkill --status` killed the shell that ran it, and a `pkill` placed in the **same command line as
a heredoc that contains the plain pattern** killed the shell writing the heredoc.
`hetero_stop.sh` filters those out and refuses to signal its own group or any group led by a shell.

The GPU servers (`localhost:8080` / `:8787`) are **never** in the kill set: they are not
descendants of the queue, they are shared, and `hetero_healthcheck.py` probes them. Killing the
**client** stops the in-flight request; killing the server costs a restart and breaks the launch.

Manual fallback, if the script is unavailable:

```bash
ps -eo pid,pgid,ppid,cmd | awk '/hetero_(overnight|phase|orch)\.py/ && !/awk/'  # ALL of them
kill -TERM -<queue PGID>        # the MINUS: the whole group
kill -TERM -<leg PGID>          # the leg is its OWN group -- this is the one that stops inference
sleep 8; ps -eo pid,pgid,etime,pcpu,cmd | grep -Ei 'hetero|clite' | grep -v grep
git status --porcelain                                         # clean it; a dirty tree halts later items
```

The queue lock is `fcntl.flock` — a leftover `/tmp/hetero_overnight.lock` is **harmless**, the
kernel released it when the holder died. Do not delete it as a "fix".

### 1f. One item, by hand, with a human in the loop

```bash
python3 hetero/lib/hetero_phase.py --manifest .summaries/0.5/PHASE_B2.md --only B2c --no-commit --dry-run
python3 hetero/lib/hetero_phase.py --manifest .summaries/0.5/PHASE_B2.md --only B2c --no-commit --xvfb
```

`--no-commit` runs **one** item and stops, leaving the work for you to inspect.

### 1g. One round, no manifest (a single goal, planner + coder)

```bash
hetero/lib/hetero_orch.py "<one-line goal>" --repo . --brief handoff_prompt.md \
  --verify --strict \
  --check-cmd "cmake --build build -j$(nproc) && ctest --test-dir build -j$(nproc) --output-on-failure"
```

The driver's own default gate is that string with the `-j` counts **sized automatically** —
`hetero_lib.build_jobs()/test_jobs()` take the smaller of the core count and what free RAM can
pay for (`HETERO_BUILD_JOBS` / `HETERO_TEST_JOBS` pin them; see `README.md`
§"Tuning CPU parallelism"). Omitting `--check-cmd` is the normal thing to do.

### 1h. Triage a round that scored FAIL

```bash
python3 hetero/lib/hetero_replay.py --part-b --item <ID> --expect landed   # is the feature real? (exit 1 = not built)
python3 hetero/lib/hetero_trace.py coder --tools -n 60                     # what it ACTUALLY did
python3 hetero/lib/hetero_trace.py planner --tools -n 40
python3 hetero/lib/hetero_overnight.py --status                            # per-item score + postcheck tally
ls -lat ~/.cache/hetero_phase/ | head -5                        # newest round dir, and halted/
cat ~/.cache/hetero_phase/<ts>/<ITEM>.log                       # the round's own log
ls ~/.cache/hetero_phase/halted/                                # <ITEM>-<ts> = work --cascade preserved
```

`halted/<ITEM>-<ts>` holds the preserved work of a halted round — that is the tree `--cascade`
saved. Read it before discarding it: B2b's hand-landing came from exactly such a directory.

**Green under its own postchecks + FAIL = the checker is wrong, not the work.** Do not "fix"
working code to satisfy a broken check.

### 1i. Prove the harness itself still works

```bash
python3 -m py_compile hetero_*.py && echo 'compile OK'
hetero/lib/hetero_healthcheck.py            # ALL GREEN, exit 0; lints every hetero_*.py
hetero/lib/hetero_selftest.py               # ALL CONTROLS PASS (~4 min)
```

---

## 2. The six modes

The maintainer brief's **Step 0** menu. **One per session** — two things in one pass is an
untestable merge, and a failure names two suspects.

| Mode | When | The one command | Done when |
|---|---|---|---|
| **A. Launch** | the queue is planned and the gate is green | §1b | `--status` shows items advancing; the tree commits per item |
| **B. Triage** | an item scored FAIL / NEEDS-REVIEW / hung | §1h | you can name the cause, and the fix has a control |
| **C. Harness fix** | a tool is wrong (checker, gate, watchdog, arithmetic) | §1i + edit | `py_compile` → healthcheck ALL GREEN → selftest ALL CONTROLS PASS |
| **D. Manifest surgery** | a `POSTCHECK` is vacuous, over-broad, or greps a case the literal can't match | baseline test below | the check is red at baseline, green only after the work |
| **E. Answer a decision** | an `OPEN_DECISIONS` item blocks a round | edit the manifest | the answer is in the manifest **with a postcheck that goes red if ignored** |
| **F. Other** | anything else | §1a first | the smallest change that fixes the cause, plus a control |

**Mode B — the three diagnoses, in order.**

1. **The checker is wrong, not the work.** All postchecks green + FAIL. This is B1a/B1b's exact
   mode, and B2a's (`--status` still shows `B2a FAIL gate=True postchecks 6/6`). Fix the checker.
2. **The work is wrong.** Postchecks red. That's a real FAIL; the round is retried.
3. **The arithmetic killed it.** `rounds_fundable(wall, leg) = (wall − 900 − leg) // leg`. At
   `--item-timeout 12600` → `--wall-seconds 11700`: a `TIMEOUT: 2400` item funds **3** rounds, a
   `TIMEOUT: 4200` item funds **1**, and the minimum wall for one round at `TIMEOUT: 5400` is
   **11,700 s**. A round can die on arithmetic with the model working fine — that is what killed
   B2b.

**Mode B — the hang signature.** Orchestrator at **0% CPU** sleeping in `poll_schedule_timeout`,
a `clite` leg alive for tens of minutes at 0% CPU, the session file frozen, `TASK.md` untouched.
`--stall-minutes` watches the **coder** transcript, and `run_stream` wraps the **whole round**
(planner leg first), so it is blind for the first 10–15 min of every item. Kill the group (§1e).

**Mode D — the baseline test, before you trust any check:**

```bash
# a POSTCHECK that passes BEFORE the feature exists is a lie (PHASE_B.md rule 0)
bash -c '<the postcheck, verbatim>'; echo "baseline exit=$?"   # expect 1 for a feature check
grep -n 'the-literal-the-check-greps' src/*.cpp                # case must be able to match
```

Real examples, both caught in this repo: B2c's `grep -q "study"` against an uppercase
`"STUDY - reveals…"` would have scored **FAIL on green work**; and a `DO_NOT_TOUCH` path that
exists **nowhere** is an unobservable guard — `hetero_metrics` reports it
(`do_not_touch_observable … vacuous: ['LEDGER.md','first_handoff.md']`).

**Mode E — the rule:** a headless coder asked an A9 question mid-round picks **option 1 by
default**. So the answer goes in the manifest as `ANSWERED by the operator (<date>)`, and it
needs a postcheck that goes red if the round ignores it. Make that postcheck **non-vacuous**:
`test -f` **before** a `! grep`, so a missing file cannot pass by grep-error inversion. Words the
app shows a player are the operator's, never the model's — leave them as a `"<FILL ME>"` token,
which blocks the launch on purpose.

---

## 3. Flags, tool by tool

### `hetero_overnight.py` — the queue (what you launch)

| Flag | What it does | The bite |
|---|---|---|
| `--manifest PATH` | the manifest to drive, **repeatable**, run in the order given | each manifest gets its own `NIGHT_REPORT_<stem>.md`, so a Part B run can't overwrite A's |
| `--part-b` | shorthand for `--manifest .summaries/0.5/PHASE_B{1..6}.md` in slate order | — |
| `--from ITEM` | start at this item | **with several manifests it exits 1.** One manifest + `--from` |
| `--only ITEM` | run exactly this item, repeatable | a filter matching nothing dispatches nothing — check the dry-run |
| `--item-timeout N` | wall clock per item, **default 12600** | must fund 1 planner leg + 1 coder leg + a **900 s** gate reserve out of the manifest's `TIMEOUT`, or the driver **refuses the item**. 12600 funds a `TIMEOUT: 5400` item (5400+5400+900 = 11700) with 900 s of kill margin. The old 10800 default could not fund a 5400 s item at all — that arithmetic killed B2b |
| `--total-budget N` | stop **dispatching** past N seconds, **default 7 h** | it is a **dispatch gate, not a clock**: checked before each item, never interrupts one. A 12 h budget can run ~13.5 h. Size it to clear the last item |
| `--max-rounds N` | verify/fix round **ceiling** passed to the driver, default 3 | the driver self-limits below it when the wall clock can't pay |
| `--stall-minutes N` | kill a leg whose **coder** transcript stops advancing (0 disables) | blind for the first 10–15 min of every item (planner leg runs first) |
| `--cascade` | a halt doesn't stop the queue: preserve the work, clean the tree, continue | without it, one halt ends the night |
| `--retry-passes N` | with `--cascade`, re-dispatch halted items N times with **fresh** planner+coder context | pass 2 fixes a poisoned context, not a hard defect |
| `--xvfb` | pass `--xvfb` to the driver (display `:97`) | the visual-check harness needs it |
| `--wait-for-current N` | seconds to wait for a round already in flight, default 4 h | — |
| `--allow-suspend` | run **without** a sleep inhibitor | not recommended: this box suspends on idle AC, mid-round |
| `--yes` | confirm an unattended run | required, by design |
| `--status` | print where a running queue got to, **no dispatch** | safe to run any time |
| `--dry-run` | print the plan and the exact commands, run nothing | **run this before every launch** |

### `hetero_phase.py` — the driver (one manifest, a sequence of rounds)

| Flag | What it does | The bite |
|---|---|---|
| `--manifest PATH` | the manifest: one ` ```step0 ` block per item | a block with no `ITEM:` is skipped **loudly** — read the output |
| `--only A,B` / `--from ITEM` / `--max-items N` | select items | `--dry-run` first, always |
| `--dry-run` | print the plan + exact commands, run nothing | — |
| `--no-commit` | **runs ONE item and stops**, leaving the work for a human | this is the human-in-the-loop mode |
| `--continue-on-fail` | record a FAIL and move on | **refuses when the tree is left dirty** — a dirty tree self-cancels everything behind it |
| `--no-verify` | skip the gate (default is `--verify`) | a round with no gate is an unmeasured round |
| `--no-strict` | an acceptance failure doesn't change the exit code (default `--strict`) | for experiments only |
| `--skip-plan` | dispatch the `TASK.md` already on disk, for every selected item | you edited the work order by hand; every selected item gets it |
| `--force` | pass `--force` to the orchestrator | dispatch even if `TASK.md` looks unusable |
| `--check-cmd STR` | the gate for any item with no `CHECK_CMD` of its own | default: `cmake --build build -j<N> && ctest --test-dir build -j<N> --output-on-failure`, N sized from cores **and** free RAM (`hetero_lib.build_jobs/test_jobs`; pin with `HETERO_BUILD_JOBS` / `HETERO_TEST_JOBS`) |
| `--timeout N` | **per-agent leg** timeout, seconds | the manifest's `TIMEOUT` is the same idea; `--item-timeout` must fund **two** legs + 900 s |
| `--wall-seconds N` | the driver's **own** wall-clock budget (0 = unbounded) | it sizes `--max-rounds` to the legs it can pay for and **refuses to start** an item it cannot fund — so a leg is never SIGKILLed mid-write |
| `--max-rounds N` | max verify/fix rounds per item | see `rounds_fundable` above: a **small** `TIMEOUT` buys **more** rounds |
| `--stall-minutes N` | kill a stalled leg (0 disables) | coder-transcript only (see above) |
| `--thinking {none,low,medium,high,xhigh}` | planner reasoning effort | — |
| `--xvfb [DISPLAY]` | start Xvfb if not up; bare `--xvfb` = `:97` | — |
| `--repo DIR` | working directory | default cwd — run from the repo root |

### `hetero_orch.py` — ONE round (planner → coder → gate)

`hetero/lib/hetero_orch.py "<the goal>" [flags]` — the positional `task` is required and goes to the
planner.

| Flag | What it does | The bite |
|---|---|---|
| `--handoff-dir DIR` | the handoff directory, **relative to the repo root** (default `.summaries/0.5`, also `HETERO_HANDOFF_DIR`) | **an absolute path here breaks the comparison rather than fixing it** — every path `hetero_metrics` compares (porcelain, allow-list, read audit) is repo-relative |
| `--brief FILE` | the standing brief in the handoff dir | `handoff_prompt.md` = defect/game; `ideas_handoff_prompt.md` = feature; **`hetero_maintainer_prompt.md` = harness** |
| `--vision SCRIPT` | run this screen-check first, feed its screenshots to the planner | the coder **cannot see images** — vision analysis happens only here |
| `--verify` | run the gate and loop-fix failures | the default for a phase driver; a bare round without it is unmeasured |
| `--strict` | an acceptance failure changes the exit code | pair it with `--verify` |
| `--check-cmd STR` | the gate command | must match the build dir you actually test (`--build-dir`) |
| `--build-dir DIR` | which build dir the gate runs in | a gate in `buildA` measured against `buildB` reports a stale count |
| `--thinking` / `--thinking-coder {…}` | reasoning effort: planner default **high**, coder default **low** | an **uncapped** coder budget let a coder leg think itself out of the window and report `finish=completed` while answering nothing |
| `--workers N` | concurrent coders | **keep 1**: one server on a GPU already ~95% full. `>1` needs `## Chunk N` headings in `TASK.md` |
| `--skip-plan` | dispatch the `TASK.md` on disk | edit the work order by hand, then resume |
| `--force` | dispatch even if `TASK.md` looks unusable | — |
| `--provider` / `--model` / `--provider-coder` / `--model-coder` | per-role provider key + model id | provider must be a **registered id**, i.e. `openai-native` |
| `--planner-config` / `--coder-config` | the role's settings dir | `~/.cline-planner`, `~/.cline-worker` |
| `--timeout N` | per-agent leg timeout | — |
| `--deadline-epoch E` | absolute epoch deadline for the round | — |
| `--max-rounds N` | verify/fix rounds | — |
| `--no-metrics` | skip measurement | debugging only — an unmeasured round proves nothing |
| `--repo DIR` | working directory | — |

### The small tools

| Tool | Flags | Notes |
|---|---|---|
| `hetero_replay.py` | `--manifest` (repeatable) · `--part-b` · `--item A,B` · `--verify-rows` · `--expect {landed,unlanded}` · `--repo` | no `--expect` = a report that **certifies nothing**. An empty selection **exits 1**. Zero postchecks fails `--expect landed` |
| `hetero_trace.py` | positional `{coder,planner,worker}` · `-n/--num` (20) · `--tools` · `--last N` | what an agent **actually** did, from Cline's own session log — not from its report |
| `hetero_coder_ctx.py` | `--max-context` · `--kv {fp16,int8,q4_0,k8v4}` · `--kv-resident` · `--reasoning-budget` · `--fit-max-tokens` · `--close-retry` · `--config` · `--dry-run` · `--restore` | `--max-context` **defaults to keeping the config's value on purpose**: the live server is at 131072, so a hard-coded 65536 default would silently LOWER a server raised on purpose. `q4_0` KV is half of `int8`'s memory |
| `hetero_ideas_split.py` | `--source` · `--out` · `--repo` · `--dry-run` · `--force` · `--check` | `--check` re-derives and compares, writes nothing |

### ⚠ Four tools take NO arguments — `--help` runs them

`hetero_healthcheck.py` · `hetero_selftest.py` · `hetero_setup.py` · `hetero_metrics.py` have no
argparse at all. **`--help` is silently ignored and the tool executes.** Verified on this box:
`hetero_setup.py --help` **rewrote both role configs**, and `hetero_selftest.py --help` started a
~4-minute run. Run them bare, with no flags.

---

## 4. The manifest language

A manifest is markdown: one ` ```step0 ` fenced block per item. Keys are `UPPERCASE:` at line
start; list keys take `- bullet` lines. **Scalars** (16): `ORDER ITEM TITLE HANDOFF_DIR BRIEF GOAL
CHECK_CMD VISION COMMIT FIRST_RED_TEST OPEN_DECISIONS DONE_WHEN READ_BUDGET DRIVER STATUS TIMEOUT`.
**Lists** (4): `SCOPE DO_NOT_TOUCH MILESTONES POSTCHECK`.

| Key | What it is | The bite |
|---|---|---|
| `ITEM` / `ORDER` | the id, and its position in the dispatch order | a block with **no `ITEM`** is skipped — loudly. Read the dry-run |
| `GOAL` / `TITLE` | what the round builds | one item, one goal |
| `SCOPE` / `DO_NOT_TOUCH` | the files a round may edit, and the ones it may not | a `DO_NOT_TOUCH` path that **exists nowhere** is an unobservable guard; `hetero_metrics` says so (`do_not_touch_observable`, soft FAIL). Needing a do-not-touch file is a **decision**, not an edit |
| `FIRST_RED_TEST` | the test that must go **red first** | a test written after the code proves nothing |
| `MILESTONES` | the round's checkpoints | — |
| `OPEN_DECISIONS` | the A9 questions, and any operator token | a headless coder picks **option 1 by default** mid-round; `"<FILL ME>"` blocks the launch on purpose |
| `POSTCHECK` | the item's own done-when, as shell commands | **must be red at baseline** (rule 0). Check case against the literal. `test -f` before `! grep` |
| `DONE_WHEN` | prose for the coder | ends *"record the proof in RESULT.md — run no harness command"* |
| `TIMEOUT` | the **per-agent leg** budget | feeds `rounds_fundable`: a **small** `TIMEOUT` buys **more** rounds |
| `DRIVER: verify` | run the postchecks, score DONE/FAIL, **zero agent legs** | costs seconds, not ~4,000 s. **Every consumer must call `driver_of()`** — it strips the manifest's trailing `# comment`; a bare `== "verify"` reads the comment as the value and silently runs a full round |
| `STATUS` | a legacy done marker | **scored BEFORE `DRIVER`.** A verify row must carry `DRIVER: verify` and must **NOT** carry `STATUS: landed` — `STATUS` short-circuits to an unmeasured DONE and prints postchecks it never runs |
| `READ_BUDGET` | the coder's read allowance (~25,000 tokens) | the coder's window is ~126,241 usable; `CONTEXT.md` (~75.5k tok) **exceeds it** and dies HTTP 400 |
| `CHECK_CMD` | this item's gate | overrides the driver default; must match `--build-dir` |
| `VISION` | the screen-check script for the planner | the coder cannot see images |
| `BRIEF` | which standing brief this item uses | game / feature / harness — pick the right one |
| `COMMIT` | the commit message the driver uses | — |

---

## 5. The gates — all of them fail closed

| Gate | Command | Blocks |
|---|---|---|
| Preflight | `hetero/lib/hetero_healthcheck.py` (exit 0 = ALL GREEN) | clite missing, a server down, config/ctx headroom, `.clineignore` blinding the handoff, **an unfilled operator token in any manifest**, lint of every `hetero_*.py` |
| Per-item preflight | the same, run by `hetero_phase.py` for **every item** | a round starting broken |
| Controls | `hetero/lib/hetero_selftest.py` → ALL CONTROLS PASS | any check that can no longer go red |
| Landed-ness | `python3 hetero/lib/hetero_replay.py --part-b --verify-rows --expect landed` | a "landed" item whose own checks are red/missing |
| Honesty control | `python3 hetero/lib/hetero_replay.py --part-b --item B4b --expect unlanded` | an unbuilt item whose checks are green (rule 0) |
| Funding slack | `python3 hetero/lib/hetero_overnight.py --manifest <m> --dry-run` → no `WILL RUN WITH NO GATE SLACK` | a round funded with 0 s for its gate (killed mid-build → NO-MEASUREMENT) |
| Read shape | `whole_file_reads` in the acceptance row | a round that reads its declared scope **whole** (B6b: 98 % of its read) |
| Queue | refuses to run without `systemd-inhibit` | a laptop that sleeps mid-slate |

A gate that blocks a launch is the gate **working**. Fix the state, never the gate.

**While a queue runs, the operator watches and the maintainer does not.** `tail -f /tmp/overnight.out`,
`python3 hetero/lib/hetero_overnight.py --status`, `ls -la --time-style=+%H:%M:%S ~/.cache/hetero_phase/<ts>/`.
Do **not** run `hetero_selftest.py` / `ctest` / `hetero_replay.py` / `hetero_trace.py` beside a live
round: they contend with the two local model servers for CPU/RAM, which evicts a 240k-token prefill
and makes the round pay for the watching. A maintainer launches only for a diagnostic under 5 min;
a full slate is the operator's to start. Run the gates after the queue exits.



## 6. Numbers worth knowing (snapshot 2026-11-20 — re-measure)

- Suite **608** (floor 508) · queue plans **12 verify + 1 round** (only `B4b` is UNBUILT, 3.0 h) ·
  profile md5 `7ec36382bd7cffb89aae439b7d7a0f39`, **2,019,702 bytes** (moved from
  `ac722a6a…`/1,460,686 by a **manual IDE playtest** at 2026-11-21 05:31 local — trap 12)
- Planner ctx **262,144** (257,313 headroom, text+image) · Coder ctx **131,072** (**126,241**
  usable, text-only) · coder read budget **~25,000** tokens
- `GATE_RESERVE_SECONDS = 900` (env `HETERO_GATE_RESERVE`) · `--item-timeout` default **12600**
  → `--wall-seconds 11700` → funds **1** round at `TIMEOUT 4200`, **3** at `TIMEOUT 2400`
- **Zero gate slack is a real failure mode.** `TIMEOUT 5400` (B4b) costs `5400+5400+900 = 11700` =
  the whole default wall → **slack 0 s** → the gate runs into the queue's kill and the round scores
  NO-MEASUREMENT. Launch B4b at `--item-timeout 16200 --total-budget 16200` (**3,600 s slack**);
  `funding_warnings` prints `WILL RUN WITH NO GATE SLACK … Raise --item-timeout to at least 13500s`
  at the default. Read the dry-run before every launch.
- **Reads are measured by shape, not only by total:** `audit_reads` reports `whole_file_reads`
  (files admitted with no range) and the acceptance layer scores `whole_file_reads` — soft past the
  25k target, **HARD past 0.6 × the window = 75,744 tok**. Whole reads *inside* declared scope are
  allowed. B6b's record: 29 whole reads = 238,334 tok (98 % of its read); 16 of them outside scope
  = 86,706 tok (36 %) → HARD FAIL. `CODER_RULES` rule 11 bans copying a doc to `/tmp` (a copy is a
  **second read** of the same bytes and the audit bills it). New on-screen checks start from
  `tools/visual_check/_TEMPLATE.py` (**1,589 tok**) + at most one peer, not four peers (23,340 tok).
- Selftest **190 controls** · healthcheck lints **12 modules**
- Doc sizes: `NEXT_STEPS.md` ~17.7k tok · `IDEAS.md` ~35.7k · `CONTEXT.md` ~75.5k ·
  `context_concise.md` ~12.9k

## 7. Where the detail lives

| Need | Go to |
|---|---|
| The discipline: laws, 24 traps, the measure-first ritual, the six modes | `.summaries/0.5/hetero_maintainer_prompt.md` |
| The queue plan, funding math, launch/resume, open decisions | `.summaries/0.5/PART_B_PLAN.md` |
| Which decisions need a human, and the commands that show the evidence | `.summaries/0.5/PART_B_DECISIONS.md` |
| What has happened (append-only) | `.summaries/0.5/PHASE_LEDGER.md` |
| Design rationale, the coder contract, the file map | `hetero_README.md` |
| Worked command examples | `hetero_EXAMPLES.md` |
| The game/feature round contract (planner+coder) | `.summaries/0.5/handoff_prompt.md`, `ideas_handoff_prompt.md` |

---

*Paste §0 every session. Run §1a before touching anything. One mode per session. Never trust a
claim — replay it.*
