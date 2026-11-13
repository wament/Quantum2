# Retired on-screen checks — reimplement after the 0.5 slate

**Retired 2026-11-13, by the user's decision.** These scripts navigate by **hard-coded pixel values** —
row `y` literals copied out of `mainMenuItems()` at one moment in time. Every feature that adds, renames
or moves a menu row silently aims them at the wrong row, so they produce **false-positive failures that
get chased down after every new feature**, and false-positive *passes* too: a script that clicks a
non-existent row and asserts nothing cannot tell you the screen changed.

> "We are frequently adding new features that skew the stale tests and present false positive test
> failures we are chasing down after every new feature. After these new ideas are implemented we can go
> through and reimplement the frozen tests. It would give us an opportunity to revamp the test suite."

They are **parked, not deleted**: each one encodes a real check that the headless suite cannot make (it
cannot construct a `RenderWindow`), and the rewrite should keep the measurement method and replace only
the geometry.

## The rule they broke, and the rewrite's acceptance criteria

1. **Resolve rows by NAME, never by literal.** `harness.layout()` runs `Blackjack2 --print-layout`
   (`include/LayoutDump.hpp`) and `harness.row_y(rows, section, key)` returns the row's world `y`;
   `harness.world_to_screen(W, H)` maps it to a window pixel at the window's **current** size. A literal
   row `y` is a photograph of a table that moves.
2. **Assert, don't just capture.** A script that ends in `return 0` after taking screenshots is not a
   test. Print `PASS`/`FAIL` per check and exit non-zero on failure.
3. **Prove non-vacuity.** Break the rule the check guards and watch that check go red, in the same
   session. `check_u3_u11.py` is the model (its drift control measures the *old* basis and reports where
   it lands).
4. **Keep the stability control.** A no-key re-capture that must diff **0** is what makes a non-zero diff
   mean something.
5. **Measure in world units, at ≥2 window sizes**, with a baseline-ink guard so a dead window cannot pass.
6. **One script per display instance** — every script captures the root window, so concurrent runs
   photograph each other (reproduced 2026-11-12: 9 and 3 spurious failures).

## What is parked here, what it used to prove, and what to keep

| Script | The literals it carried | What it proved (keep this in the rewrite) |
|---|---|---|
| `check_menu.py` | window px `(800, 460)` = "Achievements"; `(450, 286)` at 900×560 (a **window** pixel whose world `y` ≈ 460.6 — below the last row, so it highlights nothing) | Nothing. It captured two shots and `return 0`ed — **U15**, and the reason it was never seen to fail. The rewrite must assert: hovering paints the pill + marker glyph, and the keyboard-selected row stays gold and distinct |
| `check_u6.py` | `(800, 220)` = Play Game; `(800, 360)` = pause panel's Resume | **U6**: a 3+ card fan centred on the seat with more than a sliver of each card, and hand totals on dark pills legible over the felt. Keep the shots; drive the rows by name |
| `check_u12_click.py` | `(800, 220)` = Play Game | **U12 part 1**: one click on the Bankroll pane changes **only** that pane's title strip (AE 947 / 0 / 0), and `G` switches the two still-per-shoe panes while the already-session pane stays 0. Its pane rects are **derived from `Constants::Hud`** — that part is sound, keep it |
| `check_mode_history.py` | `ROW_DAILY_Y = 260`, `ROW_REVIEW_HISTORY_Y = 380`, `ROW_TOURNAMENT_Y = 460` | **MS1**: the menu rows carry their aggregates (`Daily Challenge (streak 5)`, `Tournament Mode (2 runs, best stage 4)`), the history-list title strip names the source, and `Tab` switches which history the list shows — Career→Daily 4101, Daily→Tournament 4391, Tournament→Career 3626, with a no-key re-capture at **0** and a third `Tab` landing pixel-identical to the first Career frame (the cycle wraps). The title-strip diff method and its stability control are the good kind |
| `check_progress_tab.py` | `STATS_ROW_DESIGN_Y = 580.0` | **Progress tab (IDEAS #6)**: two charts, each labelled with the axis it shows; `Up`/`Down` moves the **Source** title and leaves **Scope** at AE 0; `S` moves Scope and leaves Source at AE 0 — the two axes are independent controls, measured; the chart bands stay **disjoint** at 1600×900, 1280×720 and 900×560; four tab labels fit at every size; the panel lays out in **world units**. 21 checks, all proven non-vacuous. It **found U14**. Keep every measurement; replace only the row geometry |

## Consequence of retiring them (be honest about this in the docs)

The on-screen evidence for **U1, U2, U6, U12 part 1, MS1 and the Progress tab (IDEAS #6)** is now
**retired, not green**. The headless suite (435 tests) still locks the pure layers behind each of them —
the geometry math, the state machines, the data layer — and a grep confirms **no C++ test hard-codes a
row pixel value** (`== 460`, `== 580`, `== 260`, `== 380`, `== 220`, `== 360`: zero hits), so the
false-positive class lives only in these scripts.

## Not retired, and why

* **`harness.py`** — navigation is row-name driven (`layout()` / `row_y()` / `hover("Achievements")`).
  The `460` inside it is a **deliberate drift control**, commented as the pre-U11 basis, not navigation.
* **`check_u3_u11.py`** — 38 checks, every row resolved by name from the dump, with a baseline-ink guard
  on every size. This is the template the five above should be rewritten against.
