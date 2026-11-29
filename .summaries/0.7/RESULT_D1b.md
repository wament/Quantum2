# RESULT: D1b — Progress tab: gains as visible as drawdown, with a legend

## The encoding (recorded before the code, milestone 2)

COLOR-CONTRACT: encoding = FILL UNDER THE CURVE, SPLIT AT THE START BANKROLL (the operator's D1b-1 = (a)+(ii), not a new palette); GAIN = BLUE (33,102,172,90) filled between the curve and the start bankroll, ABOVE it; LOSS = ORANGE (217,119,6,120) filled between the curve and the start bankroll, BELOW it; DRAWDOWN = the same peak-to-trough band, geometry UNCHANGED, recoloured to that same orange (217,119,6,120) so the panel carries NO RED and one hue per direction; hue margin asserted = >= 90 degrees (measured: blue (33,102,172) = 210.2 deg, orange (217,119,6) = 32.1 deg, separation 178.1 deg); colour-blind rationale = Okabe-Ito blue/orange is separable by deuteranopes and protanopes, red/green is not, and the operator asked for better colouring of the gains, not a new palette.

Why this encoding and not a palette: the operator's complaint was that the gains
are invisible while the drawdowns are a red band. A palette swap cannot fix
"I cannot see the gains" — the gains have no ink at all. The fill is the ink;
the hue only says which side of the start bankroll it sits on. The base for the
gain/loss split is `career.front()` (the start bankroll), which is a different
question from the drawdown's running peak, so the two encodings coexist on the
panel without either lying about the other.

## Red-first evidence (milestone 1, before any implementation)

The four `Progress:color:` cases were appended to `tests/test_progress_tab.cpp`
FIRST. The build then fails naming exactly the missing helpers:

```
$ cmake --build build -j8 2>&1 | tail -25
tests/test_progress_tab.cpp:536:47: error: 'gainBands' is not a member of 'chart'
tests/test_progress_tab.cpp:538:18: error: 'bandArea' is not a member of 'chart'
tests/test_progress_tab.cpp:548:49: error: 'lossBands' is not a member of 'chart'
tests/test_progress_tab.cpp:612:58: error: 'class StatsDashboard' has no member named 'progressLegendEntries'; did you mean 'progressLiveSeries'?
tests/test_progress_tab.cpp:613:49: error: 'class StatsDashboard' has no member named 'progressColors'
gmake: *** [Makefile:101: all] Error 2      (exit code 2)

$ ctest --test-dir build -R "Progress:color:" 2>&1 | tail -4
Internal ctest changing into directory: /home/william-ament/Documents/Quantum2/build
Test project /home/william-ament/Documents/Quantum2/build
No tests were found!!!
```

The before-picture, printed while (a) is red — the areas the panel had before
any of this round's code, for the frame {left 100, right 700, top 100, bottom 500}
and the series the tests use:

| series | gain area (start bankroll base) | loss area | drawdown area (running peak base) |
|---|---|---|---|
| rising 100,200,300 | 0 — `chart::gainBands` does not exist, the panel draws no gain ink at all | 0 | 0 (peak == value everywhere) |
| falling 300,200,100 | 0 | 0 | 210000 world units^2 |

The legend list before this round (`progressChartSpec()` element ids, the only
names the tab had, and the two lines `drawProgressTab` draws):

```
top-career-curve   top-drawdown-shading   top-maxmin-strokes   bottom-live-curve
top-empty-line     bottom-empty-line      top-axis-caption       bottom-axis-caption  hint-line
drawn legend lines (legendLines = 2): the curve's legend (which names the drawdown),
the maxmin-strokes legend. The gold curve, the gold/amber bucket strokes, the cyan
live curve and the red (120,40,40,120) drawdown fill have NO entry naming the
colour they draw — a colour with no legend entry is the defect.
```

## The changes