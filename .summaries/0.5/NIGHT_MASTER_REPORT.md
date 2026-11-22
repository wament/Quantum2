# Overnight queue -- all manifests

Started 2026-11-21T23:22:30Z   manifests: PHASE_B1.md, PHASE_B2.md, PHASE_B3.md, PHASE_B4.md, PHASE_B5.md, PHASE_B6.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | B1a | DONE | 4/4 | - | True | None | 0.0 |
| 0 | B1b | DONE | 5/5 | - | True | None | 0.1 |
| 0 | B2a | DONE | 6/6 | - | True | None | 0.1 |
| 0 | B2b | DONE | 4/4 | - | True | None | 0.0 |
| 0 | B2c | DONE | 6/6 | - | True | None | 0.1 |
| 0 | B3 | DONE | 5/5 | - | True | None | 0.1 |
| 0 | B4a | DONE | 4/4 | - | True | None | 0.1 |
| 0 | B4b | None | 0/0 | None | None | None | None |
| 0 | B4c | DONE | 6/6 | - | True | None | 0.1 |
| 0 | B5a | DONE | 6/6 | - | True | None | 0.1 |
| 0 | B5b | DONE | 5/5 | - | True | None | 0.1 |
| 0 | B6a | DONE | 7/7 | - | True | None | 0.1 |
| 0 | B6b | DONE | 7/7 | - | True | None | 0.1 |
| 1 | B4b | None | 0/0 | None | None | None | None |

- `PHASE_B1.md` -> `.summaries/0.5/NIGHT_REPORT_B1.md`
- `PHASE_B2.md` -> `.summaries/0.5/NIGHT_REPORT_B2.md`
- `PHASE_B3.md` -> `.summaries/0.5/NIGHT_REPORT_B3.md`
- `PHASE_B4.md` -> `.summaries/0.5/NIGHT_REPORT_B4.md`
- `PHASE_B5.md` -> `.summaries/0.5/NIGHT_REPORT_B5.md`
- `PHASE_B6.md` -> `.summaries/0.5/NIGHT_REPORT_B6.md`

## NOT FINISHED

**2 of 14 rows are neither DONE nor committed.**

| item | pass | verdict | commit | why |
|---|---|---|---|---|
| B4b | 0 | None | PRESERVED | no postchecks ran -- nothing measures this item's own goal |
| B4b | 1 | None | PRESERVED | no postchecks ran -- nothing measures this item's own goal |

Resume: `python3 hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
