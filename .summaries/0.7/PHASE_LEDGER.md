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
