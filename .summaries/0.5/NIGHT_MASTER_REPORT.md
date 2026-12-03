# Overnight queue -- all manifests

Started 2026-12-03T11:23:48Z   manifests: PHASE_R1.md, PHASE_R2.md, PHASE_R3.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | R1 | FAIL | 3/6 | - | False | None | 61.6 |
| 1 | R1 | FAIL | 3/6 | - | False | None | 58.1 |

- `PHASE_R1.md` -> `.summaries/0.5/NIGHT_REPORT_R1.md`
- `PHASE_R2.md` -> `.summaries/0.5/NIGHT_REPORT_R2.md`
- `PHASE_R3.md` -> `.summaries/0.5/NIGHT_REPORT_R3.md`

## NOT FINISHED

**2 of 2 rows are neither DONE nor committed.**

| item | pass | verdict | commit | why |
|---|---|---|---|---|
| R1 | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'test -f include/TextDraw.hpp && grep -q "namespace textdraw" ; postcheck RED: bash -c  |
| R1 | 1 | FAIL | PRESERVED | postcheck RED: bash -c 'test -f include/TextDraw.hpp && grep -q "namespace textdraw" ; postcheck RED: bash -c  |

Resume: `python3 hetero/lib/hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
