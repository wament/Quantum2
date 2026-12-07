# Overnight queue -- all manifests

Started 2026-12-06T10:51:52Z   manifests: PHASE_R6a.md, PHASE_R6b.md, PHASE_R6c.md, PHASE_R6d.md, PHASE_R6e.md, PHASE_R6f.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | R6a | PREFLIGHT | 0/0 | None | None | None | None |
| 0 | R6b | FAIL | 5/6 | 867->867 | None | None | 114.4 |
| 0 | R6c | PREFLIGHT | 0/0 | None | None | None | None |
| 0 | R6d | PREFLIGHT | 0/0 | None | None | None | None |
| 0 | R6e | PREFLIGHT | 0/0 | None | None | None | None |
| 0 | R6f | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | R6a | FAIL | 5/6 | 867->867 | True | None | 1240.8 |
| 1 | R6b | FAIL | 5/6 | 867->867 | None | None | 277.6 |
| 1 | R6c | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | R6d | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | R6e | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | R6f | PREFLIGHT | 0/0 | None | None | None | None |

- `PHASE_R6a.md` -> `.summaries/0.5/NIGHT_REPORT_R6a.md`
- `PHASE_R6b.md` -> `.summaries/0.5/NIGHT_REPORT_R6b.md`
- `PHASE_R6c.md` -> `.summaries/0.5/NIGHT_REPORT_R6c.md`
- `PHASE_R6d.md` -> `.summaries/0.5/NIGHT_REPORT_R6d.md`
- `PHASE_R6e.md` -> `.summaries/0.5/NIGHT_REPORT_R6e.md`
- `PHASE_R6f.md` -> `.summaries/0.5/NIGHT_REPORT_R6f.md`

## NOT FINISHED

**12 of 12 rows are neither DONE nor committed.**

| item | pass | verdict | commit | why |
|---|---|---|---|---|
| R6a | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching R6a: tree is not clean at this item's start: .summaries/refactor1/DECISIO |
| R6a | 1 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -q "^COMMENT-SWEEP-R6a:" RESULT.md && echo "R6a sweep co |
| R6b | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -q "^COMMENT-SWEEP-R6b:" RESULT.md && echo "R6b sweep co |
| R6b | 1 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -q "^COMMENT-SWEEP-R6b:" RESULT.md && echo "R6b sweep co |
| R6c | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching R6c: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| R6c | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching R6c: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| R6d | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching R6d: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| R6d | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching R6d: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| R6e | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching R6e: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| R6e | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching R6e: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| R6f | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching R6f: hetero_healthcheck.py exited 1 -- a round cannot start broken |
| R6f | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching R6f: hetero_healthcheck.py exited 1 -- a round cannot start broken |

Resume: `python3 hetero/lib/hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
