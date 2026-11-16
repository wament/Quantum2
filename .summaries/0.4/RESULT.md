# RESULT — chunk 0.4: finish the standing-brief cleanup in `ideas_handoff_prompt.md`, open `EVIDENCE.md`

Docs-only round. Zero code touched, so the suite is the test and it was already green: 461 before, 461 after,
identical IDs. I did not read `CONTEXT.md`, `IDEAS.md`, or `NEXT_STEPS.md`; the only history I read was
`RESULT.md:160-180` (the B9 evidence block at 166–173), as the brief allows.

## 1. Probe P1 BEFORE any edit — the red record

Command (verbatim from the brief):

```
grep -nE '452/452|457/457|e0dbffd|859525be0995ce94fab3fb52946b9017|1,442,174|PLAN\.md|localhost:1234|Qwen3\.5-9B|LM Studio|64k context|--workers 2|315/315' .summaries/0.4/handoff_prompt.md .summaries/0.4/ideas_handoff_prompt.md; echo "EXIT=$?"
```

Exit code: **0**. 11 hits, all in `ideas_handoff_prompt.md`, at lines 14, 15, 16, 18, 39, 40, 41, 45, 58, 204, 262 —
matching the brief. Full output:

```
.summaries/0.4/ideas_handoff_prompt.md:14:- **Planner** = Strata on GPU0 (`localhost:8080`) — `Swift-Qwen3.8-Flash-Next-GSQ-RCO-IQ3_S`, 64k context + vision. Reads this prompt and the `IDEAS.md`/`NEXT_STEPS.md` ledger, runs in **plan mode** (`-p`), and writes a chunked `PLAN.md`. Screenshot/vision analysis happens here.
.summaries/0.4/ideas_handoff_prompt.md:15:- **Worker(s)** = LM Studio on GPU1 (`localhost:1234`) — `Qwen3.5-9B-The-Defiant-Fable…` (tool-calling). Runs in **act mode**, implements exactly one disjoint chunk of `PLAN.md`, and returns only its failures to the verify loop.
.summaries/0.4/ideas_handoff_prompt.md:16:- **Handoff is file-based**: planner writes `PLAN.md`; workers read it. No live model-to-model calls — this keeps the handoff inspectable, resumable and independent of context-window limits.
.summaries/0.4/ideas_handoff_prompt.md:18:Run sequence: start both servers → `./hetero_setup.py` (resolves served model ids) → `./hetero_healthcheck.py` (preflight) → `./hetero_orch.py "<task>" --workers 2 --verify --check-cmd "cmake -B build -S . && cmake --build build -j4 && ctest --test-dir build --output-on-failure"`. **One round = one feature; keep the suite green.**
.summaries/0.4/ideas_handoff_prompt.md:39:- Suite **452/452** green (~12s serial; clean at `-j4`/`-j8`, 10-run `-j8` soak 10 clean / 0 failing), code HEAD
.summaries/0.4/ideas_handoff_prompt.md:40:  `e0dbffd` = `5ec2ff7` + the codec (`1629c0e`) + the import layer (`d37a47f`) + the surface (`40bcc9b`) + **the
.summaries/0.4/ideas_handoff_prompt.md:41:  Daily's one-and-done screens** (`66dbd4d`, B28 `b8663a6`, the on-screen check `e0dbffd`); configure + build
.summaries/0.4/ideas_handoff_prompt.md:45:  across a suite run (`859525be0995ce94fab3fb52946b9017`, 1,442,174 bytes, unchanged across the round).
.summaries/0.4/ideas_handoff_prompt.md:58:  **B28** `b8663a6` + `e0dbffd`). A player reported *"after the first shoe is done, it starts playing another"* —
.summaries/0.4/ideas_handoff_prompt.md:204:| **4** | `#4 Shoe Codes` — **BUILT, all four milestones (2026-11-13): the codec `1629c0e`, the import layer `d37a47f`, the surface `40bcc9b`, the Daily's one-and-done screens `66dbd4d` + B28 `b8663a6` + `e0dbffd`.** | 1, 2, 3, 5, 6, 8 | … |
.summaries/0.4/ideas_handoff_prompt.md:262:- current test count and pass/fail (baseline **452/452**; never finish with a lower count than you started);
```

(The line-204 hit is one physical row; I elided its tail with `…` here for readability — the row is unchanged in
full except the one token. `handoff_prompt.md` produced zero hits, as the brief says.)

## 2. Probe P2 BEFORE any edit

```
md5sum .summaries/0.4/CONTEXT.md .summaries/0.4/first_handoff.md .summaries/0.4/LEDGER.md
6d3562857085e150cd9843c1983e79ad  .summaries/0.4/CONTEXT.md
1739ad7e08114855f592721b09ca78c2  .summaries/0.4/first_handoff.md
45bb5ebe2616ba26efbd8c280ed91f06  .summaries/0.4/LEDGER.md
```

Round-start `md5sum .summaries/0.4/ideas_handoff_prompt.md` = `5efff06ddeb5d8c8045f98510ffa32e3`, 394 lines — matches
the brief.

## 3. Baseline suite, in `build/` only

```
ctest --test-dir build -N | tail -1                 → Total Tests: 461   (exit 0)
ctest --test-dir build -j8 --output-on-failure 2>&1 | tail -n 6
                                                   → 100% tests passed, 0 tests failed out of 461   (exit 0)
                                                      Total Test time (real) =  24.68 sec
```

## 4–6. What I changed

I applied the edits with a line-based script (`/tmp/apply_chunk_04.py`) that copies the replacement blocks **byte-for-
byte out of `TASK.md`** (stripping only the 3-space fence indent), so no prose was retyped. Every range was asserted
before splicing. `git diff -- .summaries/0.4/ideas_handoff_prompt.md` = **19 insertions, 15 deletions**, nothing else.

- `.summaries/0.4/ideas_handoff_prompt.md:10-18` → **new 10-20** — the orchestration header replaced with the brief's
  block verbatim (heading + intro + 7 bullets: Planner, Coder, Handoff, Measurement, `## Files in scope`, Run sequence,
  the `hetero_README.md` pointer). This kills the P1 hits at old 14, 15, 16, 18.
- `.summaries/0.4/ideas_handoff_prompt.md:39-45` → **new 41-49** — the state bullet replaced with the brief's block
  verbatim (461/461, `build/` as the gate directory, the stale preset tree called out at 458, HEAD `838ad65` with the
  `b59d7de`/milestone-4a provenance, the three uncommitted `[B9]` cases, profile md5 `ac722a6ae5db5ebbde28fac94239fb09`
  / 1,460,686 bytes). Kills the P1 hits at old 39, 40, 41, 45.
- `.summaries/0.4/ideas_handoff_prompt.md:58` → **new 62** — `**B28** \`b8663a6\` + \`e0dbffd\`)` →
  `**B28** \`b8663a6\` + the on-screen check that locked them)`. Nothing else on the line.
- `.summaries/0.4/ideas_handoff_prompt.md:204` → **new 208** — the `#4` row: `… + B28 \`b8663a6\` + \`e0dbffd\`.` →
  `… + B28 \`b8663a6\` + the on-screen check that locked them.` **Nothing else in that row changes** — `Suite 452 →
  **457**`, the milestone hashes, the decisions and the "do not build a ghost" clause are byte-identical.
- `.summaries/0.4/ideas_handoff_prompt.md:262` → **new 266** — `(baseline **452/452**; …)` → `(baseline **461/461**; …)`.
- `.summaries/0.4/EVIDENCE.md` — **created**, 29 lines, the brief's block verbatim; the B9 blockquote at
  `EVIDENCE.md:19-26` is byte-identical to `RESULT.md:166-173` (verified by `diff`, both md5
  `b6813f1e1f975dbd66a7dd3a1d0b9654`). That source is the **pre-round** `RESULT.md` (the B9 round's reply file),
  which this round's reply replaced — re-extracting 166–173 from *this* file will not match; the copy was taken
  before this write, and `/tmp/b9.orig` holds the source bytes. It carries the "Current measured baseline" line
  with test count, HEAD, profile md5 + byte size, and suite status.
  profile md5 + byte size, and suite status.

**Deliberate, reported choice:** the calibration growth series at new lines 274 (`316 → 378 → … → **452**`) and 280
(`the suite is at 452`) is left verbatim — it is a historical series, not the baseline, and P1 does not match it
(`452/452` requires the slash). Correcting history would be a scope violation.

## 7. Contradiction with the brief — reported, not worked around

The brief says the new header is "10 lines where the old one was 9" and that everything below shifts **+1**. Measured
truth: the block at `TASK.md:28-38` is **11 lines** (the 7 bullets include `Measurement` and the `## Files in scope`
bullet), replacing 9 → **+2**; the state block at `TASK.md:43-51` is **9 lines** replacing 7 → **+2**. Net **+4**:
`ideas_handoff_prompt.md` is **394 → 398 lines**, so the state bullet lands at **41-49**, not 40-46, and the three
token fixes land at **62 / 208 / 266**, not 59 / 205 / 263. I used the brief's **content** verbatim and measured the
line numbers myself; no content was dropped or added to make the arithmetic fit.

## 8. Probe P1 AFTER the edit

Same command as step 1. Output: **empty**. Exit code: **1** (grep found nothing). Acceptance met.

## 9. Probe P2 AFTER the edit

```
6d3562857085e150cd9843c1983e79ad  .summaries/0.4/CONTEXT.md
1739ad7e08114855f592721b09ca78c2  .summaries/0.4/first_handoff.md
45bb5ebe2616ba26efbd8c280ed91f06  .summaries/0.4/LEDGER.md
```

Byte-identical to step 2 — all three historical files untouched.

## 10. Suite after the round

Run sequentially, never a build concurrent with a ctest run against the same `build/`:

```
cmake --build build -j4                                        → exit 0 ("Built target Blackjack2 / Catch2 / Catch2WithMain / Blackjack2Tests")
ctest --test-dir build -j8 --output-on-failure 2>&1 | tail -n 6 → 100% tests passed, 0 tests failed out of 461   (exit 0)
                                                              Total Test time (real) =  11.62 sec
ctest --test-dir build -N | tail -1                            → Total Tests: 461   (exit 0)
```

Before: **461/461, 0 failed**. After: **461/461, 0 failed**. Test IDs are identical — `ctest -N` lists 461 entries
contiguous `#1…#461` (`diff` against `seq 1 461` is empty), zero code change ⇒ zero discovery change.

## 11. The post-edit line ranges (the grep the brief asks for)

```
grep -n 'Autonomous orchestration framework\|461/461\|ac722a6ae5db5ebbde28fac94239fb09\|the on-screen check that locked them' .summaries/0.4/ideas_handoff_prompt.md
10:## Autonomous orchestration framework (how this run is executed)
41:- Suite **461/461** green, 0 failed at `-j8` in `build/` (~12s; …
49:  stable across a suite run (`ac722a6ae5db5ebbde28fac94239fb09`, 1,460,686 bytes, unchanged across the round).
62:  **B28** `b8663a6` + the on-screen check that locked them). A player reported …
208:| **4** | `#4 Shoe Codes` — … + B28 `b8663a6` + the on-screen check that locked them.** | … |
266:- current test count and pass/fail (baseline **461/461**; never finish with a lower count than you started);
```

So the touched ranges on the post-edit file are **10-20**, **41-49**, **62**, **208**, **266**. The header grew
**9 → 11** lines (the brief said 9 → 10; see §7), and the file is 398 lines.

## 12. The two acceptance lines that are unachievable as written, restated as deltas

Both are true in the delta form the brief gives, and I verified each:

- `git diff --stat -- tests src include CMakeLists.txt tools` is **not** empty at round start — `tests/test_logger.cpp | 82 ++++++++++` is the previous round's uncommitted B9 work. My round adds **zero** lines to it. After the round:
  ```
  tests/test_logger.cpp | 82 +++++++++++++++++++++++++++++++++++++++++++++++++++
   1 file changed, 82 insertions(+)
  ```
  md5 of that output = **`c2b74e0e1bb1d0cb7e45e4137a6b086b`** — byte-identical to the round-start baseline.
- `git diff --name-only` already listed 11 pre-existing dirty harness files; my round adds exactly one entry
  (`ideas_handoff_prompt.md`), and `git status --porcelain` gains exactly two (`M .summaries/0.4/ideas_handoff_prompt.md`,
  `?? .summaries/0.4/EVIDENCE.md`). Removing only those two from my post-round lists reproduces the baseline md5s
  exactly: `db26c2c2bad6c3a146b121164bf27587` (names) and `37c52d30b3647144294ea7c2160c878c` (status).

Post-round `git diff --name-only` (sorted, 12 entries):

```
hetero_coder_ctx.py
.hetero.env
hetero_healthcheck.py
hetero_lib.py
hetero_orch.py
hetero_README.md
.summaries/0.4/handoff_prompt.md
.summaries/0.4/ideas_handoff_prompt.md
.summaries/0.4/LEDGER.md
.summaries/0.4/RESULT.md
.summaries/0.4/TASK.md
tests/test_logger.cpp
```

Post-round `git status --porcelain` (sorted, 19 entries):

```
?? hetero_EXAMPLES.md
?? hetero_metrics.py
?? hetero_selftest.py
?? hetero_trace.py
 M hetero_coder_ctx.py
 M .hetero.env
 M hetero_healthcheck.py
 M hetero_lib.py
 M hetero_orch.py
 M hetero_README.md
 M .summaries/0.4/handoff_prompt.md
 M .summaries/0.4/ideas_handoff_prompt.md
 M .summaries/0.4/LEDGER.md
 M .summaries/0.4/RESULT.md
 M .summaries/0.4/TASK.md
 M tests/test_logger.cpp
?? .summaries/0.4/context_concise.md
?? .summaries/0.4/EVIDENCE.md
?? .summaries/0.4/METRICS.jsonl
```

The only paths that moved because of this round are `ideas_handoff_prompt.md` (tracked) and `EVIDENCE.md` (untracked);
`RESULT.md`/`TASK.md`/`LEDGER.md`/`METRICS.jsonl` are the harness's own.

## 13. Still red

Nothing. `ctest --test-dir build -j8 --output-on-failure` → **0 tests failed out of 461**, twice (before and after).
No probe contradicts the brief except the line-shift arithmetic in §7, which is a docs-arithmetic note, not a failure.

## 14. Guardrails honoured

Docs only — no `.cpp`, `.hpp`, test file, `CMakeLists.txt`, `hetero_*.py`, `.hetero.env`, or `tools/**`. No fresh
configure, no `cmake --preset`, no orchestrator, no `tools/visual_check/` script; the only build was into the existing
`build/`. `CONTEXT.md` never opened (and would have died HTTP 400 anyway); `IDEAS.md`/`NEXT_STEPS.md` never opened;
`handoff_prompt.md` never opened. `TASK.md`, `METRICS.jsonl`, `LEDGER.md`, `handoff_prompt.md` not edited. The per-idea
table, slate order, `#6 IS SHELVED`, the Step 1 reading order, the Step 3 rules and the hard guardrails are byte-identical
except the single `e0dbffd` token in the `#4` row. Style preserved: em-dashes, backticked code, two-space continuation
indents inside bullets, no tabs (the spliced blocks came from `TASK.md` verbatim).
