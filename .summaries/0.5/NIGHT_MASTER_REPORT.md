# Overnight queue -- all manifests

Started 2026-11-22T23:02:37Z   manifests: PHASE_C1a.md, PHASE_C1b.md, PHASE_C1c.md, PHASE_C1d.md, PHASE_C2a.md, PHASE_C2b.md, PHASE_C2c.md, PHASE_C3a.md, PHASE_C3b.md, PHASE_C4a.md, PHASE_C4b.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | C1a | NO-MEASUREMENT | 0/0 | None | None | None | None |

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

## STOPPED

**C1a scored NO-MEASUREMENT and the rescue rule refused: the driver exited 1 in 25.9s, appended no record to PHASE_METRICS.jsonl and printed no cause line**

The tree is left exactly as the round left it. Nothing was reverted.
Decide, then resume: `python3 hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
