# EVIDENCE — phase 0.5 evidence ledger (Blackjack2, branch `3.1`)

The ledger the `NEXT_STEPS.md` rows point at: measured evidence entries, **newest first**. `LEDGER.md` is the
orchestrator's append-only round log and is never edited here; `RESULT.md` is the coder's reply and is the
source of the entries copied below.

This file is opened **empty** for 0.5, deliberately: an evidence entry is a measurement, and no 0.5 round has
run yet. The first entry to be written belongs to `NEXT_STEPS.md` **A1** (the orchestrator repoint), whose
done-when is a measured one — `hetero_healthcheck.py` exit 0, and a smoke round's four handoff files present
under `.summaries/0.5/` with `.summaries/0.4/` untouched.

**Entry format** (copy it from 0.4's `EVIDENCE.md`): a dated heading, the quoted §11-style evidence line the
status tracker will carry, then the source (`RESULT.md:<lines>`) it was taken from, verbatim. Draft an entry
in `RESULT.md`; the planner writes it here.

## Current measured baseline (2026-11-16)

Suite **461/461**, 0 failed at `-j8` in `build/` (`ctest --test-dir build -N` → 461; the preset tree
`out/build/GCC 13.3.0 x86_64-linux-gnu` is stale at 458 — not the gate's directory); code HEAD `9a29148`
(branch `3.1`, last gameplay commit `b59d7de`); working tree **clean**; developer profile
`~/.local/share/blackjack/saves/player_profile.json` md5 `ac722a6ae5db5ebbde28fac94239fb09`, 1,460,686 bytes,
unchanged across the suite run; suite status **green, hermetic, flake-free**.

## §A/§B evidence entries

## A1b — smoke proof at `665ea41` (2026-11-18)

**A1 is closed**: A1a shipped at `07cf679`, A1b is the four docs. The handoff dir is resolved, not fixed:
`hetero_lib.handoff_dir()` is the single source of truth (default `.summaries/0.5`), overridable by
`HETERO_HANDOFF_DIR` and by `hetero_orch.py`'s `--handoff-dir DIR`; every handoff path is built through
`hetero_lib.handoff_path()`; `hetero_metrics.ALWAYS_ALLOWED` is derived from the resolved dir
(`_always_allowed()` over `HANDOFF_ARTIFACTS`) and `is_handoff_medium()` exempts the artifact names
under any `.summaries/<dir>/`; `FORBIDDEN_READS` stays basename-keyed so 0.4 stays planner-visible and
coder-forbidden by name.

**The four handoff files under `.summaries/0.5/`** (measured `ls -l --time-style=+%F_%T`, 2026-11-18):

```
-rw-rw-r-- 4168 2026-11-18_05:53:20 .summaries/0.5/LEDGER.md
-rw-rw-r-- 4348 2026-11-18_05:45:50 .summaries/0.5/METRICS.jsonl
-rw-rw-r-- 8046 2026-11-18_06:14:19 .summaries/0.5/RESULT.md
-rw-rw-r--   85 2026-11-18_06:11:49 .summaries/0.5/TASK.md
```

**0.4 untouched:** `git status --porcelain -- .summaries/0.4` → empty (exit 0).

**Postcheck 1 (the red proof) before / after the edits:**

```
$ bash -c '! grep -qE "does not exist yet|hard-wired to|The handoff files" hetero_README.md \
    .summaries/0.5/ORCHESTRATION.md .summaries/0.5/handoff_prompt.md .summaries/0.5/NEXT_STEPS.md'
BEFORE: exit 1  (hetero_README.md 1 hit, ORCHESTRATION.md 3, handoff_prompt.md 1, NEXT_STEPS.md 0)
AFTER:  exit 0  (0 hits in all four)
```

**Postcheck 2 (guard, green before and after):** all four files name `summaries/0.5` → `all_four_name_0.5`, exit 0.

**Controls:**

```
$ ./hetero_healthcheck.py   → exit 0
  [ OK ] handoff paths    .summaries/0.5 -> TASK.md, RESULT.md, LEDGER.md, EVIDENCE.md; all str,
           repo-relative, no `/`-on-a-str left in the harness
  [healthcheck] ALL GREEN — safe to launch the orchestrator.

$ ./hetero_selftest.py      → exit 0
  ALL CONTROLS PASS

$ python3 hetero_orch.py --help | grep -c -- '--handoff-dir'   → 3
```

**Smoke round:** a one-line `.summaries/0.5/TASK.md` (no `## Files in scope` section — a declared literal
that is not written fails `scope_complete`) plus `python3 hetero_phase.py --only A8b --skip-plan --max-items 1
--no-commit` → exit 1, `0/1 item(s) DONE`. The verdict is **not** A8b's postchecks this time: the phase
halted at PREFLIGHT with `tree is not clean at this item's start: …` because this round's own docs edits are
the dirt and `git` mutation is forbidden (`head_unchanged` is a HARD check, the driver commits). The
evidence is the four files under 0.5 above plus the empty 0.4 porcelain — exactly the A1 done-when.

**Gate:** `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure` → exit 0,
`100% tests passed, 0 tests failed out of 461`; `ctest --test-dir build -N | tail -1` → `Total Tests: 461`.
Developer profile md5 unchanged: `ac722a6ae5db5ebbde28fac94239fb09`, 1,460,686 bytes.

Source: `.summaries/0.5/RESULT.md` (the A1b round, 2026-11-18).
