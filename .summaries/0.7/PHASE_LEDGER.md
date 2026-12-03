# PHASE LEDGER 0.7 -- append-only PROSE. Not a manifest: `hetero_healthcheck.py` knows this name
# (`PHASE_LEDGER_FILE`) and skips it as a manifest, so nothing here is parsed as a step0 block.
# Operator decisions and the reasoning that does not fit a manifest go here, appended, never edited.

- [2026-11-28] **OPERATOR DECISION -- D9a (full data reset) is DROPPED from 0.7.** The reset will be
  done BY HAND, not by a coder round, so the slate ends at **D8b: 16 items, ORDER 1..16**. The
  authored manifest is preserved at `.summaries/0.7/PARKED_D9a.md`; the `PARKED_` prefix keeps it
  out of the launcher's `PHASE_D*.md` glob, so `hetero_launch07.sh` cannot pick it up.
  `critiques.md:34` stays as the source of the request. Consequences, all re-measured:
  - Phase A = items 1-9 (D0a D1a D1b D2a D2b D3a D3b D4a D5a); phase B = items 10-16
    (D6a D6b D7a D7b D7c D8a D8b). The launcher's `:0:9` / `:9` slices need no change.
  - The 16 legs sum to 70,800 s = 19.7 h; 2 passes = 39.3 h. `funding_warnings()` re-scanned over
    every wall 11,700-29,700 in 900 s steps: **13,500 stays slack-clean for all 16 rows**
    (phase A 9 x 2 x 13,500 = 243,000 s = 67.5 h inside the 72 h cap; phase B 7 x 2 x 13,500 =
    189,000 s = 52.5 h; all 16 in one night = 432,000 s = 120 h, which the cap cuts mid-slate).
    **12,600 is still ZERO-slack** on 9 of the 16 (the 3,600 and 5,400 legs cost the whole
    11,700 s wall) -- gate 4 halts on it, exactly trap 26. The wall did NOT move when D9a left.
  - D8b's `DEPENDS_ON` list is unaffected (it never named D9a); D9a was the only item that
    depended on D1a, D1b, D2b and D8b, so dropping it removes a consumer, not a producer.
  - The `RESET-SCOPE:` verdict line is retired from the index's list.

## THE HAND RESET -- the recipe D9a would have automated (measured 2026-11-28; NOT run)

**UPDATE 2026-11-28, from the D2c answer: this is now TWO files, not one.** The operator chose a
durable Lab run history behind an opt-in toggle (default OFF). Because the Lab's write gate stays
false, that history CANNOT live in `player_profile.json` -- it is a sibling file written by its own
resolver. So a "full data reset" must archive and clear BOTH:
`~/.local/share/blackjack/saves/player_profile.json` AND the Lab history file D2c creates
(proposed `~/.local/share/blackjack/saves/simlab_history.json`). The commands below archive the
whole `saves/` directory, so they already cover both -- verify with `ls` after D2c lands.

**The one file.** `$HOME/.local/share/blackjack/saves/player_profile.json` -- 1,936,532 B on
2026-11-28. One `$HOME` logic resolves it: `getSavePath()` at `src/Player.cpp:14-26`, exposed as
`Player::savePath()`. It calls `fs::create_directories` on every resolve, and
`PlayerProfile::load` (`src/PlayerProfile.cpp:161-168`) on a missing file logs "No saved profile
found ... Starting fresh." and returns a default profile, so the app rebuilds the directory and the
file on the next launch (`src/Player.cpp:41-57`): bankroll re-seeds to
`GameConfig::STARTING_BANKROLL` = 10000 (`include/Constants.hpp:329`) and
`profile.name` stays empty so the name prompt fires on the next launch. There is **no in-game reset
path** -- `grep -niE 'reset|archive|clearAll' src/PlayerProfile.cpp include/PlayerProfile.hpp` is
empty -- which is exactly why this is a hand job.

**Rule 1, non-negotiable: quit the game first.** `Player::saveProfile()` (`src/Player.cpp:85-98`)
writes the whole profile on every commit, so a reset done while the game runs is silently
overwritten by the running session. Check with `pgrep -x Blackjack2` -- the game binary is
`build/Blackjack2` (capital B), and the pattern must be EXACT: the test binary is `Blackjack2Tests`,
so a loose `pgrep -f blackjack2` misses the game (case) and matches a running test suite (suffix),
which is a check that lies at exactly the wrong moment. Empty output = nothing is holding the file.

**Rule 2: archive before deleting, and keep the archive OUT of the repo.** The tree is git-tracked
and the profile is personal data at ~1.9 MB. Follow the convention already on disk
(`~/.local/share/blackjack/pre-t1-backup/player_profile.pre-t1-2026-11-12.json.bak`):

```bash
pgrep -x Blackjack2 || echo "no game running -- safe"
mkdir -p ~/.local/share/blackjack/pre-0.7-reset-backup
cp -a ~/.local/share/blackjack/saves/player_profile.json \
      ~/.local/share/blackjack/pre-0.7-reset-backup/player_profile.pre-0.7-$(date -u +%Y-%m-%d).json.bak
```

**Option 1 -- the full wipe (what "full data reset" means).**

```bash
rm ~/.local/share/blackjack/saves/player_profile.json
```

Launch: fresh profile, the name prompt, starting bankroll 10000, and every graph and statistic
empty. The archive is the only undo: `cp -a` the `.bak` back over the path to restore.

**Option 2 -- keep the settings, clear only what the graphs read.** The profile has 30 top-level
keys (measured from the real file). Settings worth keeping: `name`, `gameRules`,
`preferredCountingStyle`, `preferredMusicVolume`, `preferredMuted`, `preferredPlayerCount`,
`preferredSoundVolume`, `preferredSpeed`. The data the graphs, the dashboard and the leak ledger
read: `longHistory`, `currentHistory`, `rollup`, `stats`, `dailyHistory`, `dailyShoes`,
`dailyStats`, `dailyBest`, `dailyStreak`, `dailyLastPlayed`, `dailyActiveDateKey`,
`dailyActiveSeed`, `dailyStartedOn`, `tournamentShoes`, `tournamentStats`, `tournamentsCompleted`,
`multiplayerShoes`, `multiplayerStats`, `bankroll`, `challengeProgress`, `challengesMetIds`,
`unlockedAchievementIds`.

```bash
python3 - <<'PY'
import json, os
p = os.path.expanduser("~/.local/share/blackjack/saves/player_profile.json")
KEEP = {"name","gameRules","preferredCountingStyle","preferredMusicVolume","preferredMuted",
        "preferredPlayerCount","preferredSoundVolume","preferredSpeed"}
d = json.load(open(p))
for k in list(d):
    if k in KEEP: continue
    v = d[k]
    d[k] = [] if isinstance(v, list) else ({} if isinstance(v, dict) else (0 if isinstance(v, int) else ""))
json.dump(d, open(p, "w"))
print("cleared", sum(1 for k in d if k not in KEEP), "keys; kept", sorted(KEEP & set(d)))
PY
```

**Verified, not asserted.** That snippet was run on 2026-11-28 against a COPY of the real profile
(`cp` to `/tmp`, run, delete the copy; the real file's size and mtime were re-checked unchanged).
It cleared 22 keys and kept the 8 settings, 30 total -- matching the lists above. `name` survived
(the profile's own string), `gameRules` kept its 7 entries, and `stats`/`rollup`/`dailyStats`/
`multiplayerStats` became empty dicts, `longHistory`/`dailyShoes`/`tournamentShoes`/
`unlockedAchievementIds` empty lists, `bankroll` 0.

**Verify after, before believing it.** Launch and open the Progress, Profits and Leaks tabs: the
series are empty, the axes have no data, the leak ledger has no rows. Play one shoe; the series
refill by exactly that shoe. `wc -c` the profile -- it grows back from ~0. If the tabs still show
old curves, the game was running during the reset (Rule 1) -- archive, quit, redo.

**Sequencing note for the slate.** Do the reset AFTER phase A lands, not before: D1a, D1b and D2b
change how the graphs draw, and a reset done first leaves the new code with an empty series to
develop against -- the visual checks assert on real data. A reset AFTER A gives the fixed graphs
real data to be judged on, and phase B (replay, drills, audits) does not read the career series.
- 2026-11-28 19:03Z D0a FAIL: tests 686->686, gate None, commit -, 1675.5s -- D0A-STALL: the coder transcript (1795891784209_twmyr.messages.json) has not advanced in 720s -- clite is livelocked, the coder server is idle  [RAM avail 4.34 GB, swap in use 3.78 
- 2026-11-28 19:03Z D0a PRE-AUDIT: PARTIAL 1/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-11-28 20:18Z D0a FAIL: tests 686->694, gate True, commit -, 4470.5s -- orchestrator exit 1; acceptance FAIL: coder_finished_clean
- 2026-11-28 21:02Z D0b FAIL: tests 694->702, gate None, commit -, 2660.1s -- orchestrator exit -15; no new record in /home/william-ament/Documents/Quantum2/.summaries/0.7/METRICS.jsonl -- this round produced no measurement; postcheck failed: bash -c 'grep -
- 2026-11-28 21:02Z D0b PRE-AUDIT: PARTIAL 3/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-11-28 21:36Z D0b DONE: tests 694->702, gate True, commit 3163347, 2013.8s
- 2026-11-28 22:45Z D1a FAIL: tests 702->707, gate True, commit -, 4178.6s -- orchestrator exit 1; acceptance FAIL: scope_complete,read_budget,whole_file_reads,coder_finished_clean; postcheck failed: bash -c 'test -f tools/visual_check/check_dashboard_profit
- 2026-11-28 22:45Z D1a PRE-AUDIT: PARTIAL 2/6 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-11-29 00:38Z D1a FAIL: tests 702->707, gate True, commit -, 6720.7s -- orchestrator exit 1; acceptance FAIL: scope_complete,read_budget,whole_file_reads
- 2026-11-29 02:07Z D1b FAIL: tests 707->711, gate True, commit -, 5383.0s -- orchestrator exit 1; acceptance FAIL: scope_complete,do_not_touch_clean
- 2026-11-29 03:01Z D2a FAIL: tests 711->716, gate True, commit -, 3223.8s -- orchestrator exit 1; acceptance FAIL: scope_complete,do_not_touch_clean,read_budget,forbidden_whole_reads
- 2026-11-29 04:14Z D2b FAIL: tests 716->721, gate True, commit -, 4387.5s -- orchestrator exit 1; acceptance FAIL: do_not_touch_clean,read_budget
- 2026-11-29 05:09Z D2c FAIL: tests 721->728, gate None, commit -, 3280.0s -- orchestrator exit -15; no new record in /home/william-ament/Documents/Quantum2/.summaries/0.7/METRICS.jsonl -- this round produced no measurement
- 2026-11-29 05:09Z D2c PRE-AUDIT: PARTIAL 2/6 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-11-29 05:47Z D2c FAIL: tests 721->728, gate True, commit -, 2279.6s -- orchestrator exit 1; acceptance FAIL: read_budget
- 2026-11-29 06:44Z D3a FAIL: tests 728->736, gate True, commit -, 3401.5s -- orchestrator exit 1; acceptance FAIL: read_budget
- 2026-11-29 08:12Z D3b FAIL: tests 736->736, gate True, commit -, 5281.5s -- orchestrator exit 1; acceptance FAIL: scope_complete,read_budget,whole_file_reads,coder_finished_clean; postcheck failed: bash -c 'grep -q leakSourceExcluded src/StatsDashboard.cpp
- 2026-11-29 08:12Z D3b PRE-AUDIT: PARTIAL 1/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-11-29 09:05Z D3b FAIL: tests 736->736, gate True, commit -, 3166.8s -- orchestrator exit 1; acceptance FAIL: scope_complete,read_budget,whole_file_reads; postcheck failed: bash -c 'ctest --test-dir build -R "Leaks:source:" 2>&1 | tail -4 | grep -q "10

## READ-BUDGET TRACKING -- baseline + growth rate (measured 2026-11-29, slate-A review)

**The change.** Coder read-discipline target `HETERO_READ_BUDGET_TOKENS` tightened
**25,000 -> 18,000** in `hetero/.hetero.env` (env var read by `hetero_metrics.py`; survives
`hetero_setup.py` because `refresh_env()` edits only the model/provider/url keys). The HARD
ceiling `READ_BUDGET_HARD_FRAC=0.6` (= 75,744 tok) is UNCHANGED -- it is a physical "no room
left to edit in" constraint, not a discipline knob. Revert = delete the export line (default
25,000). Rationale: slate A's rescue rounds read 90-154% of the 126,241-tok window (D1a 154%,
D3b 145%, D2c 118%, D3a 90%) -- 15-25x the 7-9k tok the manifests PLAN -- and that over-read is
what livelocked/killed the D0a/D1a/D3b legs and made rounds 3-6h. Planned reads are 7-9k, so
18k is 2x headroom for legitimate BY-RANGE reads while forcing a tighter TASK.md "Read first"
list. The window is headroom, not the fix; 262k will not fit the 16 GiB coder card.

**Do the read estimates increase? YES -- and the rate is concentrated in the shared hub files.**
Every file a landed item grows raises the READ_BUDGET claim of every LATER manifest that quotes
it (trap 40). Measured over slate A (9 items, one night), the manifests' whole-read claims for
shared files rose:
- `src/StatsDashboard.cpp`  20,046 -> 28,055 tok  (**+40% / night**)  -- quoted by D3c, D4b, D8a
- `include/ChartPrimitives.hpp`  1,924 -> 4,057 tok  (**+111%**)  -- D0a created, D1b extended; D8b
- `tests/test_leak_report.cpp`  8,132 -> 12,493 tok  (**+54%**)  -- D3c
- `include/StatsDashboard.hpp`  6,041 -> 8,200 tok  (**+36%**)  -- D3c
- `src/SimLabSurface.cpp`  4,781 -> 6,410 tok  (**+34%**)  -- D8b
- `include/SimLabSurface.hpp`  2,304 -> 2,829 tok  (**+23%**)  -- D8b

Whole source tree grew **+6,557 net lines** (30 files, +6,834/-277) over slate A; test count
**686 -> 736 (+7.3% / night)**. The 8 stale claims above were re-measured by
`hetero_requote.py` on 2026-11-29 (all were UNDER-billed -- the launch-blocking direction).

**The rate, stated for tracking.** ~**+40%/night on the hottest hub** (`StatsDashboard.cpp`),
~+25-35%/night on secondary hubs (`StatsDashboard.hpp`, `SimLabSurface.*`), ~+7%/night on the
test count. Growth is NOT uniform: hub files that many items touch (StatsDashboard,
ChartPrimitives, SimLabSurface, PresentationLayout, InputHandler, GameRenderer) drift fast;
leaf/isolated files (Replay.cpp/ReplayView.cpp, the drill leaf files) barely drift. The
read-budget target (18k) is a per-ROUND cap; the per-FILE drift is what gate 0 re-measures.

**Watch next night (B).** After B lands, re-run
`python3 hetero/lib/hetero_requote.py --check .summaries/0.7/PHASE_D6*.md .summaries/0.7/PHASE_D7*.md .summaries/0.7/PHASE_D8*.md`
and append the new deltas here. If `StatsDashboard.cpp` crosses ~25,000 tok (the readable-scope
bound, `hetero_phase.py:62`), D8b must SPLIT (the 0.6 cure) -- it is the one C item whose read
bill is at risk from A+B growth. Record the number here so the trend is visible, not re-derived.


## HAND DATA RESET -- EXECUTED 2026-11-29 (the D9a hand job, run before resuming D3b)

The full wipe (Option 1, "what full data reset means") was run on 2026-11-29, AFTER slate A
landed and BEFORE night B -- the sequencing the recipe calls for, so the fixed graphs (D1a/D1b/D2b)
refill from clean data and B/C's visual checks judge real data.
- Rule 1 honoured: `pgrep -x Blackjack2` was empty (no game holding the file).
- Rule 2 honoured: the WHOLE `saves/` dir was archived OUT of the repo to
  `~/.local/share/blackjack/pre-0.7-reset-backup/saves.pre-0.7-2026-11-29/` and the archived
  profile's md5 (`5c5f257eeb61dd627c041c02e81017a1`) was verified == the live file BEFORE the rm.
- `player_profile.json` (1,936,532 B) removed; `saves/` is now empty. No `simlab_history.json`
  existed (D2c's history file is written only when the opt-in toggle is ON, default OFF), so the
  single-file wipe covered the whole record.
- **UNDO:** `cp -a ~/.local/share/blackjack/pre-0.7-reset-backup/saves.pre-0.7-2026-11-29/player_profile.json ~/.local/share/blackjack/saves/player_profile.json`
- **Verify after launch (not yet done):** open Progress / Profits / Leaks -- series empty, axes
  no data, leak ledger no rows; play one shoe -- the series refill by exactly that shoe; `wc -c`
  the profile grows back from ~0. If old curves show, the game was running during the reset.

- 2026-11-29 11:35Z D3b PRE-AUDIT: PARTIAL 2/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-11-29 11:38Z D3b PRE-AUDIT: PARTIAL 1/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-11-29 13:05Z D3b FAIL: tests 736->748, gate True, commit -, 5202.3s -- orchestrator exit 1; acceptance FAIL: scope_complete,read_budget,whole_file_reads,forbidden_whole_reads,coder_finished_clean; postcheck failed: bash -c 'grep -q "^WRITERS:" RESULT.
- 2026-11-29 13:22Z D3c PRE-AUDIT: PARTIAL 1/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-11-29 14:28Z D3c FAIL: tests 736->741, gate True, commit -, 3943.1s -- orchestrator exit 1; acceptance FAIL: scope_complete,read_budget,coder_finished_clean; postcheck failed: bash -c 'grep -q "^FORCED-RULES:" RESULT.md && echo "every rule and the sig
- 2026-11-29 15:48Z D3d FAIL: tests 736->741, gate True, commit -, 4802.9s -- orchestrator exit 1; acceptance FAIL: read_budget,whole_file_reads
- 2026-11-29 17:25Z D4a FAIL: tests 741->751, gate True, commit -, 5817.2s -- orchestrator exit 1; acceptance FAIL: scope_complete,read_budget,coder_finished_clean; postcheck failed: bash -c 'grep -q "^CHALLENGE-TABLE:" RESULT.md && echo "the before/after ta
- 2026-11-29 17:25Z D4a PRE-AUDIT: PARTIAL 2/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-11-29 17:57Z D4a DONE: tests 741->751, gate True, commit 4f033a2, 1854.6s
- 2026-11-29 19:23Z D4b FAIL: tests 751->763, gate True, commit -, 5168.6s -- orchestrator exit 1; acceptance FAIL: read_budget
- 2026-11-29 19:51Z D5a FAIL: tests 763->763, gate True, commit -, 1703.9s -- orchestrator exit 1; acceptance FAIL: scope_complete; NO-OP: the round touched 0 files -- a green gate over an empty tree is the suite sitting exactly where it started; postcheck f
- 2026-11-29 19:51Z D5a PRE-AUDIT: PARTIAL 1/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-11-29 21:08Z D5a FAIL: tests 763->769, gate True, commit -, 4614.0s -- orchestrator exit 1; acceptance FAIL: read_budget
- 2026-11-29 23:33Z D5b FAIL: tests 769->776, gate True, commit -, 8677.7s -- orchestrator exit 1; acceptance FAIL: scope_complete,read_budget; postcheck failed: bash -c 'test "$(grep -c -E "Fast|Normal|Slow|AutoPlay|Hyper|Gamer" include/Constants.hpp)" -le 
- 2026-11-29 23:33Z D5b PRE-AUDIT: PARTIAL 2/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-11-30 00:07Z D5b FAIL: tests 769->776, gate True, commit -, 2047.9s -- orchestrator exit 1; acceptance FAIL: read_budget,forbidden_whole_reads,coder_finished_clean; postcheck failed: bash -c 'test "$(grep -c -E "Fast|Normal|Slow|AutoPlay|Hyper|Gamer" 
- 2026-11-30 01:29Z D5c FAIL: tests 769->775, gate True, commit -, 4902.2s -- orchestrator exit 1; acceptance FAIL: read_budget,forbidden_whole_reads,coder_finished_clean
- 2026-11-30 02:52Z D6a FAIL: tests 775->781, gate False, commit -, 4977.6s -- orchestrator exit 1; gate red; acceptance FAIL: gate_passed,scope_complete,read_budget,whole_file_reads,coder_finished_clean; postcheck failed: bash -c 'grep -q "^TABLE-SEAM:" RESU
- 2026-11-30 02:52Z D6a PRE-AUDIT: PARTIAL 2/6 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-11-30 10:33Z D3b PRE-AUDIT: PARTIAL 1/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-11-30 10:36Z D3b PRE-AUDIT: PARTIAL 1/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-11-30 12:18Z D3b FAIL: tests 775->787, gate True, commit -, 6109.9s -- orchestrator exit 1; acceptance FAIL: read_budget,whole_file_reads,forbidden_whole_reads,coder_finished_clean
- 2026-11-30 13:11Z D3c PRE-AUDIT: PARTIAL 1/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-11-30 14:26Z D3c FAIL: tests 787->792, gate True, commit -, 4479.3s -- orchestrator exit 1; acceptance FAIL: scope_complete,read_budget
- 2026-11-30 14:26Z D3d PRE-AUDIT: 5/5 postchecks green in 0.2s BEFORE dispatch -- the tree already contains this item. No round dispatched. D3d: DRIVER: verify written into PHASE_D3d.md -- commit it: every later run costs 0.1s, not ~1h
- 2026-11-30 14:26Z D4a PRE-AUDIT: 5/5 postchecks green in 0.2s BEFORE dispatch -- the tree already contains this item. No round dispatched. D4a: DRIVER: verify written into PHASE_D4a.md -- commit it: every later run costs 0.1s, not ~1h
- 2026-11-30 14:26Z D4b PRE-AUDIT: 5/5 postchecks green in 0.7s BEFORE dispatch -- the tree already contains this item. No round dispatched. D4b: DRIVER: verify written into PHASE_D4b.md -- commit it: every later run costs 0.1s, not ~1h
- 2026-11-30 14:26Z D5a PRE-AUDIT: 5/5 postchecks green in 1.2s BEFORE dispatch -- the tree already contains this item. No round dispatched. D5a: DRIVER: verify written into PHASE_D5a.md -- commit it: every later run costs 0.1s, not ~1h
- 2026-11-30 14:26Z D5b PRE-AUDIT: PARTIAL 2/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-11-30 15:45Z D5b FAIL: tests 792->799, gate True, commit -, 4730.5s -- orchestrator exit 1; acceptance FAIL: read_budget,forbidden_whole_reads,coder_finished_clean
- 2026-11-30 15:45Z D5c PRE-AUDIT: 5/5 postchecks green in 2.2s BEFORE dispatch -- the tree already contains this item. No round dispatched. D5c: DRIVER: verify written into PHASE_D5c.md -- commit it: every later run costs 0.1s, not ~1h
- 2026-11-30 15:45Z D6a PRE-AUDIT: PARTIAL 1/6 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-11-30 16:13Z D6a PRE-AUDIT: PARTIAL 1/6 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-11-30 18:07Z D6a FAIL: tests 799->805, gate True, commit -, 6869.5s -- orchestrator exit 1; acceptance FAIL: read_budget
- 2026-11-30 19:33Z D6b FAIL: tests 805->814, gate True, commit -, 5159.2s -- orchestrator exit 1; acceptance FAIL: scope_complete,do_not_touch_clean,read_budget,coder_finished_clean
- 2026-11-30 21:32Z D6c FAIL: tests 814->824, gate False, commit -, 7128.7s -- orchestrator exit 1; gate red; acceptance FAIL: gate_passed,scope_complete,do_not_touch_clean,read_budget,coder_finished_clean
- 2026-11-30 21:32Z D6c PRE-AUDIT: PARTIAL 2/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-11-30 22:29Z D6c FAIL: tests 814->824, gate None, commit -, 3387.4s -- D6C-STALL: the coder transcript (1796076301388_cd9i7.messages.json) has not advanced in 720s -- clite is livelocked, the coder server is idle  [RAM avail 9.29 GB, swap in use 3.30 
- 2026-11-30 22:53Z D6d FAIL: tests 814->814, gate True, commit -, 1440.8s -- orchestrator exit 1; acceptance FAIL: scope_complete; postcheck failed: bash -c 'ctest --test-dir build -R "Counting:prompt:" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "
- 2026-11-30 22:53Z D6d PRE-AUDIT: PARTIAL 1/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-11-30 23:52Z D6d FAIL: tests 814->820, gate True, commit -, 3498.6s -- orchestrator exit 1; acceptance FAIL: scope_complete,read_budget,coder_finished_clean; postcheck failed: bash -c 'grep -q "^PROMPT-CONTRACT:" RESULT.md && echo "the trigger, the ta
- 2026-12-01 01:11Z D6e FAIL: tests 814->820, gate True, commit -, 4728.8s -- orchestrator exit 1; acceptance FAIL: scope_complete,read_budget,coder_finished_clean; postcheck failed: bash -c 'grep -q "^DECK-SEAM:" RESULT.md && echo "the fixed call sites, the
- 2026-12-01 01:11Z D6e PRE-AUDIT: PARTIAL 2/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-01 01:45Z D6e FAIL: tests 814->820, gate True, commit -, 2022.3s -- orchestrator exit 1; acceptance FAIL: scope_complete,read_budget
- 2026-12-01 02:26Z D7a FAIL: tests 820->825, gate True, commit -, 2424.7s -- orchestrator exit 1; acceptance FAIL: scope_complete
- 2026-12-01 03:13Z D7b FAIL: tests 825->826, gate True, commit -, 2865.7s -- orchestrator exit 1; acceptance FAIL: scope_complete,coder_finished_clean
- 2026-12-01 13:59Z D6a VERIFY: 6/6 postchecks green in 1.1s -- the shipped work holds, no round dispatched
- 2026-12-01 13:59Z D6b VERIFY: 5/5 postchecks green in 0.7s -- the shipped work holds, no round dispatched
- 2026-12-01 13:59Z D6c PRE-AUDIT: PARTIAL 1/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-01 15:53Z D6c FAIL: tests 826->836, gate False, commit -, 6884.7s -- orchestrator exit 1; gate red; acceptance FAIL: gate_passed,read_budget,whole_file_reads,coder_finished_clean
- 2026-12-01 16:14Z D6a VERIFY: 6/6 postchecks green in 1.1s -- the shipped work holds, no round dispatched
- 2026-12-01 16:14Z D6b VERIFY: 5/5 postchecks green in 0.6s -- the shipped work holds, no round dispatched
- 2026-12-01 16:14Z D6c PRE-AUDIT: PARTIAL 2/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-01 17:10Z D6c FAIL: tests 826->836, gate True, commit -, 3332.6s -- orchestrator exit 1; acceptance FAIL: do_not_touch_clean,read_budget,forbidden_whole_reads
- 2026-12-01 17:10Z D6d PRE-AUDIT: PARTIAL 1/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-01 17:52Z D6d FAIL: tests 836->842, gate True, commit -, 2505.4s -- orchestrator exit 1; acceptance FAIL: do_not_touch_clean,read_budget
- 2026-12-01 17:52Z D6e VERIFY: 5/5 postchecks green in 0.5s -- the shipped work holds, no round dispatched
- 2026-12-01 17:52Z D7a VERIFY: 5/5 postchecks green in 0.2s -- the shipped work holds, no round dispatched
- 2026-12-01 17:52Z D7b VERIFY: 5/5 postchecks green in 0.1s -- the shipped work holds, no round dispatched
- 2026-12-01 19:04Z D7c FAIL: tests 842->849, gate True, commit -, 4329.5s -- orchestrator exit 1; acceptance FAIL: scope_complete,read_budget,whole_file_reads; postcheck failed: bash -c 'grep -q "^ANALYSIS-PITCH:" RESULT.md && echo "the pitch before and aft
- 2026-12-01 19:04Z D7c PRE-AUDIT: PARTIAL 2/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-01 20:22Z D7c FAIL: tests 842->851, gate True, commit -, 4688.0s -- orchestrator exit 1; acceptance FAIL: do_not_touch_clean,read_budget
- 2026-12-01 22:20Z D8a FAIL: tests 851->851, gate False, commit -, 7056.2s -- orchestrator exit 1; gate red; acceptance FAIL: gate_passed,scope_complete,read_budget,whole_file_reads,forbidden_whole_reads; postcheck failed: bash -c 'ctest --test-dir build -R 
- 2026-12-01 22:20Z D8a PRE-AUDIT: PARTIAL 1/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-02 00:42Z D8a FAIL: tests 851->853, gate False, commit -, 8528.5s -- orchestrator exit 1; gate red; acceptance FAIL: gate_passed,scope_complete,read_budget,whole_file_reads,forbidden_whole_reads,coder_finished_clean; postcheck failed: bash -c 'test 
- 2026-12-02 02:16Z D8b FAIL: tests 851->851, gate False, commit -, 5588.5s -- orchestrator exit 1; gate red; acceptance FAIL: gate_passed,scope_complete,do_not_touch_clean,read_budget,whole_file_reads,forbidden_whole_reads,coder_finished_clean; postcheck fai
- 2026-12-02 02:16Z D8b PRE-AUDIT: PARTIAL 1/5 green before dispatch -- round seeded with the green/red split; the planner may amend SCOPE, may not narrow POSTCHECK/DO_NOT_TOUCH
- 2026-12-02 04:21Z D8b FAIL: tests 851->855, gate False, commit -, 7415.3s -- orchestrator exit 1; gate red; acceptance FAIL: gate_passed,scope_complete,read_budget,whole_file_reads,forbidden_whole_reads,coder_finished_clean; postcheck failed: bash -c 'test 
- 2026-12-02 15:46Z D8a MANUAL-COMPLETE (operator-driven, not an orchestrator run): the two halted runs (D8a-20261202-004226, D8b-20261202-042101) preserved a finished guard, its test, and the graph-rubric test as untracked files + work.patch. Both patches restored onto the tree (D8b applied source-only; its CMakeLists hunk was applied by hand so both test TUs register). The guard's FIX-NOW set was then FIXED for real: main-menu pitch 40->46; Sim Lab setup rows pitch 28->34 AND the drawn size now scales with worldH (src/GameRenderer.cpp:2240, src/SimLabSurface.cpp:setupRowYAt); the Statistics dashboard title's size and y are DERIVED from the tab's section title (include/PresentationLayout.hpp:statsSectionTitleY / statsDashboardTitleY, src/StatsDashboard.cpp:1615, 34->22 pt). A NEW statspanels section was added to include/LayoutDump.hpp:279-292 and registered in the guard (12->13 sections) so the Leaks/Hands/Overview tabs -- the screens the collision lived on and that emitted no layout line at all -- are now measured. Tests 851->859. Layout:overlap: 4/4 green, Hands: 4/4, Leaks: 35/35, SimLab/Layout/Dashboard/Stats/Graphs green, full suite 857 passed / 0 failed. Follow-ups NAMED in overlapGuardFollowUps(), not silently skipped: simlab history header, the two game-rules column widths, and the counting-drill status line vs the dealer label (the counting screen is over-subscribed at 900x560 -- a belowText that tracked the panel's line count was tried and REVERTED because it moved the dealer CARD into the panel lines). Audits: .summaries/0.7/TEXT_OVERLAP_AUDIT.md (10 INSTANCE: lines), RESULT_D8a.md, GUARD-SEAMS: folded into root RESULT.md.
- 2026-12-02 15:46Z D8b MANUAL-COMPLETE (operator-driven): the restored tests/test_graph_rubric.cpp (cases Graphs:rubric:) scores every registered graph against the five-point rubric headlessly at 1280x720 and 1024x640, through the ONE call chart::axesLayout -- StatsDashboard::graphRubricTitle for the four dashboard graphs, simlab::plotRubricEntry for the Lab plot, HUD::chartRubric for the three HUD panes. Hands and Overview are declared NOT graphs with an asserted reason; the HUD panes are legend-exempt only (D0a-2). Graphs:rubric: green, including "no graph hand-places a title, axis label, tick or legend". Audit: .summaries/0.7/GRAPH_AUDIT.md (10 GRAPH: lines), RESULT_D8b.md, RUBRIC-SEAM: folded into root RESULT.md.
- 2026-12-02 09:50Z D8a/D8b QA: the sprint-end vision gate (hetero/lib/hetero_qa_vision.py) gained the statistics_leaks screen -- the 0.7 list screenshotted statistics_profits and statistics_progress but NOT the row-panel tabs where the dashboard-title collision was, so the gate could not have seen the fix. Re-run with HETERO_QA_VISION_MAX_SCREENS=9 (the list is now 9 screens; CAP defaults to 8).

- 2026-12-02 11:30Z D8a VISION-QA ROUND TRIP (the gate found what the programmatic guard could not): the sprint-end vision pass on the fixed build, 9 screens x 2 sizes. BEFORE the fixes: FAIL critical=3 minor=5. AFTER: FAIL critical=1 minor=2, and that last critical was a real defect, now fixed. Two extra FIX-NOW items came out of it, neither reachable by the guard: (1) the Sim Lab "Keep history   Off" row drew ON TOP of "Bet policy (Flat / Kelly / RekoRamp)" -- the keep_run_history Spec's rect centred at 0.33*worldH, inside the Lab's setup band (src/ValueControl.cpp:200-224); the rect now centres one pitch below the band's last row. The guard had modelled the switch only in `valuecontrol` and the setup rows only in `simlab`, so the co-drawn pair was never compared; it is now in the simlab section's SETUP group (include/TextOverlapGuard.hpp:377-393), and the red-then-green is on the record (revert the fractions -> `COLLISION section=simlab key=setup_policy key=keep_run_history ... overlap=16.1562 units / UNRESOLVED` at all three sizes). (2) The Profits tab drew a BLANK content area with no history (`if (win.count == 0u) return;`, no line) while every sibling tab says why it is empty -- fixed with `StatsDashboard::profitsEmptyText()` drawn into `profitsPlotRect`, proven by the new `Profits:empty:` case, which also asserts the trap: with no data the axes' title slot clamps to y 0, so drawing there would land on the dashboard title. QA harness fixes, all three needed: DISPLAY must be pinned to :97 (inheriting :0 screenshots the LOGIN SCREEN and every finding is fiction); `statistics_leaks` nav is ONE Left not four Rights (advanceTab wraps, src/StatsDashboard.cpp:1596 -- a dropped keypress put the shot on Progress); `counting_drill` nav is Down+Return (the Practice chooser opens with NO row selected, so the old nav photographed the chooser and the model correctly reported the drill absent). CAUTION for the next round: the gate UNDER-REPORTS the counting drill -- it scored that screen clean at both sizes while the crops show the dealer card and "Dealer shows -8" inside the panel's text lines and the count box over the seat cards and the H/D/S/P/R tiles. A green gate on that screen is not proof; the crops are. Suite 859 -> 860 (the new Profits:empty: case). Full suite green.

- 2026-12-02 12:20Z D8c COUNTING-DRILL LAYOUT REDESIGN (the follow-up round; the last CRITICAL in 0.7): the counting screen was over-subscribed -- 9 panel lines + a centred dealer card + 3 seat bands + a 3-row count box + 5 action tiles do not fit the world at 900, and the screen drew at FIXED 24/15/16/14 pt against bands that SCALED with the world, which is why the squashed sizes collided and why the guard (measuring 15 pt against a shrunken pitch) never saw it. The five coupled sources -- countingLineYAt, countingBoxYAt, countingSeatRects, the dealer card's y, buttonRects -- are now ONE stack: `StrategyTrainer::CountingStack` (include/StrategyTrainer.hpp, src/StrategyTrainer.cpp), solved from the world height and the panel's OWN line count, top-anchored, every drawn size scaled. The panel CLIPS to visibleLines (a clipped line is not on the screen, so the guard must not model it). The count box left the seat band; the `drill_npc_prompt` switch went to the TOP-RIGHT corner (x 0.80..0.86, y 0.100..0.135) because the stack fills the world to 0.99 at 900x560 and leaves no band under the tiles at the readability floor. THE GUARD'S BLIND SPOTS ON THAT SCREEN WERE CLOSED TOO: `count_box` and `prompt_box_N` were registered as DECORATIVE (so no text was checked against them) and `quizActive()` is false headlessly, which made the box invisible while the vision pass kept scoring it -- both are now unconditional Frame rows, and `card_N` / `dealer_label` / `seat_name_N` / `npc_switch` / `tool_title` / `branch_name` were added (the last two are drawn by chooser-level code ABOVE the branch, which is why the guard had never seen "PRACTICE TOOL" collide with the panel at 900x560). RED-THEN-GREEN on the record: narrowing the seat band printed `COLLISION section=counting key=seat_name_0 key=count_box kind=text kind=frame ... overlap=11.75 units / UNRESOLVED` for all three seats -- and the SAME narrowing scored GREEN before the blind spots were closed, which is the direct evidence the closure matters. The two remaining named follow-ups closed with it: `simlab:history_header` (a 22 pt UNSCALED literal over SCALED rows, 1.2 units at 1024x640) is drawn scaled now, and `rules:Double After Split` / `rules:widest_value` (stale hand measurements 198.5 vs a 200 advance, 273.6 vs 277) are now measured advances plus a margin, measured by the guard's width case so they cannot drift. `overlapGuardFollowUps()` is now EMPTY -- an unnamed collision is UNRESOLVED, so green means clean, not quiet. Counting screen: PASS critical=0 minor=0 at 1600x900 AND 900x560 (it scored critical=2 before the round). Two gate MINORs are recorded as NOT defects so nobody "fixes" them: "No start the next stage" is the key hint "N: start the next stage" (src/Game.cpp:2604) read as the word "No", and the Hands tab's green empty-state line is its honest sentence, pinned by tests/test_stats_batching.cpp:515/:526.

- 2026-12-02 19:30Z D8c TAB-UNDERLINE + THE FINAL GATE: the 9-screen gate came back **critical=0 minor=5** (from critical=3 at the start of D8a) -- every CRITICAL gone. Three of the five MINORs were the SAME defect scored once per tab the model happened to look at: the Statistics tab labels read as struck-through. Root cause is the defect class this round's audit names -- `getLocalBounds()` HUGS THE GLYPHS. The underline sat at `tabTop + bounds.size.y + 4` (src/StatsDashboard.cpp:1653), and for a label with no descender ("Hands", "Overview", "Profits") that height is the CAP HEIGHT (~14 at 20 pt) while the shipped noto line box is 1.362 * pt = 27.24, so the bar landed at tabTop+18, in the middle of the text. Fixed: the bar sits below the MEASURED line box (`PresentationLayout::kStatsTabLineBox20/24 + kStatsTabUnderlineGap`). The guard now registers the five labels as Text rows (measured at the ACTIVE 24 pt, the larger of the two, so the row is conservative) and the five bars as Frame rows -- **a decoration is a row too**. RED-THEN-GREEN: with the guard's bar model put back at `tabTop + 18` the case prints `COLLISION section=statspanels key=tab_0 key=tab_bar_0 kind=text kind=frame y=144 y=162 boxA=32.6875 boxB=3 overlap=3 units / UNRESOLVED` for every tab and the group FAILS; with the fix it is green. 112/112 layout/stats green. The last MINOR is named, not guessed: the achievement description floors at 10 pt (src/GameRenderer.cpp:259) and is genuinely tiny, but raising it needs a taller row -- at 12 pt the name box + description box is 32.6 > `kMinRowH` 26, so the two lines would collide; that is a small dedicated round, and MINOR is advisory under the gate's soft gate. SUITE NOTE: test #700 (`Simulator: 1,000,000-hand observation run (Bench, not gate)`) hit ctest's 1500s timeout on this run because the user's separate `strata` engine was holding ~3 cores; it passed in 645s in the prior full run (860/860) and D8c touches no simulator/shoe/deck file. Commits: be5aca6 (D8c counting), 4e304cf (tab underline).

