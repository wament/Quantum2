# PART B — the re-planned queue (planning round of 2026-11-20)

**What this file is.** The single plan for running **all of Part B from B1** as one queue. It
replaces the launch arithmetic in `PART_B_RUNBOOK.md` (that runbook's launch is what died this
morning) and it is the definition the operator runs from. It does not restate the item bodies —
the ```` ```step0 ```` blocks in `PHASE_B1..B6.md` are still the scope of each round. This file
decides **what runs, in what order, at what cost, and what must be fixed in the harness first.**

**Decided posture (operator, 2026-11-20):** kill the in-flight queue, re-plan all 13 items from
B1, and **re-verify the 4 landed items as measured queue items — do not redo them.**

---

## 1. Baseline — measured 2026-11-20, not inherited

| Fact | Value | Command |
|---|---|---|
| Queue state at planning time | **killed** (was 60 min into B2c, hung) | see §2 |
| Branch / HEAD | `3.1` @ `8b47fbd` | `git rev-parse --abbrev-ref HEAD` |
| Tree | clean except `.summaries/0.5/LEDGER.md` (harness bookkeeping) | `git status --porcelain` |
| Build | exit **0**, 0 errors | `cmake --build build -j8` |
| Suite | **614 / 614** (floor 508) | `ctest --test-dir build -N \| tail -1` |
| Profile md5 | `7ec36382bd7cffb89aae439b7d7a0f39`, **2,019,702 bytes** — moved from `ac722a6a…`/1,460,686 by a **manual IDE playtest** at 2026-11-21 05:31 local (trap 12: a manual run legitimately writes it; size discriminates, +559,016 B is a human session, not a harness leak) | `md5sum ~/.local/share/blackjack/saves/player_profile.json` |
| `hetero_healthcheck.py` | **ALL GREEN** — planner `swift-1.5-iq3_s` @ `:8080` 262,144 ctx + vision; coder `qwen3.8-flash-next-coder-iq1_m` @ `:8989` **131,072 ctx / 126,241 usable**; `clite 0.0.13` | `./hetero_healthcheck.py` |
| `hetero_selftest.py` | **ALL CONTROLS PASS** | `./hetero_selftest.py` |

## 2. Why the running queue was killed (measured, not inferred)

Launched `13:37:28Z`: run 1 `PHASE_B2.md --from B2c` (budget 12,600 s), run 2 `PHASE_B3..B6`
(budget 23,400 s) — a 10 h budget. At the kill it was **60 min into B2c** with:

- `hetero_orch` (562329) at **0 % CPU**, sleeping in `poll_schedule_timeout`;
- its `clite` planner leg (562331) alive **62 min at 0 % CPU**, parked on the planner server;
- the planner session dir frozen at `07:37` — **the round had written nothing**;
- `TASK.md` untouched since `04:11` (the `task_md_intact` HARD check was never at risk).

So the round was a **planner-side** livelock. The `--stall-minutes 12` watchdog watches the
**coder** transcript only, so it could not see it; the only thing that would have fired was
`--timeout 4200`, 7 minutes past the kill. Killing was safe: tree clean, nothing written.

## 3. The 4 landed items — re-verified by replaying their OWN postchecks

Not the ledger's claim: each item's own `POSTCHECK` block, run against the tree as it stands
(`/tmp/replay_postchecks.py`, driving `hetero_phase.parse_manifest` + `run_postchecks`).

| Item | Postchecks | Verdict |
|---|---|---|
| **B1a** ActionEV pure module | **4/4 green** | landed, verified |
| **B1b** Leak Report surface | **5/5 green** | landed, verified |
| **B2a** DecisionFork pure module | **6/6 green** | landed, verified |
| **B2b** `AppMode::ReplayFork` | **4/4 green** | landed, verified |
| **B2c** *(control — must be RED)* | **3/6 green** | **not built**, and the 3 feature-asserting checks are red |

The B2c control is the important row: `check_fork.py` absent, no study label in the drawing
code, `IDEAS.md` does not mark #1 Built. A feature-asserting postcheck that is green before the
feature exists is a manifest defect (`PHASE_B.md` rule 0) — B2c's are honest, so B2c is real work.

**Consequence:** B1a, B1b, B2a, B2b need **verification, not implementation.** They are committed
(`8763a33`, `c0c57cd`, `ae176b0`, `6283bd9`) and green today.


---

## 4. Harness work that must land BEFORE the launch

I maintain `hetero_*.py`. Four defects are open; three of them are why every Part B night so far
has died. Each gets a `hetero_selftest.py` control, per this project's rule that a fix without a
control is a fix that regresses.

### H1 — the planner is told the coder has HALF the room it has (cheap, high value)

`hetero_orch.py:220-221` and `:241` hard-code the coder's size into the **planner's** prompt:

> *"a text-only model with a **65,536-token window** … It has **~60.7k usable tokens**"*
> *"Budget it under 12,000 tokens (~48k chars) of ranged reading: the coder has **~60.7k**"*

The live server serves **131,072 / 126,241 usable** (healthcheck, today). `CODER_RULES`
(`hetero_orch.py:253`) was fixed to take `{coder_window}` / `{coder_room}` from
`HETERO_CODER_ROOM` at `:395-398`; **the planner template was never converted.** The selftest
control "CODER_RULES quotes the live window" only covers `CODER_RULES`.

This is not cosmetic: the planner's whole job is `SELECTION`, and it is being told to budget the
coder's reading at **half** the room. Fix the template to the live numbers, re-derive the
`## Read first` budget guidance from them, and extend the control to scan the planner template.

### H2 — `DRIVER: verify`: a queue item that measures, at zero agent cost

The manifests already have the two keys this plan needs, and **neither one measures anything**:

- `STATUS: landed` (`hetero_phase.py:943-959`) → verdict **DONE**, postchecks **printed, not run**.
  Its own reason string says: *"re-verify by running its postchecks, **which the driver did not
  run**."* A queue that reports B1a DONE on an unmeasured item is exactly the "a manifest that
  cannot lie about its rounds" class (`1298c88`).
- `DRIVER: manual` (`:966-987`) → verdict **MANUAL**, postchecks printed, not run.

Add **`DRIVER: verify`**: run `run_postchecks(item, repo)`, score **DONE** only if every check is
green, **FAIL** naming the red ones if not, `secs` measured, no planner leg, no coder leg, no
commit. That turns "re-verify the 4 landed items" into a **measured** queue row. Control: a verify
item over a green check scores DONE; over a red check it scores FAIL and names it.

### H3 — the watchdog is blind to a hung PLANNER leg (this morning's death)

`run_stream`'s watchdog kills a leg whose **coder** transcript stops advancing. A planner leg
hung for 62 min at 0 % CPU was invisible to it. Extend the same rule to the planner transcript,
with the fix from `8b47fbd` preserved: the stall clock starts only once **that leg's own**
transcript has moved after leg start, so a leg that has not begun cannot read as stalled (that
false positive converted every item in a queue into a guaranteed FAIL on 2026-11-20). Controls:
a hung planner leg dies; a planner leg that has not started survives; a healthy leg survives.

### H4 — the coder deriving a table in `/tmp` scratch (B1a's dead-end; B4b has the same shape)

B1a's coder built the EV table in throwaway scripts under `/tmp` instead of in-repo, so the
artifact the round was for never landed. `B4b` (`Simulator`, N seeded headless games) invites the
same move. Add a `CODER_RULES` clause: a derived table lands in the repo as a committed fixture,
and give B4b a postcheck that fails on scratch artifacts.

**Not proposed:** any change to `shuffleShoe`, any new RNG engine, any change to the gate, any
change to the acceptance layer's scope logic. Those are settled.


---

## 5. The re-planned queue — all 13 items from B1

Order is dependency-correct, not alphabetical. `--part-b` already yields this sequence.

| # | Item | Mode | TIMEOUT | Rounds funded | Why here |
|---|---|---|---|---|---|
| 1 | **B1a** ActionEV module | **`DRIVER: verify`** | — | 0 legs | gate on everything downstream |
| 2 | **B1b** Leak Report surface | **`DRIVER: verify`** | — | 0 legs | " |
| 3 | **B2a** DecisionFork module | **`DRIVER: verify`** | — | 0 legs | B2c/B2b sit on it |
| 4 | **B2b** `AppMode::ReplayFork` | **`DRIVER: verify`** | — | 0 legs | B2c sits on it |
| 5 | **B2c** strip, markers, study label | round | 4200 | 1 | unblocked by B2b; `RESULT.md` already carries the handoff notes for it |
| 6 | **B3** determinism harness | round | 2400 | **3** | `PHASE_B3.md`: *"Run it before B2 and B4"* — B2 is done, **B4b needs the pinned-shoe seam** |
| 7 | **B4a** `BetPolicy` extraction | round | 4200 | 1 | `NEXT_STEPS`: *"First commit is the extraction, not the simulation"* |
| 8 | **B4b** `Simulator` module | round | 5400 | 1 | needs B3; carries the H4 scratch-table risk |
| 9 | **B4c** Lab surface | round | 4200 | 1 | draws from `SimResult` |
| 10 | **B5a** rename + chooser | round | 4200 | 1 | one string + a state machine |
| 11 | **B5b** `HUDState` mask + `DrillScorer` | round | 4200 | 1 | B1b's "Drill these" seam feeds it |
| 12 | **B6a** `Challenge` + manager | round | 4200 | 1 | second evaluator beside the first |
| 13 | **B6b** screen, feeder wiring, toast | round | 4200 | 1 | closes `IDEAS.md` #7 |

**The precedence trap.** `hetero_phase.py:943` tests `STATUS` **before** `DRIVER:966`. So a verify
row must carry **`DRIVER: verify` and must NOT carry `STATUS: landed`** — `STATUS` short-circuits
to an unmeasured DONE. This is the whole reason the re-plan is safe to run from B1.

**What this buys:** the runbook rule *"a manifest fully done → do NOT re-pass it (it would re-run
them)"* is **retired** for these four. With `DRIVER: verify` they cost seconds, so the whole slate
can be passed in one launch and re-passed on resume.

## 6. Budget math — from measured round costs, not from the runbook's estimate

Measured real rounds (`PHASE_LEDGER.md`): B1a **4033 s**, B1a **3576 s**, B1b **3806 s**, B2a
**4346 s** → mean **≈ 3,940 s** per build item. (B2b 713 s and B2c 745 s are livelock/stall
deaths, not round costs; excluded.)

Funding arithmetic at `--item-timeout 12600` → driver `--wall-seconds 11700`. Verified against
the real function, not derived by hand: `hetero_lib.rounds_fundable(remaining, leg_timeout)` =
`(remaining − 900 − leg_timeout) // leg_timeout`, and `hetero_phase` caps it at `--max-rounds 3`.

```
python3 -c "import hetero_lib as H; print(H.rounds_fundable(11700, 2400))"   # -> 3
```

| TIMEOUT | legs it can pay for | wall needed | **Funded rounds** |
|---|---|---|---|
| 4200 | 1 planner + 1 coder | 9,300 | **1** |
| 5400 | 1 planner + 1 coder | 11,700 | **1** (exactly, zero margin) |
| 2400 (**B3**) | 1 planner + **3** coder | 2400×4+900 = **10,500** | **3** |

**B3 is the budget outlier.** Its small `TIMEOUT` buys it **three** verify rounds, so its worst
case is **10,500 s ≈ 2.9 h** — more than double any other item. If you want the slate to fit a
fixed night, raise B3's `TIMEOUT` to 4200 (funds 1 round, worst case 9,300 s) rather than
accepting the 3-round exposure.

**Total for the slate.** Expected: 8 items at the measured mean (3,940 s) = 31,520 s, plus B3 at
one round ≈ 4,800 s → **≈ 36,300 s ≈ 10.1 h**, plus the 4 verify rows at ~15 s each ≈ 1 min.
Worst case, every leg running its full `TIMEOUT`: 7×9,300 + 2×11,700 + 10,500 = **99,000 s ≈
27.5 h** — which is why `--total-budget` is the real control, not the sum of the items.

**The honest read on "~10 hours":** the expected cost of one clean pass (**36,300 s**) is already
*above* 36,000 s. A strict 10 h budget does not finish the slate — it stops mid-B6b with no room
for a single retry. One `--retry-passes 1` re-dispatch adds ~3,940 s.

| Option | Budget | Retries | Buys |
|---|---|---|---|
| **A — one clean pass (recommended)** | **43,200 s (12 h)** | 1 | all 9, plus ~1.7 halts of headroom (6,900 s) |
| B — strict 10 h | 36,000 s | 0 | ~8 items, then **the night overruns by up to 3.5 h** (see below) |
| C — strict 10 h, cascade on | 36,000 s | 1 | ~7 items; the budget is spent on retries, not progress |

**How the budget actually behaves** (`hetero_overnight.py:635`, checked at the top of the loop):
the queue tests the budget **before dispatching each item** and breaks, recording the rest
`NOT RUN`. It never interrupts a running item. So a 10 h budget does not stop at 10 h — the last
item it dispatched runs to its own `--item-timeout`, and the night can run to **~13.5 h**. The
tree is fine (the item finishes, commits, or preserves-and-cleans); the *night* is what overruns.
Size the budget to clear the last item, and remember the budget is a **dispatch gate, not a clock**.


## 7. Launch

**Measured state of the plan (2026-11-23 06:50Z, re-measure before launching).** **The Part B slate
is CLOSED: all 13 items are landed, B4b last.** `--part-b --dry-run` now plans **13 verify rows and
0 rounds**; landed work a naive relaunch would redo: **0.0 h**. B4b (`Simulator`) replayed **6/6
ALL GREEN** under its own postchecks, and the full suite is **619 tests, 618 in the gate, 100%
passed in 151 s**.

**Trap 31 is RESOLVED, not latent.** B4a's postcheck asserted `! test -f include/Simulator.hpp` —
a point-in-time claim about commit `b524124` written as a live-tree assertion, which made B4a read
**3/4 MIXED → NOT LANDED** and `hetero_launch.sh` **exit 1 at gate 2/4** the moment B4b's files
existed. It now asserts at the commit it names (`git cat-file -e b524124:...`): non-vacuous, stable
forever, and B4a measures **4/4 ALL GREEN with B4b's files in the tree**.

**The Lab now has an engine behind it, which unblocks 0.6's C2a.** B4c's surface was landed and
honest about being a placeholder — `simlab::demoSummary()` fills the aggregate and **the results
header says DEMO on screen** (`src/SimLabSurface.cpp:5-11`, `src/Game.cpp:599-604`), with
`simlab::fromResult` left declaration-only as the one seam for B4b. B4b has now shipped that
engine, so **C2a is no longer blocked** — and `PHASE_C2a.md:30-31` keeps
`include/Simulator.hpp` / `src/Simulator.cpp` in `DO_NOT_TOUCH`, which is now the right
relationship: C2a makes the DEMO screen legible against a real module it must not edit.

**The rule-0 honesty control has nothing left to control with.** The slate has no UNBUILT item, so
`--item B4b --expect unlanded` is no longer a control — it would pass for the wrong reason.
`hetero_launch.sh` gate 3/4 derives the item from the audit and says **"NO unbuilt item in the
slate"** out loud rather than passing silently; a 0.6 slate will supply a fresh UNBUILT item, and
that is where the control lives from now on.

**Gate cost is now measured, and it is CPU-dependent.** The suite's own wall is **151 s**, dominated
by B4b's 100,000-hand convergence case (151 s solo). Measured the same case at **15 % of one core**
while the two resident `strata --serve` engines were at **311 % and 46 % CPU** (load 7.16) — the
same gate then needs ~1,000 s, which is **past the 900 s reserve in trap 26's arithmetic**. Trap 28
is symmetric: heavy gates beside the model servers cost the round re-prefills, and busy servers
beside a gate cost the gate its wall. Read the servers' CPU before trusting a gate-time number.

**The 1,000,000-hand run is out of the gate by operator call** (2026-11-23): ~27 min at the measured
612 hands/s is too much runtime to add to every test run. It is tagged `[Bench]`, and
`DEFAULT_CHECK_CMD` now excludes `[Bench]` **by tag** — an unfiltered `ctest -j8` ran it as the last
test of the suite at 5:50 and climbing, which is the runtime that was ruled out. Control `(ll)`
locks both halves.

**D7 is open and it is yours:** the measured player edge is **+1.36971 %** of action staked,
**5.4 sigma** above the documented `BASE_PLAYER_EDGE_PERCENT = -0.5` the Lab shows a player. See
`PART_B_DECISIONS.md` §2 D7 for the decomposition and what has been ruled out by measurement.

**B4b's funding is exactly zero-slack, and that is why it is the one item that can fail.** The
default `--item-timeout 12600` gives the driver an **11,700 s** wall; B4b's `TIMEOUT: 5400` makes
one round cost `5400 + 5400 + 900 = 11,700` — **slack 0 s**. The driver accepts the round, the two
legs can consume the whole clock, and the build+test gate (a full `-j8` build of the 614-test
suite, ~10 min) then runs past the wall into the queue's SIGKILL: the round appends nothing to
`METRICS.jsonl` and scores **NO-MEASUREMENT** for arithmetic, not for the model. `funding_warnings`
now says so at launch — `WILL RUN WITH NO GATE SLACK … Raise --item-timeout to at least 13,500s`.
Launch B4b with slack:

```bash
systemd-inhibit --what=idle:sleep --who=hetero-overnight --why="B4b simulator round" \
  python3 hetero_overnight.py --manifest .summaries/0.5/PHASE_B4.md --only B4b \
    --xvfb --item-timeout 16200 --total-budget 16200 --yes
```

That funds 1 round in a 15,300 s wall with **3,600 s of gate slack**, and the dry-run reports no
slack warning at it. `--only` with one manifest is legal; `--only` across several manifests is
rejected (exit 1) — trap 14. Do **not** lower B4b's `TIMEOUT` to buy slack: a 5,400 s leg is what
an L-sized module round needs, and shortening the leg to fix the clock trades a real leg for
arithmetic (trap 8).

Preflight (all four must be green; the queue's own preflight demands a clean tree):

```bash
cd ~/Documents/Quantum2
export PATH="$HOME/.local/bin:$PATH"        # clite is NOT on a non-login shell's PATH
set -a; source .hetero.env; set +a
./hetero_healthcheck.py                     # ALL GREEN
./hetero_selftest.py                        # ALL CONTROLS PASS
git status --porcelain                      # EMPTY
```

**The launch is unblocked (2026-11-20):** the operator filled both tokens in `PHASE_B2.md:172`
(`PART_B_DECISIONS.md` §6 records the wording and why the study label is a *render*, not a
reword — B2b already ships it and `Game.cpp` is on B2c's `DO_NOT_TOUCH` list). The placeholder
probe reports **0 hits** and the healthcheck is **ALL GREEN (exit 0)**.

**Starting a fresh window on this work:** paste **`.summaries/0.5/hetero_maintainer_prompt.md`**.
It is the standing harness brief — role, doc map with sizes, the measure-first ritual (including
`hetero_replay.py`, which proves a "landed" item by replaying its own postchecks), the triage
procedure, the traps, and the gates. It is written to be reused without rewriting; only Step 0
changes. `handoff_prompt.md` is the **game** brief for a feature round; do not mix them. For the
copy-paste launch scripts and the full flag reference, see **`hetero_quickstartprompt.md`**.

Then the whole slate, in one launch, from B1:

```bash
systemd-inhibit --what=idle:sleep --who=hetero-overnight --why="Part B full slate" \
  python3 hetero_overnight.py \
    --manifest .summaries/0.5/PHASE_B1.md \
    --manifest .summaries/0.5/PHASE_B2.md \
    --manifest .summaries/0.5/PHASE_B3.md \
    --manifest .summaries/0.5/PHASE_B4.md \
    --manifest .summaries/0.5/PHASE_B5.md \
    --manifest .summaries/0.5/PHASE_B6.md \
    --cascade --retry-passes 1 --xvfb \
    --item-timeout 12600 --total-budget 43200 --yes \
    > /tmp/overnight.out 2>&1 &
```

Passing all six manifests together is safe **only** because items 1-4 carry `DRIVER: verify`.
Without H2, this launch re-dispatches B1a/B1b/B2a/B2b and burns ~4.4 h redoing committed work.

Watch live:

```bash
tail -f /tmp/overnight.out
python3 hetero_overnight.py --status          # where the queue got to, no dispatch
python3 hetero_trace.py coder --tools         # the write count is the progress signal
```

Morning:

```bash
git status --porcelain                        # non-empty = a round left it dirty
git log --oneline -20                         # the NEEDS-REVIEW commits that landed
ctest --test-dir build -N | tail -1           # never lower than the round before it
cat .summaries/0.5/NIGHT_REPORT_*.md
grep -n 'POSTCHECK' ~/.cache/hetero_phase/*/B*.log | tail -40
```

Resume (runbook rule, now simplified): a manifest **fully done** → re-passing it costs only the
verify rows. **Mid-way** → pass it alone with `--from <first unfinished item>`. **Not started** →
pass together, no `--from`.

## 8. Open decisions — answer these before the launch, not during it

| # | Decision | My recommendation |
|---|---|---|
| **D1** | Budget: 12 h with retries, or strict 10 h? | **12 h / `--retry-passes 1`** (option A). One clean pass measures **36,300 s**, which is already past 36,000 s — a strict 10 h budget cannot finish the slate. |
| **D2** | Land H1-H4 first, or launch on the harness as it stands? | **Land H1+H2+H3 first.** H3 is this morning's death; H2 is what makes "from B1" safe; H1 is a 2× reading handicap on every round. H4 can ride. |
| **D3** | B2c's open decisions (strip layout in world units; the study label's exact wording) | Pre-answer in the manifest. The planner answering them mid-`TASK.md` is how B2b's cap got coin-flipped. |
| **D4** | B4b's `IDEAS.md` decision **#5** — Lab as a mode, or a dashboard panel? | Pre-answer **mode** (the project's rule: a thing with its own machine owns a mode). Rule 10 exists because a headless coder answering an A9 question picks option 1 by default. |
| **D5** | Do you want the **planner to author the queue** (your "queue the planner defines" reading)? | Not this launch. It needs a new `--plan-phase` mode **plus a manifest validator** — a planner-authored manifest that lies about its rounds is the failure class that has killed this project twice. Ship the re-planned static slate first; build `--plan-phase` against it as the reference. |

## 9. Definition of done for this plan

- [x] H1, H2, H3 landed, each with a `hetero_selftest.py` control; selftest **ALL CONTROLS PASS**
- [x] `PHASE_B1.md` B1a/B1b and `PHASE_B2.md` B2a/B2b carry `DRIVER: verify` and **no** `STATUS`
- [x] `python3 hetero_overnight.py --part-b --dry-run` prints **4 verify rows + 9 round rows**
- [x] A verify row scores **measured DONE** in a real driver run, and measured **FAIL** when a
      check is red (both proven below, §10)
- [ ] The launch runs; the morning report is read; the suite never goes below 533
- [ ] `IDEAS.md` marks #1, #2, #3, #7, #8 **Built** with the three-part note, as Part B closes

## 10. What landed in this planning round (2026-11-20)

| Commit | What |
|---|---|
| `fa29626` | the plan, the kill record, the re-verification of the 4 landed items |
| `ec6311e` | D1 corrected to the measured 36,300 s clean-pass cost |
| `be6c369` | **H1 + H2 + H3**, 10 new selftest controls, the 4 `DRIVER: verify` rows |

**H1, measured.** The planner prompt now renders as:

> *"a **131,072**-token window … It has **~126,241** usable tokens … Budget it under
> **25,000** tokens (~100k chars) of ranged reading"*

with `65,536` and `60.7k` absent from `PLANNER_RULES` (asserted by a control).

**H2, measured end to end.** `hetero_phase.py --manifest PHASE_B1.md --only B1a`:

```
[phase] DRIVER: verify -- measuring, not dispatching: 4 postchecks, no agent legs.
[phase] B1a VERIFY: 4/4 postchecks green in 0.0s -- the shipped work holds, no round dispatched
B1a    DONE     -            True   -         DRIVER: verify -- 4/4 postchecks green
```

and the inverse, a fixture verify item over a red check:

```
[postcheck] FAIL $ bash -c 'test -f tools/visual_check/check_fork.py && ...'
CTLV-RED FAIL     -            False  -         DRIVER: verify -- 1/2 postchecks RED: ...
```
exit **1**. So a verify row can go red, which is what makes it a measurement.

**H3, measured.** Control: *"watchdog kills a stalled PLANNER leg — rc=137, CTL-STALL: the
**planner** transcript (ctl_pl.messages.json) has not advanced"*. Two net controls keep the
745 s false positive dead: *"does NOT fire when neither role has started"* and *"ignores a
STALE planner transcript"*.

**The bug the dry-run caught.** The first `DRIVER: verify` cut compared the raw key, so
`DRIVER: verify  # landed …` read as a value with a comment, and the dry-run printed a **full
planner+coder command for a landed item** — i.e. it would have paid ~4,000 s to redo B1a.
Fixed by `driver_of()`, with a control that reproduces exactly that manifest shape.

**Not done (deferred, per D2):** H4 (the coder's `/tmp` scratch-table dead-end). It is the
one that matters most for **B4b**, so if you want it before the launch, say so and it is a
`CODER_RULES` clause plus a B4b postcheck.

**Open decisions D3–D5 are still unanswered** — D3 (B2c's strip layout + study-label wording)
and D4 (B4b's mode-vs-panel, `IDEAS.md` decision #5) bind the first two rounds that run.

