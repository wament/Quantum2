# Overnight queue -- all manifests

Started 2026-12-08T08:50:23Z   manifests: PHASE_E0a.md, PHASE_E0b.md, PHASE_E0c.md, PHASE_E1a.md, PHASE_E1b.md, PHASE_E2a.md, PHASE_E2b.md, PHASE_E2c.md, PHASE_E3a.md, PHASE_E3b.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | E0a | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | E0a | FAIL | 6/6 | 867->876 | True | cc0ef55 | 6825.4 |

- `PHASE_E0a.md` -> `.summaries/0.5/NIGHT_REPORT_E0a.md`
- `PHASE_E0b.md` -> `.summaries/0.5/NIGHT_REPORT_E0b.md`
- `PHASE_E0c.md` -> `.summaries/0.5/NIGHT_REPORT_E0c.md`
- `PHASE_E1a.md` -> `.summaries/0.5/NIGHT_REPORT_E1a.md`
- `PHASE_E1b.md` -> `.summaries/0.5/NIGHT_REPORT_E1b.md`
- `PHASE_E2a.md` -> `.summaries/0.5/NIGHT_REPORT_E2a.md`
- `PHASE_E2b.md` -> `.summaries/0.5/NIGHT_REPORT_E2b.md`
- `PHASE_E2c.md` -> `.summaries/0.5/NIGHT_REPORT_E2c.md`
- `PHASE_E3a.md` -> `.summaries/0.5/NIGHT_REPORT_E3a.md`
- `PHASE_E3b.md` -> `.summaries/0.5/NIGHT_REPORT_E3b.md`

## NOT FINISHED

**1 of 2 rows are neither DONE nor committed.**

| item | pass | verdict | commit | why |
|---|---|---|---|---|
| E0a | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching E0a: hetero_healthcheck.py exited 1 -- a round cannot start broken |

Resume: `python3 hetero/lib/hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
