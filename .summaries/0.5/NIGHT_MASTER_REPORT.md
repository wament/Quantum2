# Overnight queue -- all manifests

Started 2026-11-20T17:00:07Z   manifests: PHASE_B1.md, PHASE_B2.md, PHASE_B3.md, PHASE_B4.md, PHASE_B5.md, PHASE_B6.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | B1a | DONE | 4/4 | - | True | None | 0.1 |
| 0 | B1b | DONE | 5/5 | - | True | None | 0.1 |
| 0 | B2a | DONE | 6/6 | - | True | None | 0.1 |
| 0 | B2b | DONE | 4/4 | - | True | None | 0.0 |
| 0 | B2c | FAIL | 5/6 | 533->538 | True | None | 2955.9 |
| 0 | B3 | FAIL | 5/5 | 533->536 | True | 1a0f942 | 3170.8 |
| 0 | B4a | DONE | 4/4 | 536->546 | True | b524124 | 3461.7 |
| 0 | B4b | None | 0/0 | None | None | None | None |
| 0 | B4c | FAIL | 2/6 | 546->546 | True | None | 1352.5 |
| 0 | B5a | FAIL | 6/6 | 546->553 | True | c509676 | 3809.1 |
| 0 | B5b | FAIL | 4/5 | 553->553 | False | None | 3837.7 |
| 1 | B2c | FAIL | 5/6 | 533->539 | True | None | 4118.6 |
| 1 | B4b | None | 0/0 | None | None | None | None |
| 1 | B4c | FAIL | 5/6 | 546->555 | False | None | 6286.3 |
| 1 | B5b | FAIL | 5/5 | 553->576 | False | None | 5176.2 |

- `PHASE_B1.md` -> `.summaries/0.5/NIGHT_REPORT_B1.md`
- `PHASE_B2.md` -> `.summaries/0.5/NIGHT_REPORT_B2.md`
- `PHASE_B3.md` -> `.summaries/0.5/NIGHT_REPORT_B3.md`
- `PHASE_B4.md` -> `.summaries/0.5/NIGHT_REPORT_B4.md`
- `PHASE_B5.md` -> `.summaries/0.5/NIGHT_REPORT_B5.md`
- `PHASE_B6.md` -> `.summaries/0.5/NIGHT_REPORT_B6.md`

## NOT FINISHED

**8 of 15 rows are neither DONE nor committed.**

| item | pass | verdict | commit | why |
|---|---|---|---|---|
| B2c | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -n "Built" .summaries/0.4/IDEAS.md | grep -qi "fork" &&  |
| B2c | 1 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -n "Built" .summaries/0.4/IDEAS.md | grep -qi "fork" &&  |
| B4b | 0 | None | PRESERVED | no postchecks ran -- nothing measures this item's own goal |
| B4c | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'test -f tools/visual_check/check_simulation_lab.py && echo "t; postcheck RED: bash -c  |
| B4b | 1 | None | PRESERVED | no postchecks ran -- nothing measures this item's own goal |
| B4c | 1 | FAIL | PRESERVED | postcheck RED: bash -c 'test -f tools/visual_check/check_simulation_lab.py && echo "t |
| B5b | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -q tests/test_drill_scorer CMakeLists.txt && grep -q tes |
| B5b | 1 | FAIL | PRESERVED | gate is False, not True -- the suite is not green |

Resume: `python3 hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
