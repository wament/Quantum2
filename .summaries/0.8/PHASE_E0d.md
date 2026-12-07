# PHASE E0d -- a refused action is FELT: the hand shakes 0.5 s and a deny sound plays (operator DECISION 2026-12-07, answer E0b-2; critiques.md:35)

PHASE: E0d. GOAL: when the player asks for an action the game refuses -- a SPLIT at the max hand
count, a DOUBLE the rules disallow -- the seat's hand shakes horizontally for 0.5 s and a sound
plays, so "no" is communicated in the same channel the action was asked in. DEPENDS_ON: E0b (the
same refusal sites; E0b owns the RULE of what the NPCs play after a refusal, this owns the
FEEDBACK of a human refusal). Exemplar: `.summaries/0.7/PHASE_D6c.md` (a UI state with a timer).

THE GROUND TRUTH (measured at `3441873`): the operator's answer to E0b-2 is a feature request --
"if a player tries to split, but is already at the max number of hands, make that hand shake back
and forth for 0.5s, and play a sound to indicate the action is not allowed. If a player tries to
split, but double after split is not allowed, also shake the hand and play a sound." Measured:
(a) every refusal in the engine already goes through ONE choke point,
`Game::logInvalidAction(name, reason)`, called at `src/Game.cpp:1853` (finished), `:1861` (split
ace), `:1867` ("double-after-split is off"), `:1873` (not 2 cards), `:1883` ("cannot afford the
bet") and in `Game::split()` at `src/Game.cpp:1922` (`canSplit()`); (b) the sound system is real
and headless-observable -- `SoundManager::playSound(event)` (`src/SoundManager.cpp:110-140`)
returns false for an UNKNOWN event name and otherwise pushes it to `pendingQueue_` and increments
`totalSounds_` even when muted/unloaded; (c) the event names are
`Constants::Sound::EVENT_CARD/BET/CHIP/BLACKJACK/WIN/LOSE` (`include/Constants.hpp:310-315`) and
the assets on disk are exactly `assets/sounds/{win,card,lose,bet,blackjack,chip}.wav` -- there is
NO deny/invalid asset; (d) nothing shakes: `grep -rniE 'shake|wobble|jitter' src include` returns
only the seat-lane "nudge" comments (`src/GameRenderer.cpp:451-458`, `:734`). Prove it before
writing: `grep -c logInvalidAction src/Game.cpp` (non-zero), `ls assets/sounds`.

HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Read discipline (measured 2026-12-07 from 70 recorded rounds): the strongest single
  driver of a long round is how many files the round keeps opening -- files_opened
  correlates +0.80 with the round-time residual (median 146 opens per round, p90 260;
  coder input median 7.0M tokens, p90 13.4M). Cap yourself near 120 opens, then WRITE:
  reading is not progress, and the round that reads 260 files is the round that times out.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" -E "Bench|Slow" 2>&1 | tail -4 |
  grep -q "100% tests passed"`. Never count tests as the gate.
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable).
- APPEND, never INSERT: `AppMode`, `RoundState`, `MenuOption`, `Tab` keep their bytes;
  `SoundManager::Settings` and its save schema keep theirs (a new event name is additive in
  `knownEvents()`).
- THE SHAKE IS A DRAW OFFSET, NOT GEOMETRY: it MUST NOT mutate `Hand`, the fan rects,
  `totalPillRect` or any layout function -- E2a/E2b/E3a assert those numbers. The offset is 0 at
  rest and returns to exactly 0 when the timer expires (assert it; a residue is a permanent
  layout shift).
- ONE ENGINE, ONE RNG: headless `Game(true)`, `Deck::shuffleWithSeed`, `test_support::IsolatedHome`.
  The sound assertion is `pendingQueue_`/`totalSounds_` (no audio device, no display).
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 867` (the
  harness's number at `3441873`). The floor is a FLOOR, not the feature gate.

```step0
ORDER: 17
ITEM: E0d
TITLE: refused-action feedback -- 0.5 s hand shake + a deny sound, from the engine's one refusal choke point
GOAL: add a per-seat `ActionFeedback` (shake timer + reason) that the engine arms at the refusal
  choke point and the renderer reads as a draw-time x-offset, plus a deny sound event that plays
  through the existing `SoundManager`. Both are assertable with NO window: the timer's state and
  the sound's `pendingQueue_`.
SCOPE:
  - include/ActionFeedback.hpp
  - src/Game.cpp
  - src/GameRenderer.cpp
  - src/SoundManager.cpp
  - include/SoundManager.hpp
  - include/Constants.hpp
  - assets/sounds/ (one new .wav, written by a checked-in generator script)
  - tools/ (the generator script; stdlib only, no external deps)
  - tests/test_action_feedback.cpp
  - CMakeLists.txt
  - .summaries/0.8/RESULT_E0d.md
DO_NOT_TOUCH:
  - src/Hand.cpp
  - include/Hand.hpp
  - include/Game.hpp
  - include/PresentationLayout.hpp
  - src/InputHandler.cpp
  - src/HandEvaluator.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - RESULT.md
  - any METRICS.jsonl
  - build/
TIMEOUT: 8700  # model leg-p90 x1.25 (70 recorded rounds; was 3600) -- small-medium: one state struct, one choke-point hook, one draw offset, one event
READ_BUDGET: src/Game.cpp BY RANGE ONLY (30,866 tok -- NEVER open whole): lines 1840-1940
  (~4,000 B ~1,000 tok, doubleDown + split refusals), lines 2440-2500 (the NPC fall-through, for
  context only). src/SoundManager.cpp WHOLE (1,421 tok). include/SoundManager.hpp WHOLE (945).
  include/Constants.hpp BY RANGE (4,181): lines 14-50 (GameTiming) and 300-340 (the Sound names,
  GameConfig). include/Player.hpp WHOLE (1,759). src/GameRenderer.cpp BY RANGE ONLY (29,725):
  lines 690-760 (~2,800 B ~700 tok, the seat's fan + label block), lines 350-390 (the shared
  table draw + sound settings). tests/test_sound_manager.cpp WHOLE (1,660) -- the queue-assertion
  style to copy. tests/test_support.hpp WHOLE (3,050). CMakeLists.txt BY RANGE: lines 220-285.
  Estimated read 11,800 tok. NEVER open include/Game.hpp (18,845), include/nlohmann/json.hpp
  (~230,000), src/StrategyTrainer.cpp (20,040), .summaries/0.4/CONTEXT.md, any METRICS.jsonl.
FIRST_RED_TEST: tests/test_action_feedback.cpp, red first, tagged `Feedback:deny:`. Assert: (a) a
  HUMAN split request at `Constants::MAX_SPLIT_HANDS` arms a shake on THAT seat's hand and plays
  exactly one deny sound, and the split does not happen; (b) a DOUBLE refused because
  `doublesAfterSplitAllowed == false` arms the same shake + sound (the operator named this case);
  (c) the shake lasts 0.5 s of game time and its offset is 0 before, at frame 0, and after
  expiry -- never a permanent offset; (d) the offset is bounded (state the amplitude in world
  units) and never moves a label out of its seat lane; (e) a SUCCEEDED action plays NO deny sound
  (the deny cue means deny); (f) `playSound` is called with a name that is in `knownEvents()` (an
  unregistered name returns false and is silent -- that is the bug shape to avoid). Print the
  refusal transcript (name + reason + queued event) into the report.

MILESTONES:
  - 1. The `Feedback:deny:` cases went RED first (the tag matches zero tests today) and are GREEN
    after, with the red transcript quoted.
  - 2. The arming happens at the refusal choke point, so EVERY refused human action is covered by
    one hook -- list in the report each `logInvalidAction` call site and whether it arms the shake
    (the operator asked for split-at-max and DAS-off; say what the rest do).
  - 3. The renderer reads the offset only; `git diff -- src/Hand.cpp include/Hand.hpp
    include/PresentationLayout.hpp` is EMPTY.
  - 4. The new .wav is generated by the checked-in script (re-running it reproduces the file), is
    under 200 KB, and `SoundManager` loads it through the existing path; print
    `ls -l assets/sounds` before/after in the report.
  - 5. POSTCHECK 1/2/6 grep include/ActionFeedback.hpp, include/Constants.hpp and
    src/GameRenderer.cpp for tokens: do not write those tokens in comments in those files.
OPEN_DECISIONS: The operator's answer (2026-12-07) is the FEATURE; these details are his. Record
  each with the state of play, do not invent: (D1) does the shake apply to the HUMAN seat only, or
  to an NPC seat whose action the engine refused (an NPC refusal is not the player's action);
  (D2) the sound: generate a new short `deny` event (a new asset + a generator script), or reuse
  an existing one (`EVENT_CHIP` / `EVENT_LOSE`) -- a reuse is a one-line change, a new asset is a
  file in the repo; (D3) the shake's shape: amplitude in world units, cycles in 0.5 s, decaying or
  constant, horizontal (his words: "back and forth") -- state the numbers used; (D4) the scope of
  the rule: he named two refusals -- does EVERY refused human action (hit on a finished hand,
  surrender when off, double at 0 chips) shake, or only the two named; (D5) does the 0.5 s scale
  with game speed (Hyper/Gamer) -- fixed is feedback, scaled is pacing; (D6) does a mouse click on
  a disabled control shake, or only the key path (the drill's buttons are E4b/E4d's surface).
POSTCHECK:
  # RED TODAY: no ActionFeedback header exists
  - bash -c 'test -f include/ActionFeedback.hpp && grep -q "shake" include/ActionFeedback.hpp && echo "the shake is a named state"'
  # RED TODAY: no deny event name is registered
  - bash -c 'grep -q "EVENT_DENY" include/Constants.hpp && echo "the deny cue has a registered event name"'
  # RED TODAY: no deny asset on disk
  - bash -c 'test -f assets/sounds/deny.wav && echo "the deny sound ships in the repo"'
  # RED TODAY: the refusal path arms nothing
  - bash -c 'grep -q "actionFeedback" src/Game.cpp && echo "the refusal choke point arms the feedback"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Feedback:deny:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the shake+sound cases are GREEN, not merely registered"'
  # RED TODAY: nothing in the renderer reads the offset
  - bash -c 'grep -q "shakeOffset" src/GameRenderer.cpp && echo "the renderer reads the offset"'
  # RED TODAY: RESULT.md carries no FEEDBACK-DENY: line
  - bash -c 'grep -q "^FEEDBACK-DENY:" RESULT.md && echo "the shake/sound contract is on the record"'
  # FLOOR, NOT THE FEATURE GATE: it counts tests and is green at baseline by design (trap 32)
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 867 at 3441873)"; test "$n" -ge 867'
DONE_WHEN: A refused split at max hands and a refused double-after-split each shake the seat's
  hand for 0.5 s and play one registered sound; the offset is 0 at rest and after expiry; no
  layout file moved; the sound is asserted headless through `SoundManager`; every refusal site is
  listed in the report with its behaviour; suite >= floor. Write `.summaries/0.8/RESULT_E0d.md` --
  the harness folds it into root RESULT.md after the leg and BEFORE the postchecks. Do NOT rewrite
  root RESULT.md.
COMMIT: feat(E0d): a refused action shakes the hand for 0.5s and plays a deny sound
DRIVER: verify
```


---

OPERATOR DECISION (2026-12-07, ROUND 2) -- GROUP 6 is ANSWERED; every call in this item's
`OPEN_DECISIONS` above is now CLOSED. Record these as the calls, do not re-ask them.
- **Q1: "only human."** The shake fires for the HUMAN seat's refused action, never for an NPC's
  (an NPC refusal is not the player's action).
- **Q2: yes -- a NEW `assets/sounds/deny.wav`**, generated by the checked-in stdlib-only script.
  Do NOT reuse `chip.wav` / `lose.wav` (one cue, one meaning).
- **Q3: yes** -- ±4 world units, 3 cycles in 0.5 s, decaying, horizontal.
- **Q4: yes -- EVERY refused human action** at the `logInvalidAction` choke point arms the shake,
  not only the two named in E0b-2: hit on a finished hand, double on a split ace, double with < 2
  cards, "cannot afford the bet", and both split refusals. The report's table of call sites
  (`src/Game.cpp:1853, 1861, 1867, 1873, 1883`, `Game::split()` `:1922`) must be COMPLETE, each
  row saying arming / not arming and why.
- **Q5: yes -- 0.5 s is FIXED at every speed tier**, Hyper/Gamer included: feedback, not pacing
  (assert at the fast tiers, where `GameTiming::animationDisabled` strips the card effects).
- **Q6: yes -- a mouse click on a disabled control shakes too**; the cue is about the refusal, not
  the device. Key and click paths are both asserted.
RUBRIC (the shape is pinned, so assert numbers, not a proposal): amplitude ±4 world units, 3
cycles, decay, 0.5 s, fixed across tiers, human seat only, key AND click, all refusal sites at the
choke point. The offset is 0 at rest and after expiry.

