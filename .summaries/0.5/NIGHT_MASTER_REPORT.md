# Overnight queue -- all manifests

Started 2026-11-26T16:20:57Z   manifests: PHASE_C1a.md, PHASE_C1b.md, PHASE_C1c.md, PHASE_C1d.md, PHASE_C2a.md, PHASE_C2b.md, PHASE_C2c.md, PHASE_C3a.md, PHASE_C3b.md, PHASE_C4a.md, PHASE_C4b.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | C1a | DONE | 4/4 | - | True | None | 0.2 |
| 0 | C1b | DONE | 4/4 | - | True | None | 0.1 |
| 0 | C1c | DONE | 5/5 | - | True | None | 0.2 |
| 0 | C1d | DONE | 8/8 | - | True | None | 0.3 |
| 0 | C2a | DONE | 5/5 | - | True | None | 0.4 |
| 0 | C2b | FAIL | 5/5 | 680->686 | True | 5751d58 | 4437.7 |
| 0 | C2c | DONE | 4/4 | - | True | None | 0.1 |
| 0 | C3a | DONE | 6/6 | - | True | None | 0.2 |
| 0 | C3b | DONE | 4/4 | - | True | None | 0.1 |
| 0 | C4a | DONE | 5/5 | - | True | None | 0.5 |
| 0 | C4b | DONE | 5/5 | - | True | None | 0.6 |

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

## QUEUE FINISHED

Every queued item reached DONE or was rescued and committed.
Verify: `./hetero_selftest.py && ./hetero_healthcheck.py`
