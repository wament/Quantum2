# PHASE D1b -- Progress tab: make the gains visible (critiques.md:8)

PHASE: D1b. GOAL: on the Progress tab a rising bankroll reads as a rise. The red shading stops dominating and the positive direction gets its own visible encoding. DEPENDS_ON: D0a. Exemplar: `.summaries/0.5/PHASE_B4.md`.
THE GROUND TRUTH: `StatsDashboard::drawProgressTab` is `src/StatsDashboard.cpp:1309`. The ONLY shaded region is the drawdown band, drawn `chart::drawdownBands(career, topFrame, sf::Color(120, 40, 40, 120))` at `:1388` -- a dark red fill spanning the running peak down to the curve. The rise itself is a single 1-px gold polyline at `:1393` (`sf::Color(255, 215, 0)`), plus gold/amber bucket strokes at `:1399-1400` and a cyan live-shoe curve at `:1446`. So the panel shades losses and strokes gains: exactly the asymmetry the operator reports. There is no positive-area fill, no fill under the curve, and no legend naming which stroke is which.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. Never count tests as the gate.
- Point-in-time claims are `git cat-file -e <sha>:<path>`, NEVER `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4; coder window 131,072 tok (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: `Tab`'s last value is `Leaks` (`include/StatsDashboard.hpp:59-66`) -- append only, no new tab. `chart::` gains free functions at the end of the header; existing signatures keep their bytes.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`. A session that must not touch the profile uses the ONE predicate `persistsProgress()`.
- WORLD UNITS, never window pixels: legibility asserted at 1280x720 and 1024x640, not 1600x900. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No $HOME guard per test.
- A POSTCHECK that greps a file for a token: that token must NOT be written in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (measured by the harness at c815905, 2026-11-28). The floor is the harness's, NOT a number the coder writes. The floor COUNTS tests; the `-R "<tag>"` check is what RUNS them (trap 32).

```step0
ORDER: 3
ITEM: D1b
TITLE: Progress tab -- give the gains an encoding as visible as the losses
GOAL: The panel shades drawdown (a dark red band from the running peak down to the curve) and strokes the rise as one thin gold line, so a rising account reads flat and a falling one reads loud. Give the positive direction its own encoding -- a fill under the curve, a distinct gain band, or a two-tone curve split at the start bankroll -- and add the legend that names every series and band on the panel. Keep the drawdown shading honest: shading must mean drawdown, not "everything red".
SCOPE:
  - src/StatsDashboard.cpp
  - include/StatsDashboard.hpp
  - include/ChartPrimitives.hpp
  - src/ChartPrimitives.cpp
  - tests/test_progress_tab.cpp
  - tools/visual_check/check_progress_legibility.py
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D1b.md
DO_NOT_TOUCH:
  - src/GameRenderer.cpp
  - src/Game.cpp
  - src/InputHandler.cpp
  - src/SimLabSurface.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 4200  # medium round: pure band geometry + panel + visual check
READ_BUDGET: include/ChartPrimitives.hpp whole (1,924) -- D0a's surface plus the existing band helper. src/ChartPrimitives.cpp whole (1,287). src/StatsDashboard.cpp BY RANGE ONLY (file 20,046 tok): grep -n 'drawProgressTab|drawdownBands|polyline|bucketExtremes|progressLiveLabel' then +/-45, four times ~= 1,800 tok (anchors :1309 :1351 :1388 :1393 :1399 :1427 :1446). include/StatsDashboard.hpp BY RANGE ONLY (file 6,041 tok): grep -n 'ProgressData|progressSource|progressLive' then +/-30, twice ~= 700 tok. tools/visual_check/check_progress_legibility.py BY RANGE ONLY (file 4,398 tok): grep -n 'def main|assert|1600' then +/-20, twice ~= 500 tok. tests/test_progress_tab.cpp BY RANGE ONLY (file 6,015 tok): grep -n 'TEST_CASE' then +/-15, twice ~= 900 tok. NEVER open src/GameRenderer.cpp (28,825), src/Game.cpp (27,522), src/InputHandler.cpp (20,641), include/nlohmann/json.hpp (~229,993 tok -- BIGGER THAN THE CODER'S WHOLE WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl. Estimated read 7,111 tok.
FIRST_RED_TEST: tests/test_progress_tab.cpp, red first, tagged `Progress:color:`. Assert on PURE geometry, no window: (a) a helper returns a gain band for a series that rises -- a monotonically rising series yields a non-empty gain region with positive area, and a monotonically falling series yields an EMPTY gain region (so the two directions are genuinely different encodings, not one red wash); (b) the drawdown band stays non-empty for the falling series and empty for the rising one; (c) the legend list names every series and band the panel draws, and its entries are >= the count of distinct colours the panel emits -- a colour with no legend entry is the defect; (d) gain and loss encodings differ in hue by a stated margin, not only in luminance. Print the two areas and the legend list into .summaries/0.7/RESULT_D1b.md when (a) is red.
MILESTONES:
  - 1. The test is red and prints the gain area as 0 for a rising series.
  - 2. .summaries/0.7/RESULT_D1b.md carries a `COLOR-CONTRACT:` line naming the gain encoding, the loss encoding, and the hue margin asserted.
  - 3. The drawdown band's meaning is unchanged: it is peak-to-trough, not "all the red".
  - 4. The legend resolves BY NAME from `--print-layout`.
  - 5. POSTCHECK 1 greps ChartPrimitives.hpp for `gainBands`: do not write that token in a comment there.
OPEN_DECISIONS: Record in RESULT_D1b.md the encoding chosen (fill under curve / two-tone by start bankroll / separate band) and both colours in RGB with the colour-blind rationale. The operator asked for "better coloring", not a palette; do not decide it silently.
POSTCHECK:
  # RED TODAY: ChartPrimitives.hpp declares no gain band (grep -n gainBands include/ChartPrimitives.hpp is empty)
  - bash -c 'grep -q gainBands include/ChartPrimitives.hpp && echo "the gain band is a pure, testable symbol"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Progress:color:" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the gain/loss encoding cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Progress:color:" tests/test_progress_tab.cpp && echo "the cases are tagged and named"'
  # RED TODAY: RESULT.md carries no COLOR-CONTRACT: line
  - bash -c 'grep -q "^COLOR-CONTRACT:" RESULT.md && echo "the encoding and palette are on the record"'
  # FLOOR, NOT THE FEATURE GATE: it counts tests and is green at baseline by design (trap 32); the feature gate is the `-R "<tag>"` check above, which RUNS the cases. The floor is the harness's, measured at c815905, never written by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the zero gain area, and are green; a rising series yields a positive gain region and a falling one yields none; the drawdown band is unchanged; every colour the panel emits has a legend entry; gain and loss encodings differ in hue by the stated margin at 1280x720 and 1024x640; suite >= floor. Write the report at `.summaries/0.7/RESULT_D1b.md` -- the harness folds it into root RESULT.md before the postchecks. Do NOT rewrite root RESULT.md: a round that rewrites it erases its predecessors (0.6: C4a destroyed C2a's and C3b's).
COMMIT: fix(D1b): Progress tab encodes gains as visibly as drawdown, with a legend
```

