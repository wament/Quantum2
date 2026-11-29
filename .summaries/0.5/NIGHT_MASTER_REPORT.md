# Overnight queue -- all manifests

Started 2026-11-29T13:22:47Z   manifests: PHASE_D3c.md, PHASE_D3d.md, PHASE_D4a.md, PHASE_D4b.md, PHASE_D5a.md, PHASE_D5b.md, PHASE_D5c.md, PHASE_D6a.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | D3c | PREFLIGHT | 0/0 | None | None | None | None |
| 0 | D3d | FAIL | 5/5 | 736->741 | True | 9c64e7f | 4802.9 |
| 1 | D3c | FAIL | 4/5 | 736->741 | True | None | 3943.1 |

- `PHASE_D3c.md` -> `.summaries/0.5/NIGHT_REPORT_D3c.md`
- `PHASE_D3d.md` -> `.summaries/0.5/NIGHT_REPORT_D3d.md`
- `PHASE_D4a.md` -> `.summaries/0.5/NIGHT_REPORT_D4a.md`
- `PHASE_D4b.md` -> `.summaries/0.5/NIGHT_REPORT_D4b.md`
- `PHASE_D5a.md` -> `.summaries/0.5/NIGHT_REPORT_D5a.md`
- `PHASE_D5b.md` -> `.summaries/0.5/NIGHT_REPORT_D5b.md`
- `PHASE_D5c.md` -> `.summaries/0.5/NIGHT_REPORT_D5c.md`
- `PHASE_D6a.md` -> `.summaries/0.5/NIGHT_REPORT_D6a.md`

## NOT FINISHED

**2 of 3 rows are neither DONE nor committed.**

| item | pass | verdict | commit | why |
|---|---|---|---|---|
| D3c | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching D3c: tree is not clean at this item's start: include/StatsDashboard.hpp,  |
| D3c | 1 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -q "^FORCED-RULES:" RESULT.md && echo "every rule and th |

Resume: `python3 hetero/lib/hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
