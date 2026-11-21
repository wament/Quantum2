# TASK: B5a — rename the trainer's menu row to "Practice Tool" (one string) and add the Counting | Basic Strategy chooser as a state inside the tool's machine

## Files in scope
- `src/GameRenderer.cpp`
- `include/StrategyTrainer.hpp`
- `src/StrategyTrainer.cpp`
- `include/PracticeChooser.hpp`
- `src/InputHandler.cpp`
- `tests/test_practice_chooser.cpp`
- `CMakeLists.txt`
- `tools/visual_check/`
- `.summaries/0.4/IDEAS.md`
- `.summaries/0.5/NEXT_STEPS.md`
- `.summaries/0.5/RESULT.md`

Scope changes from the block, deliberate, and both belong in `RESULT.md` §1:
- **Added** `src/InputHandler.cpp` — the menu row's activation (`case MenuOption::StrategyTrainer:` in `activateMainMenuOption()`) calls `game.startTrainerSession()` **immediately**, which is exactly the call the chooser must sit in front of. The idea's "the chooser must not start a session" is unimplementable without this file. `InputHandler` is a `friend of Game` and `src/InputHandler.cpp` already includes `StrategyTrainer.hpp`, so the null-guard + `openChooser()` can be written there with **zero** changes to `include/Game.hpp` / `src/Game.cpp` (both are in `## Do NOT touch`).
- **Added** `include/PracticeChooser.hpp` — the idea's implementation sketch names a **pure** chooser module (branch enum, transition function, label strings, ASCII guard) for the same reason `ModeStatsLabels.hpp` / `HistoryBrowser.hpp` / `LayoutDump.hpp` exist. Make it **header-only inline** (like those three) so `CMakeLists.txt` gains only the test TU, not a new source. No SFML type, no `Game&` in it.
- **Kept** `tools/visual_check/` as a **directory** entry (open-ended, satisfied by any matching edit, never demanded by name). Measured at `37633b4`: `grep -rn -i "practice\|trainer\|basic strategy" tools/visual_check --include=*.py --include=*.md` returns **zero** comments naming this row — the only row-label comments in the tree are in `retired/README.md` / `retired/check_menu.py` and they name **Achievements / Tournament / Play Game**, not the trainer. So milestone 5 is a **proven no-op**: run the grep, paste its output in `RESULT.md`, and change nothing. Do **not** declare `tools/visual_check/README.md` as a literal file — a declared literal that is never changed fails `scope_complete`.
- **Dropped** nothing else. Every remaining declared file is written by this round.

## Read first
- `.summaries/0.5/ideas/08-practice-tool-counting-or-basic-strategy.md` lines 9-92 — the flow, the experience, and the two design-detail bullets that decide this round: "the chooser is a state, not a new `AppMode`" and "the chooser must not start a session"
- `.summaries/0.5/ideas/_rules.md` lines 1-80 — the eight rules every change inherits (ASCII, world units, `persistsProgress()`, extract-the-helper-then-test-it)
- `include/StrategyTrainer.hpp` lines 1-131 — whole, small: the machine you are adding a state to, its `*ForTest()` accessor convention, `buttonActions()`/`buttonRects()`/`buttonIndexAt()`
- `src/StrategyTrainer.cpp` lines 61-135 — `startSessionWith()` (the only place the shoe is built) and `submitAction()`'s `!active || complete` guard
- `src/StrategyTrainer.cpp` lines 183-215 — `update()` (returns while `!active`) and `draw()`'s head, including the on-screen title `"STRATEGY TRAINER"`
- `src/StrategyTrainer.cpp` lines 300-343 — `buttonRects()`/`buttonIndexAt()`: the size-parameterised geometry pattern the chooser's two rows copy
- `src/GameRenderer.cpp` lines 95-105 — `table[AppMode::StrategyTrainer]`: the one render row (purple backdrop → `trainer->draw`); the chooser is drawn by the tool, so this row does not move
- `src/GameRenderer.cpp` lines 1597-1700 — `drawMainMenu()` and the menu-label switch: **the one string**, `label = "Practice Basic Strategy";` at 1668
- `include/GameRenderer.hpp` lines 14-45 — `mainMenuItems()` (`{MenuOption::StrategyTrainer, 420.f}`) and `mainMenuRowYAt()`'s world-unit scaling: the row must not move
- `include/LayoutDump.hpp` lines 30-55 — `menuOptionName()`: the dump key is the enum name, never the label (read-only; it is in `## Do NOT touch`)
- `include/Game.hpp` lines 9-60 — `enum class AppMode` (15 enumerators) and `enum class MenuOption`: **read to confirm, write nothing**
- `src/InputHandler.cpp` lines 26-135 — `returnToMainMenu()` (the shared Escape path) and `activateMainMenuOption()`'s `case MenuOption::StrategyTrainer:` (the call the chooser must precede)
- `src/InputHandler.cpp` lines 276-412 — `processEvents()`'s mode switch, `processTrainerEvents()` (H/S/D/P/R + Enter/Space + Escape), and `processReplayForkEvents()`'s **consume-and-return** comment: the pattern that stops one click choosing a branch AND acting inside it
- `include/InputHandler.hpp` lines 1-90 — the public per-mode handler declarations (`processTrainerEvents` is already public, so no new declaration is needed)
- `tests/test_strategy_trainer.cpp` lines 1-40 and 125-160 — the file's conventions, and the `sessionActiveForTest()` assertions that **must stay green** (so `startSession()` semantics cannot change)
- `tests/test_input_return_to_main_menu.cpp` lines 1-90 — the `escapeEvent()` recipe (SFML 3 tagged subtype) and `IsolatedHome`, both of which the chooser's Escape test copies
- `tests/test_support.hpp` lines 1-40 — `IsolatedHome` and the headless `Game(true)` recipe
- `tests/test_support/DeterministicShoe.hpp` lines 240-261 — `pinTrainer()`, the pinned-shoe seam for any case that reads the deal order
- `CMakeLists.txt` lines 144-250 — `add_executable(Blackjack2Tests …)`: the **explicit** test source list (no glob); an unregistered TU is not built
- `include/PresentationLayout.hpp` lines 105-125 — `isSfmlSafeAscii()`, the predicate the chooser-label test asserts
- `tools/visual_check/README.md` lines 1-30 — the run block and the one-script-at-a-time rule (no new script this round)
- `tools/visual_check/retired/README.md` lines 1-25 — the row-label comments and the "resolve rows by NAME, never by literal" rule (read to prove the grep is empty)
- `.summaries/0.5/NEXT_STEPS.md` lines 671-728 — the B5 section: strike **B5a only**, record what shipped and what was deliberately not built
- `.summaries/0.4/IDEAS.md` lines 50-56, 1125-1140, 1205-1220, 1255-1266 — the #8 table row, the status line to mark **Built (B5a)** in place, the implementation sketch, and the open questions to answer
- `.summaries/0.4/IDEAS.md` is 143k — **range-read only, never whole.** Same for `src/GameRenderer.cpp` (86.8k), `src/Game.cpp`, `include/Game.hpp` (55.2k), `src/InputHandler.cpp` (54.7k), `include/nlohmann/json.hpp` (225k), `.summaries/0.4/CONTEXT.md` (302k, planner-only)

Target: **≤ 25,000 tokens** of ranged reading (the list above measures ≈19.5k).

## Do exactly
0. **Measure before writing anything.** `git rev-parse --short HEAD`, `ctest --test-dir build -N | tail -1`, `grep -rn "Practice Basic Strategy" src include tools tests`, `sed -n "/enum class AppMode/,/};/p" include/Game.hpp | grep -cE "^ +[A-Z][A-Za-z]+,?$"`, `./build/Blackjack2 --print-layout=1600x900 | sed -n '6p'`, `md5sum ~/.local/share/blackjack/saves/player_profile.json`. Measured at plan time (HEAD `37633b4`): suite **546** (the block's floor is 508 — use the real number, never the floor, as your starting count), old label **exactly 1** hit (`src/GameRenderer.cpp:1668`), **0** hits for `"Practice Tool"` in `src`/`include`/`tools`/`tests`, AppMode **15** enumerators, row 5 = `main 5 StrategyTrainer 420.00`, profile md5 `ac722a6ae5db5ebbde28fac94239fb09`. Report these in `RESULT.md` **before** any code.
1. **Write the failing test FIRST and confirm it is red.** Create `tests/test_practice_chooser.cpp` with these seven `TEST_CASE` names, exactly:
   - `Practice Tool chooser: entry lands on the chooser, no branch chosen, no shoe dealt`
   - `Practice Tool chooser: choosing Basic Strategy starts exactly one session and leaves the chooser`
   - `Practice Tool chooser: choosing Counting records the branch and deals no shoe (B5b owns the drill)`
   - `Practice Tool chooser: the chooser cannot be skipped — Enter on entry starts no session`
   - `Practice Tool chooser: Escape from the chooser returns to the main menu`
   - `Practice Tool chooser: one choosing event resolves one branch and nothing inside it`
   - `Practice Tool chooser: every chooser label is ASCII`
   Register the TU in `CMakeLists.txt`'s `Blackjack2Tests` list (next to `tests/test_bet_policy.cpp`). **Confirm red**: build and show the failure — it is red because `PracticeChooser::Branch`, `openChooser()`, `branchForTest()` and `chooserActiveForTest()` do not exist, so the TU does not compile. Paste the compiler output in `RESULT.md`. A test that has only ever reported green is vacuous.
2. **Change the label string in the one place.** `src/GameRenderer.cpp:1668`: `label = "Practice Basic Strategy";` → `label = "Practice Tool";`. Nothing else in that file, that switch, `mainMenuItems()`, `mainMenuRowYAt()`, `table[AppMode::StrategyTrainer]` or `menuOptionName()` moves.
3. **Add the pure chooser module** `include/PracticeChooser.hpp` (header-only, inline, **no SFML type, no `Game&`**): `enum class Branch { None, Counting, BasicStrategy }`, the transition function (entry → `None`; a choosing event → exactly one branch; never a skip), and the label strings (`"Practice Tool"`, `"Counting"`, `"Basic Strategy"`, the one-clause subtext each row carries, the Counting "arrives in B5b" line) as inline functions so the ASCII guard can reach them.
4. **Make the chooser a state inside the tool.** In `include/StrategyTrainer.hpp` + `src/StrategyTrainer.cpp`: `openChooser()` sets the branch to `None`, sets `active = false`, `complete = false`, and **does not touch `deck`**; `chooseBranch(Branch)` is the only transition out; add `branchForTest()`, `chooserActiveForTest()`, `chooserRowRects(w,h)` and `chooserIndexAt(x,y,w,h)` (copy `buttonRects`/`buttonIndexAt`'s size-parameterised shape). `draw()` draws the two rows while `chooserActiveForTest()`, and the in-tool title becomes `"PRACTICE TOOL"` with the chosen branch named under it. **`startSession()` / `startSessionWithSeedForTest()` semantics do not change** — `tests/test_strategy_trainer.cpp`, `tests/test_session_lifecycle.cpp:39-50` and `tests/test_rendering.cpp:94-111` must stay green untouched.
5. **Gate the session behind the choice.** `src/InputHandler.cpp`, `case MenuOption::StrategyTrainer:` in `activateMainMenuOption()`: replace the immediate `game.startTrainerSession()` with the `if (!game.trainer) game.trainer = std::make_unique<StrategyTrainer>();` guard (mirroring `src/SessionLifecycle.cpp:17-18`) then `game.trainer->openChooser();` and `game.appMode = AppMode::StrategyTrainer;`. In `processTrainerEvents()`: **while the chooser is up**, handle only Up/Down, Enter/Space/click (→ `chooseBranch`, then `game.startTrainerSession()` for `BasicStrategy` only; for `Counting` record the branch and start **nothing**), and Escape (→ `returnToMainMenu(game, "practice tool")`) — then **`return`** after consuming the choosing event, the `processReplayForkEvents` shape, so the click that chooses a branch cannot also submit an action inside it. Existing H/S/D/P/R keys stay reachable only after the chooser is gone.
6. **Re-run the full suite.** `cmake --build build -j4 && ctest --test-dir build --output-on-failure`, then `-j8`, then `ctest --test-dir build -N | tail -1`. The count must be **≥ 546** (you started at 546; you add ≥ 7). Confirm the profile md5 is unchanged.
7. **Docs in the same commit:** strike **B5a** in `.summaries/0.5/NEXT_STEPS.md` §B5 (671-728) recording what shipped and that the mask, the scorer, the practice bankroll and the byte-identical-profile test were **deliberately not built** (B5b); mark `.summaries/0.4/IDEAS.md` #8 **Built — B5a (rename + chooser)** in place at 1125-1140 and the table row at 53, naming the Counting stub as deliberately not built. Write the proof in `.summaries/0.5/RESULT.md`. Commit message: `feat(B5a): rename the trainer row to Practice Tool (one string) and add the Counting|Basic-Strategy chooser`. **Run no harness command.**

## Acceptance
- The chooser test went **red first** (compile failure shown) and is **green by name** — all seven names above pass: it lands on the chooser; it advances to exactly one branch; it cannot be skipped; Escape returns to the menu; **no shoe is dealt while the chooser is up** (`remainingCardsForTest() == 0` and `sessionActiveForTest() == false`); one choosing event resolves one branch and nothing inside it; every chooser label passes `isSfmlSafeAscii`.
- The label is changed in **exactly one place**: `grep -rn "Practice Basic Strategy" src include tools` prints **0** lines, and `grep -rn "Practice Tool" src/GameRenderer.cpp` is non-empty.
- The row did not move: `./build/Blackjack2 --print-layout=1600x900` still prints `main	5	StrategyTrainer	420.00` — the dump key is the enum, never the label.
- The enums are byte-unchanged: `MenuOption::StrategyTrainer` and `AppMode::StrategyTrainer` both still present in `src`/`include`, and `include/Game.hpp`'s `AppMode` still has **15** enumerators (A9 #10 answered STATE, so B5 adds none).
- Every comment in `tools/visual_check/` naming the renamed row is updated **in this commit** — measured: there are none, so the acceptance is the grep output recorded in `RESULT.md`, plus no coordinate taken from a comment.
- The A9 #10 answer is recorded in `RESULT.md` with the operator's reason, and the still-open sub-drill question is answered there.
- Suite green at `-j4` and `-j8`, at or above the 546 you started from; clean configure into a fresh dir exits 0; developer profile md5 unchanged; `git status --porcelain` empty.

## Guardrails
- **`AppMode` gains NO new enumerator anywhere in B5** — the chooser is a state inside the tool's existing machine, and the menu row's identity stays stable. No new `MenuOption`, `Tab` or `ShoeMode` value either. No ad-hoc booleans in `update()`.
- **No mask, no `DrillScorer`, no practice bankroll, no `drillBest`, no profile field, no byte-identical-profile test** — all of that is B5b. Do not "while I'm here" it.
- **One click, one state.** The event that chooses a branch must be consumed and must not reach the branch's own input path (U1's shape). Consume-and-return, as `processReplayForkEvents` does.
- **Every string reaching `sf::Text` is ASCII** (U13) — `"Practice Tool"`, `"Counting"`, `"Basic Strategy"`, the subtext lines. Assert them with `PresentationLayout::isSfmlSafeAscii`.
- **World units, never window pixels.** The chooser's rows derive from the `w`/`h` passed in (like `buttonRects`), and the row's own position comes from `--print-layout`, never from a comment.
- **Register the new test TU in `CMakeLists.txt`** — the suite is an explicit source list, not a glob.
- **Never add a per-test HOME guard**; use `test_support::IsolatedHome` for anything driving a real `Game`. Never touch the developer's real profile.
- **No second RNG**; any new shuffle goes through `Deck::shuffleWithSeed`. Do not widen `GameRules`. No new currency, no networking.
- **Do not touch `.summaries/0.4/CONTEXT.md`, `.summaries/0.4/first_handoff.md`, `.summaries/0.4/LEDGER.md`** — byte-identical. Do not weaken, delete or skip an existing test to get green; if a test goes red, the code is wrong.
- **Reading budget ≤ 25k tokens**; a bigger window does not fix a reading round, it enlarges it. Range-read every file over ~50k chars.
- **Do not invent a number** — every figure in `RESULT.md` comes from a command you ran this round.

## Do NOT touch
- include/HUDState.hpp
- src/HUD.cpp
- include/Game.hpp
- src/Game.cpp
- include/LayoutDump.hpp
- tests/test_layout_dump.cpp
- include/nlohmann/json.hpp
- .summaries/0.4/CONTEXT.md
- .summaries/0.4/first_handoff.md
- .summaries/0.4/LEDGER.md

## Carry over
- **B5b owns**: the `HUDState` `visibleFields` mask (authored as coherent groups), `DrillScorer`, the fresh practice bankroll, the count label, `drillBest` outside the career aggregates, and the byte-identical-profile test for **both** branches.
- The counting branch is a **state**, not a mode: B5b extends the same `StrategyTrainer` machine — `AppMode` stays at 15 enumerators for the whole of B5.
- **B5a ships the Counting branch as a labelled stub**: choosing it records `Branch::Counting`, deals no shoe, and the screen says the drill arrives in B5b. B5b replaces that stub; do not let it be mistaken for a working drill.
- **Planner's answer to the open sub-drill question (record in `RESULT.md`)**: ship **one** counting drill at v1 — **bet-to-edge** — with the mask built **general** (coherent field groups, not per-field). Reason: a second menu level is real UI, the mask is B5b's subject so generality costs nothing extra, and running-count / true-count are the same mask with different reveals, so they are a data change, not a new mechanism.
- **Deck-count and timer choices stay defaulted** (the idea's open question 3): the chooser offers two rows, not a settings panel; `startTrainerSession()`'s existing defaults are unchanged.
- The **"Drill these"** seam stays unbuilt (it needs B1's leak report and B5's drill on the tree together); `grep -rn "Drill these" src include tools` must stay empty.
- `tools/visual_check/` gains **no** new script in B5a; the chooser screen's on-screen check belongs with B5b's surface round, and A4/U15 owns the five retired pixel-driven scripts.
- The suite floor for B5 rounds is **508**; the tree is at **546** at `37633b4` — quote the measured number.
