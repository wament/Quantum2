# NEXT_STEPS 0.6 -- INDEX ONLY. Do not restate the manifests; read the file named per item.

## WHAT EXISTS
| item | surface | manifest | order | status |
|---|---|---|---|---|
| C1a | Leaks tab legibility | `.summaries/0.6/PHASE_C1a.md` | 1 | scheduled |
| C1b | leak data "'21 vs 10'" INVESTIGATION | `.summaries/0.6/PHASE_C1b.md` | 2 | scheduled |
| C1c | Progress-tab meaning INVESTIGATION | `.summaries/0.6/PHASE_C1c.md` | 3 | scheduled |
| C1d | Profits smoothing / Hands rework / Overview | `.summaries/0.6/PHASE_C1d.md` | 4 | scheduled |
| C2a | Sim Lab results layout + Enter re-run | `.summaries/0.6/PHASE_C2a.md` | 5 | scheduled |
| C2b | Achievements room + in-screen switcher | `.summaries/0.6/PHASE_C2b.md` | 6 | scheduled |
| C2c | Custom rules centring | `.summaries/0.6/PHASE_C2c.md` | 7 | scheduled |
| C3a | share-code: 2 copies + paste button | `.summaries/0.6/PHASE_C3a.md` | 8 | scheduled |
| C3b | replay deal-animation sync | `.summaries/0.6/PHASE_C3b.md` | 9 | scheduled |
| C4a | counting-drill availability INVESTIGATION | `.summaries/0.6/PHASE_C4a.md` | 10 | scheduled |
| C4b | tournament stage progression | `.summaries/0.6/PHASE_C4b.md` | 11 | scheduled |

Phase C1 was split into C1a..C1d to stay under the 8,000 B per-file cap. One item per file, so a
manifest is opened without paying for three unrelated items.

## SOURCE OF TRUTH
- Operator's words: `.summaries/0.6/critiques.MD` (3,079 B, ~770 tok) -- read whole. Line refs are
  in every manifest header.
- Format exemplar: `.summaries/0.5/PHASE_B4.md`. Manifest keys: `hetero/bin/hetero_README.md`
  (framework guide: `hetero/bin/README.md`).
- OPEN, DO NOT OPEN: `.summaries/0.4/CONTEXT.md` exceeds the coder window (HTTP 400) -- every
  manifest lists it under DO_NOT_TOUCH. Also closed: `.summaries/0.4/IDEAS.md`,
  `.summaries/0.5/NEXT_STEPS.md`, `.summaries/0.5/LEDGER.md`, anything under `build/`.
- No 0.6 LEDGER.md exists by design. Evidence lands in each item's RESULT.md.

## OPEN BEFORE ANY LEG RUNS
1. `build/` must be configured and SYNCED so the `-R "<tag>"` gates can run. A gate whose tag
   matches nothing is RED, not green. `ctest --test-dir build -N` reads what the build dir
   DISCOVERED, so a stale build dir reports a stale count (measured 2026-11-22: the build dir
   said 612 while the mainline tree has 608, left over from the `wip/B4b-simulator` build).
   `hetero/lib/hetero_phase.py` re-syncs the build in every item's preflight; a manual replay does not.
2. The suite floor is `-ge 608`, measured by the harness at `af48711`, and it is a FLOOR, not
   the feature gate: it counts tests. The gate that RUNS the cases is each manifest's
   `ctest --test-dir build -R "<tag>"` check (trap 32). The floor is deliberately NOT a number
   the coder writes into RESULT.md -- a coder that picks its own floor has no floor, and the
   first draft's `sed ... RESULT.md` named a repo-root path that does not exist, which made
   every 0.6 item's gate impossible to turn green.
3. The three investigations (C1b, C1c, C4a) print evidence into RESULT.md; the planner did NOT
   settle them. Their verdict lines are `VERDICT:` (C1b), `PROGRESS-MEANING:` (C1c), `GATE:` (C4a),
   `STAGE-GATE:` (C4b).

## WHERE THE SUSPECTS LIVE (pointers, not conclusions)
- Leaks rows: `src/StatsDashboard.cpp:382,414,815`; leak math `src/ActionEV.cpp` (5,272 B).
- Progress tab: `src/StatsDashboard.cpp:685` (drawProgressTab), two-axis contract
  `include/StatsDashboard.hpp:62`. Tab's last enum value is `Leaks`
  (`include/StatsDashboard.hpp:53-60`) -- append only.
- Sim Lab rows/band: `src/SimLabSurface.cpp:168-169`; input `src/InputHandler.cpp:240,264`.
- Achievements/challenges: `src/GameRenderer.cpp:180,256-281` (the 13 px floor at :271);
  layout models `include/PresentationLayout.hpp:214,247`.
- Share code: `include/ShoeShare.hpp` (paste-safety contract :14-15), `include/ShoeCode.hpp:11-15`
  (the code is NOT a seed dump), screen text `src/GameRenderer.cpp:1954,1965`.
- Replay animation: `src/ReplayView.cpp:217,261` (`tween.elapsed = replayClock() - revealAt`),
  clock `include/Replay.hpp:209`.
- Counting drill: the B5a stub returns after drawing the arrival line at `src/StrategyTrainer.cpp:279-284`;
  string `include/PracticeChooser.hpp:171`; the landed drill is `src/DrillScorer.cpp` (7,173 B).
- Tournament: pure machine green at `tests/test_tournament_mode.cpp:69-78`; the seam is
  `src/Game.cpp:2244,2250,2264`; manual input path `src/InputHandler.cpp:740,781`.

## SIZE DISCIPLINE (0.6's setup rule)
- Every PHASE_C*.md is under 8,000 B. This index is under 8,000 B. No other 0.6 file is created.
- Coder window 131,072 tok (~126,241 usable). Every manifest names each readable file with its
  measured size in tokens (wc -c / 4) and says WHOLE or BY RANGE; each caps its estimated read
  under ~19k tok and names the files that must NEVER be opened
  (`src/GameRenderer.cpp` 27,599 tok, `src/Game.cpp` 26,752, `src/InputHandler.cpp` 17,697,
  `include/Game.hpp` 16,703, `include/nlohmann/json.hpp` ~56k).
- A copy of a document is a SECOND read of the same bytes and is billed.

## GATE RULES CARRIED BY EVERY MANIFEST
- Rule 0: each POSTCHECK carries a `# RED TODAY:` comment naming the current red state.
- Gates RUN cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`.
- No point-in-time claim as a tree assertion: `git cat-file -e <sha>:<path>`, never `! test -f` (trap 31).
- A POSTCHECK that greps a file for a token is named in MILESTONES, so the token is not written in
  a comment in that file.
- Append, never insert: Tab / AppMode / MenuOption, bounded by the LAST value.
- One engine, one RNG: headless `Game(true)`, `Deck::shuffleWithSeed`, `persistsProgress()` as the
  ONE profile predicate.
- World units, never window pixels: legibility asserted at 1280x720 and 1024x640, not 1600x900.
- ASCII into sf::Text. Never `~/.local/share/blackjack/saves/`. No per-test $HOME guard.

## OPERATOR CHOICES LEFT OPEN (in OPEN_DECISIONS, not decided here)
- C1c: label the Progress graphs, or remove them.
- C2b: which key switches Achievements/Challenges, and how large "larger text" is.
- C3a: the seed-only string's format and the two copy bindings.
- C3b: behaviour of a jump that lands mid-hand.
- C4a: which sub-drill is reachable first; whether the Reko/Hi-Lo picker shows at selection.
- C4b: auto-advance at the shoe end, or a visible key -- and which key.
- C1b: if the recording path is at fault, the schema fix is its own item.

## HOW TO LAUNCH (measured 2026-11-23)
`hetero/bin/hetero_launch06.sh --check` runs the five gates and the dry-run, launching nothing.
`--go` launches under `systemd-inhibit` with `--cascade --retry-passes 1 --xvfb`.
Defaults live in the script as overridable env: `ITEM_TIMEOUT=13500 TOTAL_BUDGET=259200`.

**Why 13,500 s and not a bigger number.** Gate slack is a sawtooth: `rounds_fundable =
(wall-900-leg)//leg`, cost `(1+rounds)*leg+900`, so a bigger wall funds more legs and
re-consumes itself. **8 dispatch rows** x 2 passes (re-measured 2026-11-24 after C3a landed
at `11d6bea` and became a verify row — this line rots the day an item lands, so re-measure
it): at 19,800 s that is 88 h, so a 72 h cap cuts off late items; at 14,400 the 4,200 s rows
cost the whole 13,500 s wall, slack 0 (the queue prints `WILL RUN WITH NO GATE SLACK`); at
**13,500** every row keeps >=900 s slack and 8x2 = 216,000 s = **60 h inside 72 h**, 12 h
spare. The dispatch rows' `TIMEOUT`s sum to 48,600 s = 13.5 h of leg time; 2 passes = 27 h.
Control **(at)** locks this: a fatter `TIMEOUT` slate is rejected. Real gate measured
**166 s for 635 tests, 100% passed** (`ctest -j8 -E Bench`, 2026-11-24) on an incremental
tree; a from-scratch `-j8` build is ~10 min, so the 900 s reserve is honest for the normal
case and tight on a clean build. Never shorten a leg to buy slack.

Watch: `tail -f /tmp/overnight.out` · `python3 hetero/lib/hetero_overnight.py --status`.
Stop: `hetero/bin/hetero_stop.sh`. Do not poll a live queue (trap 28).
