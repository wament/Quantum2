# TASK: C3a — split the review-history copy into FULL-replay + SEED-ONLY, and add a paste button to Load Shoe Code
## Files in scope
- `include/ShoeShare.hpp`
- `src/ShoeShare.cpp`
- `include/Replay.hpp`
- `src/GameRenderer.cpp`
- `src/InputHandler.cpp`
- `tests/test_shoe_share.cpp`

(These six are the files this round WILL write — `scope_complete` fails a declared literal file that is never changed, so nothing else is declared. `CMakeLists.txt` is NOT in scope: no new test TU, the new cases go into the already-registered `tests/test_shoe_share.cpp` (registered at `CMakeLists.txt:266`). `include/ShoeCode.hpp` / `src/ShoeCode.cpp` / `tests/test_shoe_code.cpp` are NOT in scope: the shoe-code format must stay byte-identical, they are read-only references. `tools/visual_check/check_shoe_share.py` is NOT in scope: no visual script is written this round, the log line is the artifact.)

## Read first
- `include/ShoeShare.hpp` lines 1-69 (whole) — the paste-safety contract (:11-25) and the existing full-record producer `textFor` (:50); the seed-only producer goes next to it
- `src/ShoeShare.cpp` lines 1-60 — `textFor`'s shape and the refuse-don't-default reader style used in this namespace
- `include/ShoeCode.hpp` lines 1-99 (whole) — :11-15 records that the code is NOT a seed dump, and `kCodeLength`/`kAlphabet` are what makes the seed-only string format-distinct
- `include/ShoeImport.hpp` lines 1-62 (whole) — the existing untrusted-input decode path the paste feeds into; it is NOT changed
- `include/GameRecord.hpp` lines 191-237 — `ShoeRecord`: `shuffleSeed`, `shoeDecks`, `shoeCardCount`, `isContinuation`, `mode` (the fields the seed-only string may and may not carry)
- `tests/test_shoe_share.cpp` lines 1-289 (whole) — the file you extend; `makeRecord()` (:48-97) is the fixture, the `[Golden]` byte-identical-profile test (:231-287) is the shape to copy
- `include/Replay.hpp` lines 110-200 and 240-272 — the public share API (`copySelectedShoeToClipboard` :167, `getMode` :194) and the private `allShoes`/`historyEntries`/`selectedHistoryIndex` the inline accessor must read
- `src/Replay.cpp` lines 225-290 and 895-940 — the existing full-record copy (:260-283), the existing paste (:233-259) and the HistoryList key switch (:900-935); READ ONLY, this file is off-limits
- `src/ReplayView.cpp` lines 40-70 — the review screen's instruction line (:52) and status line; READ ONLY, off-limits
- `src/GameRenderer.cpp` lines 125-135, 1520-1600, 1945-1972 — the `AppMode::ReplayHistory` render row (:129-133), `drawShoeCodeEntry` (:1546-1596, hint line :1573), the pause-panel code hint (:1954-1969)
- `src/InputHandler.cpp` lines 20-40, 590-612, 885-950, 1570-1595 — the includes, the `AppMode::ReplayHistory` forward (:595-608), `processShoeCodeEntryEvents` (:891-947, Ctrl+V at :895-905), the pause `C` copy (:1574-1592)
- `include/GameRenderer.hpp` lines 118-155 — the named-row-table convention (`dailySummaryRows()`) that "a label resolves by name" means in this repo

NEVER open: `src/GameRenderer.cpp` whole (27,599 tok), `src/InputHandler.cpp` whole (17,697), `src/Game.cpp`, `include/Game.hpp` (16,703), `include/nlohmann/json.hpp` (~56k, larger than the whole window), `.summaries/0.4/CONTEXT.md`, `.summaries/0.5/NEXT_STEPS.md`, `.summaries/0.5/LEDGER.md`, anything under `build/`. Estimated ranged read ≈ 15,400 tok.

## Do exactly
1. **Write the failing tests FIRST and confirm they are red.** In `tests/test_shoe_share.cpp`, add five cases whose names carry the three gate tags verbatim (the gates run `ctest -R "ShoeShare:full:"`, `-R "ShoeShare:seedonly:"`, `-R "ShoeShare:paste:"`, so the tag must be a substring of the test name):
   - `ShoeShare:full: the full replay copy round-trips and is not the seed string`
   - `ShoeShare:seedonly: the seed-only copy carries the seed and nothing else`
   - `ShoeShare:seedonly: a Daily, a continuation and a guest shoe refuse the seed-only copy`
   - `ShoeShare:paste: the Load Shoe Code paste button resolves by name and fits the view`
   - `ShoeShare:paste: a truncated clipboard is refused with a reason and the profile stays byte-identical`

   They reference four symbols that do not exist yet — `shoeshare::seedOnlyText`, `shoeshare::kPasteButtonLabel`, `shoeshare::pasteButtonRect`, `shoeshare::sanitizeShoeCodePaste` — so the TU does not compile, the binary does not rebuild, and all three `-R` gates print no passing tests. **Run `cmake --build build -j4` and confirm the compile failure names those four symbols, then `ctest --test-dir build -R "ShoeShare:seedonly:"` and confirm it is red. Record the red output in RESULT.md before writing any production code.**
2. **Add the seed-only producer to `include/ShoeShare.hpp` + `src/ShoeShare.cpp`** as a second, separate, pure function — not a flag on `textFor`:
   `std::string seedOnlyText(const ShoeRecord& record);`
   Format (record it in RESULT.md as the answer to the open decision): one ASCII line, decimal, prefix `SHOE-SEED `, then `<decks>-deck `, then the seed in decimal — e.g. `SHOE-SEED 6-deck 424242`. It carries the seed and the deck count (rule 1: a seed rebuilds a shoe only together with its deck count) and NOTHING else — no rounds, no cards, no actions, no seat count, no mode, no dateKey. Return `""` for a continuation shoe (rule 2: `isContinuation`, `GameRecord.hpp:230-236`), a Daily (rule 8: `mode == ShoeMode::DailyChallenge`), and an `Imported` guest. It must never be a valid shoe code: the decoder rejects it on length (26) and on the `-`/space characters outside `kAlphabet` — assert `shoecode::decode(seedOnlyText(r)).ok == false` in the test.
3. **Add the paste helpers to the same pair** (pure, no SFML, no `Game&`):
   - `inline constexpr const char* kPasteButtonLabel = "Paste from clipboard";` (ASCII, U13)
   - `struct PasteRect { float x, y, w, h; };` and `PasteRect pasteButtonRect(float viewW, float viewH);` — one geometry function, derived from the view size, so the draw site and the click site cannot separate
   - `struct PasteText { std::string text; bool ok = false; std::string error; };` and `PasteText sanitizeShoeCodePaste(std::string_view clipboard);` — printable ASCII only, trims surrounding whitespace, refuses (ok=false, ASCII `error`) an empty clipboard and anything longer than `Constants::MAX_SHOE_CODE_INPUT` (64, `include/Constants.hpp:136`). It parses/filters, never mutates, and a refusal carries no text — a truncated paste must never reach a load.
4. **Wire the two copy actions on the review screen without touching `src/Replay.cpp` / `src/ReplayView.cpp`:**
   - `C` (full replay record) stays exactly as it is in `src/Replay.cpp:920-925` — do not move, rename or re-route it.
   - Add ONE inline public accessor to `include/Replay.hpp` (header-only, so `src/Replay.cpp` does not move): `const ShoeRecord* selectedShoeRecord() const` returning the selected row's record, `nullptr` when the list is empty, the index is out of range, or the entry's `index` is out of range.
   - In `src/InputHandler.cpp` at the `AppMode::ReplayHistory` / `ReplayPlaying` case (:595-608), before forwarding to `game.replay->processEvents`, intercept `sf::Keyboard::Key::S` when `game.appMode == AppMode::ReplayHistory && game.replay->getMode() == Replay::Mode::HistoryList`: call a **file-local static** function in `src/InputHandler.cpp` that reads `game.replay->selectedShoeRecord()`, calls `shoeshare::seedOnlyText`, and on non-empty writes it with `sf::Clipboard::setString` and logs the byte count (the artifact, same shape as `src/Replay.cpp:281`); on empty log the refusal and leave the clipboard exactly as it was. Consume the event and return. No new `InputHandler.hpp` member.
   - In `src/GameRenderer.cpp` at the `AppMode::ReplayHistory` table row (:129-133), call a **file-local static** `drawReplayShareKeys(Game&)` after `g.replay->draw()`. It draws two ASCII labels in world units from `worldSizeOf(game)`, right-aligned at `world.x - 40.f`, at `0.035f * world.y` and `0.075f * world.y`, size 16: `"C: copy the full replay"` and `"S: copy the shuffle seed only"`. Two names, on screen, clear of `ReplayView`'s title (window px 60,30), instruction (60,70), status (60,92) and the rows from y=120.
5. **Add the paste button to Load Shoe Code** (the review screen gets NO new paste — `Replay`'s existing `V` paste at `src/Replay.cpp:927` is milestone 4a's and stays):
   - In `drawShoeCodeEntry` (`src/GameRenderer.cpp:1546-1596`), draw a box + label from `shoeshare::pasteButtonRect(w, h)` and `shoeshare::kPasteButtonLabel`, using `game.window.getSize()` — the same window-pixel basis this screen already uses (:1554, documented :1520-1523). Do not re-base this screen; that is A3/U14 work, not this round.
   - In `processShoeCodeEntryEvents` (`src/InputHandler.cpp:891-947`), add a `sf::Event::MouseButtonPressed` branch: map the click into the same basis, hit-test `shoeshare::pasteButtonRect`, and on a hit run `shoeshare::sanitizeShoeCodePaste(sf::Clipboard::getString().toAnsiString())`. On `ok`: `game.shoeCodeEntryClear()` then append the sanitized characters, and clear the status. On refusal: `game.setShoeCodeEntryStatus(result.error)` and leave the buffer untouched. **The paste REPLACES the buffer** — a truncated clipboard must never concatenate with a stale partial code.
   - Route the existing Ctrl+V path (:895-905) through the SAME `sanitizeShoeCodePaste`, so key and button cannot drift into two paste behaviours.
6. **Re-run the full suite:** `cmake --build build -j4 && ctest --test-dir build --output-on-failure`, then `ctest --test-dir build -N | tail -1` and the four gates: `ctest --test-dir build -R "ShoeShare:full:"`, `-R "ShoeShare:seedonly:"`, `-R "ShoeShare:paste:"`, and `grep -q seedOnly include/ShoeShare.hpp`. Write RESULT.md with: the red-first output, the seed-only format string, the two copy bindings (`C` full replay, `S` seed-only) and the paste binding (on-screen button + Ctrl+V), the final test count, and the Daily/continuation refusal proof.

## Acceptance
- All three tagged groups went **red first** (named in step 1, compile failure naming the four missing symbols) and are green: `ctest --test-dir build -R "ShoeShare:full:"`, `-R "ShoeShare:seedonly:"`, `-R "ShoeShare:paste:"` each print `100% tests passed`.
- `grep -q seedOnly include/ShoeShare.hpp` is green because of the `seedOnlyText` **declaration**, not a comment.
- The two copy strings come from two distinct named producers (`shoeshare::textFor` and `shoeshare::seedOnlyText`) and both are named on the review screen; the seed-only string carries the seed + deck count and no hand data, no seat count, no mode, and `shoecode::decode` refuses it.
- The Daily shoe, a continuation shoe and an Imported guest all refuse the seed-only copy (empty string); the existing shoe-code encode refusal for Daily/continuation (`tests/test_shoe_code.cpp:499`) still passes untouched, and the Daily summary screen's `Copy shoe` row (`src/InputHandler.cpp:967-997`) still copies the record — do not "fix" it.
- The Load Shoe Code screen has a clickable paste button whose label and rect come from `shoeshare`; a truncated clipboard is refused with an ASCII reason, the buffer keeps its previous text, and the saved profile is **byte-identical**.
- The two pre-existing green checks stay green: the `paste` token is present in `src/GameRenderer.cpp`, and `ctest --test-dir build -N | grep -c "Test *#"` is ≥ 608 (it reads 631 at `7d057c3`; the floor is the harness's, never a number you write).
- Full suite green at ≥ the starting count; `git status --porcelain` shows only the six scope files (plus the orchestrator's own `.summaries/0.6/LEDGER.md`, `PHASE_LEDGER.md`).

## Guardrails
- Gates RUN cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. Counting tests is never the gate (trap 32); the `-ge 608` floor is the harness's, measured at `af48711`.
- 2 of 6 checks are ALREADY green — do not rebuild, rewrite, rename or tidy anything that satisfies them (the `paste` token at `src/GameRenderer.cpp:1573`, the suite floor).
- The token `seedOnly` must appear in `include/ShoeShare.hpp` ONLY as the function declaration; in prose there write "the seed-only copy" (the hyphenated form does not contain the token).
- Clipboard text is input from ANOTHER MACHINE: the paste path parses and filters, never mutates, never truncates into a load, and one bad paste must never reach the profile loader's relocate-the-whole-profile recovery (`include/ShoeShare.hpp:11-25`).
- The shoe-code format is FROZEN: `include/ShoeCode.hpp`, `src/ShoeCode.cpp`, `tests/test_shoe_code.cpp` are read-only this round; the seed-only string is a NEW separate producer, and the two formats stay distinct.
- Append, never insert: no `AppMode`, `MenuOption`, `Tab` or `ShoeMode` value is added, moved or renumbered this round.
- One engine, one RNG: no new RNG, no second engine; seed reads go through the record's `shuffleSeed`, never a re-shuffle.
- New strings reaching `sf::Text` are ASCII only (U13). The review-screen overlay is world-unit derived from `worldSizeOf(game)`; the shoe-code entry screen keeps its documented window-pixel basis — do not re-base it.
- Any test touching a real profile runs under `test_support::IsolatedHome`; **no per-test `$HOME` guard**; never touch `~/.local/share/blackjack/saves/`.
- Headless-first: the new producers are pure (no window, no `Game&`, no filesystem, no SFML clipboard) so `tests/test_shoe_share.cpp` can reach them; the clipboard write stays in `src/InputHandler.cpp`.
- Read budget: only the ranges above; never open a whole large file listed under "NEVER open".

## Do NOT touch
- include/Deck.hpp
- src/Deck.cpp
- src/StatsDashboard.cpp
- src/Replay.cpp
- src/ReplayView.cpp
- include/Game.hpp
- src/PlayerProfile.cpp
- include/Serialization.hpp
- include/nlohmann/json.hpp
- .summaries/0.4/CONTEXT.md
- .summaries/0.5/NEXT_STEPS.md
- .summaries/0.5/LEDGER.md

Also off-limits this round (not in scope, do not edit): `include/ShoeCode.hpp`, `src/ShoeCode.cpp`, `include/ShoeImport.hpp`, `src/ShoeImport.cpp`, `include/GameRenderer.hpp`, `include/InputHandler.hpp`, `include/LayoutDump.hpp`, `CMakeLists.txt`, `tools/visual_check/**`.

## Carry over
- Seed-only format decided and recorded in RESULT.md: `SHOE-SEED <decks>-deck <decimal seed>` (decimal, prefix, one line) — the operator asked for the copies and the paste button, not for these bindings.
- Bindings shipped: review screen `C` = full replay record (unchanged, `src/Replay.cpp:920`), `S` = seed-only (new, `src/InputHandler.cpp`); Load Shoe Code = on-screen paste button + Ctrl+V, both through `shoeshare::sanitizeShoeCodePaste`.
- `include/Replay.hpp` gained ONE header-only accessor (`selectedShoeRecord()`) so `src/Replay.cpp` stayed untouched — C3b owns `src/Replay.cpp` / `src/ReplayView.cpp` next; keep it that way.
- `src/ReplayView.cpp:52` still advertises only `C: copy shoe  *  V: paste shoe`; the two new names are drawn by the `GameRenderer` overlay, not by ReplayView. Folding them into ReplayView's instruction line is C3b's file, not this round's.
- `tools/visual_check/check_shoe_share.py` was NOT updated: the paste button has no on-screen check this round; the proof is the copy log line (byte count) plus the pure tests. A visual pass over the two copy labels and the paste button is the cheap next step.
- The Daily summary screen's `Copy shoe` row (record, not seed) is deliberately unchanged — a record share is allowed for a Daily, a seed share is not (rule 8).
