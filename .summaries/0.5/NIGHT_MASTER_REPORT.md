# Overnight queue -- all manifests

Started 2026-12-01T16:14:50Z   manifests: PHASE_D6a.md, PHASE_D6b.md, PHASE_D6c.md, PHASE_D6d.md, PHASE_D6e.md, PHASE_D7a.md, PHASE_D7b.md, PHASE_D7c.md, PHASE_D8a.md, PHASE_D8b.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | D6a | DONE | 6/6 | - | True | None | 1.1 |
| 0 | D6b | DONE | 5/5 | - | True | None | 0.6 |
| 0 | D6c | FAIL | 5/5 | 826->836 | True | c6ba194 | 3332.6 |
| 0 | D6d | FAIL | 5/5 | 836->842 | True | 7c6b484 | 2505.4 |
| 0 | D6e | DONE | 5/5 | - | True | None | 0.5 |
| 0 | D7a | DONE | 5/5 | - | True | None | 0.2 |
| 0 | D7b | DONE | 5/5 | - | True | None | 0.1 |

- `PHASE_D6a.md` -> `.summaries/0.5/NIGHT_REPORT_D6a.md`
- `PHASE_D6b.md` -> `.summaries/0.5/NIGHT_REPORT_D6b.md`
- `PHASE_D6c.md` -> `.summaries/0.5/NIGHT_REPORT_D6c.md`
- `PHASE_D6d.md` -> `.summaries/0.5/NIGHT_REPORT_D6d.md`
- `PHASE_D6e.md` -> `.summaries/0.5/NIGHT_REPORT_D6e.md`
- `PHASE_D7a.md` -> `.summaries/0.5/NIGHT_REPORT_D7a.md`
- `PHASE_D7b.md` -> `.summaries/0.5/NIGHT_REPORT_D7b.md`
- `PHASE_D7c.md` -> `.summaries/0.5/NIGHT_REPORT_D7c.md`
- `PHASE_D8a.md` -> `.summaries/0.5/NIGHT_REPORT_D8a.md`
- `PHASE_D8b.md` -> `.summaries/0.5/NIGHT_REPORT_D8b.md`

## QUEUE FINISHED

Every queued item reached DONE or was rescued and committed.
Verify: `./hetero_selftest.py && ./hetero_healthcheck.py`
