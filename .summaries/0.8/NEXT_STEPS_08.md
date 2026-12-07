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


## THE REAL CLOCK — what the last four sprints actually cost (measured 2026-12-07)

Sources: `.summaries/*/METRICS.jsonl` (`secs` per dispatch, 94 rounds across four sprints) and the
`NIGHT_REPORT_*.md` row tables (per-pass secs, pass count, verdict). Parsed, not recalled.

| sprint | rounds | per-pass `secs` med / p90 / max | summed round time | passes per item | items reached DONE |
|---|---|---|---|---|---|
| 0.5 | 27 | 3,838 / 5,473 / 6,924 | 28.1 h | — | 22/27 gate-passed (81%) |
| 0.6 | 15 | 4,481 / 7,066 / 7,170 | 18.4 h | 1.00 | **11/11 (100%)** |
| 0.7 | 44 | 4,650 / 7,056 / 8,677 | 55.5 h | 1.31 | **11/26 (42%)** |
| refactor1 | 4 | 2,342 / 4,922 / 4,922 | 3.1 h | 1.50 | 3/8 (38%) |

Queue overhead is real: 0.7 — the only sprint whose span is one contiguous window — spent **80.0 h**
of span on 55.5 h of rounds, i.e. **2,004 s (33 min) per round** of preflight, build, gate, report
and preserve. So the all-in numbers are:

- **per pass: 6,654 s = 1.85 h typical, 9,060 s = 2.52 h at p90**
- **per item: 1.85 h (clean night, 1 pass) · 2.42 h (0.7-like, 1.31 passes) · ~3.8 h (p90 pass × 1.5)**
- **the whole 21-item 0.8 slate: 38.9 h (best) … 50.8 h (0.7-like)** of wall clock. The TIMEOUT
  slate (88,200 s = 24.5 h of legs) is the *leg* time only — it is not the wall.

**Do the declared numbers match reality?** Mostly, and the walls bind: 0.7 declared a median
4,200 s leg and the median round took **3,252 s (0.68×)**, with a **p90 of 1.30×** — and **13 of 34
rounds (38%) ran to ≥90% of their wall**, i.e. they were cut by the item clock. That is the answer
to "is the estimate honest": the *median* is comfortable, the *tail* is what eats the night, and it
is the tail (plus a 2nd pass) the 13,500 s wall and the 80 h cap exist for. The one outlier to
respect: refactor1's R5 pass 2 measured **10,107 s against a declared 5,400 s (1.87×)** — the wall
was the harness's, not the manifest's.

**Will an 80 h queue run for 80 h?** It can — 0.7's span is exactly 80.0 h — and what it bought was
**11 landed items out of 26 touched**. The cap is a ceiling, not a plan, and never a prediction.

## OVERNIGHT PLAN — size the night to the window, not to the cap

The window flags (launcher prints this arithmetic at every `--check` / `--go`):

| window | legs it can pay for (window ÷ 14,400 s) | items touched | items to expect DONE | nights to finish 21 items |
|---|---|---|---|---|
| **4 h** (the floor) | 1.0 | 1.7-2.2 | 0.6-2.2 | 12.7 |
| **6 h** | 1.5 | 2.5-3.2 | 0.9-3.2 | 8.5 |
| **8 h** | 2.0 | 3.3-4.3 | 1.3-4.3 | 6.4 |
| **10 h** | 2.5 | 4.1-5.4 | 1.6-5.4 | 5.1 |
| **12 h** | 3.0 | 5.0-6.5 | 1.9-6.5 | 4.2 |
| **20 h** (a weekend) | 5.0 | 8.3-10.8 | 3.1-10.8 | 2.5 |
| 80 h (the cap) | 20.0 | 33.0-43.3 (more than the slate) | 12.6-43.3 | 0.6 — one 80 h night *can* finish all 21, and 0.7 spent exactly that long to land 11 of 26 |

Below **4 h** the launcher HALTS: one funded leg is 13,500 s + a ~900 s build/test gate =
**14,400 s**, and the queue checks the budget *before* dispatching (`hetero_overnight.py:826`), so a
3 h window dispatches **zero** items and marks all ten `NOT RUN`. A window is never spent by
shortening a leg — traps 8/26 (a funded leg with no gate slack is a round killed mid-build for
arithmetic); it is spent by running **fewer items**.

The queue stops **cleanly** at the window: the unrun items get a `NOT RUN` row, and the morning
report names the first one. Resume it by name:

```bash
hetero/bin/hetero_launch08.sh --go A --hours 10                    # ~4 items: E0a E0b E0c E1a
hetero/bin/hetero_launch08.sh --go A --from E1b --hours 10         # ~4 more: E1b E2a E2b E2c
hetero/bin/hetero_launch08.sh --go A --from E3a --hours 10         # E3a E3b -> night A done
hetero/bin/hetero_launch08.sh --go B --hours 10                    # ~4 of E4a..E5b
hetero/bin/hetero_launch08.sh --go B --from E5a --hours 8
hetero/bin/hetero_launch08.sh --go C --hours 10                    # ~4 of E0d E1c E3c E6a E1d
hetero/bin/hetero_launch08.sh --go C --from <first NOT RUN> --hours 8 --only <...> # finish C
DISPLAY=:97 hetero/bin/hetero_launch08.sh --go C vision --hours 6  # vision-QA on the last window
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

`hetero/bin/hetero_launch08.sh --check` runs gates 0-5 and the dry-run and launches nothing;
`--go A` = night A (E0a..E3b = ORDER 1-10), `--go B` = night B (E4a..E5b = ORDER 11-16),
`--go C` = night C (E0d E1c E3c E6a E1d = ORDER 17-21), `--go ALL` = all 21 in one night.
**Add `--hours <the hours your machine is free>`** (see `OVERNIGHT PLAN` above) — for a normal
overnight, `--hours 10` funds ~4 items and the queue stops cleanly at the window; resume with
`--from <first NOT RUN>`. Do NOT size the night by the 80 h cap: the measured model says 21 items
cost 38.9-50.8 h of wall clock, and 0.7 filled 80.0 h to land 11 of 26.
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


