# Hetero orchestrator — operator guide

> Start with **`README.md`** in this folder: the framework, every file, and how to run it.
> Worked command examples: **`hetero_EXAMPLES.md`**. What an agent actually did:
> **`hetero/lib/hetero_trace.py coder --tools`**.
>
> **Layout (2026-11-26):** the harness lives in `hetero/bin/` (the launchers and these docs —
> what you run) and `hetero/lib/` (the Python machinery — what the agent runs). Ten
> `hetero_*.py` stubs remain at the repo root because the 0.6 manifests cite those paths in
> prose a coder reads and in POSTCHECK commands that run verbatim; they forward to `lib/`.

Two local models, one loop. A **vision-capable reasoner** decides what to do; a **text-only
coder** does it. They never talk to each other. They talk through **markdown files**, which
makes every handoff inspectable, resumable, and cheap to audit.

## The two roles

| | Planner / Reasoner | Coder |
|---|---|---|
| Endpoint | Strata `localhost:8080` | Strata `localhost:8787` |
| Model | `swift-1.5-iq3_s` | `qwen3.8-flash-next-coder-iq1_m` |
| GPU | 0 | 1 |
| Context | 262,144 | **131,072** (tune via `hetero_coder_ctx.py`; it has been 8192 → 32768 → 65536 → 131072) |
| Usable after Cline's 4,831-token prompt | ~257,313 | **~126,241** |
| Thinking | uncapped (that is the point of the role) | **capped**: `--thinking-coder low` + `reasoning_budget_tokens` in the server config |
| KV | `int8 --kv-resident 32768` | `q4_0 --kv-resident 32768` |
| Vision | **yes** (`--vision` + mmproj) | **no** |
| Cline mode | plan-like (reads, screenshots, decides) | act (edits, builds, tests) |
| Config dir | `~/.cline-planner` | `~/.cline-worker` |

Each role is pinned to exactly one endpoint by its **own config dir**, because `-P`/`-m` are
run-level overrides and Cline has no per-agent model switch inside a single CLI run.

## Commands

```bash
export PATH="$HOME/.local/bin:$PATH"        # clite lives here; NOT in a non-login shell's PATH
set -a; source hetero/.hetero.env; set +a

hetero/lib/hetero_setup.py            # resolve live model ids, write both role configs, sync .hetero.env
hetero/lib/hetero_requote.py --check  # re-measure every READ_BUDGET claim in the slate from the tree
hetero/lib/hetero_healthcheck.py      # preflight: servers, configs, provider keys, context, .clineignore
hetero/lib/hetero_orch.py "Fix B9: Logger flush on the summary overlay" --verify
```

Useful flags:

| Flag | Meaning |
|---|---|
| `--brief ideas_handoff_prompt.md` | run a **feature** round instead of a defect round |
| `--vision "DISPLAY=:97 python3 tools/visual_check/check_u3_u11.py"` | screenshot first; the planner reads the images (the coder cannot) |
| `--skip-plan` | dispatch the `TASK.md` already on disk (edit it by hand, then resume) |
| `--workers 2` | needs explicit `## Chunk N` headings in `TASK.md`; keep at 1 otherwise |
| `--check-cmd '...'` | the gate; default builds + `ctest` |
| `--thinking high` | planner reasoning effort (`none…xhigh`) |
| `--handoff-dir DIR` | repoint the handoff medium to a repo-relative dir; default is `hetero_lib.handoff_dir()` (`.summaries/0.5`), overridable by `HETERO_HANDOFF_DIR`; resolved once in `main()` before the first baseline |
| `--wall-seconds N` | **the driver's own deadline.** The queue passes `--item-timeout − 900`. The driver sizes `--max-rounds` to the agent legs it can pay for and refuses to START an item it cannot fund (verdict `DEADLINE`), so a leg is never SIGKILLed mid-write and left dirty. An item needs `2 × TIMEOUT + 900 s`. |
| `--stall-minutes N` | **the liveness watchdog** (default 12, 0 disables). Kills a leg whose coder transcript stops advancing — the livelock signature: `clite` at 57 % CPU for 73 min with the coder server idle. |
| `--deadline-epoch E` | the driver's deadline, handed to the orchestrator; `verify_loop` refuses to start a coder leg it cannot fund |
| `--item-timeout N` | *(queue)* wall clock per item, default **12,600 s**. Must fund `2 × TIMEOUT + 900 s` or `funding_warnings` **blocks the launch** and prints the number to raise it to |
| `--max-rounds` / `--stall-minutes` | *(queue)* passed through to the driver |

## The coder's contract, and why it is that shape

`CODER_RULES` (`hetero_orch.py`) is 10 numbered rules, each one paid for in a dead round.
Three are load-bearing for unattended runs and easy to regress:

- **Rule 8 — never mutate git.** `touched` is computed from `git status`, so a coder that
  commits its own work erases it from the list the scope checks read. Leave the tree dirty;
  a dirty tree is the evidence, and the driver commits a round it has measured.
- **Rule 9 — never write `TASK.md`, never run the harness.** `task_md_intact` is HARD.
- **Rule 10 — never call `ask_question`.** Nobody is reading. Cline auto-answers with the
  **first option verbatim**; the B2b coder asked 3 questions, took 3 first options (one a
  self-contradictory option it had written itself), and an architectural decision got made
  by coin flip mid-code. A question you cannot ask is a decision to record in `RESULT.md`.

**The liveness watchdog** (`hetero_phase.run_stream`): the leg runs in its own process
group under a monitor thread that watches the newest coder session transcript's mtime.
That file, not `/health`, is the progress signal — on 2026-11-20 the coder livelocked
client-side for 73 minutes with `clite` at 57 % CPU while the server sat idle and answered
`/health` perfectly. `hetero_orch._run` passes **no** timeout to `subprocess.run`, and
clite's own `--timeout` bounds a *request*, not a run (the leg ran 2 h 15 m on
`--timeout 5400`), so the harness bounds the process itself: `--stall-minutes` for a
livelock, `--wall-seconds` for the budget.

## The handoff medium (`.summaries/0.5/`)

| File | Direction | Who writes |
|---|---|---|
| `handoff_prompt.md` / `ideas_handoff_prompt.md` | standing brief | **you** |
| `TASK.md` | planner → coder | planner (via the orchestrator); cap **6,000 tokens** |
| `RESULT.md` | coder → planner | coder |
| `LEDGER.md` | append-only round log | orchestrator |
| `METRICS.jsonl` | one measured record per round | orchestrator (`hetero_metrics.py`) |
| `EVIDENCE.md` | proof sections a round must produce | planner, coder, orchestrator |

The 0.4 tree is the **archive** — the planner reads it, the coder never does:

| File | Direction | Who writes |
|---|---|---|
| `.summaries/0.4/CONTEXT.md` (~75k tokens) | project ledger | **planner only** — exceeds the coder's whole window |
| `.summaries/0.4/NEXT_STEPS.md` (~24.5k), `.summaries/0.4/IDEAS.md` (~34.4k) | project ledger | planner; they now *fit* the coder but crowd out its working set |
| `.summaries/0.4/first_handoff.md` | the original brief | frozen |

## The constraint that shaped the design (and how it moved)

Cline's system prompt + tool schemas cost **4,831 tokens** before any task content — measured,
and visible in `strata-coder-iq1_m.log` as `prompt 4831 tokens`. Strata **never truncates**: an
over-long request dies with HTTP 400. So `n_ctx` is a hard wall, and usable room is:

```
n_ctx - 4831 = what the coder can actually use
```

| Coder `n_ctx` | Usable | Consequence |
|---|---|---|
| 8,192 (as shipped) | ~3,361 | Dead. A real round climbed 4831→7116→7949→**8054** (98%) and wrote **no files** in 22 min |
| 32,768 | ~27,937 | Workable. The verified smoke round peaked at 11,684 |
| **65,536 (now)** | **~60,705** | Comfortable. `TASK.md` cap raised to **6,000 tokens** |

The KV recipe that makes 65,536 fit on a 16 GiB card already at ~95%:

```
--kv q4_0            4-bit K/V after a Hadamard rotation: HALF of int8's memory
--kv-resident 32768  32768 cells in VRAM, whole K/V in pinned RAM, freed VRAM -> expert slots
```

History: `fp16` → `int8` at 32768 → `q4_0` at 65536. The planner runs `int8 --kv-resident 32768`
at 262144. With 96 GB of DDR5, moving K/V into RAM is how you buy context on a GPU that has
none left. `hetero/lib/hetero_coder_ctx.py --dry-run` shows the current numbers.

**What the extra room changed in the design.** The planner's job was *compression* — cramming
everything into 3.3k tokens. It is now *selection*: `TASK.md` carries the decision, the
guardrails and the acceptance test, and the coder is expected to **read the source files
itself**. `LOG_CHAR_BUDGET` for the verify loop went 3,500 → 12,000 chars for the same reason.

**What did NOT change.** `CONTEXT.md` is 302 KB ≈ **75k tokens** — it still exceeds the coder's
entire 65,536 window, so the planner must still read it and report. `NEXT_STEPS.md` (~24.5k)
and `IDEAS.md` (~34.4k) now *fit*, but reading one spends most of the working set and defeats
the handoff, so the coder is told to open them only when `TASK.md` says to.

## The sixth break: a coder that read everything and wrote nothing (2026-11-17)

The first A1 round ran **1,453 s**, made 22 tool calls, opened **28 files**, read **863,170
prompt tokens**, wrote **5,784**, and **changed zero files**. Its last leg spent all 2,564
tokens of its remaining room *thinking* and answered nothing (`length, cancel=False`), and
Cline still reported `finish=completed` — so `coder_finished_clean` printed
`1 leg(s): completed` over a silent death, and `gate_passed` went green in 11.9 s across an
empty tree. Only `scope_complete` (0/8 declared files delivered) named the truth.

The cause is arithmetic: A1's declared scope was 227,312 chars ≈ **56.8k tokens** against a
60.7k window, re-sent on every iteration. Reading the scope left nothing to write.

Four fixes, all measured:

1. **Split by read size, not by topic.** A1 → **A1a** (code, 24.1k) + **A1b** (docs, 33.5k);
   A8 → **A8a** (the audit, `DRIVER: manual`, done by hand) + **A8b** (apply the patch list,
   ~12k read). `hetero_phase.py` prints each item's scope against the live `n_ctx` and warns
   over the 25k budget.
2. **`IDEAS.md` is split** by `hetero_ideas_split.py` into `.summaries/0.5/ideas/`: 19 files,
   each idea 1.4k–6.5k tokens, plus `_rules.md`. The 0.4 archive stays byte-identical;
   `--check` re-derives and compares.
3. **The coder thinks little.** `--thinking-coder low` (default) plus
   `reasoning_budget_tokens: 2048` (raised from 1024 on 2026-11-22: at 1024 the cap cut a
   B4b coder mid-plan and the leg shipped two compile errors), `fit_max_tokens`,
   `reasoning_close_retry` in
   `strata-coder-iq1_m.json` — applied by `hetero_coder_ctx.py`, which now **keeps** the
   config's `--max-context`/`--kv` unless you pass them, so it can no longer silently lower a
   server raised on purpose. Reasoning belongs on the 262k planner. **The key is read at server
   start: applying it prints a restart command, and the value is not live until the server
   restarts.**
4. **`TASK.md` carries the reading list.** The planner's template has `## Read first`: every
   file, with line ranges, budgeted under 12k tokens. `CODER_RULES` bans the seven large
   documents by name and token count, and bans `grep -n '' FILE | sed -n 'A,Bp'` — the
   numbered-line dump that cost 5–8k tokens a shot, five times, in that round.

**Watch the write-call count, not the thinking.** `hetero/lib/hetero_trace.py coder --tools` on a real
round: A1's coder made 12 `run_commands`, 10 `read_files`, **0 writes**. That is the drift
signal; thinking of 1–150 tokens before a tool call is normal.

**Raising n_ctx does not fix this.** The coder is at 131,072 now. At 131k a coder reads 56.8k,
*feels fine*, keeps reading, and drifts for an hour instead of 24 minutes. The budget is the
fix; the window is only headroom.

## Vision: how debugging works

The coder cannot see. So the loop is:

1. `--vision <script>` runs a `tools/visual_check/` script headless and collects the PNGs.
2. The **planner** reads them (it has vision) and writes what they show into `TASK.md` **as
   text**, under `## Evidence`.
3. The coder acts on the text.

The 0.4 brief's rule is enforced by this design: *a screenshot tells you **what** is broken,
not **why***. The planner must convert pixels into a falsifiable instruction, and the coder
proves it against the artifact (font cmap, library header) before it becomes a §5 decision.

## Why the previous version did nothing

`PLAN.md` literally contained `Unknown or disabled provider "strata-8080"`. Four independent
breaks, each fatal alone:

1. **The providers.json key is a provider *id*, not a label.** Cline looks the key up in its
   built-in registry. `strata-8080` / `lmstudio-1234` are not registered ids, so the entry was
   invisible no matter what the inner `provider` field said. The OpenAI-compatible id is
   **`openai-native`** (proved by `clite auth openai -b <url>`).
2. **Wrong settings directory.** `--data-dir D` puts settings at `D/settings/providers.json`;
   `--config` must point *at* that folder. The old resolver looked in `D/data/settings/`,
   fell back to `D`, and Cline loaded **zero** providers.
3. **Plan mode + non-TTY.** With default approval, every tool returns *"requires approval in a
   TTY session"* and the run aborts on its first `read_file`. `--auto-approve true` is required;
   read-only behaviour comes from the prompt, not from withholding approval.
4. **`.clineignore` excluded `.summaries/`** — the agents were blind to the handoff medium.

Plus: the worker was wired to LM Studio `:1234` (not your coder on `:8787`), `hetero_setup.py`
wrote `~/.vine-*` while the orchestrator read `~/.cline-*`, and `verify_loop` overflowed the
coder's window with the full test log.

`hetero/lib/hetero_healthcheck.py` now checks all of it and exits non-zero, so a round cannot start
into a silent misconfiguration.

## The fifth break: a good plan, thrown away (fixed 2026-11-16)

The four breaks above made the agents *blind*. This one made them **mute at the handoff**, and
it is the reason `LEDGER.md` filled up with `round aborted: planner produced no usable
TASK.md` while a complete, well-formed `TASK.md` sat on disk the whole time.

The dispatch guard in `main()` refuses a plan that is under 120 chars or does not start with
`#` — a sane backstop against dispatching a model's apology as a work order. But
`Swift-Qwen3.8-Flash-Next` **narrates before it answers**: it prepends its verification recap
("I have everything I need. Verified state: baseline 458/458 green; B9's flush clause is
already shipped…") to the markdown. `planner()` wrote that text verbatim, so the guard saw a
prose paragraph where it required a heading and refused to dispatch. Measured on the `TASK.md`
of 2026-11-16: **668 characters of preamble ahead of `# TASK:`**, 8.6 KB of real, complete,
in-scope task behind it. Four rounds died that way, and `--skip-plan` died with them, because
the guard runs on the `--skip-plan` path too.

`normalize_task_text()` now cuts the plan at its first line-level markdown heading (and unwraps
a single outer code fence, which these models also emit) in **both** `planner()` and `main()`,
so the guard judges the markdown, not the narration. `PLANNER_RULES` additionally states that
the message's first character must be `#` — belt and braces. The guard is **not** weakened: a
reply with no heading at all still aborts, which is the point of it.

**The lesson for anyone adding a guard here:** a format check on a local model's output must
normalize before it judges. Small models treat a chat reply as a conversation, and the
document you asked for arrives in the middle of one.

### Verified end to end, 2026-11-16

First round trip with a **live** planner (no `--skip-plan`), `LEDGER.md` `12:28Z round PASSED
... (1 coder(s), 2228s)` — 37 min: planner 22 min (input 440,828 tokens), coder 15 min (input
627,708 / output 24,333), gate 1 min, `[verify] round 1: exit=0`.

The round's own acceptance bar, re-measured by the operator rather than read from `RESULT.md`:
suite **458 → 461**, 0 failed at `-j8`; `git diff --stat` = **one file**
(`tests/test_logger.cpp`, +82); `src/Logger.cpp` byte-identical to HEAD after the coder's
`std::endl` → `"\n"` red-probe; profile md5 `ac722a6ae5db5ebbde28fac94239fb09` unchanged. The
three new tests (#359/#360/#361) were re-probed independently and went **`0% tests passed, 3
tests failed out of 3`** under the probe — non-vacuous, which is the only thing that makes a
green suite mean anything.

## Measuring a round: `hetero_metrics.py`

The gate answers "is the suite green?" `RESULT.md` answers "what does the coder claim it
did?" Neither answers the operator's question — **was the round competent, and at what
cost?** `hetero_orch.py` now snapshots the tree before dispatch and scores it after, from
evidence the coder cannot write its way into:

| Check | Hard? | Source of truth |
|---|---|---|
| `gate_passed` | **hard** | the gate's exit code |
| `test_count_not_lower` | **hard** | `ctest -N` before/after, in the dir `--check-cmd` tests |
| `scope_respected` | **hard** | `git status --porcelain` **delta**, vs the plan's `## Files in scope` |
| `scope_complete` | **hard** | content hash of every **literal** path in `## Files in scope` vs the baseline — did the promised files actually change (a `**DROPPED …**` block ends the scope; a drop is not a demand) |
| `result_history_preserved` | **hard** | every `# RESULT:` section present at baseline is still in the canonical `RESULT.md` — a round must not be able to destroy its predecessors' reports |
| `do_not_touch_clean` | **hard** | `git diff --quiet -- <path>` for every `## Do NOT touch` entry |
| `no_forbidden_reads` | **hard** | the coder's session log: did it open `CONTEXT.md` |
| `read_budget` | soft→hard | tokens of window content the coder read (`wc -c / 4`); soft over the target, **hard** over 60% of the window. The target is a project rule, and the manifests' own whole-read bills (6,979–21,700 tok) sit under it, so it is satisfiable — a FAIL is real over-spend, not a bad plan |
| `whole_file_reads` | soft→hard | whole-file reads **outside** the declared scope — "did the coder wander off?" It deliberately does **not** police in-scope whole reads, which is why `forbidden_whole_reads` exists |
| `forbidden_whole_reads` | soft→hard | whole-file reads of files the manifest bills **BY RANGE ONLY** or lists under **NEVER open** — scope membership is not a defence. Without it the read-shape rule is enforced by nothing: C4b pass 1 read 8 in-scope files whole = 117,366 tok = 93% of the window and `whole_file_reads` printed ok |
| `scope_declared` | soft | did the plan parse at all (a vacuous scope check is a rubber stamp) |
| `do_not_touch_observable` | soft | can every `## Do NOT touch` path actually be seen — a guard pointing at nothing watches nothing |
| `test_count_measured` | soft | was the count readable (unconfigured build dir ⇒ `None`) |
| `profile_md5_stable` | soft | B17's hermeticity rule |

`do_not_touch_clean` counts four states, and only `changed` fails: `clean`, `predirty` (dirty
before the round, so not this round's doing), `changed`, and `unobservable`. The last is the
one to watch: a plan can name a guard at a path that exists nowhere. The gauge round's own
`TASK.md` listed bare `ideas_handoff_prompt.md` in `## Do NOT touch` while the real file is
`.summaries/0.4/ideas_handoff_prompt.md` — the guard named the very file the round had to
write, at a path nothing can be read from, and `git status --porcelain -- <nowhere>` prints
nothing, so it voted CLEAN inside `29/29 clean`. It is soft on purpose (a plan is allowed a
typo in a guard that never mattered, and failing a good round for that is the false-FAIL
direction this module has already been burned by) but it is named in the detail, so a green
number is never silently a partial one.

`scope_respected` and `scope_complete` are the two directions of the same promise, and only
the first existed at first. `scope_respected` asks "did the coder touch anything it should
not?" — it inspects only files that DID change, so a declared file the coder never opened
leaves nothing in the delta to flag. Over-reach is caught; **under-delivery is invisible**.
The first docs round declared two briefs, edited one, never opened the other (11 stale hits
left behind, its own probe P1 still red) and scored `1 touched, 0 outside 'Files in scope'`
→ **PASS**. `scope_complete` closes that: every literal path in `## Files in scope` must have
changed content since the baseline. It is judged by **content hash, not by the porcelain
delta**, because a target that was already dirty when the round started and is edited again
never enters the delta — scoring that as a skip would punish real work. Globs and directory
entries (`tests/**`, `src/`) are promises about a *set*, so they are satisfied by any
matching edit and never demanded by name.

**A drop is not a demand.** The planner is told to drop scope files the round will not write,
and the parser must read that as a drop. Two mechanisms, and both are load-bearing: the scope
bullets **stop** at a `**DROPPED from the manifest's SCOPE**` heading (`DROP_MARKER`), and
`NEGATIVE` skips bullets phrased as drops (`dropped`, `will not write`, `read-only`,
`reference only`, `no new TU`, `not rewritten`, `no case added`). On C4b neither existed: the
planner dropped 5 files exactly as the prompt instructs, the parser harvested them as
obligations, `scope_complete` scored **7/12 with the drops listed as SKIPPED**, and a round
with green postchecks, 0 files outside scope and 12/12 do-not-touch clean went to
NEEDS-REVIEW. The failure mode is **manufactured work**: C2a pass 0 met the same FAIL and
answered it with a comment-only diff to `CMakeLists.txt` — two comment lines, no functional
change — because the gate demanded an edit to a file the round had no reason to touch.

The same TASK.md also yielded `**not**`, `**root**`, `**SCOPE**`, `**TU**`, `**name**` as scope
patterns: `PATHISH` allows `*` and the `endswith("**")` guard accepted any token ending in
markdown bold. They land in `open_ended` (they contain `*`), so they never appear as SKIPPED —
they sit live as `fnmatch` patterns in `scope_respected` and `whole_file_reads`. A `**` token
is now a path only when it ends `/**`, so `src/**` lives and bold dies.

**A round may not destroy the record.** `RESULT.md` is one shared file, and every round
rewrote it, so a report survived only if the next round chose to inherit it. On the 0.6 slate
it did not: root `RESULT.md`'s section order is C4a, C1b, C1c, C4b — not the round order
(C1b, C1c, C1d, C2a, C3b, C4a, C4b) — and C4a's round destroyed C2a's and C3b's reports. C2a's
is readable today only because `snapshot_trail` happened to copy the shared file mid-flight;
C3b's was never written, and its red-first evidence is gone for good. Every acceptance check
on those rounds could pass over a destroyed record, and did. Two halves fix it. **Structural:**
the round writes its own fragment, `<manifest dir>/RESULT_<ITEM>.md`, declares *that* in
`Files in scope`, and `fold_result_fragment` appends it into root `RESULT.md` after the leg and
**before** the postchecks — so a POSTCHECK grepping root `RESULT.md` for the round's token
still works, `scope_complete` sees the fragment as `created`, and no round owns the canonical
file. The fold is idempotent by content, so `--from <ITEM>` cannot duplicate a report, and a
missing or empty fragment is named rather than silently folded. **Tripwire:**
`result_history_preserved` compares the `# RESULT:` headings at baseline against now and
**hard**-fails on any lost section — the loss is silent, and every other row can pass over it.

`--strict` makes a failed check change the exit code. Off by default, so adding measurement
cannot by itself break a CI chain: the gate stays the authority. `--build-dir` overrides
where tests are counted; by default it is **parsed out of `--check-cmd`**, because counting
tests in a tree the gate does not gate on is how a round "passes" at 458 while the suite
that ran had 461.

Every round appends one JSON line to `.summaries/0.5/METRICS.jsonl` (tokens per leg, wall
seconds, gate rounds, test delta, files touched, forbidden reads, the full check list).
JSONL, not a table: comparing two models honestly means keeping every raw number.

**Two parsing hazards, both from the shipped `TASK.md`, and both of which produce a false
PASS if handled naively:**

1. `## Files in scope` contains an **off-limits** bullet — *"Everything else is off-limits:
   `CMakeLists.txt`, `include/Logger.hpp`, …"*. Harvesting every backticked path in that
   section marks the forbidden files **allowed**. Bullets matching `NEGATIVE` are skipped.
2. `## Do NOT touch` contains `tests/test_logger.cpp:23-71` — a **line range** on a file
   that is legitimately in scope (append-only). `git diff --quiet` on it is red by design,
   so ranged entries are reported as *partial, not machine-checkable* rather than failing a
   good round.

A third bug was caught by writing the negative controls, and is the reason to always write
them: `_section()` used `re.escape(title)`, and this Python escapes **spaces** into `\ `, a
regex that cannot match a space. Every section parsed to nothing, so the checker reported
"no scope declared, no violations" and passed every round. Words are now joined with `\s+`
and the pattern is DOTALL. The `scope_declared` check exists so that failure mode can never
be silent again.

**Measured on the real B9 round** (`hetero/lib/hetero_selftest.py`, 8 negative controls, all
detected): `acceptance PASS: tests 458->461, 1 file(s) touched, do-not-touch 10/10 clean`,
`0 hard / 0 soft forbidden reads of 31 tool calls` — the coder never opened `CONTEXT.md`,
`NEXT_STEPS.md` or `IDEAS.md`, which is now a measurement and not a hope.

**Run `hetero/lib/hetero_selftest.py` after touching `hetero_metrics.py`.** It scores the shipped
B9 round and then proves each check can go red. Write the controls against paths that are
*actually dirty*: the first version of that file removed clean paths from the baseline, so
two controls "passed" as no-ops and the checker's own parsing bug survived — `re.escape()`
on this Python escapes spaces into `\ `, which cannot match a space, so every `## section`
parsed to nothing and the checker reported "no scope declared, no violations" for every
round. That is the failure mode `scope_declared` exists to make loud.

## The `~/.local/bin` PATH question, answered precisely

`clite` is installed at `~/.local/bin/clite` (npm with `--prefix=~/.local`). Measured here:

| Shell form | Sees `~/.local/bin`? | Why |
|---|---|---|
| Interactive terminal (`bash -i`) | **yes** | `~/.bashrc:125` exports it |
| Login shell (`bash -l`) | **yes** | `~/.profile:25-26` exports it |
| Your desktop session | **yes** | `systemctl --user show-environment` already carries it, so VS Code and its terminals inherit it |
| Plain `bash -c "..."` from a stripped env | **NO** | `.bashrc` returns early at its `case $- in *i*)` guard (lines 6-9); `.profile` is login-only |

So your terminal is fine. The gap is **non-login *and* non-interactive**: cron, systemd units,
`sudo`/`su`, and any `subprocess` started with an explicit `env={}`.

**You do not need to fix this for the orchestrator.** `hetero_lib.bootstrap_path()` resolves
`~/.local/bin` explicitly and prepends it. Proven under a fully stripped environment:

```bash
$ env -i HOME=$HOME PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin \
      python3 -c "import sys; sys.path.insert(0,'hetero/lib'); \
                  import hetero_lib as H; print(H.resolve_cline())"
/home/william-ament/.local/bin/clite
```

If you want `clite` on PATH for *other* non-interactive jobs:

```bash
# cron -- make this the first line of `crontab -e`
PATH=/home/william-ament/.local/bin:/usr/local/bin:/usr/bin:/bin

# systemd unit -- in the [Service] section
Environment=PATH=/home/william-ament/.local/bin:/usr/local/bin:/usr/bin:/bin

# any script -- just use the absolute path
~/.local/bin/clite --config ~/.cline-worker/state/settings --data-dir ~/.cline-worker/state -p "task"
```

Do **not** add it to `.bashrc` a second time: it is already there, and that file is skipped by
non-interactive shells regardless. `~/.config/environment.d/` is not consulted on this box
(Cinnamon over X11, `MANAGERPID` unset), so it would be a no-op here.

## Using the CLI directly (no orchestrator)

The orchestrator is just `clite` with per-role flags. You can drive either role yourself:

```bash
# the coder, in your repo, allowed to edit
clite --config ~/.cline-worker/state/settings --data-dir ~/.cline-worker/state \
      -c ~/Documents/Quantum2 -P openai-native -m qwen3.8-flash-next-coder-iq1_m \
      --auto-approve true "Fix B12: the resplitTentsAllowed save-schema typo"

# the planner, read-only by convention, with vision and deep reasoning
clite --config ~/.cline-planner/state/settings --data-dir ~/.cline-planner/state \
      -c ~/Documents/Quantum2 -P openai-native -m swift-1.5-iq3_s \
      --auto-approve true --thinking xhigh -p "Review the B9 logger-flush design"

# interactive TUI on the planner
clite --config ~/.cline-planner/state/settings --data-dir ~/.cline-planner/state -i
```

`--config` and `--data-dir` must be the **pair** `<role>/state/settings` and `<role>/state`.
Passing the role root to `--config` loads zero providers and you get
`Unknown or disabled provider ...` — the original bug.

## Files

Paths below are relative to `hetero/lib/` for the `.py` modules and `hetero/bin/` for the
`.sh` scripts and docs (moved 2026-11-26; the root stubs forward to them). For a plain-language
guide to each, see `README.md`.

| File | Purpose |
|---|---|
| `hetero_lib.py` | provider type/key, settings-dir layout, PATH bootstrap, context headroom |
| `hetero_setup.py` | resolve live model ids, write both role configs, sync `.hetero.env` |
| `hetero_healthcheck.py` | preflight; exits non-zero so a round cannot start broken. Probes: clite, both servers, both configs, live ctx headroom, `.clineignore`, metrics baseline, handoff paths, unfilled operator tokens, lint of every `hetero_*.py`, and the **document budget** — `LEDGER.md` 40k / `PHASE_LEDGER.md` 40k / `NEXT_STEPS.md` 32k, because a record nobody can afford to open kills law 1 (measured: `LEDGER.md` 175,748 B ≈ 44k tok; `NEXT_STEPS.md` opened in 18 of 27 rounds = 530,815 B). The three now total 85,485 B (~21k tok), down from 305,194 B (~76k tok), and the **read-budget honesty probe** — every `READ_BUDGET` size a *live* manifest quotes must match the tree within 15%. It **blocks** on under-billing (the dangerous direction: the coder plans its read from these numbers), reports over-billing without blocking, ignores `DRIVER: verify` / `STATUS: landed` rows (no leg reads them), and is scoped per item by `--manifest` so one stale quote cannot veto the whole slate |
| `hetero_requote.py` | **the cure beside that gate**: rewrites every stale `READ_BUDGET` claim from the tree (`wc -c / 4`), sharing the probe's ONE parser (`HC.RB_CLAIM_RE`, `HC.RB_TOLERANCE` — trap 41). Runs **automatically** at launch (launcher gate 0) and at item start (`hetero_phase.preflight` → `requote_manifest`), because running it BY HAND is what failed: applied at 17:40Z on 2026-11-24, the slate re-rotted as items landed, and by 22:06Z C2b + C2c were PREFLIGHT-halted in ~0.7 s each with **no leg ever run**. It also raises a hand-written `Estimated read` total that has fallen below the sum of that item's own declared whole-reads, up to that sum and **no higher** — a provable lower bound, since the true total is that set *plus* the prose range allowances. Never touches a verify row, never invents a number for a path not in the tree, leaves an accurate manifest byte-identical. `--check` reports, `--json` for the launcher |
| `hetero_orch.py` | the loop: vision planner → text coder → gate |
| `hetero_coder_ctx.py` | raise the coder's context ceiling (`--dry-run` / `--restore`) |
| `hetero_trace.py` | what an agent actually did, from Cline's session log |
| `hetero_metrics.py` | measures a round: scope, test delta, do-not-touch, forbidden reads |
| `hetero_phase.py` | runs a whole phase from a `step0` manifest: preflight → round → read the record back → postchecks → commit, halt on the first red item |
| `hetero_ideas_split.py` | splits `.summaries/0.4/IDEAS.md` into `.summaries/0.5/ideas/`, one file per idea (1.4k–6.5k tokens each) so a feature round reads its idea, not 34.4k tokens |
| `hetero_overnight.py` | runs a **queue** of manifests unattended: cascade, retry passes, budget gate, `--status`, `--dry-run`, `--part-b`; refuses to start without `systemd-inhibit` |
| `hetero_compact.py` | moves the oldest ledger entries out of the live file and into `<name>.archive.md`, leaving **one index line** per archived entry. "Append-only" is a rule about HISTORY, not about one file: `LEDGER.md` reached 175,748 B (~44k tok) and the rounds' own read-shape showed it opened 148,679 B across 2 rounds, so the record law 1 depends on had become unreadable. The newest `--keep` entries stay verbatim; the archive is written and **verified** before the live file is shortened, so a move cannot lose a line; under `--budget` it is a **no-op** (that half is locked by selftest control `cc`, so the tool can never relax into rewriting a ledger every run). `--check` reports without writing. Measured: `LEDGER.md` 175,748 → 31,278 B, `PHASE_LEDGER.md` 50,318 → 19,571 B |
| `hetero_replay.py` | re-verifies items by replaying their **own** `POSTCHECK` blocks against the tree — `--expect landed` proves a "landed" item, `--expect unlanded` is the rule-0 control. The ledger's verdict is not evidence. **`--audit`** classifies every item before any leg runs (`LANDED` / `VACUOUS-GREEN` / `PARTIAL` / `UNBUILT` / `NO-CHECKS` / `VERIFY-ROW`) with the relaunch cost of each; **`--mark --yes`** writes `DRIVER: verify` into every item it proved landed |
| `hetero_selftest.py` | proves `hetero_metrics` can go red — run it after editing the checker |
| `hetero_README.md` | this file |
| `hetero_EXAMPLES.md` | worked command examples, grounded in this repo |
| `hetero_quickstartprompt.md` | the copy-paste layer: scripts, the six work modes, **every flag on every tool** and what it bites, the manifest key language, the gate table |
| `hetero_launch.sh` | the gated launcher: runs healthcheck + `hetero_replay` both directions + the dry-run plan, refuses on a red gate, then launches under `systemd-inhibit`. No `--go` = rehearsal only |
| `hetero_launch06.sh` | the same gate shape for **phase 0.6**: slate `.summaries/0.6/PHASE_C*.md`, clock `--item-timeout 16200 --total-budget 32400` (the 0.5 launcher hard-codes 12600, which is B4b's **zero-slack** value — trap 26). Five gates: **gate 0 re-measures every `READ_BUDGET` claim in the slate from the tree** (`hetero_requote.py`, so a claim cannot rot between the planner writing it and the queue reading it), healthcheck, the 0.5 verify rows (a 0.6 round must not un-land a 0.5 item), the rule-0 control with the item **derived** from `--audit` (never hard-coded — a hard-coded control rots the day that item lands), and the funding-slack dry-run. `--check` runs the gates and launches nothing; `--go` launches. Override with `ITEM_TIMEOUT=… TOTAL_BUDGET=…` |
| `hetero_stop.sh` | the safe early stop: snapshots the queue's **whole descendant tree** and TERMs **every group in it** -- a `clite` leg is a session leader in its **own** group (`hetero_phase.py:760`), so a signal aimed at the queue alone misses it and inference keeps running. Filters out `--status`/`--dry-run`/shell matches, ignores zombies when checking liveness, verifies the **legs** not the parent, leaves the GPU servers alone, shows the tree and the `halted/` copies, prints the resume recipe. `--hard` = KILL at once |
