# NEXT_STEPS 0.7 -- INDEX ONLY. Do not restate the manifests; read the file named per item.

## WHAT EXISTS
| item | surface | manifest | order | night | status |
|---|---|---|---|---|---|
| D0a | chart:: axis/tick/axis-label/legend furniture | `.summaries/0.7/PHASE_D0a.md` | 1 | A | scheduled |
| D1a | Profits tab: scroll, rescale to the window, label the graph | `.summaries/0.7/PHASE_D1a.md` | 2 | A | scheduled |
| D1b | Progress tab: colour the positive swings | `.summaries/0.7/PHASE_D1b.md` | 3 | A | scheduled |
| D2a | Sim Lab: a NEW seed per re-run; the printed seed stays repeatable | `.summaries/0.7/PHASE_D2a.md` | 4 | A | scheduled |
| D2b | Sim Lab: plot gets real height; labels stop stacking | `.summaries/0.7/PHASE_D2b.md` | 5 | A | scheduled |
| D3a | Leak rows that describe an impossible hand | `.summaries/0.7/PHASE_D3a.md` | 6 | A | scheduled |
| D3b | Leak rows: which sessions may write, every writer named | `.summaries/0.7/PHASE_D3b.md` | 7 | A | scheduled |
| D4a | Menu reads "Achievements & Challenges"; easier challenges | `.summaries/0.7/PHASE_D4a.md` | 8 | A | scheduled |
| D5a | Tournament: the next stage at EVERY speed, AutoPlay included | `.summaries/0.7/PHASE_D5a.md` | 9 | A | scheduled |
| D6a | Counting drill: a live table, 3 NPC seats on basic strategy | `.summaries/0.7/PHASE_D6a.md` | 10 | B | scheduled |
| D6b | Counting drill: count hidden behind a reveal key, 3 own speeds | `.summaries/0.7/PHASE_D6b.md` | 11 | B | scheduled |
| D7a | Replay: animate EXACTLY one card per step | `.summaries/0.7/PHASE_D7a.md` | 12 | B | scheduled |
| D7b | Replay: "H" walks player by player; "R" lands at a round's start | `.summaries/0.7/PHASE_D7b.md` | 13 | B | scheduled |
| D7c | Replay: the Analysis panel's text stops overlapping | `.summaries/0.7/PHASE_D7c.md` | 14 | B | scheduled |
| D8a | Full text-overlap audit + a layout guard | `.summaries/0.7/PHASE_D8a.md` | 15 | B | scheduled |
| D8b | Full graph audit against the five-point rubric | `.summaries/0.7/PHASE_D8b.md` | 16 | B | scheduled |
| D9a | Full data reset: archive the profile, prove the graphs refill | `.summaries/0.7/PARKED_D9a.md` | — | — | **DROPPED 2026-11-28: operator resets by hand** |

The A/B split is a BUDGET split, not a dependency split: 9 items x 2 passes x 13,500 s =
67.5 h inside the 72 h cap; 16 items are 120 h and the cap cuts the late ones off mid-night.
Every dependency points backward, so phase A is self-contained and phase B starts on a
tree where A landed.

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
D0a tick count, legend side. D1a wheel/page, do the bars scroll, title height. D2a the repeat
key, how a new seed is minted. D2b the plot's min height, the 1024x640 squeeze. D3a name the
pair? a schema fix is its OWN item. D4a the new defs and the label string. D5a auto-advance vs a
key under autoplay. D6a a 4th human seat, what ends a shoe. D6b the reveal key, the 3 speed names.
D7b "H" at a round's end, "R" at the shoe's end. D8a the follow-up list and the box rule. D8b each
axis's unit, are Hands/Overview graphs at all. D9a is CLOSED -- dropped from 0.7 on 2026-11-28, the
operator resets by hand (`.summaries/0.7/PHASE_LEDGER.md`), so its trigger/scope/archive/confirm
questions are moot for this phase.

## HOW TO LAUNCH (measured 2026-11-28)
`hetero/bin/hetero_launch07.sh --check` runs the five gates and the dry-run and launches nothing;
`--go A` = items 1-9, `--go B` = 10-16. Overridable env: `ITEM_TIMEOUT=13500 TOTAL_BUDGET=259200`.
The wall was scanned with the harness's OWN model (`hetero_overnight.funding_warnings()`, every
wall 11,700-29,700 in 900 s steps): **12,600 is ZERO-slack** for this leg mix (the 3,600 and 5,400
legs cost the whole 11,700 s wall -- gate 4 HALTED the rehearsal on 2026-11-28, exactly trap 26),
and **13,500 is slack-clean for all 16 rows**. Phase A = 9 x 2 passes x 13,500 = 243,000 s =
**67.5 h inside 72 h**; phase B = 7 items = 189,000 s = 52.5 h. ALL 16 in one night is 432,000 s =
120 h worst case, which the cap cuts mid-slate -- that is why 0.7 is two nights. The 16 legs sum to
70,800 s = 19.7 h.
Re-measure before every launch; never shorten a leg to buy slack. Watch
`tail -f /tmp/overnight.out` · `python3 hetero/lib/hetero_overnight.py --status`; stop
`hetero/bin/hetero_stop.sh`; do not poll a live queue (trap 28).

