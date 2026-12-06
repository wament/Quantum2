# PHASE LEDGER — refactor1 — append-only PROSE. Not a manifest.

`hetero_healthcheck.py` knows this name (`PHASE_LEDGER_FILE`) and skips it as a
manifest, so nothing here is parsed as a step0 block. Operator decisions and the
reasoning that does not fit a manifest go here, appended, never edited.

- [2026-12-03] **SPRINT OPENED — refactor1.** The operator asked for a redundancy /
  line-count review of the 0.5/0.6/0.7 additions, preserving 100% of external
  behavior, with a plan approved BEFORE any edit. This sprint has NO new features.
  Boundaries measured: 0.5 base `df2959d` (2026-11-18), 0.6/0.7 base `c815905`
  (2026-11-27), HEAD `c0b1d9a` (2026-12-02). The 3-sprint diff is 18,383 insertions
  across 68 files (`git diff --stat df2959d..HEAD -- src include`).
- [2026-12-03] **THE SCAN RESULT IS A CLEAN BILL OF HEALTH, NOT A ROT REPORT.**
  Expected dead code: found 1 function (`guardRectsOverlap`). Expected stale
  abstractions: found none (StrategyTrainer/ReplayView draw no charts, so `chart::`
  has nothing to absorb). Expected duplicated abstractions: the world-size basis,
  the overlap predicates, the ASCII guard, and the chart primitives are ALL already
  centralized. The one real duplication is the text-drawing block (F1) and the
  per-file re-invention of a centered-text helper. This reframes the sprint: it is
  "collapse boilerplate + split mega-functions", not "rip out rot". The passes are
  ordered by value ÷ risk (R1 text helper first). See FINDINGS.md.
- [2026-12-03] **THE SUITE FLOOR MOVED.** 0.7's floor was 686 (at `c815905`).
  Re-measured at HEAD `c0b1d9a`: `ctest --test-dir build -N` → 860 tests. Every
  refactor1 manifest uses 860. Re-measure at launch; it grows as features land.
- [2026-12-03] **R5 IS PARKED BEHIND AN EXPLICIT YES.** Key handling is the most
  behavior-sensitive surface. R5 (InputHandler:1928 key table) does not run unless
  R1–R4 are landed green AND the operator answers DECISIONS.md Q5 = yes. Default is
  NO. This mirrors 0.7 parking D9a behind an operator call.
- [2026-12-03] **THE GATE ON THE WHOLE SPRINT IS OPERATOR APPROVAL** (critiques.md
  rule 5). The documents in this dir are the plan; nothing is applied to source
  until the operator signs off. The launcher (`hetero/bin/hetero_launch_refactor1.sh`)
- [2026-12-03] **PREREQUISITE FOUND AT `--check` TIME — the global healthcheck is
  BLOCKED by stale 0.7 claims, and it will block a refactor1 launch too.** Running
  `hetero_launch_refactor1.sh --check A` passed gates 0–1 (the refactor1 READ_BUDGET
  claims are accurate: "all claims already matched the tree") and HALTED at gate 2
  (healthcheck). The blocker is NOT a refactor1 manifest: it is two 0.7 manifests,
  `PHASE_D8a.md` (quotes `src/StatsDashboard.cpp` 28,055 → actual 33,122 tok) and
  `PHASE_D8b.md` (quotes `include/SimLabSurface.hpp` 2,829 → actual 3,389 tok). Both
  files grew after those manifests were written (the D6/D7/D8c items landed). D8a and
  D8b are the ONLY 0.7 manifests with no `DRIVER:` line — every other (D0a..D7c) is
  `DRIVER: verify`. They LANDED (commit `f5175ce`, "feat(0.7 D8a+D8b)").
  **THE CURE (0.7's own, per NEXT_STEPS_07.md and commit `04ec159` for D0b):** mark
  D8a and D8b `DRIVER: verify`. A verify row's READ_BUDGET is report-only ("no leg
  reads a verify row's READ_BUDGET"), so the healthcheck goes ALL GREEN. This is 0.7
  bookkeeping, NOT a refactor1 code edit, and it is a PREREQUISITE to launching
  refactor1. It needs operator approval (critiques.md rule 5) before applying.
  Two one-line edits: append `DRIVER: verify` to `.summaries/0.7/PHASE_D8a.md` and
- [2026-12-03] **DIAGNOSIS: the recurring "DRIVER: verify + read_budget" symptom at
  run end.** Root cause CONFIRMED (operator's hypothesis): an item that lands
  OUTSIDE the harness's commit path never gets `mark_verify`, so it stays LIVE; a
  LIVE manifest's READ_BUDGET claims go stale as the sprint grows the files they
  quote, and the healthcheck BLOCKS. The two harness landing paths DO write the
  marker — rescue (`hetero_overnight.commit_rescue`) and clean-PASS
  (`hetero_phase.commit_item`, added in commit `b3e279f`). The gap is the MANUAL
  path: an item completed by hand (D8a/D8b, "COMPLETE 2026-12-02 (manual)") never
  calls `mark_verify`. Current rot = exactly D8a + D8b.
  BULK CURE (exists, just not run at sprint end):
  `python3 hetero/lib/hetero_replay.py --part-b --mark --yes` (per-slate: pass the
  manifests) — `do_mark` (hetero_replay.py:155-173) writes `DRIVER: verify` into
  every LANDED non-verify row. RECOMMENDED FIX: add a "close out the sprint" step
  (a launcher gate + a sprint-end checklist line) that runs `--mark --yes` over the
  sprint's manifests after the last item lands, manual or harness. That is literally
  "finishing off the run by closing out the current task".
- [2026-12-03] **THIRD drift class found: STALE POSTCHECKS in verify rows (not
  regressions).** Two verify rows read RED at replay, both because the postcheck
  encodes point-in-time state the sprint's own progress invalidated:
  - B5a (0.5): asserts main-menu row 5 world-Y = 420.00; it is now 450.00 (a later
    sprint shifted menu spacing; the label "StrategyTrainer" and row identity are
    intact). Repro: `./build/Blackjack2 --print-layout=1600x900 | grep -P '^main\t5\t'`.
  - D0b (0.7): asserts "no consumer wired into the ValueControl foundation"
    (`! grep -rq ValueControl src/InputHandler.cpp src/Game.cpp src/StrategyTrainer.cpp`);
    later items D5b/D6b/D8c legitimately wired ValueControl into InputHandler +
    StrategyTrainer. The postcheck froze a build-phase invariant ("foundation only,
    no consumers YET") that later items correctly broke.
  Cure: update each postcheck to the new truth (row 5 = 450.00; drop the "no
  consumer" assertion, which was never a permanent property). Same class as the
  read-budget rot: a manifest is a snapshot the sprint outgrew.
- [2026-12-03] **FIXES APPLIED (operator approved).** Four changes, all verified:
  1. **Harness `--mark` bug fixed** (hetero_replay.py). `audit_rows` stored only the
     manifest BASENAME and `do_mark` was pinned to the 0.5 handoff dir, so `--mark`
     could only ever mark 0.5 items and CRASHED (FileNotFoundError) on 0.6/0.7.
     Fixed: store the full manifest path (`str(mf)`) and resolve against the real
     repo root. This is why the close-out cure never worked for 0.6/0.7.
  2. **D8a/D8b marked `DRIVER: verify`** via the now-working `--mark --yes`. The
     healthcheck went from BLOCKED to **ALL GREEN** (their stale READ_BUDGET claims
     moved to the report-only verify set).
  3. **Two stale postchecks fixed** (they were RED, not regressions):
     - B5a (0.5): dropped the pinned `main 5 StrategyTrainer 420.00` Y-snapshot; the
       check now asserts row-5 IDENTITY (key + label), any Y. B5a 6/6 green.
     - D0b (0.7): retired the "no consumer wired into ValueControl" guard (a
       build-order invariant that D5b/D6b/D8c legitimately broke). D0b 4/4 green.
  4. **Simulator convergence test moved to a `[Slow]` tier.** The 100k-hand
     convergence case (~96s) is a real capability test, now tagged `[Slow]` with
     "(Slow, not gate)" in its name. The suite gate excludes it: `-E "Bench"` ->
     `-E "Bench|Slow"` (hetero_phase.py DEFAULT_CHECK_CMD + B4b's postcheck + a new
     selftest control). Run it on demand: `ctest --test-dir build -R "Slow"`.
  5. **Launcher close-out gate (gate 1b)** added to hetero_launch_refactor1.sh:
     runs `--mark --yes` over 0.5/0.6/0.7 before the healthcheck, so a launch
     auto-closes-out landed items (ends the nightly rot at the source).
  VERIFIED: launcher `--check A` = all gates green, CHECK_RC=0. Replay 0.5/0.6/0.7
  all green (replay05 92.8s->10.7s). Gate suite `-E "Bench|Slow"` = 100% pass, 858
  tests, 46s. Gate Simulator run 96s->9.6s.

- [2026-12-03] **DECISIONS RESOLVED + R6 ADDED.** The operator answered DECISIONS.md:
  Q0=a (approve R1–R4), Q1=a, Q2=a, Q3=b (split all 6 mega-functions), Q4=a, Q5=a
  (R5 approved, runs last). Each answer is written back into its manifest as
  `OPERATOR DECISION`. Q6: the proposed verification bar is ACCEPTED, and the operator
  clarified the 300–600s they saw is the VISION segment, not the tests. Vision is
  OFF by default, opt-in only (3rd launcher arg `vision`); no tests are cut. Launcher
  gates 0–5 measured ~37s after the prior fixes.
  **NEW PHASE R6 — comment-audit sweep** (operator request): the final phase, runs
  LAST after R1–R5 amend the code, re-authoring comments across the touched files to
  be fresh, accurate to the current code, and non-repeating, using full git history
  (`git log`/`git blame`/`git show`). Comment-only: the diff must be comment lines
  only; build + suite green; net comment lines reduced. It preserves the `# RED TODAY`
  manifest comments and any postcheck-grepped token. Manifest `PHASE_R6.md` (ORDER 6);
  fresh-context brief `HANDOFF_COMMENT_AUDIT.md`. Launcher: R6 = phase D; vision = opt-in.

- [2026-12-03] **GATE TIMING measured (the operator asked).** Launcher gates 0-5
- [2026-12-03] **RUN LOGGING + COMMIT.** The operator asked for a permanent per-launch
  log (which legs fail, actual vs projected run time) and to commit + clean-slate.
  FINDING: the harness ALREADY logs this permanently — `.summaries/refactor1/
  PHASE_METRICS.jsonl` (per-leg verdict/secs/reasons/commit) and `NIGHT_REPORT.md`
  (per-leg verdict + reasons + full-log pointer), both derived from the manifest dir;
  `--status` gives the live mid-run view. GAPS fixed (launcher-only, no harness change
  → no selftest risk): (1) the live log moved from /tmp (cleared on reboot) to a
  durable `hetero/logs/` (git-ignored); (2) a projected-vs-actual summary is appended
  at run end (projected = slate leg TIMEOUTs × passes; a watchdog computes actual wall
  clock). Fixed a digit-concat bug in the projected math (`tr -dc` grabbed the comment
  numbers; now `sed` takes only the first). Restored systemd-inhibit (anti-suspend) and
  the .gitignore halted/recovered guard that an edit had clobbered. Verified: launcher
  syntax OK, projected math correct (A=24000s, ALL=56400s), watchdog parse OK, full
  `--check A` CHECK_RC=0 all gates green. Committed d1029d8 (harness fixes) + a8648f8
  (refactor1 docs/R6/launcher/logging). Tree clean, healthcheck ALL GREEN — clean slate.

  total ~112s (~1.9 min): healthcheck 0.6s; replay 0.5 = 92.8s; replay 0.6 = 4.6s;
  replay 0.7 = 14.2s; gates 0/1/4/5 ~1s each. The 0.5 replay dominates, and inside
  it the cost is ONE test: B4b's postcheck `ctest -R "^Simulator:" -E "Bench"` runs
  the Simulator convergence case #697 = **96s**. Suite facts: 860 tests, sum of test
  CPU = 56s (parallelized) — the COUNT is not the cost; the WALL is Monte Carlo.
  The 1M-hand bench #700 is ~27 min and is EXCLUDED from every gate by
  `-E "Bench"` (hetero_phase.py:90, "load-bearing, not cosmetic"); a plain full
  `ctest` (no -E) pays it, which is why an unguarded suite run looks ~27 min. The
  floor gate is `ctest -N` (count) = instant. Vision QA is a sprint-end SOFT gate
  (`--qa-vision`), NOT in launcher gates 0-5; per-call wall 600s, crop fix cut
  prefill 308s->~35s, 2 sizes/screen. The refactor1 launcher does NOT pass
  `--qa-vision`, so refactor1 skips it by default.

  `.summaries/0.7/PHASE_D8b.md`.

  runs gates + a dry-run and launches NOTHING in `--check` mode.
- 2026-12-03 11:09Z R1 VERIFY: 3/6 postchecks green in 1034.7s -- REGRESSION in work already committed; a human must look
- 2026-12-03 [HARNESS NOTE, operator-directed] The R1 pass-0 FAIL above was a NO-OP
  round (coder did bookkeeping only, never created TextDraw.hpp) -> harness preserved
  "NO SOURCE WORK" and auto-retried with fresh context. NOT a regression of committed
  work. FIX: R1-R5 postchecks ran the FULL suite (`ctest --output-on-failure`), so each
  round paid the ~27-min [Bench] + ~90s [Slow] tiers. All R1-R6 postchecks + NEXT_STEPS
  + HANDOFF now use `-E "Bench|Slow"` (matching the harness gate DEFAULT_CHECK_CMD).
  Opt-in for the heavy tiers: `ctest --test-dir build -R "Bench|Slow"`. Launcher usage
  header updated (phases A-D + the `vision` arg).

- 2026-12-03 11:24Z R1 VERIFY: 3/6 postchecks green in 61.6s -- REGRESSION in work already committed; a human must look
- 2026-12-03 [ROOT CAUSE of the 6-min all-FAIL run] The R1-R6 manifests were authored
  with `DRIVER: verify` (copied from the 0.7 landed-item pattern). The driver treats
  `DRIVER: verify` as "MEASURED, no round dispatched, 0 agent legs" (hetero_phase.py:1553)
  -- it runs the postchecks, sees the feature checks RED (TextDraw.hpp absent), reports
  FAIL, and NEVER dispatches the coder. So all 6 rounds failed in ~58s with
  coder_input/output=None. FIX: removed `DRIVER: verify` from R1-R6 (they are UNBUILT
  work). Verified via dry-run: R1 now dispatches the coder (planner authors TASK.md).
  0.7 D8a/D8b keep their verify (legitimately landed). SECONDARY FLAG: R1 scope is
  ~105.2k tok vs the coder's ~93.5k window (OVER BUDGET, advisory) -- watch for scope
  truncation; split R1 if it thrashes.

- 2026-12-03 11:25Z R1 VERIFY: 3/6 postchecks green in 58.1s -- REGRESSION in work already committed; a human must look
- 2026-12-03 11:26Z R2 VERIFY: 3/5 postchecks green in 61.1s -- REGRESSION in work already committed; a human must look
- 2026-12-03 11:27Z R2 VERIFY: 3/5 postchecks green in 49.4s -- REGRESSION in work already committed; a human must look
- 2026-12-03 11:28Z R3 VERIFY: 3/5 postchecks green in 52.1s -- REGRESSION in work already committed; a human must look
- 2026-12-03 11:29Z R3 VERIFY: 3/5 postchecks green in 49.6s -- REGRESSION in work already committed; a human must look
- 2026-12-03 12:51Z R1 FAIL: tests 860->860, gate True, commit -, 4085.1s -- orchestrator exit 1; acceptance FAIL: scope_respected,scope_complete,read_budget,coder_finished_clean; postcheck failed: bash -c 'grep -q "^LINES-REMOVED:" RESULT.md && echo "the n
- 2026-12-03 12:53Z R1 PRE-AUDIT: PARTIAL 3/6 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-03 12:54Z R2 PRE-AUDIT: PARTIAL 3/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-03 12:55Z R2 PRE-AUDIT: PARTIAL 3/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-03 12:56Z R3 PRE-AUDIT: PARTIAL 3/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-03 12:56Z R3 PRE-AUDIT: PARTIAL 3/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH

- [2026-12-03] **PIPELINING IS ON FOR THIS SPRINT, AND THE SPLIT MUST BE RE-APPLIED AT
  LAUNCH.** Two facts needed before pressing go. (1) `HETERO_SNAPSHOT='1'` and
  `HETERO_PIPELINE='1'` are now set in `hetero/.hetero.env`, and can ONLY be set there: both
  launchers run `set -a; source hetero/.hetero.env; set +a`, so a command-line prefix is
  overwritten by the file (verified: `HETERO_SNAPSHOT=1 ./hetero/bin/hetero_launch_refactor1.sh`
  ends the run with the flag at 0). (2) The 09:13 start went through `setup.sh`, which reset
  both configs to one card each (`gpu: [0]` / `gpu: [1]`, no `layer_split`) — the layer split
  is NOT live now. `launch-both.sh` re-applies it on every start (`--layout split` is the
  default), so the servers must be restarted through the launcher, not through setup.sh.
- [2026-12-03] **THE SPRINT POSITION IS R1, NOT R2.** R1 ran a real 4,085 s round at 12:51Z and
  FAILED acceptance (scope_respected, scope_complete, read_budget, coder_finished_clean). Its
  work was discarded and `git status` shows no `src/` or `include/` dirt, so nothing landed.
  R2/R3 reached PRE-AUDIT only (no leg dispatched). R4-R6 untouched. Phase A = R1 R2 R3 is the
  resume. R5 stays parked behind DECISIONS.md Q5 (default NO) — use `--go A`, not `--go ALL`.
- [2026-12-03] **R1's SCOPE BUDGET FLAG IS CLEARED.** The ledger flagged R1's scope at ~105.2k
  tok against a ~93.5k coder window. The coder window is now 131,072 (`coder_window()` ->
  (131072, 126241) usable), so 105.2k fits. The window is readable while the engine is UNLOADED
  because `context_headroom` now falls back to `/health`, which publishes `max_context`
  (coder 131072, planner 262144) without loading the model.
- [2026-12-03] **THE HEALTHCHECK BLOCKED A HEALTHY BOX.** With `--idle-unload` live, the idle
  coder answers `GET /models` with HTTP 200 and `{"data": []}`; `fetch_models` raises on an
  empty list, so gate 2 printed "Coder ... UNREACHABLE" and refused the launch. Fixed with a
  three-way probe: DOWN blocks, UP-BUT-UNLOADED passes, and a 4,096-token window still fails.
  Gate 2 is now ALL GREEN from the launcher.
- [2026-12-03] **`--stop` STOPPED NOTHING.** `server_pids()` grepped `strata --serve`, which
  matches the engine CHILD but not the `python serve/server.py --engine strata --config ...`
  processes the launcher starts. `--stop` signalled the child, the two servers owning
  :8080/:8787 survived, and the next start refused with ":8080 is ALREADY ANSWERING". Fixed in
  the launcher (Strata commit 1102c921).

- 2026-12-04 03:33Z R1 PRE-AUDIT: PARTIAL 3/6 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-04 04:56Z R1 FAIL: tests 860->860, gate True, commit -, 4972.4s, server downtime 0s (planner 0s / coder 0s) -- orchestrator exit 1; acceptance FAIL: scope_respected,scope_complete,read_budget,forbidden_whole_reads
- 2026-12-04 04:57Z R2 PRE-AUDIT: PARTIAL 4/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-04 05:25Z R2 FAIL: tests 860->860, gate True, commit -, 1676.0s, server downtime 0s (planner 0s / coder 0s) -- orchestrator exit 1; acceptance FAIL: scope_complete
- 2026-12-04 05:25Z R3 PRE-AUDIT: PARTIAL 3/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-04 05:52Z R3 FAIL: tests 860->860, gate True, commit -, 1607.7s, server downtime 0s (planner 0s / coder 0s) -- orchestrator exit 1; acceptance FAIL: scope_complete,read_budget
- 2026-12-04 10:41Z R1 VERIFY: 6/6 postchecks green in 119.6s -- the shipped work holds, no round dispatched
- 2026-12-04 10:43Z R2 VERIFY: 5/5 postchecks green in 84.3s -- the shipped work holds, no round dispatched
- 2026-12-04 10:43Z R3 VERIFY: 5/5 postchecks green in 43.9s -- the shipped work holds, no round dispatched
- 2026-12-04 14:45Z R1 VERIFY: 6/6 postchecks green in 30.8s -- the shipped work holds, no round dispatched
- 2026-12-04 14:46Z R2 VERIFY: 5/5 postchecks green in 29.8s -- the shipped work holds, no round dispatched
- 2026-12-04 14:46Z R3 VERIFY: 5/5 postchecks green in 29.9s -- the shipped work holds, no round dispatched
- 2026-12-04 15:20Z R4 FAIL: tests 860->860, gate None, commit -, 2041.7s, server downtime 0s (planner 0s / coder 0s) -- R4-STALL: the planner transcript (1796395603360_2scgi.messages.json) has not advanced in 720s -- clite is livelocked, the planner server is idle  [RAM avail 6.52 GB, swap in use 3.
- 2026-12-04 15:21Z R4 PRE-AUDIT: PARTIAL 4/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-04 15:35Z R4 FAIL: tests 860->860, gate None, commit -, 825.2s, server downtime 0s (planner 0s / coder 0s) -- R4-STALL: the planner transcript (1796397713316_aj7et.messages.json) has not advanced in 720s -- clite is livelocked, the planner server is idle  [RAM avail 6.40 GB, swap in use 3.
- 2026-12-04 18:24Z R5 FAIL: tests 860->867, gate False, commit -, 10106.8s, server downtime 0s (planner 0s / coder 0s) -- orchestrator exit 1; gate red; acceptance FAIL: gate_passed,scope_respected,scope_complete,read_budget,coder_finished_clean; postcheck failed: bash -c 'ctest --test-dir build -E "B
- 2026-12-04 18:24Z R5 PRE-AUDIT: PARTIAL 2/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-04 19:16Z R5 FAIL: tests 860->867, gate True, commit -, 3083.8s, server downtime 0s (planner 0s / coder 0s) -- orchestrator exit 1; acceptance FAIL: read_budget
- 2026-12-04 20:45Z R6 FAIL: tests 867->867, gate True, commit -, 5350.6s, server downtime 0s (planner 0s / coder 0s) -- orchestrator exit 1; acceptance FAIL: scope_complete,read_budget,forbidden_whole_reads; postcheck failed: bash -c 'grep -q "^COMMENT-SWEEP:" RESULT.md && echo "the sweep contract +
- 2026-12-04 20:47Z R6 PRE-AUDIT: PARTIAL 5/6 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-04 22:20Z R6 FAIL: tests 867->867, gate True, commit -, 5589.5s, server downtime 0s (planner 0s / coder 0s) -- orchestrator exit 1; acceptance FAIL: scope_complete,read_budget,forbidden_whole_reads,coder_finished_clean; postcheck failed: bash -c 'grep -q "^COMMENT-SWEEP:" RESULT.md && echo 
- 2026-12-06 10:52Z R6a PRE-AUDIT: PARTIAL 5/6 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-06 11:13Z R6a FAIL: tests 867->867, gate True, commit -, 1240.8s, server downtime 2372s (planner 1186s / coder 1186s) -- orchestrator exit 1; acceptance FAIL: scope_respected,scope_complete,coder_finished_clean; postcheck failed: bash -c 'grep -q "^COMMENT-SWEEP-R6a:" RESULT.md && echo "R6a sweep con
- 2026-12-06 11:15Z R6b FAIL: tests 867->867, gate None, commit -, 114.4s, server downtime 0s (planner 0s / coder 0s) -- orchestrator exit 2; no new record in /home/william-ament/Documents/Quantum2/.summaries/refactor1/METRICS.jsonl -- this round produced no measurement; postcheck failed: bash -c 'gr
- 2026-12-06 11:17Z R6b PRE-AUDIT: PARTIAL 5/6 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-06 11:21Z R6b FAIL: tests 867->867, gate None, commit -, 277.6s, server downtime 366s (planner 183s / coder 183s) -- orchestrator exit 2; no new record in /home/william-ament/Documents/Quantum2/.summaries/refactor1/METRICS.jsonl -- this round produced no measurement; postcheck failed: bash -c 'gr
