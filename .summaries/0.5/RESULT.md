# RESULT — A8b: apply the A8a audit to IDEAS.md's Verified reference table, repoint the docs, strike A8

**Round:** A8b, docs-only. HEAD at round start `19a32c5` (`git rev-parse --short HEAD`). Suite **461 → 461**,
0 failed. No commit made — the tree is left dirty as the evidence.

## What changed (file:line)

### `.summaries/0.4/IDEAS.md` (the source of truth)
- **line 10** — the file's own "Citations" status claim repointed: re-audited row by row at HEAD `19a32c5`
  (suite 461), applied by A8b, pointer to `.summaries/0.5/EVIDENCE.md` §A8a/§A8b, `7fd9e4b` named as the audit point.
- **line 1545** — the table header repointed the same way; `8a1ae19`/416 kept only as the superseded header.
- **lines 1551-1571, the table rows** — the 11 non-TRUE rows replaced with A8a's text verbatim:
  1 Shoe identity, 2 Shoe-mode router, 3 Per-mode history, 7 Cut card, 8 Shoe-creation sites (the
  **Imported-guest** stamp added + "grep `currentShoeRecord.shoeDecks`, do not trust a fixed list"),
  9 Autosave cadence, 10 Non-persisting predicate, 13 Deviations, 20 Player name (all DRIFTED);
  15 Chart geometry → **`runningPeak`** singular, 16 Dashboard tabs → `enum class Source` in
  `include/HistoryBrowser.hpp` cycled by the `Tab` **key** (both FALSE).
- **lines 1555, 1556, 1564, 1568, 1569** — the five TRUE rows still carrying bare line numbers (5 Seed seam,
  6 Continuation reshuffle, 14 Chart series, 18 Bet math, 19 Trainer) rewritten to name functions.
- **lines 281-282** — idea #2's prose repeat of the row-16 claim (the fifth-tab bullet) corrected to the
  `Source`/`Tab`-key wording.
- Table rows 4, 11, 12, 17, 21-28 left as written (A8a verdict TRUE, no line cited). Row 17 keeps A8a's
  note that A3 owns the nine `window.getSize()` reads in `src/Replay.cpp` / `src/ReplayView.cpp`.

### `.summaries/0.5/context_concise.md`
- **line 586** — §16 header repointed (re-audited at `19a32c5`, suite 461, citations name functions).
- **line 607** — `runningPeaks` → **`runningPeak`**, with "singular, `runningPeaks` does not exist in the tree".
- **line 608 and lines 106-108 (§3)** — the false `Tab` claim replaced with the `Source`/`Tab`-key wording.

### `.summaries/0.5/handoff_prompt.md`
- **lines 100-103** — "State right now": HEAD re-measured to `19a32c5`; `7fd9e4b` named as the A8a audit point.
  Test count and profile md5 re-measured and unchanged (461, `ac722a6ae5db5ebbde28fac94239fb09`, 1,460,686 bytes).
- **line 127** — the Part A table's **A8** row marked **DONE — A8a `7fd9e4b` audit, A8b applied at `19a32c5`**,
  gate "closed — do not reopen".
- **lines 165-172** — the paste-ready A8 Step 0 block replaced with a two-line pointer: A8 closed, next item
  **A3** (see `NEXT_STEPS.md` §A3); no A3 Step 0 block written, no A9 decision answered.
- **line 225** — the Step 2 bullet now points at the A8b audit at `19a32c5` instead of `8a1ae19`/416.

### `.summaries/0.5/NEXT_STEPS.md`
- **lines 97-101** — Part A intro: A8 is now a closed non-game-code item; **order is A3 → A5 → A4 → A9 →
  the Part B slate → A2**.
- **line 261** — A8 heading struck to `## A8 — … ✅ **RESOLVED**` (A1's style), recording what shipped
  (28-row audit at `7fd9e4b`: 17 TRUE / 9 DRIFTED / 2 FALSE; all 11 applied; every table citation names a
  function; the six false-`Tab` sites corrected; census 35 → 9 and 51 → 0) and what was deliberately not
  built (no source re-audit, no idea re-scoped, no A9 answers).
- **line 294** — the A9 table row for #3 Leak Report: corrected `Tab`/`Source` wording.
- **line 340** — the dependency row: "A8 closed, A3 first".
- **lines 402-404** — B1's "Answer first (A9)" paragraph: corrected `Tab`/`Source` wording.
- **lines 827-828** — the provenance annotation closed with the measured before/after census.

### `.summaries/0.5/EVIDENCE.md`
- **line 167+** — appended `## A8b — applied at 19a32c5`: the census before/after, the 11 rows applied,
  the 17 left TRUE (5 with citation form rewritten, 12 untouched), rows skipped (none), disagreements
  (none — A8b did not re-audit), the six corrected false-claim sites, the repointed headers, and what was
  not touched.

### `.summaries/0.5/ideas/` (generated mirror)
- All **19** files rewritten by `python3 hetero_ideas_split.py --force` from the corrected 0.4 source.
  Not hand-edited.

## `A8b-census` — the failing check, run first, RED → GREEN

Before any edit (measured at round start):

```
$ grep -E -o "[A-Za-z0-9_./]+\.(cpp|hpp):[0-9]+" .summaries/0.4/IDEAS.md | wc -l
35
$ sed -n "/## Verified reference table/,/## Open decisions/p" .summaries/0.4/IDEAS.md | grep -oE "[:][0-9]+" | wc -l
51
```

**51 against the `≤ 5` gate → RED.** A round that edits nothing cannot turn this green.

After (the four postchecks, verbatim):

```
file:line citations in IDEAS.md: 9 (measured at 7fd9e4b before A8b: 35)   postcheck1 = 0
line numbers left in the table: 0 (A8a found 51; naming functions means it must FALL)   postcheck2 = 0
history files byte-identical                                               postcheck3 = 0
IDEAS.md was edited                                                      postcheck4 = 0
```

## Exact commands run and exit codes

| Command | Exit | Result |
|---|---|---|
| `cmake --build build -j8 > /tmp/b.log 2>&1` | 0 | `Built target Blackjack2Tests` |
| `ctest --test-dir build -j8 --output-on-failure > /tmp/t.log 2>&1` | **0** | `100% tests passed, 0 tests failed out of 461`, 11.70 s |
| `ctest --test-dir build -N \| tail -1` | 0 | `Total Tests: 461` |
| `python3 hetero_ideas_split.py --force` | **0** | `wrote 19 files to .summaries/0.5/ideas` |
| `python3 hetero_ideas_split.py --check` | **0** | `mirror matches the source` |
| `md5sum ~/.local/share/blackjack/saves/player_profile.json` (before/after) | 0 | `ac722a6ae5db5ebbde28fac94239fb09` both times, 1,460,686 bytes — unchanged |
| `grep -c 'Corrupt profile' /tmp/t.log` | 1 (no match) | no profile was relocated, so the md5 is trustworthy |
| `git status --porcelain -- .summaries/0.4` | 0 | only ` M .summaries/0.4/IDEAS.md` |

## Test count before / after

**461 → 461**, 0 failed, count not lower than at start. This round adds no test and removes none; the
census check `A8b-census` is a shell gate, not a C++ test — there is no C++ test in a docs round.

## Anything still red

Nothing. Both census gates green, suite green, mirror green, history files byte-identical, scope clean.

## Notes for the next round

- Next item is **A3** (the Replay coordinate basis) — row 17 of the table records that A3 owns the nine
  `window.getSize()` reads in `src/Replay.cpp` / `src/ReplayView.cpp`.
- The 9 `file:line` citations left in IDEAS.md are all **prose** outside the table region (idea bodies);
  the contract was the table, and the whole-file gate is "must not rise above 35", which 9 satisfies.
- `hetero_ideas_split.py --check` compares provenance headers that carry the generation date, so a red
  `--check` on a later day is not this round's defect — it was green today.
- No commit was made; the dirty tree is the evidence the driver measures.
- One read outside the TASK.md list: 26 lines of `hetero_ideas_split.py` (lines 55-80, 160-192) to confirm
  that `--check` returns 0 on a matching mirror rather than reporting STALE, because the first `--force`
  run's `$?` was shadowed by the `tail` in the pipeline. The file was read, not written; it is not in the
  Do-NOT-touch list and it is unchanged.