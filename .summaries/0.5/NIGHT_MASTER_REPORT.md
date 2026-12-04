# Overnight queue -- all manifests

Started 2026-12-04T14:45:09Z   manifests: PHASE_R1.md, PHASE_R2.md, PHASE_R3.md, PHASE_R4.md, PHASE_R5.md, PHASE_R6.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | R1 | DONE | 6/6 | - | True | None | 30.8 |
| 0 | R2 | DONE | 5/5 | - | True | None | 29.8 |
| 0 | R3 | DONE | 5/5 | - | True | None | 29.9 |

- `PHASE_R1.md` -> `.summaries/0.5/NIGHT_REPORT_R1.md`
- `PHASE_R2.md` -> `.summaries/0.5/NIGHT_REPORT_R2.md`
- `PHASE_R3.md` -> `.summaries/0.5/NIGHT_REPORT_R3.md`
- `PHASE_R4.md` -> `.summaries/0.5/NIGHT_REPORT_R4.md`
- `PHASE_R5.md` -> `.summaries/0.5/NIGHT_REPORT_R5.md`
- `PHASE_R6.md` -> `.summaries/0.5/NIGHT_REPORT_R6.md`

## QUEUE FINISHED

Every queued item reached DONE or was rescued and committed.
Verify: `./hetero_selftest.py && ./hetero_healthcheck.py`
