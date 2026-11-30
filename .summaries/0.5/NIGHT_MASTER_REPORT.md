# Overnight queue -- all manifests

Started 2026-11-29T13:22:47Z   manifests: PHASE_D3c.md, PHASE_D3d.md, PHASE_D4a.md, PHASE_D4b.md, PHASE_D5a.md, PHASE_D5b.md, PHASE_D5c.md, PHASE_D6a.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | D3c | PREFLIGHT | 0/0 | None | None | None | None |
| 0 | D3d | FAIL | 5/5 | 736->741 | True | 9c64e7f | 4802.9 |
| 0 | D4a | FAIL | 4/5 | 741->751 | True | None | 5817.2 |
| 0 | D4b | FAIL | 5/5 | 751->763 | True | 94f1847 | 5168.6 |
| 0 | D5a | FAIL | 1/5 | 763->763 | True | None | 1703.9 |
| 0 | D5b | FAIL | 3/5 | 769->776 | True | None | 8677.7 |
| 0 | D5c | FAIL | 5/5 | 769->775 | True | 5d1e812 | 4902.2 |
| 0 | D6a | FAIL | 5/6 | 775->781 | False | None | 4977.6 |
| 1 | D3c | FAIL | 4/5 | 736->741 | True | None | 3943.1 |
| 1 | D4a | DONE | 5/5 | 741->751 | True | 4f033a2 | 1854.6 |
| 1 | D5a | FAIL | 5/5 | 763->769 | True | b3136f9 | 4614.0 |
| 1 | D5b | FAIL | 4/5 | 769->776 | True | None | 2047.9 |
| 1 | D6a | PREFLIGHT | 0/0 | None | None | None | None |

- `PHASE_D3c.md` -> `.summaries/0.5/NIGHT_REPORT_D3c.md`
- `PHASE_D3d.md` -> `.summaries/0.5/NIGHT_REPORT_D3d.md`
- `PHASE_D4a.md` -> `.summaries/0.5/NIGHT_REPORT_D4a.md`
- `PHASE_D4b.md` -> `.summaries/0.5/NIGHT_REPORT_D4b.md`
- `PHASE_D5a.md` -> `.summaries/0.5/NIGHT_REPORT_D5a.md`
- `PHASE_D5b.md` -> `.summaries/0.5/NIGHT_REPORT_D5b.md`
- `PHASE_D5c.md` -> `.summaries/0.5/NIGHT_REPORT_D5c.md`
- `PHASE_D6a.md` -> `.summaries/0.5/NIGHT_REPORT_D6a.md`

## NOT FINISHED

**8 of 13 rows are neither DONE nor committed.**

| item | pass | verdict | commit | why |
|---|---|---|---|---|
| D3c | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching D3c: tree is not clean at this item's start: include/StatsDashboard.hpp,  |
| D3c | 1 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -q "^FORCED-RULES:" RESULT.md && echo "every rule and th |
| D4a | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -q "^CHALLENGE-TABLE:" RESULT.md && echo "the before/aft |
| D5a | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -q canAdvanceTournamentStage include/Game.hpp && echo "t; postcheck RED: bash -c  |
| D5b | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'test "$(grep -c -E "Fast|Normal|Slow|AutoPlay|Hyper|Gamer" in; postcheck RED: bash -c  |
| D5b | 1 | FAIL | PRESERVED | postcheck RED: bash -c 'test "$(grep -c -E "Fast|Normal|Slow|AutoPlay|Hyper|Gamer" in |
| D6a | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -q "^TABLE-SEAM:" RESULT.md && echo "the engine the dril |
| D6a | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching D6a: hetero_healthcheck.py exited 1 -- a round cannot start broken |

Resume: `python3 hetero/lib/hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
