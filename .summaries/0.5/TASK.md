# TASK: B5b — restore the halted attempt, ship the HUDState group mask + DrillScorer + practice bankroll, and turn the 3 RED checks green (nothing else)

## Files in scope
- `include/HUDState.hpp`
- `include/DrillScorer.hpp`
- `src/DrillScorer.cpp`
- `src/HUD.cpp`
- `include/PracticeChooser.hpp`
- `include/InputHandler.hpp`
- `src/InputHandler.cpp`
- `tests/test_drill_scorer.cpp`
- `tests/test_practice_drill.cpp`
- `tests/test_state_resets.cpp`
- `CMakeLists.txt`
- `.summaries/0.4/IDEAS.md`
- `.summaries/0.5/NEXT_STEPS.md`
- `.summaries/0.5/RESULT.md`
- Everything else is off-limits. Manifest amendment (SCOPE widened, nothing narrowed): the block's seven literal files above are all kept; `include/PracticeChooser.hpp`, `include/InputHandler.hpp`, `src/InputHandler.cpp`, `tests/test_state_resets.cpp` and the three ledger/report files are ADDED because this round must write them (the preserved attempt wrote them; the A5 contract demands a named reset case for every new `HUDState` field; the round rules demand the docs in the same commit). No POSTCHECK and no DO_NOT_TOUCH entry was removed. TIMEOUT is to be read as **5400** — the prior leg died mid-round at 4200.

## Read first
Absolute paths. Read NOTHING outside this list. No whole-file opens of `src/Game.cpp`, `src/GameRenderer.cpp`, `include/nlohmann/json.hpp`, `CONTEXT.md`, `NEXT_STEPS.md`, `IDEAS.md`. Total below ≈ 90k chars.
- `.summaries/0.5/TASK.md` whole — this file, first, always
- `/home/william-ament/.cache/hetero_phase/halted/B5b-20261121-023105/MANIFEST.txt` whole — the restore commands and the exact reasons the prior round scored FAIL
- `/home/william-ament/.cache/hetero_phase/halted/B5b-20261121-023105/untracked/include/DrillScorer.hpp` 1-168 — the pure module you restore (score struct, undefined-correlation answer, `liveDrill()`)
- `/home/william-ament/.cache/hetero_phase/halted/B5b-20261121-023105/untracked/src/DrillScorer.cpp` 1-203 — its definitions: Pearson, the wager clamp, the fresh stack, its own seeded shoe
- `/home/william-ament/.cache/hetero_phase/halted/B5b-20261121-023105/untracked/tests/test_drill_scorer.cpp` 1-360 — the 14 cases you must turn green, incl. the hand-computed series and the mask cases
- `/home/william-ament/.cache/hetero_phase/halted/B5b-20261121-023105/untracked/tests/test_practice_drill.cpp` 1-195 and 251-393 — the byte-identical pair (rule 5) and the branch cases; read 196-250 only if that case fails
- `include/HUDState.hpp` 1-101 — every field the mask owns (the fields are the subject)
- `src/HUD.cpp` 150-285 — the one consumer: the `setValue` call sites the mask gates
- `include/PracticeChooser.hpp` 100-175 — the string module; where `CountScale`/`countScaleLabel` go
- `include/InputHandler.hpp` 38-60 — the B5a `*ForTest()` block you extend (three drill read-outs)
- `src/InputHandler.cpp` 36-52, 155-175, 596-700 — `returnToMainMenu` (gate restore), the `case MenuOption::StrategyTrainer:` entry, `processTrainerEvents` (the chooser arms the branch)
- `src/SessionLifecycle.cpp` 213-238 — `beginExclusiveSession()`, the single B25 clear site the gate restore is modelled on
- `tests/test_state_resets.cpp` 1-40 and 595-632 — the A5 contract (one named case per `HUDState` field) and the `graphView` case you append after
- `include/BasicStrategy.hpp` 40-55 — `calculateRekoBet`, `updateCount`, `computeTrueCount` (the drill's count + ideal bet)
- `.summaries/0.5/ideas/08-practice-tool-counting-or-basic-strategy.md` 1-45 — the pitch and the gotchas this item exists to answer
- `.summaries/0.4/IDEAS.md` 1158-1195 — the #8 block you mark Built (range only; the file is 1791 lines)
- `.summaries/0.5/NEXT_STEPS.md` 692-712 — the B5 section head you append the B5b paragraph to (range only)

## Do exactly
1. **Restore, then prove red — do not rewrite from scratch.** From the repo root:
   `git apply --include=include/HUDState.hpp --include=src/HUD.cpp --include=include/InputHandler.hpp --include=src/InputHandler.cpp --include=tests/test_state_resets.cpp /home/william-ament/.cache/hetero_phase/halted/B5b-20261121-023105/work.patch`
   then `cp -a` the four real files out of `.../untracked/` into `include/DrillScorer.hpp`, `src/DrillScorer.cpp`, `tests/test_drill_scorer.cpp`, `tests/test_practice_drill.cpp`. **Do NOT copy** `tests/test_practice_drill.cpp.bak`, `r.cpp`, `s.cpp`, `u.cpp`, `v.cpp` (scratch probes that made the last round's touched list), and do NOT apply the patch's `CMakeLists.txt`, `.summaries/0.4/IDEAS.md` or `.summaries/0.5/NEXT_STEPS.md` hunks — the CMake hunk does not apply (the list moved) and the two doc hunks splice text into the middle of the B5a paragraph.
   Register by hand in `CMakeLists.txt`: `src/DrillScorer.cpp` in **both** source lists (after `src/StrategyTrainer.cpp` at ~line 108 and ~line 172), and `tests/test_drill_scorer.cpp` + `tests/test_practice_drill.cpp` in the test list (after `tests/test_practice_chooser.cpp`, ~line 260).
   Build: `cmake --build build -j8`. Confirm **red** and record the compiler line in `RESULT.md`. Test ids that must be red first: **`DrillScorer: flat bets make correlation undefined -- 0.0 with correlationDefined false, never 1.0`** `[DrillScorer][B5b]` and **`practice drill (Counting branch): a full run leaves the saved profile byte-identical`** `[PracticeDrill][rule5]`.
2. **The mask is a bitmask over `HUDState`, not a new render path** (milestone 2). Keep the restored `enum class FieldGroup` + `std::uint32_t visibleFields = allFieldsMask()` + `fieldMask()`/`allFieldsMask()`/`applyFieldMask()` in `include/HUDState.hpp`; add `#include <cstdint>` to that header's include block (the patch omits it and `std::uint32_t` needs it — this is a likely cause of the last build's red). No `StatBox::setVisible`, no second draw path, `src/GameRenderer.cpp` untouched.
3. **Coherent GROUPS only** (milestone 3): the group is the smallest addressable unit — no single-field bits, and a mask naming a bit no group owns addresses nothing. Group names, verbatim, are the extension point: **Money, Count, Cards, Advisor, Analytics, Streak, Overlays**.
4. **`src/HUD.cpp` is the mask's only consumer** (milestone 2, continued): a gated box gets an **empty value text with its title intact**, so the layout does not move.
5. **"Hide" is never "don't compute"** (milestone 4): the count is produced by `Game::syncCounting` / the drill's own shoe and is asserted correct with Money, Cards, Advisor and Analytics hidden. Do not gate any counting code.
6. **The counting branch bets from a PRACTICE bankroll seeded fresh** (milestone 5): `DrillScorer::beginDrill` seeds the stack from `GameConfig::STARTING_BANKROLL`, wagers through `placeWager` (clamped to `[MINIMUM_BET, MAXIMUM_BET]` and to its own stack), and **never** calls `Game::confirmBet`. In `src/InputHandler.cpp`'s `processTrainerEvents`, when the chooser confirms `Branch::Counting`, arm the drill (`drill::liveDrill().beginDrill(...)`) and set `game.setPersistsProgress(false)`; keep the restored `setPersistsProgress(true)` in `returnToMainMenu` so no later session inherits the opt-out. If that entry wiring breaks an existing test you cannot fix inside scope, keep the gate restore, drop the arm call, and record the deferral in `RESULT.md` + `NEXT_STEPS.md`.
7. **Label which count is on screen** (milestone 6): `practice::CountScale` + `countScaleLabel` in `include/PracticeChooser.hpp` ("True Count (Hi-Lo)" / "Betting Count (Reko)"), aliased into `drill::` — one enum, never a parallel one.
8. **`drillBest` stays a practice stat, out of the career aggregates** (milestone 7): it lives in the module keyed by `DrillType`; **no profile field, no schema change** (`include/Serialization.hpp`, `src/PlayerProfile.cpp` are off-limits).
9. **The byte-identical-profile test for BOTH branches** (milestone 8, the one non-negotiable): the restored pair crosses the autosave cadence, a shoe boundary and `persistOnExit()`, and every `TEST_CASE` line names both `practice` and `identical`.
10. Append the A5 named case `State field reset visibleFields` to `tests/test_state_resets.cpp` (classify it like the `graphView` case: written by the drill's display copy, cleared by the struct default).
11. Re-run the **full** suite: `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure`, then `ctest --test-dir build -N | tail -1`. Clean configure: `cmake -B /tmp/bj_clean_b5b -S . > /tmp/b5b_clean.log 2>&1; tail -5 /tmp/b5b_clean.log` — never open the generated `CMakeCache.txt`.
12. Docs in this same commit: mark `#8` Built in `.summaries/0.4/IDEAS.md` (1158-1195) and append a clean **B5b — SHIPPED** paragraph to `.summaries/0.5/NEXT_STEPS.md` (after 712) with Shipped / Deliberately-not-built / suite count. Write `RESULT.md` with the two open-decision answers.

## Acceptance
- Both new TUs are registered in `CMakeLists.txt` (`grep -q tests/test_drill_scorer` and `tests/test_practice_drill` both match) and they went **red first** with the compiler line recorded.
- `include/HUDState.hpp` contains `visibleFields` and `FieldGroup` — a bitmask over `HUDState`, consumed only in `src/HUD.cpp`, with **no new render path**.
- Green **by name**: the group-coherence cases, the "count is computed and right with the number hidden" case, the practice-bankroll-seeded-fresh case, the count-label case, the ASCII cases, and the byte-identical-profile test for **both** branches (`practice drill (Counting branch): a full run leaves the saved profile byte-identical` and `practice drill (Basic Strategy branch): ...`).
- `drillBest` is per drill type, never in the career aggregates; no profile field added.
- The two already-green checks stay green and untouched: no `Drill these` string in `src`/`include`/`tools`; suite `ctest -N` count ≥ 508 (measured **569** at this round's start, HEAD `fd21dd5`).
- Full suite green at or above the starting count; `git status --porcelain` shows only the declared files; the developer profile md5 `ac722a6ae5db5ebbde28fac94239fb09` unmoved.
- `RESULT.md` records: **undefined correlation = `correlation 0.0` with `correlationDefined == false`** (never NaN, never 1.0 — 1.0 tells a flat bettor they bet the count perfectly), and **the mask's group names: Money, Count, Cards, Advisor, Analytics, Streak, Overlays**.

## Guardrails
- One item: B5b. Start no other Part A/B item; write nothing outside the declared scope; no "while I'm here" edits.
- Read budget is a project rule: ≤ 25,000 tokens of ranged reading (the last round read 190k and died). Diagnose with the compiler's output, not by opening big files; no `/tmp` scratch `.cpp` probes, no scratch files at the repo root.
- Headless-first: `Game(true)` + `test_support::IsolatedHome` + the `*ForTest()` accessors; no display, no audio, no filesystem outside the isolated temp `$HOME`. The pure module has **no SFML window type and no `Game&`**.
- Rule 3: new RNG only through `Deck::create` + `Deck::shuffleWithSeed`; no second engine, no second RNG.
- Rule 5: a session that must not touch the career profile says so with `Game::persistsProgress()`; `setPersistable(false)` is not a substitute.
- Rule 6: no new persisted field this round; `Serialization.hpp` / `PlayerProfile.cpp` stay byte-identical.
- `AppMode` stays at **15** enumerators (A9 #10 answered STATE, 2026-11-20) — the counting branch is a state inside the tool. No new currency, no shop, no networking.
- Every string reaching `sf::Text` is ASCII (asserted via `PresentationLayout::isSfmlSafeAscii`).
- Never write `TASK.md`, never run the harness, never `git add`/`commit`/`checkout`/`restore`; leave the tree for the orchestrator.

## Do NOT touch
- `src/GameRenderer.cpp`
- `include/StrategyTrainer.hpp`
- `tests/test_practice_chooser.cpp`
- `include/LayoutDump.hpp`
- `include/Serialization.hpp`
- `src/PlayerProfile.cpp`
- `include/nlohmann/json.hpp`
- `.summaries/0.4/CONTEXT.md`
- `.summaries/0.4/first_handoff.md`
- `.summaries/0.4/LEDGER.md`

## Do NOT touch (added this round, same rule — nothing removed)
- `tests/test_practice_drill.cpp.bak`, `r.cpp`, `s.cpp`, `u.cpp`, `v.cpp` — the prior attempt's scratch probes; they must never reappear in the tree.

## Carry over
- The preserved attempt is at `/home/william-ament/.cache/hetero_phase/halted/B5b-20261121-023105`; its 5 postchecks were all green and its suite grew 553 → 576 — it failed on `gate_passed`, `scope_respected`, `read_budget`, `coder_finished_clean`, so **restore, register, and shrink the read; do not redesign**.
- Mask group names are the extension point: a later round adds a **group**, it does not invent a field. Undefined correlation is `0.0` + `correlationDefined == false`.
- Deliberately NOT built (record in NEXT_STEPS.md): `drillBest` **persistence** (the round that persists it owes the schema round-trip test), the three counting sub-drills (shipped as one bet-to-edge drill with the mask general), the **Drill these** button (needs B1's leak-report seam; a postcheck asserts the string stays absent), and the drill screen's named `Layout overlap` case (needs geometry accessors, i.e. the round that widens `include/StrategyTrainer.hpp`).
- The live drill is reached through the module-scope `drill::liveDrill()` because `include/StrategyTrainer.hpp` is off-limits; the read-outs are `InputHandler::practiceDrillBankrollForTest/RoundsForTest/CountForTest`. A round that wants real per-branch members must widen that header first.
- Suite at round start: **569** registered, HEAD `fd21dd5`; the floor is 508. `tests/test_practice_chooser.cpp` pins that choosing Counting leaves the **trainer's** deck empty — the drill's shoe lives in the drill module, so keep it there.
