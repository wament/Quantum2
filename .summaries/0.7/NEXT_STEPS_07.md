# NEXT_STEPS 0.7 -- INDEX ONLY. Do not restate the manifests; read the file named per item.

## WHAT EXISTS
| item | surface | manifest | order | night | status |
|---|---|---|---|---|---|
| D0a | chart:: axis / tick / axis-label / legend primitives -- the shared graph furniture | `PHASE_D0a.md` | 1 | A | scheduled |
| D0b | A shared on-screen editable-value control -- value, click rect, key, step, range, name | `PHASE_D0b.md` | 2 | A | scheduled |
| D1a | Profits tab -- scroll the full history, rescale to the visible window, label the graph | `PHASE_D1a.md` | 3 | A | scheduled |
| D1b | Progress tab -- give the gains an encoding as visible as the losses | `PHASE_D1b.md` | 4 | A | scheduled |
| D2a | Lab -- R runs a NEW seed; the same-seed re-run is DELETED | `PHASE_D2a.md` | 5 | A | scheduled |
| D2b | Simulation Lab -- the plot gets real height and the result labels stop stacking | `PHASE_D2b.md` | 6 | A | scheduled |
| D2c | Lab run history -- a capped log of summaries and an aggregate, behind an opt-in switch (default OFF) | `PHASE_D2c.md` | 7 | A | scheduled |
| D3a | Leak report -- reproduce the impossible rows, name the wrong field, fix the reconstruction | `PHASE_D3a.md` | 8 | A | scheduled |
| D3b | Leak report -- prove which sessions may write a leak row, and enumerate every writer | `PHASE_D3b.md` | 9 | A | scheduled |
| D3d | The record's split and forced-action signal, with the save/load round-trip and a migration | `PHASE_D3d.md` | 10 | B | scheduled |
| D3c | Leak rows never flag a forced action, and never accuse a split hand | `PHASE_D3c.md` | 11 | B | scheduled |
| D4a | Menu reads "Achievements & Challenges"; append SPECIAL challenges (the simple tier moved to D4b) | `PHASE_D4a.md` | 12 | B | scheduled |
| D5a | Tournament -- the next stage must be reachable at EVERY game speed, AutoPlay included | `PHASE_D5a.md` | 13 | B | scheduled |
| D5b | A tournament-only speed, editable on the HUD by click or by key `T` | `PHASE_D5b.md` | 14 | B | scheduled |
| D5c | AutoPlay, Hyper and Gamer are refused inside a tournament, and the main speed is restored on exit | `PHASE_D5c.md` | 15 | B | scheduled |
| D6a | Counting drill -- a live table: cards dealt, 3 NPC seats on basic strategy, shoe ends at the cut card | `PHASE_D6a.md` | 16 | B | scheduled |
| D6b | Counting drill -- count hidden by default, revealed on demand, with 3 drill-only speeds | `PHASE_D6b.md` | 17 | C | scheduled (night C: the launcher slices by filename, and D6b is file 18) |
| D6c | The count quiz -- asked at the end of every round, red on wrong, green on right, Reko asks once | `PHASE_D6c.md` | 18 | C | scheduled |
| D6d | The NPC what-should-I-do prompt -- click the right action; red on the click, green on the truth | `PHASE_D6d.md` | 19 | C | scheduled |
| D6e | The drill's own deck count on screen, and a per-session drill seed (no more 0xB5B5 shoe) | `PHASE_D6e.md` | 20 | C | scheduled |
| D7a | Replay -- animate EXACTLY one card per step; older cards stay still | `PHASE_D7a.md` | 21 | C | scheduled |
| D7b | Replay -- "H" walks player by player; "R" lands at a round's start, not its end | `PHASE_D7b.md` | 22 | C | scheduled |
| D7c | Replay -- the Analysis panel's stats text is spaced out and sits clear of the table | `PHASE_D7c.md` | 23 | C | scheduled |
| D8a | Full text-overlap audit -- document every collision, fix what is provable, land a guard | `PHASE_D8a.md` | 24 | C | **COMPLETE 2026-12-02 (manual)** -- guard landed (13 sections + 1 excluded), audit `.summaries/0.7/TEXT_OVERLAP_AUDIT.md`, 3 collisions fixed in tables, 5 named as follow-ups |
| D8b | Full graph audit -- every graph scored against the five-point rubric, then fixed | `PHASE_D8b.md` | 25 | C | **COMPLETE 2026-12-02 (manual)** -- 8 graphs scored + fixed through `chart::axesLayout`, 2 declared not-graphs, audit `.summaries/0.7/GRAPH_AUDIT.md` |
| **D8c** | **Counting-drill screen layout redesign -- the one CRITICAL left in 0.7** | *(the geometry is in `.summaries/0.7/TEXT_OVERLAP_AUDIT.md`)* | 27 | C | **COMPLETE 2026-12-02 (manual)** -- five coupled sources unified into `StrategyTrainer::CountingStack`; guard blind spots closed; vision PASS critical=0 minor=0 at 1600x900 and 900x560; audit `.summaries/0.7/RESULT_D8c.md` |
| D4b | Achievements tier -- the simple feats the operator moved out of challenges, appended with near-miss tests | `PHASE_D4b.md` | 26 | B | scheduled (created by D4a-1, 2026-11-28; runs on night B, right after D4a, because the launcher slices by filename and D4b sorts between D4a and D5a) |
| D9a | Full data reset: archive the profile, prove the graphs refill | `PARKED_D9a.md` | — | — | **DROPPED 2026-11-28: operator resets by hand** |

The A/B/C split is a BUDGET split, not a dependency split, measured 2026-11-28 with the
harness's own model (`hetero_overnight.funding_warnings()`): worst 2-pass per night at the
13,500 s wall is A (9 items) 243,000 s = 67.5 h inside the 72 h cap, B (8) 216,000 s = 60.0 h,
C (9) 243,000 s = 67.5 h. ALL 26 in one night is 702,000 s = 195 h, which the cap cuts
mid-slate. The 26 legs sum to 112,200 s = 31.2 h; 2 passes = 62.3 h. Every dependency points
backward (D0b before D5b/D6e/D2c; D3d before D3c; D6a before D6c/D6d/D6e), so each night
starts on a tree where the previous one landed.
Per-file budget, RAISED for 0.7 (2026-11-28): **9,000 B**, not 0.6's 8,000 B. The cap is a project
convention (`.summaries/0.6/NEXT_STEPS_06.md:18,65`), not a harness constant -- `grep -rn
'MANIFEST_MAX_BYTES|8000' hetero/lib/*.py` is empty; the harness's real bound is the readable-scope
rule (`hetero_phase.py:62`, ~25k tok, enforced as a scope-size upper bound at `:1209`). The cap's
purpose is that a manifest stays readable in ONE coder context: 8,000 B ~= 2,000 tok, 9,000 B ~=
2,250 tok, against a 131,072-tok window. It is raised because every 0.7 manifest now carries an
`OPERATOR DECISION (2026-11-28)` line -- the binding answer to its own `OPEN_DECISIONS`, with the
file:line that proves it -- and a decision the coder must NOT re-invent is worth the ~1,000 B.
Measured after the decisions landed: 26 manifests, 7,506-8,914 B, all inside 9,000. If a manifest
reaches 9,000, SPLIT the item (0.6's cure, `NEXT_STEPS_06.md:18`: "Phase C1 was split into C1a..C1d
to stay under the 8,000 B per-file cap"); do not trim a decision to make room.



## SOURCE OF TRUTH
- Operator's words: `.summaries/0.7/critiques.md` (5,383 B, ~1,350 tok) -- read whole. Line
  refs are in every manifest header: :4 Sim Lab, :6 Profits, :8 Progress, :10 leaks,
  :12 achievements, :14 tournament, :16 counting, :18 replay animation, :20-22 replay skip
  keys, :23 analysis panel, :25 text overlap, :27-32 graph rubric, :34 data reset.
- Format exemplar: `.summaries/0.5/PHASE_B4.md`; the investigation shape is
  `.summaries/0.6/PHASE_C1b.md`. Manifest keys: `hetero/bin/hetero_README.md`
  (framework guide: `hetero/bin/README.md`).
- OPEN, DO NOT OPEN: `.summaries/0.4/CONTEXT.md` exceeds the coder window (HTTP 400) -- every
  manifest lists it under DO_NOT_TOUCH. Also closed: `include/nlohmann/json.hpp`
  (229,993 tok, re-measured by the launch probe on 2026-11-28 -- LARGER THAN THE WHOLE CODER
  WINDOW), `.summaries/0.6/METRICS.jsonl`, anything under `build/`.
- No 0.7 LEDGER.md by design: the harness writes it. Evidence lands in each item's
  `RESULT_D<x>.md`; the harness folds that into root RESULT.md before the postchecks.
- `.summaries/0.7/PHASE_LEDGER.md` is the phase's append-only PROSE ledger (the healthcheck knows
  the name and skips it as a manifest). It carries the operator's decisions and the hand-reset
  recipe for the dropped D9a -- read it before touching `~/.local/share/blackjack/saves/`.
- `.summaries/0.7/DECISIONS_07.md` is the OPERATOR DECISION SHEET: all 38 open decisions across the
  16 manifests, grouped (keys / behaviour / numbers / wording), each with the context and citations
  it needs and a `YOUR CALL:` line. The manifests' `OPEN_DECISIONS` blocks are the source; this file
  is the organized view. Answers get written back into each manifest as `OPERATOR DECISION` before
  any leg runs, so the coder records the operator's call instead of inventing one.

## OPEN BEFORE ANY LEG RUNS
1. `build/` must be configured and SYNCED so the `-R "<tag>"` gates can run. A gate whose tag
   matches nothing is RED, not green. `hetero_phase.py`'s preflight re-syncs the build per item;
   a manual replay does not.
2. The suite floor is `-ge 686`, measured at `c815905` (2026-11-28, `ctest --test-dir build -N`).
   It is a FLOOR, not the feature gate: it COUNTS tests. The gate that RUNS the cases is each
   manifest's `ctest --test-dir build -R "<tag>"` check (trap 32). The floor is the harness's,
   never a number the coder writes.
3. The verdict lines the planner did NOT settle: `AXES-CONTRACT:` (D0a), `VANISH-CAUSE:` (D1a),
   `SEED-SOURCE:` (D2a), `PLOT-GEOMETRY:` (D2b), `VERDICT:` (D3a), `WRITERS:` (D3b),
   `CHALLENGE-TABLE:` (D4a), `STAGE-GATE2:` (D5a), `TABLE-SEAM:` (D6a), `REVEAL-CONTRACT:` (D6b),
   `ANIM-AGE-RULE:` (D7a), `SKIP-CONTRACT:` (D7b), `ANALYSIS-PITCH:` (D7c), `GUARD-SEAMS:` (D8a),
   `RUBRIC-SEAM:` (D8b).
4. D9a (full data reset) is DROPPED from 0.7 by operator decision, 2026-11-28: the operator resets
   by hand. The manifest is parked at `.summaries/0.7/PARKED_D9a.md` and the recipe is
   `.summaries/0.7/PHASE_LEDGER.md`. The slate is 16 items, ORDER 1..16, ending at D8b.

## WHERE THE SUSPECTS LIVE (pointers, not conclusions)
- Profits: `src/StatsDashboard.cpp:1187-1268` -- curve scaled to the WHOLE series `:1218-1220`,
  bars `(w*0.76)/size` `:1251` (sub-pixel at 600 rounds), one 15 px caption `:1236`/`:1264`; pane
  `profitsPlotRect` `include/StatsDashboard.hpp:307` is the ONE rect the smoothing toggle
  hit-tests. No scroll at all: `grep -niE 'scroll|wheel|viewport' src/StatsDashboard.cpp` is empty.
- Progress: `src/StatsDashboard.cpp:1309-1486`; captions `include/StatsDashboard.hpp:192-193`;
  series accessors `:146-147`.
- Sim Lab: plot is the row block's leftover `src/SimLabSurface.cpp:218-231` +
  `include/PresentationLayout.hpp:745-760` (`kSimLabRowMinPitch` 22 at `:702`); rows
  `src/SimLabSurface.cpp:152-176`; renderer `src/GameRenderer.cpp:2255-2280`; seed
  `simlabSeedFor` `src/Game.cpp:614-622` stamped `:660`; Enter re-run
  `src/InputHandler.cpp:319-342`.
- Leaks: rebuilt from shoes `src/StatsDashboard.cpp:523-624`, first two cards of the FINISHED
  hand `:571-576`, label `:640-649`, source `:79-91`, exclusions `:533`/`:535`/`:551`; split gate
  `src/ActionEV.cpp:47-55`.
- Achievements: label `src/GameRenderer.cpp:1898`; harness key `include/LayoutDump.hpp:47` (must
  NOT change); table `src/Challenge.cpp:15-95`; `ChallengeDef` `include/Challenge.hpp:88-102`.
- Tournament: seam `src/Game.cpp:2267`/`:2274`; autoplay gate `:2148-2153`; key
  `src/InputHandler.cpp:900`; input block `:1610-1611`.
- Counting: lines `src/StrategyTrainer.cpp:508-545` drawn `:314-330`, updater `:229-260`; branch
  `include/PracticeChooser.hpp:24,54-58,136`; scorer `src/DrillScorer.cpp`; the ONE speed
  `include/Constants.hpp:2-105` cycled `src/InputHandler.cpp:506-560`; NPC driver `src/Game.cpp:2074`.
- Replay: `include/Replay.hpp:130-135` `animAge`, `:197-198` skips; `src/Replay.cpp:696`/`:710`/
  `:731`/`:761`, keys `:989-992`; tweens `src/ReplayView.cpp:216`/`:259`; Analysis panel
  `src/ReplayView.cpp:286-340` (`y = 45.f`, `lineHeight = 22.f`, panel 260 wide) over
  `include/ReplayLayout.hpp:101`.
- Overlap guard: `main.cpp:39-46`, `include/LayoutDump.hpp`, `harness.py:150 layout()`,
  `tests/test_hud_layout.cpp`, `tests/test_layout_dump.cpp`.
- Reset: `src/Player.cpp:14-27` `getSavePath` (the ONE `$HOME` logic), `src/PlayerProfile.cpp`,
  `tests/test_support.hpp` `IsolatedHome`, flag pattern `main.cpp:77`.
- Size discipline: every manifest bills each file in tokens (`wc -c / 4`), says WHOLE or BY
  RANGE, and names the files that must NEVER be opened; gate 0 (`hetero_requote.py`) re-measures
  every claim at launch. A copy of a document is a SECOND read of the same bytes and is billed.


## GATE RULES CARRIED BY EVERY MANIFEST
- Rule 0: each POSTCHECK carries a `# RED TODAY:` comment naming the current red state.
- Gates RUN cases: `ctest --test-dir build -R "<tag>" ... "100% tests passed"`. Point-in-time
  claims are `git cat-file -e <sha>:<path>`, never `! test -f` (trap 31).
- Append, never insert: `Tab` (last `Leaks`), `AppMode`, `MenuOption` (last `SimulationLab`),
  `Branch`, `simlab::rowGeometry`, `ReplayLayout::Geometry`, `Challenge::table()`.
- One engine, one RNG: headless `Game(true)`, `Deck::shuffleWithSeed`, `persistsProgress()`.
  World units; asserted at 1280x720 and 1024x640, not 1600x900; ASCII; hermetic `IsolatedHome`.
- The report goes in `.summaries/0.7/RESULT_<ITEM>.md`; root RESULT.md is ONE shared file (0.6:
  C4a's round destroyed C2a's and C3b's reports).

## OPERATOR CHOICES LEFT OPEN (in OPEN_DECISIONS, not decided here)
GROUPS 1-2 ARE ANSWERED (`.summaries/0.7/DECISIONS_07.md`): D2a, D2c, D3a, D3b, D4a, D5a, D6a,
D6b-1 are the OPERATOR's calls, written into the manifests. Still open, per manifest OPEN_DECISIONS:
D0a tick count, legend side. D1a wheel direction/page size, do the bars scroll, title height.
D1b the gain colours. D2a what **Enter** does on the results screen now that same-seed is gone.
D2b the plot's min height, the 1024x640 squeeze, the ratio floor. D2c where the aggregate shows,
and does the history survive a profile reset. D3a name the pair in a row? D3d is `forcedAction`
ONE flag or a named cause. D3c the wording of a correct-by-chart row that reads as an accusation.
D4a the new defs, the label string. D5a auto-advance vs a key under autoplay. D5b the value set,
does it persist, is it shown only in a tournament. D5c clamp vs refuse, and is this 0.7 at all.
D6b-2 does the count auto-reveal at the shoe's end (left blank). D6c does the shoe PAUSE while the
quiz box is open, is the quiz on by default, is a streak scored. D6d where the modifier's toggle
lives, is the prompt scored, does that stat persist. D6e the deck range, mid-shoe restart vs next
shoe, how the per-session seed is minted. D7b "H" at a round's end, "R" at the shoe's end.
D8a the follow-up list and the box rule. D8b each axis's unit, are Hands/Overview graphs at all.
GROUPS 3-4 (19 questions: tick counts, the Lab plot's min height, the gain colours, the challenge
list, the axis units) are UNANSWERED. D9a is CLOSED -- dropped from 0.7 on 2026-11-28; the operator
resets by hand (`.summaries/0.7/PHASE_LEDGER.md`), so its questions are moot for this phase.

## HOW TO LAUNCH (measured 2026-11-28)
`hetero/bin/hetero_launch07.sh --check` runs the six gates and the dry-run and launches nothing;
`--go A` = files 1-9 (D0a D0b D1a D1b D2a D2b D2c D3a D3b = ORDER 1-9), `--go B` = files 10-17
(D3c D3d D4a D4b D5a D5b D5c D6a = ORDER 10,11,12,13,14,15,16,26), `--go C` = files 18-26
(D6b D6c D6d D6e D7a D7b D7c D8a D8b = ORDER 17..25). The slice is by FILENAME; the harness
re-sorts each phase by ORDER (`hetero_phase.py:500`), so D4b runs on night B after D4a, and
D6b runs on night C. Overridable env:
`ITEM_TIMEOUT=13500 TOTAL_BUDGET=259200`. The wall was scanned with the harness's OWN model
(`hetero_overnight.funding_warnings()`, every wall 11,700-29,700 in 900 s steps, re-run on
2026-11-28 after the 9 new items landed): **12,600 is ZERO-slack on 15 of 26 rows** (the 3,600
and 5,400 legs cost the whole 11,700 s wall; gate 5 HALTED the rehearsal on
2026-11-28, exactly trap 26), and **13,500 is slack-clean for all 26 rows**. Worst 2-pass per
night: A (9) 243,000 s = **67.5 h inside 72 h**, 4.5 h spare; B (8) 216,000 s = 60.0 h;
C (9) 243,000 s = 67.5 h. ALL 26 in one night is 702,000 s = 195 h, which the cap cuts
mid-slate -- that is why 0.7 is THREE nights. The 26 legs sum to 112,200 s = 31.2 h; 2 passes =
62.3 h.
Re-measure before every launch; never shorten a leg to buy slack. Watch
`tail -f /tmp/overnight.out` · `python3 hetero/lib/hetero_overnight.py --status`; stop
`hetero/bin/hetero_stop.sh`; do not poll a live queue (trap 28).


---

# WHAT IS LEFT IN 0.7 (as of 2026-12-02, after D8a + D8b + D8c)

Suite: **860 tests, 860 passing** (851 at the start of D8a; +9 from the overlap guard, the
graph rubric and `Profits:empty:`). Tree: 19 files modified, 8 new, +959/-69.

## D8c, the counting-drill screen -- COMPLETE 2026-12-02

The vision gate's last product CRITICAL. The screen was over-subscribed: at 1600x900 the
mid-shoe panel emits NINE text lines (title, count, decks+seed, practice stack, grade,
running, ... , footer) from `countingLineYAt(i) = h*0.30 + i*34`, so the last line landed at
542, while the seat band's top was `max(PLAYER_Y, h*0.30 + 34*7 + 20)` = 528 -- a SEVEN-line
assumption -- and the dealer card was pinned ABOVE the seats
(`dealerY = bands[0].position.y - cardEdge*0.75`, src/StrategyTrainer.cpp:579), i.e. inside
the panel's band. The panel's last lines, the dealer card and its "Dealer shows -8" label,
the seat cards and the H/D/S/P/R tiles all shared one band, and the count box landed on the
seat cards.

DONE: the five coupled sources are ONE stack, `StrategyTrainer::CountingStack`
(include/StrategyTrainer.hpp, src/StrategyTrainer.cpp), solved from the world height with the
panel's line count as DATA, top-anchored, every drawn size SCALED (the screen drew fixed
24/15/16/14 pt against bands that scaled -- the root cause at the squashed sizes). The panel
clips to `visibleLines`. The count box left the seat band; the `drill_npc_prompt` switch went
to the top-right corner (x 0.80..0.86, y 0.100..0.135) because the stack fills the world to
0.99 at 900x560 and leaves no band under the tiles at the readability floor.

The guard's blind spots on that screen were closed with it: `count_box` and `prompt_box_N`
were registered DECORATIVE (no text checked against them) and `quizActive()` is false
headlessly, which made the box invisible while the vision pass kept scoring it. Acceptance
was the vision crops at 1600x900 AND 900x560, as required: **PASS, critical=0 minor=0 at
both sizes** (critical=2 before the round). Full detail: `.summaries/0.7/RESULT_D8c.md`.

Files: src/StrategyTrainer.cpp:517-615 (the draw), :828-905 (`countingScreenLines`),
:1111 (`countingBoxYAt`), :1419 (`countingLineYAt`), :1466 (`countingSeatRects`);
include/StrategyTrainer.hpp:260/:287/:292.

## Named follow-ups from the overlap guard -- ALL CLOSED (the door is EMPTY)

`overlapGuardFollowUps()` is now empty. An unnamed collision is UNRESOLVED, so a green guard
means clean, not quiet.

- `simlab:history_header` / `simlab:history_aggregate` -- CLOSED in D8c: the History screen's
  header was a 22 pt UNSCALED literal (src/GameRenderer.cpp:2305) over SCALED rows (1.2 units
  of overlap at 1024x640); it is drawn scaled now and the guard measures the scaled size.
- `rules:Double After Split` / `rules:widest_value` -- CLOSED in D8c: the rules columns'
  widths were hand-measured literals (198.5 / 273.6) stale by 1.5 / 3.4 units against the
  shipped noto advance sums (200 / 277). Now measured advances plus a margin
  (include/PresentationLayout.hpp:398-416), measured by the guard's width case so they cannot
  drift again. No test pinned the literals -- the tests compose them symbolically.
- `tournament` -- still EXCLUDED with a reason: the fractions are pinned by
  tests/test_tournament_mode.cpp:1004/:1311 and the drawn sizes are unscaled. The vision
  pass independently flags "Player name label 'Tempo' overlaps the curved 'INSURANCE' table
  text" (MINOR) on that screen, so the exclusion is a real to-do, not a formality. This is
  the ONE layout item left on the slate, and it is MINOR, not CRITICAL.
- **OPEN, named: the achievement list's description text is genuinely tiny.** The gate scored
  it MINOR ("Achievement description text is extremely small and difficult to read") and it is
  a real legibility defect, not a model artifact: `descFont = std::max(10, rowH * 0.23f)`
  (src/GameRenderer.cpp:259) floors at **10 pt**, and the challenge section's floors at 9
  (:306). Raising the floor is NOT a one-line change and was deliberately not guessed here:
  the row's own contract is `kMinRowH = 26.f` ("below this a name + description line stops
  being readable", include/PresentationLayout.hpp:231), and at 12 pt the name box (16.3) plus
  the description box (16.3) is 32.6 > 26 -- the two lines would collide. A real fix budgets
  the row: raise `kMinRowH`, re-derive the three font sizes from it, and let the guard's `ach`
  section prove the rows still clear at 1024x640 and 900x560. That is a small dedicated round,
  not a patch, and it is MINOR -- the gate's soft gate says MINOR are advisory, so it does not
  block sprint-complete.
  next stage" is the key hint "N: start the next stage" (src/Game.cpp:2604) read as the word
  "No", and the Hands tab's green empty-state line is its honest sentence, pinned by
  tests/test_stats_batching.cpp:515/:526. Two further MINORs are legibility only (dim-gray
  text on the dark backdrop, low contrast) -- advisory, not collisions.

## Gate reliability (read before running the gate again)

`DISPLAY=:97` must be pinned (inheriting `:0` screenshots the login screen and every
finding is fiction). The gate is NOISY: the same tree scored critical=1 and critical=3 on
runs minutes apart, and it scored the counting drill "clean" while the crops showed severe
overlap. Read the findings and the crops, not the number. Nav: `statistics_leaks` is ONE
Left (advanceTab wraps, src/StatsDashboard.cpp:1596); `counting_drill` is Down+Return (the
Practice chooser opens with no row selected). The Profits tab's CRITICAL in the last run was
a nav race (the shot landed on Leaks), not a regression -- the single-screen run passed.

