# Overnight queue -- all manifests

Started 2026-12-08T08:50:23Z   manifests: PHASE_E0a.md, PHASE_E0b.md, PHASE_E0c.md, PHASE_E1a.md, PHASE_E1b.md, PHASE_E2a.md, PHASE_E2b.md, PHASE_E2c.md, PHASE_E3a.md, PHASE_E3b.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | E0a | PREFLIGHT | 0/0 | None | None | None | None |
| 0 | E0b | FAIL | 2/6 | 876->876 | True | None | 3072.9 |
| 0 | E0c | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | E0a | FAIL | 6/6 | 867->876 | True | cc0ef55 | 6825.4 |
| 1 | E0b | FAIL | 1/6 | 876->876 | True | None | 1813.4 |
| 1 | E0c | PREFLIGHT | 0/0 | None | None | None | None |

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

**5 of 6 rows are neither DONE nor committed.**

| item | pass | verdict | commit | why |
|---|---|---|---|---|
| E0a | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching E0a: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| E0b | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'ctest --test-dir build -R "Npc:soft:" -E "Bench|Slow" 2>&1 | ; postcheck RED: bash -c  |
| E0b | 1 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -q "actionWhenUnavailable" include/BasicStrategy.hpp && ; postcheck RED: bash -c  |
| E0c | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching E0c: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| E0c | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching E0c: hetero_healthcheck.py exited 1 -- a round cannot start broken |

Resume: `python3 hetero/lib/hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
