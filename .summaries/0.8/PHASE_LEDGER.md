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

