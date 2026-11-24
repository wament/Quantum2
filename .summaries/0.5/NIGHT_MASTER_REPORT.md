# Overnight queue -- all manifests

Started 2026-11-23T13:51:49Z   manifests: PHASE_C1a.md, PHASE_C1b.md, PHASE_C1c.md, PHASE_C1d.md, PHASE_C2a.md, PHASE_C2b.md, PHASE_C2c.md, PHASE_C3a.md, PHASE_C3b.md, PHASE_C4a.md, PHASE_C4b.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | C1a | DONE | 4/4 | - | True | None | 0.1 |
| 0 | C1b | FAIL | 3/4 | 619->623 | True | None | 4540.6 |
| 0 | C1c | PREFLIGHT | 0/0 | None | None | None | None |
| 0 | C1d | PREFLIGHT | 0/0 | None | None | None | None |
| 0 | C2a | PREFLIGHT | 0/0 | None | None | None | None |
| 0 | C2b | PREFLIGHT | 0/0 | None | None | None | None |
| 0 | C2c | PREFLIGHT | 0/0 | None | None | None | None |
| 0 | C3a | PREFLIGHT | 0/0 | None | None | None | None |
| 0 | C3b | PREFLIGHT | 0/0 | None | None | None | None |
| 0 | C4a | PREFLIGHT | 0/0 | None | None | None | None |
| 0 | C4b | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | C1b | DONE | 4/4 | 619->623 | True | 055c3cd | 2071.8 |
| 1 | C1c | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | C1d | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | C2a | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | C2b | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | C2c | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | C3a | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | C3b | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | C4a | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | C4b | PREFLIGHT | 0/0 | None | None | None | None |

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

**19 of 21 rows are neither DONE nor committed.**

| item | pass | verdict | commit | why |
|---|---|---|---|---|
| C1b | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -q "^VERDICT:" RESULT.md && echo "verdict (record-wrong  |
| C1c | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C1c: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| C1c | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C1c: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| C1d | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C1d: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| C1d | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C1d: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| C2a | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C2a: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| C2a | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C2a: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| C2b | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C2b: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| C2b | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C2b: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| C2c | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C2c: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| C2c | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C2c: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| C3a | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C3a: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| C3a | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C3a: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| C3b | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C3b: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| C3b | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C3b: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| C4a | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C4a: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| C4a | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C4a: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| C4b | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C4b: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| C4b | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C4b: hetero_healthcheck.py exited 1 -- a round cannot start broken |

Resume: `python3 hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
