# Overnight queue -- all manifests

Started 2026-11-24T11:21:47Z   manifests: PHASE_C1a.md, PHASE_C1b.md, PHASE_C1c.md, PHASE_C1d.md, PHASE_C2a.md, PHASE_C2b.md, PHASE_C2c.md, PHASE_C3a.md, PHASE_C3b.md, PHASE_C4a.md, PHASE_C4b.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | C1a | DONE | 4/4 | - | True | None | 0.1 |
| 0 | C1b | DONE | 4/4 | - | True | None | 0.1 |
| 0 | C1c | FAIL | 5/5 | 623->630 | False | None | 4626.7 |
| 1 | C1c | FAIL | 5/5 | 623->631 | True | 81e1303 | 4480.8 |

- `PHASE_C1a.md` -> `.summaries/0.5/NIGHT_REPORT_C1a.md`
- `PHASE_C1b.md` -> `.summaries/0.5/NIGHT_REPORT_C1b.md`
- `PHASE_C1c.md` -> `.summaries/0.5/NIGHT_REPORT_C1c.md`
- `PHASE_C1d.md` -> `.summaries/0.5/NIGHT_REPORT_C1d.md`
- `PHASE_C2a.md` -> `.summaries/0.5/NIGHT_REPORT_C2a.md`
- `PHASE_C2b.md` -> `.summaries/0.5/NIGHT_REPORT_C2b.md`
- `PHASE_C2c.md` -> `.summaries/0.5/NIGHT_REPORT_C2c.md`
- `PHASE_C3a.md` -> `.summaries/0.5/NIGHT_REPORT_C3a.md`
- `PHASE_C3b.md` -> `.summaries/0.5/NIGHT_REPORT_C3b.md`
- `PHASE_C4a.md` -> `.summaries/0.5/NIGHT_REPORT_C4a.md`
- `PHASE_C4b.md` -> `.summaries/0.5/NIGHT_REPORT_C4b.md`

## NOT FINISHED

**1 of 4 rows are neither DONE nor committed.**

| item | pass | verdict | commit | why |
|---|---|---|---|---|
| C1c | 0 | FAIL | PRESERVED | gate is False, not True -- the suite is not green |

Resume: `python3 hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
