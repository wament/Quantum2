# RESULT: C3a — split the review-history copy into FULL-replay + SEED-ONLY, and a paste button on Load Shoe Code
#
# ## Open decisions, answered before the code
#
# 1. **The seed-only string's exact format** (the open decision the operator flagged): one ASCII line,
#    decimal, prefixed — `SHOE-SEED <decks>-deck <decimal seed>`, e.g. `SHOE-SEED 6-deck 424242`.
#    Decimal, not hex: the app already prints seeds in decimal on the log line (`src/Replay.cpp:921`
#    prints `result.setup.seed` with `<<`), so a player comparing two shoes reads the same shape in
#    both places. The prefix is what makes it paste-safe to read off a screen. It carries the seed AND
#    the deck count (rule 1: `Deck::create(n)` + `shuffleWithSeed(s)` rebuilds a shoe only together
#    with its deck count) and NOTHING else — no rounds, no cards, no actions, no seat count, no mode,
#    no dateKey. It is deliberately NOT a shoe code: `shoecode::decode` refuses it on length (26) and
#    on the `-`/space characters outside `kAlphabet`, so the two formats cannot be confused and a seed
#    line can never be mistaken for a loadable token. `src/ShoeShare.cpp` includes `ShoeCode.hpp` only
#    to read `kCodeLength` — the codec itself is unchanged (read-only this round).
# 2. **How the seed-only copy obtains the ShoeRecord** (the load-bearing architectural decision):
#    `Replay` gained ONE header-only accessor, `selectedShoeRecord()` (`include/Replay.hpp:204`), and
#    `src/Replay.cpp` was NOT touched. Reason: C3b owns `src/Replay.cpp` / `src/ReplayView.cpp` next,
#    and a header-only accessor keeps that file byte-identical this round. The accessor's bounds mirror
#    `copySelectedShoeToClipboard`'s (`src/Replay.cpp:262-275`) so the two copy actions select the
#    same row.
# 3. **The bindings** (the operator asked for two copies and one paste button, not for the bindings):
#    review screen `C` = full replay record — unchanged, still `src/Replay.cpp:920-925`, not moved,
#    renamed or re-routed; `S` = seed-only — new, intercepted in `src/InputHandler.cpp` before the
#    forward into `replay->processEvents`, and only in `HistoryList` mode. Load Shoe Code = an
#    on-screen paste BUTTON plus the existing Ctrl+V, both routed through the SAME
#    `shoeshare::sanitizeShoeCodePaste`, so key and button cannot drift into two paste behaviours.
#    The review screen gets NO new paste — `Replay`'s `V` paste (`src/Replay.cpp:927`) is milestone
#    4a's and stays.
# 4. **The paste REPLACES the buffer** (never appends): a truncated clipboard is a refusal, and a
#    refusal must not concatenate with a stale partial code and reach a load.
# 5. **The button's geometry is window-pixel derived on the shoe-code screen** (`game.window.getSize()`),
#    because that screen's documented basis is window pixels (`src/GameRenderer.cpp:1520-1523`,
#    `:1554`); re-basing it is A3/U14 work, not this round's. The review-screen overlay IS world-unit
#    derived (`worldSizeOf`), per that file's rule.
# 6. **A file-local static cannot reach `Game`'s private members** (a static free function is not a
#    member of `GameRenderer`/`InputHandler`, so the friend declaration does not apply to it). Both
#    file-local helpers therefore take what they need as parameters — `drawReplayShareKeys(window, world)`
#    and `copySelectedShoeSeedOnly(const ShoeRecord*)` — and the call site (inside `modeTable()` /
#    `processEvents()`, which ARE members) resolves them. This is why the task's "no new
#    `InputHandler.hpp` member" is satisfiable without touching `Game`'s access control.
#
# ## Red first (step 1, before any production code)
#
# Five cases added to `tests/test_shoe_share.cpp` carrying the three gate tags verbatim. They
# reference four symbols that did not exist, so the TU did not compile and the binary did not rebuild.
#
# ```
# $ cmake --build build -j4            # exit 2
# tests/test_shoe_share.cpp:307:45: error: 'seedOnlyText' is not a member of 'shoeshare'
# tests/test_shoe_share.cpp:41:18:  error: 'PasteRect' has not been declared in 'shoeshare'
# tests/test_shoe_share.cpp:42:18:  error: 'PasteText' has not been declared in 'shoeshare'
# tests/test_shoe_share.cpp:348:45: error: 'kPasteButtonLabel' is not a member of 'shoeshare'
# tests/test_shoe_share.cpp:395:45: error: 'sanitizeShoeCodePaste' is not a member of 'shoeshare'
#
# $ ctest --test-dir build -R "ShoeShare:seedonly:"   # exit 0, but:
# No tests were found!!!            # all three -R gates print no passing tests => RED
# ```
#
# ## What changed (file:line)
#
# Six scope files, nothing else. `git status --porcelain` shows exactly these six plus the
# orchestrator's own `.summaries/0.6/LEDGER.md`, `PHASE_LEDGER.md`, `TASK.md`.
#
# - `tests/test_shoe_share.cpp` — `:34-36` include `ShoeCode.hpp` (read-only reference) and the
#   `using` declarations; `:303` `ShoeShare:full: the full replay copy round-trips and is not the
#   seed string`; `:352` `ShoeShare:seedonly: the seed-only copy carries the seed and nothing else`;
#   `:383` `ShoeShare:seedonly: a Daily, a continuation and a guest shoe refuse the seed-only copy`;
#   `:411` `ShoeShare:paste: the Load Shoe Code paste button resolves by name and fits the view`;
#   `:451` `ShoeShare:paste: a truncated clipboard is refused with a reason and the profile stays
#   byte-identical` (under `test_support::IsolatedHome`, no per-test `$HOME` guard).
# - `include/ShoeShare.hpp` — `:64` `std::string seedOnlyText(const ShoeRecord& record);` (the
#   declaration; the token `seedOnly` appears exactly once in this file, `grep -c seedOnly` = 1, and
#   prose around it writes "the seed-only copy"); `:89` `kPasteButtonLabel = "Paste from clipboard"`;
#   `:92` `struct PasteRect`; `:101` `pasteButtonRect(float, float)`; `:107` `struct PasteText`;
#   `:114` `sanitizeShoeCodePaste(std::string_view)`.
# - `src/ShoeShare.cpp` — `:10` include `ShoeCode.hpp` (for `kCodeLength` only); `:37` `seedOnlyText`
#   (refuses continuation / DailyChallenge / Imported / no-seed / out-of-range decks with `""`);
#   `:370-373` the button's fractions; `:386` `pasteButtonRect` (view-derived, clamped); `:414`
#   `sanitizeShoeCodePaste` (trims whitespace, refuses non-printable-ASCII, refuses over
#   `Constants::MAX_SHOE_CODE_INPUT` (64), refuses a short clipboard with a "truncated" reason, and a
#   refusal carries no text).
# - `include/Replay.hpp` — `:204` the ONE header-only accessor `selectedShoeRecord()`.
# - `src/InputHandler.cpp` — `:525` file-local `copySelectedShoeSeedOnly(const ShoeRecord*)` (writes
#   the clipboard, logs the byte count; on an empty string logs the refusal and leaves the clipboard
#   exactly as it was); `:636-647` the `S` intercept in the `ReplayHistory`/`ReplayPlaying` case,
#   before the forward, only in `HistoryList` mode, consuming the event; `:947-965` Ctrl+V routed
#   through `sanitizeShoeCodePaste` (replaces the buffer, refuses with the reason); `:1005-1046` the
#   `MouseButtonPressed` branch — same window-pixel basis, hit-test `pasteButtonRect`, same sanitizer.
# - `src/GameRenderer.cpp` — `:11` include `ShoeShare.hpp`; `:70` file-local `drawReplayShareKeys`
#   (world units, right-aligned at `world.x - 40`, at `0.035f*world.y` and `0.075f*world.y`, size 16,
#   ASCII: `C: copy the full replay` / `S: copy the shuffle seed only`); `:166` the `ReplayHistory`
#   row calls it after `g.replay->draw()` (`ReplayPlaying` untouched); `:1618-1641` the paste box +
#   label in `drawShoeCodeEntry` from `pasteButtonRect(window.getSize())` and `kPasteButtonLabel`.
#
# ## Commands run and their exit codes
#
# ```
# cmake --build build -j4 > /tmp/b.log 2>&1        # red pass: exit 2 (names the four symbols)
# ctest --test-dir build -R "ShoeShare:seedonly:"  # red pass: "No tests were found!!!"
# cmake --build build -j4 > /tmp/b.log 2>&1        # green pass: exit 0
# ctest --test-dir build -j8 --output-on-failure > /tmp/t.log 2>&1
#   verdict line: 100% tests passed, 0 tests failed out of 636
# ctest --test-dir build -R "ShoeShare:full:" 2>&1 | tail -4 | grep -q "100% tests passed"    # green
# ctest --test-dir build -R "ShoeShare:seedonly:" 2>&1 | tail -4 | grep -q "100% tests passed" # green
# ctest --test-dir build -R "ShoeShare:paste:" 2>&1 | tail -4 | grep -q "100% tests passed"    # green
# grep -q seedOnly include/ShoeShare.hpp           # green (the declaration, not a comment)
# grep -qi "paste" src/GameRenderer.cpp            # green (pre-existing, untouched)
# ctest --test-dir build -N | grep -c "Test *#"    # 636 (floor 608)
# ```
#
# ## Test count
#
# - Before: **631** discovered (`ctest --test-dir build -N | tail -1` → `Total Tests: 631`).
# - After: **636** discovered, and the full suite runs **636/636 passed, 0 failed**.
# - The five new cases are the five named in step 1; no test TU was added, so `CMakeLists.txt`
#   did not move.
#
# ## Daily / continuation / guest refusal proof
#
# `tests/test_shoe_share.cpp:383` asserts `shoeshare::seedOnlyText(...)` returns `""` for a
# `ShoeMode::DailyChallenge` shoe (rule 8), for `isContinuation == true` (rule 2), and for a
# `ShoeMode::Imported` guest — and that the RECORD copy still works for all three, which is what
# the Daily summary's `Copy shoe` row (`src/InputHandler.cpp:987`, unchanged) relies on. A shoe with
# no recorded seed (`shuffleSeed == 0`) refuses too. The pre-existing encode refusal at
# `tests/test_shoe_code.cpp:499` was not touched and still passes (that file is out of scope).
#
# ## Still red / carried over
#
# - Nothing in this round's acceptance is red: all four RED checks are green, and the two
#   pre-existing green checks (`paste` token, the ≥608 floor) stayed green.
# - `src/ReplayView.cpp:52` still advertises only `C: copy shoe  *  V: paste shoe`; the two new
#   names are drawn by the `GameRenderer` overlay, not by ReplayView. Folding them into ReplayView's
#   instruction line is C3b's file, not this round's.
# - `tools/visual_check/check_shoe_share.py` was NOT updated (out of scope): the paste button has no
#   on-screen check this round. The proof is the copy log line (byte count) plus the pure tests. A
#   visual pass over the two copy labels and the paste button is the cheap next step — the command
#   the operator should run is `tools/visual_check/check_shoe_share.py` after that file is extended.
# - No new `AppMode`, `MenuOption`, `Tab` or `ShoeMode` value was added, moved or renumbered.
#   `src/Replay.cpp`, `src/ReplayView.cpp`, `include/ShoeCode.hpp`, `src/ShoeCode.cpp`,
#   `tests/test_shoe_code.cpp`, `include/ShoeImport.hpp`, `CMakeLists.txt` are untouched —
#   `git status --porcelain` lists only the six scope files.
# - The tree is left dirty on purpose: the driver commits a round it has measured, and `touched` is
#   computed from `git status`.