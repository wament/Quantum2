# Overnight queue -- all manifests

Started 2026-11-22T16:08:19Z   manifests: PHASE_B4.md

| pass | item | verdict | postchecks | tests | gate | commit | secs |
|---|---|---|---|---|---|---|---|
| 0 | B4b | FAIL | 1/5 | 608->608 | True | None | 2086.0 |

- `PHASE_B4.md` -> `.summaries/0.5/NIGHT_REPORT_B4.md`

## STOPPED

**B4b scored FAIL and the rescue rule refused: postcheck RED: bash -c 'test -f include/Simulator.hpp && test -f src/Simulator.cpp &&; postcheck RED: bash -c 'grep -q tests/test_simulator CMakeLists.txt && echo "the sim ; postcheck RED: bash -c 'test -f include/Simulator.hpp && ! grep -rn "SFML" include/Si; postcheck RED: bash -c 'test -f src/Simulator.cpp && ! grep -rnE "std::mt19937|std::r**

The tree is left exactly as the round left it. Nothing was reverted.
Decide, then resume: `python3 hetero_overnight.py --manifest <the manifests that did not finish> --cascade --retry-passes 1 --yes`
