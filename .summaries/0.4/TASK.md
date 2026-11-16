# TASK: Finish the standing-brief cleanup in `ideas_handoff_prompt.md` and open `.summaries/0.4/EVIDENCE.md` (docs-only, zero code)

## Files in scope
- `.summaries/0.4/ideas_handoff_prompt.md` — edit in place (394 lines, md5 `5efff06ddeb5d8c8045f98510ffa32e3` at round start).
- `.summaries/0.4/EVIDENCE.md` — **create**; it does not exist at round start.
- `.summaries/0.4/RESULT.md` — your reply file (the harness allows it; write it last).
- Everything else is off-limits: `.summaries/0.4/handoff_prompt.md`, `CONTEXT.md`, `first_handoff.md`, `LEDGER.md`, `IDEAS.md`, `NEXT_STEPS.md`, `METRICS.jsonl`, `TASK.md`, `context_concise.md`, `hist_proof.cpp`, `tests/**`, `src/**`, `include/**`, `CMakeLists.txt`, `tools/**`, `hetero_*.py`, `hetero_README.md`, `hetero_EXAMPLES.md`, `.hetero.env`, `.clineignore`, `CMakePresets.json`, `out/**`, `build/**`.

## Measured state (I verified every one of these in this tree; re-verify, do not invent)
- `ctest --test-dir build -N` → **461**. `build/` is the directory the shipped default `--check-cmd` gates on. The preset tree `out/build/GCC 13.3.0 x86_64-linux-gnu` is **stale at 458** — never quote it.
- `git rev-parse HEAD` → `838ad65`, branch `3.1`. Last **gameplay** commit is `b59d7de` (milestone 4a, suite → 457). `838ad65` added only the orchestrator + `tests/test_hetero_smoke.cpp` (→458); the three uncommitted `[B9]` stream cases in `tests/test_logger.cpp` carry it to 461.
- `md5sum ~/.local/share/blackjack/saves/player_profile.json` → `ac722a6ae5db5ebbde28fac94239fb09`, **1,460,686** bytes.
- Roles: planner = Strata GPU0 `localhost:8080`, `swift-1.5-iq3_s`, 262,144 ctx, vision + mmproj, `--kv int8 --kv-resident 32768`, `~/.cline-planner`. Coder = Strata GPU1 `localhost:8989`, `qwen3.8-flash-next-coder-iq1_m`, 65,536 ctx, text-only, `--kv q4_0 --kv-resident 32768`, `~/.cline-worker`. Handoff = `TASK.md` → `RESULT.md`. `--workers` defaults to 1. Measurement = `METRICS.jsonl`, six hard checks: `gate_passed`, `test_count_not_lower`, `scope_respected`, `scope_complete`, `do_not_touch_clean`, `no_forbidden_reads`.
- **Probe P1 at round start: exit 0, 11 hits, all in `ideas_handoff_prompt.md`, at lines 14, 15, 16, 18, 39, 40, 41, 45, 58, 204, 262.** `handoff_prompt.md` is already clean — do not open it.
- **Probe P2 at round start:** `CONTEXT.md` = `6d3562857085e150cd9843c1983e79ad`, `first_handoff.md` = `1739ad7e08114855f592721b09ca78c2`, `LEDGER.md` = `45bb5ebe2616ba26efbd8c280ed91f06`.
- **Two acceptance lines in the operator brief are literally unachievable in this tree, and the honest form is a delta, not an absolute.** (a) `git diff --stat -- tests src include CMakeLists.txt tools` is **not** empty at round start: `tests/test_logger.cpp | 82 ++++++++++` is the previous round's uncommitted B9 work. Baseline output md5 = `c2b74e0e1bb1d0cb7e45e4137a6b086b`; your round must leave that output **byte-identical**. (b) `git diff --name-only` already lists 11 pre-existing dirty harness files (baseline sorted md5 `db26c2c2bad6c3a146b121164bf27587`; `git status --porcelain` sorted md5 `37c52d30b3647144294ea7c2160c878c`). Your round must add exactly `ideas_handoff_prompt.md` (tracked) and `EVIDENCE.md` (untracked) to that set, and nothing else.
- `315/315` and `457/457` have **zero** hits in the two P1 files (verified). They live in `CONTEXT.md`/`NEXT_STEPS.md`, which are history and off-limits. Do not go hunting for them.

## Do exactly
1. **Probe P1 BEFORE any edit** (this is the red record; there is no code test to write this round, the suite is the test and it is already green):
   `grep -nE '452/452|457/457|e0dbffd|859525be0995ce94fab3fb52946b9017|1,442,174|PLAN\.md|localhost:1234|Qwen3\.5-9B|LM Studio|64k context|--workers 2|315/315' .summaries/0.4/handoff_prompt.md .summaries/0.4/ideas_handoff_prompt.md; echo "EXIT=$?"`
   Expect exit 0 with the 11 lines above. Paste the full output into RESULT.md.
2. **Probe P2 BEFORE any edit**: `md5sum .summaries/0.4/CONTEXT.md .summaries/0.4/first_handoff.md .summaries/0.4/LEDGER.md` — record the three values.
3. **Baseline suite, in `build/` only**: `ctest --test-dir build -N | tail -1` (expect 461) and `ctest --test-dir build -j8 --output-on-failure 2>&1 | tail -n 6` (expect `100% tests passed, 0 tests failed out of 461`). Record both.
4. **Rewrite the orchestration header of `ideas_handoff_prompt.md`** — replace lines **10–18** (heading `## Autonomous orchestration framework (how this run is executed)` through the `Run sequence:` paragraph, keeping the blank-line structure) with exactly this block, verbatim:

   ```
   ## Autonomous orchestration framework (how this run is executed)

   This feature round is carried out by the **heterogeneous Cline orchestrator** (`hetero_orch.py`), not a single model:

   - **Planner** = Strata on GPU0 (`localhost:8080`) — `swift-1.5-iq3_s`, 262,144 ctx, **vision** + mmproj, `--kv int8 --kv-resident 32768`, config `~/.cline-planner`. Reads this prompt and the `IDEAS.md`/`NEXT_STEPS.md` ledger, runs in **plan mode** (`-p`), and writes the work order **`.summaries/0.4/TASK.md`**. Screenshot/vision analysis happens here.
   - **Coder** = Strata on GPU1 (`localhost:8989`) — `qwen3.8-flash-next-coder-iq1_m`, **65,536 ctx, text-only** (no `--vision`), `--kv q4_0 --kv-resident 32768`, config `~/.cline-worker`. That is **~60,705 usable** after Cline's 4,831-token prompt, so it must read `.summaries/0.4/TASK.md` **first** — `CONTEXT.md` (~75k tokens) exceeds its whole window and the request dies HTTP 400; `NEXT_STEPS.md` (~24.5k) and `IDEAS.md` (~34.4k) fit but spend most of its room, so open them only when `TASK.md` says to. It writes `.summaries/0.4/RESULT.md` back to the planner.
   - **Handoff is file-based**: planner writes `TASK.md`; the coder reads it and answers in `RESULT.md`. No live model-to-model calls — this keeps the handoff inspectable, resumable and independent of context-window limits. **`--workers` defaults to 1** (`hetero_orch.py:437`); 2 only when `TASK.md` carries explicit `## Chunk N` headings.
   - **Measurement**: each round appends one JSON line to `.summaries/0.4/METRICS.jsonl` (`hetero_metrics.py`) — six hard checks: `gate_passed`, `test_count_not_lower`, `scope_respected`, `scope_complete`, `do_not_touch_clean`, `no_forbidden_reads`; `--strict` makes a failure change the exit code.
   - **`## Files in scope` is enforced in both directions.** `scope_respected` fails an edit outside the declared set; `scope_complete` fails a declared **literal** file that the round never changed — so name every file you expect to be written, one bullet each. Globs (`tests/**`) are satisfied by any matching edit and are never demanded by name.
   - Run sequence: `export PATH="$HOME/.local/bin:$PATH"` → `set -a; source .hetero.env; set +a` → `./hetero_setup.py` (resolves served model ids) → `./hetero_healthcheck.py` (preflight) → `./hetero_orch.py "<task>" --verify`; the default `--check-cmd` is `cmake --build build -j4 && ctest --test-dir build --output-on-failure`. Add `--brief ideas_handoff_prompt.md` for a feature round, `--vision "<script>"` for screenshots. **One round = one feature; keep the suite green.**
   - The five historical breaks this framework fixed are recorded once in `hetero_README.md` — read it rather than re-deriving them.
   ```
   That block is 10 lines where the old one was 9, so every line below it shifts **+1**.
5. **Fix the state bullet, old lines 39–45 (new 40–46)** — replace the bullet that opens `- Suite **452/452** green` with:
   ```
   - Suite **461/461** green, 0 failed at `-j8` in `build/` (~12s; the shipped default gate tests `build/`, and
     `ctest --test-dir build -N` → **461** — the preset tree `out/build/GCC 13.3.0 x86_64-linux-gnu` is **stale at
     458**, never quote its number), code HEAD `838ad65` (branch `3.1`; the last **gameplay** commit is `b59d7de` =
     the shoe-record share, milestone 4a, which took the suite to 457; `838ad65` added only the orchestrator plus
     `tests/test_hetero_smoke.cpp`, and the three uncommitted `[B9]` stream cases in `tests/test_logger.cpp` carry it
     to 461); configure + build clean (warnings only — the pre-existing implicit-`this` deprecation in
     `GameRenderer.cpp`'s `modeTable()` lambdas), and a **fresh-directory** clean build exits 0. The suite is
     hermetic: `test_support::ProcessHomeIsolation` covers every process, and the developer's real profile md5 is
     stable across a suite run (`ac722a6ae5db5ebbde28fac94239fb09`, 1,460,686 bytes, unchanged across the round).
   ```
6. **Remove the three remaining `e0dbffd` tokens without rewriting any claim** (the commit is real history; the literal string is what P1 forbids, so cite the commit by its message, not its hash):
   - old line 58 (new 59): `**B28** \`b8663a6\` + \`e0dbffd\`)` → `**B28** \`b8663a6\` + the on-screen check that locked them)`.
   - old line 204 (new 205), the `#4` row of the per-idea table: `the Daily's one-and-done screens \`66dbd4d\` + B28 \`b8663a6\` + \`e0dbffd\`.` → `the Daily's one-and-done screens \`66dbd4d\` + B28 \`b8663a6\` + the on-screen check that locked them.` **Nothing else in that row changes** — `Suite 452 → **457**`, the milestone hashes, the decisions and the "do not build a ghost" clause stay verbatim.
   - old line 262 (new 263): `(baseline **452/452**; never finish with a lower count than you started)` → `(baseline **461/461**; never finish with a lower count than you started)`.
   - Leave verbatim: the calibration growth series at old line 270 (`316 → 378 → … → **452**`) and old line 276 (`the suite is at 452`) — they are a historical series, not the baseline, and P1 does not match them. Note this in RESULT.md as a deliberate, reported choice.
7. **Create `.summaries/0.4/EVIDENCE.md`** with exactly this content (the B9 entry is **copied verbatim** from `RESULT.md:166-173` — read that range, do not re-derive, do not re-measure, do not reword):
   ```
   # EVIDENCE — phase 0.5 evidence ledger (Blackjack2, branch `3.1`)

   The ledger the §11 rows point at: measured evidence entries, newest first. `LEDGER.md` is the orchestrator's
   append-only round log and is never edited here; `RESULT.md` is the coder's reply and is the source of the
   entries copied below.

   ## Current measured baseline

   Suite **461/461**, 0 failed at `-j8` in `build/` (`ctest --test-dir build -N` → 461; the preset tree
   `out/build/GCC 13.3.0 x86_64-linux-gnu` is stale at 458 — not the gate's directory); code HEAD `838ad65`
   (branch `3.1`, last gameplay commit `b59d7de`); developer profile
   `~/.local/share/blackjack/saves/player_profile.json` md5 `ac722a6ae5db5ebbde28fac94239fb09`, 1,460,686 bytes,
   unchanged across the suite run; suite status **green, hermetic, flake-free**.

   ## §11 evidence entries

   ### B9 — Logger flush-per-record, StreamLog half (2026-11-16)

   > §11 B9 (Logger flush-per-record): the StreamLog half is now locked by
   > `tests/test_logger.cpp:121-201` — three `[Logger][B9]` cases named `B9 stream: …`
   > (ctest #359/#360/#361) that drive `Logger::info()/warn()/debug()` through
   > `std::cout`'s swapped streambuf and assert the composed payload lands in the sink
   > synchronously at the semicolon. Red under the `std::endl` -> `"\n"` probe at
   > `src/Logger.cpp:37` (#359/#360/#361 + the pre-existing #356/#358 fail), green with
   > `std::endl` restored; suite 458 -> 461, 0 failures, profile md5 unchanged.
   > Test-only: `git diff -- src/Logger.cpp` empty.

   Source: `RESULT.md:164-173` ("The §11 evidence line I would write (NOT written — planner's job)").
   It was drafted by the B9 round and never written into any ledger; it is recorded here verbatim.
   ```
8. **Re-run Probe P1** (same command) — expect **exit 1, zero output**. Re-run Probe P2 — expect the three md5s from step 2 byte-identical.
9. **Re-run the suite, last**: `cmake --build build -j4` then, after it exits, `ctest --test-dir build -j8 --output-on-failure 2>&1 | tail -n 6` and `ctest --test-dir build -N | tail -1`. Never run a build concurrently with a ctest run against the same `build/` (it produces `Text file busy` and deletes the test binary).
10. **Write `RESULT.md`** with: P1's full red output + exit code; P1's post-edit output (empty) + exit 1; the P2 md5s before and after; the suite count and pass/fail before and after; the **exact line ranges touched** in `ideas_handoff_prompt.md` measured on the **post-edit** file (`grep -n 'Autonomous orchestration framework\|461/461\|ac722a6ae5db5ebbde28fac94239fb09\|the on-screen check that locked them' .summaries/0.4/ideas_handoff_prompt.md`) and the note that the header grew 9→10 lines; the md5 of `git diff --stat -- tests src include CMakeLists.txt tools` after the round (must equal `c2b74e0e1bb1d0cb7e45e4137a6b086b`); `git diff --name-only` and `git status --porcelain` after the round; and the two unachievable-as-written acceptance lines restated in the delta form above.

## Acceptance
- Probe P1 exits **1** with **zero** output.
- `git diff --name-only` gains exactly one entry over the baseline set (`ideas_handoff_prompt.md`); `git status --porcelain` gains exactly two (`?? .summaries/0.4/EVIDENCE.md`, `M .summaries/0.4/ideas_handoff_prompt.md`) plus the harness's own `RESULT.md`/`TASK.md`/`LEDGER.md`/`METRICS.jsonl`. No other path moves.
- `git diff --stat -- tests src include CMakeLists.txt tools` is **byte-identical to the round-start baseline** (`tests/test_logger.cpp | 82 ++++++++++`, md5 `c2b74e0e1bb1d0cb7e45e4137a6b086b`) — this round adds **zero** lines to it.
- Suite **461/461, 0 failed** at `-j8` in `build/`; `ctest --test-dir build -N` is **461** before and after, and every test ID is identical before and after (zero code change ⇒ zero discovery change).
- Probe P2's three md5s unchanged: `6d3562857085e150cd9843c1983e79ad`, `1739ad7e08114855f592721b09ca78c2`, `45bb5ebe2616ba26efbd8c280ed91f06`.
- `EVIDENCE.md` exists, contains the B9 blockquote copied from `RESULT.md:166-173` and one "Current measured baseline" line carrying test count, HEAD, profile md5 + byte size, suite status.
- `ideas_handoff_prompt.md`'s per-idea table, slate order, shelved-idea section, reading order and hard guardrails are byte-identical to before, **except** the single `e0dbffd` token in the `#4` row.
- `scope_complete` reports both declared literal files as `delivered`/`created` — that is why both must be written.

## Guardrails
- Docs only. No `.cpp`, no `.hpp`, no test file, no `CMakeLists.txt`, no `hetero_*.py`, no `.hetero.env`, no `tools/**`. This round changes zero code, so the test count and every test ID must be identical before and after.
- `CONTEXT.md`, `first_handoff.md`, `LEDGER.md`, `IDEAS.md`, `NEXT_STEPS.md` are the historical record and MUST stay byte-identical. Correcting history is a scope violation, not a fix. `LEDGER.md` is appended by the orchestrator, never by you.
- **Do not open `CONTEXT.md`** (hard `no_forbidden_reads` violation, and it exceeds your window → HTTP 400). Do not open `IDEAS.md` or `NEXT_STEPS.md` — this round needs neither. `RESULT.md` is the only history you read, and only lines 164–173.
- Do not edit `TASK.md`, `handoff_prompt.md`, `METRICS.jsonl`, `LEDGER.md`.
- Do not run a fresh configure, a `cmake --preset`, the orchestrator, any `hetero_*.py`, or any `tools/visual_check/` script. Build only into the existing `build/`.
- Never finish with a lower test count than you started. If a probe result contradicts this brief, **report it in RESULT.md**; do not work around it, do not touch an out-of-scope file to make it pass.
- If a claim you are about to write is not one of the values in "Measured state", measure it first — do not invent a number.
- Preserve the file's existing style: em-dashes, backticked code, two-space continuation indents inside bullets, no tabs.

## Do NOT touch
- `.summaries/0.4/CONTEXT.md`, `.summaries/0.4/first_handoff.md`, `.summaries/0.4/LEDGER.md`, `.summaries/0.4/IDEAS.md`, `.summaries/0.4/NEXT_STEPS.md`, `.summaries/0.4/handoff_prompt.md`, `.summaries/0.4/TASK.md`, `.summaries/0.4/METRICS.jsonl`, `.summaries/0.4/context_concise.md`, `.summaries/0.4/hist_proof.cpp`
- `tests/test_logger.cpp`, `src/Logger.cpp`, `include/Logger.hpp`, `tests/test_hetero_smoke.cpp`, `CMakeLists.txt`, `src/**`, `include/**`, `tools/**`
- `hetero_orch.py`, `hetero_metrics.py`, `hetero_lib.py`, `hetero_trace.py`, `hetero_selftest.py`, `hetero_setup.py`, `hetero_healthcheck.py`, `hetero_coder_ctx.py`, `hetero_README.md`, `hetero_EXAMPLES.md`, `.hetero.env`, `.clineignore`
- In `ideas_handoff_prompt.md`: the per-idea table rows other than the one `e0dbffd` token, the slate order (lines ~214–217), the `#6 IS SHELVED` section, the Step 1 reading order, the Step 3 working rules, and the hard guardrails section.
