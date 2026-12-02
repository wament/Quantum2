# RESULT: D8b -- graph rubric: every graph scored and fixed (see .summaries/0.7/GRAPH_AUDIT.md)

RUBRIC-SEAM: the ONE call every graph makes for points 1 (title), 2 (axis labels with units), 3 (tick set) and 5 (legend) is chart::axesLayout (include/ChartPrimitives.hpp; src/ChartPrimitives.cpp:495-530 lays out title strip -> labels -> inset plot -> ticks -> legend, in that order). The four dashboard-owned graphs (profits-curve, profits-bars, progress-top, progress-bottom) reach it through StatsDashboard::graphRubricTitle(id) -- the seam POSTCHECK 1 greps in src/StatsDashboard.cpp. The Lab plot reaches the same one-call property through simlab::plotRubricEntry (src/SimLabSurface.cpp); the three HUD panes (hud-bankroll, hud-edge, hud-bets) through HUD::chartRubric (src/HUD.cpp). No graph hand-places a title, axis label, tick or legend with its own sf::Text -- the "no graph hand-places" case recomputes the furniture from axesLayout and requires agreement, so a hand-placed tick cannot satisfy the density rule for both axes at both sizes.

Units (operator D8b-1, CONFIRMED as the tree's convention): currency = chips (s.unit = "chips", src/StatsDashboard.cpp:329), plus rounds, hands, percent, count, shoes. x/y per graph are in GRAPH_AUDIT.md.

Hands and Overview are declared NOT graphs (operator D8b-2): row panels (overviewRows()/handsRows()), no plotted series, no frame, no axes; the registry carries each with a stated reason and the case asserts the reason (plotted.empty() && series.empty()) rather than pretending they pass.

Tick count (operator D8b-3): inherit D0a-1's rule (chart::autoTickCount on the layout's own inset plot), asserted at 1024x640, bounded 3..7 per axis.

HUD carve-out (D0a-2): the three gameplay-HUD charts (src/HUD.cpp:358, one series each) are exempt from the LEGEND requirement ONLY -- they stay in the rubric for title, axes, intervals and plotted data.

Fixed vs left: every registered graph now declares a title, both axis labels with units, an evenly spaced tick set, its plotted series, and a legend per series (HUD panes excepted on legend); the fixes route through chart::axesLayout, not hand-placed text. The Lab plot's hand-placed bucket-max numbers (src/GameRenderer.cpp:2411) and the HUD panes' hand-placed title/labels/ticks (src/HUD.cpp:442/:527/:556) are replaced by the axesLayout call.

Suite: the Graphs:rubric: cases went red first (the TU did not compile -- no graphRubricTitle / plotRubricEntry / chartRubric at HEAD), printed the per-graph scorecard, and are green. Full suite **859/859 passed, 0 failed** (851 -> 859: the 4 `Layout:overlap:` and 4 `Graphs:rubric:` cases this round adds). Report written here; the harness folds it into root RESULT.md.
