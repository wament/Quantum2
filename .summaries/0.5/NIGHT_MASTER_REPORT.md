# Overnight queue -- all manifests

Started 2026-11-21T10:49:06Z   manifests: PHASE_B1.md, PHASE_B2.md, PHASE_B3.md, PHASE_B4.md, PHASE_B5.md, PHASE_B6.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | B1a | DONE | 4/4 | - | True | None | 0.0 |
| 0 | B1b | DONE | 5/5 | - | True | None | 0.0 |
| 0 | B2a | DONE | 6/6 | - | True | None | 0.1 |
| 0 | B2b | DONE | 4/4 | - | True | None | 0.1 |
| 0 | B2c | FAIL | 6/6 | 553->559 | True | 8ba4cfb | 4276.5 |
| 0 | B3 | DONE | 5/5 | - | True | None | 0.0 |

- `PHASE_B1.md` -> `.summaries/0.5/NIGHT_REPORT_B1.md`
- `PHASE_B2.md` -> `.summaries/0.5/NIGHT_REPORT_B2.md`
- `PHASE_B3.md` -> `.summaries/0.5/NIGHT_REPORT_B3.md`
- `PHASE_B4.md` -> `.summaries/0.5/NIGHT_REPORT_B4.md`
- `PHASE_B5.md` -> `.summaries/0.5/NIGHT_REPORT_B5.md`
- `PHASE_B6.md` -> `.summaries/0.5/NIGHT_REPORT_B6.md`

## QUEUE FINISHED

Every queued item reached DONE or was rescued and committed.
Verify: `./hetero_selftest.py && ./hetero_healthcheck.py`
