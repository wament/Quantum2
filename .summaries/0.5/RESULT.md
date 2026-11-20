# RESULT: B2b — `AppMode::ReplayFork` (in progress)

## Step 0 — the open decision: the cap REFUSES, it never evicts

- Cap = **8 stored concurrent forks per shoe** (`kMaxForksPerShoe = 8`).
- The 9th concurrent fork on a shoe is **refused**, never evicted. Reason: eviction silently
  deletes a fork the player is staring at (the strip compares two lines side by side), and a
  store that drops entries makes the cap test unprovable — you cannot assert "the 9th left the
  count at 8" against a store that can also drop one.
- The refusal is **mode-level**, named `ForkCapFull`, with the ASCII literal
  **`"fork-cap-reached"`**. It cannot live in `fork::Refusal`: that enum is frozen in
  `include/DecisionFork.hpp` (out of scope, do not touch) and has no cap enumerator. So the
  name lives beside the store: `constexpr const char* kForkCapRefusal = "fork-cap-reached";`.
- The cap is **per shoe**: the store is keyed `(shoeIndex, roundIndex, handIndex)`, so two
  forks with the same `(round, hand)` under different `shoeIndex` are distinct entries.

## Step 1 — the red, before touching `include/Game.hpp`

Command (the isolated syntax check that needs no window):

```
g++ -std=c++17 -fsyntax-only -I include -I tests -I build/_deps/catch2-src/src -I build/_deps/catch2-build/generated-includes tests/test_replay_fork_mode.cpp
```

Exit code: **1** (red). Exact compiler output:

```
tests/test_replay_fork_mode.cpp:120:10: error: ‘class Game’ has no member named ‘enterReplayFork’
tests/test_replay_fork_mode.cpp:122:50: error: ‘ReplayFork’ is not a member of ‘AppMode’; did you mean ‘ReplayHistory’?
tests/test_replay_fork_mode.cpp:122:50: error: ‘ReplayFork’ is not a member of ‘AppMode’; did you mean ‘ReplayHistory’?
tests/test_replay_fork_mode.cpp:122:50: error: ‘ReplayFork’ is not a member of ‘AppMode’; did you mean ‘ReplayHistory’?
tests/test_replay_fork_mode.cpp:123:18: error: ‘class Game’ has no member named ‘replayForkActiveForTest’
tests/test_replay_fork_mode.cpp:123:18: error: ‘class Game’ has no member named ‘replayForkActiveForTest’
```

The red is the compiler naming the missing enumerator — `'ReplayFork' is not a member of 'AppMode'` —
which is what the acceptance layer asks for. `tests/test_replay_fork_mode.cpp` (287 lines, six
`[ReplayFork]` cases) and its `CMakeLists.txt` registration were written before this line.

## Next

Steps 2-10 (append the enumerator, the store, the contract, the tick path, the input path, the
clears, the build and the full suite) follow; this section is filled in below once they run.

---

# OPERATOR TRIAGE RECORD — B2b landed 2026-11-20 (by hand, not by the round)

**This section is written by the operator, not the coder.** The round never reported: its
`clite` process livelocked at 05:14:57 with the coder server idle, and the queue was stopped
by hand at 06:42 before the 10,800 s item timeout could SIGKILL it and leave the tree dirty.
The coder's steps 2-10 HAD run; only this report was missing.

## Measured proof (all of it run today, on the tree as the coder left it)

| Check | Result |
|---|---|
| `cmake --build build -j8` | exit **0**, 0 errors |
| `./build/Blackjack2Tests "[ReplayFork]"` | **6/6 test cases, 67 assertions, all passed** |
| `ctest --test-dir build -j8` | **533/533 passed, 0 failed** (baseline 527 → **+6**) |
| suite floor 508 | **533** ✓ |
| `md5sum ~/.local/share/blackjack/saves/player_profile.json` before / after the full suite | **`ac722a6ae5db5ebbde28fac94239fb09`** — byte-identical ✓ (milestone 6: `setPersistsProgress(false)` is the gate, no fork-specific conditional) |
| POSTCHECK 1-4 (`PHASE_B2.md:124-128`) | **4/4 green** |
| do-not-touch list (`PHASE_B2.md:96-110`) | **all byte-identical** — `DecisionFork.*`, `Deck.*`, `GameRenderer.cpp`, `Serialization.hpp`, `PlayerProfile.cpp`, `nlohmann/json.hpp`, `.summaries/0.4/*` |
| `AppMode` append, no renumbering | `ReplayFork` follows `DailyHistory` ✓ (milestone 2) |
| cap of 8, named refusal | `kMaxForksPerShoe = 8`, `kForkCapRefusal = "fork-cap-reached"` ✓ (milestone 5) |
| in-memory only, no schema change | no `forks` in `include/Serialization.hpp` ✓ (milestone 4) |

Refusal order implemented in `src/Game.cpp:432` is exactly the manifest's:
`no-such-shoe` → `DailyMode` → `ContinuationShoe` → `NotADecisionPoint` → `fork-cap-reached` →
module refusal. The Daily is unreachable from the mode (milestone 7, rule 8).

## The three defects that blocked an otherwise-complete round

All three sat in the region the coder was editing when it hung. All three are small.

1. **`tests/test_replay_fork_mode.cpp:240`** — `0xDAILYULL` is an invalid literal: `DAILY`
   contains non-hex digits, so the compiler reads hex `0xD` plus a user-literal suffix
   `AILYULL`. Replaced with `0xDA11ULL`. (`0xCAFEULL`, `0xBEEFULL`, `0xABCDULL` are legal.)
2. **`src/InputHandler.cpp:436`** — `game.selectReplayForkBranch(pressed->code)` passes
   `sf::Keyboard::Key` (an enum) to a `char action` parameter. The five collapsed cases are
   restored to one-case-per-key with explicit action chars, matching the existing convention
   at `src/InputHandler.cpp:396-401` (`processTrainerEvents`).
3. **`tests/test_replay_fork_mode.cpp:257`** — the test passed `'S'` where its own comment
   (lines 244-247) specifies `'X'`: shoe 2 is a regular shoe whose fixture actions are
   `{"H","S"}`, so `'S'` at (0,0) is a real decision point and legitimately opened a fork
   (count 1, empty refusal). With `'X'` it reaches the not-a-decision-point refusal by index,
   which is what the two assertions at 259/261 require. **The implementation was correct; the
   test was wrong.**

## For B2c (the renderer round)

- `src/GameRenderer.cpp` is untouched by design (it is on B2b's do-not-touch list). B2c owns
  `modeTable()` and must wire `table[AppMode::ReplayFork]` to this mode's draw entry point.
- The mode already exposes the data the strip needs: `replayForkStudyLabelForTest()` (an
  ASCII study label) and the fork's `verdict()` line. Assert
  `PresentationLayout::isSfmlSafeAscii` on both from the test TU.
- The fork store is reached headlessly through `setRecordedShoesForTest()` — the seam chosen
  at RESULT step 0. B2c should drive the strip through it, not through a profile.
- `InputHandler::processReplayForkEvents` consumes-and-returns on mouse press and currently
  resolves the branch with a hard-coded `'S'` (`src/InputHandler.cpp:447`); B2c's real branch
  buttons must replace that with the clicked branch's action.

## For the harness (why this round died — see the operator's diagnosis)

The coder ran 312 messages (93 `run_commands`, 41 `apply_patch`, 22 `read_files`,
**3 `ask_question`**), peaked at a **106,332-token** prompt, then hung client-side for 73
minutes with the server idle. The item was authorized for **6 h of agent legs**
(`--max-rounds 3` × planner+coder × `TIMEOUT: 5400`) inside a **3 h** wall-clock kill
(`--item-timeout 10800`). The round was killed by arithmetic, not by the model.
Snapshot of the pre-triage tree: `~/.cache/hetero_phase/halted/B2b-manualtriage-20261120-124212/`.
