# Overnight queue -- all manifests

Started 2026-11-30T16:13:20Z   manifests: PHASE_D6a.md, PHASE_D6b.md, PHASE_D6c.md, PHASE_D6d.md, PHASE_D6e.md, PHASE_D7a.md, PHASE_D7b.md, PHASE_D7c.md, PHASE_D8a.md, PHASE_D8b.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | D6a | FAIL | 6/6 | 799->805 | True | 393a021 | 6869.5 |
| 0 | D6b | FAIL | 5/5 | 805->814 | True | 030793a | 5159.2 |
| 0 | D6c | FAIL | 5/5 | 814->824 | False | None | 7128.7 |
| 0 | D6d | FAIL | 2/5 | 814->814 | True | None | 1440.8 |
| 0 | D6e | FAIL | 4/5 | 814->820 | True | None | 4728.8 |
| 0 | D7a | FAIL | 5/5 | 820->825 | True | 49162b4 | 2424.7 |
| 0 | D7b | FAIL | 5/5 | 825->826 | True | e5de53c | 2865.7 |
| 0 | D7c | PREFLIGHT | 0/0 | None | None | None | None |
| 0 | D8a | PREFLIGHT | 0/0 | None | None | None | None |
| 0 | D8b | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | D6c | FAIL | 5/5 | 814->824 | None | None | 3387.4 |
| 1 | D6d | FAIL | 4/5 | 814->820 | True | None | 3498.6 |
| 1 | D6e | FAIL | 5/5 | 814->820 | True | a87bf27 | 2022.3 |
| 1 | D7c | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | D8a | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | D8b | PREFLIGHT | 0/0 | None | None | None | None |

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

## NOT FINISHED

**11 of 16 rows are neither DONE nor committed.**

| item | pass | verdict | commit | why |
|---|---|---|---|---|
| D6c | 0 | FAIL | PRESERVED | gate is False, not True -- the suite is not green |
| D6c | 1 | FAIL | PRESERVED | gate is None, not True -- the suite is not green |
| D6d | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'ctest --test-dir build -R "Counting:prompt:" 2>&1 | tail -4 |; postcheck RED: bash -c  |
| D6d | 1 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -q "^PROMPT-CONTRACT:" RESULT.md && echo "the trigger, t |
| D6e | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -q "^DECK-SEAM:" RESULT.md && echo "the fixed call sites |
| D7c | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching D7c: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| D7c | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching D7c: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| D8a | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching D8a: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| D8a | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching D8a: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| D8b | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching D8b: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| D8b | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching D8b: hetero_healthcheck.py exited 1 -- a round cannot start broken |

Resume: `python3 hetero/lib/hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
