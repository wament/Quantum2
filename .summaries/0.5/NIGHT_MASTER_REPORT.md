# Overnight queue -- all manifests

Started 2026-12-04T10:39:37Z   manifests: PHASE_R1.md, PHASE_R2.md, PHASE_R3.md, PHASE_R4.md, PHASE_R5.md, PHASE_R6.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | R1 | DONE | 6/6 | - | True | None | 119.6 |
| 0 | R2 | DONE | 5/5 | - | True | None | 84.3 |
| 0 | R3 | DONE | 5/5 | - | True | None | 43.9 |
| 0 | R4 | CRASH | 0/0 | None | None | None | None |
| 0 | R5 | CRASH | 0/0 | None | None | None | None |
| 0 | R6 | CRASH | 0/0 | None | None | None | None |
| 1 | R4 | CRASH | 0/0 | None | None | None | None |
| 1 | R5 | CRASH | 0/0 | None | None | None | None |
| 1 | R6 | CRASH | 0/0 | None | None | None | None |

- `PHASE_R1.md` -> `.summaries/0.5/NIGHT_REPORT_R1.md`
- `PHASE_R2.md` -> `.summaries/0.5/NIGHT_REPORT_R2.md`
- `PHASE_R3.md` -> `.summaries/0.5/NIGHT_REPORT_R3.md`
- `PHASE_R4.md` -> `.summaries/0.5/NIGHT_REPORT_R4.md`
- `PHASE_R5.md` -> `.summaries/0.5/NIGHT_REPORT_R5.md`
- `PHASE_R6.md` -> `.summaries/0.5/NIGHT_REPORT_R6.md`

## NOT FINISHED

**6 of 9 rows are neither DONE nor committed.**

| item | pass | verdict | commit | why |
|---|---|---|---|---|
| R4 | 0 | CRASH | PRESERVED | the driver died with a Python traceback: nxt, prev = items[idx + 1], items[idx] | ~~~~~^^^^^^^^^ | IndexError: |
| R4 | 1 | CRASH | PRESERVED | the driver died with a Python traceback: nxt, prev = items[idx + 1], items[idx] | ~~~~~^^^^^^^^^ | IndexError: |
| R5 | 0 | CRASH | PRESERVED | the driver died with a Python traceback: nxt, prev = items[idx + 1], items[idx] | ~~~~~^^^^^^^^^ | IndexError: |
| R5 | 1 | CRASH | PRESERVED | the driver died with a Python traceback: nxt, prev = items[idx + 1], items[idx] | ~~~~~^^^^^^^^^ | IndexError: |
| R6 | 0 | CRASH | PRESERVED | the driver died with a Python traceback: nxt, prev = items[idx + 1], items[idx] | ~~~~~^^^^^^^^^ | IndexError: |
| R6 | 1 | CRASH | PRESERVED | the driver died with a Python traceback: nxt, prev = items[idx + 1], items[idx] | ~~~~~^^^^^^^^^ | IndexError: |

Resume: `python3 hetero/lib/hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
