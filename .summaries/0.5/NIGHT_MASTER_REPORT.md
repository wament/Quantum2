# Overnight queue -- all manifests

Started 2026-11-21T10:07:43Z   manifests: PHASE_B1.md, PHASE_B2.md, PHASE_B3.md, PHASE_B4.md, PHASE_B5.md, PHASE_B6.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | B1a | DONE | 4/4 | - | True | None | 0.1 |
| 0 | B1b | DONE | 5/5 | - | True | None | 0.1 |
| 0 | B2a | DONE | 6/6 | - | True | None | 0.1 |
| 0 | B2b | DONE | 4/4 | - | True | None | 0.1 |
| 0 | B2c | FAIL | 3/6 | 553->553 | None | None | 100.0 |
| 0 | B3 | DONE | 5/5 | - | True | None | 0.0 |
| 0 | B4a | DONE | 4/4 | - | True | None | 0.0 |
| 0 | B4b | None | 0/0 | None | None | None | None |
| 0 | B4c | None | 0/0 | None | None | None | None |
| 0 | B5a | DONE | 6/6 | - | True | None | 0.0 |
| 0 | B5b | None | 0/0 | None | None | None | None |
| 1 | B2c | None | 0/0 | None | None | None | None |
| 1 | B4b | None | 0/0 | None | None | None | None |
| 1 | B4c | None | 0/0 | None | None | None | None |
| 1 | B5b | None | 0/0 | None | None | None | None |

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
| B2c | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'test -f tools/visual_check/check_fork.py && echo "the on-scre; postcheck RED: bash -c  |
| B2c | 1 | None | PRESERVED | no postchecks ran -- nothing measures this item's own goal |
| B4b | 0 | None | PRESERVED | no postchecks ran -- nothing measures this item's own goal |
| B4c | 0 | None | PRESERVED | no postchecks ran -- nothing measures this item's own goal |
| B4b | 1 | None | PRESERVED | no postchecks ran -- nothing measures this item's own goal |
| B4c | 1 | None | PRESERVED | no postchecks ran -- nothing measures this item's own goal |
| B5b | 0 | None | PRESERVED | no postchecks ran -- nothing measures this item's own goal |
| B5b | 1 | None | PRESERVED | no postchecks ran -- nothing measures this item's own goal |

Resume: `python3 hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
