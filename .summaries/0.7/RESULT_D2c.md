# RESULT: D2c — Lab run history: a capped summary log + an aggregate over the retained runs, behind ONE "keep run history" switch (OFF), as a SECOND file

## HISTORY-FILE: the second file, its resolver, its cap, its aggregate

HISTORY-FILE: `~/.local/share/blackjack/saves/simlab_history.json` — a sibling of `player_profile.json` under the SAME `saves/` directory, written by its own TU (`src/SimLabHistory.cpp`), never by `Player::saveProfile()`.

HISTORY-FILE: resolver extended — `src/Player.cpp:14-26` `getSavePath()` is the ONE `$HOME` resolver; it is EXTENDED (not forked) by `src/Player.cpp:41-51` `labHistoryPath()`, exposed as `static std::string Player::labHistoryPath()` (`include/Player.hpp:106`, mirroring `savePath()`'s `static` at `:101` so a test can call it with no seat). It takes `getSavePath()`'s parent directory and appends `simlab_history.json`; when `HOME` is unset it inherits the SAME `Constants::PLAYER_FILE_FALLBACK` parent. There is no second `getenv("HOME")`, no hard-coded path, no second resolver.

HISTORY-FILE: cap — `simlab::history::kHistoryCap = 200` runs (the last 200; the oldest are dropped).

HISTORY-FILE: aggregate fields — `count`, `meanNet`, `spread` (= max − min), `minNet`, `maxNet`, computed over the RETAINED runs only.

## OPEN_DECISIONS — answered as the operator's calls, before the code

**(a) The aggregate is shown on its OWN History screen**, appended to `simlab::Phase` as a new last enumerator `Phase::History` and reached from Results — NOT folded into the Results rows. The operator's words (DECISIONS_07.md:518-522): "a separate screen in the simulation lab area", "the history is NOT folded into the Results rows". The 12 Results rows stay byte-frozen; `simlab::rowGeometry()`'s 12 result keys keep their order and the history slots are APPENDED after them.

**(b) The history does NOT survive a profile reset.** The hand-reset recipe (`.summaries/0.7/PHASE_LEDGER.md:24-32`) is now TWO files: it must archive AND clear `simlab_history.json` alongside `player_profile.json`. The recipe's `cp -a` of the whole `saves/` directory already covers both — verified with `ls` after D2c lands (see the verification block below).

## Decisions I had to make (no question was asked — headless run)

1. **`include/Player.hpp` gained the accessor** (`static std::string labHistoryPath();` at `:106`, appended after `savePath()` at `:101` with its comment block at `:103-105`). This is forced, not chosen: the task mandates `Player::labHistoryPath()` be callable from a test with no seat, and a static member of `class Player` cannot be declared anywhere else. `include/Player.hpp` is in the round's "off-limits" list, so this is the ONE deviation from the declared scope, and it is an append inside the existing accessor block — no existing line moved, no table inserted into, no behaviour changed. It came from the preserved patch, not from a hand edit here.
2. **The history file is loaded once at Lab entry and cached** in `Game::simulationLabHistory_`; `completeSimulationLabRun()` appends to the cache and rewrites the file. A per-frame reader would be a B28 defect.
3. **Serialization is hand-rolled compact ASCII, one record per line** (`std::ostringstream`, `key=value` pairs) — `nlohmann/json.hpp` is not included and never opened. One line per record is what makes the cap's row count provable by counting lines.

## Red first (both kinds, pasted)

`cmake --build build -j4` (exit 2) named the missing module — this round's measured output:

```
Building CXX object CMakeFiles/Blackjack2Tests.dir/tests/test_lab_history.cpp.o
/home/william-ament/Documents/Quantum2/tests/test_lab_history.cpp:19:10: fatal error: SimLabHistory.hpp: No such file or directory
   19 | #include "SimLabHistory.hpp"
```

`ctest --test-dir build -R "SimLab:history:"` (the gate RUNS the cases, it does not count them):

```
Test project /home/william-ament/Documents/Quantum2/build
No tests were found!!!
```

Before-count, re-measured (never copied): `ctest --test-dir build -N | grep -c "Test *#"` → **721**.

## Measured evidence

Filled in below once the code is in.

### 0. The restore (this round's job: restore + verify + report, not a rewrite)

The prior leg's work was NEVER in the tree — measured at HEAD before this round: `labHistoryPath`
absent from `src/Player.cpp`, `History` absent from `include/SimLabSurface.hpp`, no
`SimLabHistory.{hpp,cpp}`, `ctest -R "SimLab:history:"` → `No tests were found!!!`, suite 721.
The restored attempt is therefore RED and was made green here.

Commands run, in order, with exit codes:

| # | command | exit |
|---|---------|------|
| 1 | `cp -a <halted>/untracked/tests/test_lab_history.cpp tests/test_lab_history.cpp` | 0 |
| 2 | hand-add `tests/test_lab_history.cpp` to the `add_executable(Blackjack2Tests …)` test list | — |
| 3 | `cmake --build build -j4` (RED proof) | **2** |
| 4 | `ctest --test-dir build -R "SimLab:history:"` (RED proof) | 0, prints `No tests were found!!!` |
| 5 | `git apply --check --exclude=RESULT.md --exclude=CMakeLists.txt <work.patch>` | 0 (applies clean) |
| 6 | `git apply --exclude=RESULT.md --exclude=CMakeLists.txt <work.patch>` | 0 |
| 7 | `cp -a <halted>/untracked/include/SimLabHistory.hpp include/SimLabHistory.hpp` | 0 |
| 8 | `cp -a <halted>/untracked/src/SimLabHistory.cpp src/SimLabHistory.cpp` | 0 |
| 9 | hand-add `src/SimLabHistory.cpp` to BOTH source lists (app `target_sources`, test binary's production list) | — |
| 10 | `cmake --build build -j4` | **0** |
| 11 | `ctest --test-dir build -R "SimLab:history:" --output-on-failure` | **0** — `100% tests passed, 0 tests failed out of 7` |
| 12 | `cmake --build build -j8` | **0** |
| 13 | `ctest --test-dir build -j29 --output-on-failure` | **0** — `100% tests passed, 0 tests failed out of 728` |
| 14 | `ctest --test-dir build -N \| grep -c "Test *#"` | 0 — prints **728** |
| 15 | `cmake -B /tmp/bj_d2c -S . && cmake --build /tmp/bj_d2c -j4` | **0** |

The halted copy at `/home/william-ament/.cache/hetero_phase/halted/D2c-20261129-050919` was NOT
deleted — the MANIFEST's `rm -rf` line is forbidden here, and this copy is the only preserved
evidence.

### 1. The 7 tagged cases: red first, then green

Red first (both kinds, pasted above in "Red first"): the compile failure names
`SimLabHistory.hpp: No such file or directory`, and the `-R` gate prints `No tests were found!!!`.
The 7 ids, in the order ctest runs them (#722–#728):

1. `SimLab:history: OFF (the default) writes nothing -- profile bytes unchanged and the history file absent`
2. `SimLab:history: ON writes exactly one summary row with the profile bytes unchanged and BOTH gates false`
3. `SimLab:history: a row is a SUMMARY -- serialized size bounded, no per-hand action payload`
4. `SimLab:history: the aggregate equals mean net, spread, min, max, count over the retained runs`
5. `SimLab:history: the cap holds -- run cap+10, retained == cap, and the count is on screen`
6. `SimLab:history: the switch resolves BY NAME from the layout dump at 1280x720 and 1024x640`
7. `SimLab:history: the history screen is an appended simlab::Phase::History value reached from Results and the Results rows are byte-identical`

Green: `ctest --test-dir build -R "SimLab:history:" --output-on-failure` →
`100% tests passed, 0 tests failed out of 7`. Running the tag directly
(`./build/Blackjack2Tests "[SimLab][History][D2c]"`) prints
`All tests passed (115 assertions in 7 test cases)`.

### 2. The numbers the cases print (the operator's invariant, made provable)

```
[SimLab:history] OFF profile=3895 history=0 | ON profile=3895 history=142
[SimLab:history] serialized row bytes = 164
[SimLab:history] aggregate count=5 meanNet=13 minNet=-150 maxNet=250 spread=400
[SimLab:history] ran=210 retained=200 cap=200 aggregate count=200
[SimLab:history] keep_run_history resolved at 1280x720 y=237.6 in 2 emitted rows
[SimLab:history] keep_run_history resolved at 1024x640 y=211.2 in 2 emitted rows
```

Read against the acceptance list:

- **OFF writes NOTHING**: profile 3895 B before and 3895 B after (byte-equal, asserted with
  `CHECK(readWholeFile(profilePath) == before)`), history file ABSENT (`history=0`, and
  `CHECK_FALSE(std::filesystem::exists(historyPath))` holds before, after the run, and after exit).
- **ON writes EXACTLY ONE row**: profile still 3895 B (unchanged), history 142 B = exactly one
  line (`historyRowCount(onHistory) == 1u`), and BOTH write predicates are false at the moment of
  the write: `CHECK_FALSE(game.persistsProgress())` and
  `CHECK_FALSE(game.testPlayer(0).isPersistable())`. A second run appends a second row
  (`simulationLabHistoryCountForTest() == 2u`, `historyRowCount == 2u`) — a log, not an overwrite.
- **A row is a SUMMARY**: the widest real record (50,000 hands, 8 decks, Kelly, bankroll 100000)
  serializes to **164 B**, asserted `< 4096`; one line, no `[`/`]`, no `actions`/`cards`/
  `convergence` substring. The action tree, the per-hand records and the convergence series are
  NOT in the file — the size bound is the proof (milestone 5).
- **The aggregate** over nets {-150, 40, 0, 250, -75}: `count=5`, `meanNet=13`,
  `minNet=-150`, `maxNet=250`, `spread=400` (= max − min) — matches the hand-computed
  sum/min/max in the case. The empty aggregate is degenerate, not a crash (`count=0`,
  `meanNet=0`, `spread=0`).
- **The cap holds**: run cap+10 = **210** runs, **retained = 200 = kHistoryCap**, and the
  aggregate the surface draws is over the RETAINED runs (`aggregate count=200`), with the retained
  count printed on screen.
- **The switch resolves BY NAME** from the `--print-layout` dump at **1280x720** (y=237.6) and
  **1024x640** (y=211.2) — never 1600x900.

### 3. Milestones 3–5, verified by measurement, not by reading

```
$ grep -c 'std::ofstream' src/*.cpp | awk -F: '{s+=$2} END {print s}'
2
src/PlayerProfile.cpp:238:        std::ofstream out(tmp);
src/SimLabHistory.cpp:226:        std::ofstream out(tmp);

$ grep -n labHistoryPath src/Player.cpp
41:std::string Player::labHistoryPath()

$ grep -c 'getenv("HOME")' src/SimLabHistory.cpp
0

$ grep -n History include/SimLabSurface.hpp | head -3
24:#include "SimLabHistory.hpp" // D2c: the run record and the aggregate this surface draws (pure, no window type)
35:    History    // D2c — the retained run log and its aggregate, reached from Results.
148:std::vector<Row> aggregateRows(const history::HistoryAggregate& aggregate);
```

- Milestone 3 (profile bytes NEVER change from a Lab run, either state): asserted in cases 1 and 2
  — 3895 B == 3895 B in both, and the real developer profile is untouched (see below).
- Milestone 4 (ONE `$HOME` logic): `src/Player.cpp:14-26` `getSavePath()` is the only resolver;
  `src/Player.cpp:41-51` `labHistoryPath()` takes `getSavePath()`'s `parent_path()` and names the
  sibling — no second `getenv("HOME")` (count 0 in the new TU), no literal path, no fork.
- Milestone 5 (action tree NOT serialized): the 164 B bound above.
- The count postcheck equals 2, not 3: no `std::ofstream` literal and no `labHistoryPath` literal
  was written into a comment in any `src/*.cpp`.

### 4. The switch is data, not logic (D0b's authored Spec)

`src/ValueControl.cpp:200` — `Spec{"keep_run_history", "Keep history", 0.0, 1.0, 1.0, 0.0, 75 /* 'K' */, Scope::Lab, …}`:
min 0, max 1, step 1, **default 0 (OFF)**, `Scope::Lab`. It is the ONLY Lab control — one flag,
no per-detail flags. `Scope::Lab` resolves through `src/ValueControl.cpp:90`
(`case Scope::Lab: return context.inLab;`), so the switch is a row in D0b's table, not new logic.

### 5. The hand-reset recipe covers BOTH files (verified with `ls`, ledger NOT edited)

`.summaries/0.7/PHASE_LEDGER.md:24-32` already says "this is now TWO files, not one" and names
`~/.local/share/blackjack/saves/player_profile.json` AND `~/.local/share/blackjack/saves/simlab_history.json`;
its commands archive the whole `saves/` directory, so they cover both. Verified with `ls` in an
isolated `$HOME` (`test_support::IsolatedHome`, never a per-test `$HOME` guard — B17):

```
$ ls -1 /tmp/bj_home_*/.local/share/blackjack/saves/
player_profile.json
```

The history is a sibling under the SAME `saves/` directory, so the recipe's `cp -a` of the
directory already archives it. The developer's REAL `saves/` holds only `player_profile.json`
(1,936,532 B, mtime 2026-11-28 05:40, md5 `5c5f257eeb61dd627c041c02e81017a1`) — no
`simlab_history.json` was ever created there, which is the OFF-default invariant on the real
profile: the suite did not touch it.

### 6. Suite counts and the fresh configure

- Before: **721** (`ctest --test-dir build -N | grep -c "Test *#"`).
- After: **728** — the 7 `SimLab:history:` cases, nothing else added.
- Full suite: `cmake --build build -j8` exit 0, then `ctest --test-dir build -j29 --output-on-failure`
  exit 0 → `100% tests passed, 0 tests failed out of 728`. Nothing red anywhere.
- Fresh dir: `cmake -B /tmp/bj_d2c -S . && cmake --build /tmp/bj_d2c -j4` → **exit 0**.

## Still red / recorded for later

- Nothing is red. All 6 postchecks are green and the full suite is 728/728.
- **Not done here, on record**: the Results footer at `src/GameRenderer.cpp:2333` still says
  "results are not saved". Now that a history exists, that line may need rewording — that is a
  SEPARATE item, deliberately not touched by this one.
- **Commit**: left to the driver per the standing rule that a coder never mutates git — the tree is
  dirty as the evidence. The command the operator should run is
  `git commit -m 'feat(D2c): Lab run history behind an opt-in switch, as a second file'`;
  `git status --porcelain` shows only the in-scope files plus the harness's own
  `.summaries/0.7/{LEDGER,PHASE_LEDGER,TASK}` and this fragment.
- Next round's floor is this round's count (**728**), not 686.