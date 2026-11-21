# Overnight queue -- all manifests

Started 2026-11-21T10:49:06Z   manifests: PHASE_B1.md, PHASE_B2.md, PHASE_B3.md, PHASE_B4.md, PHASE_B5.md, PHASE_B6.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | B1a | DONE | 4/4 | - | True | None | 0.0 |
| 0 | B1b | DONE | 5/5 | - | True | None | 0.0 |
| 0 | B2a | DONE | 6/6 | - | True | None | 0.1 |
| 0 | B2b | DONE | 4/4 | - | True | None | 0.1 |
| 0 | B2c | FAIL | 6/6 | 553->559 | True | 8ba4cfb | 4276.5 |
| 0 | B3 | DONE | 5/5 | - | True | None | 0.0 |
| 0 | B4a | DONE | 4/4 | - | True | None | 0.0 |
| 0 | B4b | None | 0/0 | None | None | None | None |
| 0 | B4c | FAIL | 6/6 | 559->569 | True | bfbc6be | 6924.1 |
| 0 | B5a | FAIL | 5/6 | - | False | None | 0.1 |
| 0 | B5b | FAIL | 5/5 | 569->592 | True | 0b18560 | 2983.5 |
| 0 | B6a | DONE | 7/7 | 592->600 | True | c1e8c2c | 4229.3 |
| 0 | B6b | FAIL | 5/7 | 600->608 | False | None | 5473.2 |
| 1 | B4b | None | 0/0 | None | None | None | None |
| 1 | B5a | FAIL | 5/6 | - | False | None | 0.0 |
| 1 | B6b | FAIL | 7/7 | 600->608 | True | 7b32cd7 | 4283.5 |

- `PHASE_B1.md` -> `.summaries/0.5/NIGHT_REPORT_B1.md`
- `PHASE_B2.md` -> `.summaries/0.5/NIGHT_REPORT_B2.md`
- `PHASE_B3.md` -> `.summaries/0.5/NIGHT_REPORT_B3.md`
- `PHASE_B4.md` -> `.summaries/0.5/NIGHT_REPORT_B4.md`
- `PHASE_B5.md` -> `.summaries/0.5/NIGHT_REPORT_B5.md`
- `PHASE_B6.md` -> `.summaries/0.5/NIGHT_REPORT_B6.md`

## NOT FINISHED

**5 of 16 rows are neither DONE nor committed.**

| item | pass | verdict | commit | why |
|---|---|---|---|---|
| B4b | 0 | None | PRESERVED | no postchecks ran -- nothing measures this item's own goal |
| B4b | 1 | None | PRESERVED | no postchecks ran -- nothing measures this item's own goal |
| B5a | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'n=$(sed -n "/enum class AppMode/,/};/p" include/Game.hpp | gr |
| B5a | 1 | FAIL | PRESERVED | postcheck RED: bash -c 'n=$(sed -n "/enum class AppMode/,/};/p" include/Game.hpp | gr |
| B6b | 0 | FAIL | PRESERVED | postcheck RED: bash -c 'grep -q "Challenges never run inside the Daily" src/GameRende; postcheck RED: bash -c  |

Resume: `python3 hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
