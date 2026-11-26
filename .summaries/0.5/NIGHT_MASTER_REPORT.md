# Overnight queue -- all manifests

Started 2026-11-26T10:33:17Z   manifests: PHASE_C1a.md, PHASE_C1b.md, PHASE_C1c.md, PHASE_C1d.md, PHASE_C2a.md, PHASE_C2b.md, PHASE_C2c.md, PHASE_C3a.md, PHASE_C3b.md, PHASE_C4a.md, PHASE_C4b.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | C1a | DONE | 4/4 | - | True | None | 0.1 |
| 0 | C1b | DONE | 4/4 | - | True | None | 0.1 |
| 0 | C1c | DONE | 5/5 | - | True | None | 0.1 |
| 0 | C1d | FAIL | 8/8 | 663->673 | True | f1227ad | 4508.0 |
| 0 | C2a | DONE | 5/5 | - | True | None | 0.9 |
| 0 | C2b | FAIL | 2/5 | 673->673 | None | None | 187.5 |
| 0 | C2c | PREFLIGHT | 0/0 | None | None | None | None |
| 0 | C3a | DONE | 6/6 | - | True | None | 0.2 |
| 0 | C3b | DONE | 4/4 | - | True | None | 0.2 |
| 0 | C4a | DONE | 5/5 | - | True | None | 0.5 |
| 0 | C4b | DONE | 5/5 | - | True | None | 0.7 |
| 1 | C2b | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | C2c | PREFLIGHT | 0/0 | None | None | None | None |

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

**4 of 13 rows are neither DONE nor committed.**

| item | pass | verdict | commit | why |
|---|---|---|---|---|
| C2b | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -q achievementsLayout include/PresentationLayout.hpp && ; postcheck RED: bash -c  |
| C2b | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C2b: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| C2c | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C2c: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| C2c | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C2c: hetero_healthcheck.py exited 1 -- a round cannot start broken |

Resume: `python3 hetero/lib/hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
