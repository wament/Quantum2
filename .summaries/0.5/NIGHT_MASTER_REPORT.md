# Overnight queue -- all manifests

Started 2026-12-04T14:45:09Z   manifests: PHASE_R1.md, PHASE_R2.md, PHASE_R3.md, PHASE_R4.md, PHASE_R5.md, PHASE_R6.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | R1 | DONE | 6/6 | - | True | None | 30.8 |
| 0 | R2 | DONE | 5/5 | - | True | None | 29.8 |
| 0 | R3 | DONE | 5/5 | - | True | None | 29.9 |
| 0 | R4 | FAIL | 4/5 | 860->860 | None | None | 2041.7 |
| 1 | R4 | FAIL | 4/5 | 860->860 | None | None | 825.2 |

- `PHASE_R1.md` -> `.summaries/0.5/NIGHT_REPORT_R1.md`
- `PHASE_R2.md` -> `.summaries/0.5/NIGHT_REPORT_R2.md`
- `PHASE_R3.md` -> `.summaries/0.5/NIGHT_REPORT_R3.md`
- `PHASE_R4.md` -> `.summaries/0.5/NIGHT_REPORT_R4.md`
- `PHASE_R5.md` -> `.summaries/0.5/NIGHT_REPORT_R5.md`
- `PHASE_R6.md` -> `.summaries/0.5/NIGHT_REPORT_R6.md`

## NOT FINISHED

**2 of 5 rows are neither DONE nor committed.**

| item | pass | verdict | commit | why |
|---|---|---|---|---|
| R4 | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -q "^LINES-DELTA:" RESULT.md && echo "the line delta is  |
| R4 | 1 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -q "^LINES-DELTA:" RESULT.md && echo "the line delta is  |

Resume: `python3 hetero/lib/hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
