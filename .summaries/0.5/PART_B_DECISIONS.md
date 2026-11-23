# PART B — status and the decision register (2026-11-20)

**What this file is.** Two things the operator needs before launching: **§1 the measured status**
of every Part B item, and **§2 the decisions that are genuinely open**, each with the exact place
to read the evidence. It is the companion to `PART_B_PLAN.md` (the queue and the arithmetic);
nothing here restates the item bodies — the ```` ```step0 ```` blocks in `PHASE_B1..B6.md` are
still the scope.

**How to use §2.** Six decisions need a human. Five are technical and the planner can answer them.
Three are closed and must not be re-opened. Each row names the file and the line range, so you can
read the evidence in one command (§5).

---

## 1. Status of the Part B slate — measured today, not inherited

Suite **614** (floor 508), clean tree. Branch `3.1`. Healthcheck ALL GREEN. Profile md5
`c164cf1498292913162af8e56eacf591`, **2,060,404 bytes** — moved from `7ec36382…`/2,019,702 by a
**manual Tournament-mode playtest** at 2026-11-22 08:31–08:34 local: every new round timestamp
sits in `.tournamentShoes`, and the operator's own `.summaries/0.6/critiques.MD` complains about
tournament stage progression in that same window. Trap 12's false-positive direction — a human
session, not a harness leak. The Simulator gates its writes with the one predicate
`Game::setPersistsProgress(false)` and ships a byte-identical-profile test.

| Item | Feature | Status | Evidence — its **own** postchecks replayed against the working tree, 2026-11-22 |
|---|---|---|---|
| **B1a** | ActionEV pure pricing module | **LANDED** | **4/4 green** (was a NEEDS-REVIEW rescue) |
| **B1b** | Leak Report surface | **LANDED** | **5/5 green** (was a NEEDS-REVIEW rescue) |
| **B2a** | DecisionFork pure module | **LANDED** | **6/6 green** |
| **B2b** | `AppMode::ReplayFork` | **LANDED** | **4/4 green** — landed by **operator triage**, not by a round |
| **B2c** | Two-line strip, markers, study label | **LANDED** | **6/6 green** — it BUILT after this file was written, so the rule-0 control item is now **B4b** |
| **B3** | Determinism harness | **LANDED** | **5/5 green** |
| **B4a** | `BetPolicy` extraction | **LANDED** | **4/4 green** |
| **B4b** | `Simulator` module | **NOT LANDED — the only dispatch left on the slate** | the 2026-11-22 in-flight attempt (187+427+343 lines) **did not compile** (`settled` undeclared at `Simulator.cpp:245`/`:271`; `std::sort` over a **const** vector at `:149`) and was **discarded by operator choice**, preserved at `~/.cache/hetero_phase/halted/B4b-discarded-20261122-160057/`. It was then **repaired and preserved on branch `wip/B4b-simulator`** (`992ffbf`): four real defects fixed — the two compile errors, a driver that **always stood** (measuring a **−12.37 %** edge, now driven by the app's own `BasicStrategy` seam per rule 21), and the non-determinism (**70 operating-system reseeds inside one 2,000-hand run**: the shoe-end check ran only *after* a hand, so the sim dealt into a shoe with 2 cards left and `Deck::handleEmptyDeck()` reshuffled reseeded from the OS RNG at `src/Deck.cpp:139`). After the fix: **0 OS reseeds, two runs of one seed both realise 4.5 %, test #554 bit-for-bit PASSES, #556 and #557 PASS, suite 611/612**. It is **NOT landed**: its own postchecks read **1/6 green on the mainline** (the files are not in the tree; the green one is the suite floor, which asserts nothing about the feature) and **5/6 with the branch's files present** — the 6th check *runs* the cases and **test #555 is red** (trap 32: the old 5th check only *counted* tests and read 5/5 LANDED over a red suite). **The open finding is the operator's, not a coder's:** the chart-driven player realises **+4.5 %** against the test's band of ±0.6 around `BASE_PLAYER_EDGE_PERCENT` (−0.5, documented as "about −0.5 % for basic strategy"); widening the band to fit the measurement would be the lie. The audit classes it **PARTIAL**, so a dispatched round is **seeded**, not blind. **Consequence nobody recorded before:** B4c's Lab surface is landed and green but runs on `simlab::demoSummary()` with **DEMO on screen**, leaving `simlab::fromResult` as the one B4b seam (`src/Simulator` absent, `src/SimLabSurface.cpp:421-424`) — so the Lab has no engine, and 0.6's C2a puts `Simulator.*` in `DO_NOT_TOUCH` |
| **B4c** | Simulation Lab surface | **LANDED** | **6/6 green** (A9 #5 honoured: a MODE) |
| **B5a** | Rename to Practice Tool + chooser | **LANDED** | **6/6 green** |
| **B5b** | `HUDState` mask + `DrillScorer` | **LANDED** | **5/5 green** |
| **B6a** | `Challenge` + manager | **LANDED** | **7/7 green** |
| **B6b** | Challenge screen, feeder, toast | **LANDED** | **7/7 green** — its round scored **FAIL on `read_budget`** at 18:39Z (242,328 tok = **192 %** of the coder window; the coder `git show`'d `IDEAS.md` into `/tmp/ideas_head.md` to read it) while all 7 postchecks were green and 16 files landed |

**12 of 13 landed; B4b is in flight and unfinished.** Every landed item carries `DRIVER: verify`,
so a full run from B1 measures them in ~0.1 s each. B4b is the only dispatch left on the slate
(3.0 h) — and **no item in the slate is class UNBUILT any more**, which has a consequence the
brief must state: the rule-0 honesty control has nothing to control with. `hetero_launch.sh` gate
3/4 derives its control item from the audit and prints **"NO unbuilt item in the slate"** rather
than passing silently; a hard-coded `--item B4b --expect unlanded` now returns **CONTROL FAILED**,
because B4b is 5/5 green. That is the gate working, not a defect — a control aimed at an item that
has moved goes red for the **wrong reason** and proves nothing (this exact failure happened to the
brief's own `--item B2c` control when B2c landed).

**Two things to know about the landed four.** B1a and B1b are **NEEDS-REVIEW rescues** — the round
scored FAIL while every postcheck was green (the checker, not the work; see `PHASE_LEDGER.md`
A1a/A1b). B2b landed **by hand**, not by a round. All four are green under their own postchecks,
which is the standard that matters.

## 2. The six decisions that need YOU

**STATUS 2026-11-20: five are ANSWERED and wired into the manifests.** The operator accepted
the recommendations, each answer is now written into its item's `OPEN_DECISIONS` line as
`ANSWERED by the operator (2026-11-20)`, and each has a **new POSTCHECK that goes red if the
round does not honour it**:

| # | Answer | Wired into | The postcheck that enforces it |
|---|---|---|---|
| **#5** | **mode**, appended to `AppMode` | `PHASE_B4.md` B4c | `grep -q "Simulation" include/Game.hpp` — the Lab is a mode, not a panel |
| **#10** | **state** inside the tool | `PHASE_B5.md` B5a | `AppMode` enumerator count **must stay 15** (measured at `be6c369`) — B5 adds no enumerator |
| **#7** | **no payout**, cosmetic-only | `PHASE_B6.md` B6a | `test -f` the challenge module, **then** `! grep -qiE "payout\|reward\|currency\|coins"` — the `test -f` comes first so a missing file cannot pass by grep-error inversion |
| **#8** | **yes, tagged** | `PHASE_B6.md` B6a | recorded; enforced by B6a's existing tagged-record milestones |
| **#9** | **one active**, no picker | `PHASE_B6.md` B6a + B6b | `! grep -rniE "ChallengePicker\|chooseChallenge\|selectChallenge" src include` |

### D7 — OPEN (2026-11-23): the edge the Simulation Lab shows a player is 5.4σ from the edge the app documents

**Measured, 100,000 seeded hands of Flat(10), seed `0xB4B00001`, on the `wip/B4b-simulator`
worktree.** Edge **+1.36971 %** of action staked (net 15,580 on 1,137,470 staked). σ derived from
the run's own convergence increments = **1.104 units/hand** — the textbook flat-stake blackjack
figure is ~1.15, so the derivation is sound. SE = **0.349 %**, so a 3σ band is **±1.05 %**, which
is exactly the "about ±1 %" resolution you asked for.

The app documents `Constants::BASE_PLAYER_EDGE_PERCENT = -0.5` ("about −0.5 % for basic strategy"),
and the app's own rule set — 6 decks, **H17**, 3:2, DAS, resplit aces and tens, late surrender —
prices out at about **−0.45 %** for perfect basic strategy. The run sits **5.4σ above** that.
5.4σ is not a fluctuation.

**What was ruled out, by measurement, not by reading.** The accounting is clean: the seat-bankroll
delta and the app's own per-hand settlement agree to **diff = 0 on every one of 3,888 shoes**. The
chart is correct: hard rows 8–17, soft rows A2–A9, surrender gated by the live rules, 15 vs 10/A and
16 vs 9/10/A — and a 4.37 % surrender rate is *correct* basic strategy, not a bug. `doubleDown()`
does `setBet(initialBet * 2)`; split hands inherit the bet; `placeBet` only checks affordability
and settlement applies the net, so surrender/lose/push all book correctly. A per-bucket
decomposition at 200,000 hands gives **textbook EV in every bucket** (BJ win 1.5000, win 1.0000,
push 0.0000, surrender −0.5000, loss −1.0000), so the whole edge lives in the **outcome shares**:

| bucket | share % | EV/unit | contribution % |
|---|---|---|---|
| BJ win | 4.387 | +1.5000 | **+5.96** |
| win by dealerBust | 24.415 | +1.0000 | **+25.51** |
| win by total | 14.849 | +1.0000 | **+15.35** |
| push | 7.922 | 0.0000 | 0.00 |
| surrender | 4.366 | −0.5000 | **−1.98** |
| lose by playerBust | 13.143 | −1.0000 | **−11.89** |
| lose by dealer total | 30.919 | −1.0000 | **−31.53** |
| **SUM** | 100.000 | | **+1.41** |

Two shares are the outliers against theory: **player bust 13.14 %** (theory ~16.5 %) and **dealer
bust 25.55 %** (theory ~28.4 %). Both are low, and both point the *player-negative* direction, so
neither explains a positive edge — which is the honest state of this investigation: the discrepancy
is real, reproducible, and **not yet localised to a mechanism**.

**Why this is yours.** `BASE_PLAYER_EDGE_PERCENT` is a number the Simulation Lab **shows a player**.
Per the standing rule, words the app shows a player are the operator's, never the model's. The two
candidate answers — "the constant is wrong, the game really is player-favourable" vs "the game is
wrong, the constant is right" — are a game-balance decision, and picking one silently is exactly
what the harness exists to prevent.

**What the harness does in the meantime (no side taken).** `tests/test_simulator.cpp`'s convergence
case **pins the measured +1.36971 %** with the derived 3σ band, so the behaviour cannot drift
unremarked, and **asserts the disagreement as a CHECK**: if someone closes the gap, that assertion
goes red with a message naming the stale pin. The 1,000,000-hand case (SE 0.115 %, ~26 min at the
measured 612 hands/s) is tagged `[Bench]` and stays **out of the gate** by your call — it is the
observation case for watching the Lab work, and it is the instrument that resolves this to 0.1 %.


**B2c's wording: FILLED by the operator (2026-11-20).** `PHASE_B2.md:172` now carries:

```
STUDY_LABEL   = "STUDY - reveals the dealer's hole card"
DRIFT_CAVEAT  = "Exact for this hand. After it the shoe drifts, so the second line is a what-if, not a fate."
```

**The label is not new text — B2b already ships it**, hard-coded at `src/Game.cpp:155` and
`:1177`, exposed by `Game::replayForkStudyLabelForTest()` and locked ASCII-safe by
`tests/test_replay_fork_mode.cpp:129`. It is set in **both** ctors (full and headless) precisely
so a headless test can assert it. And **`src/Game.cpp` is on B2c's `DO_NOT_TOUCH` list** — B2c
owns `GameRenderer.cpp`, `ReplayView.cpp` and `ReplayLayout.hpp`. So the manifest now instructs
B2c to **render that string, not reword it**, and the token was verified to **byte-match** the
shipped literal. Changing the wording later means widening B2c's scope to `Game.cpp` — a real
trade, not a free edit.

**The caveat is genuinely new.** Every `drift` hit in `src/`, `include/`, `tests/`, `tools/` is an
unrelated code comment about things not drifting apart, so no such string exists. It lands in the
drawing data (`GameRenderer.cpp` / `ReplayView.cpp`, both in scope) — **not a tooltip**, per
B2c's `FIRST_RED_TEST`.

Verified on the filled strings: label byte-matches the shipped literal, **both pure ASCII**, no
em-dash / curly quote / typographic arrow (U13 — a multi-byte literal reaching `sf::Text` renders
as tofu), and **0 `FILL ME` tokens remain** in any manifest.

`hetero_healthcheck.py` scans every manifest for the token, and `hetero_phase.py` runs the
healthcheck in **every item's preflight** — so an unfilled token is a launch gate AND a per-item
gate at once. It fails **closed**: an unfilled honesty label blocks the whole slate rather than
letting a model write the sentence that tells a player the fork revealed the dealer's hole card.
**With the tokens filled, the gate is ALL GREEN (exit 0).**

Two false-gates surfaced while filling these, both fixed and controlled:

**The gate blocked on the record of its own fix.** The probe globbed `PHASE_*.md`, which matches
`PHASE_LEDGER.md` — append-only prose. The ledger entry recording the fill quoted the token, so
the launch printed ALL GREEN, the entry was appended, and the next healthcheck printed BLOCKED
naming `PHASE_LEDGER.md:25`. The probe now skips the ledger by name and skips `- ` / `# ` prose
lines. Selftest control (v2) asserts **both** halves: a tree whose only token sits in a ledger
entry is GREEN, and that same tree plus a manifest assignment is RED — because a filter that only
ever relaxes is how this gate quietly stops existing.

**B2c's drawing postcheck was case-sensitive.** `grep -q "study"` over `GameRenderer.cpp` /
`ReplayView.cpp`, while the shipped label is **uppercase** `STUDY - reveals…` and the operator's
caveat contains no "study" at all. B2c would have scored **FAIL on a feature that rendered the
label correctly** — the B1a/B1b NEEDS-REVIEW mode, caught by reading the postcheck against the
filled strings before launch. It is now `grep -qi`, and the manifest tells the coder to name the
label in a lowercase comment at the draw site. Verified **not vacuous**: the grep exits **1 at
baseline**, so it goes green only when B2c adds the label.

Each is a fork in the design. `NEXT_STEPS.md` §A9 is explicit: *"each one is a fork in the design,
and answering it mid-commit is how a feature lands half-built. Answer in the round's opening
report, not during it."* A headless coder asked mid-code picks **option 1 by default** — that is
how B2b's cap got coin-flipped (`CODER_RULES` rule 10).

| # | The question | Gates | The options | My read |
|---|---|---|---|---|
| **#5** | Is the Simulation Lab a **mode** or a **dashboard panel**? | **B4c** | mode / panel | **Mode.** The project's rule is that a thing with its own state machine owns a mode. A panel is cheaper. |
| **#10** | Is the Practice Tool's counting branch a **state inside the tool** or a **new `AppMode`**? | **B5a, B5b** | state / new mode | **State** — it keeps the menu row's identity stable and the branch shares the tool's machine. This one cuts against the mode rule; it is the closest call on the list. |
| **#7** | Do challenges **pay out**? | **B6a** | cosmetic-only / economy | **Cosmetic-only for v1.** Paying out drags an economy into scope. |
| **#8** | Do constraint shoes **feed the career aggregates and the Progress tab**? | **B6a** | yes, tagged / no | **Yes, tagged.** Hiding them makes career history silently incomplete; the tag keeps the charts honest. The alternative needs a filter on every chart. |
| **#9** | **How many challenges are active at once, and where is one chosen?** | **B6a** decides → **B6b** places | one (a rule) / choose-of-three (a screen) | **One.** A choice of three is a whole extra screen inside a medium round. |
| **B2c** | The **exact wording** of the study label and the card-drift caveat, on screen | **B2c** | your words | **Yours.** Product voice, and an honesty label: a fork reveals the dealer's hole card, and drift on long forks is realistic — *"say so, or players read the second line as fate."* |

## 3. The five the planner can answer — technical, not product

These are recorded in the round's `RESULT.md` opening report, before code. They are not value
judgements; they are measurements and naming. Leave them alone and the planner answers them,
which is fine. **Two are worth pre-seeding** because they set numbers that end up on screen.

| Item | What it must record | Where | Pre-seed? |
|---|---|---|---|
| **B3** | what the harness does when a test crosses a shoe boundary and does not re-seed | `PHASE_B3.md:54` | **already answered** in the manifest: *"fail loudly, by name — a silent re-seed hides the defect this round exists to retire"* |
| **B4a** | the policy identity list; the **exact clamp order** (min, max, bankroll) | `PHASE_B4.md:60` | **yes** — *"the order changes the answer at the boundaries"*, so this sets the numbers the Lab prints |
| **B4b** | the convergence band and the seed that pins it; the progress-poll chunk size; the real-time estimate's hands/hour assumptions | `PHASE_B4.md:104` | **yes** — the band and the seed are what make the convergence plot reproducible |
| **B5b** | the return value for an undefined correlation; the mask's group names | `PHASE_B5.md:102` | no |
| **B2c** | the strip's layout in **world units**, never window pixels (A3's coordinate-basis rule) | `PHASE_B2.md:172` | no — the rule is already binding and the render test enforces it |

## 4. Closed — do not re-open these

| # | Status | Where |
|---|---|---|
| **#11** chart click | **MOOT, not answered** — shelved with #6. Keep the *finding*: a top-chart point is a recorded `ShoeRecord`, a bottom-chart point is a round **in play**. Any future chart with a click starts there. | `_open-decisions.md:56-65` |
| **#12** six tutorial hands or twelve | **DEFERRED** with the postponed #10. Three manifests say *"Do NOT answer #12."* | `_open-decisions.md:66-67` |
| **#6** is a ghost a race or a study | **SUPERSEDED** by #4. The live ghost was rejected outright. | `_open-decisions.md:42-46` |
| **#1 #2 #3 #4 #13** | **ANSWERED** — slate order, shoe codes leave by copy-paste, the code format, the Daily comparison as two replays, and the friend's line as the `ShoeRecord` on the clipboard. | `_open-decisions.md:14-39, 68-104` |
| **#4b / A7** the Progress tab | **Settled.** The tab stays exactly as it is; **shelving is not licence to delete shipped UI.** | `NEXT_STEPS.md` §A7 |

**Closed by the operator on 2026-11-22 (harness window), with the command that shows the evidence:**

| Decision | ANSWERED | The command that shows it |
|---|---|---|
| **B4b relaunch funding** | **ANSWERED: launch with gate slack, do not shorten the leg.** The default `--item-timeout 12600` funds B4b's round with **slack 0 s** (`5400+5400+900 = 11,700` = the whole wall), so the gate runs into the queue's kill and the round scores NO-MEASUREMENT. Launch at **16,200** (3,600 s slack). Lowering `TIMEOUT` to buy slack is **rejected**: a 5,400 s leg is what an L module round needs. | `python3 hetero_overnight.py --manifest .summaries/0.5/PHASE_B4.md --dry-run` prints `WILL RUN WITH NO GATE SLACK … Raise --item-timeout to at least 13,500s`; the same command at `--item-timeout 16200` prints no such line. Selftest control (pp) locks both halves. |
| **Split B6b into two parts?** | **NO — B6b is LANDED** (7/7 postchecks green, rescued at `7b32cd7`); splitting landed work would create verify rows for a done item. The **shape** is the thing worth splitting, and it is now a rule: **one item = one module**, and the B6b shape is *module → wiring → surface+docs*, each with its own red-first test. Recorded as `PHASE_A.md` **Round size rule 15**, binding on every future item. | `python3 hetero_replay.py --part-b --item B6b --expect landed` → LANDED. `grep -n 'Round size rule' -A 4 .summaries/0.5/PHASE_A.md` and rule 15. |
| **What caused B6b's 242,328-token read?** | **Measured, not guessed:** 29 files read **whole** = 238,334 tok (98 % of the read); the `/tmp` copy of `IDEAS.md` = 75,928 tok (31 %) on a document already read; four `visual_check` peers read whole = 23,340 tok (10 %). Three fixes shipped: the **`whole_file_reads`** acceptance check, **`CODER_RULES` rule 11** (a copy is a second read), and **`tools/visual_check/_TEMPLATE.py`** (1,589 tok, replacing 23,340). | `python3 -` over the stored `METRICS.jsonl` record for the 18:39Z round: `reads.opened` per file vs each file's char count. |

## 5. How to read the evidence — one command each

`IDEAS.md` is **33.7k tokens whole and must never be opened whole** (`PHASE_B.md`'s file table).
Every range below is a safe read.

```bash
cd ~/Documents/Quantum2

# ---- #5  Simulation Lab: mode vs panel  -> gates B4c ----
sed -n '40,41p'    .summaries/0.5/ideas/_open-decisions.md
sed -n '227,323p'  .summaries/0.4/IDEAS.md          # idea #2, the Lab's own entry
sed -n '116,165p'  .summaries/0.5/PHASE_B4.md       # B4c's step0 block

# ---- #10  Practice Tool: state vs new AppMode  -> gates B5a/B5b ----
sed -n '53,55p'    .summaries/0.5/ideas/_open-decisions.md
sed -n '1125,1274p' .summaries/0.4/IDEAS.md         # idea #8
sed -n '21,64p'    .summaries/0.5/PHASE_B5.md       # B5a's block
sed -n '67,111p'   .summaries/0.5/PHASE_B5.md       # B5b's block

# ---- #7 #8 #9  Challenges  -> gates B6a/B6b ----
sed -n '47,52p'    .summaries/0.5/ideas/_open-decisions.md
sed -n '935,1124p' .summaries/0.4/IDEAS.md          # idea #7
sed -n '34,83p'    .summaries/0.5/PHASE_B6.md       # B6a's block
sed -n '86,141p'   .summaries/0.5/PHASE_B6.md       # B6b's block

# ---- B2c  the study-label wording (product voice + honesty label) ----
sed -n '553,562p'  .summaries/0.5/NEXT_STEPS.md     # "Label it study (rule 8)"
sed -n '134,180p'  .summaries/0.5/PHASE_B2.md       # B2c's block

# ---- the rule that decides mode-vs-panel ----
sed -n '9,60p'     .summaries/0.5/ideas/_rules.md   # the rules start at line 9
sed -n '556,562p'  .summaries/0.5/NEXT_STEPS.md     # "a mode owns its state machine"

# ---- the technical ones in §3 ----
sed -n '21,63p'    .summaries/0.5/PHASE_B3.md
sed -n '25,68p'    .summaries/0.5/PHASE_B4.md       # B4a
sed -n '71,113p'   .summaries/0.5/PHASE_B4.md       # B4b
```

## 6. What I do with your answers

For each decision you answer, I write it into that item's `OPEN_DECISIONS` line as
**`ANSWERED by the operator (2026-11-20): <the answer and the reason>`**, so:

1. the planner records it in `RESULT.md` **before** code, per §A9;
2. the coder cannot coin-flip it (`CODER_RULES` rule 10);
3. the next fresh context window inherits the decision instead of re-litigating it.

Where the decision is observable, I add a `POSTCHECK` that fails if the answer is not honoured —
e.g. #7 cosmetic-only ⇒ no economy field reaches `Serialization.hpp`; #9 one-active ⇒ no
challenge-picker screen appears in `--print-layout`.

**If you answer nothing,** the queue still runs: the planner answers all of §2 and §3 in each
round's opening report. The risk is not that a decision goes unmade — it is that a load-bearing
one gets made by a model that defaults to option 1, which is the documented B2b failure.

## 7. Ready to run

**The operator edit is DONE (2026-11-20):** both tokens in `PHASE_B2.md:172` are filled, the
placeholder probe reports **0 hits**, and `./hetero_healthcheck.py` prints **ALL GREEN (exit 0)**.
Nothing stands between this tree and a launch.

To change the wording later, edit the two quoted strings on that line. They become C++ literals
rendered by `sf::Text`, so **ASCII only** — no em-dash, no curly quote, no typographic arrow
(U13 renders a multi-byte literal as tofu) — keep them short, and note that `STUDY_LABEL` must
keep byte-matching `src/Game.cpp:155`/`:1177` unless you widen B2c's scope. Leaving a `FILL ME`
token in any `PHASE_*.md` re-arms the blocker and stops the launch.

The gate, then the launch:

```bash
./hetero_healthcheck.py        # must print ALL GREEN -- the placeholder probe is the gate
./hetero_selftest.py           # ALL CONTROLS PASS
git status --porcelain         # EMPTY; the queue's preflight demands a clean tree

systemd-inhibit --what=idle:sleep --who=hetero-overnight --why="Part B full slate" \
  python3 hetero_overnight.py \
    --manifest .summaries/0.5/PHASE_B1.md --manifest .summaries/0.5/PHASE_B2.md \
    --manifest .summaries/0.5/PHASE_B3.md --manifest .summaries/0.5/PHASE_B4.md \
    --manifest .summaries/0.5/PHASE_B5.md --manifest .summaries/0.5/PHASE_B6.md \
    --cascade --retry-passes 1 --xvfb \
    --item-timeout 12600 --total-budget 43200 --yes \
    > /tmp/overnight.out 2>&1 &
```

**What the queue will do, in order:** measure B1a/B1b/B2a/B2b in seconds (`DRIVER: verify`),
then run B2c → B3 → B4a → B4b → B4c → B5a → B5b → B6a → B6b. Expected ≈ 36,300 s; budget
43,200 s leaves ~1.7 halts of headroom. `--total-budget` is a **dispatch gate, not a clock** —
it never interrupts a running item, so the night can overrun by up to one `--item-timeout`.

**If you would rather not fill the wording yet:** the placeholder blocks *every* item, by
design. To run the unblocked prefix now, delete the two tokens (which hands the wording to the
planner — not recommended for an honesty label), or launch only the manifests with no token:

```bash
# B3, B4a, B4b carry no operator token and no open product decision.
# No --from: B4a is B4's FIRST item, and --from/--only name an ITEM, which is
# ambiguous across several manifests -- the queue rejects that combination.
systemd-inhibit --what=idle:sleep --who=hetero-overnight --why="Part B prefix" \
  python3 hetero_overnight.py \
    --manifest .summaries/0.5/PHASE_B3.md \
    --manifest .summaries/0.5/PHASE_B4.md \
    --cascade --retry-passes 1 --xvfb \
    --item-timeout 12600 --total-budget 21600 --yes > /tmp/overnight.out 2>&1 &
```

Verified: that exact pair dry-runs clean. Adding `--from B4a` to it exits 1 with
*"--only/--from name an ITEM, which is ambiguous across several manifests. Pass one manifest
with them, or several manifests without."* Use `--from` only with a **single** manifest.

---

## 6. B4b's remaining question — an operator decision, not a coder's

B4b's repaired module is on branch **`wip/B4b-simulator`** (commit `992ffbf`), **not** on the
mainline, and reads **5/6 postchecks with the 6th red**. Measured, from that branch:

- Determinism is fixed. The cause was **70 operating-system reseeds inside one 2,000-hand run**:
  the shoe-end check ran only *after* a hand, so the sim kept dealing into a shoe with 2 cards
  left, the deck emptied, and `Deck::handleEmptyDeck()` reshuffled the unseen cards reseeded from
  the OS RNG (`src/Deck.cpp:139`). `GameState::LastHand` cannot be a pre-hand guard — it is set
  during the deal and cleared at the round reset — so the reserve is read off the deck (25, the
  cut-card position). After: **0 OS reseeds, two runs of one seed both realise 4.5%, test #554
  bit-for-bit PASSES**, #556 and #557 PASS, suite 611/612.
- The driver was **always standing** (`game.stand()`, no chart), which measures **−12.37%**. It now
  plays the app's own `BasicStrategy` seam (rule 21).
- **The open question:** the chart-driven player realises **+4.5%**, against the test's band of
  ±0.6 around `BASE_PLAYER_EDGE_PERCENT` = **−0.5**, documented as "about −0.5% for basic
  strategy". So either the sim's driver is more favourable than the app's own edge model (a
  rules-set the app prices at −0.5% should not pay +4.5%), or the app's edge model is wrong and
  every feature built on it inherits the error. **Widening the band to fit the measurement is the
  lie.** The decision is which of the two the operator wants investigated first, and it belongs in
  a manifest, not in a coder's hands mid-round (rule 10, trap 19).

Not merged, deliberately: merging it lands a module whose own gate is red.

## 7. Phase 0.6 — the launch command

0.6's slate is `.summaries/0.6/PHASE_C*.md`, drafted from `.summaries/0.6/critiques.MD`. Launch
with **`./hetero_launch06.sh`**, not `hetero_launch.sh`: the 0.5 launcher hard-codes the 0.5 slate
and `--item-timeout 12600`, which is B4b's **zero-slack** value (trap 26).

```bash
./hetero_launch06.sh --check    # four gates + the funding dry-run; launches nothing
./hetero_launch06.sh --go       # same gates, then systemd-inhibit + --xvfb at 16200/32400
```

`--check` must print no `WILL RUN WITH NO GATE SLACK` line. Override the clock with
`ITEM_TIMEOUT=… TOTAL_BUDGET=…` if the slate's `TIMEOUT`s say so; `--total-budget` is a dispatch
gate, not a clock (trap 7), so size it to clear the last item.


