# RESULT — A1b (docs round): the four harness docs now describe `.summaries/0.5/` + `--handoff-dir`

**Round:** A1b, docs only. HEAD `665ea41` (branch `3.1`), unchanged — no git mutation. Date 2026-11-18.

## What changed (file:line)

- `hetero_README.md:49` — added the `--handoff-dir DIR` row to the flags table.
- `hetero_README.md:51` — heading `## The handoff files (`.summaries/0.4/`)` → `## The handoff medium (`.summaries/0.5/`)`; the table split into the live medium (`handoff_prompt.md`, `TASK.md`, `RESULT.md`, `LEDGER.md`, `METRICS.jsonl`, `EVIDENCE.md`) and a new 0.4 **archive** table (`CONTEXT.md`, `NEXT_STEPS.md`, `IDEAS.md`, `first_handoff.md`, planner-only).
- `hetero_README.md:~265` — the metrics sentence now says `.summaries/0.5/METRICS.jsonl`. Lines 247 and 383's 0.4 references kept (they name the archive / the ideas-split source).
- `.summaries/0.5/ORCHESTRATION.md:5` — intro's "A1 is harness work" clause now points at A8/A3 and says A1 is closed.
- `.summaries/0.5/ORCHESTRATION.md:198` — added the `--handoff-dir DIR` row to the §5 table; deleted the `⚠ --handoff-dir does not exist yet` block (its truncated sentence) and the dangling fragment that followed it.
- `.summaries/0.5/ORCHESTRATION.md:200` — `## 6. The handoff files` → `## 6. The handoff medium`; rows rewritten so the live medium is 0.5 and 0.4 is the archive; added the `hetero_lib.handoff_path()` note.
- `.summaries/0.5/ORCHESTRATION.md:~429` — §12-A rewritten: the harness writes into `.summaries/0.5/` by default, `--handoff-dir` repoints it, 0.4 stays visible to the planner (A10) and off-limits to the coder by basename-keyed measurement.
- `.summaries/0.5/handoff_prompt.md:~76` — the `⚠ … hard-wired to .summaries/0.4/` bullet rewritten to describe the resolved dir + the flag (no banned phrase).
- `.summaries/0.5/handoff_prompt.md:92-105` — "State right now" re-measured: date 2026-11-18, HEAD `665ea41`, `ctest -N | tail -1` → `Total Tests: 461`, profile md5 `ac722a6ae5db5ebbde28fac94239fb09` / 1,460,686 bytes, and the tree is now described as **dirty at round start** (LEDGER/TASK are pre-dirty) with the `.summaries/0.4` porcelain as the invariant.
- `.summaries/0.5/handoff_prompt.md:126` — the `**A1**` Part A row marked **DONE** (A1a `07cf679`, A1b this commit); A8 gate changed "do second" → "do next".
- `.summaries/0.5/handoff_prompt.md:165` — the paste-ready A1 block replaced with the A8 block (A8a by hand → `## A8a` in EVIDENCE.md; A8b the coder round; table checked at `8a1ae19`/416, tree `9a29148`/461).
- `.summaries/0.5/NEXT_STEPS.md:97,100` — "Two of these items (A1, A8)" → one (A8); order line drops A1: `A8 → A3 → A5 → A4 → A9 → Part B → A2`.
- `.summaries/0.5/NEXT_STEPS.md:105` — the whole `## A1` section struck and replaced with a **RESOLVED** entry naming what shipped (A1a `07cf679`: `hetero_lib.handoff_dir()`, `--handoff-dir`, derived `ALWAYS_ALLOWED` + `is_handoff_medium`, `_probe_handoff()`, selftest controls; A1b: these four docs) and what was deliberately **not** built (no `.clineignore` change; 0.4 stays visible per A10; forbidden-read severities stay basename-keyed; no C++ test — the gate cannot see a docs round).
- `.summaries/0.5/NEXT_STEPS.md:~319` — A10's open question recorded as **ANSWERED: yes, 0.4 stays visible, `.clineignore` unchanged**.
- `.summaries/0.5/NEXT_STEPS.md:~347` — Part B table row "do A1 and A8 first" → "do A8 first".
- `.summaries/0.5/NEXT_STEPS.md:~831` — appended a dated Document audit log entry (2026-11-18, A1 closed at `665ea41`, what shipped and what did not).
- `.summaries/0.5/EVIDENCE.md:26` — appended `## A1b — smoke proof at 665ea41 (2026-11-18)`: the four paths + timestamps, the empty 0.4 porcelain, the postcheck-1 red-before/green-after output, and the healthcheck/selftest tails.
- `.summaries/0.5/TASK.md` — replaced with the one-line smoke task (no `## Files in scope` section), per step 6.

## Test count before / after

Before: **461** (`ctest --test-dir build -N | tail -1` → `Total Tests: 461`). After: **461/461 green**, 0 failed at `-j8`. Count not lower. This is a docs round — the suite never moves; there is no C++ test for it and the gate is structurally blind to it, so the enforcement is `scope_complete`.

## Exact commands and exit codes

```
bash -c '! grep -qE "does not exist yet|hard-wired to|The handoff files" hetero_README.md \
  .summaries/0.5/ORCHESTRATION.md .summaries/0.5/handoff_prompt.md .summaries/0.5/NEXT_STEPS.md'
  BEFORE edits → exit 1  (hetero_README.md 1, ORCHESTRATION.md 3, handoff_prompt.md 1, NEXT_STEPS.md 0)  ← the red proof
  AFTER  edits → exit 0  (0 hits in all four)

for f in …; do grep -q "summaries/0.5" "$f" || exit 1; done → exit 0, "all_four_name_0.5"

python3 hetero_phase.py --only A8b --skip-plan --max-items 1 --no-commit → exit 1, "0/1 item(s) DONE"
  (halted at PREFLIGHT: "tree is not clean at this item's start: …" — the dirt is this round's own docs
   edits, and git mutation is forbidden; the phase's own files are whitelisted, mine are not. Expected.)

cmake --build build -j8            → exit 0
ctest --test-dir build -j8 --output-on-failure → exit 0, "100% tests passed, 0 tests failed out of 461"
ctest --test-dir build -N | tail -1 → "Total Tests: 461"

./hetero_healthcheck.py → exit 0, "[healthcheck] ALL GREEN" (handoff probe: .summaries/0.5, no `/`-on-a-str left)
./hetero_selftest.py    → exit 0, "ALL CONTROLS PASS"
python3 hetero_orch.py --help | grep -c -- '--handoff-dir' → 3

git status --porcelain -- .summaries/0.4 → empty (exit 0)
```

## Smoke proof (step 6)

`ls -l --time-style=+%F_%T` on the four handoff files, all under `.summaries/0.5/`:

```
4168 2026-11-18_05:53:20 .summaries/0.5/LEDGER.md
4348 2026-11-18_05:45:50 .summaries/0.5/METRICS.jsonl
8046 2026-11-18_06:14:19 .summaries/0.5/RESULT.md
  85 2026-11-18_06:11:49 .summaries/0.5/TASK.md
```

`git status --porcelain -- .summaries/0.4` → empty. The smoke's own verdict is FAIL/PREFLIGHT by
construction (A8b's postchecks demand an `IDEAS.md` diff, and the tree is dirty from this round's edits);
that is not this round's result. The evidence is the four files under 0.5 + clean 0.4, which is exactly
A1's done-when.

## Scope / guards

`scope_complete` 6/6: `git status --porcelain` shows all six declared files changed —
`hetero_README.md`, `.summaries/0.5/ORCHESTRATION.md`, `.summaries/0.5/handoff_prompt.md`,
`.summaries/0.5/NEXT_STEPS.md`, `.summaries/0.5/EVIDENCE.md`, `.summaries/0.5/TASK.md` (new).
`.summaries/0.5/LEDGER.md` is dirty from the round-start line (pre-existing, not hand-edited here).
Zero Python / C++ / CMake edits; `.clineignore` untouched; every Do-NOT-touch guard clean.

## Still red / notes for the planner

- Nothing is red. Both greps pass; healthcheck and selftest are green; the suite is 461/461.
- The A8b smoke could not run to completion because the tree is dirty at item start and this round may not
  mutate git — the driver commits, then A8a (by hand, not a coder round) is next, then A8b.
- Next item: **A8a** (driven by hand), then **A8b**. A1 is closed.