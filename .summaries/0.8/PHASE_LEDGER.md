# PHASE LEDGER 0.8 -- append-only PROSE. Not a manifest: `hetero_healthcheck.py` knows this name
# (`PHASE_LEDGER_FILE`) and skips it as a manifest, so nothing here is parsed as a step0 block.
# Operator decisions and the reasoning that does not fit a manifest go here, appended, never edited.

- [2026-12-07] **0.8 OPENED as a GAMEPLAY-BUG + FEEL sprint.** The source is the operator's own
  `.summaries/0.8/critiques.md` (37 lines, 4,650 B, ~1,160 tok), written while playing the Daily
  Challenge: "Here is the list, you can choose the order." Sixteen manifests, `PHASE_E0a.md` ..
  `PHASE_E5b.md`, ORDER 1..16, and the filename order equals the ORDER order, so the two-night split
  is `--go A` = files 1-10 and `--go B` = files 11-16 with no fold-ins. Every item names its
  critiques line(s) in its header.
  - Baseline: `3441873`, suite floor **867** (`ctest --test-dir build -N` -> `Total Tests: 867`),
    measured 2026-12-07. The floor is a FLOOR, never the feature gate (trap 32): the gate that
    matters is each manifest's `ctest -R "<tag>"` check that RUNS the cases.
  - `hetero/bin/hetero_launch08.sh` is new (the 0.7 launcher hard-codes the `PHASE_D*` slate, three
    slices and a 0.5+0.6 floor). 0.8's floor is 0.5 + 0.6 + **0.7**, because every 0.8 manifest
    cites 0.7's work as its ground truth (the layout bands, the value-control Specs, the drill's
    prompt/clip, the Lab). The clock is restated for this leg mix: legs sum 66,000 s = 18.3 h, 2
    passes 36.7 h; `--dry-run` measured 2026-12-07 gives ZERO gate slack at 12,600 on 5 of the 10
    phase-A rows (E0c, E1b, E2b, E2c, E3b -- the 3,600 and 5,400 legs cost the whole 11,700 s wall)
    and none at 13,500. So `ITEM_TIMEOUT=13500`, `TOTAL_BUDGET=288000` (80 h/night; A's worst 2-pass
    is 75.0 h). `--go ALL` is 120 h, which the cap cuts mid-slate: that is why 0.8 is two nights.
  - Gate rehearsal, 2026-12-07: `--check A` and `--check B` both green -- brief resolves
    (`.summaries/0.8/handoff_prompt.md` -> `../0.5/handoff_prompt.md`, 28,473 B, the symlink 0.7
    uses), gate 1 re-measured every READ_BUDGET claim and **all claims matched the tree**, gate 2
    healthcheck ALL GREEN, gate 3 green on 0.5 Part B + 0.6 + 0.7 verify rows, gate 5 no slack
    warning.
  - Gate 4 printed its documented fallback ("no UNBUILT item in the slate"):
    `hetero_replay.py --audit` labels a never-replayed 0.8 row as `VERIFY-ROW ... history no`, not
    with the word UNBUILT, so the control has nothing to name on a fresh slate. It is NOT vacuous --
    `hetero_replay.py --manifest .summaries/0.8/PHASE_E0a.md --item E0a --expect unlanded` runs
    E0a's real postchecks and reports **1/6 green, 5 red -> CONTROL PASSED** (the one green is the
    suite floor, green at baseline by design and labelled as such in the manifest). Recorded here so
    nobody reads gate 4's note as a broken control.
  - No 0.8 `LEDGER.md` by design (the harness writes it); evidence lands in each item's
    `RESULT_E<x>.md`, which the harness folds into root `RESULT.md` before the postchecks. Root
    `RESULT.md` is one shared file and is never rewritten by a round (0.6: C4a destroyed C2a's and
    C3b's).
  - Manifest size: 0.8's are 8.4-14 KB with a stated 12,000 B cap. 0.7's "under 9,000 B" was prose,
    not a gate -- 0.7 shipped D4a at 9,612 B, D3a at 9,569, D4b at 9,493, and
    `hetero_healthcheck.py::_probe_doc_budget` budgets only the 0.5 records (`DOC_BUDGETS`,
    `lib/hetero_healthcheck.py:441-445`). The extra bytes are the measured GROUND TRUTH block and
    the per-file READ_BUDGET; a manifest that is short because it dropped its evidence is the
    failure mode, not the goal. The index's SIZE DISCIPLINE line was corrected to the measured truth
    on 2026-12-07 (it had repeated 0.7's 9,000 B claim).
  - Vision-QA stays a sprint-end SOFT gate, off by default (operator Q6, 2026-12-03), enabled with
    the third argument (`--go B vision`). 0.8 is mostly visual, so it is planned ONCE at the end,
    with `DISPLAY=:97` pinned. Read the crops, not the score: 0.7's gate scored the counting drill
    "clean" while the crops showed severe overlap.
    "clean" while the crops showed severe overlap.

- [2026-12-07] **What the planning measurements found, in the operator's own words.** Each line is
  the fact a manifest is built on, verified at `3441873`, and it is written here because it changed
  an item's shape:
  - The Simulation Lab prices hands with a **two-card stub ladder** (`dealerCard == 11 ||
    dealerCard >= 9` in `src/SimLabSurface.cpp`), not the app's engine; ruin is **refunded mid-run**
    (`bankroll = summary.startingBankroll`); the curve plots NET under an axis labelled Bankroll.
    That is the whole of the "+1,225 on 1,000 chips" report (critiques.md:33) -- E1b.
  - The seat's rows are two literals at two call sites (`+ 160.f` at `src/GameRenderer.cpp:700`,
    `CARD_HEIGHT + 120.f` at `:1251`), which is why the end-of-round summary lands BELOW the name
    (critiques.md:3) -- E2a. The hand-total pill pads 4/4 symmetrically (`totalPillRect`,
    `include/PresentationLayout.hpp:503-510`) and draws above the fan (`:786`) -- E2b. The Daily
    banner is drawn at pixel rows 34/54/74 from the TOP (`src/GameRenderer.cpp:1131-1160`) -- E2c.
  - The side-bet wager steps by a literal **10** in two key cases with no minimum and no 100 cap
    (`src/InputHandler.cpp:2134-2149`), while `valuecontrol::authoredControls()`
    (`src/ValueControl.cpp:157-256`) authors four Specs with step and clamp and is NOT used for the
    side bet -- E3b. The paytable draws in the left hint column at `controlsY - 46.f`
    (`src/GameRenderer.cpp:1070-1075`) and the side-bet read-out is a string appended to the seat
    label (`:1221`) -- E3a.
  - The drill panel draws at most `L.visibleLines` rows and CLIPS the rest
    (`src/StrategyTrainer.cpp:528-531`). A row can be true in the model and invisible on the felt,
    which is what "pressing C doesn't show the count" (:25) and "the number should be displayed"
    (:21) are -- E4a, E4b. The count box's minus is bound to `Key::Subtract`, which SFML documents
    as "The - key (minus, usually from numpad)", while the main row is `Key::Hyphen`
    (`/home/william-ament/SFML/include/SFML/Window/Keyboard.hpp:110,122`); '+' is `Key::Equal`
    (shift-pair, :109) -- E4a.
  - The drill's button click feeds **window pixels** into world-unit geometry
    (`src/InputHandler.cpp:1104-1109`) while the neighbouring `drill_npc_prompt` block in the SAME
    handler converts with `mapPixelToCoords` (`:1084-1101`) -- E4d.
  - The rules panel's Up/Down are POLLED every frame (`src/Game.cpp:1472-1499`) with no edge
    detection, while the same block edge-triggers Left/Right (the B6 cure) and the wheel is capped at
    0.15 s (`src/InputHandler.cpp:1896`) -- E5a.
  - The review screen's row bands are FIXED `22.f` half-height / `300.f` half-width
    (`src/GameRenderer.cpp:1564`) over a pitch that SCALES, `(0.30 + 0.055*i) * worldH`
    (`include/GameRenderer.hpp:176`): 5.5-unit dead gaps at worldH 900, overlapping bands at 640,
    and a miss returns -1 and the handler returns silently -- E5b.
  - **The pacing constants exist.** `GameTiming::npcActionDelay` returns Slow 2.0 / Normal 1.0 /
    Fast 0.3 / AutoPlay 0.15 / Hyper 0.05 (`include/Constants.hpp:14-50`) and
    `src/RoundEngine.cpp:167-196` honours them, so "the gameplay speed has no effect"
    (critiques.md:26) is NOT "there is no delay". The initial deal has no beat at all
    (`src/Game.cpp:2200-2230` deals every seat in one engine step) and Hyper/Gamer deliver no
    animation (`animationScale` 0.0). E4c is a MEASURE-FIRST item for that reason.
  - **Nothing in `src/` anchors text to the right** (`grep -rn "Anchor::Right\|TopRight" src/*.cpp`
    is EMPTY) and nothing calls `sf::Window::setTitle`, and `drawDailyHistory` places every row
    centred (`src/GameRenderer.cpp:1640-1673`). So the "text in the top right is rapidly being
    redrawn" clue (critiques.md:16) is not a felt row; the candidates are the console/Logger's live
    line, the achievement toast (cleared only by `RoundEngine::tick`, which does not run in
    `AppMode::DailyHistory`), and the harness layout dump. E5b-3 is a BLOCKER answered from
    evidence, not from a guess.

- [2026-12-07] **Two questions are escalated as BLOCKERS, not decided by the planner**: E4c-1 (which
  beat the operator is missing) and E5b-3 (what the top-right churn is). Both are in
  `.summaries/0.8/DECISIONS_08.md` marked BLOCKER, and both manifests are written to MEASURE FIRST
  and put the transcript in the report, so the answer can be given from the leg's first section.
  `.summaries/0.8/DECISIONS_08.md` carries all 64 open decisions with citations and `YOUR CALL:`
  lines, and it is UNANSWERED at open -- the index's "OPEN BEFORE ANY LEG RUNS" names it.


---

## 2026-12-07 (evening) -- THE OPERATOR ANSWERED THE DECISION SHEET; 0.8 REBUILT AS THREE NIGHTS

**The answers.** 63 of 64 decisions answered (64 `### E` headings; `grep -c '^YOUR CALL: .'` = 63
counting the unspaced `YOUR CALL:yes` at E1b-1, normalized to `YOUR CALL: yes`). The one open line
is **E5b-3** (the top-right redraw), open by design. Seven stray `YOUR CALL:` separator lines that
I had left in the sheet were deleted (a line is removed only when the previous non-blank line is
already an answered `YOUR CALL:`, which is the stray's signature -- E5b-3's real empty slot is
kept). Verified: every one of the 64 headings has a `YOUR CALL:` line.

**Where the answers went.** Each of the 16 manifests gained an `OPERATOR DECISION (2026-12-07)`
block at its foot, quoting the operator's words and naming the file:line each answer binds to.
Eight of them also gained a `SCOPE CHANGE:` line, because the answer moved work: E0a (rules-panel
wording), E0b (three fall-through sites + the tournament layer + the availability-aware hint),
E0c (a new custom rule), E1a (the bust branch handed to E1c; the ALL IN label gains the HUD panel;
E1a-5 became a named-mechanism investigation), E1b (the stub ladder handed to E1d), E2b
(per-hand pills, split seats are the hard case), E3a (settlement order proven already true), E3b
(the main-bet step handed to E3c), E4b (the "Answers:" fallback rejected), E4c (the animation-scale
step REMOVED, the 5 s deal pause added), E4d (the repro fixed to counting-tool-first), E5a (one
policy, two rates), E5b (click selects, not starts).

**The five new manifests (night C).** The operator's answers asked for features that had no item,
and the operator chose the three-night plan, so `PHASE_E0d.md` (ORDER 17, shake + deny sound, from
E0b-2), `PHASE_E1c.md` (18, "You Lose. Restart?" + `numRestarts`, from E1a-3), `PHASE_E3c.md` (19,
typed wager + 1-chip main step + 2x repeat, from E3b-1/E3b-2/E5a-2), `PHASE_E6a.md` (20, the
Escape/pause/quit stack, from the two new `critiques.md:37-38` lines) and `PHASE_E1d.md` (21, one
simulation engine, from E1b-4). 21 manifests, `wc -c` 9,731-14,439 B, total 244,478 B;
`grep -H '^ORDER:'` is unique and complete over 1..21; every file has exactly one `ITEM:`.

**New measurements taken for those manifests** (all read off the tree today, at `3441873`):
the refusal choke point `Game::logInvalidAction` at `src/Game.cpp:1853/1861/1867/1873/1883` and
`Game::split()` at `:1922`; `Hand::canDouble()` = `cards.size() == 2 && !doubledDown`
(`src/Hand.cpp:72`) -- no bankroll term, the money gate is `p.placeBet()` inside `Game::doubleDown()`
(`src/Game.cpp:1881-1885`); the NPC fall-throughs `if (!doubleDown()) hit();` / `if (!split())
hit();` / `if (!surrender()) hit();` at `src/Game.cpp:2483-2493`; the tournament brain gate
`tournamentActive_ ? tournament->aiAdvice(...) : giveBasicStrategyAdvice(...)` at `:2463`;
`SoundManager::playSound` ignoring an unregistered name and queueing a known one
(`src/SoundManager.cpp:110-140`), the six `Constants::Sound::EVENT_*` names
(`include/Constants.hpp:310-315`) and exactly six wavs in `assets/sounds/`; NO shake anywhere
(`grep -rniE 'shake|wobble|jitter' src include` -> only seat-lane "nudge" comments);
`Constants::GameConfig::STARTING_BANKROLL = 10000` (`include/Constants.hpp:329`) and the practice
stack reseeding (`include/DrillScorer.hpp:136`); `PlayerStats` at `include/GameRecord.hpp:37-71`;
the `TextEntered` precedents at `src/InputHandler.cpp:1465-1500` and `:1502-1580`; the main bet's
±5 rows at `:110-118` and the side bet's ±10 at `:2134-2149`; the wheel's 0.15 s cap at `:1896`;
the felt's Escape row at `:91-97` and the five activities' `returnToMainMenu` at `:176-201`; the
pause menu's authored bands at `src/GameRenderer.cpp:1316-1322` and `:1358-1361`; the dealer
ladder at `src/Game.cpp:2763-2770` (`shouldHit = !gameRules_.dealerStandsOnSoft17` at `:2768`)
and the rules-panel strings at `src/GameRules.cpp:38`/`:79`; `GameRules` at
`include/GameRules.hpp:28-41` with additive json at `:47-56`; side bets settled INSIDE `deal()`
(`src/RoundDealer.cpp:84`, `src/Game.cpp:2297`); and the E1b-4 answer -- the Lab's fake engine
(`src/SimLabSurface.cpp:533` stub ladder, `:620-625` declaration-only `fromResult`, `:8` stale
"no Simulator.hpp", `:126` demo label) against the real `Simulator` (`include/Simulator.hpp:83-110`,
`:161-182`, `src/Simulator.cpp:299`/`:531`).

**The clock, restated.** 21 legs = **87,600 s** (A 42,000 + B 24,600 + C 21,000) = 24.33 h; two
passes = 48.67 h -- summed from each manifest's `^TIMEOUT:` line with a script (the first draft of
this entry said 87,000/24.2, which came from adding the timeouts by hand and was wrong; E3a is
4,200 and E3b 3,600, not 4,800 each). Worst 2-pass per night at `ITEM_TIMEOUT=13,500`: A 270,000 s =
45.0 h, C 135,000 s = 37.5 h -- all inside the 80 h/night cap. ALL 21 in one night = 567,000 s =
157.5 h, which the cap cuts mid-slate. `ITEM_TIMEOUT` and `TOTAL_BUDGET` (13,500 / 288,000) are
unchanged from the morning's model: night A's worst case is what pins the 80 h cap.

**The launcher fix that mattered.** The morning's launcher sliced `PHASE_E*.md` POSITIONALLY
(`ALL_SLATE[0:10]`, `[10:]`), which was true only while filename order equalled ORDER order.
Night C's names break that: `E0d < E1a`, `E1c`/`E1d < E2a`, `E3c < E4a`, so a positional slice
would have run night C's items inside night A and left night C empty. The launcher now carries
three explicit name lists and a COVERAGE gate: the named slates must exist on disk, must cover the
glob exactly, and must not name a file twice (`HALT` on a missing, duplicated or unassigned
manifest). `bash -n` is clean; the night argument is `A | B | C | ALL`.

**Slate validation and gate rehearsal.** See the next entry (written from the rehearsal output).


## 2026-12-07 (evening) -- GATE REHEARSAL OVER 21 MANIFESTS, THREE NIGHTS, ALL GREEN

`--check A` rc=0, `--check B` rc=0, `--check C` rc=0 (transcripts `/tmp/c08_a.txt`,
`/tmp/c08_b.txt`, `/tmp/c08_c.txt`). Per gate, every night: **0** the brief resolves
(`.summaries/0.5/handoff_prompt.md`, 28,473 B); **1** `hetero_requote.py` over the night's
manifests -> "all claims already matched the tree" (night C's five new READ_BUDGET blocks,
including the BY-RANGE bills on `src/SimLabSurface.cpp` 7,521 / `src/Simulator.cpp` 7,874 /
`src/InputHandler.cpp` 27,820 / `include/GameRecord.hpp` 5,533, re-measured against the tree);
**2** healthcheck ALL GREEN; **3** 0.5 Part B + 0.6 + 0.7 verify rows green; **4** the documented
"nothing to control with" note (a never-replayed 0.8 row audits as `VERIFY-ROW ... history no`,
not `UNBUILT`); **5** `funding_warnings` printed **no slack warning** at `ITEM_TIMEOUT=13,500` for
10, 6 and 5 rows.

**Rule-0 control, run directly on a NEW night-C manifest:**
`python3 hetero/lib/hetero_replay.py --manifest .summaries/0.8/PHASE_E1c.md --item E1c --expect
unlanded` -> **E1c 1/6 green, 5 red, MIXED, CONTROL PASSED**. The single green is the suite floor
(`suite: 867 (floor 867 at 3441873)`), which the manifest labels `FLOOR, NOT THE FEATURE GATE` --
so the floor is green by design and the five feature checks are red today, exactly as rule 0
requires. The red checks include `grep -rq numRestarts include src` (the stat does not exist) and
`grep -rqi "You Lose" src/GameRenderer.cpp` (the prompt is not drawn).

**The new coverage gate, proven in BOTH directions.** Green path: all three `--check` runs, named
21 = on disk 21, duplicates 0. Red paths, on a patched copy of the launcher (made in
`hetero/bin/tmp08_probe.sh`, run, and DELETED -- the shipped script was never touched):
naming a phantom item (`Ezz`) -> `HALT: .summaries/0.8/PHASE_Ezz.md is named by a night slate but
is not on disk`; dropping `E1d` from `NIGHT_C` -> `HALT: the night slates do not cover the slate
exactly (named 20 unique, duplicates 0, on disk 21)`. The second is the failure the launcher's
first revision would have caused silently: night C's names (`E0d < E1a`, `E1c`/`E1d < E2a`,
`E3c < E4a`) sort inside night A's alphabetical range, so the retired positional glob slice
(`ALL_SLATE[0:10]`, `[10:]`) would have run night C's items inside night A.

**Slate validation (21 files):** `grep -H '^ORDER:'` -> E0a 1, E0b 2, E0c 3, E0d 17, E1a 4, E1b 5,
E1c 18, E1d 21, E2a 6, E2b 7, E2c 8, E3a 9, E3b 10, E3c 19, E4a 11, E4b 12, E4c 13, E4d 14,
E5a 15, E5b 16, E6a 20 -- unique and complete over 1..21 (not monotonic in glob order, which is
the point of the name lists); `grep -c '^ITEM:'` is 1 for every file; `bash -n` clean.
Suite floor is still **867 at `3441873`** (`ctest --test-dir build -N` -> `Total Tests: 867`);
no code changed in this session, only 0.8's planning documents and its launcher.


## 2026-12-07 (late) -- ROUND 2 ANSWERED (21/21), applied; two defects in my own output fixed

The operator answered every GROUP 6 call. Read the sheet, then wrote each answer into the manifest
that owns it as an `OPERATOR DECISION (2026-12-07, ROUND 2)` block: `PHASE_E0d` (Q1-Q6),
`PHASE_E1c` (Q7-Q10), `PHASE_E3c` (Q11-Q12 + Q17), `PHASE_E6a` (Q13-Q16), `PHASE_E1d` (Q19-Q20),
`PHASE_E5a` + `PHASE_E3b` (Q17), `PHASE_E0c` (Q18). Q21 (E5b-3) confirms the existing plan: the leg
prints the frame-by-frame evidence, the operator picks keep / throttle / gate-behind-harness from it.

MEASURED for the three answers that changed a phase:
- **Q7** -- "only on the regular table ... if a player cannot bet anymore during the daily
  challenge, the challenge immediately ends." The Daily's end door already exists:
  `Game::finishDailyShoe(const ShoeRecord&)` at `src/Game.cpp:420` -> `commitDailyResult` ->
  `dailyComplete_ = true` (`:440`) -> `rebuildDailySummaryCache()` -> `appMode = AppMode::DailySummary`
  (`:446`) -> log "Daily <key> complete: net N ... No further shoe." (`:449-450`). The tree ALREADY
  names the bust condition for NPCs and NOT for the human: `src/Game.cpp:2203-2208`,
  `players[i].getBankroll() < activeMinBet()` -> "<name> is out of chips and sits out this round" +
  `setBet(0)`; the human path returns SILENTLY from `Game::confirmBet()` at `:2158` (below
  `activeMinBet()`, defined `:2145`, or above `Constants::MAXIMUM_BET`) and at `:2164-2167`
  (above `players[0].getAvailableBankroll()`, "Not enough bankroll. Available: N."). E1c is now a
  two-exit item with a negative test (tournament / practice / drill: no modal, no early end);
  TIMEOUT 4,200 -> 4,800; a Daily-exit postcheck was added; SCOPE needed no new file (the door is
  in `src/Game.cpp`).
- **Q11** -- the side bet gets NO typed field. E3c shrank: typed entry is main-bet only; the `T`
  key, the side-bet field and the typed-vs-100-cap case are OUT (recorded in E3c and in E3b).
- **Q12** -- "shift +100, no ctrl, plus typed entry": ONE coarse tier, Shift = ±100. Arithmetic for
  the report: main bet 1 -> 500 = 5 Shift presses, 3 keystrokes typed; the 1-chip FINE step stays
  for fine control (37.3 s end to end at 0.075 s, measured from `InputHandler.cpp:1896`'s 0.15 s).
- **Q17** -- LIST 0.15 s (rows; the wheel's proven number) / FINE 0.075 s (steppers), one header,
  E5a names it, E3b/E3c consume it. **Q18** -- soft-21 rule defaults OFF, inert in the Daily
  (`include/DailyChallenge.hpp:99`, `include/SessionLifecycle.hpp:78`).

CLOCK, re-summed by script (not by hand, after last session's off-by-600 slip): legs
**88,200 s = 24.50 h** -- A 42,000 / B 24,600 / C **21,600** (E1c at 4,800). Wall-bound worst
2-pass: A 75.0 h (inside the 80 h cap) / B 45.0 h / C 37.5 h. `--go ALL` (21) is 157.5 h, over the
cap -- three nights stays.

DEFECTS IN MY OWN OUTPUT, found by auditing and fixed:
1. `PHASE_E1c.md:188` carried a SECOND column-0 `TIMEOUT:` line ("TIMEOUT: 4,200 -> **4,800**")
   from an inserted prose block -- a duplicate schema key whose value is not an integer, i.e. a
   parser keyed on `^TIMEOUT:` that reads the last match gets garbage. Reworded and indented; the
   two `RUBRIC:` column-0 headings (`PHASE_E1d.md:180`, `PHASE_E6a.md:176`) were indented the same
   way. Key audit over all 21 manifests now: **0 duplicate schema keys, 21/21 TIMEOUT parse as
   integers**. (The remaining column-0 `Exemplar:` / `DEPENDS_ON:` strings are 0.7's header
   convention and are inert.)
2. A harness artifact, DOCUMENTED not fixed (shared with 0.6/0.7, cosmetic, do not touch the
   harness the night before a launch): `hetero_phase.py:608-610` appends a bare comment line to the
   PREVIOUS list bullet, so in a list block each `# RED TODAY:` comment lands on the check ABOVE it,
   and a comment placed above the FIRST bullet is dropped with a "unparsed step0 line" note. It is
   display/attribution only -- the appended text begins with `#`, so the shell treats it as a
   comment and pass/fail is unaffected. Proof: the E1c control re-run after the edits
   (`hetero_replay.py --manifest .summaries/0.8/PHASE_E1c.md --item E1c --expect unlanded`)
   executed all 7 checks as intended: **1/7 green (the labelled 867 floor), 6 red, CONTROL PASSED**.
   Read the gate logs knowing the comment labels are shifted by one row.

VERIFICATION after the round-2 edits: `--check A`, `--check B`, `--check C` **all rc=0** --
gate 1 "all claims already matched the tree", gate 2 "ALL GREEN", gate 3 no UNBUILT item,
gate 5 "no slack warning". Structural audit over the 21: balanced `step0` fences, `^ITEM:` = 1 per
file, ORDER unique 1..21, all 18 schema keys present, ORDER non-monotonic in glob order by design
(nights are NAME lists, and the launcher's coverage gate enforces them). Suite floor unchanged at
**867 at `3441873`**; no code in `src/`/`include/`/`tests/` changed in this session -- 0.8 planning
documents, `ANSWERS_08.md`, and the launcher only.

## 2026-12-07 (night) -- THE REAL CLOCK: measured estimate-vs-actual, and window-sized nights

The operator asked whether an 80 h queue really runs 80 h, and what the past sprints say about
estimated vs actual task time. Answered by parsing the harness's own records, not by recalling them:
`.summaries/{0.4,0.5,0.6,0.7,refactor1}/METRICS.jsonl` (`secs` per dispatch, 94 rounds) and the
`NIGHT_REPORT_*.md` row tables (per-pass secs, pass count, verdict), joined to each manifest's
declared `TIMEOUT`.

MEASURED, per sprint:
- **per-pass round wall clock (median / p90 / max):** 0.5 3,838/5,473/6,924 · 0.6 4,481/7,066/7,170 ·
  **0.7 4,650/7,056/8,677** · refactor1 2,342/4,922/4,922 (0.4, n=4: 3,930/5,709/5,709).
- **summed round time:** 0.5 28.1 h (27 rounds) · 0.6 18.4 h (15) · **0.7 55.5 h (44)** ·
  refactor1 3.1 h (4).
- **queue overhead:** 0.7 is the only sprint whose span is one contiguous window -- span
  **288,172 s = 80.0 h** for 199,980 s of rounds, i.e. **2,004 s (33 min) per round** of preflight,
  build, gate, report and preserve. 0.5 (101.0 h), 0.6 (89.0 h) and refactor1 (14.3 h) spans include
  idle days, so their span-minus-rounds is NOT queue overhead and was not used.
- **passes per item:** 0.6 1.00 (11 rows/11 items) · 0.7 1.31 (34/26) · refactor1 1.50 (12/8).
- **items reaching DONE:** 0.6 **11/11 (100%)** · 0.5 22/27 gate-passed (81%) · 0.7 **11/26 (42%)** ·
  refactor1 3/8 (38%). The spread, not the average, is the planning number.
- **declared vs actual:** 0.7 declared a median 4,200 s leg; the median round took **3,252 s
  (0.68x)**, p90 **1.30x**; **13 of 34 rounds (38%) ran to >=90% of their wall** -- the item clock
  BINDS on more than a third of legs. Worst ratio: refactor1 R5 pass 2 **10,107 s against a declared
  5,400 s (1.87x)**; 0.7's worst 8,528 s against 5,400 (1.58x).
- 0.6's report-table `secs` column reads **0** on every row (11 rows, all DONE) -- the column is
  unusable for 0.6; its round times come from METRICS. Do not quote 0.6 report `secs`.

DERIVED for 0.8 (all-in = round + 2,004 s overhead): **1.85 h per pass typical, 2.52 h at p90;
1.85 h/item clean, 2.42 h/item 0.7-like, ~3.8 h/item in the tail; the 21-item slate = 38.9-50.8 h of
wall.** The 88,200 s (24.5 h) TIMEOUT slate is LEG time only -- the 80 h figure is a ceiling, and
0.7 proved both halves: it *did* fill 80.0 h, and it landed 11 of 26 items doing it.

ACTIONS: the launcher now prints this model at every `--check`/`--go`, and gained window flags --
`--hours N` (sets TOTAL_BUDGET; HALTS under 14,400 s, the cost of ONE funded leg, because
`hetero_overnight.py:826` checks the budget BEFORE dispatching, so a 3 h window dispatches ZERO
items), `--from E0x`, `--only E0a --only E0b`. `NEXT_STEPS_08.md` gained `THE REAL CLOCK` and
`OVERNIGHT PLAN` tables (4/6/8/10/12/20/80 h windows -> items touched, items expected DONE, nights
to finish 21).

TWO DEFECTS IN MY OWN NEW CODE, caught by running it and fixed:
1. The first cut forwarded `--only`/`--from` to `hetero_overnight.py`. **Measured:** `:1049` refuses
   those flags when more than one manifest is passed ("--only/--from name an ITEM, which is
   ambiguous across several manifests") and exits 1 -- so a night (5-10 manifests) made gate 5's
   dry-run print that single refusal and **measure nothing**: the logs showed `rc=0` with a silent
   slack gate. Rewritten as a MANIFEST-LIST restriction (each 0.8 manifest carries exactly one
   `ITEM:`, verified `grep -c '^ITEM:'` = 1 x 21), so gate 5 measures exactly the slice that runs.
   Proven: `--check A --from E1b --hours 10` -> "slice: phase A restricted to 6 item(s)" and gate 5
   lists E1b..E3b; `--check C --only E1c --only E1d` -> 2 items listed; `--only E1c` on night A ->
   HALT naming the night's real members; `--check B --from E0a` -> HALT.
2. `TOTAL_BUDGET=$(( HOURS * 3600 ))` is a bash *integer* expression, so `--hours 8.5` is a syntax
   error. Converted through python3; `--check A --hours 8.5` now prints "window 8.5 h ... touches
   3.5-4.6 of the 10" and exits 0.

VERIFICATION after the changes: `--check A`, `--check B`, `--check C` all **rc=0**;
`--check A --from E1b --hours 10` rc=0 (6-item slice), `--check C --only E1c --only E1d --hours 10`
rc=0 (2-item slice), `--check A --hours 8.5` rc=0, `--check A --hours 3` **HALTS with the
arithmetic** (10,800 s < 14,400 s), `--check Z` rc=1, `--check A --only E1c` rc=1, `--check B --from
E0a` rc=1, `--help` prints the usage block, `bash -n` clean. Also corrected the launcher's stale
clock comment (87,600 -> **88,200 s**, C 21,000 -> **21,600**, 2 passes 48.67 -> **49.0 h**).
Suite floor unchanged at **867 at `3441873`**; no `src/`, `include/` or `tests/` file was touched.

---

## 2026-12-07, round 3 — the clock is measured, not asserted (and the planner's own arithmetic was wrong)

**Why this round exists.** The operator asked whether an 80 h queue really runs 80 h, what the
previous sprints say about estimated vs actual time, and for a realistic 10 h plan with a +25%
margin. `hetero/lib/hetero_estimate.py` is the answer: it joins `.summaries/*/METRICS.jsonl`
(`secs`, `planner_secs`, `coder_secs`, `gate_secs`, `files_opened`, `biggest_read`) to the manifest
that dispatched each round and the `NIGHT_REPORT_*.md` verdict rows. **71 rounds joined, 70
modelled** (0.5 1, 0.6 22, 0.7 34, refactor1 14).

**The model.** `log(secs) = 6.665 + 0.087·log(scope_bytes) + 0.0946·n_milestones`, resid sd **0.41**
(a ×1.50 band). Per round: med **4,454 s**, p84 6,097, p90 6,901, max 8,677. Shares: planner 0.36 /
coder 0.57 / gate 0.02 → a manifest `TIMEOUT` prices the **legs**, not the wall. Queue overhead
**2,004 s/round** (0.7 is the only sprint with a contiguous span: 80.0 h span, 55.5 h of rounds).
Per item all-in: **2.24 h typical / 3.38 h p90**. Rounds/item over an item's lifetime: mean **1.52**,
median 2, max 2. The residual correlates **+0.80** with `files_opened` (med 146, p90 260) — a
mid-round symptom, so it is capped, not predicted: every 0.8 manifest gained the ~120-open rule.

**The honest success rate, which is what the +25% is really for.** Counting only dispatched rounds
(≥ 300 s): **1 of the 21 items with timed rows reached DONE from a funded round** (0.7 `D0b`,
pass 1, 2,014 s, after pass 0 failed at 1,675 s). **10 items "DONE" in 0.1–2.2 s** are the harness's
rescue path (`hetero_overnight.py:160-171`, checks already green, no round dispatched), and every
0.6 report row prints `secs=0`. **62% of rounds ran to ≥ 0.9× of their wall, and 76% of all measured
round time (65.3 of 85.7 h) went to items that never reached DONE.** There is no DONE-per-pass rate
to plan with, so the 10 h plan is built on cost, not on a success rate.

**Applied.** All 21 legs are now the model's leg-p90 × 1.25 (`--apply`, idempotent: re-running
writes 0 and the declared/model ratio is 1.00 on every row). Legs total **153,600 s**
(A 71,700 / B 42,300 / C 39,600) — a 2-pass night A is 39.8 h, a 2-pass ALL is **85.3 h, over the
80 h cap**, which is the arithmetic reason the slate is split. Launcher defaults are now
`MAX_ROUNDS=1 ITEM_TIMEOUT=20700`: the biggest row's `harness_need` is **19,800 s**, so 20,700
clears all 21 (verified: 0 blocked, 0 zero-slack). A 10 h window funds **2 items** (2.4–3.6 by the
arithmetic); the slate is **71.6 h typical / 142.1 h at p90** over its lifetime = 9–18 windows.

**Seven defects found in my own output, all fixed, all measured:**
1. **`PHASE_E4b.md` shipped with an EMPTY `SCOPE:`** and with `src/InputHandler.cpp`,
   `src/GameRenderer.cpp`, `src/DrillScorer.cpp`, `src/Game.cpp`, `tests/test_practice_drill.cpp`
   all in `DO_NOT_TOUCH` — every file the item needs. It would have launched and written nothing.
   Found because the estimator priced E4b's scope at 0 bytes.
2. **gate 1b crashed with `AttributeError` and looked like a pass** (empty stdout + rc 0) across
   four `--check` runs; it now re-parses the slice and asserts the count.
3. **gate 6 was fed `${MANIFESTS[@]}`** (the harness flag list, first element `--manifest`) and
   crashed; `|| true` swallowed it. Now `${SLATE[@]}` with a hard HALT.
4. **Unit bug:** gate 6 printed seconds with an `h` suffix ("E2c 7408.00 h").
5. **A false claim of mine:** "MAX_ROUNDS=2 with a 10 h window HALTS the launcher." It does not —
   the harness takes `min(max_rounds, fundable)` and degrades to 1 round, rc=0. `funded_rounds()`
   now prints the rounds a wall actually funds and flags `MAX_ROUNDS=n is NOT funded`.
6. **Hand-added sums again:** I wrote 147,000 s of legs; the measured total is **153,600 s**. The
   same class of error as the earlier 87,600/88,200 slip — every clock number in these docs is now
   printed by a script, not typed.
7. **Two parser bugs that made the corpus look impossible:** `'DONE' in v` over a list of tuples
   (always false → a 0% DONE-rate) and a `secs > 60` row filter that dropped 18 legitimate 0.7
   rows (16/34 kept) and all of 0.6's.

**New gates.** 1b: every manifest has a writable SCOPE that its own DO_NOT_TOUCH does not forbid,
its files exist, and SCOPE/DO_NOT_TOUCH are parsed by `hetero_estimate.parse_file` — one parser, so
a gate and the queue cannot disagree (a `#` note inside SCOPE is a note, not a filename). 6: the
model's plan for the exact slice — hours per item, the wall, the rounds it funds. Both proven in
both directions (a patched manifest with an empty SCOPE halts; a clean slate passes).

**Suite floor unchanged: 867 at `3441873`.** No `src/`, `include/`, `tests/` or `assets/` file was
touched this round; the changes are `.summaries/0.8/*`, `hetero/lib/hetero_estimate.py` and
`hetero/bin/hetero_launch08.sh`.

- 2026-12-07 16:48Z E0a VERIFY: 1/6 postchecks green in 0.1s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E0a VERIFY: 1/6 postchecks green in 0.1s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E0b VERIFY: 1/6 postchecks green in 0.1s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E0b VERIFY: 1/6 postchecks green in 0.1s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E0c VERIFY: 2/6 postchecks green in 0.1s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E0c VERIFY: 2/6 postchecks green in 0.1s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E0d VERIFY: 1/8 postchecks green in 0.1s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E0d VERIFY: 1/8 postchecks green in 0.2s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E1a VERIFY: 1/6 postchecks green in 0.1s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E1a VERIFY: 1/6 postchecks green in 0.1s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E1b VERIFY: 1/6 postchecks green in 0.1s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E1b VERIFY: 1/6 postchecks green in 0.1s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E1c VERIFY: 1/7 postchecks green in 0.1s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E1c VERIFY: 1/7 postchecks green in 0.1s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E1d VERIFY: 1/7 postchecks green in 0.1s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E1d VERIFY: 1/7 postchecks green in 0.1s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E2a VERIFY: 2/6 postchecks green in 0.6s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E2a VERIFY: 2/6 postchecks green in 0.8s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E2b VERIFY: 2/6 postchecks green in 0.2s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E2b VERIFY: 2/6 postchecks green in 0.2s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E2c VERIFY: 2/6 postchecks green in 0.3s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E2c VERIFY: 2/6 postchecks green in 0.5s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E3a VERIFY: 1/6 postchecks green in 0.1s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E3a VERIFY: 1/6 postchecks green in 0.1s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E3b VERIFY: 1/6 postchecks green in 0.1s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E3b VERIFY: 1/6 postchecks green in 0.1s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E3c VERIFY: 1/7 postchecks green in 0.1s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E3c VERIFY: 1/7 postchecks green in 0.1s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E4a VERIFY: 2/7 postchecks green in 1.0s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:48Z E4a VERIFY: 2/7 postchecks green in 1.2s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:49Z E4b VERIFY: 2/6 postchecks green in 0.8s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:49Z E4b VERIFY: 2/6 postchecks green in 0.6s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:49Z E4c VERIFY: 2/6 postchecks green in 0.8s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:49Z E4c VERIFY: 2/6 postchecks green in 0.7s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:49Z E4d VERIFY: 3/6 postchecks green in 1.4s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:49Z E4d VERIFY: 3/6 postchecks green in 1.3s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:49Z E5a VERIFY: 2/7 postchecks green in 0.2s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:49Z E5a VERIFY: 2/7 postchecks green in 0.1s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:49Z E5b VERIFY: 2/6 postchecks green in 1.4s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:49Z E5b VERIFY: 2/6 postchecks green in 1.7s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:49Z E6a VERIFY: 2/7 postchecks green in 0.2s -- REGRESSION in work already committed; a human must look
- 2026-12-07 16:49Z E6a VERIFY: 2/7 postchecks green in 0.1s -- REGRESSION in work already committed; a human must look
- [2026-12-08] **The 0.8 night that ran nothing: 42 FAIL rows in 16 s, and the marker that
  caused it.** All 21 `PHASE_E*.md` were committed carrying `DRIVER: verify` (blame: authored
  IN at 50ab4e0 / f6baeac, NOT written by a `commit_rescue`). The driver honours that marker
  literally (`hetero_phase.py:2376`): measure the postchecks, run ZERO agent legs. So
  `--go ALL` at 2026-12-07 16:48Z dispatched nothing -- 42 rows, 0 legs, 0 commits, 16 s of
  wall clock for a slate funded at 71.6-142.1 h -- and every row printed the harness's only
  vocabulary for a red verify row: "REGRESSION in work already committed". **There was no
  regression.** The postchecks are authored `# RED TODAY`, and this ledger's own gate-4
  control recorded E0a at 1/6 green = UNBUILT on 2026-12-07. Every launch gate called the
  night green because the marker makes a manifest invisible: gate 4 printed "no UNBUILT item
  in the slate", and `live_blocks()` skips verify blocks, so gate 1 measured 0.8's
  READ_BUDGET claims not at all -- deleting the markers moved 0.8 from "85 in landed/verify
  rows" to "408 quoted sizes across 21 live manifests match the tree".
  - **Fix 1**: the 21 marker lines are deleted (one line per manifest; `git diff` = 21 x `-1`,
    verified by `parse_manifest`/`driver_of`, not by grep). `hetero_replay.py --audit` now
    classifies all 21 UNBUILT, relaunch cost 1.0-5.0 h per item, 81.9 h for the slate.
  - **Fix 2 (new gate)**: `hetero_healthcheck.py::_probe_verify_markers_landed` -- a
    `DRIVER: verify` row must be backed by a recorded landing: a DONE verdict, a commit, a
    gated funded round in that slate's own `PHASE_METRICS.jsonl`, OR a commit whose
    `type(scope)` PREFIX names the item (the prefix, never the subject: 345 `chore(...)`
    bookkeeping commits name items in their subject, and matching the subject would certify
    every unlanded item in the repo). Proven BOTH directions: pre-strip it fired on exactly
    the 21 rows; post-strip `[ OK ] verify rows 60 verify row(s), every one backed by a
    DONE / commit / gated round`. It also surfaced three markers the record file alone calls
    lies and the git rule proves honest: `docs(0.5 A8a)` and `feat(0.7 D8a+D8b)` = f5175ce --
    D8a/D8b burned 6.0 h of funded rounds that BOTH scored FAIL (the leg died before the
    audit doc) and landed by hand, so their markers are true and stay.
  - **Fix 3**: `ITEM_TIMEOUT` 20,700 -> 21,600. `hetero_estimate.py --target 0.8` names
    21,600 as the smallest wall with 0 BLOCKED and 0 ZERO-SLACK; at 20,700 E3c funds its
    round with no gate slack -- the 0.7 B4b shape, where the round dies mid-gate, scores
    NO-MEASUREMENT and appends NOTHING to METRICS.jsonl.
  - The other slates' verify rows are the healthy case and cost what the marker promises:
    0.5 on 11-21 ran 27 verify rows at 0.1 s; 0.6 on 11-27 ran 11 rows, 11 DONE, 4 s total.
    **Green verify rows mean landed; red verify rows mean the marker is a lie.** Read that
    pair before trusting any slate, and note that a queue whose whole night is 0.1 s rows is
    measuring, never building.

- 2026-12-08 08:50Z E0a PRE-AUDIT: PARTIAL 1/6 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-08 08:50Z E0a PRE-AUDIT: PARTIAL 1/6 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-08 10:44Z E0a FAIL: tests 867->876, gate True, commit -, 6825.4s, server downtime 5811s (planner 2902s / coder 2909s) -- orchestrator exit 1; acceptance FAIL: read_budget
- 2026-12-08 10:44Z E0b PRE-AUDIT: PARTIAL 1/6 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-08 11:35Z E0b FAIL: tests 876->876, gate True, commit -, 3072.9s, server downtime 650s (planner 190s / coder 460s) -- orchestrator exit 1; acceptance FAIL: scope_respected,scope_complete,read_budget; postcheck failed: bash -c 'ctest --test-dir build -R "Npc:soft:" -E "Bench|Slow" 2>&1 | tail -4 | 
- 2026-12-08 11:35Z E0b PRE-AUDIT: PARTIAL 1/6 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-08 12:06Z E0b FAIL: tests 876->876, gate True, commit -, 1813.4s, server downtime 168s (planner 132s / coder 36s) -- orchestrator exit 1; acceptance FAIL: scope_respected,scope_complete,coder_finished_clean; postcheck failed: bash -c 'grep -q "actionWhenUnavailable" include/BasicStrategy.hpp && e
- 2026-12-08 12:06Z E0c PRE-AUDIT: PARTIAL 2/6 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-08 12:07Z E0c PRE-AUDIT: PARTIAL 2/6 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-08 12:07Z E1a PRE-AUDIT: PARTIAL 1/6 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
