# RESULT: R5 — restore the preserved key-dispatch table, put the pre-gate rows back ABOVE the auto-play gate, land the KEY-SUBSET record

## 0. Baseline measured before touching code (clean baseline `03f9eda`, tree dirty only in harness-owned ledgers)

All five operator checks measured at the clean baseline before any edit. Verbatim:

```
$ ctest --test-dir build -N | tail -1
Total Tests: 860

$ ctest --test-dir build -E "Bench|Slow" --output-on-failure 2>&1 | tail -4
100% tests passed, 0 tests failed out of 858

$ ctest --test-dir build -R "Input:" -E "Bench|Slow"
Test project /home/william-ament/Documents/Quantum2/build

$ ctest --test-dir build -R "Menu:" -E "Bench|Slow"
Test project /home/william-ament/Documents/Quantum2/build

$ grep -q "^KEY-SUBSET:" RESULT.md; echo "exit=$?"
exit=1
```

Floor check GREEN (860 >= 860). Full-suite check GREEN at baseline (the operator listed it
RED because the halted round left broken code in the tree; the tree was reset, so this round
must KEEP it green, not rebuild it). `Input:` and `Menu:` group gates RED (zero matching tests).
`KEY-SUBSET:` record RED (exit 1).

## 1. FIRST RED TEST — id `Input:R5: the auto-play gate still gates the tabled action keys`

Confirmed red NOW, two ways, before any edit. Verbatim:

```
$ bash -c 'ctest --test-dir build -R "Input:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "input cases green"'
(no output)
exit=1                      <- the case does not exist yet, RED

$ bash -c 'grep -q "^KEY-SUBSET:" RESULT.md && echo "the tabled key subset is on the record"'
(no output)
exit=1                      <- no record line, RED
```

## 2. Restore the preserved attempt (safe subset only)

The full `work.patch` does NOT apply (its `.summaries/refactor1/LEDGER.md` hunk fails); the
two code hunks DO. Ran exactly:

```
git apply --include=CMakeLists.txt --include=src/InputHandler.cpp /home/william-ament/.cache/hetero_phase/halted/R5-20261204-182406/work.patch
cp -a /home/william-ament/.cache/hetero_phase/halted/R5-20261204-182406/untracked/include/GameKeyDispatch.hpp include/GameKeyDispatch.hpp
cp -a /home/william-ament/.cache/hetero_phase/halted/R5-20261204-182406/untracked/tests/r5/test_key_dispatch.cpp tests/r5/test_key_dispatch.cpp
```

Did NOT run the whole-patch `git apply`, did NOT run the `rm -rf` RESTORE line (that deletes
the harness's own record of the halt), did NOT touch LEDGER.md / METRICS.jsonl / TASK.md.

## 3. Milestone 1 — prove the restored state RED (the NON-VACUITY BREAK is the proof)

`cmake --build build -j9` once, then `ctest --test-dir build -R "Input:" -E "Bench|Slow" --output-on-failure`.
Exactly 3 failures, verbatim names:

```
50% tests passed, 3 tests failed out of 6
The following tests FAILED:
	426 - Input:R5: Escape on the felt enters the pause screen (Failed)
	427 - Input:R5: G cycles the graph view at every round state and under auto-play (Failed)
	431 - Input:R5: the auto-play gate still gates the tabled action keys (Failed)
```

`ctest --test-dir build -R "Menu:" -E "Bench|Slow"` passed: `100% tests passed, 0 tests failed out of 1`.

Cause is in the restored diff: the prior coder moved the pre-gate block BELOW the auto-play
gate and left two `NON-VACUITY BREAK` comment lines in place, so under `GameSpeed::AutoPlay`
the handler `return`s before Escape and G can act. That break is the non-vacuity proof; it is
reverted, not kept.

## 4. Milestone 2 — the minimal repair, nothing else

In `processGameEvents` (src/InputHandler.cpp): deleted the two `NON-VACUITY BREAK` comment
lines and moved the pre-gate table lookup back to where the Escape and G branches lived —
immediately after the `R` branch and BEFORE the auto-play gate. The region now reads (src/InputHandler.cpp:2092-2104):

```cpp
        // R5 (refactor1): the table's two pre-gate rows -- Escape and G -- resolve HERE, above
        // the auto-play gate and above the non-human-seat return, exactly where the two
        // `if (key->code == ...)` branches they replace lived: neither is an action you take
        // with the hand, so pausing and viewing a graph work at any round state, under
        // auto-play, and from an NPC seat. The table's row order IS the source order.
        if (const gamekey::Entry* entry = gamekey::lookup(gamekey::kNoRoundState, static_cast<int>(key->code)))
        {
            entry->run(game);
        }

        // In auto-play mode (AutoPlay or refresh-rate Gamer), player cannot take actions (except R and Escape handled above)
        if (GameTiming::isAutoPlaying(game.gameSpeed))
            return;
```

Changed nothing else in the restored diff: the three round-state lookups, the retained
`Left/Z/X/V` and `I` cases, the `R`/`Y` guards, the header, the TU and the CMake hunk stay
byte-identical. No new test case, no new public signature, no enum, no serialization shape.

## 5. Milestone 3 — the full suite (green transcripts)

```
$ cmake --build build -j9 && ctest --test-dir build -j8 -E "Bench|Slow" --output-on-failure
100% tests passed, 0 tests failed out of 865

$ ctest --test-dir build -N | tail -1
Total Tests: 867

$ ctest --test-dir build -R "Input:" -E "Bench|Slow"
100% tests passed, 0 tests failed out of 6

$ ctest --test-dir build -R "Menu:" -E "Bench|Slow"
100% tests passed, 0 tests failed out of 1
```

All five acceptance checks green at the end: full suite green, `Input:` green, `Menu:` green,
floor 867 >= 860, `KEY-SUBSET:` on the record (this file folds into root RESULT.md).

## 6. Restored-vs-repaired diff summary

- Restored (from work.patch): the table header `include/GameKeyDispatch.hpp`, the 7-case TU
  `tests/r5/test_key_dispatch.cpp`, the CMake registration, and the InputHandler table build
  in the constructor + the table-first lookups in the three round-state switches. The pre-gate
  block was placed BELOW the auto-play gate with two `NON-VACUITY BREAK` comment lines.
- Repaired (this round): moved the pre-gate lookup ABOVE the auto-play gate and above the
  non-human-seat return, and deleted the two `NON-VACUITY BREAK` comment lines. This is the
  only edit; it restores the source order (Escape before G, both above the gate).

## 7. Manifest amendment made and why

- TIMEOUT 5400 -> 7200: the prior leg hit the wall at 10,106 s and died mid-write
  (`no_run_result`); a build + full-suite leg on this box needs the larger budget.
- SCOPE widened from 2 files to 6: both PHASE_R5.md SCOPE entries (`src/InputHandler.cpp`,
  `.summaries/refactor1/RESULT_R5.md`) plus the four files this round must write
  (`include/GameKeyDispatch.hpp`, `tests/r5/test_key_dispatch.cpp`, `CMakeLists.txt`,
  `tests/r5/**`).
- `tests/r5/**` declared (not `tests/r5/`): `_norm_path` strips a trailing slash so `tests/r5/`
  parses to `tests/r5` and the porcelain line `?? tests/r5/` reads as an out-of-scope edit —
  that exact FAIL is in the prior round's record.

KEY-SUBSET: tabled = Escape, G (pre-gate) | PlaceBets{Up,Down,Right} | OfferInsurance{Up,Down,Left,Right} | PlayerTurn{H,S,D,P} = 13 rows / 11 keys; retained as code = R, Y, PlaceBets{Left,Z,X,V}, PlayerTurn{I}
LINES-DELTA: 623