# EVIDENCE — phase 0.5 evidence ledger (Blackjack2, branch `3.1`)

The ledger the §11 rows point at: measured evidence entries, newest first. `LEDGER.md` is the orchestrator's
append-only round log and is never edited here; `RESULT.md` is the coder's reply and is the source of the
entries copied below.

## Current measured baseline

Suite **461/461**, 0 failed at `-j8` in `build/` (`ctest --test-dir build -N` → 461; the preset tree
`out/build/GCC 13.3.0 x86_64-linux-gnu` is stale at 458 — not the gate's directory); code HEAD `838ad65`
(branch `3.1`, last gameplay commit `b59d7de`); developer profile
`~/.local/share/blackjack/saves/player_profile.json` md5 `ac722a6ae5db5ebbde28fac94239fb09`, 1,460,686 bytes,
unchanged across the suite run; suite status **green, hermetic, flake-free**.

## §11 evidence entries

### B9 — Logger flush-per-record, StreamLog half (2026-11-16)

> §11 B9 (Logger flush-per-record): the StreamLog half is now locked by
> `tests/test_logger.cpp:121-201` — three `[Logger][B9]` cases named `B9 stream: …`
> (ctest #359/#360/#361) that drive `Logger::info()/warn()/debug()` through
> `std::cout`'s swapped streambuf and assert the composed payload lands in the sink
> synchronously at the semicolon. Red under the `std::endl` -> `"\n"` probe at
> `src/Logger.cpp:37` (#359/#360/#361 + the pre-existing #356/#358 fail), green with
> `std::endl` restored; suite 458 -> 461, 0 failures, profile md5 unchanged.
> Test-only: `git diff -- src/Logger.cpp` empty.

Source: `RESULT.md:164-173` ("The §11 evidence line I would write (NOT written — planner's job)").
It was drafted by the B9 round and never written into any ledger; it is recorded here verbatim.
