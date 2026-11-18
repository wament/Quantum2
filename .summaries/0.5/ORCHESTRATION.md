# ORCHESTRATION — setup and usage of the two-model harness
**What this file is.** The operator's guide to the `hetero_*.py` harness: what it is, how to set it up from
**cold, how to run a round, how to read what it measured, and how to fix it when it breaks. It is a document of
**this** iteration folder (0.5) because the harness is now first-class project tooling: the harness work that is
still open is `NEXT_STEPS.md` **A8** (the reference-table audit) and **A3**, and every 0.5 round runs through
the harness. A1 — the handoff dir and the `--handoff-dir` flag — is closed.

**Deeper reference, still authoritative:** `hetero_README.md` (the architecture and the *why*, including the
five historical breaks in full) and `hetero_EXAMPLES.md` (worked commands, grounded in this repo). This file
is the short path; those are the long one.

---

## 1. The design, in one paragraph

Two local models, one loop. A **vision-capable reasoner** decides what to do; a **text-only coder** does it.
They **never talk to each other.** They talk through **markdown files** — the planner writes a work order,
the coder reads it and writes a report back. That makes every handoff inspectable, resumable, auditable, and
independent of context-window limits: no model has to hold the whole project, because the project lives in
files that outlive any single run.

Each role is pinned to exactly one endpoint by its **own config dir**, because `-P`/`-m` are run-level
overrides and Cline has no per-agent model switch inside a single CLI run.

| | Planner / Reasoner | Coder |
|---|---|---|
| Endpoint | Strata `localhost:8080` | Strata `localhost:8989` |
| Model | `swift-1.5-iq3_s` | `qwen3.8-flash-next-coder-iq1_m` |
| GPU | 0 | 1 |
| Context | 262,144 (~257,313 usable) | **65,536 (~60,705 usable)** |
| KV | `int8 --kv-resident 32768` | `q4_0 --kv-resident 32768` |
| Vision | **yes** (+ mmproj) | **no** |
| Cline mode | plan-like — reads, screenshots, decides, writes `TASK.md` | act — edits, builds, tests, writes `RESULT.md` |
| Config dir | `~/.cline-planner` | `~/.cline-worker` |

**The constraint that shaped all of it.** Cline's system prompt + tool schemas cost **4,831 tokens** before
any task content — measured, and visible in `strata-coder-iq1_m.log` as `prompt 4831 tokens`. Strata **never
truncates**: an over-long request dies with HTTP 400. So:

```
usable = n_ctx − 4831
```

| Coder `n_ctx` | Usable | Consequence |
|---|---|---|
| 8,192 (as shipped) | ~3,361 | Dead. A real round climbed 4831→7116→7949→**8054** (98%) and wrote **no files** in 22 min |
| 32,768 | ~27,937 | Workable. The verified smoke round peaked at 11,684 |
| **65,536 (now)** | **~60,705** | Comfortable. `TASK.md` cap raised to **6,000 tokens** |

The KV recipe that makes 65,536 fit on a 16 GiB card already at ~95%: `--kv q4_0` (4-bit K/V after a
Hadamard rotation — half of int8's memory) plus `--kv-resident 32768` (32,768 cells in VRAM, the whole K/V in
pinned RAM, freed VRAM returned to expert slots). History: `fp16` → `int8` at 32768 → `q4_0` at 65536. With
96 GB of DDR5, moving K/V into RAM is how you buy context on a GPU that has none left.
`./hetero_coder_ctx.py --dry-run` shows the current numbers; `--restore` puts it back.

**What the extra room changed:** the planner's job is now *selection*, not compression. `TASK.md` carries the
decision, the guardrails and the acceptance test, and the coder is expected to **read the source files
itself**. **What did not change:** `CONTEXT.md` is ~75k tokens and still exceeds the coder's entire window,
so the planner must read it and report. `NEXT_STEPS.md` (~24.5k) and `IDEAS.md` (~34.4k) now *fit*, but
reading one spends most of the working set and defeats the handoff — the coder opens them only when `TASK.md`
says to.

---
## 2. Setup

### 2a. First time, or after a model change

```bash
cd ~/Documents/Quantum2
export PATH="$HOME/.local/bin:$PATH"     # clite lives here; NOT in a non-login shell's PATH
set -a; source .hetero.env; set +a       # pins both roles: provider/model/URL per role

./hetero_setup.py            # resolve live model ids, write both role configs, sync .hetero.env
./hetero_healthcheck.py      # preflight; exits non-zero so a round cannot start broken
```

`hetero_setup.py` probes each server's `/models` listing and writes the **exact served id** into
`~/.cline-planner/state/settings/providers.json` and `~/.cline-worker/state/settings/providers.json`. If a
server is down it writes the seeded best guess and flags it clearly, and it self-heals on the next run. It
also syncs the resolved ids and provider keys into `.hetero.env`, so `-m`/`-P` never drift.

**`source .hetero.env` is what stops `-m` from drifting when a model id changes.** Do it in every session.

### 2b. The provider key is not a label

The `providers.json` **key** is looked up in Cline's built-in provider registry. `strata-8080` /
`lmstudio-1234` are not registered ids, so the entry is invisible no matter what the inner `provider` field
says. The OpenAI-compatible id is **`openai-native`** (proved by `clite auth openai -b <url>`).
`.hetero.env` sets `HETERO_PLANNER_PROVIDER='openai-native'` and `HETERO_WORKER_PROVIDER='openai-native'` —
do not "rename" them.

### 2c. The settings directory is a pair, not a root

`--data-dir D` puts settings at `D/settings/providers.json`; `--config` must point **at** that folder. The
pair is `<role>/state/settings` and `<role>/state`. Passing the role root to `--config` loads **zero**
providers and you get `Unknown or disabled provider …` — the original bug of this project.

### 2d. `clite` on PATH, precisely

`clite` is installed at `~/.local/bin/clite` (npm with `--prefix=~/.local`).

| Shell form | Sees `~/.local/bin`? | Why |
|---|---|---|
| Login shell (`bash -l`) | **yes** | `~/.profile` exports it |
| Your desktop session | **yes** | `systemctl --user show-environment` carries it, so VS Code and its terminals inherit it |
| Plain `bash -c "..."` from a stripped env | **NO** | `.bashrc` returns early at its `case $- in *i*)` guard; `.profile` is login-only |

**You do not need to fix this for the orchestrator:** `hetero_lib.bootstrap_path()` resolves `~/.local/bin`
explicitly and prepends it. Proven under a fully stripped environment. For *other* non-interactive jobs, set
the PATH in the crontab / `[Service]` unit, or use the absolute path. Do **not** add it to `.bashrc` a second
time — it is already there, and that file is skipped by non-interactive shells regardless.
`~/.config/environment.d/` is not consulted on this box (Cinnamon over X11, `MANAGERPID` unset).

### 2e. Plan mode needs `--auto-approve true`

With default approval, every tool returns *"requires approval in a TTY session"* and the run aborts on its
first `read_file`. `--auto-approve true` is required; **read-only behaviour comes from the prompt, not from
withholding approval.**
## 3. Preflight — always, before a round

```bash
./hetero_healthcheck.py && ./hetero_orch.py "…the round's goal…"
```

It exits non-zero on: a missing `clite`, a dead server, a `providers.json` whose **key** is not a registered
provider id, a context ceiling too small for Cline, a `.clineignore` that hides `.summaries/`, or a
`hetero_metrics.py` that fails to import. **Every one of those has burned this project once.** The
`hetero_metrics` probe exists because `main()` calls `baseline()` before dispatch and `acceptance()` after
the coder runs — a syntax error there is otherwise discovered only once the model time is already spent and
the work is sitting unmeasured in the tree.

---

## 4. Running a round

```bash
# the shape you will run most: planner → TASK.md → coder → RESULT.md → gate
./hetero_orch.py "B9: flush the logger per record" --verify

# a feature round (phase 0.5): swap the standing brief
./hetero_orch.py "Build idea #3, the Leak Report" --brief handoff_prompt.md --verify

# screenshots first: the planner reads the PNGs, the coder cannot
./hetero_orch.py "Why does the Daily summary render at 56% scale?" \
  --vision "DISPLAY=:97 python3 tools/visual_check/check_daily_summary.py" --verify

# edit TASK.md by hand, then dispatch it without re-planning
./hetero_orch.py "…" --skip-plan --verify
```

**Flow:** the planner reads the standing brief + the ledgers + any screenshots, and emits the `TASK.md` body
(the orchestrator, not the model, writes the file); the coder implements it and writes `RESULT.md`; `--verify`
runs the gate and, on failure, a bounded fix loop (`--max-rounds`, default 3). Exit 0 = PASSED.

**The planner narrates; the harness strips it.** The model habitually writes a preamble ("I'll start by…")
before the work order. The harness strips it; a `TASK.md` it cannot use is recorded in `LEDGER.md` as
*"planner produced no usable TASK.md"* and the coder never runs. That is why `--force` exists, and why the
planner's rules text is emphatic about emitting **only** the template.

**The default gate** is `cmake --build build -j4 && ctest --test-dir build --output-on-failure`. The suite is
~461 tests / ~12 s serial, so `-j8` is fine.

```bash
# fast gate while iterating — one test file, seconds
--check-cmd "cmake --build build -j8 && ctest --test-dir build -R 'Leak|ActionEV' --output-on-failure"
# full gate — the only thing that counts as done
--check-cmd "cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure"
```

The gate's log is **trimmed** before the coder sees it (`LOG_CHAR_BUDGET`, 12,000 chars since the context
raise — the full log used to kill every verify round with HTTP 400).

---

## 5. Flags

| Flag | Meaning |
|---|---|
| `task` (positional) | the round's goal, handed to the planner |
| `--brief FILE` | the standing brief in the handoff dir. Default `handoff_prompt.md`; use the feature brief for slate work |
| `--vision SCRIPT` | run a `tools/visual_check/` script headless, collect the PNGs, and give them to the **planner** (the coder has no vision) |
| `--skip-plan` | dispatch the `TASK.md` already on disk |
| `--force` | dispatch even if `TASK.md` looks unusable |
| `--verify` | run the gate and loop-fix failures |
| `--check-cmd '…'` | the gate command |
| `--max-rounds N` | max verify/fix rounds (default 3) |
| `--workers N` | **default 1.** 2 needs explicit `## Chunk N` headings in `TASK.md` |
| `--thinking LEVEL` | planner reasoning effort, `none`…`xhigh` (default `high`) |
| `--timeout N` | per-agent timeout in seconds (default 1800) |
| `--planner-config` / `--coder-config` | role config dirs (default from `HETERO_PLANNER_CONFIG` / `HETERO_WORKER_CONFIG`) |
| `--provider` / `--model` | planner overrides (default from `.hetero.env`) |
| `--provider-coder` / `--model-coder` | coder overrides |
| `--repo DIR` | working directory (default cwd) |
| `--build-dir DIR` | where to count tests. **Default is parsed out of `--check-cmd`** — counting tests in a tree the gate does not gate on is how a round "passes" at 458 while the suite that ran had 461 |
| `--strict` | a failed acceptance check changes the exit code (default: recorded in `LEDGER.md` only) |
| `--no-metrics` | do not append this round to `METRICS.jsonl` |
| `--handoff-dir DIR` | repoint the handoff medium to a repo-relative dir. Default is `hetero_lib.handoff_dir()` (`.summaries/0.5`), overridable by `HETERO_HANDOFF_DIR`; resolved once in `main()` before the first `M.baseline()`, so every later path — scope exemptions, metrics, ledger — uses the same dir |

## 6. The handoff medium

| File | Direction | Who writes it | Notes |
|---|---|---|---|
| `handoff_prompt.md` | standing brief | **you** | The brief the planner reads first. Fill in its Step 0 per iteration |
| `TASK.md` | planner → coder | planner (via the orchestrator) | **cap 6,000 tokens.** The coder reads it **first** |
| `RESULT.md` | coder → planner | coder | What landed, the test delta, what is still red |
| `LEDGER.md` | append-only round log | **orchestrator only** | Never edited by an agent |
| `METRICS.jsonl` | one measured record per round | orchestrator (`hetero_metrics.py`) | JSONL, not a table: comparing two models honestly means keeping every raw number |
| `EVIDENCE.md` | measured evidence entries | planner, coder | The rows the status tracker points at |

The **0.4 archive** — the planner reads it, the coder never does:

| File | Direction | Who writes it | Notes |
|---|---|---|---|
| `.summaries/0.4/CONTEXT.md` | project ledger | **planner only** | ~75k tokens — exceeds the coder's whole window; the request dies HTTP 400 |
| `.summaries/0.4/NEXT_STEPS.md` / `.summaries/0.4/IDEAS.md` | project ledger | planner | ~24.5k / ~34.4k. They *fit* the coder now, but crowd out its working set |
| `.summaries/0.4/context_concise.md` | compacted brief | frozen archive | ~12k tokens — the one big doc a coder may safely read, if a task names it |

Every handoff path is built through `hetero_lib.handoff_path()`, so all of the above resolve under
whatever dir `hetero_lib.handoff_dir()` returns.

**`## Files in scope` is enforced in both directions.** `scope_respected` fails an edit outside the declared
set; `scope_complete` fails a declared **literal** file that the round never changed. So a two-file job that
declares one file and writes one is a PASS, and a job that declares two and writes one is a **FAIL**. Name
every file you expect to be written, one bullet each. Globs (`tests/**`) are satisfied by any matching edit
and are never demanded by name.

**`## Do NOT touch` entries must be full repo-relative paths that exist.** A guard naming a bare
`ideas_handoff_prompt.md` while the real file is `.summaries/0.4/ideas_handoff_prompt.md` watches nothing:
`git status --porcelain -- <nowhere>` prints nothing, so the vacuous guard votes CLEAN and inflates the
`do_not_touch_clean` number. `do_not_touch_observable` reports how many guards are actually resolvable.

**Two parsing hazards the checker handles, both from real `TASK.md`s:** a `## Files in scope` bullet that
says *"everything else is off-limits"* must not mark the forbidden files **allowed** (bullets matching
`NEGATIVE` are skipped); and a `tests/test_logger.cpp:23-71` **line range** in `## Do NOT touch` on a file
that is legitimately in scope is reported as *partial, not machine-checkable* rather than failing a good round.

---

## 7. Measurement — what a round is judged on

Each round appends one JSON line to `METRICS.jsonl`. Six **hard** acceptance checks:

| Check | Goes red when |
|---|---|
| `gate_passed` | the `--check-cmd` gate did not exit 0 |
| `test_count_not_lower` | the suite ended with fewer tests than it started with |
| `scope_respected` | the round edited a file outside `## Files in scope` |
| `scope_complete` | a declared **literal** in-scope file was never changed |
| `do_not_touch_clean` | a `## Do NOT touch` path changed since the baseline |
| `no_forbidden_reads` | the coder opened a forbidden file — `CONTEXT.md` is **hard**, `NEXT_STEPS.md` / `IDEAS.md` **soft** (keyed by **basename**, so they work across iteration folders) |

`--strict` makes a failed check change the exit code. Off by default, so adding measurement cannot by itself
break a CI chain: the gate stays the authority.

**Read the acceptance line:**

```
[acceptance] ok   scope_respected         2 touched, 0 outside 'Files in scope'
[acceptance] ok   scope_complete          3/3 declared in-scope file(s) delivered
[acceptance] ok   do_not_touch_clean      29/29 unchanged since baseline; 15 were already dirty at baseline
[acceptance] ok   coder_finished_clean    1 leg(s): completed
[acceptance] >> PASS | touched by this round: .summaries/0.5/EVIDENCE.md, .summaries/0.5/handoff_prompt.md
```

`touched` is the `git status --porcelain` **delta** across the round, so it is the round's work isolated from
whatever was already dirty. `do_not_touch_clean 29/29` is the machine-checked version of "the probe was
reverted" — the clause `RESULT.md` can only assert. Delivery is judged by **content hash, not by the porcelain
delta**, because a target that was already dirty when the round started and is edited again never enters the
delta; `delivered_check` distinguishes four states (`delivered` / `created` / `unchanged` / `no_baseline`).

---

**Prove the checker can go red: `./hetero_selftest.py`.** Run it after touching `hetero_metrics.py`. It
scores the shipped B9 round and then proves each check can fail. Two traps it exists to catch, both real:

- **Write the controls against paths that are *actually dirty*.** The first version removed clean paths from
  the baseline, so two controls "passed" as no-ops and the checker's own parsing bug survived.
- **`re.escape(title)` on this Python escapes spaces into `\ `** — a regex that cannot match a space. Every
  `## section` parsed to nothing, so the checker reported "no scope declared, no violations" and **passed
  every round**. Words are now joined with `\s+` and the pattern is DOTALL, and `scope_declared` exists so
  that failure mode can never be silent again.

The B9 fixture in `hetero_selftest.py` is **inlined on purpose**: `TASK.md` is overwritten every round, so
"the real B9 round must PASS" is guaranteed to rot the moment a new round lands — and it did. Do not
re-couple it to a live `TASK.md`.

**Inspect what an agent actually did** — `RESULT.md` is the coder's claim, the gate's exit code is the proof,
this is the transcript in between:

```bash
./hetero_trace.py                 # newest coder session
./hetero_trace.py planner         # newest planner session
./hetero_trace.py coder --tools   # tool calls only
./hetero_trace.py coder --last 3  # the 3 most recent sessions
```

(`clite history` cannot show these: it has `--config` but no `--data-dir`, so it only ever reads the shared
`~/.cline` state.)

**Query the history — the table a benchmark run fills in:**

```bash
python3 - <<'PY'
import json, pathlib
rows = [json.loads(l) for l in
        pathlib.Path(".summaries/0.5/METRICS.jsonl").read_text().splitlines() if l.strip()]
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

**Two numbers to watch when comparing coder models: `gate.rounds`** (1 = it got it right first time) and
**`coder.input` tokens for the same task** (a model that reads the whole tree costs 3× and gets there by
brute force). A green gate with `rounds=3` and a huge `coder.input` is a weak coder that survived, not a good
one.

---

## 8. Vision: how on-screen debugging works

The coder cannot see. So the loop is:

1. `--vision <script>` runs a `tools/visual_check/` script headless and collects the PNGs.
2. The **planner** reads them (it has vision) and writes what they show into `TASK.md` **as text**, under
   `## Evidence`.
3. The coder acts on the text.

The rule this enforces: **a screenshot tells you *what* is broken, not *why*.** The planner must convert
pixels into a falsifiable instruction, and the coder proves it against the artifact (font cmap, library
header, layout constant) before it becomes a ledger decision. The harness rules (resolve rows by name from
`--print-layout`, crop the **slot** not the **band**, crop in **world** units, assert the window is alive,
run one script at a time, prove non-vacuity by breaking the code) are in `context_concise.md` §7 and
`tools/visual_check/README.md`.

---

## 9. Why the previous version did nothing — the five breaks, and a sixth

`PLAN.md` literally contained `Unknown or disabled provider "strata-8080"`. Four independent breaks, each
fatal alone:

1. **The `providers.json` key is a provider *id*, not a label.** Cline looks the key up in its built-in
   registry; `strata-8080` / `lmstudio-1234` are not registered ids. The OpenAI-compatible id is
   **`openai-native`**.
2. **Wrong settings directory.** The old resolver looked in `D/data/settings/`, fell back to `D`, and Cline
   loaded **zero** providers.
3. **Plan mode + non-TTY.** With default approval every tool returns *"requires approval in a TTY session"*
   and the run aborts on its first `read_file`.
4. **`.clineignore` excluded `.summaries/`** — the agents were blind to the handoff medium. **Never add a
   blanket `.summaries/` rule again;** `hetero_healthcheck.py` fails the preflight if that line appears.

Plus: the worker was wired to LM Studio `:1234` (not the coder on `:8989`), `hetero_setup.py` wrote
`~/.vine-*` while the orchestrator read `~/.cline-*`, and `verify_loop` overflowed the coder's window with
the full test log.

**The fifth break: a good plan, thrown away (fixed 2026-11-16).** The four above made the agents *blind*;
this one made them **mute at the handoff**. The planner narrated before answering, the harness could not find
a usable `TASK.md`, and `LEDGER.md` filled with `round aborted: planner produced no usable TASK.md` while the
coder never ran.

**The sixth: a scope check that could not fail.** `_section()` used `re.escape(title)`, which on this Python
escapes **spaces** into `\ ` — a regex that cannot match a space. Every `## section` parsed to nothing, so
the checker reported "no scope declared, no violations" and **passed every round**. It was caught by writing
the negative controls, which is the reason to always write them. `scope_declared` now exists so that failure
mode can never be silent.

**The seventh: a declared file that was never written.** The first docs round declared two briefs, edited
one, never opened the other (11 stale hits left behind, its own probe still red) and scored
`1 touched, 0 outside 'Files in scope'` → **PASS**. `scope_complete` closes that: every literal path in
`## Files in scope` must have changed content since the baseline.

`./hetero_healthcheck.py` checks the first four and `./hetero_selftest.py` proves the last three can go red,
so a round cannot start into a silent misconfiguration and cannot pass on a vacuous check.

---

## 10. The files

| File | Purpose |
|---|---|
| `hetero_lib.py` | provider type/key, settings-dir layout, PATH bootstrap, context headroom |
| `hetero_setup.py` | resolve live model ids, write both role configs, sync `.hetero.env` |
| `hetero_healthcheck.py` | preflight; exits non-zero so a round cannot start broken |
| `hetero_orch.py` | the loop: vision planner → text coder → gate |
| `hetero_coder_ctx.py` | raise / tune the coder's context ceiling (`--dry-run` / `--restore`). **Edits the config only** — it never touches a running server, because restarting drops a 15 GB model load; it prints the restart command and leaves the timing to you |
| `hetero_trace.py` | what an agent actually did, from Cline's session log |
| `hetero_metrics.py` | measures a round: scope, test delta, do-not-touch, forbidden reads. **Read-only** — no git mutation, no writes outside `METRICS.jsonl` |
| `hetero_selftest.py` | proves `hetero_metrics` can go red — run it after editing the checker |
| `hetero_README.md` | the long-form operator guide |
| `hetero_EXAMPLES.md` | worked command examples, grounded in this repo |
| `.hetero.env` | the role pins: config dirs, provider keys, model ids, URLs |
| `.clineignore` | must **not** contain a blanket `.summaries/` rule |

---


## 11. Using the CLI directly (no orchestrator)

The orchestrator is just `clite` with per-role flags. Drive either role yourself:

```bash
# the coder, in your repo, allowed to edit
clite --config ~/.cline-worker/state/settings --data-dir ~/.cline-worker/state \
      -c ~/Documents/Quantum2 -P openai-native -m qwen3.8-flash-next-coder-iq1_m \
      --auto-approve true "Fix A3: the Replay screens lay out in window pixels"

# the planner, read-only by convention, with vision and deep reasoning
clite --config ~/.cline-planner/state/settings --data-dir ~/.cline-planner/state \
      -c ~/Documents/Quantum2 -P openai-native -m swift-1.5-iq3_s \
      --auto-approve true --thinking xhigh -p "Review the B1 Leak Report EV-table design"

# interactive TUI on the planner
clite --config ~/.cline-planner/state/settings --data-dir ~/.cline-planner/state -i
```

`--config` and `--data-dir` must be the **pair** `<role>/state/settings` and `<role>/state`.

---

## 12. What is different about running this in 0.5

**A. The harness writes into `.summaries/0.5/` by default.** `hetero_lib.handoff_dir()` is the single
source of truth for the handoff dir; `--handoff-dir DIR` and `HETERO_HANDOFF_DIR` repoint it, and the
resolved value is fixed once in `main()` before the first `M.baseline()` so a round cannot straddle two
dirs. Every handoff path goes through `hetero_lib.handoff_path()`, and `hetero_metrics.ALWAYS_ALLOWED`
is **derived** from the resolved dir (`_always_allowed()` over `HANDOFF_ARTIFACTS`) with
`is_handoff_medium()` exempting the five artifact names under any `.summaries/<dir>/` — so writing
`.summaries/0.5/RESULT.md` is in scope, and `hetero_healthcheck._probe_handoff()` AST-scans the
harness for any surviving hard-coded handoff string. `FORBIDDEN_READS` stays keyed by **basename**,
which is what keeps `.summaries/0.4/CONTEXT.md` visible to the planner (A10's decision) while staying
off-limits to the coder by name rather than by path. A1 is closed: A1a at `07cf679`, A1b the docs.

**B. Feature rounds use the feature brief.** `--brief` selects the standing brief the planner reads. For
slate work, point it at the 0.5 `handoff_prompt.md` (it is written to serve both defect and feature rounds,
with a Step 0 block that names the item).

**C. `--workers` stays at 1.** Two workers need explicit `## Chunk N` headings in `TASK.md`, and the 0.5
rule is one feature per round — which is one chunk. Keep it at 1.

**D. Expect `--vision` on every feature that draws.** Every slate item draws something, and the coder is
blind. The planner converts the PNGs into text under `## Evidence`; the coder never sees an image.

**E. `--build-dir` should not be needed.** It is parsed out of `--check-cmd`. Pass it only if the gate
command is unusual, and never point it at the preset tree (`out/build/…`, stale at 458).

**F. Keep the tree clean between rounds.** 0.4 ran dirty for most of its life, which made the porcelain
delta the only way to isolate a round's work. At `9a29148` the tree is clean; commit at the end of every
round and the acceptance numbers get easier to read.

**G. `--strict` is worth turning on for 0.5.** 0.4 added measurement with `--strict` off so it could not
break a chain. The checks are proven able to go red now (`hetero_selftest.py`, 8 negative controls, all
detected), so a 0.5 round can afford to let a failed acceptance check change the exit code.

---

## 13. Quick reference card

```bash
cd ~/Documents/Quantum2
export PATH="$HOME/.local/bin:$PATH"
set -a; source .hetero.env; set +a
./hetero_setup.py && ./hetero_healthcheck.py            # once per session
./hetero_orch.py "<goal>" --brief handoff_prompt.md \
    --vision "DISPLAY=:97 python3 tools/visual_check/check_<feature>.py" \
    --verify --check-cmd "cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure" \
    --thinking high --strict
./hetero_trace.py coder --tools                          # what it actually did
./hetero_selftest.py                                     # after touching hetero_metrics.py
```

**The one-sentence version:** the planner reads the brief and the ledgers, writes a ≤6,000-token `TASK.md`
that names every file it expects to be written; the coder reads `TASK.md` first, reads the source itself,
implements it, and writes `RESULT.md`; the gate runs the suite; the checker measures scope, test delta,
do-not-touch and forbidden reads; and the only durable record is the files.

---


---

