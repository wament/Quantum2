# Overnight queue -- all manifests

Started 2026-11-30T16:13:20Z   manifests: PHASE_D6a.md, PHASE_D6b.md, PHASE_D6c.md, PHASE_D6d.md, PHASE_D6e.md, PHASE_D7a.md, PHASE_D7b.md, PHASE_D7c.md, PHASE_D8a.md, PHASE_D8b.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | D6a | FAIL | 6/6 | 799->805 | True | 393a021 | 6869.5 |
| 0 | D6b | FAIL | 5/5 | 805->814 | True | 030793a | 5159.2 |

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
