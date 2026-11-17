# TASK: A1 — Repoint the orchestrator's handoff dir at `.summaries/0.5/` with a single source of truth

## Files in scope
- `hetero_lib.py` — add `HETERO_HANDOFF_DIR` (default `.summaries/0.5`) + a resolver helper; the single source of truth.
- `hetero_orch.py` — drop its module constant, add `--handoff-dir DIR`, derive every handoff path and every handoff string from the resolved dir.
- `hetero_metrics.py` — drop its module constant, build `ALWAYS_ALLOWED` from the resolved dir, keep `FORBIDDEN_READS` keyed by basename.
- `hetero_healthcheck.py` — derive the `.clineignore` failure message from the resolved dir and probe the resolved dir.
- `hetero_selftest.py` — the new 0.5 control (step 1) + make the file green at a CLEAN tree.
- `hetero_README.md` — its `## The handoff files (.summaries/0.4/)` heading (line 49), the `METRICS.jsonl` sentence (line 225) and the flags table (line ~42) become false the moment the flag exists.
- `.summaries/0.5/ORCHESTRATION.md` — the `⚠ --handoff-dir does not exist yet` block (lines 198-200, 232), the §6 table, §12-A (lines 420-427).
- `.summaries/0.5/handoff_prompt.md` — the `⚠ The harness is still hard-wired to .summaries/0.4/` bullet (lines 76-79) and Step 0 (lines 155-169).
- `.summaries/0.5/NEXT_STEPS.md` — strike A1 (lines 105-140); record what shipped and what was deliberately not built.

## Do exactly
1. **Write the failing test FIRST and confirm it is red.** Add control **(p)** to `hetero_selftest.py` — the **0.5-scope control**, printed as `out-of-scope edit in .summaries/0.5` plus `0.5 RESULT.md exempt`. It asserts three things: (i) `M.scope_check([".summaries/0.5/RESULT.md"], ["hetero_lib.py"]) == []` (the handoff medium is exempt through the **derived** list); (ii) a synthetic after-state whose porcelain contains `.summaries/0.5/EVIDENCE.md` makes `scope_respected` go **red** and name that path, and the control asserts `M._observable(repo, ".summaries/0.5/EVIDENCE.md") is True` first — a control that passes because the path resolves to nothing is the bug this project has hit three times; (iii) `M.scope_check([".summaries/0.4/RESULT.md"], ["hetero_lib.py"])` **names** `.summaries/0.4/RESULT.md` (0.4 is no longer exempt).
   Confirm red now, before touching any code, with the direct probe (the in-file control is unreachable until step 6, because `hetero_selftest.py` aborts at line 70):
   `python3 -c "import hetero_metrics as M; print(M.scope_check(['.summaries/0.5/RESULT.md'],['hetero_lib.py'])); print(M.ALWAYS_ALLOWED)"`
   — today it returns `['.summaries/0.5/RESULT.md']` and the five literal `.summaries/0.4/...` strings. **Paste that red output into `RESULT.md`.**
2. `hetero_lib.py`: add `HETERO_HANDOFF_DIR = ".summaries/0.5"` and `def handoff_dir(cli_value: str | None = None) -> str` — precedence `cli_value` → `os.environ["HETERO_HANDOFF_DIR"]` → the constant; strip a trailing `/`; **never** `resolve()` it (every path `hetero_metrics` compares is repo-relative). Stdlib only; do not import `hetero_metrics` (cycle).
3. `hetero_orch.py`: delete `HANDOFF_DIR` (line 69). Add `--handoff-dir DIR` to the parser (help text states the path is **relative to the repo root**, default from `HETERO_HANDOFF_DIR`). In `main()`, right after `args = ap.parse_args()`: resolve, set `os.environ["HETERO_HANDOFF_DIR"]`, and call the metrics setter from step 4 — before `M.baseline` / `M.acceptance` / `M.write_metrics`. Derive from the resolved dir: the module docstring's "MARKDOWN, in .summaries/0.4/" (line 19), `CODER_RULES`' forbidden-read sentence (line 227), the parser `description` (416), the `--brief` help (420), the `--no-metrics` help (453), the "Pass --brief <file> that exists in …" line (471), and the startup/ledger lines. Keep the historical prose at line 347 alone.
4. `hetero_metrics.py`: delete `HANDOFF_DIR` (line 53); `import hetero_lib as H`; `HANDOFF_DIR = H.handoff_dir()` at import (the postcheck reads `str(M.HANDOFF_DIR)`); build `ALWAYS_ALLOWED` (lines 64-69) as **strings** `f"{HANDOFF_DIR}/RESULT.md"` etc. for `RESULT.md, TASK.md, LEDGER.md, EVIDENCE.md, METRICS.jsonl` — a tuple of `Path` fails the `in` postcheck. Add `def set_handoff_dir(p: str)` that rebinds `HANDOFF_DIR` and rebuilds `ALWAYS_ALLOWED` (both are read as globals at call time in `scope_check`:239 and `write_metrics`:532, so rebinding is enough). **Leave `FORBIDDEN_READS` (line 60) keyed by basename** — `CONTEXT.md` hard, `NEXT_STEPS.md`/`IDEAS.md` soft; do not key it by path.
5. `hetero_healthcheck.py`: derive the `.clineignore` message (line 80) and docstring line 12 from the resolved dir, and fail when the resolved dir itself is a `.clineignore` line (today only `.summaries/0.0/`–`.summaries/0.3/` are, so it stays green).
6. `hetero_selftest.py` — **make it green at a CLEAN tree** (measured: `git status --porcelain` is only `.summaries/0.4/LEDGER.md`, and the file currently dies at line 70, `the real B9 round must PASS`, because `tests/test_logger.cpp` was committed at `9a29148`). Control #1 (lines 53-70) and the negative controls (lines 77-118) source their dirty paths from `live["porcelain"]`, so they are no-ops on a clean tree. Synthesize the fixture's dirty-path set **in memory** — a temp git repo under `/tmp` (create, commit, dirty, score, delete) is the recommended shape; monkeypatching the after-state is acceptable. Constraints: no mutation of this repo, nothing written inside the tree, every control prints `DETECTED`, and the synthesized set is printed so non-vacuity is visible.
7. Docs, same commit: `hetero_README.md`, `ORCHESTRATION.md` (delete the `--handoff-dir does not exist yet` warning, add the flag to the table, rewrite §12-A), `handoff_prompt.md` (rewrite the hard-wired bullet; replace Step 0 with the A8 block), `NEXT_STEPS.md` (strike A1). Name the **function**, not the line, in anything you write down.
8. Re-run the full suite and every postcheck, then commit as `tools(0.5 A1): repoint the orchestrator's handoff dir at .summaries/0.5`.

## Acceptance
- `./hetero_healthcheck.py` exits **0**; `./hetero_selftest.py` is **green at a clean tree** (all controls `DETECTED`, including the new (p)).
- `python3 hetero_orch.py --help` shows `--handoff-dir`.
- `M.HANDOFF_DIR == '.summaries/0.5'`, `'.summaries/0.5/RESULT.md' in M.ALWAYS_ALLOWED`, and `set(M.FORBIDDEN_READS) == {'CONTEXT.md','NEXT_STEPS.md','IDEAS.md'}`.
- A direct write proves the plumbing without a coder leg: `python3 -c "import hetero_orch as O; O.ledger('.', 'A1 smoke')"` creates `.summaries/0.5/LEDGER.md`, and `M.write_metrics('.', {...})` appends to `.summaries/0.5/METRICS.jsonl`; `git status --porcelain -- .summaries/0.4` shows **nothing new**.
- Suite **461/461** at `-j8` (no C++ is touched; never finish below the starting count), clean tree at the end.
- **Operator, after this commit lands** (not inside this round): write a one-line `.summaries/0.5/TASK.md`, run `python3 hetero_phase.py --only A8 --skip-plan --max-items 1 --no-commit`, and confirm `TASK.md`, `RESULT.md`, `LEDGER.md`, `METRICS.jsonl` all appear under `.summaries/0.5/` with `.summaries/0.4` untouched.

## Guardrails
- **One item only.** A1 and nothing else: no A8/A3/A5/A4/A9/A10, no Part B slate item, no "while I'm here" change.
- `--handoff-dir` takes a path **relative to the repo root** (the open decision — every path `hetero_metrics` compares is repo-relative). A9's decisions belong to the Part B ideas; answer none of them here.
- `hetero_phase.py` needs **no change** — it probes `--help` for `--handoff-dir` (line 217) and starts passing the flag the moment it exists. Leave `LEGACY_HANDOFF` alone.
- **Do not run `hetero_phase.py` during this round**: it writes `.summaries/0.5/PHASE_LEDGER.md` and `.summaries/0.5/PHASE_METRICS.jsonl`, which are not in `ALWAYS_ALLOWED`, so they would fail `scope_respected` on the round that is creating the exemption.
- This round's **own** handoff stays in `.summaries/0.4/` (the running orchestrator imported the old constant). Write `.summaries/0.4/RESULT.md`; do not hand-write a 0.5 `RESULT.md`.
- Do not add `HETERO_HANDOFF_DIR` to `.hetero.env` — the default in `hetero_lib.py` is the single source of truth; an env entry is a second one.
- Do not touch `.clineignore`, and never add a blanket `.summaries/` rule (the healthcheck fails on it; A10 owns that decision).
- Do not correct history: `.summaries/0.4/CONTEXT.md`, `first_handoff.md` and `LEDGER.md` stay byte-identical; `LEDGER.md` is appended by the orchestrator, never by an agent.
- Keep the `hetero_selftest.py` `TASK.md` fixture **inlined** — do not re-couple it to a live `TASK.md`.
- Do not invent a number: `ctest -N | tail -1`, `git rev-parse --short HEAD`, `md5sum ~/.local/share/blackjack/saves/player_profile.json` before and after.

## Do NOT touch
- `.summaries/0.4/CONTEXT.md`
- `.summaries/0.4/first_handoff.md`
- `.summaries/0.4/IDEAS.md`
- `.summaries/0.4/NEXT_STEPS.md`
- `.summaries/0.4/hist_proof.cpp`
- `main.cpp`
- `CMakeLists.txt`
- `src/GameRenderer.cpp`
- `src/Replay.cpp`
- `src/ReplayView.cpp`
- `tests/test_logger.cpp`
