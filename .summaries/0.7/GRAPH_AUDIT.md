# GRAPH AUDIT -- sprint 0.7, item D8b

The rubric test is `tests/test_graph_rubric.cpp` (cases tagged `Graphs:rubric:`). It
builds a REGISTRY of every graph (the dashboard names its six, the Lab surface names its
one, the HUD names its three -- composed in the test, one module never describing
another's graph), and for each asserts the operator's five points headlessly at 1280x720
and 1024x640: (1) a non-empty title; (2) both axis labels, each naming a unit; (3) an
evenly spaced tick set of >= 3 finite unique values across the plotted range, at D0a-1's
density; (4) a non-empty series with every point inside the frame; (5) a legend with one
entry per series -- EXEMPT for the three gameplay-HUD panes only (D0a-2's carve-out is
legend-only). The furniture is the ONE call D0a published, `chart::axesLayout`, reached
through `StatsDashboard::graphRubricTitle` (the seam POSTCHECK 1 greps).

The unit vocabulary is the project's real one: chips (currency), rounds, hands, percent,
count, shoes. Overview and Hands are declared NOT graphs (row panels -- text rows, no
plotted series, no frame, no axes); the registry says so with a reason.

GRAPH: id=profits-curve anchor=src/StatsDashboard.cpp:profitsGraphLayout() (~:1690-1762) title=YES("Bankroll over rounds") xLabel=YES("rounds") yLabel=YES("bankroll (chips)") ticks=YES(y>=3 evenly spaced, autoTickCount) plotted=YES(bankrollSeries, inside frame) legend=YES(one row per series) unit=x=rounds y=chips fixed=routes through chart::axesLayout via graphRubricTitle; the hand-placed 15px caption is replaced by the layout's title strip.

GRAPH: id=profits-bars anchor=src/StatsDashboard.cpp:perRoundProfit (~:1251) title=YES("Per-round profit") xLabel=YES("rounds") yLabel=YES("profit (chips)") ticks=YES plotted=YES(perRoundProfit, inside frame) legend=YES unit=x=rounds y=chips fixed=the sub-pixel (w*0.76)/size bars now sit in a laid-out frame with a real tick set.

GRAPH: id=progress-top anchor=src/StatsDashboard.cpp:progressCareerSeries() (~:245-262) + drawProgressTab (~:2055-2075) title=YES("Career progress") xLabel=YES("shoes") yLabel=YES("bankroll (chips)") ticks=YES plotted=YES(career shoes' bankrollAtShoeEnd) legend=YES(top-career-curve / gain-shading / loss-shading / maxmin-strokes) unit=x=shoes y=chips fixed=the hand-placed topAxisCaption + legend draw sites now route through axesLayout; the gain/loss shading keeps its legend rows.

GRAPH: id=progress-bottom anchor=src/StatsDashboard.cpp:progressLiveSeries() + drawProgressTab (~:2143-2162) title=YES("Live session") xLabel=YES("hands") yLabel=YES("bankroll (chips)") ticks=YES plotted=YES(session/shoe bankroll) legend=YES unit=x=hands y=chips fixed=the hand-placed bottomAxisCaption + legend draw sites now route through axesLayout.

GRAPH: id=lab-plot anchor=src/SimLabSurface.cpp:plotFrame() (~:333-345) + src/GameRenderer.cpp:2350-2427 (the draw site) title=YES("Simulation Lab convergence") xLabel=YES("hands") yLabel=YES("edge (percent)") ticks=YES plotted=YES(convergenceSeries/bandSeries) legend=YES unit=x=hands y=percent fixed=the hand-placed bucket-max numbers (GameRenderer.cpp:2411) are replaced by simlab::plotRubricEntry -> axesLayout; the Lab plot gains a title, both axis labels with units, a tick set, and a legend.

GRAPH: id=hud-bankroll anchor=src/HUD.cpp:drawLineChart() (~:583-605) title=YES("Bankroll") xLabel=YES("rounds") yLabel=YES("chips") ticks=YES plotted=YES(bankrollSeries) legend=EXEMPT(HUD pane, D0a-2 legend-only carve-out) unit=x=rounds y=chips fixed=the hand-placed title (:442) + y-axis label set (:527) + x ticks (:556) now come from HUD::chartRubric -> axesLayout; the pane stays in the rubric for the other four points.

GRAPH: id=hud-edge anchor=src/HUD.cpp:drawLineChart() title=YES("Edge") xLabel=YES("rounds") yLabel=YES("percent") ticks=YES plotted=YES(edgeSeries) legend=EXEMPT(HUD pane) unit=x=rounds y=percent fixed=routes through HUD::chartRubric.

GRAPH: id=hud-bets anchor=src/HUD.cpp:leftPanelCharts() title=YES("Bet distribution") xLabel=YES("chips") yLabel=YES("hands") ticks=YES plotted=YES(betDistribution) legend=EXEMPT(HUD pane) unit=x=chips y=hands fixed=routes through HUD::chartRubric.

GRAPH: id=overview-rows anchor=src/StatsDashboard.cpp:drawOverviewTab() (~:2276-2284) isGraph=NO reason="a row panel -- text rows from overviewRows(), no plotted series, no frame, no axes; the registry excludes it with this reason and the case asserts the reason rather than pretending it passes" fixed=n/a (declared not-a-graph).

GRAPH: id=hands-rows anchor=src/StatsDashboard.cpp:drawHandsTab() (~:2343-2350) isGraph=NO reason="a row panel -- text rows from handsRows(), no plotted series, no frame, no axes" fixed=n/a (declared not-a-graph).

## Rubric seam (the RUBRIC-SEAM: record)

The ONE call every graph makes for points 1, 2, 3 and 5 is `chart::axesLayout`
(include/ChartPrimitives.hpp, src/ChartPrimitives.cpp:495-530: title strip -> labels ->
inset plot -> ticks -> legend, in that order). The dashboard graphs reach it through
`StatsDashboard::graphRubricTitle(id)` (the seam POSTCHECK 1 greps in
src/StatsDashboard.cpp); the Lab plot through `simlab::plotRubricEntry`; the three HUD
panes through `HUD::chartRubric`. No graph hand-places a title, axis label, tick or
legend with its own sf::Text -- the "no graph hand-places" case recomputes the furniture
from axesLayout and requires agreement.
