# Overnight queue -- all manifests

Started 2026-11-28T18:35:41Z   manifests: PHASE_D0a.md, PHASE_D0b.md, PHASE_D1a.md, PHASE_D1b.md, PHASE_D2a.md, PHASE_D2b.md, PHASE_D2c.md, PHASE_D3a.md, PHASE_D3b.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | D0a | FAIL | 1/5 | 686->686 | None | None | 1675.5 |
| 0 | D0b | FAIL | 4/5 | 694->702 | None | None | 2660.1 |
| 0 | D1a | FAIL | 5/6 | 702->707 | True | None | 4178.6 |
| 0 | D1b | FAIL | 5/5 | 707->711 | True | 102d2ac | 5383.0 |
| 0 | D2a | FAIL | 5/5 | 711->716 | True | 2204ebc | 3223.8 |
| 0 | D2b | FAIL | 5/5 | 716->721 | True | 0027fc1 | 4387.5 |
| 0 | D2c | FAIL | 6/6 | 721->728 | None | None | 3280.0 |
| 0 | D3a | FAIL | 5/5 | 728->736 | True | d923913 | 3401.5 |
| 0 | D3b | FAIL | 1/5 | 736->736 | True | None | 5281.5 |
| 1 | D0a | FAIL | 5/5 | 686->694 | True | 910fca3 | 4470.5 |
| 1 | D0b | DONE | 5/5 | 694->702 | True | 3163347 | 2013.8 |
| 1 | D1a | FAIL | 6/6 | 702->707 | True | 9a425ef | 6720.7 |
| 1 | D2c | FAIL | 6/6 | 721->728 | True | 26d0529 | 2279.6 |
| 1 | D3b | FAIL | 2/5 | 736->736 | True | None | 3166.8 |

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

**6 of 14 rows are neither DONE nor committed.**

| item | pass | verdict | commit | why |
|---|---|---|---|---|
| D0a | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -qE "axisTicks|axisLabels|legendRows" include/ChartPrimi; postcheck RED: bash -c  |
| D0b | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -q "^CONTROL-SURFACE:" RESULT.md && echo "the published  |
| D1a | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'test -f tools/visual_check/check_dashboard_profits.py && echo |
| D2c | 0 | FAIL | PRESERVED | gate is None, not True -- the suite is not green |
| D3b | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -q leakSourceExcluded src/StatsDashboard.cpp && echo "th; postcheck RED: bash -c  |
| D3b | 1 | FAIL | PRESERVED | postcheck RED: bash -c 'ctest --test-dir build -R "Leaks:source:" 2>&1 | tail -4 | gr; postcheck RED: bash -c  |

Resume: `python3 hetero/lib/hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
