# Part B — multi-night operator runbook

**Decided posture:** full slate, multi-night. Launch all of `B1→B6` (13 sub-rounds) with
`--cascade --retry-passes 1`, a `--total-budget` of ~10 h per night, and resume nightly
until the slate is done. The queue commits a round whose postchecks are green and stops
dispatching new items once the budget is spent, so a night that runs out of budget leaves
a clean tree and a report, and the next night picks up where it stopped.

The queue's rule (from `hetero_overnight.py`): **postchecks green + gate green + tests not
lower → commit as NEEDS-REVIEW and continue.** A red postcheck → the round's work is
preserved to `.summaries/0.5/halted/<item>-<ts>/` (tree cleaned), and with `--cascade` the
queue continues to the next item. A red postcheck is the one signal that says "a human must
look at this" — read it in the morning, do not trust the score blindly.

## What the harness now enforces (added 2026-11-20, after the B2b post-mortem)

Six defects killed every Part B night up to and including 2026-11-20. Each is now a
mechanism, and each has a `hetero_selftest.py` control.

| # | Defect, measured | The mechanism that replaces it |
|---|---|---|
| 1 | **6 h of authorized legs inside a 3 h kill.** `--max-rounds 3` × (planner+coder) × `TIMEOUT: 5400` = 21,600 s, against `--item-timeout 10800`. Every large round was mathematically doomed. | The driver is handed `--wall-seconds` and **sizes `--max-rounds` to the legs it can pay for**; it refuses to START an item it cannot fund (verdict `DEADLINE`). `--item-timeout` default is now **12,600 s**, and `funding_warnings` **blocks the launch** with the number to raise it to. |
| 2 | **The timeout kill left the tree dirty.** `run_item` caught `TimeoutExpired`, logged it, and returned; `preserve_and_clean` never ran, because a killed round appends nothing to `METRICS.jsonl`. | The `rc == 124` path now sets verdict `TIMEOUT`, names the cause, and **calls `preserve_and_clean`**, so the next item's clean-tree preflight can pass. |
| 3 | **One dirty tree self-cancelled the whole queue.** `preflight` demands a clean tree, `break`s at 0.5 s, the queue sees 0 postchecks, reports `PRESERVED` for a tree it never touched, and advances into the same wall. 10 items died in 9 seconds. | `decide_action` cites the **driver's own reason** for `PREFLIGHT` / `DEADLINE` / `TIMEOUT` instead of the vacuous *"no postchecks ran"*, and the timeout path cleans the dirt, so the cascade cannot self-cancel. |
| 4 | **No liveness watchdog.** `hetero_orch._run` passes **no** timeout to `subprocess.run`; `run_stream` called `proc.wait()` with none. clite's own `--timeout 5400` bounds a *request*, not a run — the leg ran **2 h 15 m**. The coder livelocked client-side for **73 min** at 57 % CPU with the server idle, and nothing noticed. | `run_stream` runs the leg in its own process group with a **watchdog thread**: it kills the leg on `--stall-minutes` (default 12) when the coder transcript stops advancing, and on the driver's `deadline`. Returns `137` + a named reason. |
| 5 | **The coder's fuel gauge was 2× stale.** `CODER_RULES` said *"65,536-token window, ~60.7k usable"* while `:8989` served **131,072**. The B2b coder ran a **106,332-token** prompt against instructions describing 60,705. | `CODER_RULES` takes `{coder_window}` / `{coder_room}` from the live `HETERO_CODER_ROOM`; `hetero_lib.CODER_N_CTX` defaults to 131,072 and is env-overridable; `.hetero.env`'s header is corrected. |
| 6 | **`ask_question` in a headless run.** The coder called it 3×; Cline auto-answered the **first option verbatim** each time — one of them a self-contradictory option it had written itself — so a load-bearing design decision got made by coin flip mid-code. | **CODER_RULES rule 10** bans it and tells the coder to record the decision in `RESULT.md` instead. |

Controls: `hetero_selftest.py` (hh) funding, (ii) fuel gauge, (jj) ask_question,
(kk) decide_action cites the cause, (ll) the watchdog kills a stalled leg / a leg past its
deadline / leaves a healthy leg alone. Run `./hetero_selftest.py` after touching the harness.

**The wall-clock number to use.** An item needs `2 × TIMEOUT + 900 s` (1 planner leg + 1
coder leg + gate reserve). `TIMEOUT: 5400` → **11,700 s**, so `--item-timeout 12600`.
`TIMEOUT: 4200` → 9,300 s. The queue prints this per item at launch — read it, don't guess.

## Known: B1a is a coder dead-end (observed 2026-11-20)

B1a (the exhaustive blackjack-EV table) makes the coder **derive the EV table in
`/tmp/ev/*.py` scratch scripts**, exhaust its 131k context, and **abort** with no source
written (a NO-OP round: touches only `RESULT.md`, tests 508→508). The harness scores it
FAIL correctly. With the cascade fix (commit `432c714`), a no-op is now **preserved and
retried once**, then the queue **routes around** it: B1a → retry → preserved, B1b → fails
(it needs the missing `ActionEV`) → preserved, then B2a/B2b/B2c, B3, B4a/B4b/B4c,
B5a/B5b, B6a/B6b run. So expect the morning master report to show **B1a and B1b
PRESERVED** and the rest progressing — that is the cascade working, not a regression.

To actually land B1, the EV reference table must be **supplied as data** (planner fills
the published table; the coder writes the pricing functions + the exhaustive test against
it), not derived. That is a planner-guided session, not an unattended round.

## Night 1 — launch

```bash
cd ~/Documents/Quantum2
export PATH="$HOME/.local/bin:$PATH"          # clite lives here; not on a non-login PATH
set -a; source .hetero.env; set +a

# preflight: must print ALL GREEN, and the tree must be clean (empty porcelain)
./hetero_healthcheck.py && git status --porcelain

# funding readout: prints, per item, the verify rounds its wall clock can pay for -- and
# BLOCKS the launch naming the --item-timeout to raise if an item cannot fund
# 1 planner leg + 1 coder leg + 900s gate reserve. Read this before launching.
python3 hetero_overnight.py --part-b --dry-run | grep '^\[queue\]'

# launch under a sleep inhibitor — the queue REFUSES to start without one
# (this box suspends on lid/inactive, which kills a round mid-generation)
systemd-inhibit --what=idle:sleep --who=hetero-overnight --why="Part B rounds" \
  python3 hetero_overnight.py --part-b --cascade --retry-passes 1 --xvfb \
  --total-budget 36000 --yes > /tmp/overnight.out 2>&1 &

tail -f /tmp/overnight.out
```

`--part-b` expands to `PHASE_B1..B6.md` in slate order. `--xvfb` starts `:97` for the
on-screen checks (B1b, B2c, B4c, B5b, B6b). `--total-budget 36000` = 10 h; the budget stops
*dispatching new items*, and a round already in flight is given `--wait-for-current`
(default 4 h) to finish, so a night can run a little past 10 h to land the in-flight round.

## Watch it (from any terminal, while it runs)

```bash
python3 hetero_overnight.py --status          # queue alive? current round? coder writes? last items
tail -f /tmp/overnight.out
python3 hetero_trace.py coder --tools         # is the coder WRITING (apply_patch) or only reading?
```

A round that reads for 20 iterations and makes 0 writes is drifting — that is the progress
signal (`PHASE_B.md` rule 2).

## Morning — read the reports

- `.summaries/0.5/NIGHT_MASTER_REPORT.md` — the whole queue across all six manifests:
  per-item verdict, postchecks `n/m`, tests delta, gate, commit sha. **Read this first.**
- `.summaries/0.5/NIGHT_REPORT_B1.md` … `_B6.md` — per-manifest detail: acceptance reasons,
  every postcheck line (ok/RED), touched files, full log path.
- Before resuming anything, read the item's `POSTCHECK` lines in the log. All green means
  the work landed.

Then verify the tree:

```bash
git status --porcelain                 # cascade leaves it clean; non-empty = a round left it dirty
git log --oneline -12                  # the NEEDS-REVIEW commits that landed
ctest --test-dir build -N | tail -1    # suite count; floor is 508
```

## Night 2+ — resume (the rule that bites)

`--from`/`--only` name an ITEM, which is **ambiguous across several manifests**, so the
queue **rejects them when more than one manifest is passed**. And the queue **re-dispatches
every item in a manifest it is given** — it does not skip items already committed. So:

- A manifest **fully done** (all its items committed) → **do NOT re-pass it** (it would
  re-run them).
- A manifest **mid-way** (some items committed) → pass it **alone** with `--from <first
  unfinished item>`.
- Manifests **not started** → pass them together, with **no** `--from`.

Example — B1, B2, B3 committed; B4a committed, B4b/B4c + B5 + B6 to go:

```bash
# night 2: finish B4 (single manifest + --from to skip the committed B4a)
systemd-inhibit --what=idle:sleep --who=hetero-overnight --why="Part B rounds" \
  python3 hetero_overnight.py --manifest .summaries/0.5/PHASE_B4.md --from B4b \
  --cascade --retry-passes 1 --xvfb --total-budget 36000 --yes > /tmp/overnight.out 2>&1 &

# night 3: the untouched tail (two manifests, no --from)
systemd-inhibit --what=idle:sleep --who=hetero-overnight --why="Part B rounds" \
  python3 hetero_overnight.py \
    --manifest .summaries/0.5/PHASE_B5.md --manifest .summaries/0.5/PHASE_B6.md \
    --cascade --retry-passes 1 --xvfb --total-budget 36000 --yes > /tmp/overnight.out 2>&1 &
```

## When B is done

All 13 items committed (or rescued). The proof is the git log, the suite count (≥ 508, and
never lower than the round before it), and `.summaries/0.4/IDEAS.md` marking #1, #2, #3,
#7, #8 **Built** with the three-part note. `python3 hetero_overnight.py --part-b --dry-run`
still lists all 13 — it is a plan printer, not a completion check.

## Known-good facts (measured 2026-11-20, after the B2b triage and the harness pass)

- `hetero_healthcheck.py` → **ALL GREEN**. Servers live: planner `swift-1.5-iq3_s` @
  `:8080` (262,144 ctx, vision), coder `qwen3.8-flash-next-coder-iq1_m` @ `:8989`
  (**131,072** ctx, text-only, **126,241** usable). `clite 0.0.13`.
- `hetero_selftest.py` → **ALL CONTROLS PASS** (28 pre-existing + 14 new: (hh)–(ll)).
- Tree clean at **533/533** (floor 508). Phase A closed (A1, A8, A3, A5). Part B landed:
  **B1a, B1b, B2a, B2b** — 4 of 13. Remaining: **B2c, B3, B4a, B4b, B4c, B5a, B5b, B6a, B6b**.
- **B2b landed by hand, not by a round** (commit `6283bd9`): the coder's work was complete
  and green; three small defects in its last-edited region blocked the build, and the round
  was killed by the funding arithmetic above, not by the model. Full post-mortem in
  `.summaries/0.5/RESULT.md` and `PHASE_LEDGER.md`.
- **B1a's postcheck defect is FIXED** at commit `1298c88` (a manifest that cannot lie about
  its rounds); B1a's *coder* dead-end (deriving the EV table in `/tmp` scratch scripts) is
  the open one — see above.
- 13 sub-rounds; per-leg timeouts 40–90 min; real rounds measured 48–92 min wall →
  **~15–16 h for one clean pass → ~2 nights at a 10 h budget** (more with cascade retries).
- `Xvfb`/`xvfb-run` and `systemd-inhibit` are installed; the box suspends on lid/inactive,
  so **always** launch under `systemd-inhibit`.
