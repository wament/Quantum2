# NEXT_STEPS 0.8 -- INDEX ONLY. Do not restate the manifests; read the file named per item.

0.8 is a GAMEPLAY-BUG + FEEL sprint. The operator played the Daily Challenge and wrote what
broke (`.summaries/0.8/critiques.md`, 39 lines). Every item below is one line-cluster of that
file, with the operator's own line numbers in each manifest header. Three classes:

- **RULES / MONEY defects** (critiques :9, :11, :12, :14, :33, :35) -- provable with a headless
  `Game(true)`: a dealer hits a soft 20, a seat doubles a stake it does not have, a simulation
  books +122% on a 1,000-chip bankroll, an NPC hits a soft 18. These run FIRST: they are the
  ones that make the game lie.
- **LAYOUT / INPUT feel** (critiques :3-:8, :16, :20-:30) -- the felt's text stack, the side-bet
  block, the drill screens, the rules panel's arrow keys.
- **FEATURES the operator's decision answers asked for** (the shake + deny sound, the bust
  prompt + `numRestarts`, typed wagers, the Escape/pause/quit stack from critiques :37-:38, and
  the one-engine consolidation) -- night C, and each one names the answer that created it.


## WHAT EXISTS
| item | surface | manifest | order | night | status |
|---|---|---|---|---|---|
| E0a | dealer stands on EVERY soft total >= 17, not only soft 17 (the H17 rule over-hits) | `PHASE_E0a.md` | 1 | A | scheduled |
| E0b | NPC hits a soft 18: strategy says `D`, the double fails, the code falls through to `hit()` | `PHASE_E0b.md` | 2 | A | scheduled |
| E0c | a hand that reaches 21 by splitting stays hittable (no forced stand) | `PHASE_E0c.md` | 3 | A | scheduled |
| E1a | all-in: a wager over the bankroll is refused instead of clamped; a seat at 0 chips doubles and splits | `PHASE_E1a.md` | 4 | A | scheduled |
| E1b | Simulation Lab: a ruin RESETS to the start bankroll mid-run, and the curve plots NET under an axis labelled bankroll | `PHASE_E1b.md` | 5 | A | scheduled |
| E2a | seat stack: name + bankroll 20 px too high; the end-of-round summary lands BELOW the name | `PHASE_E2a.md` | 6 | A | scheduled |
| E2b | hand total sits ABOVE the name; the grey pill is too short at the bottom | `PHASE_E2b.md` | 7 | A | scheduled |
| E2c | Daily Challenge banner is pinned to the top pixels; operator wants it bottom-centre above the controls | `PHASE_E2c.md` | 8 | A | scheduled |
| E3a | side-bet paytable is stacked on the controls hint; the side-bet read-out is one run-on line | `PHASE_E3a.md` | 9 | A | scheduled |
| E3b | side-bet wager steps by 10, with no minimum and no 100 cap | `PHASE_E3b.md` | 10 | A | scheduled |
| E4a | count box: the literal `border: asking` row is on screen, the main-row `-` key is dead, the typed value is not echoed, controls sit above the box | `PHASE_E4a.md` | 11 | B | scheduled |
| E4b | prompt box clips its own text; the strategy buttons show with the prompt OFF; `C` does not put the count on screen | `PHASE_E4b.md` | 12 | B | scheduled |
| E4c | game speed does not pace the NPCs -- the table acts in one frame, so a count cannot be followed | `PHASE_E4c.md` | 13 | B | scheduled |
| E4d | Basic Strategy drill: neither a click on a response button nor its key submits an answer | `PHASE_E4d.md` | 14 | B | scheduled |
| E5a | custom rules panel: Up/Down are read per frame at uncapped fps, so the highlight runs to the end of the list | `PHASE_E5a.md` | 15 | B | scheduled |
| E5b | review/history screen: a click on a shoe row does nothing; a top-right text redraws every frame | `PHASE_E5b.md` | 16 | B | scheduled |
| E0d | a refused action is FELT: the hand shakes 0.5 s + a deny sound (your E0b-2 answer) | `PHASE_E0d.md` | 17 | C | scheduled |
| E1c | out of chips = "You Lose. Restart?" -> main menu + stack reset + `numRestarts` (your E1a-3 answer) | `PHASE_E1c.md` | 18 | C | scheduled |
| E1d | ONE simulation engine: the Lab runs `Simulator`, the stub ladder dies (your E1b-4 answer) | `PHASE_E1d.md` | 21 | C | scheduled |
| E3c | typed wager + main bet steps by 1 + 2x repeat (your E3b-1, E3b-2, E5a-2 answers) | `PHASE_E3c.md` | 19 | C | scheduled |
| E6a | Escape: pause in an activity, back a step on a submenu, "Quit Game?" on the menu (critiques :37-:38) | `PHASE_E6a.md` | 20 | C | scheduled |

The A/B/C split is a BUDGET split: night A = 10 items (ORDER 1-10), night B = 6 (ORDER 11-16),
night C = 5 (ORDER 17-21). The harness re-sorts each phase by ORDER
(`hetero_phase.py:500 items.sort(key=order)`). The launcher now slices by EXPLICIT NAME, not by a
`PHASE_E*.md` glob slice, because `E0d`, `E1c`, `E1d` and `E3c` sort alphabetically INSIDE night
A's range -- a glob slice would put night C's work in night A. Night C also runs LAST because four
of its items consume nights A/B work: E1d consumes E1b's plot/labels, E1c and E6a share one modal
band helper (first to land names it), E3c consumes E5a's named rates, E0d hooks E0b's refusal sites.


## SOURCE OF TRUTH
- Operator's words: `.summaries/0.8/critiques.md` (4,650 B, ~1,160 tok) -- read whole. Line
  refs are in every manifest header: :3 name/bankroll + summary, :4 daily banner, :5 hand total,
  :6 paytable, :7 side-bet step, :8 side-bet rows, :9 soft-21 split, :11 bet clamp + ALL IN,
  :12 all-in double/split, :14 dealer soft totals, :16 history click, :20 border text + minus,
  :21 typed echo, :22 controls below the box, :23 buttons vs prompt, :24 prompt box size,
  :25 C reveal, :26 pacing, :28 drill submit, :30 rules arrows, :33 lab graph, :35 soft 18 NPC.
- Format exemplar: `.summaries/0.7/PHASE_D0a.md`; the investigation shape is
  `.summaries/0.6/PHASE_C1b.md`. Manifest keys: `hetero/bin/hetero_README.md`
  (framework guide: `hetero/bin/README.md`).
- Brief for the coder legs: `handoff_prompt.md` (symlink -> `../0.5/handoff_prompt.md`, the same
  brief 0.6, 0.7 and refactor1 use). Gate 0 of the launcher HALTS if it does not resolve.
- OPEN, DO NOT OPEN: `.summaries/0.4/CONTEXT.md` exceeds the coder window (HTTP 400) -- every
  manifest lists it under DO_NOT_TOUCH. Also closed: `include/nlohmann/json.hpp` (~230k tok,
  larger than the whole window), root `RESULT.md` (496 KB, shared), every `METRICS.jsonl`,
  anything under `build/`.
- No 0.8 LEDGER.md by design: the harness writes it. Evidence lands in each item's
  `RESULT_E<x>.md`; the harness folds that into root RESULT.md after the leg and before the
  postchecks. Do NOT rewrite root RESULT.md -- it is one shared file (0.6: C4a's round
  destroyed C2a's and C3b's).
- `.summaries/0.8/PHASE_LEDGER.md` is the phase's append-only PROSE ledger (the healthcheck
  knows the name and skips it as a manifest -- `hetero_healthcheck.py:397`).
- `.summaries/0.8/DECISIONS_08.md` is the OPERATOR DECISION SHEET: every open call across the
  manifests, grouped, each with the citations it needs and a `YOUR CALL:` line. **It is FULLY
  ANSWERED (2026-12-07: 63/64 in GROUPS 1-5 + GROUP 6's 21/21)** -- every answer is copied into
  its manifest as `OPERATOR DECISION (2026-12-07[, ROUND 2])`. The one line open by design is
  **E5b-3**, which cannot be answered before the evidence exists (see the next bullet and
  `ANSWERS_08.md` section 6).
- `.summaries/0.8/ANSWERS_08.md` is the REASSESSMENT: the answers to the operator's two questions
  (the two simulator engines, measured; the "1 to 500 without 10+ seconds" arithmetic), the table of
  answers that changed a phase's shape, the three-night plan, and round 2.


## OPEN BEFORE ANY LEG RUNS
1. `build/` must be configured and SYNCED so the `-R "<tag>"` gates can run. A gate whose tag
   matches nothing is RED, not green. `hetero_phase.py`'s preflight re-syncs per item.
2. The suite floor is `-ge 867`, measured at `3441873` (2026-12-07, `ctest --test-dir build -N`
   -> `Total Tests: 867`). It is a FLOOR, not the feature gate: it COUNTS tests. The gate that
   RUNS the cases is each manifest's `ctest --test-dir build -R "<tag>"` check (trap 32). The
   floor is the harness's, never a number the coder writes.
3. `DECISIONS_08.md` is **FULLY ANSWERED** (63/64 + 21/21, 2026-12-07): each manifest carries its
   `OPERATOR DECISION` block, so a coder records the operator's call, it does not invent a rule.
   Night C's 21 calls closed with real scope in three of them: **Q7** makes E1c a two-exit item
   (the modal at the regular table; in the Daily a bust **ends the challenge immediately** through
   `Game::finishDailyShoe`, `src/Game.cpp:420`, landing on `AppMode::DailySummary`), **Q11** drops
   the side-bet typed field from E3c, **Q12** sets the coarse step to **Shift = ±100, no Ctrl**.
   The one line open by design is **E5b-3** (the top-right redraw): the leg ships the fixes the
   operator approved, prints the frame-by-frame evidence for the top-right draw site, and STOPS
   at keep / throttle / gate-behind-the-harness (Q21 confirms that plan).
4. The verdict lines the planner did NOT settle: `DEALER-SOFT-RULE:` (E0a),
   `NPC-SOFT-FALLTHROUGH:` (E0b), `STAND-AT-21:` (E0c), `ALL-IN-RULE:` (E1a), `CURVE-SOURCE:`
   (E1b), `SEAT-STACK:` (E2a), `PILL-GEOMETRY:` (E2b), `BANNER-BAND:` (E2c), `SIDEBET-PAYTABLE:`
   (E3a), `SIDEBET-STEP:` (E3b), `QUIZ-BOX-ROWS:` (E4a), `PROMPT-BOX:` (E4b), `PACE-CONTRACT:`
   (E4c), `TRAINER-SUBMIT:` (E4d), `RULES-NAV-STEP:` (E5a), `HISTORY-HITTEST:` (E5b),
   `FEEDBACK-DENY:` (E0d), `BUST-RESTART:` (E1c), `BET-ENTRY:` (E3c), `ESCAPE-STACK:` (E6a),
   `ENGINE-CONSOLIDATED:` (E1d).



## SIZE DISCIPLINE
- Manifest size, measured at this revision (2026-12-07): **21 files, 9,731-14,439 B, total
  244,478 B** (`wc -c .summaries/0.8/PHASE_E*.md`; the smallest is E0a, the largest is E5b, which
  carries TWO defects + a measurement table + its operator-decision block). The stated
  guideline is 13,000 B and E5b is 1,439 B over it: the overage is the `OPERATOR DECISION` block
  (answers + the E5b-3 blocker plan), and 0.7's own record shows a size cap that is prose, not a
  gate -- 0.7 shipped 3 files over its stated 9,000 B (D4a 9,612, D3a 9,569, D4b 9,493,
  `wc -c .summaries/0.7/PHASE_D*.md`) and `hetero_healthcheck.py`'s `_probe_doc_budget` budgets
  only the 0.5 records (`lib/hetero_healthcheck.py:441-445`); nothing measures a manifest's bytes.
  E5b stays ONE item on purpose: the operator's E5b-1/2/4/5 answers bind the row bands, the click
  meaning and the page indicator into one screen's fix, and splitting them puts two legs in one
  file's geometry. If a manifest grows past 15,000 B, SPLIT the item; do not trim an operator
  decision to make room. This index is 14,610 B; `DECISIONS_08.md` is 40,171 B (answered);
  `ANSWERS_08.md` is 17,952 B.
- Coder window 131,072 tok (~126,241 usable). Every manifest bills each readable file in tokens
  (`wc -c / 4`) and says WHOLE or BY RANGE, and names the files that must NEVER be opened
  (measured at `3441873`: `src/Game.cpp` 30,866 tok, `src/GameRenderer.cpp` 29,725,
  `src/InputHandler.cpp` 27,820, `src/StrategyTrainer.cpp` 20,040, `include/PresentationLayout.hpp`
  18,101, `include/Game.hpp` 18,845, `tests/test_practice_drill.cpp` 29,755,
  `tests/test_sim_lab_surface.cpp` 13,124, `tests/test_deal_timing.cpp` 17,478).
  `hetero_requote.py` re-measures every claim at launch (gate 1) and `hetero_phase.py`'s
  preflight re-bills per item, so an under-billed claim is caught before the night, not during.
  Night C's manifests bill BY RANGE on the four big files they must touch
  (`src/SimLabSurface.cpp` 7,521, `src/Simulator.cpp` 7,874, `src/InputHandler.cpp` 27,820,
  `include/GameRecord.hpp` 5,533) and their estimates land at 11,800-14,500 tok.
- A copy of a document is a SECOND read of the same bytes and is billed.


## GATE RULES CARRIED BY EVERY MANIFEST
- Rule 0: each POSTCHECK carries a `# RED TODAY:` comment naming the current red state, with the
  grep that shows it. No red state -> no check.
- Gates RUN cases: `ctest --test-dir build -R "<tag>" -E "Bench|Slow" 2>&1 | tail -4 | grep -q
  "100% tests passed"`. Never count tests as the gate.
- Point-in-time claims are `git cat-file -e <sha>:<path>`, never `! test -f <path>` (trap 31).
- A POSTCHECK that greps a file for a token is named in MILESTONES, so the token is not written
  in a comment in that file.
- Append, never insert: `AppMode`, `MenuOption`, `RoundState`, `ShoeMode`, `Tab` keep their
  values; new value-control Specs append; the test source list in `CMakeLists.txt` is explicit,
  not a glob -- an unregistered TU looks like coverage and is nothing.
- One engine, one RNG: headless `Game(true)`, `Deck::shuffleWithSeed`, `persistsProgress()` as
  the ONE profile predicate. No display, no audio device, hermetic `test_support::IsolatedHome`.
- World units, never window pixels: legibility asserted at 1280x720 AND 1024x640, not 1600x900.
  ASCII only into `sf::Text` and the logger.
- The report goes in `.summaries/0.8/RESULT_E<x>.md`; the record token goes at the START of its
  own line -- no backticks, no bold, no indent -- or the postcheck grep fails.

## VISION-QA POLICY
The vision segment (the 8080 model looking at the running app) stays a sprint-end SOFT gate,
OFF by default (operator Q6, 2026-12-03). 0.8 is mostly visual, so run it ONCE at the end on
the felt screens: `hetero/bin/hetero_launch08.sh --go C vision` (run it on the LAST night, so it
sees the felt plus the new prompts, dialog and wager entry). `DISPLAY=:97` must be pinned
(inheriting `:0` screenshots the login screen and every finding is fiction). Read the crops and
the findings, not the score: 0.7's gate scored the counting drill "clean" while the crops showed
severe overlap.

## KICKOFF STATE (2026-12-07, at `3441873`, after the decision answers)
Files that exist now, all verified: **21 manifests** `PHASE_E0a.md`..`PHASE_E6a.md` (ORDER 1-21
across three nights, one `ITEM:` each, sizes 9,731-14,439 B), `NEXT_STEPS_08.md` (this index),
`critiques.md` (the operator's words, unedited, 39 lines), `DECISIONS_08.md` (64 decisions,
**ANSWERED 63/64**, plus GROUP 6 **ANSWERED 21/21** -- 84 calls, 83 closed, E5b-3 open by design),
`ANSWERS_08.md` (the reassessment: the two-engine context, the 1-to-500 arithmetic, the
shape-change table, round 2), `PHASE_LEDGER.md` (the prose ledger: the clock arithmetic, the gate
rehearsal, every planning and post-answer measurement), and the `handoff_prompt.md` symlink ->
`../0.5/handoff_prompt.md` (28,473 B -- gate 0's door). The launcher is
`hetero/bin/hetero_launch08.sh` (0.8's slate, THREE named nights with a coverage gate, the
0.5+0.6+0.7 floor, the vision arg).
Rehearsal, 2026-12-07 (evening): `--check A`, `--check B` and `--check C` ALL exited 0 -- gate 0
resolved the brief (28,473 B); gate 1 re-measured every READ_BUDGET claim across all 21 manifests
and "all claims already matched the tree"; gate 2 healthcheck ALL GREEN; gate 3 green on 0.5 Part
B + 0.6 + 0.7 verify rows; gate 5 printed **no slack warning** at 13,500 for every night. Gate 4
printed its documented "nothing to control with" note on the full slates (the audit labels a
never-replayed 0.8 row `VERIFY-ROW ... history no`, not `UNBUILT`); the control itself was proven
directly, on a NEW night-C manifest: `hetero_replay.py --manifest .summaries/0.8/PHASE_E1c.md
--item E1c --expect unlanded` -> **1/6 green, 5 red, CONTROL PASSED** (the single green is the
867-test floor, labelled `FLOOR, NOT THE FEATURE GATE`). Evidence and reasoning:
`PHASE_LEDGER.md`.


## THE REAL CLOCK — what the last four sprints actually cost (measured 2026-12-07, model in `hetero/lib/hetero_estimate.py`)

Sources: `.summaries/*/METRICS.jsonl` (`secs`, `planner_secs`, `coder_secs`, `gate_secs`,
`files_opened`, `biggest_read` per dispatch) joined to the manifest that dispatched it, and the
`NIGHT_REPORT_*.md` row tables (per-pass verdict + secs). **71 rounds joined, 70 modelled.**
Run `python3 hetero/lib/hetero_estimate.py --target 0.8 --window 10 --margin 1.25` to re-derive
every number in this section.

| measured | value |
|---|---|
| per **round** secs | med **4,454 s** · p84 **6,097 s** · p90 **6,901 s** · max **8,677 s** |
| time share inside a round | planner **0.36** · coder **0.57** · gate **0.02** |
| queue overhead per round | **2,004 s** (0.7 is the only sprint with a contiguous span: 80.0 h span, 55.5 h of rounds) |
| **per ITEM, all-in** (1 round + overhead) | med **2.24 h** · p90 **3.38 h** |
| passes per item (dispatched rounds only) | med **1.50** · p90 **1.70** · max **2** |
| declared `TIMEOUT` vs the round it funded | med **1.03×** · p90 **1.38×** · max **2.41×** |
| rounds that ran to **≥ 0.9× of their wall** | **44 of 71 (62%)**, over 33 items |
| that time, on items that never reached DONE | **65.3 h = 76%** of the 85.7 h measured |
| a round passing its own gate | 83% of rounds (`gate_passed` in METRICS) |
| items reaching **DONE from a funded round** | **1 of the 21 items** that have a timed round (0.7 `D0b` pass 1, 2,014 s) |

**Answers to the two questions that matter.**

1. *Are the declared TIMEOUTs honest?* **Yes on the median (1.03×) — and that is not the problem.**
   The legs were fine; the **walls** are where the night goes: 62% of rounds ran to ≥ 90% of their
   wall, and 76% of all measured round time was spent on items that never reached DONE. So the fix
   for 0.8 is (a) legs sized from the model's **p90**, not from a feel for the size, and (b) a wall
   chosen for the **window**, not the ceiling.
2. *Will an 80 h queue run for 80 h?* **Yes — 0.7's span is exactly 80.0 h — and it landed 11
   items.** Read that number carefully before using it as a rate: **10 of those 11 DONE rows are
   0.1–2.2 s**, which is the harness's rescue path (`hetero_overnight.py:160-171` — the item's own
   `DONE_WHEN` commands all pass, no round is dispatched), and **0.6's report tables print
   `secs=0` on every row**, so 0.6's "11/11" has no timing evidence at all. The one DONE that cost
   a funded, measured round in the whole corpus is 0.7's `D0b`. **There is no measured
   DONE-per-pass rate to plan with** — which is why the plan below is built on *cost* (what the
   window buys) and not on a success rate.

The model, for reference: `log(secs) = 6.665 + 0.087·log(scope_bytes) + 0.0946·n_milestones`,
resid sd **0.41** (a **×1.50** band), n=70. By class the medians are audit 5,588 s (n=3),
layout 4,480 (n=38), other 4,003 (n=14), plumbing 3,713 (n=6), engine 3,588 (n=10).
**It is a planning model, not a forecaster:** the round-time residual correlates **+0.80** with
`files_opened` (median **146** opens per round, p90 **260**; coder input median **7.0 M** tokens,
p90 **13.4 M**), and those are only visible *mid-round*. That is why every 0.8 manifest carries an
open-cap line — the spread can be **capped**, not predicted.

## OVERNIGHT PLAN — size the night to the window, not to the cap (10 h windows)

**What a 10 h window buys: 2 items (2.4-3.6 by the arithmetic; the 3rd only in the typical case).**
Per round all-in **2.24 h typical / 3.38 h at p90** (round + 2,004 s of queue overhead). The
+25% margin you asked for is applied to every number below.

**The wall is not the leg, and the leg is not the cost.** The harness funds a round as
`(1 + rounds) × TIMEOUT + 900 s` against a wall of `ITEM_TIMEOUT − 900 s`, where `rounds =
min(--max-rounds, fundable)` — measured 2026-12-07 by dry-running all 21 manifests at every wall
from 14,400 to 38,700 s, crossed with `--max-rounds` 1/2/3:

| max-rounds | 19,800 s | 20,700 s | 21,600 s | 25,200 s | 36,000 s |
|---|---|---|---|---|---|
| 1 | 4 zero-slack | **CLEAN** | **CLEAN** | CLEAN | CLEAN |
| 2 | 4 | 4 | 4 | 2 | **CLEAN** |
| 3 | 4 | 4 | 4 | 2 | **CLEAN** |

So **`--max-rounds`, not `--retry-passes`, sets the wall**, and the launcher now defaults to
`MAX_ROUNDS=1 ITEM_TIMEOUT=20700` (5.75 h) — the measured clean floor. Two consequences worth
knowing: a *small* leg is the harder row at max-rounds 1 (a 6,300 s leg in a 19,800 s wall funds
**two** rounds and owes a gate for both, slack 0 → flagged), and a 10 h window with a 10.0 h wall
funds **zero** legs, so the launcher HALTS rather than launching an empty night.

| mode | MAX_ROUNDS | ITEM_TIMEOUT | per 10 h window | trade |
|---|---|---|---|---|
| **DEFAULT** | 1 | 20,700 (5.75 h) | **2 items**, one funded round each | cheapest clean wall. The biggest row needs a wall of **19,800 s**, so 20,700 clears all 21 |
| REPAIR | 2 | **30,600** (8.5 h) | **1 item**, two funded rounds | the mode the corpus's only clean landing used (0.7 `D0b`: pass 0 FAIL 1,675 s → pass 1 **DONE 2,014 s**). Needs `3 × leg + 3,600` ≥ the biggest leg (E3c 9,000) = **30,600** |

**`MAX_ROUNDS` is not a request, it is a ceiling.** The harness takes
`min(max_rounds, the largest r with (1+r)·leg + 900 ≤ ITEM_TIMEOUT − 900)`. Ask for 2 rounds at a
20,700 s wall and the night **runs fine with 1 round, rc=0** — measured on 2026-12-07 — so there
is no repair pass and no warning. Gate 6 now prints, per item, the rounds this wall actually
funds, and flags `MAX_ROUNDS=n is NOT funded`. Silent degradation is how 0.7 got empty nights.

A night that overflows the window **runs LONG — it is never cut mid-round**: the queue checks the
budget *before* dispatching each item (`hetero_overnight.py:826`). If the machine must be free at
a hard hour, put **ONE** item in the slice (worst case 3.4 h + overhead).


The 21 legs the model sizes (re-derive: `python3 hetero/lib/hetero_estimate.py --target 0.8 --window 10 --margin 1.25`). `leg` is the manifest `TIMEOUT` (coder+planner legs, p90 x1.25); `wall` is the smallest `ITEM_TIMEOUT` with a full gate of slack at max-rounds 1:

| item | class | leg s | typical h | p90 h | wall s |
|---|---|---|---|---|---|
| E0a | engine | 6300 | 1.99 | 2.97 | 16200 |
| E0b | engine | 6900 | 2.15 | 3.23 | 17400 |
| E0c | engine | 6300 | 2.02 | 3.02 | 16200 |
| E0d | engine | 8700 | 2.59 | 3.97 | 21000 |
| E1a | layout | 8700 | 2.58 | 3.96 | 21000 |
| E1b | engine | 8700 | 2.55 | 3.90 | 21000 |
| E1c | layout | 7800 | 2.35 | 3.57 | 19200 |
| E1d | engine | 7800 | 2.33 | 3.54 | 19200 |
| E2a | layout | 7200 | 2.21 | 3.33 | 18000 |
| E2b | layout | 6600 | 2.06 | 3.08 | 16800 |
| E2c | layout | 6600 | 2.06 | 3.08 | 16800 |
| E3a | layout | 7200 | 2.21 | 3.33 | 18000 |
| E3b | other | 7200 | 2.23 | 3.37 | 18000 |
| E3c | plumbing | 9000 | 2.65 | 4.07 | 21600 |
| E4a | layout | 7200 | 2.21 | 3.34 | 18000 |
| E4b | layout | 7500 | 2.26 | 3.43 | 18600 |
| E4c | engine | 6900 | 2.16 | 3.25 | 17400 |
| E4d | other | 6600 | 2.06 | 3.09 | 16800 |
| E5a | layout | 6600 | 2.06 | 3.08 | 16800 |
| E5b | layout | 7500 | 2.27 | 3.43 | 18600 |
| E6a | other | 6300 | 2.01 | 2.99 | 16200 |

The 11-night plan (pairs ordered so each item lands after what it consumes: E0b→E0d, E5a→E3c,
E1b→E1d, E1c→E6a). `typical` = 1 round each; `p90` = the tail; the margin band is ×1.25:

| night | items | typical | at p90 | ×1.25 band | command |
|---|---|---|---|---|---|
| 1 | E0a E0b | 4.1 h | 6.2 h | 5.2-7.8 | `--go ALL --only E0a --only E0b --hours 10` |
| 2 | E0c E2b | 4.1 h | 6.1 h | 5.1-7.6 | `--go ALL --only E0c --only E2b --hours 10` |
| 3 | E2c E3a | 4.3 h | 6.4 h | 5.3-8.0 | `--go ALL --only E2c --only E3a --hours 10` |
| 4 | E3b E4a | 4.4 h | 6.7 h | 5.6-8.4 | `--go ALL --only E3b --only E4a --hours 10` |
| 5 | E4b E4c | 4.4 h | 6.7 h | 5.5-8.3 | `--go ALL --only E4b --only E4c --hours 10` |
| 6 | E4d E5a | 4.1 h | 6.2 h | 5.1-7.7 | `--go ALL --only E4d --only E5a --hours 10` |
| 7 | E5b E1a | 4.8 h | 7.4 h | 6.1-9.2 | `--go ALL --only E5b --only E1a --hours 10` |
| 8 | E1b E0d | 5.1 h | 7.9 h | 6.4-9.8 | `--go ALL --only E1b --only E0d --hours 10` |
| 9 | E1c E1d | 4.7 h | 7.1 h | 5.8-8.9 | `--go ALL --only E1c --only E1d --hours 10` |
| 10 | E3c E6a | 4.7 h | 7.1 h | 5.8-8.8 | `--go ALL --only E3c --only E6a --hours 10` |
| 11 | E2a | 2.2 h | 3.3 h | 2.8-4.2 | `--go ALL --only E2a --hours 10` |
| — | **the slate, over its 1.52-round lifetime** | **71.6 h** | **142.1 h** | **9-18 windows of 10 h** |

Use `--go ALL` with `--only` for these pairs: `--only` filters *inside* the phase's slate, and
six of the ten pairs cross the A/B/C night labels (the split is a dependency order, not a wall).
`--check` the exact line before every launch — gate 6 prints this arithmetic for the slice you
named, and gate 5 refuses a wall that cannot fund it.

The window flags:

The queue stops **cleanly** at the window: the unrun items get a `NOT RUN` row, and the morning
report names the first one. Resume it by name:

```bash
# night 1 of the 11-night plan (the default: MAX_ROUNDS=1, ITEM_TIMEOUT=20700)
hetero/bin/hetero_launch08.sh --check ALL --only E0a --only E0b --hours 10   # read gates 5-6
hetero/bin/hetero_launch08.sh --go    ALL --only E0a --only E0b --hours 10
# ... nights 2-11: swap the two --only ids per the OVERNIGHT PLAN table above
# the REPAIR mode (two funded rounds): needs ITEM_TIMEOUT >= 3*leg + 3600 (E3c 9,000 -> 30,600)
MAX_ROUNDS=2 ITEM_TIMEOUT=30600 hetero/bin/hetero_launch08.sh --go ALL --only E1b --hours 12
# a whole night label at once, when the machine has the hours for it:
hetero/bin/hetero_launch08.sh --go A --hours 24
# the last window: vision-QA, DISPLAY pinned
DISPLAY=:97 hetero/bin/hetero_launch08.sh --go ALL --only E5b --only E5a vision --hours 8
```

`--only E0a --only E0b` (one flag per id) pins an exact set; `--from E1b` truncates the night from
that item on. The launcher implements both by **restricting the manifest list**, not by forwarding
the harness flags: `hetero_overnight.py:1049` refuses `--only`/`--from` when more than one manifest
is passed, and a night is 5-10 manifests — forwarding them would leave gate 5's dry-run printing one
refusal line and **measuring nothing**. Each 0.8 manifest carries exactly one `ITEM:`, so the file
list *is* the item slice, and gate 5 measures exactly what will run. A resumed item **re-runs from
scratch** — the queue has no skip-if-DONE logic (`pick()` :937-951 only honours `--only`/`--from`),
so keep finished items out of the slice; the preserve dir
(`hetero_phase/halted/<ITEM>-<stamp>`) keeps the earlier attempt.

`hetero/bin/hetero_launch08.sh --check` runs gates 0-6 and the dry-run and launches nothing;
`--go A` = night A (E0a..E3b = ORDER 1-10), `--go B` = night B (E4a..E5b = ORDER 11-16),
`--go C` = night C (E0d E1c E3c E6a E1d = ORDER 17-21), `--go ALL` = all 21 in one night.
**Size the night with `--hours <the hours your machine is free>`** (see `OVERNIGHT PLAN` above):
at `--hours 10` the window funds **2 items**, and the queue stops cleanly at the window; resume
with `--from <first NOT RUN>`. Do NOT size the night by the 80 h cap — the measured model says the
slate costs **71.6 h typical / 142.1 h at p90** over its 1.52-round lifetime.

## THE GATES — what each one catches (all seven run on every `--check`)

| gate | what it proves | the failure it exists for |
|---|---|---|
| 0 | the orchestrator brief resolves (28,473 B) | 0.7's first launch died after **15 s** on a missing `handoff_prompt.md` |
| 1 | every `READ_BUDGET` claim re-measured from the tree | an under-billed claim sends a coder past its window mid-round (trap 40) |
| **1b** | **every manifest has a writable `SCOPE` that its own `DO_NOT_TOUCH` does not forbid, and the files it names exist** | **`PHASE_E4b.md` shipped with `SCOPE:` empty and `src/InputHandler.cpp`, `src/GameRenderer.cpp`, `src/DrillScorer.cpp`, `src/Game.cpp`, `tests/test_practice_drill.cpp` all in `DO_NOT_TOUCH` — every file the item needs. It would have launched, spent two funded passes, written nothing, and reported NEEDS-REVIEW.** Fixed 2026-12-07: SCOPE = `src/StrategyTrainer.cpp`, `include/StrategyTrainer.hpp`, `src/InputHandler.cpp`, `tests/test_practice_drill.cpp` |
| 2 | the healthcheck is ALL GREEN | a broken build discovered by a leg at 2 a.m. |
| 3 | 0.5 Part B + 0.6 + 0.7 verify rows are all still green | a 0.8 item un-landing the work 0.8 stands on |
| 4 | the Rule-0 control: the audit names the UNBUILT item red | a green-on-arrival gate (the 0.7 `D3d`-class: 11 items "DONE" in 0.1-2.2 s) |
| 5 | funding slack from the harness's own dry-run of **the slice you named** | 0.7's empty nights: a wall that funds zero rounds printed `WILL NOT RUN` and **passed with rc=0** |
| **6** | **the model's plan for the slice: hours per item, the wall, and how many rounds that wall ACTUALLY funds** | the 80 h ceiling read as a rate; and `MAX_ROUNDS=n` silently degrading to fewer rounds at a wall that cannot fund them |

Gate 1b and gate 6 both re-parse the manifests through **`hetero_estimate.parse_file`** — one
parser, so a gate and the queue can never disagree about what a manifest says. Both also print the
count they checked, because a probe that dies with empty stdout is indistinguishable from a probe
that passed: an `AttributeError` silenced gate 1b across four `--check` runs while every rc said 0,
and gate 6 was fed the harness flag list (first element `--manifest`) and crashed the same way.
Overridable env: `ITEM_TIMEOUT=13500 TOTAL_BUDGET=288000` (`--hours` overrides the latter).
The TIMEOUT slate sums to **88,200 s = 24.5 h** of leg time (A 42,000 + B 24,600 + C 21,600; C is
21,600 after Q7 put E1c at 4,800); 2 passes = 49.0 h. Worst 2-pass per night at the 13,500 s wall:
A (10) 270,000 s = 75 h inside the 80 h cap; B (6) 162,000 s = 45 h; C (5) 135,000 s = 37.5 h.
ALL 21 in one night is 567,000 s =
157.5 h, which the cap cuts mid-slate -- that is why 0.8 is three nights. Run C LAST: E1d consumes
E1b's plot work, E1c and E6a share one modal helper, E3c consumes E5a's rates, E0d hooks E0b's
refusals. Re-measure before every launch
(`hetero_overnight.funding_warnings()`); never shorten a leg to buy slack (traps 8/26: a funded
leg with no gate slack is a round killed mid-build for arithmetic).
Watch: `tail -f /tmp/overnight.out` · `python3 hetero/lib/hetero_overnight.py --status`.
Log-reading note (measured 2026-12-07): the manifest parser appends a bare comment line to the
PREVIOUS bullet (`hetero_phase.py:608-610`), so in the gate log each `# RED TODAY:` label appears
attached to the check ABOVE the one it describes, and a comment above a block's first bullet is
dropped. It changes no verdict (the text is a shell comment) -- read the labels knowing they are
shifted one row. Same in 0.6/0.7 logs.
Stop: `hetero/bin/hetero_stop.sh`. Do not poll a live queue (trap 28).


