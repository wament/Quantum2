# `hetero_orch.py` — worked examples

All commands are for **this** repo and the endpoints that actually run here
(planner `:8080`, coder `:8787`). Defect IDs (`B9`, `U13`), idea numbers, test counts and the
build preset are real, so you can paste these. For the architecture and the *why*, read
`hetero_README.md` first.

## 0. Every session, once

```bash
cd ~/Documents/Quantum2
export PATH="$HOME/.local/bin:$PATH"     # clite lives here (see hetero_README.md)
set -a; source hetero/.hetero.env; set +a       # pins both roles: -P/-m/URL per role
```

`source` is what stops `-m` from drifting when a model id changes. `hetero_setup.py` rewrites it.

**The context budget, so you can size a task.** The coder runs `--max-context 65536`; Cline's
own prompt costs 4,831, leaving **~60,705 tokens**. `TASK.md` is capped at **6,000 tokens**
(`TASK_TOKEN_BUDGET`) — not because it must fit, but because every token in it is re-sent on
every iteration and crowds out the source files the coder reads. Rough sizing:

| Content | ~Tokens |
|---|---|
| Cline system prompt + tool schemas | 4,831 (fixed) |
| `TASK.md` at the cap | 6,000 |
| A mid-sized C++ source file | 2,000–6,000 |
| `NEXT_STEPS.md` / `IDEAS.md` | 24,500 / 34,400 (fit, but leave them to the planner) |
| `CONTEXT.md` | ~75,000 — **exceeds the window; the coder must never open it** |

## 1. Preflight — always, before a round

```bash
hetero/lib/hetero_healthcheck.py
```

Exits non-zero on: missing `clite`, a dead server, a providers.json whose **key** is not a
registered provider id, a context ceiling too small for Cline, or a `.clineignore` that hides
`.summaries/`. Every one of those has burned this project once. Chain it so a round cannot
start into a silent misconfiguration:

```bash
hetero/lib/hetero_healthcheck.py && hetero/lib/hetero_orch.py "B9: flush the logger per record"
```

## 2. The smallest useful round (defect work)

```bash
hetero/lib/hetero_orch.py "B9: make Logger flush per record so a crash cannot lose the last log lines"
```

Flow: planner reads `handoff_prompt.md` + `CONTEXT.md` §11/§5 + the `B9` section of
`NEXT_STEPS.md` → writes `.summaries/0.4/TASK.md` → coder implements → writes `RESULT.md`.
No gate, so it stops after the coder. Add `--verify` to run the gate.

## 3. The round you will run most (with the gate)

```bash
hetero/lib/hetero_orch.py "B9: flush the logger per record" --verify \
  --check-cmd "cmake --build 'out/build/GCC 13.3.0 x86_64-linux-gnu' -j$(nproc) && ctest --test-dir 'out/build/GCC 13.3.0 x86_64-linux-gnu' -j$(nproc) --output-on-failure"
```

That is `NEXT_STEPS.md`'s §"Verification gate". The suite is ~458 tests / ~12 s serial, so the
parallelism is not the bottleneck; **you can omit `--check-cmd` entirely** and the default sizes
its own `-j` from cores **and** free RAM (`hetero_lib.build_jobs()/test_jobs()` — see
`README.md` §"Tuning CPU parallelism"; pin it with `HETERO_BUILD_JOBS` / `HETERO_TEST_JOBS`).
Exit code 0 = PASSED; non-zero triggers a bounded fix round (`--max-rounds`).

The gate's log is **trimmed to 3,500 chars** before the coder sees it (`trim_log`) — the full
log is far past the coder's window and used to kill every verify round with HTTP 400.

## 4. Fast gate while iterating, full gate before you stop

```bash
# fast: one test file, seconds
--check-cmd "cmake --build build -j$(nproc) && ctest --test-dir build -R 'B9|Logger' --output-on-failure"

# full: the whole suite, the only thing that counts as done
--check-cmd "cmake --build build -j$(nproc) && ctest --test-dir build -j$(nproc) --output-on-failure"
```

The 0.4 brief's rule is "never finish with a lower test count than you started" — the fast
gate is for the loop, the full gate is for the commit.

## 5. Feature rounds (phase 0.5)

`handoff_prompt.md` is the **defect** brief. For a feature, swap the standing brief:

```bash
hetero/lib/hetero_orch.py "Build idea #1, Decision Fork" --brief ideas_handoff_prompt.md --verify
hetero/lib/hetero_orch.py "Build idea #2, the Simulation Lab" --brief ideas_handoff_prompt.md --verify
```

`ideas_handoff_prompt.md` adds the Step 0 prefill and the per-idea table (rules inherited,
blocking Open decision, first red test), which is what the planner compresses into `TASK.md`.
The 0.4 brief lifts "no new features" for 0.5 but keeps the discipline: one feature per
`NEXT_STEPS.md` section, test written first and confirmed red, full suite re-run after every
step.

## 6. Vision rounds — the reason there are two models

The planner has vision; the coder does not. `--vision` runs a screen-check script headless,
collects the PNGs it produces, and hands them to the **planner** only. The planner converts
what it sees into **text** inside `TASK.md`, because the coder cannot open an image.

```bash
DISPLAY=:97 hetero/lib/hetero_orch.py "U13: non-ASCII text reaching SFML renders as tofu" \
    --vision "DISPLAY=:97 python3 tools/visual_check/check_u3_u11.py" --verify

DISPLAY=:97 hetero/lib/hetero_orch.py "#4 shoe-code entry row renders wrong" \
    --vision "DISPLAY=:97 python3 tools/visual_check/check_shoe_code.py" --verify

DISPLAY=:97 hetero/lib/hetero_orch.py "the Daily's one-and-done summary screen" \
    --vision "DISPLAY=:97 python3 tools/visual_check/check_daily_summary.py" --verify
```

Available scripts: `check_u3_u11.py`, `check_shoe_code.py`, `check_daily_summary.py`,
`check_shoe_share.py`, `capture_progress_tab.py`.

Two rules from the 0.4 brief that this design enforces:

- **A screenshot says *what* is broken, not *why*.** The planner must emit a falsifiable
  instruction; the coder proves the cause against the artifact (font cmap, library header)
  before it becomes a §5 decision.
- **Run visual scripts one at a time.** Two instances on one display capture each other and
  every diff reads 0. `--vision` takes exactly one script for this reason.

## 7. Resume, and hand-editing the handoff

The handoff is files, so a round is resumable and auditable:

```bash
hetero/lib/hetero_orch.py "..." --skip-plan                 # dispatch the TASK.md already on disk
hetero/lib/hetero_orch.py "..." --skip-plan --verify        # re-run the gate only
$EDITOR .summaries/0.4/TASK.md                     # tighten it, then --skip-plan
cat .summaries/0.4/RESULT.md                       # what the coder claims it did
tail -5 .summaries/0.4/LEDGER.md                   # the round log
```

`--skip-plan` is the cheap iteration path: the planner spent ~2 minutes and 135k tokens reading
the ledger, so once `TASK.md` is good, reuse it. With the coder at 65,536 you can now write a
much richer `TASK.md` by hand (up to ~6k tokens) and get real value from `--skip-plan`.

`--force` dispatches even when `TASK.md` looks unusable. Prefer fixing `TASK.md` instead.

## 8. Parallel coders (use sparingly)

```bash
hetero/lib/hetero_orch.py "T1 and T2, tech debt" --workers 2
```

This only splits if `TASK.md` contains explicit `## Chunk 1` / `## Chunk 2` headings —
`split_plan_chunks` refuses to guess. The old splitter cut at the first N headings of *any*
kind, which produced overlapping chunks and dropped `## Guardrails` from every worker but the
first. Keep chunks disjoint **by file**: parallel coders share one working tree.

Keep `--workers 1` by default. The coder is one server on a GPU at ~95% full
(15,456/16,311 MiB); N coders is N streams against that one card.

## 9. Tuning the planner

```bash
--thinking xhigh      # hardest defects (B9's unreproducible crash, B17-class flakiness)
--thinking low        # mechanical items: B12's schema typo, B11's banner labels
--timeout 3600        # long builds
```

## 10. Diagnostics when a round misbehaves

```bash
hetero/lib/hetero_healthcheck.py                            # start here
hetero/lib/hetero_trace.py coder --tools                    # the tool calls the coder ACTUALLY made
hetero/lib/hetero_trace.py planner                          # what the planner read before deciding
curl -s localhost:8787/v1/models                   # coder n_ctx + modalities
tail -20 ~/Documents/strata/Strata/strata-coder-iq1_m.log   # per-iteration prompt sizes
hetero/lib/hetero_coder_ctx.py --dry-run                    # context ceiling headroom
```

`hetero_trace.py` reads Cline's own session log at
`~/.cline-worker/state/sessions/<id>/<id>.messages.json`. `clite history` **cannot** show
these: it accepts `--config` but has no `--data-dir`, so it only ever reads the shared
`~/.cline` state and answers "No history found." for role-local runs.

Reading the server log is the fastest way to see the truth. A healthy coder climbs
`4831 → 7078 → 11684` and finishes. A dying one climbs toward `n_ctx` and stops with
`finish=completed` and **no** text — that is the context-wall signature, and it is what
`n_ctx=8192` looked like.

## 11. Anti-patterns (each one cost real time here)

| Don't | Why |
|---|---|
| Point the coder at `CONTEXT.md` | 302 KB ≈ 75k tokens; the coder's window is 65,536 and strata **never truncates** (HTTP 400) |
| Let the coder read `NEXT_STEPS.md` / `IDEAS.md` by default | they *fit* now (~24.5k / ~34.4k), but one spends most of the working set and defeats the handoff |
| Paste a full build/test log into a prompt | `trim_log` caps it at 12,000 chars; the raw log is what made every verify round "FAILED" for no reason |
| Use `-p` plan mode and expect tools to work | non-TTY + default approval ⇒ *"requires approval in a TTY session"* on the first `read_file` |
| Invent a provider key like `strata-8080` | the key is looked up in Cline's provider registry; only registered ids work |
| `--workers 4` on one GPU | one saturated card; throughput drops, VRAM headroom vanishes |
| Trust `RESULT.md` as proof | it is the coder's *claim*; the gate's exit code is the proof |
| Judge a plan's format before normalizing it | the model narrates first ("I have everything I need…"), so a `startswith("#")` guard on raw output aborts four good rounds — `normalize_task_text()` cuts at the first heading, then the guard judges |

## 12. A real transcript (verified on this machine)

```
$ hetero/lib/hetero_orch.py "Add tests/test_hetero_smoke.cpp and register it in CMakeLists.txt" \
      --skip-plan --verify --max-rounds 2 \
      --check-cmd "cmake -B build -S . >/dev/null && cmake --build build -j4 && ctest --test-dir build --output-on-failure"

[planner] --skip-plan: using the TASK.md on disk (5964 chars)
[orchestrator] 1 chunk(s) -> 1 coder(s)
[coder] finished (finish=completed, input=139623, output=5128)
[verify] round 1: exit=0
[orchestrator] verification PASSED after <= 2 round(s)
```

Outcome, checked afterwards: `tests/test_hetero_smoke.cpp` created verbatim, registered at
`CMakeLists.txt:227`, `git diff --stat` = 1 insertion, suite **457 → 458**, 0 failures, profile
md5 unchanged, `RESULT.md` written, `LEDGER.md` records `round PASSED ... 263s`.

The same round at `n_ctx=8192` burned 22 minutes and wrote **nothing**.

## 13. Reading a round's measurements

Every round ends with an acceptance block. This is the real B9 round, scored after the fact:

```
[metrics] baseline: 458 tests in 'build', 10 pre-dirty path(s), md5 ac722a6ae5db...
[acceptance] ok   gate_passed             gate green after 1 round(s)
[acceptance] ok   test_count_not_lower    tests 458 -> 461
[acceptance] ok   test_count_measured     ctest -N read from 'build', the dir --check-cmd tests  (soft)
[acceptance] ok   scope_declared          3 pattern(s) parsed from '## Files in scope'  (soft)
[acceptance] ok   scope_respected         1 touched, 0 outside 'Files in scope'
[acceptance] ok   scope_complete          1/1 declared in-scope file(s) delivered
[acceptance] ok   do_not_touch_clean      10/10 byte-identical to HEAD; 1 ranged entries not machine-checkable
[acceptance] ok   profile_md5_stable      ac722a6ae5db... -> ac722a6ae5db...  (soft)
[acceptance] ok   no_forbidden_reads      0 hard (CONTEXT.md) / 0 soft (NEXT_STEPS, IDEAS) of 31 tool calls
[acceptance] >> PASS | touched by this round: tests/test_logger.cpp
```

The scope pair is the one to read as a set. `scope_respected` green + `scope_complete` red is
the signature of a **partial** round — the coder stayed inside the lines and left some of them
unfilled. The real shape, from the first docs round:

```
[acceptance] ok   scope_respected         1 touched, 0 outside 'Files in scope'
[acceptance] FAIL scope_complete          1/2 declared in-scope file(s) delivered; SKIPPED: ['.summaries/0.4/ideas_handoff_prompt.md']
```

That round recorded `PASS` — `scope_complete` did not exist yet. Replaying it against the
fixed gate yields `FAIL`.

Read the last line first: `touched` is the `git status --porcelain` **delta** across the
round, so it is the round's work, isolated from the 10 paths that were already dirty.
`do_not_touch_clean 10/10` is the machine-checked version of "the probe was reverted" —
the clause `RESULT.md` can only assert.

## 13b. A round that passes the fixed gate

The round that closed that gap, run end-to-end (planner → `TASK.md` → coder → `RESULT.md` →
gate) with scope enforced in both directions. It declared three literal in-scope paths and
delivered all three:

```
[metrics] baseline: 461 tests in 'build', 17 pre-dirty path(s), md5 ac722a6ae5db..., 32 path(s) hashed for the do-not-touch + in-scope checks (3 in-scope file(s) must be delivered)
[planner] wrote TASK.md (16771 chars, ~4192 tokens, input=390101 finish=completed)
[coder] finished (finish=completed, input=1200421, output=42993)
[verify] round 1: exit=0
[acceptance] ok   scope_respected         2 touched, 0 outside 'Files in scope'
[acceptance] ok   scope_complete          3/3 declared in-scope file(s) delivered
[acceptance] ok   do_not_touch_clean      29/29 unchanged since baseline; 15 were already dirty at baseline
[acceptance] ok   coder_finished_clean    1 leg(s): completed
[acceptance] >> PASS | touched by this round: .summaries/0.4/EVIDENCE.md, .summaries/0.4/ideas_handoff_prompt.md
```

Two things changed in the first line. The baseline now states how many in-scope files MUST be
delivered, and the planner names every file it expects to be written — because
`scope_complete` fails the round if one is skipped. `EVIDENCE.md` scores as `created` (absent
at baseline, present after), which is why `delivered_check` distinguishes four states instead
of asking "is it in the diff": a file that was already dirty when the round started and is
edited again never enters the diff at all.

Useful flags:

```bash
--strict          # a failed acceptance check changes the exit code (default: LEDGER only)
--build-dir DIR   # where to count tests (default: parsed out of --check-cmd)
--no-metrics      # do not append this round to METRICS.jsonl
```

Query the history — this is the table a benchmark run fills in:

```bash
python3 - <<'PY'
import json, pathlib
rows = [json.loads(l) for l in
        pathlib.Path(".summaries/0.4/METRICS.jsonl").read_text().splitlines() if l.strip()]
for r in rows:
    a = r["acceptance"]
    print(f'{r["ts"]}  {"PASS" if a["ok"] else "FAIL"}  '
          f'tests {a["baseline"]["tests"]}->{a["after"]["tests"]}  '
          f'gate {r["gate"]["rounds"]}r/{r["gate"].get("secs","-")}s  '
          f'coder {r["coder"]["secs"]}s in={r["coder"]["input"]} out={r["coder"]["output"]}  '
          f'touched={len(a["touched"])}  forbidden={r["reads"]["forbidden_hard"]}  '
          f'{r["task"][:40]}')
PY
```

Two numbers to watch when comparing coder models: **`gate.rounds`** (1 = it got it right
first time) and **`coder.input`** tokens for the same task (a model that reads the whole
tree costs 3× and gets there by brute force). A green gate with `rounds=3` and a huge
`coder.input` is a weak coder that survived, not a good one.

