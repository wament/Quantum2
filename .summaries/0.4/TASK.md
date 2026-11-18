# TASK: A1a — Repoint the harness's handoff dir at `.summaries/0.5/` (code only)
## Files in scope
- `hetero_lib.py`
- `hetero_orch.py`
- `hetero_metrics.py`
- `hetero_healthcheck.py`
- `hetero_selftest.py`
## Read first
- `hetero_lib.py` lines 28-70 -- where the shared constants live; the new resolver goes here (single source of truth)
- `hetero_orch.py` lines 1-30 -- module docstring line 19, "The communication medium is MARKDOWN, in .summaries/0.4/"
- `hetero_orch.py` lines 55-90 -- the `HANDOFF_DIR = Path(".summaries") / "0.4"` constant at line 69 and its neighbours
- `hetero_orch.py` lines 195-270 -- `PLANNER_RULES` / `CODER_RULES` text: the literal 0.4 paths that must be derived (the archive citations at 244-249 stay)
- `hetero_orch.py` lines 270-300 -- `planner()` builds `handoff`, `task_rel`, `brief_rel` from the module constant
- `hetero_orch.py` lines 330-350 -- `coder()` builds `task_rel` / `result_rel` from the module constant
- `hetero_orch.py` lines 440-505 -- `ledger()` (line 446) and argparse: description (456), `--brief` help (460), `--no-metrics` help (499)
- `hetero_orch.py` lines 505-545 -- `main()`: `handoff = repo / HANDOFF_DIR` (512), the brief-not-found message (517), the metrics baseline call
- `hetero_metrics.py` lines 40-110 -- `HANDOFF_DIR` (54), `FORBIDDEN_READS` (60), the literal `ALWAYS_ALLOWED` tuple (69-76)
- `hetero_metrics.py` lines 205-250 -- `scope_from_task` / `scope_check`, the consumer that appends `ALWAYS_ALLOWED`
- `hetero_metrics.py` lines 580-600 -- `reads_from_read_list`, the other `ALWAYS_ALLOWED` consumer
- `hetero_healthcheck.py` lines 1-100 -- docstring line 12 and `_probe_ignore()` (74-84), the failure text naming "the 0.4 handoff"
- `hetero_selftest.py` lines 1-140 -- the inline B9 fixture, control #1 (62-77), `DIRTY = live["porcelain"]` (84)
- `hetero_selftest.py` lines 140-261 -- controls (g)-(o) and the final `assert all(...)`, where the new controls attach
- Note (no read needed): `hetero_metrics.py:641` `write_metrics` builds `Path(repo) / HANDOFF_DIR / METRICS_FILE`; it follows the resolver automatically once the constant is derived. `hetero_phase.py` needs no change — its `orch_supports_handoff_dir()` probe flips true the moment `--handoff-dir` appears in `--help`, and `build_cmd` then passes the flag.
## Do exactly
1. **Write the failing test FIRST and confirm it is red.** Add two controls to `hetero_selftest.py`, in the `bad` list style of controls (a)-(o), labelled exactly **`0.5 handoff scope exempt`** (control p) and **`0.5 out-of-scope edit caught`** (control q). Control p: a synthetic plan whose scope is `.summaries/0.5/RESULT.md`, with that path's baseline hash pinned to a wrong value so it reads as delivered — assert `scope_respected` is OK (the derived `ALWAYS_ALLOWED` exempts it). Control q: a synthetic plan scoped to `hetero_selftest.py` with `.summaries/0.5/notes.md` pinned as touched — assert `scope_respected` FAILS and names the path, and assert `do_not_touch_observable` proves the path is OBSERVABLE (a control that passes because the path resolves to nothing is the bug this project has hit three times). Run `./hetero_selftest.py` and record the red output verbatim in `RESULT.md`: before the fix both go MISSED, because `ALWAYS_ALLOWED` is built from literal `.summaries/0.4/...` strings, so `.summaries/0.5/RESULT.md` is not exempt and an out-of-scope `.summaries/0.4/...` edit is not named.
2. `hetero_lib.py`: add `HETERO_HANDOFF_DIR = ".summaries/0.5"` and a `handoff_dir()` resolver that returns `os.environ.get("HETERO_HANDOFF_DIR", HETERO_HANDOFF_DIR)` **read at call time**, as a repo-relative **string** (no `Path` normalisation to absolute). This is the single source of truth; orch and metrics both call it.
3. `hetero_orch.py`: delete the `HANDOFF_DIR` constant at line 69; add a `--handoff-dir DIR` flag (metavar `DIR`, help states the path is **relative to the repo root**, default from `H.handoff_dir()`); in `main()` resolve it and propagate it once — set `os.environ["HETERO_HANDOFF_DIR"]` and call the metrics setter — **before** the first `M.baseline()` call, and rebind the module-level dir used by `planner()`, `coder()` and `ledger()`. Derive from the resolved dir: the docstring line 19, the argparse description (456), the `--brief` help (460), the startup/brief-not-found line (517), the `--no-metrics` help (499), and the coder's handoff-path text. Leave the archive citations at 244-249 (`.summaries/0.4/CONTEXT.md`, `.summaries/0.4/IDEAS.md`) as literal 0.4 paths — they name the archive, not the handoff.
4. `hetero_metrics.py`: delete the constant at line 54; set `HANDOFF_DIR = H.handoff_dir()` and build `ALWAYS_ALLOWED` as `tuple(f"{HANDOFF_DIR}/{n}" for n in ("RESULT.md","TASK.md","LEDGER.md","EVIDENCE.md","METRICS.jsonl"))`; add `set_handoff_dir(d)` that rebinds both. **Keep `FORBIDDEN_READS` keyed by BASENAME** (`CONTEXT.md` hard, `NEXT_STEPS.md`/`IDEAS.md` soft) — do not key it by path.
5. `hetero_healthcheck.py`: derive the `.clineignore` failure message from the resolved dir and probe the resolved dir rather than 0.4.
6. `hetero_selftest.py`: make it green at a CLEAN tree. Control #1 must stop rebuilding the B9 baseline from `live["porcelain"]` (it only passes while `tests/test_logger.cpp` is dirty, and that file was committed at `9a29148`); the negative controls must stop sourcing their paths from `live["porcelain"]` (line 84). Synthesize the fixture's dirty-path set in memory (pin baseline hashes as controls (j)-(m) already do) so every control is non-vacuous with a clean tree, and every control prints `DETECTED`.
7. Re-run everything: `cmake --build build -j8 > /tmp/b.log 2>&1; tail -20 /tmp/b.log`, then `ctest --test-dir build -j8 --output-on-failure > /tmp/t.log 2>&1; grep -E 'Failed|tests passed' /tmp/t.log` (expect 461/461), then `./hetero_selftest.py`, `./hetero_healthcheck.py`, and the four POSTCHECK one-liners.
8. Commit only if green: `tools(0.5 A1a): repoint the orchestrator's handoff dir at .summaries/0.5`.
## Acceptance
- `./hetero_healthcheck.py` exits 0.
- `./hetero_selftest.py` is green at a CLEAN tree with every control printing `DETECTED` (including the two new 0.5 controls, which were red in step 1).
- `python3 hetero_orch.py --help | grep -q -- '--handoff-dir'` succeeds.
- `python3 -c "import hetero_metrics as M; d=str(M.HANDOFF_DIR); assert d == '.summaries/0.5', d; assert '.summaries/0.5/RESULT.md' in M.ALWAYS_ALLOWED, M.ALWAYS_ALLOWED; print('handoff dir', d, '- ALWAYS_ALLOWED derived')"` succeeds.
- `python3 -c "import hetero_metrics as M; assert set(M.FORBIDDEN_READS) == {'CONTEXT.md','NEXT_STEPS.md','IDEAS.md'}, M.FORBIDDEN_READS; print('forbidden reads still keyed by basename')"` succeeds.
- `python3 -c "import hetero_orch as O; O.ledger('.', 'A1a probe')"` creates `.summaries/0.5/LEDGER.md`, and `git status --porcelain -- .summaries/0.4` shows nothing new.
- Suite **461/461** in `build/`; tree clean apart from the five scope files and the harness's own `.summaries/0.5/LEDGER.md`.
## Guardrails
- Read by line range only, from the list above. `hetero_lib.py` is the only whole-file read allowed. Never dump a whole file, never `grep -n '' FILE | sed -n 'X,Yp'`, never read a full build/test log (redirect, then `tail`/`grep` the verdict lines).
- Open **no `.md` file at all**. Target ≤25k tokens read; if you catch yourself reading instead of editing, make the next call an edit.
- Code only. The prose that quotes the old path belongs to A1b.
- `--handoff-dir` takes a path **relative to the repo root** — every path `hetero_metrics` compares is repo-relative. State this in `RESULT.md`.
- One item only: no other Part A / Part B work, nothing written outside the five scope files.
- Never finish with a test count lower than 461. No production C++ change; no `.clineignore` change (A10: 0.4 stays visible, the coder is kept out by measurement, not by the ignore file).
- A control that passes because its path resolves to nothing is a failure, not a pass — assert observability.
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
- `hetero_README.md`
- `.summaries/0.5/ORCHESTRATION.md`
- `.summaries/0.5/handoff_prompt.md`
- `.summaries/0.5/NEXT_STEPS.md`
- `hetero_phase.py` (its `--handoff-dir` probe is meant to flip true; do not "help" it)
- `.clineignore`
## Carry over
- A1b owns every word of the four documents that still quote `.summaries/0.4/` as the handoff medium and claim the flag does not exist; A1a changed no prose.
- `hetero_phase.py:resolve_handoff_dir()` now returns `.summaries/0.5` and `build_cmd()` passes `--handoff-dir` on every subsequent phase round — that is the intended effect, not a regression.
- `.summaries/0.5/LEDGER.md` and `.summaries/0.5/METRICS.jsonl` are created by the harness, not by hand; `.summaries/0.4/` stays visible and stays the archive.
- The selftest fixture is now synthetic (in-memory dirty set + pinned baseline hashes), so it no longer rots with tree state — keep it that way when adding controls.
- A9's open decisions belong to the Part B ideas and were deliberately not answered here.
