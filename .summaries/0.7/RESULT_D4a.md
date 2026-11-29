CHALLENGE-TABLE:
id 0 | Tight Shoe | unit 0 (hands won) | target 8 | a bare count of wins on a two-deck, no-surrender shoe
id 1 | Give Up The Free Hand | unit 1 (surrenders taken) | target 3 | a count of surrenders the constraint forbids
id 2 | Clean Shoe, Kept | unit 3 (clean shoes) | target 3 | a run of clean shoes; one deviation ends the whole attempt
id 3 | Double Split | unit 0 (hands won) | target 1 | a second split the max-hands cap forbids
id 4 | Four-Handed Shoe | unit 11 (splits) | target 2 | two splits AND four wins in one shoe; the second split lands on a weak hand
id 5 | Counter's Comeback | unit 4 (net units of recovery) | target 300 | a 300-unit swing back AND zero deviations in one shoe
id 6 | Full Kelly, No Bust | unit 5 (rounds departing the chart's full-Kelly wager) | target 4 | full Kelly every round AND no bust AND a net win for a whole shoe
id 7 | Negative-Count Hat Trick | unit 6 (naturals at a negative true count) | target 3 | three naturals with the true count NEGATIVE at each
id 8 | The Standing Sixteen | unit 7 (16-vs-10 stands) | target 4 | four 16-vs-10 stands (a two-thirds loser) AND a net win
id 9 | Surrender Perfect | unit 8 (chart-named surrender opportunities) | target 3 | three chart-named surrender opportunities AND every one taken
id 10 | Clean Shoe At Eight | unit 9 (decks short of the named shoe) | target 8 | an eight-deck shoe is more hands, more chances to slip
id 11 | Double On The Ten | unit 10 (doubled hard-ten-vs-ten wins) | target 2 | two doubled hard-10-vs-dealer-10 wins: the chart's worst case

# D4a — RESULT (restore the preserved special-tier work, land the menu label, put the table on the record)

## 1. Red state, confirmed BEFORE anything was touched

`ctest --test-dir build -R "Challenges:special:" 2>&1 | tail -4` — verbatim:

```
Internal ctest changing into directory: /home/william-ament/Documents/Quantum2/build
Test project /home/william-ament/Documents/Quantum2/build
No tests were found!!!
```

So the case **`Challenges:special: the table carries 12 appended rare one-shoe feats`** (and its
nine siblings) could not pass today: the TU was not in the tree and not in the explicit
`add_executable(Blackjack2Tests ...)` source list.

Also red before the restore:

```
$ grep -c "def.name =" src/Challenge.cpp
4
$ grep -q "Achievements & Challenges" src/GameRenderer.cpp ; echo $?
1
```

## 2. The preserved attempt restored verbatim (no rewrites, no reformatting)

The three commands from `/home/william-ament/.cache/hetero_phase/halted/D4a-20261129-172552/MANIFEST.txt`
lines 13-15, run exactly as written:

```
cd /home/william-ament/Documents/Quantum2 && git apply /home/william-ament/.cache/hetero_phase/halted/D4a-20261129-172552/work.patch
cp -a /home/william-ament/.cache/hetero_phase/halted/D4a-20261129-172552/untracked/tests/test_challenge_special.cpp tests/test_challenge_special.cpp
rm -rf /home/william-ament/.cache/hetero_phase/halted/D4a-20261129-172552
```

All three succeeded (the patch applied cleanly against the current blobs). The cache copy is
consumed; if this round is halted the harness takes a fresh snapshot.

## 3. Build + the tagged group

```
cmake --build build -j4            -> exit 0   (log /tmp/d4a_build.log, "BUILD_EXIT=0")
ctest --test-dir build -R "Challenges:special:" 2>&1 | tail -4

100% tests passed, 0 tests failed out of 10

Total Test time (real) =   0.26 sec
```

The ten cases are ids 717-726 in the discovered list: the table-carrying case, one Met case per
appended def, and the ampersand-glyph case.

The `CHALLENGE-TABLE (name | unit | target | why-hard)` block the suite prints (test #717,
`-V`, 90 assertions, all passed) — reproduced as the 12 rows at the top of this file.

The printed ampersand line (test #726):

```
ampersand at 24pt: hasGlyph=1 advance=18 label="Achievements & Challenges" ascii=1
```

## 4. The three open decisions

**(a) The exact new defs and their targets** — the eight appended `ChallengeDef`s, ids 4..11,
as printed by the table above: Four-Handed Shoe (unit 11, target 2), Counter's Comeback (unit 4,
target 300), Full Kelly, No Bust (unit 5, target 4), Negative-Count Hat Trick (unit 6, target 3),
The Standing Sixteen (unit 7, target 4), Surrender Perfect (unit 8, target 3), Clean Shoe At Eight
(unit 9, target 8), Double On The Ten (unit 10, target 2). Each is a *conjunction with a rare
condition beside the count* — the count alone is never the feat — and each is a ONE-SHOE feat:
`scope` is the shoe, `resetPerShoe()` is the boundary, and the measure is read off the booked
`RecordFacts`, never off a live counter.

**(b) What "easier" means here** — NEW KINDS that need no surrender rule and no rare shoe, NOT
lower targets on the shipped kinds. The operator rejected the simple tier for challenges (D4a-1),
and the "<= 2" bar belongs to D4b's achievements, not here. So the eight new defs deliberately
span constraints the shipped four lean on: none of them requires a surrender-allowed rules set
except id 9 (which *names* the chart's surrender row via `BasicStrategy::getRecommendedAction(GameRules{}, ...)`
as its opportunity detector), and only id 10 asks for the eight-deck shoe. No shipped target was
lowered; no shipped def was edited at all.

**(c) The exact label string** — `"Achievements & Challenges"`, one contiguous ASCII literal, at
`src/GameRenderer.cpp:1899` (the `MenuOption::Achievements` row's rendered label). The measured
ampersand advance from step 3 is **advance=18 at 24pt**, with `hasGlyph=1` and `ascii=1`, i.e.
`isSfmlSafeAscii` is **true** for the whole label. The pill is sized from the row's own text
bounds (`menuRowPill`, `include/PresentationLayout.hpp:132`), so the longer label needed no
layout change — `include/PresentationLayout.hpp` is untouched.

## 5. Milestone 3 — the label is a rendered string, not a key

`include/LayoutDump.hpp:56` (inside `menuOptionName`, the function at :46) still returns
`"Achievements"` — unedited, confirmed by reading :40-60:

```
    case MenuOption::Achievements:    return "Achievements";
```

The row resolves by name at 1024x640:

```
$ ./build/Blackjack2 --print-layout=1024x640 | grep -i achiev
main	7	Achievements	355.56
```

So `tools/visual_check/check_challenges.py`, which navigates by the harness key `"Achievements"`,
still resolves. The in-screen section labels stay "Achievements" / "Challenges"
(`achievementsSectionLabel`, `include/PresentationLayout.hpp:300-315`) — untouched.

## 6. Milestone 4 — nothing shipped moved (every hunk is an APPEND)

```
$ git diff --stat -- src/Challenge.cpp include/Challenge.hpp src/GameRenderer.cpp CMakeLists.txt
 CMakeLists.txt        |   5 +
 include/Challenge.hpp |  33 +++++++
 src/Challenge.cpp     | 247 ++++++++++++++++++++++++++++++++++++++++++++++++++
 src/GameRenderer.cpp  |   2 +-
 4 files changed, 286 insertions(+), 1 deletion(-)
```

The single `-` is the one intended line: `src/GameRenderer.cpp:1899`
`label = "Achievements";` -> `label = "Achievements & Challenges";`.
`git diff -- src/Challenge.cpp | grep -E '^-'` (minus the header) is **empty** — Challenge.cpp
is pure-append. In `include/Challenge.hpp` the three hunks are `@@ -128,6 +128,16`,
`@@ -145,6 +155,20`, `@@ -185,6 +209,15`: new `ShoeAttempt` fields appended after the shipped
ones, new `RecordFacts` fields appended after the shipped ones, and the unit-space comment
appended after the shipped contract. ids 0-3 keep their name, description, target, scope,
constraint and predicate byte-identical; the new ids are 4..11, unique and greater than the
shipped count (4). `grep -c "def.name =" src/Challenge.cpp` is **12**.

`CMakeLists.txt` gained `tests/test_challenge_special.cpp` in the explicit source list at :314
(the suite is an explicit list, not a glob — an unregistered TU looks like coverage and is nothing).

## 7. Milestone 5 — token hygiene

Neither token appears in a comment in the grepped files: `Achievements & Challenges` occurs once
in `src/GameRenderer.cpp` (the label literal at :1899), and `def.name =` occurs exactly 12 times
in `src/Challenge.cpp` (the 12 defs). Postcheck 4 (`^CHALLENGE-TABLE:` in root `RESULT.md`) is
satisfied only by the fragment at the top of this file, which the harness folds in after the leg.

## 8. Full suite, once, in the background

```
ctest --test-dir build -j8 --output=none > /tmp/d4a_suite.log 2>&1   -> SUITE_EXIT=0

grep -c 'Test *#' /tmp/d4a_suite.log   -> 750   (progress lines; the 751st verdict is the summary)
grep -c 'Passed'  /tmp/d4a_suite.log   -> 751
grep -i 'failed'  /tmp/d4a_suite.log   -> (only the summary line, "0 tests failed")

100% tests passed, 0 tests failed out of 751
Total Test time (real) = 535.55 sec
```

Test count before: **741** (the manifest's `tests: 741->751`). After: **751** — the restored TU
adds the ten `Challenges:special:` cases. Floor 686, comfortably cleared.

## 9. Finish clean

```
$ git status --porcelain
 M .summaries/0.7/LEDGER.md
 M .summaries/0.7/METRICS.jsonl
 M .summaries/0.7/PHASE_LEDGER.md
 M .summaries/0.7/TASK.md
 M CMakeLists.txt
 M include/Challenge.hpp
 M src/Challenge.cpp
 M src/GameRenderer.cpp
?? tests/test_challenge_special.cpp
```

The four `.summaries/0.7/*` entries are the harness's own bookkeeping, written by the driver
before this round started — this round wrote none of them. The five files this round touched are
exactly the declared scope: `CMakeLists.txt`, `include/Challenge.hpp`, `src/Challenge.cpp`,
`src/GameRenderer.cpp`, `tests/test_challenge_special.cpp`, plus this report. No commit, no temp
file in the repo, no harness command run, no doc edits.

## Decisions I had to make without asking (headless round)

None of the restored content was authored by me — the whole special tier came back verbatim from
the preserved cache, so there was no architectural coin-flip to record here. The one judgement
I made was procedural: the build and the full-suite leg do not fit a 30 s foreground tool call,
so I ran them detached (`nohup`/`setsid` with the log redirected) and polled only the verdict
lines, per rule 7. The `-j4` build and `-j8` suite are the numbers TASK.md prescribes.

## Still red / carried over

- Nothing is red. `Challenges:special:` is 10/10 green and the full suite is 751/751 green.
- Carried to D4b: the seven simple candidates (First Win, Two In A Row, First Split, First Double,
  No Free Money, Eight-Deck Debut, Patience Pays) and the "<= 2" bar; Count Checked / History
  Keeper / Speed Reader stay feature-gated to D6c / D2c / D6b.
- Carried: `factsFromRecord` asks `BasicStrategy::getRecommendedAction(GameRules{}, ...)` for the
  surrender row (id 9) — a future `GameRules` change to surrender rules must re-check that the
  chart's 'R' row still matches that def's own constraint.
- Carried: the challenges screen draws `Challenge::table().size()` rows clipped to
  `L.visibleRows`; at 1024x640 the 12 rows rely on C2b's 26-unit pitch floor, asserted by
  `tests/test_challenge_screen.cpp:370-455`. If a future round changes the row count, that is
  the case to watch.
- Carried: the new `RecordFacts` fields are filled ONLY by `Challenge::factsFromRecord`;
  `src/StatsDashboard.cpp` fills the nine shipped fields only and stays byte-identical.
- The command the operator should run to re-verify this leg:
  `ctest --test-dir build -R "Challenges:special:" 2>&1 | tail -4` (expect `100% tests passed, 0 tests failed out of 10`).