# EVIDENCE — phase 0.5 evidence ledger (Blackjack2, branch `3.1`)

The ledger the `NEXT_STEPS.md` rows point at: measured evidence entries, **newest first**. `LEDGER.md` is the
orchestrator's append-only round log and is never edited here; `RESULT.md` is the coder's reply and is the
source of the entries copied below.

This file is opened **empty** for 0.5, deliberately: an evidence entry is a measurement, and no 0.5 round has
run yet. The first entry to be written belongs to `NEXT_STEPS.md` **A1** (the orchestrator repoint), whose
done-when is a measured one — `hetero_healthcheck.py` exit 0, and a smoke round's four handoff files present
under `.summaries/0.5/` with `.summaries/0.4/` untouched.

**Entry format** (copy it from 0.4's `EVIDENCE.md`): a dated heading, the quoted §11-style evidence line the
status tracker will carry, then the source (`RESULT.md:<lines>`) it was taken from, verbatim. Draft an entry
in `RESULT.md`; the planner writes it here.

## Current measured baseline (2026-11-16)

Suite **461/461**, 0 failed at `-j8` in `build/` (`ctest --test-dir build -N` → 461; the preset tree
`out/build/GCC 13.3.0 x86_64-linux-gnu` is stale at 458 — not the gate's directory); code HEAD `9a29148`
(branch `3.1`, last gameplay commit `b59d7de`); working tree **clean**; developer profile
`~/.local/share/blackjack/saves/player_profile.json` md5 `ac722a6ae5db5ebbde28fac94239fb09`, 1,460,686 bytes,
unchanged across the suite run; suite status **green, hermetic, flake-free**.

## §A/§B evidence entries

_None yet._
