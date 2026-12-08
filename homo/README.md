# HOMO -- homogeneous Cline orchestration

`hetero/` runs a two-MODEL role framework (PLANNER on :8080, CODER on :8787). `homo/`
virtualizes the same role framework onto **one** model: LM Studio's
`qwen4-35b-a3b-turbo-brilliance` on `localhost:1234`. `hetero/` is left byte-for-byte
untouched; homo imports nothing from it.

## The idea

Roles are **prompt bundles, not infra**. One endpoint, one model, one provider id
(`lmstudio`, registered in clite 0.0.13). Role identity is carried by:

* `homo_orch.PLANNER_RULES` vs `CODER_RULES` (the bundle), and
* an explicit `[[role:planner]]` / `[[role:coder]]` marker line opening every leg's prompt
  (convention proven in `~/Documents/strata/Strata/qwen4_pool.py`).

Fresh-context-pull stays **structural**: every leg is a new clite session that assembles its
context from disk artifacts (brief, TASK.md, ledger). No conversation memory crosses roles.

## Files

| file | role |
|---|---|
| `.homo.env` | single-endpoint config; measured context numbers live here as dated COMMENTS only |
| `bin/homo_launch.sh` | gate (probe + selftest) then the round |
| `lib/homo_lib.py` | clite resolution, provider payload, LIVE window probe, jobs budget, snapshot isolation |
| `lib/homo_metrics.py` | slim baseline/acceptance/METRICS.jsonl layer |
| `lib/homo_orch.py` | role bundles + pipeline (planner leg -> TASK.md guard -> coder leg(s) -> gate -> metrics -> LEDGER) |
| `lib/homo_selftest.py` | controls that prove every check can go red without touching the model |

## Rules enforced by construction

1. **Window numbers are measured, never transcribed.** Every round probes :1234
   (`/api/v0/models` -> `loaded_context_length`; 200,192 measured 2026-12-08) and injects the
   live values into the role prompts. If the probe fails, legs REFUSE to run unless
   `HOMO_ALLOW_UNMEASURED_WINDOW=1`. Selftest S5 fails if a template ever grows a hard-coded
   6-digit literal.
2. **Provider id must be registered.** `lmstudio` is in clite's built-in set (verified against
   the compiled binary); an unregistered key answers `Unknown or disabled provider <key>` --
   hetero's original scar. Selftest S6 pins the payload shape.
3. **The planner leg is read-only by filesystem, not just prompt** (`HOMO_SNAPSHOT=1`).
4. **A dirty tree is the evidence.** The coder never mutates git; acceptance scores the delta.

## Usage

```bash
source homo/.homo.env                 # or let bin/homo_launch.sh do it
homo/bin/homo_launch.sh --check       # gate: endpoint probe + offline selftest (+ --live)
homo/bin/homo_launch.sh --go "fix the renderer crash" [--plan-only] [--max-rounds 2] ...
```

Exit codes from `homo_orch.py`: 0 round complete & acceptance green, 1 acceptance red,
2 probe failed, 3 planner produced no usable TASK.md, 4 item-id mismatch guard fired.

## Known limitations (v1)

* Single-threaded: both legs serialize on one server -- homo's main throughput risk vs hetero.
* No manifest/phase queue yet (`hetero_phase.py` equivalent); tasks are passed directly.
* Read-audit of clite session logs deferred; vision through clite unproven (served variant is
  type `vlm`, but no image has been pushed through a leg yet).