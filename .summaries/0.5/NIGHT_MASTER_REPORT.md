# Overnight queue -- all manifests

Started 2026-12-03T11:43:50Z   manifests: PHASE_R1.md, PHASE_R2.md, PHASE_R3.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | R1 | FAIL | 5/6 | 860->860 | True | None | 4085.1 |
| 0 | R2 | PREFLIGHT | 0/0 | None | None | None | None |
| 0 | R3 | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | R1 | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | R2 | PREFLIGHT | 0/0 | None | None | None | None |
| 1 | R3 | PREFLIGHT | 0/0 | None | None | None | None |

- `PHASE_R1.md` -> `.summaries/0.5/NIGHT_REPORT_R1.md`
- `PHASE_R2.md` -> `.summaries/0.5/NIGHT_REPORT_R2.md`
- `PHASE_R3.md` -> `.summaries/0.5/NIGHT_REPORT_R3.md`

## NOT FINISHED

**6 of 6 rows are neither DONE nor committed.**

| item | pass | verdict | commit | why |
|---|---|---|---|---|
| R1 | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -q "^LINES-REMOVED:" RESULT.md && echo "the net line del |
| R1 | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching R1: tree is not clean at this item's start: .summaries/refactor1/NIGHT_RE |
| R2 | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching R2: tree is not clean at this item's start: .summaries/refactor1/NIGHT_RE |
| R2 | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching R2: tree is not clean at this item's start: .summaries/refactor1/NIGHT_RE |
| R3 | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching R3: tree is not clean at this item's start: .summaries/refactor1/NIGHT_RE |
| R3 | 1 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching R3: tree is not clean at this item's start: .summaries/refactor1/NIGHT_RE |

Resume: `python3 hetero/lib/hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
