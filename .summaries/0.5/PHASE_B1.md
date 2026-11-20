# PHASE B1 — `IDEAS.md` #3: Leak Report (M) — first up

Source section: `.summaries/0.5/NEXT_STEPS.md:440-490` (read it by that range only, 16.5k
tokens whole). Shared rules and the measured thresholds: `PHASE_B.md`.

**Two rounds, one commit series.** B1a is the pure module (no SFML, no `Game&`) and its
exhaustive table test. B1b is the surface: the ranked list on screen, the docs, and
`IDEAS.md` marking #3 Built. The split is the rule-7 split the source itself demands —
*"Pure module to extract (rule 7)"* — and it keeps each round's read inside budget.

**Answer the A9 decision before coding, in `RESULT.md`, not in code.** B1's open decision is
*where the report lives*: a new `AppMode` row, a `Tab::Leaks` appended to `StatsDashboard`,
or folded into `Hands`. B1a does not need the answer (the module is headless), which is why
B1a runs first. B1b must state the answer in its first milestone.

**The trap that decides the design, and it is B1a's to decide:** `recentDeviations` holds
the last ten and is **cleared at a shoe boundary** (`Game.cpp` caps it, `HandEvaluator.cpp`
clears it). A **career** leak ledger cannot be built from it — derive it from the recorded
shoes at read time. Deviations are per *play*, not per *hand* (a split hand is several), so
group by hand before summing. Doubling changes the stake: price total wagered.

```step0
ORDER: 1
ITEM: B1a
TITLE: ActionEV — the pure pricing module, table tested exhaustively
DRIVER: verify  # landed 2026-11-20 (8763a33), postchecks replayed green 4/4 that day. The driver RUNS the POSTCHECK block below and scores the result; no planner leg, no coder leg, no commit. Do NOT add STATUS: -- STATUS is tested FIRST and scores DONE without measuring.
GOAL: Add include/ActionEV.hpp and src/ActionEV.cpp: a constexpr per-action EV table indexed like the existing strategy tables, actionEV(const HandSituation&, char action, const GameRules&), leakDollars(const DeviationRecord&, const GameRules&) and leakReportFor(deviations, rules) returning a ranked std::vector<Leak> sorted by dollars with a stable tie-break. No SFML, no Game&. Register both files and the new test in CMakeLists.txt.
SCOPE:
  - include/ActionEV.hpp
  - src/ActionEV.cpp
  - tests/test_action_ev.cpp
  - CMakeLists.txt
DO_NOT_TOUCH:
  - src/Game.cpp
  - src/HandEvaluator.cpp
  - include/Game.hpp
  - src/StatsDashboard.cpp
  - include/StatsDashboard.hpp
  - src/HUD.cpp
  - src/GameRenderer.cpp
  - .summaries/0.4/IDEAS.md
  - .summaries/0.5/NEXT_STEPS.md
  - include/nlohmann/json.hpp
TIMEOUT: 4200  # per-agent leg; medium round
READ_BUDGET: include/BasicStrategy.hpp whole (2,682 chars — the table shape to copy). include/GameRecord.hpp by range: grep -n 'DeviationRecord' then +/-40 lines (the 9 fields are the input). include/GameRules.hpp whole (small). include/Constants.hpp by range only. CMakeLists.txt whole (8,986). NEVER open src/Game.cpp (19.9k), src/GameRenderer.cpp (21.2k), include/nlohmann/json.hpp (225k), IDEAS.md whole. Target: <=12k tokens read.
FIRST_RED_TEST: tests/test_action_ev.cpp, red before any of the module exists. Every cell of the EV table against a published reference set, exhaustively (a data table: enumerate, do not sample). Then four named cases: a hand-built DeviationRecord prices to an exact dollar figure; a deviation where the player got LUCKY still shows a negative EV (pin it by name -- this is the case most likely to be 'fixed' wrongly later); surrenderType == Off produces no surrender delta; two EV-equivalent actions (soft 18 vs 2) produce NO leak entry.
MILESTONES:
  - 1. The table test is red and names the missing header.
  - 2. The table compiles as constexpr and every cell passes exhaustively.
  - 3. leakDollars prices a hand-built record to an exact figure; the lucky-deviation case is green and named.
  - 4. leakReportFor ranks by dollars with a stable tie-break (two equal-dollar leaks keep input order, asserted).
  - 5. Grouping: a split hand's several plays sum to ONE hand-level leak, asserted.
  - 6. Near-zero deltas are suppressed under a named epsilon, asserted.
OPEN_DECISIONS: Answer in RESULT.md before coding: (a) the career ledger is derived from recorded shoes at read time, NOT from recentDeviations (which is capped at 10 and cleared at the boundary) -- state it and cite the two sites; (b) the suppression epsilon and why that value; (c) the exact EV reference set used, by name and edition, so a future round can re-derive it.
POSTCHECK:
  - bash -c 'test -f include/ActionEV.hpp && test -f src/ActionEV.cpp && grep -q ActionEV CMakeLists.txt && grep -q test_action_ev CMakeLists.txt && echo "module and test registered"'
  - bash -c 'grep -q tests/test_action_ev CMakeLists.txt && echo "the new test is registered in CMakeLists.txt"'
  - bash -c '! grep -rn "SFML\|Game&" include/ActionEV.hpp src/ActionEV.cpp && echo "the module is pure: no SFML, no Game&"'
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 508 at df2959d)"; test "$n" -ge 508'
DONE_WHEN: The table test went red first and is green; every cell is covered exhaustively; the four named cases (exact price, lucky-deviation negative EV, surrender-off no delta, equivalent-actions suppressed) are green by name; the split-hand grouping and the stable tie-break are asserted; the suite is at or above 508 and green; the module includes no SFML and takes no Game&. Record the proof in RESULT.md -- run no harness command.
COMMIT: feat(B1a): ActionEV pure module -- exhaustive EV table, leakDollars, ranked leakReportFor with stable tie-break
```


```step0
ORDER: 2
ITEM: B1b
TITLE: The Leak Report surface -- ranked list, honesty label, docs
DRIVER: verify  # landed 2026-11-20 (c0c57cd), postchecks replayed green 5/5 that day. The driver RUNS the POSTCHECK block below and scores the result; no planner leg, no coder leg, no commit. Do NOT add STATUS: -- STATUS is tested FIRST and scores DONE without measuring.
GOAL: Render B1a's ranked list on screen from the module's own data (one source of truth for draw and test), append the new tab/row WITHOUT renumbering anything, print the honesty label and the mode being priced, ship the on-screen check, and mark IDEAS.md #3 Built in place.
SCOPE:
  - include/StatsDashboard.hpp
  - src/StatsDashboard.cpp
  - tests/test_leak_report.cpp
  - tools/visual_check/check_leak_report.py
  - CMakeLists.txt
  - .summaries/0.4/IDEAS.md
  - .summaries/0.5/NEXT_STEPS.md
DO_NOT_TOUCH:
  - include/ActionEV.hpp
  - src/ActionEV.cpp
  - tests/test_action_ev.cpp
  - include/HistoryBrowser.hpp
  - src/Replay.cpp
  - src/ReplayView.cpp
  - src/GameRenderer.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.4/first_handoff.md
  - .summaries/0.4/LEDGER.md
TIMEOUT: 4200  # per-agent leg; medium round
READ_BUDGET: include/StatsDashboard.hpp whole (small -- the Tab enum and the label table). src/StatsDashboard.cpp by range: grep -n 'worldDrawSize|Tab::|labelFor' then +/-40 lines around each (6.9k whole). tools/visual_check/harness.py by range (its layout() reader and the letterbox crop). tools/visual_check/README.md by range ONLY (4.9k). Strike NEXT_STEPS.md B1 by range 440-490. Mark IDEAS.md #3 by range: grep -n '^### 3' .summaries/0.4/IDEAS.md then +/-60 lines. NEVER open IDEAS.md whole (33.7k), NEXT_STEPS.md whole (16.5k), src/GameRenderer.cpp (21.2k), include/nlohmann/json.hpp. Target: <=15k tokens read.
FIRST_RED_TEST: tests/test_leak_report.cpp, red first: the panel's row list is built by the SAME call the renderer uses, and the strings pass isSfmlSafeAscii. Assert the honesty label string is present in the panel's own data (not a tooltip), and that the mode being priced is named in the panel.
MILESTONES:
  - 1. State the A9 answer in RESULT.md: where the report lives, and which of the two `Tab` meanings you are using -- `StatsDashboard::Tab` (the tab enum) is NOT the history-browser source switch, which is `enum class Source` in include/HistoryBrowser.hpp cycled by the Tab KEY in src/Replay.cpp. Name the one you mean.
  - 2. Append, never insert: Tab's numeric order drives the tab cycle and the label table, so the new entry is last and every existing index is unchanged.
  - 3. The rows render from leakReportFor() -- no second computation.
  - 4. The on-screen check resolves rows BY NAME from --print-layout=1600x900 (11 rows today, `main 5 StrategyTrainer y=420.00`), never by index or hard-coded pixel.
  - 5. Mark IDEAS.md #3 Built in place: what shipped, what was deliberately not built, what the feature made cheap next.
OPEN_DECISIONS: The A9 location answer (milestone 1) is the decision; record it before editing. Do NOT answer #12 (deferred with the postponed #10).
POSTCHECK:
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 508 at df2959d, B1a adds more)"; test "$n" -ge 508'
  - bash -c 'grep -rn "approximate, count ignored" src/StatsDashboard.cpp include/StatsDashboard.hpp && echo "the honesty label is in the panel"'
  - bash -c '! grep -rn "Drill these" src include tools && echo "the Drill-these seam was NOT built early (it belongs to B5)"'
  - bash -c 'grep -n "Built" .summaries/0.4/IDEAS.md | grep -qi "leak" && echo "IDEAS.md marks #3 Built"'
  - bash -c 'git diff --quiet -- .summaries/0.4/CONTEXT.md .summaries/0.4/first_handoff.md .summaries/0.4/LEDGER.md && echo "history files byte-identical"'
DONE_WHEN: The suite is green at or above 508 and clean at -j4 and -j8; the 10x soak is clean; the profile md5 is unmoved; a clean configure into a fresh directory exits 0; the new strings pass isSfmlSafeAscii; the on-screen check runs on :97 and resolves rows by name; the A9 answer is recorded in RESULT.md; IDEAS.md marks #3 Built with the three-part note. Record the proof in RESULT.md -- run no harness command.
COMMIT: feat(B1b): Leak Report surface -- ranked list from ActionEV, honesty label, on-screen check, IDEAS.md #3 Built
```

**Deliberately not built in B1:** the **Drill these** button. It feeds #8's Practice Tool,
which is B5, later in the slate. Record it as the seam; postcheck 3 asserts it is absent.
