# Overnight queue -- all manifests

Started 2026-11-28T18:35:41Z   manifests: PHASE_D0a.md, PHASE_D0b.md, PHASE_D1a.md, PHASE_D1b.md, PHASE_D2a.md, PHASE_D2b.md, PHASE_D2c.md, PHASE_D3a.md, PHASE_D3b.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | D0a | FAIL | 1/5 | 686->686 | None | None | 1675.5 |
| 1 | D0a | FAIL | 5/5 | 686->694 | True | 910fca3 | 4470.5 |

- `PHASE_D0a.md` -> `.summaries/0.5/NIGHT_REPORT_D0a.md`
- `PHASE_D0b.md` -> `.summaries/0.5/NIGHT_REPORT_D0b.md`
- `PHASE_D1a.md` -> `.summaries/0.5/NIGHT_REPORT_D1a.md`
- `PHASE_D1b.md` -> `.summaries/0.5/NIGHT_REPORT_D1b.md`
- `PHASE_D2a.md` -> `.summaries/0.5/NIGHT_REPORT_D2a.md`
- `PHASE_D2b.md` -> `.summaries/0.5/NIGHT_REPORT_D2b.md`
- `PHASE_D2c.md` -> `.summaries/0.5/NIGHT_REPORT_D2c.md`
- `PHASE_D3a.md` -> `.summaries/0.5/NIGHT_REPORT_D3a.md`
- `PHASE_D3b.md` -> `.summaries/0.5/NIGHT_REPORT_D3b.md`

## NOT FINISHED

**1 of 2 rows are neither DONE nor committed.**

| item | pass | verdict | commit | why |
|---|---|---|---|---|
| D0a | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -qE "axisTicks|axisLabels|legendRows" include/ChartPrimi; postcheck RED: bash -c  |

Resume: `python3 hetero/lib/hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
