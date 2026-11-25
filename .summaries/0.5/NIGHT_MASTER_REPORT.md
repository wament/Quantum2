# Overnight queue -- all manifests

Started 2026-11-24T16:43:07Z   manifests: PHASE_C1a.md, PHASE_C1b.md, PHASE_C1c.md, PHASE_C1d.md, PHASE_C2a.md, PHASE_C2b.md, PHASE_C2c.md, PHASE_C3a.md, PHASE_C3b.md, PHASE_C4a.md, PHASE_C4b.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | C1a | DONE | 4/4 | - | True | None | 0.1 |
| 0 | C1b | DONE | 4/4 | - | True | None | 0.1 |
| 0 | C1c | DONE | 5/5 | - | True | None | 0.2 |
| 0 | C1d | FAIL | 1/8 | 636->636 | None | None | 1855.5 |
| 0 | C2a | FAIL | 5/5 | 636->644 | False | None | 7170.5 |
| 0 | C2b | PREFLIGHT | 0/0 | None | None | None | None |
| 0 | C2c | PREFLIGHT | 0/0 | None | None | None | None |
| 0 | C3a | DONE | 6/6 | - | True | None | 0.2 |
| 0 | C3b | FAIL | 4/4 | 644->651 | True | acfa742 | 3599.3 |
| 0 | C4a | DONE | 5/5 | 651->656 | True | 2c0e300 | 4302.2 |
| 0 | C4b | FAIL | 5/5 | 656->663 | False | None | 6457.0 |
| 1 | C1d | FAIL | 8/8 | 636->645 | False | None | 7066.8 |
| 1 | C2a | FAIL | 5/5 | 636->644 | True | 2f913ed | 3227.6 |
| 1 | C2b | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | C2c | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | C4b | FAIL | 5/5 | 656->663 | True | 7b538b9 | 2813.3 |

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

**8 of 16 rows are neither DONE nor committed.**

| item | pass | verdict | commit | why |
|---|---|---|---|---|
| C1d | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -q smoothingMode src/StatsDashboard.cpp && echo "smoothi; postcheck RED: bash -c  |
| C1d | 1 | FAIL | PRESERVED | gate is False, not True -- the suite is not green |
| C2a | 0 | FAIL | PRESERVED | gate is False, not True -- the suite is not green |
| C2b | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C2b: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| C2b | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C2b: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| C2c | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C2c: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| C2c | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C2c: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| C4b | 0 | FAIL | PRESERVED | gate is False, not True -- the suite is not green |

Resume: `python3 hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
