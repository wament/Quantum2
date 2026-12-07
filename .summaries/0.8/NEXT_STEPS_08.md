# NEXT_STEPS 0.8 -- INDEX ONLY. Do not restate the manifests; read the file named per item.

0.8 is a GAMEPLAY-BUG + FEEL sprint. The operator played the Daily Challenge and wrote what
broke (`.summaries/0.8/critiques.md`, 37 lines). Every item below is one line-cluster of that
file, with the operator's own line numbers in each manifest header. Two classes:

- **RULES / MONEY defects** (critiques :9, :11, :12, :14, :33, :35) -- provable with a headless
  `Game(true)`: a dealer hits a soft 20, a seat doubles a stake it does not have, a simulation
  books +122% on a 1,000-chip bankroll, an NPC hits a soft 18. These run FIRST: they are the
  ones that make the game lie.
- **LAYOUT / INPUT feel** (critiques :3-:8, :16, :20-:30) -- the felt's text stack, the side-bet
  block, the drill screens, the rules panel's arrow keys.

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

The A/B split is a BUDGET split: night A = files 1-10 (ORDER 1-10), night B = files 11-16
(ORDER 11-16). The launcher slices by FILENAME and the harness re-sorts each phase by ORDER
(`hetero_phase.py:500 items.sort(key=order)`), and E0a..E5b sort in ORDER order, so the two
slices are identical to the two nights with no fold-ins to remember.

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
- `.summaries/0.8/DECISIONS_08.md` is the OPERATOR DECISION SHEET: every open call across the 16
  manifests, grouped (rules / money / layout / drills), each with the citations it needs and a
  `YOUR CALL:` line. Answers get written into each manifest as `OPERATOR DECISION` before a leg
  runs, so the coder records the operator's call instead of inventing one.

## OPEN BEFORE ANY LEG RUNS
1. `build/` must be configured and SYNCED so the `-R "<tag>"` gates can run. A gate whose tag
   matches nothing is RED, not green. `hetero_phase.py`'s preflight re-syncs per item.
2. The suite floor is `-ge 867`, measured at `3441873` (2026-12-07, `ctest --test-dir build -N`
   -> `Total Tests: 867`). It is a FLOOR, not the feature gate: it COUNTS tests. The gate that
   RUNS the cases is each manifest's `ctest --test-dir build -R "<tag>"` check (trap 32). The
   floor is the harness's, never a number the coder writes.
3. `DECISIONS_08.md` is UNANSWERED. Every manifest's `OPEN_DECISIONS` is live: a coder that
   needs an answer records the question and the state of play, it does not invent a rule.
4. The verdict lines the planner did NOT settle: `DEALER-SOFT-RULE:` (E0a),
   `NPC-SOFT-FALLTHROUGH:` (E0b), `STAND-AT-21:` (E0c), `ALL-IN-RULE:` (E1a), `CURVE-SOURCE:`
   (E1b), `SEAT-STACK:` (E2a), `PILL-GEOMETRY:` (E2b), `BANNER-BAND:` (E2c), `SIDEBET-PAYTABLE:`
   (E3a), `SIDEBET-STEP:` (E3b), `QUIZ-BOX-ROWS:` (E4a), `PROMPT-BOX:` (E4b), `PACE-CONTRACT:`
   (E4c), `TRAINER-SUBMIT:` (E4d), `RULES-NAV-STEP:` (E5a), `HISTORY-HITTEST:` (E5b).


## SIZE DISCIPLINE
- Manifest size, measured at authoring (2026-12-07): 16 files, 8,400-12,815 B, total 163,620 B
  (`wc -c .summaries/0.8/PHASE_E*.md`; the largest is E5b, the one item carrying TWO defects plus a
  measurement table). CAP: 13,000 B per manifest, and this index is 12,535 B. 0.7's cap was 9,000 B
  and 0.7 shipped 3 files over it (D4a 9,612, D3a 9,569, D4b 9,493 --
  `wc -c .summaries/0.7/PHASE_D*.md`), so 9,000 was prose, not a gate:
  `hetero_healthcheck.py`'s `_probe_doc_budget` budgets only the
  0.5 records (`DOC_BUDGETS`, `lib/hetero_healthcheck.py:441-445`) and nothing measures a manifest's
  bytes. 0.8's manifests are larger on purpose: each carries a measured GROUND TRUTH block (the
  file:line the defect lives at) and a per-file READ_BUDGET, and a manifest that is short because
  it dropped its evidence is the failure mode, not the goal. One item per file. If a manifest
  reaches 13,000 B, SPLIT the item; do not trim an operator decision to make room.
- Coder window 131,072 tok (~126,241 usable). Every manifest bills each readable file in tokens
  (`wc -c / 4`) and says WHOLE or BY RANGE, and names the files that must NEVER be opened
  (measured at `3441873`: `src/Game.cpp` 30,866 tok, `src/GameRenderer.cpp` 29,725,
  `src/InputHandler.cpp` 27,820, `include/PresentationLayout.hpp` 18,101, `include/Game.hpp`
  18,845, `tests/test_practice_drill.cpp` 29,755, `tests/test_deal_timing.cpp` 17,478).
  `hetero_requote.py` re-measures every claim at launch (gate 1) and `hetero_phase.py`'s
  preflight re-bills per item, so an under-billed claim is caught before the night, not during.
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
the felt screens: `hetero/bin/hetero_launch08.sh --go A vision`. `DISPLAY=:97` must be pinned
(inheriting `:0` screenshots the login screen and every finding is fiction). Read the crops and
the findings, not the score: 0.7's gate scored the counting drill "clean" while the crops showed
severe overlap.

## KICKOFF STATE (2026-12-07, at `3441873`)
Files that exist now, all verified: 16 manifests `PHASE_E0a.md`..`PHASE_E5b.md` (ORDER 1-16, one
`ITEM:` each), `NEXT_STEPS_08.md` (this index), `critiques.md` (the operator's words, unedited),
`DECISIONS_08.md` (64 open decisions, `grep -c '^### E'` = 64, UNANSWERED), `PHASE_LEDGER.md` (the
prose ledger: the clock arithmetic, the gate rehearsal, every planning measurement), and the
`handoff_prompt.md` symlink -> `../0.5/handoff_prompt.md` (28,473 B -- gate 0's door). The launcher
is `hetero/bin/hetero_launch08.sh` (new: 0.8's slate, slices, 0.5+0.6+0.7 floor, vision arg).
Rehearsal, 2026-12-07: `--check A` and `--check B` BOTH green -- gate 1 re-measured every
READ_BUDGET claim and all matched the tree; gate 2 healthcheck ALL GREEN; gate 3 green on 0.5 Part B
+ 0.6 + 0.7 verify rows; gate 5 printed no slack warning at 13,500. Gate 4 printed its documented
"nothing to control with" note (the audit labels a never-replayed 0.8 row `VERIFY-ROW ... history
no`, not `UNBUILT`); the control itself works -- a direct
`hetero_replay.py --manifest .summaries/0.8/PHASE_E0a.md --item E0a --expect unlanded` run reported
1/6 green, 5 red, CONTROL PASSED. Evidence and reasoning: `PHASE_LEDGER.md`.

## HOW TO LAUNCH
`hetero/bin/hetero_launch08.sh --check` runs gates 0-5 and the dry-run and launches nothing;
`--go A` = files 1-10 (E0a..E3b = ORDER 1-10), `--go B` = files 11-16 (E4a..E5b = ORDER 11-16),
`--go ALL` = all 16 in one night. Overridable env: `ITEM_TIMEOUT=13500 TOTAL_BUDGET=288000`.
The TIMEOUT slate sums to 66,000 s = 18.3 h of leg time; 2 passes = 36.7 h. Worst 2-pass per
night at the 13,500 s wall: A (10 items) 10x2x13,500 = 270,000 s = 75 h inside the 80 h cap;
B (6) 6x2x13,500 = 162,000 s = 45 h. ALL 16 in one night is 432,000 s = 120 h, which the cap
cuts mid-slate -- that is why 0.8 is two nights. Re-measure before every launch
(`hetero_overnight.funding_warnings()`); never shorten a leg to buy slack (traps 8/26: a funded
leg with no gate slack is a round killed mid-build for arithmetic).
Watch: `tail -f /tmp/overnight.out` · `python3 hetero/lib/hetero_overnight.py --status`.
Stop: `hetero/bin/hetero_stop.sh`. Do not poll a live queue (trap 28).

