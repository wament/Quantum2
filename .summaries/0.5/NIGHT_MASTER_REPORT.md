# Overnight queue -- all manifests

Started 2026-12-06T10:51:52Z   manifests: PHASE_R6a.md, PHASE_R6b.md, PHASE_R6c.md, PHASE_R6d.md, PHASE_R6e.md, PHASE_R6f.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | R6a | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | R6a | FAIL | 5/6 | 867->867 | True | None | 1240.8 |

- `PHASE_R6a.md` -> `.summaries/0.5/NIGHT_REPORT_R6a.md`
- `PHASE_R6b.md` -> `.summaries/0.5/NIGHT_REPORT_R6b.md`
- `PHASE_R6c.md` -> `.summaries/0.5/NIGHT_REPORT_R6c.md`
- `PHASE_R6d.md` -> `.summaries/0.5/NIGHT_REPORT_R6d.md`
- `PHASE_R6e.md` -> `.summaries/0.5/NIGHT_REPORT_R6e.md`
- `PHASE_R6f.md` -> `.summaries/0.5/NIGHT_REPORT_R6f.md`

## NOT FINISHED

**2 of 2 rows are neither DONE nor committed.**

| item | pass | verdict | commit | why |
|---|---|---|---|---|
| R6a | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching R6a: tree is not clean at this item's start: .summaries/refactor1/DECISIO |
| R6a | 1 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -q "^COMMENT-SWEEP-R6a:" RESULT.md && echo "R6a sweep co |

Resume: `python3 hetero/lib/hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
