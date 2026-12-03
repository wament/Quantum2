# RESULT: D8c -- counting-drill screen layout redesign + the guard's blind spot closed

## The screen

The Counting branch owns a whole screen: a text panel, a dealer card, three seat bands, a count
box, a prompt-ask line, five prompt tiles and an authored switch. Before this round each band
was authored as its own fraction of the world, so they landed on each other:

- the panel emits NINE lines mid-shoe (`countingLineYAt(i) = h*0.30 + i*34`, last at 542 at 900)
  while the seat band's top was `max(PLAYER_Y, h*0.30 + 34*7 + 20)` -- a SEVEN-line assumption
  (528);
- the dealer card was pinned ABOVE the seats (`dealerY = bands[0].position.y - cardEdge*0.75`),
  i.e. inside the panel -- it drew on top of four text lines;
- the count box was `countingBoxYAt(2,h) + 26` = 576..654, INSIDE the seat band (528..726) --
  straight over the seat cards;
- the ask line at `boxes[0].position.y - 26` landed inside the box's frame;
- the `drill_npc_prompt` switch (0.70..0.90 of the world = 630..810) sat ON TOP of the fifth
  prompt tile (744..793).

## The fix: ONE stack, solved from the world height and the panel's OWN line count

`StrategyTrainer::CountingStack` (include/StrategyTrainer.hpp, src/StrategyTrainer.cpp) solves
the screen once: panel -> dealer -> seats -> count box -> ask -> tiles, top-anchored, every band
scaled by `h/WINDOW_HEIGHT` so the ratios hold at 1600x900 and 900x560. The panel's line count
is DATA, read from `countingScreenLines()` -- the same accessor the screen draws from -- so a
3-line shoe-end panel and a 9-line mid-shoe panel both lay out clean. The whole stack is 707
design units: 707 of 900 at 1600x900, 440 of 560 at 900x560.

`countingLineYAt`, `countingBoxYAt`, `countingSeatRects`, `promptBoxes` and the draw site all
read the stack -- no band authors its own fraction again. The drill's card is 1.25x the table's
64 scaled with the world, not the fixed 2x (128) that made the table too tall for the screen
(`drawCardAt` gained a scale parameter; the Basic Strategy branch keeps 2x). The switch's
authored fractions moved to 0.764..0.798, the band below the tiles.

No test pinned a counting y-number: the accessors ARE the source of truth (the dump resolves
`count` by index 1 and `reveal` by the last index), so the geometry was free to change.

## The guard's blind spot -- the part that matters more than the fix

The guard scored this screen GREEN while it was this broken. Its `counting` section modelled
only the TEXT rows, and every defect above is **text-over-card**. The collision case skipped
every row with `isText == false`, so cards and filled panels were invisible to it.

Fixed by making them first-class: `GuardKind { Text, Card, Frame }` plus an `owner` field
(include/TextOverlapGuard.hpp). The collision case now asserts text-vs-text (the original),
text-vs-card, card-vs-card, text-vs-frame and frame-vs-frame; a frame's own rows name it as
their `owner`, so the count box's three lines are not a collision of the count box. Rows that
are neither text nor card nor frame stay decorative (a tick, a swatch) and join nothing, so no
existing registration became a false positive.

The screen's cards reach the guard through `StrategyTrainer::countingCardRects()` -- the SAME
fan math `draw()` renders with, so the screen and the guard cannot disagree (rule 7). Registered
now: `card_N`, `dealer_label`, `seat_name_N`, `count_box` (Frame), `npc_switch` (Frame),
`prompt_box_N` (Frame, was decorative).

RED-THEN-GREEN, proven: with `dealerTop` shoved 100 units back into the panel the case fails and
prints `COLLISION section=counting key=reveal key=dealer_label ... overlap=12.31 units /
UNRESOLVED` at all three sizes; restored, it is green. A check that cannot fail is not a check.

## The two root causes under the five collisions

The five collisions were symptoms. Two causes generated them, and both are the project's
named defect class -- a band authored as a fraction of the world, measured against text that
does not scale.

**1. Unscaled text against scaled bands.** Every string on the screen was a fixed pt literal
(24 heading / 15 body / 16 dealer / 14 seat name) while every band was a fraction of the world.
At 1600x900 that is invisible. At 1024x640 the bands shrink to 0.711 and the text boxes do not
move, so the pitch collapses under the line box and the count box's frame climbs over the seat
names (measured: 1.97 units of overlap at 1024x640). The stack now authors the SIZES
(`headingPt / bodyPt / labelPt / seatNamePt / boxPt / askPt`, each `max(floor, pt * scale)`) and
derives **every gap from the two boxes it has to clear** using the shipped noto line box
(1.362 * pt). No gap is a bare magic number any more, and the guard measures the same scaled
sizes, so the two cannot disagree.

**2. The panel's line count was a constant.** The seat band's top assumed SEVEN lines; the
mid-shoe panel emits NINE. The line count is now DATA read from `countingScreenLines()`, the
pitch is derived from the space the rest of the stack leaves, and past the pitch floor the panel
**clips** (`visibleLines`) -- an omitted line is a line the screen says it omitted, never a line
that overlaps its neighbour.

## The guard's TWO blind spots, and the proof each check can fail

The guard scored this screen green while it was this broken. Two independent reasons:

1. **Text-only comparisons.** Every row with `isText == false` was skipped, so cards and filled
   panels were invisible. Fixed with `GuardKind { Text, Card, Frame }` + `owner`.
2. **State-gated registration.** The count box and its rows were registered
   `if (StrategyTrainer::quizActive())` -- which is **false in a headless test**. The box, the
   very "input box" the vision pass kept flagging, was never in the guard at all. Its rows also
   read the wrong strings (`countingScreenLines()` at size-4/-3/-2 -- the panel's lines, not the
   box's). Now registered unconditionally from `quizLines()`, the accessor the draw site uses.

Each check is proven to fail, because a check that cannot fail is not a check:

- shoving `dealerTop` 100 units back into the panel prints
  `COLLISION section=counting key=reveal key=dealer_label ... overlap=12.31 units / UNRESOLVED`
  at all three sizes;
- narrowing the seat-name/count-box gap from 25 to 8 prints
  `COLLISION section=counting key=seat_name_0 key=count_box kind=text kind=frame ... overlap=11.75 units / UNRESOLVED`
  for all three seats -- and the SAME narrowing scored **green** before blind spot 2 was closed.
  That is the direct evidence the fix matters.

Registered on the counting screen now: `card_N`, `dealer_label`, `seat_name_N`, `count_box`
(Frame), `npc_switch` (Frame), `prompt_box_N` (Frame, was decorative), `tool_title`,
`branch_name`. The last two are drawn by the chooser-level code *above* the branch, which is
why the guard had never seen the "PRACTICE TOOL" title colliding with the panel at 900x560.

The `drill_npc_prompt` switch: the stack fills the world from the top down and at 900x560 it
fills it to 0.99 of the height, so NO band is left under the tiles at the readability floor --
the switch cannot go below the tiles. It moves to the TOP-RIGHT corner instead
(src/ValueControl.cpp, `drill_npc_prompt`: x 0.80..0.86, y 0.100..0.135). The panel is 0.44*w
wide centred on cx, so its right edge is 0.72*w; the centred title is ~0.21*w wide. x 0.80 is
clear of both at every size, and y 0.10..0.135 is the band the title occupies vertically but
never horizontally. The guard's `npc_switch` Frame row proves every text row stays clear of it.

## Visual confirmation

`tools/visual_check/shots/qa_counting_drill_1600x900_crop.png` and `..._900x560_crop.png`,
read by eye after the fix: title block, nine panel lines, the dealer card in its own band with
"Dealer shows - 8" under it, three seat bands with cards and names, the count box below the
seats, the H/D/S/P/R tiles at the bottom, the NPC switch clear at the right. No text on a card,
no box on a card. The single-screen vision run scores **PASS, critical=0 minor=0 at both sizes**
(it scored critical=2 at 1600x900 before the round started).

## The four named follow-ups, closed

The follow-up door (`overlapGuardFollowUps()`) is now **EMPTY** -- every entry is fixed, and an
unnamed collision would be UNRESOLVED, so green means clean, not quiet.

- `simlab:history_header` / `history_aggregate` -- the header was a 22 pt UNSCALED literal over
  SCALED rows (1.2 units of overlap at 1024x640); it is drawn scaled now (src/GameRenderer.cpp:2314)
  and the guard measures the scaled size.
- `rules:Double After Split` / `rules:widest_value` -- the two column widths were stale hand
  measurements (198.5 vs a 200 advance; 273.6 vs 277). Now the measured advances plus a margin
  (include/PresentationLayout.hpp:398-416). No test pinned the literals; the tests compose them
  symbolically, and the guard's width case measures them.

## Two MINORs the gate reported that are NOT defects (recorded so nobody "fixes" them)

- "Typo/grammar in stage label 'No start the next stage'" -- the string is
  `"N: start the next stage"` (src/Game.cpp:2604), the key hint for the N key. The model read
  the key name "N:" as the word "No". Correct as shipped.
- "Green line shows developer/placeholder copy 'the panel read the career history / no hands
  recorded'" -- that is the Hands tab's honest empty-state sentence, the rule the tab states in
  its own comment (:1136, "An empty panel must say what it looked at, not be silent"), and it is
  pinned by tests/test_stats_batching.cpp:515/:526. Intentional.

## Still open, named

The tournament section stays EXCLUDED with a reason (the banner/stage/nextstage fractions are
pinned by tests/test_tournament_mode.cpp:1004/:1311 and the drawn sizes are unscaled). The gate
independently flags the seat-name label "Tempo" over the table's curved INSURANCE artwork -- a
cosmetic label-over-art overlap in the game table, in that excluded section, named not blind.

Suite: 860 tests, 860 passing. Report written here; the harness folds it into root RESULT.md.
