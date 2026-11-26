# Overnight queue -- all manifests

Started 2026-11-26T12:12:41Z   manifests: PHASE_C1a.md, PHASE_C1b.md, PHASE_C1c.md, PHASE_C1d.md, PHASE_C2a.md, PHASE_C2b.md, PHASE_C2c.md, PHASE_C3a.md, PHASE_C3b.md, PHASE_C4a.md, PHASE_C4b.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | C1a | DONE | 4/4 | - | True | None | 0.2 |
| 0 | C1b | DONE | 4/4 | - | True | None | 0.1 |
| 0 | C1c | DONE | 5/5 | - | True | None | 0.2 |
| 0 | C1d | DONE | 8/8 | - | True | None | 0.3 |
| 0 | C2a | DONE | 5/5 | - | True | None | 0.5 |
| 0 | C2b | PREFLIGHT | 0/0 | None | None | None | None |
| 0 | C2c | FAIL | 4/4 | 673->680 | None | None | 3229.2 |
| 0 | C3a | DONE | 6/6 | - | True | None | 0.2 |
| 0 | C3b | DONE | 4/4 | - | True | None | 0.2 |
| 0 | C4a | DONE | 5/5 | - | True | None | 0.5 |
| 0 | C4b | DONE | 5/5 | - | True | None | 0.6 |
| 1 | C2b | FAIL | 3/5 | 673->673 | None | None | 3115.9 |
| 1 | C2c | DONE | 4/4 | 673->680 | True | 162121a | 2092.5 |

- `PHASE_C1a.md` -> `.summaries/0.5/NIGHT_REPORT_C1a.md`
- `PHASE_C1b.md` -> `.summaries/0.5/NIGHT_REPORT_C1b.md`
- `PHASE_C1c.md` -> `.summaries/0.5/NIGHT_REPORT_C1c.md`
- `PHASE_C1d.md` -> `.summaries/0.5/NIGHT_REPORT_C1d.md`
- `PHASE_C2a.md` -> `.summaries/0.5/NIGHT_REPORT_C2a.md`
- `PHASE_C2b.md` -> `.summaries/0.5/NIGHT_REPORT_C2b.md`
- `PHASE_C2c.md` -> `.summaries/0.5/NIGHT_REPORT_C2c.md`
- `PHASE_C3a.md` -> `.summaries/0.5/NIGHT_REPORT_C3a.md`
- `PHASE_C3b.md` -> `.summaries/0.5/NIGHT_REPORT_C3b.md`
- `PHASE_C4a.md` -> `.summaries/0.5/NIGHT_REPORT_C4a.md`
- `PHASE_C4b.md` -> `.summaries/0.5/NIGHT_REPORT_C4b.md`

## NOT FINISHED

**3 of 13 rows are neither DONE nor committed.**

| item | pass | verdict | commit | why |
|---|---|---|---|---|
| C2b | 0 | PREFLIGHT | PRESERVED | the driver HALTED before dispatching C2b: tree is not clean at this item's start: .summaries/0.4/pre_dirty_pro |
| C2b | 1 | FAIL | PRESERVED | postcheck RED: bash -c 'ctest --test-dir build -R "Achievements:room:" 2>&1 | tail -4; postcheck RED: bash -c  |
| C2c | 0 | FAIL | PRESERVED | gate is None, not True -- the suite is not green |

Resume: `python3 hetero/lib/hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
