# Hetero orchestrator — operator guide

Two local models, one loop. A **vision-capable reasoner** decides what to do; a **text-only
coder** does it. They never talk to each other. They talk through **markdown files**, which
makes every handoff inspectable, resumable, and cheap to audit.

## The two roles

| | Planner / Reasoner | Coder |
|---|---|---|
| Endpoint | Strata `localhost:8080` | Strata `localhost:8989` |
| Model | `swift-1.5-iq3_s` | `qwen3.8-flash-next-coder-iq1_m` |
| GPU | 0 | 1 |
| Context | 262,144 | **8,192** (see `hetero_coder_ctx.py`) |
| Vision | **yes** (`--vision` + mmproj) | **no** |
| Cline mode | plan-like (reads, screenshots, decides) | act (edits, builds, tests) |
| Config dir | `~/.cline-planner` | `~/.cline-worker` |

Each role is pinned to exactly one endpoint by its **own config dir**, because `-P`/`-m` are
run-level overrides and Cline has no per-agent model switch inside a single CLI run.

## Commands

```bash
export PATH="$HOME/.local/bin:$PATH"        # clite lives here; NOT in a non-login shell's PATH
set -a; source .hetero.env; set +a

./hetero_setup.py            # resolve live model ids, write both role configs, sync .hetero.env
./hetero_healthcheck.py      # preflight: servers, configs, provider keys, context, .clineignore
./hetero_orch.py "Fix B9: Logger flush on the summary overlay" --verify
```

Useful flags:

| Flag | Meaning |
|---|---|
| `--brief ideas_handoff_prompt.md` | run a **feature** round instead of a defect round |
| `--vision tools/visual_check/check_u3_u11.py` | screenshot first; the planner reads the images |
| `--skip-plan` | dispatch the `TASK.md` already on disk (edit it by hand, then resume) |
| `--workers 2` | needs explicit `## Chunk N` headings in `TASK.md`; keep at 1 otherwise |
| `--check-cmd '...'` | the gate; default builds + `ctest` |
| `--thinking high` | planner reasoning effort (`none…xhigh`) |

## The handoff files (`.summaries/0.4/`)

| File | Direction | Who writes |
|---|---|---|
| `handoff_prompt.md` / `ideas_handoff_prompt.md` | standing brief | **you** |
| `CONTEXT.md`, `NEXT_STEPS.md`, `IDEAS.md` | project ledger | planner reads, **coder must not** |
| `TASK.md` | planner → coder | planner (via the orchestrator) |
| `RESULT.md` | coder → planner | coder |
| `LEDGER.md` | append-only round log | orchestrator |

## The constraint that shapes everything

Cline's system prompt + tool schemas cost **4,831 tokens** before any task content — measured,
and visible in `strata-coder-iq1_m.log` as `prompt 4831 tokens`. Strata **never truncates**: an
over-long request dies with HTTP 400. So on the coder:

```
8192 (n_ctx) - 4831 (Cline baseline) = ~3,361 tokens for the whole job
```

A single mid-sized C++ file eats that. That is why:

1. **`TASK.md` must be short.** The planner's real job is *compression* — the coder cannot open
   `CONTEXT.md` (302 KB ≈ 75k tokens). Budget is 1,100 tokens; the orchestrator warns above it.
2. **The verify loop trims the build log** (`trim_log`) to 3,500 chars. The old code pasted
   `stdout+stderr` whole; a 452-test `ctest` run is far past 8k tokens, so every verify round
   died with a 400 and the loop reported a meaningless `FAILED`.
3. **`--workers 1` is the default.** One 8k-context server on a GPU at ~94% full.

Raising the coder ceiling is the single biggest lever:

```bash
./hetero_coder_ctx.py --dry-run    # 8192 -> 32768, --kv int8 --kv-resident 20480
./hetero_coder_ctx.py              # writes it (backs up the json); prints the restart command
```

That recipe is the planner's own (`--kv int8 --kv-resident 32768` at 262k), and it moves K/V
into your 96 GB of DDR5 — which is how you buy context on a GPU that has none left.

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

Plus: the worker was wired to LM Studio `:1234` (not your coder on `:8989`), `hetero_setup.py`
wrote `~/.vine-*` while the orchestrator read `~/.cline-*`, and `verify_loop` overflowed the
coder's window with the full test log.

`./hetero_healthcheck.py` now checks all of it and exits non-zero, so a round cannot start
into a silent misconfiguration.
