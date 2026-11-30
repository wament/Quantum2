# Overnight queue -- all manifests

Started 2026-11-30T13:11:47Z   manifests: PHASE_D3c.md, PHASE_D3d.md, PHASE_D4a.md, PHASE_D4b.md, PHASE_D5a.md, PHASE_D5b.md, PHASE_D5c.md, PHASE_D6a.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | D3c | FAIL | 5/5 | 787->792 | True | 472de36 | 4479.3 |
| 0 | D3d | DONE | 5/5 | - | True | None | 0.2 |
| 0 | D4a | DONE | 5/5 | - | True | None | 0.2 |
| 0 | D4b | DONE | 5/5 | - | True | None | 0.7 |
| 0 | D5a | DONE | 5/5 | - | True | None | 1.2 |
| 0 | D5b | FAIL | 5/5 | 792->799 | True | f8b0da8 | 4730.5 |
| 0 | D5c | DONE | 5/5 | - | True | None | 2.2 |

- `PHASE_D3c.md` -> `.summaries/0.5/NIGHT_REPORT_D3c.md`
- `PHASE_D3d.md` -> `.summaries/0.5/NIGHT_REPORT_D3d.md`
- `PHASE_D4a.md` -> `.summaries/0.5/NIGHT_REPORT_D4a.md`
- `PHASE_D4b.md` -> `.summaries/0.5/NIGHT_REPORT_D4b.md`
- `PHASE_D5a.md` -> `.summaries/0.5/NIGHT_REPORT_D5a.md`
- `PHASE_D5b.md` -> `.summaries/0.5/NIGHT_REPORT_D5b.md`
- `PHASE_D5c.md` -> `.summaries/0.5/NIGHT_REPORT_D5c.md`
- `PHASE_D6a.md` -> `.summaries/0.5/NIGHT_REPORT_D6a.md`

## QUEUE FINISHED

Every queued item reached DONE or was rescued and committed.
Verify: `./hetero_selftest.py && ./hetero_healthcheck.py`
