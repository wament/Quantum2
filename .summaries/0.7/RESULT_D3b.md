# RESULT: D3b — leak ledger proven Regular-career-only; every writer into the record enumerated

## What changed (file:line)

- `tests/test_leak_report.cpp:1536-1541` — the ONE edit this round. The `replay` block of
  the per-session-table case took the exit with `persistsProgress()` left ON, so the game's
  own in-progress **Regular** shoe was booked into that session's career file and the row
  read `career_shoes=1 leak_rows=1` instead of `0 0`. Every other non-Regular block in the
  same case takes the exit with the ONE write predicate off (`write_rounds_book_none`
  restores it to true at :1316, which is why it was on). A shared/replay shoe never reaches
  the booking path -- the paste lands in the ephemeral `sharedShoes` list -- so the block
  now mirrors the drill (:1483) and fork (:1498) idiom: `game.setPersistsProgress(false);`
  before `game.persistOnExit();`. No other line in the file was touched.
- `src/StatsDashboard.cpp:736` (reader's mode gate) and `src/StatsDashboard.cpp:887-890`
  (the definition) and `include/StatsDashboard.hpp:56-59` (the declaration) — already on
  disk from the preserved D3b attempt (`git apply --exclude=tests/test_leak_report.cpp` of
  `work.patch`); verified byte-correct this round, not rewritten.

## Test counts

- Suite before this round: **786 discovered, 785 passed, 1 failed** (the gate command's
  failure was `Test #627: Leaks:source: the per-session table -- rows appear only for
  Regular career play`).
- Suite after: **786 discovered, 786 passed, 0 failed** — `100% tests passed, 0 tests failed
  out of 786`.
- Tagged subset: `ctest --test-dir build -R "Leaks:source:"` → **12 of 12**,
  `100% tests passed, 0 tests failed out of 12` (was 11 of 12).
- Count source: `ctest --test-dir build -N -E Bench | grep -c 'Test *#'` → `786`
  (at or above the 775 measured at HEAD `9d2218d`; the floor 686 at `c815905` is the
  harness's number, never the coder's).

## Exact commands run and exit codes

```
ctest --test-dir build -R "Leaks:source:" --output-on-failure   -> 1   (92%, 1 failed: #627)
cmake --build build -j7                                         -> 0
ctest --test-dir build -R "Leaks:source:" --output-on-failure   -> 0   (100%, 0 of 12 failed)
ctest --test-dir build -j20 --output-on-failure -E Bench        -> 0   (100%, 0 of 786 failed)
ctest --test-dir build -N -E Bench | grep -c 'Test *#'          -> 0   (prints 786)
```

The full-suite leg exceeds the tool's 30 s wall clock, so it was run detached into
`/tmp/t.log` and polled; the verdict line read `100% tests passed, 0 tests failed out of 786`.
The gate command `cmake --build build -j10 && ctest --test-dir build -j25 --output-on-failure -E "Bench"`
now exits 0.

## Red-first evidence

The red-first state was reproduced cheaply rather than by re-breaking the tree: strip the
declaration from the header, compile the TU syntax-only, restore the header byte-identically
(`cmp` confirmed identical). Command:

```
cp include/StatsDashboard.hpp /tmp/hdr.bak
sed -i '/bool leakSourceExcluded(ShoeMode mode);/d' include/StatsDashboard.hpp
g++ -fsyntax-only -std=c++17 -I include -I /usr/local/include \
    -I build/_deps/catch2-src/src -I build/_deps/catch2-build/generated-includes \
    tests/test_leak_report.cpp ; echo COMPILE_EXIT=$?
cp /tmp/hdr.bak include/StatsDashboard.hpp
```

Compiler error naming the predicate (`COMPILE_EXIT=1`):

```
tests/test_leak_report.cpp:1412:27: error: 'leakSourceExcluded' is not a member of 'statsdashboard'
 1412 |     CHECK(statsdashboard::leakSourceExcluded(ShoeMode::Regular) == false);
```

`ctest -R` matching nothing at HEAD (the twelve cases do not exist there):
`git show HEAD:tests/test_leak_report.cpp | grep -c 'Leaks:source:'` → `0` (grep exit 1),
i.e. `ctest --test-dir build -R "Leaks:source:"` printed `No tests were found!!!` at HEAD.

## The per-session table (printed by case 2, verbatim)

```
SESSION[regular] career_shoes=1 leak_rows=1
SESSION[daily] career_shoes=0 leak_rows=0
SESSION[tournament] career_shoes=0 leak_rows=0
SESSION[drill] career_shoes=0 leak_rows=0
SESSION[fork] career_shoes=0 leak_rows=0
SESSION[guest] career_shoes=0 leak_rows=0
SESSION[replay] career_shoes=0 leak_rows=0
SESSION[replay] career_shoes=0 leak_rows=0
SESSION[lab] career_shoes=0 leak_rows=0
```

The second `replay` row is the in-memory profile view (`print_session_record`) that proves
the parsed paste is stamped `Imported` and lands nowhere; the first is the on-disk session.
`m > 0` only for the Regular human session. The 5-seat shoe where only seats 1-4 deviate
yields zero rows; the continuation shoe yields zero rows; the same hand routed as Regular
prices exactly one row (the non-vacuity tail).

WRITERS:
- `Game::bookShoeProgress()` → `PlayerProfile::addShoeRecord` — **INCLUDED** (the ONE booking path; gated by `persistsProgress()`).
- `Game::persistOnExit()` and the shoe-boundary sites in `src/Game.cpp` (mid-shoe reshuffle, end-of-shoe) — **INCLUDED** (they call the same path).
- `PlayerProfile::addCareerShoe()` — **INCLUDED** (the career append; fills `rounds` from `currentHistory`).
- `PlayerProfile::addRoundRecord()` (the round-level writer into `currentHistory`) — **INCLUDED for Regular**, gated by `persistsProgress()` for every other session.
- `Game::startNewShoeWith()` / `SessionLifecycle::startNewGame()`'s `mode = Regular` stamp — **INCLUDED** (the only producer of career shoes).
- `PlayerProfile::addShoeRecord()` the router — **EXCLUDED** by structure: DailyChallenge → `dailyShoes`, Tournament → `tournamentShoes`, Multiplayer → its own vector, Imported → NOTHING.
- `SessionLifecycle::commitDailyResult()` — **EXCLUDED** (routes on `mode == DailyChallenge`).
- `SessionLifecycle::commitTournamentShoe()` — **EXCLUDED** (routes on `mode == Tournament`).
- `SessionLifecycle::startDailySession()`'s `career.beginDailyShoe(...)` write — **EXCLUDED** (Daily fields, never `longHistory`).
- `SessionLifecycle::startTournamentSession()` / `startDailySession()` / `startImportedSession()` mode stamps — **EXCLUDED**.
- `shoeshare::parse()`'s mode stamp — **EXCLUDED** (forces `Imported`; the paste's own mode is never read).
- `Replay::importSharedShoeFromClipboard()` — **EXCLUDED** (pushes into the ephemeral `sharedShoes` list, never a profile).
- Strategy-Trainer drill / Counting branch (`drill::liveDrill()`, armed in `InputHandler::processTrainerEvents`) — **EXCLUDED** (owns its shoe and practice stack, never `Game::confirmBet`, session sets `persistsProgress(false)`, restored by `returnToMainMenu`).
- Decision Fork (`src/DecisionFork.cpp`'s own `Game` with `setPersistsProgress(false)`) — **EXCLUDED**.
- Simulation Lab (`Game::startSimulationLabSession`'s gate + its own opt-in history file) — **EXCLUDED** (never the career record).
- `SessionLifecycle::rememberTableSettings()` / `applySavedTableSettings()` — **EXCLUDED** (rules/preferences on the profile, not the record).
- `PlayerProfile::addShoeRecord()`'s public career branch — **UNGATED**: it is public and fires on `mode == Regular` with no session gate, so any caller that stamps a Regular record lands in the ledger. No production session does this today (the mode is stamped where the shoe is created) and the cases above prove it. Recorded as a follow-up item; NOT fixed here.

## OPEN_DECISIONS

1. **The UNGATED writer (milestone 3, its OWN item — not fixed here).** `PlayerProfile::addShoeRecord()`'s
   public career branch is the only write path with no session gate: it routes on the record's
   own `mode`, so a caller that stamps `Regular` lands in `longHistory` regardless of which
   session it is in. No production session does this today because the mode is stamped where
   the shoe is created (`src/Game.cpp:1288-1312` stamps `Regular` only at the shared shoe
   boundary; the Daily/Tournament/Imported starters stamp their own). The follow-up item is a
   writer-side gate; this item adds proof, not a second filter, so nothing was changed.
2. **The Progress tab's picker vs the Leaks tab's ledger (operator decision 2026-11-28, D3b-1 = (a)).**
   Leak rows come from **Regular career play ONLY**. A drill deviation is a lesson, not a leak.
   `shoesForSource` (`src/StatsDashboard.cpp:79-91`) offers Career / Daily / Tournament for the
   Progress tab while the Leaks tab reads the career ledger only; that asymmetry is the intent,
   not an oversight. If a future item ever offers leaks per source it must reuse `HistoryBrowser`
   and name the mode -- not add a second source model.
3. **The decision I had to make without asking (rule 10).** The `replay` block of the per-session
   table needed a write-predicate state. I chose `setPersistsProgress(false)` before
   `persistOnExit()` rather than dropping the `persistOnExit()` call, because the other six
   non-Regular blocks in the same case all take the exit with the predicate off and the
   comment above the case says every row must describe that session alone. Dropping the call
   would have left the session's own shoe unbooked by omission instead of by the gate, which
   is the weaker proof. Reason recorded here; no question was asked (the run is headless).

## Still red

Nothing. Full suite `100% tests passed, 0 tests failed out of 786`; the four gate checks
`grep -q leakSourceExcluded src/StatsDashboard.cpp`, `ctest -R "Leaks:source:" | grep -q "100% tests passed"`,
and `grep -q "Leaks:source:" tests/test_leak_report.cpp` all pass. The fourth,
`grep -q "^WRITERS:" RESULT.md`, passes only after the harness folds this fragment into root
`RESULT.md` — the WRITERS: line above is at column 0 in this fragment, and root `RESULT.md`
was not written by the coder (rule 8 / guardrail 115).

## Left to the driver (rule 8: no git mutation by the coder)

Commit message: `test(D3b): leak ledger proven Regular-human-only; every writer enumerated`.
`git status --porcelain` shows this round's edits in the three scope source files
(`src/StatsDashboard.cpp`, `include/StatsDashboard.hpp`, `tests/test_leak_report.cpp`) plus
the harness's own `.summaries/0.7/{LEDGER,PHASE_LEDGER,TASK}.md`, which the coder did not touch.

## Carry over

Follow-up items handed on, in order: (1) the UNGATED public `PlayerProfile::addShoeRecord()`
career branch (writer-side gate, its own item); (2) D3c — never flag a forced action, never
accuse a split hand; (3) D3d — the record's split / forced-action signal plus save/load
migration. The operator should raise this item's TIMEOUT to 5400: both prior legs ran out of
budget before writing the report, and this leg's full-suite leg alone exceeds 30 s.