# On-screen verification harness (Phase 0.4)

The headless-first contract deliberately leaves rendering untested, and that gap is how **U1** survived two audits by
code reading: reading `drawMenuItem` shows a gold row; only a **screenshot** shows that the gold row under the cursor
is not the row Enter will fire. These scripts close that gap. They run the **real binary** under `Xvfb`, drive it with
synthetic X11 input, and capture PNGs.

## Writing a new one

**Copy `_TEMPLATE.py` and fill in the checks.** It carries the eight rules every script obeys (no pixel literals,
world units, a size other than 1600×900, assert-don't-photograph, every probe paired with a control that must read
the opposite value, one script at a time, the real profile byte-identical, exit non-zero on any failure) in
**1,589 tokens**. Read the template plus **at most one** peer. A round that read this README and four peer scripts
whole spent **23,340 tokens — 10 % of its entire read — learning the pattern** (B6b, 2026-11-21, scored FAIL on
`read_budget` with every postcheck green). The template is the answer to that.

## Requirements

`Xvfb`, python-**xlib** (`python3 -c "import Xlib"`), ImageMagick `import`. `xdotool`/`scrot` are **not** installed on
this machine — that is why input is raw XTEST via python-xlib. The app itself is unmodified.

## Run

```bash
Xvfb :97 -screen 0 1600x1024x24 >/dev/null 2>&1 &     # if no X server is running
DISPLAY=:97 python3 tools/visual_check/harness.py     # menu, hover, resize, achievements, pause (row-name driven)
DISPLAY=:97 python3 tools/visual_check/check_u3_u11.py   # U3 + U11, measured from the binary's own row table (prints PASS/FAIL)
DISPLAY=:97 python3 tools/visual_check/check_shoe_code.py  # #4 shoe codes: entry row, guest shoe, code line, profile untouched (11 checks)
DISPLAY=:97 python3 tools/visual_check/check_daily_summary.py  # #4 the Daily's one-and-done: summary, copy, past-dailies list, replay (18 checks)
DISPLAY=:97 python3 tools/visual_check/check_replay_sizes.py  # A3 the Replay screens in WORLD units at 1600x900 / 1280x800 / 900x560 (31 checks)
DISPLAY=:97 python3 tools/visual_check/check_challenges.py  # B6b the challenge section + the exact Daily phrase, gold-pixel probe (10 checks)
DISPLAY=:97 python3 tools/visual_check/check_dashboard_hands.py  # C1d the Hands extremes, the Overview's completeness and the Profits smoothing caption, at 1280x800 and 900x560 (27 checks)
```

**Two app seams make the shoe-code check possible** (both exit before any window, and neither reads nor
writes a profile): `Blackjack2 --print-shoe-code=6x1234` prints a real 26-character token for a fresh
shoe, so the harness never re-implements the codec in Python (a second codec is a second table to keep
in step); `Blackjack2 --load-shoe-code=TOKEN` starts the guest shoe the code describes, which is the
only way to drive the import path under Xvfb — SFML cannot create an X input context there, so
`TextEntered` never carries unicode and the entry screen's typing cannot be driven synthetically (the
same limit `harness.seed_profile()` records for the name entry). The typing path is locked headlessly
in `tests/test_shoe_import.cpp` (`[ShoeImport][entry]`).

**Five scripts were retired on 2026-11-13** (U15) and now live in [`retired/`](retired/README.md):
`check_menu.py`, `check_u6.py`, `check_u12_click.py`, `check_mode_history.py`, `check_progress_tab.py`.
They navigate by **hard-coded row pixels**, so every feature that moves a menu row aims them at the
wrong row — the false-positive chase the user ended. They are parked for the post-slate suite revamp,
not deleted, and **must not be run as evidence** in the meantime. The two scripts above are the ones
that resolve rows by name; they are the template for the rewrite.

Screenshots land in `tools/visual_check/shots/` (git-ignored). Override with `BJ_SHOTS`, `BJ_REPO`, `BJ_BIN`.

**Run them ONE AT A TIME.** Every script captures the **root window** (`import -window root`), so it photographs the
whole display, not its own app. Two scripts launched concurrently each capture the *other's* window: the measured
regions land on a static frame, so "the title strip changed" reports **AE 0**, the layout strips land on the other
app's chart and report non-flat, and both scripts fail with a dozen unrelated-looking failures. Reproduced 2026-11-12:
`check_progress_tab.py` and `check_mode_history.py` run in parallel produced 9 and 3 failures respectively, and each
passed 100% when re-run alone. A parallel-launcher (or a backgrounded `&`) turns a green tree red.

## What each script proves

| Script | Proves |
|---|---|
| `harness.py` | **U1** selected ≠ hovered; **U2** pause panel at both sizes; captures the U3/U11 shots. Its navigation is now row-name driven (`--print-layout`) — the literals it used to carry are what voided its own U3/U11 evidence (see the `--print-layout` section), and the *measuring* of U3/U11 lives in `check_u3_u11.py` |
| `check_shoe_code.py` | **#4 shoe codes (milestone 2b)** — 11 checks, every row resolved BY NAME from `--print-layout`, no row pixel in the file. The dump resolves `LoadShoeCode`; clicking it opens the entry screen (row-slot AE **1483**, with a no-input re-capture at AE **0** as the stability control) and Escape returns it (AE **8539**); a real token from `--print-shoe-code` starts a GUEST shoe on the felt (band mean rgb **0.063 / 0.297 / 0.196** — green dominates); the pause panel's code line is measured as band luma **0.1806** for the guest against the **Daily's 0.1278** with AE **4998** — the Daily is the drift control, so a probe that reports ink on every screen cannot pass; the saved profile is **byte-identical** across the guest run (1873 → 1873 bytes); and a corrupted code exits **2** with the decoder's reason and opens no window |
| `check_daily_summary.py` | **#4 the Daily's one-and-done screens** — 18 checks, every row resolved BY NAME from `--print-layout` (sections `dailysummary`, `dailyhistory`), no row pixel in the file. The headline is the reported defect: clicking the Daily row on a **scored** day opens the **summary** (date-line band luma **0.1186** vs an empty-band control of **0.0813**) and deals **no shoe** — the felt band reads rgb **0.078 / 0.078 / 0.118**, not green. Then: the summary's detail line (**0.1379**), the hover pill landing in the **History** row's own slot (**0.1113 → 0.1606**), clicking it opening the list (slot0 **0.0813 → 0.1167**, AE **1612**), the list's first two rows landing at the dump's y (**0.1036 / 0.1044**) with **slot9 empty at 0.0813** as the control, Escape returning to the summary, the **Replay** row opening the recorded shoe (felt rgb **0.059 / 0.196 / 0.118** — the replay's table fills the window), the copy key firing (the run log carries the copy line — no `xclip`/`xsel` here, so the clipboard's contents are unreadable and the text itself is locked headlessly), the visit booking **nothing** (`dailyHistory` / `dailyLastPlayed` / `dailyStreak` / `dailyShoes` unchanged), and slot1 at **900×560** measured through the letterbox at the **1600×900** table's y (**0.1486**). Proven non-vacuous by breaking the code: restoring the old defect (a scored day deals yesterday's shoe) turns **9 of 18** red with the felt at rgb **0.063 / 0.297 / 0.196**; stubbing `openDailyReplay()` turns **C8 alone** red (17/18) |
| `retired/` (5 scripts, retired 2026-11-13) | **Retired, not green.** U1, U2, U6, U12 part 1, MS1 and the Progress tab (IDEAS #6) lose their on-screen evidence until the post-slate suite revamp. Each script's hard-coded literals and what to keep in the rewrite are listed in [retired/README.md](retired/README.md) |
| `check_u3_u11.py` | **U3 + U11, measured** — 38 checks, all from the binary's own row table. **U11**: hovering a row changes pixels inside that row's slot and **0 px** in every neighbour's, at 1600×900 / 1280×800 / 900×560; the pill's measured centre lands on the clicked row centre (offset −0.6…−1.1 world px); the pill is 37–38 px on a 40 px pitch, so it fits its slot; and the OLD basis (raw window pixel 460, written to mean Achievements) lands on world y 525 at 1280×800 and lights **GameRules** (AE 6247) and on world y 770 at 900×560, where it lights **nothing** — the drift control. **U3**: on the Achievements list (12 rows, last at world y 756) and the Custom Game Rules list (7 rows, last at 474) the ink gap to the footer is 78–85 px and 279 px against a layout promise of 12, with the footer's own ink within 3–7 px of the layout's world y — measured at both 900×560 and 1600×900 windows. Baseline-ink guard on every size, so a dead window cannot pass |
| `check_replay_sizes.py` | **A3 — the Replay screens in WORLD units, at 1600×900 / 1280×800 / 900×560** — 31 checks, no invented pixel: the navigation's first hop is the main menu's `ReviewHistory` row resolved **BY NAME** from `--print-layout=1600x900`, and the second hop is the Replay list's own **row 0** at world `x=(kListLeftX+kListRightX)/2=650`, `y=kRowTopStart+kRowHeight/2=140` — `ReplayLayout`'s four constants, mapped through each window's letterbox (`historyRowTop()` is size-independent in BOTH bases, so the click opens the PLAYING screen before and after the fix, which is what lets R1–R4/R7–R9 show the difference). The bands are cropped in **world** units through `resizeView`'s letterbox, so a screen that shrinks with the window cannot pass. Measured green with the conversion in place: R1 table bottom-right rgb **0.090/0.169/0.141** (table green, not the 0.078/0.078/0.118 backdrop), R2 panel interior rgb **0.059/0.059/0.098** (panel navy, one step under the backdrop in every channel), R3 the control bar's white status line r **0.137** at world y 826 (the fill is sf::Color(20,20,30) — identical to the clear — so the line is the only probe for the bar), R4 slider track rgb **0.161/0.170/0.199** at world y 750–766 (the discriminator is "not green": the track is drawn over the table), R5 the list's scroll track spanning world y 120–900 — top rgb **1.000/0.843/0.000** gold thumb, bottom **0.235/0.235/0.314** track grey, R6 row 0 luma **0.1108**, R7 the legend's right edge at world x 1530 (left r **0.212** glyphs, right r **0.078** bare bar — a luma probe cannot tell these apart), **R8 the step-summary line at world y 720 counted as GOLD PIXELS: 328 / 214 / 115 at the three sizes** (the summary text is sf::Color(255,215,0) and nothing else on these screens is gold — the ink probe this replaces read luma 0.1804 against bare table green at ~0.14–0.16, already above INK 0.095, so it passed on a band with no summary in it), R9 the drift control (the same R1 band on the main menu reads **0.078/0.078/0.118**, NOT table green), R10 the visit books nothing. **Proven non-vacuous by breaking the code**: `git stash push -- src/Replay.cpp src/ReplayView.cpp` (keeping the header, the test and this script so the build still compiles) turns **14 of 31 red at 1280×800 and 900×560** — R1/R2/R3/R4/R5/R7/R8 at both sizes, with every PLAYING band reading the bare backdrop **0.078/0.078/0.118** and R8's gold count reading **0** — while the list checks (R0/R5-top/R6) and the 1600×900 column stay green, which is exactly the reported defect: at 1600×900 window pixels and world units coincide, so the old harness could never see it |
| `check_challenges.py` | **B6b — IDEAS.md #7's challenge section and the exact Daily phrase, on screen** — 10 checks, no row pixel: the main-menu `Achievements` row is resolved **BY NAME** from `--print-layout`, and the section band is derived from the dump's own `ach` rows (`last row + one pitch` → `ach/-1/footer`), i.e. the band the renderer derives from the SAME `ListLayout`, so the 12-row `ach` pitch the dump emits is untouched by the feature. C2 opens the screen (title-band ink **2243** px, row-slot AE **29500**, with a no-input re-capture at AE **0** as the stability control); C3 the section band carries ink (**600** px); **C4 the phrase is counted as GOLD PIXELS — 155 at 1600×900** (gold = r>0.9, g>0.8, b<0.35, never band luma: the achievement title is gold at world y 40 and the phrase sits on the footer line at world y 872, so a luma probe on that band reads the felt); C5 the drift control (the same left-footer band, world x 40–760, on the MAIN MENU reads **0** gold — a probe that reports gold everywhere cannot pass); C6 a no-input re-capture of the section band diffs **AE 0**; C7 the section and the phrase survive **1280×800 (ink 279, gold 1) and 900×560 (ink 163, gold 5)** through the letterbox; C8 the developer's real profile is **byte-identical** (2019702 → 2019702 bytes, temp `$HOME` via `harness.seed_profile()`). **Proven non-vacuous by breaking the code**: comment out the phrase draw in `src/GameRenderer.cpp::drawAchievementList`, rebuild, and **C4 reads 0 gold** (and C7's two size checks with it) while C1/C2/C3/C5/C6/C8 stay green — the probe measures the phrase's own glyphs, not the footer band's backdrop. Restore it and it goes green again. Run ONE script at a time on `:97`; never press Escape at the main menu |
| `check_dashboard_hands.py` | **C1d — the Hands tab's extremes, the Overview's completeness and the Profits smoothing caption, on screen at 1280×800 and 900×560** — 27 checks, no row pixel: the dashboard entry row is resolved **BY NAME** from `--print-layout` (`Statistics`), one Right lands on Hands, and every crop is a **world** rectangle through `world_to_screen()` — the bands are `PresentationLayout::handsLayout`/`overviewLayout` mirrored as the documented literals (the A5 precedent), so a row hand-placed outside its box goes red. The fixture is the headless case's: 4 winners, 3 losers and two streak rows across 4 groups = **13 lines**. H1 the row band carries the group headings' **gold ink (337 px at 1280×800, 127 at 900×560)** — the headings name the history the builder read, so the panel states which mode it read (rule 4); **H1b each heading owns its own slot (70/92/90/85 px at 1280×800, 29/25/32/41 at 900×560)** — the overlap the C1a defect class names; **H2 the two streak rows' own pale-yellow ink in THEIR OWN slots (125/112 px at 1280×800, 49/54 at 900×560)** — the streak bet-sum line is drawn in an ink no other row uses, and the headings' gold does not satisfy that predicate (0 px in the first heading slot), so the probe cannot be reading a heading; **H3 the drift control — the same world band on the Overview tab reads 0 gold** at both sizes; H4 the Profits caption carries its own grey ink (**105/30 px**) and **clicking the graph pane changes it (AE 673431 / 436565)** — the mode + window are on the panel, not in a tooltip — with a **no-input re-capture at AE 0** as the stability control; H5 all of it at 1280×800 and 900×560 through the letterbox, never the 1600×900 design size; H6 the developer's real profile is **byte-identical (2060404 → 2060404 bytes)**, temp `$HOME` via `harness.seed_profile()`. **Proven non-vacuous by breaking the feature**: stub `StatsDashboard::handsRows()` to return the OLD last-10 list (one row per round, one group, no streak rows), rebuild, and **10 of 27 go red** — H1b at lines 5/9/11 and both H2 streak probes at **both** sizes — while H1 (one heading still draws gold), H3, H4 and H6 stay green. Restore and it is 27/27 again. Run ONE script at a time on `:97`; never press Escape at the main menu |

## A fifth trap: a hand-authored profile must write EVERY nested required key

`check_mode_history.py` seeds a profile with career + Daily + tournament shoes. Its first version wrote
round records with only `timestamp` / `runningCount` / `playerHands` / `dealerCards` — and the app opened
on the **name-entry screen**, because `from_json(RoundRecord&)` reads all six of its fields with `j.at()`
(`trueCount` and `cardsRemaining` were missing), the throw propagated to `PlayerProfile::load`, and the
loader's recovery is *"relocate the file, start fresh"*. The profile was gone before the first frame drew,
so every screenshot in the run showed the same unrelated screen and every crop compared **0**.

That is B24's **stated limitation**, live: the `jsonOr*` guards cover the top-level fields; nested reads
(`RoundRecord`, `HandOutcome`) are still strict. Two consequences for anyone writing a scenario:

1. Seed complete nested records, or the app silently starts from an empty profile.
2. **Check the run log for `Corrupt profile ... relocated` before trusting a black/blank/unexpected
   screenshot.** The symptom here was a plausible screen, not a crash — the same shape as README trap 2.

## A sixth trap: cropping in **window pixels** while the app draws in **world units**

`Game::gameView` is a **fixed 1600×900** rect whose viewport is letterboxed into the OS window by `resizeView()`. Window
pixels and world units therefore coincide at exactly **one** size, 1600×900. The first version of
`check_progress_tab.py` cropped in window pixels — the same coordinate-basis error as the defect it was written to
catch (U14). The result is the worst shape a check can have: **11 checks passed at 1600×900 and proved nothing about
any other size**, one "failed" at 900×560 by measuring the panel's own bottom edge, and the 1280×720 checks were
vacuous (they measured a band of empty backdrop and reported flat, which is what a pass looks like).

Crop in **world** space and map through the letterbox:

```python
WORLD_W, WORLD_H = 1600.0, 900.0

def view_rect(Wp, Hp):                      # resizeView's letterbox, in pixels
    wr, vr = Wp / Hp, WORLD_W / WORLD_H
    if wr > vr:
        s = vr / wr
        return ((1 - s) / 2 * Wp, 0, s * Wp, Hp)
    s = wr / vr
    return (0, (1 - s) / 2 * Hp, Wp, s * Hp)
```

Two corollaries, both of which cost a run:

1. **A design constant that reaches the right edge by design is not an overflow.** The active tab's underline is
   `tabWidth - 12` wide with a 6px inset, so it ends at x=1594 of 1600 at every size. A right-edge crop that includes
   the underline band reports 2 colours and reads as "the fourth label is off-screen". Crop the label band only.
2. **Never crop at a y that depends on font metrics.** The underline sits at `tabTop + text.getLocalBounds().height + 4`;
   guessing that height put a strip 8px below the underline and made a passing check look like a failing one. Pick a
   probe whose position is a pure layout constant — the dashboard's footer hint is at world `h − 24`, which is 191px
   apart in pixels under the two bases, so it is a sharp coordinate-basis test at 900×560.

**Prove the check is non-vacuous.** Restore the pixel basis in `StatsDashboard::worldDrawSize` (one line), rebuild, and
watch 4 of the 21 checks go red. A check that passes both ways is measuring nothing.

## Measuring pixels, not just looking at them

`check_u12_click.py` diffs a region with `compare -metric AE`. Three traps it hit while being written, each of which
makes a broken check look like a passing one:

1. **`compare` prints the metric on stderr and exits 1 when the images differ.** Parsing stdout yields nothing, and
   `check=True` throws on a legitimate difference. Parse `stderr`, do not check the return code.
2. **Derive crop regions from the layout constants; never guess them from a screenshot.** Rows guessed by eye put
   pane 0's crop on the bottom edge of its title (so it did change) and panes 1 and 2 into **blank panel background**,
   where they compared **0 forever** — "unchanged", the exact result the assertion wants. The rows are now computed
   from the same `Constants::Hud` values `HUD::leftPanelCharts()` uses.
3. **Prove a crop can go non-zero before trusting that it goes to zero.** A check that has only ever reported 0 is
   indistinguishable from a check pointed at empty space.

Also: standing settles a round but leaves it in `Cleanup` — **`R` is required to reach the next round.** A round loop
without `R` runs exactly one round, so the graphs stay near-empty and a data-dependent assertion is silently vacuous.

## Ask the binary which row is which — `--print-layout`

**Rule: a harness script must never contain a row pixel.** It must ask the running binary for the row
geometry and look rows up **by name**.

```bash
./out/build/'GCC 13.3.0 x86_64-linux-gnu'/Blackjack2 --print-layout=1600x900
# main	7	Achievements	500.00      <- section, index, KEY, y in WORLD units
# rules	-1	footer	774.00          <- index -1 is a non-row marker (title / footer)
```

`include/LayoutDump.hpp` prints the same tables the renderer draws from and the hit-tests read
(`mainMenuItems()`/`mainMenuRowYAt()`, `pauseMenuItems()`, `gameRuleRows()`/`gameRulesLayout()`,
`achievementListLayout()`), and `tests/test_layout_dump.cpp` locks the dump to those tables, so the
harness, the renderer and the suite cannot drift apart. `harness.py:layout()` parses it, `row_y()`
resolves a row by name and raises rather than clicking a guess.

Why: the first version of `harness.py` carried literals — `460` was Achievements in the 8-row menu it
was written against. `mainMenuItems()` gained Daily Challenge and Tournament, `460` became Tournament,
and the screenshots named `12a_achievements_900x560` **photographed the tournament screen while claiming
to verify U3's Achievements reflow**. Every U3/U11 on-screen claim built on those shots was void; the
re-verification is `check_u3_u11.py` (38/38). The title-strip gold-pixel probe on the new `12a` shot
(389 px, identical to the verified Achievements shot) is what proves the navigation lands now.

Two more rules from the same pass:

* **Measure a row's SLOT, not its hover BAND.** The band is `RowBand{y, 30, 250}` — 60px tall on a 40px
  pitch, overlapping its neighbours **by design** (nearest centre wins, so clicking stays unambiguous).
  Cropping the band for "only this row changed" makes the hovered row's own pill (measured 38px) count as
  neighbour damage: 9 false failures. Crop `pitch/2` about the centre, with the pitch read from the dump.
* **A diff of two shots needs a third check: is the window alive?** Every U11 number is a diff, so a dead,
  occluded or *someone else's* window produces a wall of zeros — which is what happened when a second
  instance of the script ran against the same display. `check_u3_u11.py` asserts the baseline carries
  menu ink (5,092–13,524 non-backdrop px) before trusting any zero.

## Four lessons that cost time — read before writing a new scenario

1. **Navigate by clicking the row the renderer draws, not by pressing arrows.** `Up`/`Down` **wrap** through the menu,
   so "press Up 20 times" is not deterministic navigation — it landed on Game Rules, then opened it, and the pause-menu
   screenshot came out as the main menu. Clicking also exercises the U11 hit-test on every transition, which is a bonus.
2. **`Escape` at the main menu closes the window.** A script that presses Escape "to go back" kills the app and the next
   screenshot is pure black. Escape at the table *pauses*; Escape during `OfferInsurance` *declines insurance*.
3. **A 0 bet cannot be confirmed, and `OfferInsurance` swallows H/S.** Raise the wager (`Up`) before `Right`, and if the
   dealer's up card is an Ace the round sits in `OfferInsurance` — every `h` press is ignored until it is declined.
   Clicking the pause panel's Resume row is safe in both cases: it only acts in `Paused`, and a left-click in the
   middle play band is inert during `PlayerTurn`.
4. **A string reaching `sf::Text` must be ASCII, or built as `sf::String(U"…")`.** The first U1 build drew `›`
   (U+203A) as the hover marker and the screenshot showed **tofu boxes** — plural, which is the tell. The cause is
   **not** a missing glyph: `assets/fonts/noto/NotoSans-Regular.ttf` has U+203A (`guilsinglright`, verified with
   fontTools). SFML 3 decodes `std::string`/`const char*` as **ANSI through `std::locale`**
   (`SFML/include/SFML/System/String.hpp:173`), so the UTF-8 bytes `E2 80 BA` become three code points and the
   U+0080 in the middle has no glyph. Fixed as **U13** (ASCII `>` for the marker; the `↑ ↓ ← →` in
   `Game::bettingControlsHint()` and the `•` in the name-entry hint replaced — the arrows *are* genuinely absent from
   the Noto cmap). Locked by test **#326** (`isSfmlSafeAscii`). **If you need a non-ASCII label, pass
   `sf::String(U"…")` / `std::u32string`, never a UTF-8 `const char*`.**
5. **A screenshot shows *what* is broken, not *why*.** The "font lacks the glyph" explanation above was inferred from
   a screenshot and was wrong; it sat in the docs until the cmap was actually checked. Test a suspected cause against
   the artifact (font cmap, library header) before writing it down.

The harness runs under a **temp `$HOME`** seeded with a named profile — B17's hermeticity rule applies to manual runs
too, so the developer's real `~/.local/share/blackjack/saves/player_profile.json` is never touched. The seeded name
also skips the U7 name-entry prompt, which synthetic keys cannot drive (SFML under Xvfb cannot create an X input
context, so `TextEntered` never returns unicode).
