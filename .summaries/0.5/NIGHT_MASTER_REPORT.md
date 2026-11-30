# Overnight queue -- all manifests

Started 2026-11-30T16:13:20Z   manifests: PHASE_D6a.md, PHASE_D6b.md, PHASE_D6c.md, PHASE_D6d.md, PHASE_D6e.md, PHASE_D7a.md, PHASE_D7b.md, PHASE_D7c.md, PHASE_D8a.md, PHASE_D8b.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | D6a | FAIL | 6/6 | 799->805 | True | 393a021 | 6869.5 |
| 0 | D6b | FAIL | 5/5 | 805->814 | True | 030793a | 5159.2 |
| 0 | D6c | FAIL | 5/5 | 814->824 | False | None | 7128.7 |
| 1 | D6c | FAIL | 5/5 | 814->824 | None | None | 3387.4 |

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

**2 of 4 rows are neither DONE nor committed.**

| item | pass | verdict | commit | why |
|---|---|---|---|---|
| D6c | 0 | FAIL | PRESERVED | gate is False, not True -- the suite is not green |
| D6c | 1 | FAIL | PRESERVED | gate is None, not True -- the suite is not green |

Resume: `python3 hetero/lib/hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
