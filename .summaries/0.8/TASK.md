# TASK: E0a — the dealer hits ONLY soft 17: replace the ladder in `Game::dealerTurn()` with one pure `dealer::shouldHit` predicate

## Files in scope
- `include/DealerPolicy.hpp` (new — the pure predicate)
- `src/Game.cpp` (the single call-site swap in `Game::dealerTurn()`)
- `tests/test_dealer_soft_total.cpp` (new — the `Dealer:soft:` group)
- `CMakeLists.txt` (register the new test TU)
- `src/GameRules.cpp` (rules-panel wording, operator's language)
- `tests/test_text_overlap_guard.cpp` (its "widest value the panel can EVER draw" literal follows the panel)
- `tests/test_simulator.cpp` (the `[Slow]` pinned edge — this fix is exactly what its comment says will move it)
- `tests/**` (glob, fallout only: an expectation whose value is a *consequence* of the dealer now standing on soft 18+; a glob is never a delivery demand)
- `.summaries/0.8/RESULT_E0a.md` (the round's report — write THERE, not root `RESULT.md`)

## Read first
- `.summaries/0.8/PHASE_E0a.md` lines 1-141 — the item's own manifest: ground truth, milestones, postchecks, operator decisions E0a-1/2/3
- `src/Game.cpp` lines 2740-2800 — `Game::dealerTurn()` head through the draw branch; the ladder is 2763-2771, the guard `shouldHit && !doNotDraw && !dealer.isBlackjack()` is 2771 and MUST survive
- `src/Hand.cpp` whole (lines 1-136) — what `getValue()`/`isSoft()` actually return: `isSoft()` is true for ANY total with an ace still at 11, so soft 18/19/20/21 included. Read-only: these stay byte-identical
- `include/Constants.hpp` lines 205-220 — `DEALER_STAND = 17` at :213
- `include/GameRules.hpp` lines 1-45 — `dealerStandsOnSoft17 = false` (app default = H17) at :31
- `src/GameRules.cpp` lines 26-45 — `gameRuleDescription`'s `DealerStandsOnSoft17` value string (the only consumer is `GameRenderer.cpp:1810`)
- `tests/test_support.hpp` lines 60-135 — `make_card`, `seed_deck`, `start_round(game, {…})`, `tickFrame`, `settleRound` (deal order: player, dealer-up, player, dealer-hole, then draws)
- `tests/test_game_rules.cpp` lines 25-65 — the shipped headless soft-17 pattern to copy (both rule settings); lines 365-382 — how a `gameRuleDescription` string is pinned
- `tests/test_settlement.cpp` lines 35-50 — `driveToCleanup`; lines 405-455 — the dealer-natural "draws no extra cards" pattern (filler cards that are drawn only if the dealer wrongly hits)
- `tests/test_hand.cpp` lines 1-60 — the pinned value/soft cases: proof `Hand` is right and stays untouched
- `tests/test_text_overlap_guard.cpp` lines 60-90 — `measuredStringWidth` (advance metrics); lines 295-345 — the `rules` `widest_value` budget row (:334, literal at :334, comment at :76)
- `tests/test_simulator.cpp` lines 225-325 — the `[Slow]` convergence case: `kPinnedMeasuredEdgePercent = 1.36971`, its 3σ band, and the CHECK that *demands* disagreement with `Constants::BASE_PLAYER_EDGE_PERCENT = -0.5`
- `CMakeLists.txt` lines 320-356 — the tail of the explicit `Blackjack2Tests` source list (append before the closing `)` at :350; no glob, and `include/` needs no entry)
- `include/ChartPrimitives.hpp` lines 1-25 — the house style for a pure `include/` header (no window type, no `Game&`, free functions in a namespace)
- `.summaries/0.7/RESULT_D0a.md` lines 1-12 — the report shape: one contract line the acceptance greps, then the decisions answered

## Do exactly
1. **Write the failing test FIRST and confirm it is red.** Create `tests/test_dealer_soft_total.cpp`, register it in `CMakeLists.txt`, and create the header so the TU compiles. Every case name starts with the tag `Dealer:soft:`. The named first-red case is **`Dealer:soft: soft 20 stands under H17 (operator's 9 + Ace)`**. Cases, per the manifest:
   (a) predicate: soft 18/19/20/21 → `false` under BOTH `standsOnSoft17` values; (b) soft 17 → `true` under H17, `false` under S17; (c) hard 12/16 → `true`, hard 17/18/19/20/21 → `false`, and `22` (bust) → `false`, under BOTH settings; (d) through `Game(true)` + `test_support::start_round`, default rules (H17), player 10+5 stands so the hand is unresolved: dealer up `9`, hole `1`, filler `10,10` → after `settleRound` `testDealer().size() == 2 && getValue() == 20`; (e) the operator's 2-8-Ace: dealer up `2`, hole `8`, then `1`, `3`, `10` fillers → dealer ends on **21**, `!isBust()`, `size() == 3`; (f) the same soft-20 layout with `rules.dealerStandsOnSoft17 = true` → 2 cards, 20. Wrap each `Game`-driving case in `test_support::IsolatedHome`.
   `cmake --build build -j4 && ctest --test-dir build -R "Dealer:soft:" -E "Bench|Slow"` → the group must be **NOT** "100% tests passed" (the `Game` cases (d)/(e) fail against today's ladder; pre-registration the group matches zero tests, which is why the postcheck runs the cases and never counts them). **Paste that red transcript into the report.**
2. **Write the predicate** in `include/DealerPolicy.hpp`: `#pragma once`, no SFML, no `Game&`, `namespace dealer { inline bool shouldHit(int total, bool isSoft, bool standsOnSoft17) }`, body in the operator's verbatim shape (E0a-2), with the S17 gate on the soft-17 clause only:
   `return total < 17 || (total == 17 && isSoft && !standsOnSoft17);`
   Equality on the soft side — **no range reaching 16**.
3. **Swap the call site — the ONLY code change in `src/Game.cpp`.** Replace lines 2763-2770 (`bool standsAt17 = …; bool shouldHit; if … else if (dealer.isSoft()) … else …`) with one line, `bool shouldHit = dealer::shouldHit(dealer.getValue(), dealer.isSoft(), gameRules_.dealerStandsOnSoft17);`, keep line 2771 verbatim, keep the surrounding comment block (rewrite the two sentences that describe the ladder so they describe the rule, and do not put the token `dealer::shouldHit` in a comment), and add `#include "DealerPolicy.hpp"` with the other includes at the top. Nothing else in `src/Game.cpp` moves.
4. **Rules-panel wording (E0a-1, the operator's own language).** In `src/GameRules.cpp:38` return `"Dealer stands on any 17"` when `dealerStandsOnSoft17` is true, `"Dealer hits on soft 17"` when false. ASCII. Measured advance widths at 24 pt in `assets/fonts/noto/NotoSans-Regular.ttf` (the same metric `measuredStringWidth` uses): 240.05 and 271.18, both inside `PresentationLayout::rulesValueColumnWidth` = 277.5, so **do not touch `include/PresentationLayout.hpp`**. Do NOT use the capitals form "Dealer stands on ANY 17" (277.8 — over the column) and do NOT keep an `(H17)` suffix on the hits form ("Dealer hits on soft 17 (H17)" = 305.93, over). Record the H17/S17 abbreviations and the widths in the report.
5. **Follow the panel string in the guard.** `tests/test_text_overlap_guard.cpp:334` pins the literal `"Dealer stands on soft 17"` as "the widest value the panel can EVER draw"; the panel can no longer draw it. Change that literal to `"Dealer stands on any 17"` and the matching comment at :76. Nothing in the suite asserts the old value string (verified: only `NumDecks` at `tests/test_game_rules.cpp:373-379` and `MaxSplitHands` at `tests/test_max_split_hand_rules.cpp:116-118` pin `gameRuleDescription`), so this is self-consistency, not a loosening.
6. **Re-run the full suite** and read it, not just the gate: `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure` (the harness gate is the same minus `-E "Bench|Slow"`). Expect `#704 Simulator: flat betting over a seeded run converges… (Slow, not gate)` to go RED: its pin `kPinnedMeasuredEdgePercent = 1.36971` (player-favourable, 5σ off theory) is this defect — the dealer was hitting its own soft 18-21. Its own comment says a red here means "the fix landing, and the pin above must then move to the documented centre". Re-measure with `ctest --test-dir build -R "Simulator: flat betting"` and set the constant to the printed `CONVERGENCE … edge=` value, updating the two adjacent sentences (the pinned edge, and the "more than one band apart" claim) to match the new number; do not widen the band, do not change `Constants::BASE_PLAYER_EDGE_PERCENT`, do not delete the case. `#707` is `[Bench][!mayfail]` — leave it.
7. **Any other red test:** diagnose it first. If the change in behaviour is the dealer standing on a soft total above 17, update the expectation minimally and list every such edit, file by file, in the report with the before/after value. If a red is NOT explainable that way, stop and report it — do not tune it away.
8. Write `.summaries/0.8/RESULT_E0a.md`. Its first content line must begin at column 0 with exactly `DEALER-SOFT-RULE:` and state the contract in one line: hit iff `(total < 17) || (total == 17 && isSoft && !standsOnSoft17)`; stand on every hard total ≥ 17; **a soft total above 17 can never draw under either setting** (E0a-3, one line, asserted by the cases). Also carry: the old-ladder vs new-predicate table for 16/17/18/19/20/21 × H17/S17 (state every hard answer as identical), the printed soft-21 transcript (the total the dealer ended on), the red transcript from step 1, the three E0a-1/2/3 answers, the panel wording with its measured widths, the Simulator pin consequence, and what was deliberately NOT built (no soft-17 policy change, no `GameRules` field, no `Hand` change, `src/ShoeCode.cpp:273`'s shoe-summary text left as-is — it is the shoe-code summary, not the rules panel).

## Acceptance
- `bash -c 'test -f include/DealerPolicy.hpp && grep -q "shouldHit" include/DealerPolicy.hpp'` — the stand decision is a named pure predicate.
- `bash -c 'ctest --test-dir build -R "Dealer:soft:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed"'` — the cases **run and pass**, not merely register.
- `bash -c 'grep -q "Dealer:soft:" tests/test_dealer_soft_total.cpp'` — the cases are tagged and named.
- `bash -c 'grep -q "dealer::shouldHit" src/Game.cpp'` — `dealerTurn` calls the predicate.
- `bash -c 'grep -q "^DEALER-SOFT-RULE:" RESULT.md'` — satisfied by the report at `.summaries/0.8/RESULT_E0a.md` (the harness folds it into root `RESULT.md` after the leg, before the postchecks); the token must start a line.
- FLOOR, not the feature gate: `ctest --test-dir build -N | grep -c "Test *#"` ≥ 867 (measured 867 at `b52046f`; the new group must raise the count, never lower it).
- The `Dealer:soft:` cases went red first with the transcript quoted; soft 18/19/20/21 stand under BOTH settings; soft 17 is the only soft total that can draw, and only under H17; every hard answer is unchanged; the operator's 2-8-Ace dealer ends on 21, not 24.
- `git diff -- src/Hand.cpp include/Hand.hpp tests/test_hand.cpp` prints NOTHING.
- Gate green: `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure -E "Bench|Slow"`; full suite green (or the only reds are the step-6/7 pins you repaired and reported); the developer profile `~/.local/share/blackjack/saves/player_profile.json` md5 unchanged across the suite; the new TU is registered.

## Guardrails
- One item only: the dealer stand rule. No E0b (NPC soft play), no rules-feature work, no "while I'm here".
- Read discipline: cap at ~120 file opens, then write. `src/Game.cpp` BY RANGE ONLY (30k tokens whole). NEVER open `src/GameRenderer.cpp`, `src/InputHandler.cpp`, `include/Game.hpp`, `include/PresentationLayout.hpp`, `include/nlohmann/json.hpp`, `.summaries/0.4/CONTEXT.md`, any `METRICS.jsonl`.
- `include/DealerPolicy.hpp` is NEW and header-only; the predicate takes three values. Append, never insert: `Game::dealerTurn()`'s signature, `RoundState`, `AppMode`, `MenuOption`, `GameRules` and every save/serialization shape keep their bytes. Do NOT widen `GameRules` and do NOT add a rules field.
- Headless only: `Game(true)`, `test_support::start_round`/`settleRound`, no display, no audio, `test_support::IsolatedHome` around every `Game` case.
- Prove every new check non-vacuous: break the predicate (e.g. `total <= 17`), watch `Dealer:soft:` go red, restore.
- Do NOT weaken a gate: no POSTCHECK may be removed, narrowed or rewritten; no new gate; the `-E "Bench|Slow"` exclusion stays exactly as the harness sets it. The suite count never drops below where you started.
- Do NOT rewrite root `RESULT.md` — it is one shared file and prior rounds were destroyed by that. Write `.summaries/0.8/RESULT_E0a.md`.
- ASCII only in any string reaching `sf::Text`; no new profile field, so no schema change.
- A test that crosses a shoe boundary re-seeds the deck (B18/B20).
- The harness's pre-dispatch healthcheck halted the last pass (`hetero_healthcheck.py` exited 1, `.summaries/0.8/NIGHT_REPORT_E0a.md`); the preserved cache at `/home/william-ament/.cache/hetero_phase/halted/E0a-20261208-085031` holds NO code (its `work.patch` is empty, its only untracked file is `.summaries/0.4/pre_dirty_probe.md`) — there is no prior partial implementation to restore, and `.summaries/0.4` must stay clean.

## Do NOT touch
- `include/Game.hpp`
- `src/Hand.cpp`
- `include/Hand.hpp`
- `src/RoundDealer.cpp`
- `src/RoundEngine.cpp`
- `include/nlohmann/json.hpp`
- `.summaries/0.4/CONTEXT.md`
- `RESULT.md`
- `any METRICS.jsonl`
- `build/`
- `tests/test_hand.cpp`, `tests/test_game_rules.cpp` (the shipped `[GameRules][Soft17]` pair must stay green and unedited), `include/PresentationLayout.hpp`, `src/ShoeCode.cpp`, `include/Constants.hpp`, `include/GameRules.hpp`, `src/GameRenderer.cpp`, `.summaries/0.4/pre_dirty_probe.md`

## Carry over
- `Hand::isSoft()` is correct — the defect was the ladder applying the soft-17 rule to every soft total ≥ 17; `Hand`'s bytes must stay identical (milestone 5).
- `tests/test_simulator.cpp`'s `[Slow]` pin is now the measured post-fix edge; `Constants::BASE_PLAYER_EDGE_PERCENT = -0.5` and `include/ActionEV.hpp:15-18`'s "dealer stands on soft 17" EV table get much closer after this fix — the operator's game-balance decision (D7 in the simulator's notes) is now a much smaller gap, and `tests/test_action_ev.cpp:7` names the S17 conditions.
- The rules-panel value is now `"Dealer stands on any 17"` / `"Dealer hits on soft 17"` (271.18 / 240.05 vs a 277.5 column). The `(H17)`/`(S17)` abbreviations live in the report, not the panel; the capitals form the operator wrote is 277.8 and does not fit, so if he wants `ANY` the column constant in `include/PresentationLayout.hpp:404-436` has to move first, together with `tests/test_text_overlap_guard.cpp`'s literal.
- `src/ShoeCode.cpp:273` still prints "dealer stands on soft 17"/"dealer hits soft 17" in the shoe-code summary — untouched on purpose; unify it in the next rules-surface item if the operator asks.
- `src/DailyChallenge.cpp:133` and `include/ActionEV.hpp` keep their own H17 assumptions; E0b (NPC soft play) must read `dealer::shouldHit`, not a second ladder.
- Suite at `b52046f`: 867 registered, 866/866 green excluding Bench (246 s). TIMEOUT for this item stays 6300.
