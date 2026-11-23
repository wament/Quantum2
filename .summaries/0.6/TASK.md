# TASK: C1a — Leaks tab world-unit layout: measured row pitch, no overlapping text
## Files in scope
- include/PresentationLayout.hpp
- src/StatsDashboard.cpp
- include/StatsDashboard.hpp
- tests/test_leak_report.cpp
- tools/visual_check/check_leak_legibility.py
- tools/visual_check/README.md
- CMakeLists.txt
- .summaries/0.6/RESULT.md  (the handoff artifact; write your evidence there, it is always allowed)
## Read first
- include/PresentationLayout.hpp lines 1-40 — the one-basis (world rect) contract this file enforces; 110-125 — `isSfmlSafeAscii`; 194-270 — `ListLayout` + `achievementListLayout`/`gameRulesLayout`, the two models to copy (derived pitch, `visibleRows`, `fits`, `kListFooterGap`); 310-343 — `rectsOverlap` / `rectInside` / `rowRect`, the overlap predicates your test will use
- src/StatsDashboard.cpp lines 1-25 — includes (this file does NOT include PresentationLayout.hpp today); 40-70 — `worldDrawSize()` / `centeredTitle()`, the world basis; 379-462 — `appendSituationLabel`, `formatLeakRows`, `leakRows`, `leakTotal`, `leakHonestyLabel`, `leakModeLabel` (the row strings you must not re-format); 470-525 — `advanceTab` + the tab bar geometry (`tabTop = h*0.16`, underline at `tabTop + textHeight + 4`) that the Leaks header currently collides with; 655-690 — the footer hint at `h - 24` (the bottom bound of the row band); 800-889 — `drawLeaksTab`, the function you are rewriting
- include/StatsDashboard.hpp lines 1-60 — the `Tab` enum (last value `Leaks`, append-only) and the pure `statsdashboard::` reader; 149-232 — the Leaks API + the `*ForTest()` accessor convention you will extend
- tests/test_leak_report.cpp whole — the file you append the tagged cases to; its fixtures (`hitSixteenVsTen`, `standOnElevenVsSix`, `regularShoeWithTheLeak`) are the rows to lay out
- tests/test_presentation_layout.cpp lines 1-60 — `worldSizes()` and the pure-geometry test shape; 126-155 — the U3 no-overlap-over-footer pattern to imitate; 274-307 — the "renderer's accessor == pure helper" single-source pattern (your milestone 3); 505-540 — the A5 precedent for a test that mirrors a draw-site fraction as a documented literal
- tools/visual_check/_TEMPLATE.py whole — the eight rules a new on-screen check obeys; read this, not four peers
- tools/visual_check/harness.py lines 14-180 — `BIN`/`DISPLAY`/`seed_profile()`/`layout()`/`row_y()`/`world_to_screen()`/`shot()`
- tools/visual_check/check_leak_report.py lines 1-30 — the check list for the same screen; 101-145 — the world-band helpers (`band_geom`, `fifth_tab_slot`, `honesty_band`, `first_row_band`, `baseline_band`); 173-215 — `seed_history()`, the fixture that puts a real priced leak on the panel (reuse it)
- tools/visual_check/check_simulation_lab.py lines 1-34 — the newest check's shape + non-vacuity block; 100-145 — `count_where` / `gold()` / `grey()` / `band()` (drawn-colour counts, not band luma — the probe that can tell a drawn row from a lit backdrop); 262-320 — how a baseline band + drift control are asserted
- tools/visual_check/README.md lines 1-30 — "writing a new one" + the run traps (one script at a time, never Escape at the menu)
- CMakeLists.txt lines 253-266 — the explicit test source list; `tests/test_leak_report.cpp` is already registered at :261, so a new test TU is not needed
- NEVER open: `src/GameRenderer.cpp` (27.6k tok), `src/Game.cpp`, `include/Game.hpp` (16.7k), `include/nlohmann/json.hpp` (~56k), `src/InputHandler.cpp`, anything under `build/`, `.summaries/0.4/CONTEXT.md`, `.summaries/0.5/*`, `tools/visual_check/README.md` beyond 1-30. Estimated read ~19,000 tokens (wc -c / 4); the cap is 25,000.
## Do exactly
1. **Write the failing test FIRST and confirm it is red.** Append to `tests/test_leak_report.cpp` Catch2 cases whose **names** start with the gate string, so `ctest -R "Leaks:legibility:"` matches them (catch_discover_tests registers by name; the existing `-R "LeakReport"` prefix convention is the model). Name them exactly:
   - `Leaks:legibility: leakLayout bands never overlap at 1280x720`
   - `Leaks:legibility: leakLayout bands never overlap at 1024x640`
   - `Leaks:legibility: row pitch is at least the font line height at every size`
   - `Leaks:legibility: an over-long row truncates with the visible marker and stays inside its band`
   - `Leaks:legibility: every string the panel draws is ASCII-safe`
   - `Leaks:legibility: the panel's geometry is leakLayout, not draw-site literals` (assert `StatsDashboard::leakLayoutForTest(n)` == `PresentationLayout::leakLayout(w,h,n)`, the single-source pattern of test_presentation_layout.cpp:274)
   Give each case the Catch2 tag `[Leaks][legibility]`. Build, run `ctest --test-dir build -R "Leaks:legibility:"`, and **record the red output in RESULT.md** — it is red because `PresentationLayout::leakLayout` does not exist, so the TU does not compile and ctest prints `No tests were found!!!`. Do not proceed until you have seen that red.
2. **Add the geometry to `include/PresentationLayout.hpp`** (milestone 2): `struct LeakPanelLayout` + `inline LeakPanelLayout leakLayout(float worldW, float worldH, int rowCount)` returning one band per string the panel owns — title, mode line, honesty label, headline total, ranked rows (a `startRowY` + `rowPitch` + `visibleRows` + `fits`, exactly the `ListLayout` shape at :199-242), and the overflow line. Every y is a fraction of `worldW`/`worldH`; **no window pixels, no `sf::RenderWindow`, no `Game&`, no font call** — a test TU must reach it headlessly.
   Measured constraints the bands must honour: the tab bar occupies `h*0.16` .. `h*0.16 + 0.035*h` (draw() :507-521) and the footer hint sits at `h - 24` (:673); the panel's row font is 15 pt, its headline 22 pt, its title 30 pt, so **`rowPitch >= kLeakRowMinPitch`** — set that constant from the 15 pt line box (≈22 world units) and assert the pitch floor at 1024x640, where the current `h*0.045` pitch and the `h*0.155`/`h*0.185`/`h*0.225` header stack collapse onto each other. Add `inline const char* leakTruncationMarker()` returning the ASCII marker `"..."` (three periods — `isSfmlSafeAscii` must accept it; a typographic ellipsis renders as tofu, see PresentationLayout.hpp:103-111) and `inline std::string truncateLeakRow(const std::string& row, float bandWidthWorld)` that cuts to the band and appends the marker.
   **POSTCHECK 1 greps this file for the token `leakLayout` — do not write that token in a comment in this file** (comments naming the symbol are fine only where the symbol itself appears on the same line as its declaration; safest: keep prose comments free of the bare token).
3. **The panel draws from `leakLayout` — one source of truth** (milestone 3): include `PresentationLayout.hpp` in `src/StatsDashboard.cpp`, and rewrite `drawLeaksTab` (:815-889) so every `setPosition` reads a band from `leakLayout(w, h, rows.size())` — delete the hand-placed `h*0.155 / 0.185 / 0.225 / 0.27 / 0.88 / 0.045` literals. Add `StatsDashboard::leakLayoutForTest(int rowCount)` in `include/StatsDashboard.hpp` next to the other Leaks `*ForTest()` accessors (:215-220), returning `PresentationLayout::leakLayout(1600.f, 900.f, rowCount)` — the accessor the single-source test calls.
4. **Truncation, not overdraw** (milestone 4): a row wider than the band is passed through `truncateLeakRow` before it reaches `sf::Text`; rows past `visibleRows` are dropped and the existing `+ N smaller leaks not shown` line keeps its own band. Do not touch `formatLeakRows` / `appendSituationLabel` / `leakRows` / `leakTotal` / `leakHonestyLabel` / `leakModeLabel` — **no leak semantics change here; C1b owns the data** (milestone 5).
5. **The on-screen check** `tools/visual_check/check_leak_legibility.py`, built from `_TEMPLATE.py` + the two peers you read: set `os.environ["BJ_BIN"] = os.path.join(REPO, "build", "Blackjack2")` **before** importing `harness` (harness.py:16 defaults to the stale preset tree — the trap `check_simulation_lab.py:44-49` names); resolve the `Statistics` row BY NAME from `V.layout("1600x900")`, click it, press Right 4 times, seed `seed_history()`-style data; probe with **drawn-colour pixel counts** (`count_where` + `grey()`/`gold()`), never band luma, and assert (a) each band carries its own string, (b) **no two bands share ink** — crop each band and require the neighbour band's ink to be 0 in the row's own slot, (c) a deliberately over-long row shows the marker, (d) all of it at **1280x800 and 900x560** (the manifest's non-1600x900 rule; measure at 1280x720/1024x640 headlessly, on-screen at the harness sizes), (e) a no-input re-capture diffs AE 0 (stability control) and the same band on the Overview tab reads 0 (drift control), (f) the developer's real profile is byte-identical. Prove it non-vacuous by stubbing `leakRows()` to `{}` and recording the red run. Add one row for the script to the README's "What each script proves" table (:61-64) — that is why README.md is in scope.
6. **Re-run the full suite**: `cmake --build build -j4 && ctest --test-dir build --output-on-failure`, then `ctest --test-dir build -N | grep -c "Test *#"` (must be >= 608), then the three feature gates: `grep -q leakLayout include/PresentationLayout.hpp`, `test -f tools/visual_check/check_leak_legibility.py`, `ctest --test-dir build -R "Leaks:legibility:" 2>&1 | tail -4 | grep -q "100% tests passed"`. Run the visual script once, alone, under `DISPLAY=:97` (Xvfb :97 is already up; the phase driver has no `VISION` key for this item, so **you** must run it).
7. **Write RESULT.md**: the row pitch in world units (the `kLeakRowMinPitch` value and the pitch `leakLayout` returns at 1600x900 / 1280x720 / 1024x640 for 1, 5 and 20 rows) and the truncation marker string, as the OPEN_DECISIONS answer, so C1d reuses them instead of inventing a second spacing rule. Include the red-run output from step 1 and the non-vacuity run from step 5.
## Acceptance
- The `Leaks:legibility:` cases went **red first** (recorded) and are green: `ctest --test-dir build -R "Leaks:legibility:" 2>&1 | tail -4` prints `100% tests passed`.
- `leakLayout` bands never overlap at **1280x720 and 1024x640** — title, mode line, honesty label, headline, ranked rows and the overflow line each own a band, and no band overlaps the tab-bar band (`h*0.16 .. h*0.16+0.035*h`) or the footer hint (`h-24`).
- Row pitch >= the font line height at every asserted size, derived from `worldW`/`worldH` — no window pixels, no absolute literals left in `drawLeaksTab`.
- The panel draws from `leakLayout` (the single-source test is green), and an un-fittable row is truncated with the visible marker, never drawn over its neighbour.
- `grep -q leakLayout include/PresentationLayout.hpp` passes; `tools/visual_check/check_leak_legibility.py` exists, runs on `:97` at a non-1600x900 size, prints PASS/FAIL, exits non-zero on any failure, and its non-vacuity red run is recorded.
- Suite >= baseline (floor 608 at `af48711`, counted by `ctest -N`, never written by you); every new string reaching `sf::Text` is ASCII; RESULT.md carries the pitch and the marker.
## Guardrails
- One item only: C1a. No C1b/C1c/C1d/C2* work, no "while I'm here" changes, no leak-semantics change (C1b owns the data).
- Gates RUN their cases: the feature gate is `ctest -R "Leaks:legibility:"` reaching `100% tests passed`; the 608 count is a FLOOR owned by the harness, not a feature gate and not a number you write.
- World units, never window pixels; assert at a size other than 1600x900.
- ASCII only into `sf::Text` (or `sf::String(U"…")`); `isSfmlSafeAscii` is the predicate.
- Append, never insert: `Tab`'s last value is `Leaks`; do not reorder, do not add an enum value.
- One engine, one RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`; `persistsProgress()` is the ONE profile predicate. This round touches no engine path.
- Never touch `~/.local/share/blackjack/saves/`; temp `$HOME` via `harness.seed_profile()`; no per-test `$HOME` guard.
- Headless-first: the geometry lives in `include/PresentationLayout.hpp` with no window type and no `Game&`; the panel draws from it. Do not paper over a presentation problem with a headless test — both halves ship.
- Register tests in `CMakeLists.txt` (the source list is explicit, not a glob); `tests/test_leak_report.cpp` is already at :261.
- A POSTCHECK that greps a file for a token: that token must not appear in a comment in that file.
- Read budget 25,000 tokens; a copy of a document is a second read of the same bytes and is billed.
- Run no harness/orchestrator command (`hetero_*.py`); cmake, ctest and the one visual script only.
## Do NOT touch
- src/ActionEV.cpp
- include/ActionEV.hpp
- src/GameRenderer.cpp
- include/Game.hpp
- src/PlayerProfile.cpp
- include/Serialization.hpp
- include/nlohmann/json.hpp
- .summaries/0.4/CONTEXT.md
- .summaries/0.5/NEXT_STEPS.md
- .summaries/0.5/LEDGER.md
## Carry over
- C1d reuses C1a's `leakLayout` pitch and the `"..."` truncation marker — record both in RESULT.md; do not let a second spacing rule appear.
- C1b owns the leak data: the "'21 vs 10, you hit and stand was right'" rows are data/strategy questions, not layout. Leave those strings alone; note in RESULT.md that the panel now renders them legibly, which is what makes C1b's investigation readable.
- The `+ N smaller leaks not shown` overflow line is presentation-only and stays; the ranking/suppression floor belong to `ActionEV::leakReportFor`.
- `tools/visual_check/harness.py:16` defaults `BIN` to the stale preset tree — every new script must set `BJ_BIN` to `build/Blackjack2` before import.
- The 0.6 manifests carry no `VISION` key, so the phase driver skips the screenshot leg; the on-screen check only runs if the coder runs it under `DISPLAY=:97`, one script at a time.
- `build/` must be re-synced after touching `CMakeLists.txt`/tests, or `ctest -N` reports a stale count (NEXT_STEPS_06 §"OPEN BEFORE ANY LEG RUNS" 1).
