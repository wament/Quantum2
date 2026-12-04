# Overnight queue -- all manifests

Started 2026-12-04T03:32:40Z   manifests: PHASE_R1.md, PHASE_R2.md, PHASE_R3.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | R1 | FAIL | 6/6 | 860->860 | True | f6a4a53 | 4972.4 |
| 0 | R2 | FAIL | 5/5 | 860->860 | True | 59c0b19 | 1676.0 |
| 0 | R3 | FAIL | 5/5 | 860->860 | True | 37d2fc5 | 1607.7 |

- `PHASE_R1.md` -> `.summaries/0.5/NIGHT_REPORT_R1.md`
- `PHASE_R2.md` -> `.summaries/0.5/NIGHT_REPORT_R2.md`
- `PHASE_R3.md` -> `.summaries/0.5/NIGHT_REPORT_R3.md`

## QUEUE FINISHED

Every queued item reached DONE or was rescued and committed.
Verify: `./hetero_selftest.py && ./hetero_healthcheck.py`
