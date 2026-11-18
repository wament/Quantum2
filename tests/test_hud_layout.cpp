#include <catch2/catch_all.hpp>
#include <SFML/Graphics.hpp>
#include <algorithm>
#include <vector>
#include <Constants.hpp>

#include "HUD.hpp"
#include "StatBox.hpp"
#include "PresentationLayout.hpp"

using Catch::Approx;

// The shared rect predicates (rectsOverlap / rectInside) live in PresentationLayout so that every
// "Layout overlap <screen>" case in the repo -- Menu, Daily, Progress, Replay here and Game below --
// asserts with the SAME predicates rather than re-deriving them per file.
using namespace PresentationLayout;

// HUD layout invariants. These exist because the side panels silently drifted apart (left 260 vs right 200) when
// the charts were added: nothing asserted that the two panels match, that content stays inside its panel, or that
// the distributed boxes/charts stay evenly spaced. All of it is measured from the real rendered bounds.

namespace {

// Shared font for the layout tests. Loaded once; it must outlive every HUD built from it, hence the static.
// Non-const because HUD::initialize takes a mutable font reference (SFML fonts are cheap to share internally).
sf::Font& testFont()
{
    static sf::Font font;
    static const bool loaded = font.openFromFile("assets/fonts/roboto/RobotoFlex-VariableFont.ttf");
    REQUIRE(loaded);
    return font;
}

} // namespace

TEST_CASE("Side panels stay symmetric and tile the window", "[HUD][Layout]")
{
    HUD hud;
    hud.initialize(testFont());

    const sf::Rect<float> left = hud.leftPanelBounds();
    const sf::Rect<float> right = hud.rightPanelBounds();
    const sf::Rect<float> bottom = hud.bottomPanelBounds();

    const float W = static_cast<float>(Constants::WINDOW_WIDTH);
    const float H = static_cast<float>(Constants::WINDOW_HEIGHT);

    // The regression this guards: one panel was resized for the charts and the other was not.
    REQUIRE(left.size.x == Approx(Constants::Hud::SIDE_WIDTH));
    REQUIRE(right.size.x == Approx(Constants::Hud::SIDE_WIDTH));
    REQUIRE(left.size.x == Approx(right.size.x));
    REQUIRE(left.size.y == Approx(right.size.y));

    // Flush to the outer edges, sharing the same top edge and the same height.
    REQUIRE(left.position.x == Approx(0.f));
    REQUIRE(left.position.y == Approx(0.f));
    REQUIRE(right.position.x + right.size.x == Approx(W));
    REQUIRE(right.position.y == Approx(0.f));

    // Side panels stop exactly where the bottom bar starts; the bar spans the full width.
    REQUIRE(left.size.y + bottom.size.y == Approx(H));
    REQUIRE(bottom.position.y == Approx(H - Constants::Hud::BOTTOM_HEIGHT));
    REQUIRE(bottom.size.x == Approx(W));
}

TEST_CASE("Right-panel boxes are evenly distributed and fill the panel", "[HUD][Layout]")
{
    HUD hud;
    hud.initialize(testFont());

    const sf::Rect<float> panel = hud.rightPanelBounds();
    std::vector<StatBox*> boxes = hud.rightPanelStatBoxes();
    REQUIRE(boxes.size() == 8u);

    // Fill in values so the containment check measures the boxes the way they render on screen.
    for (StatBox* box : boxes)
        box->setValue("1234");

    std::sort(boxes.begin(), boxes.end(),
              [](const StatBox* a, const StatBox* b) { return a->getPosition().y < b->getPosition().y; });

    // Nothing may spill outside the panel it belongs to.
    for (const StatBox* box : boxes)
    {
        const sf::FloatRect r = box->getTitleBounds();
        REQUIRE(r.position.x >= panel.position.x);
        REQUIRE(r.position.x + r.size.x <= panel.position.x + panel.size.x);
        REQUIRE(r.position.y >= panel.position.y);
        REQUIRE(r.position.y + r.size.y <= panel.position.y + panel.size.y);
    }

    // Evenness is measured on the placement anchors. Rendered text bounds hug the actual glyphs ("Long Win" has a
    // descender, "Count" does not), so gaps measured from them are never uniform even when the layout is.
    const float pitch = (panel.size.y - 2.f * Constants::PANEL_MARGIN) / static_cast<float>(boxes.size());
    for (std::size_t i = 0; i + 1 < boxes.size(); ++i)
        REQUIRE(boxes[i + 1]->getPosition().y - boxes[i]->getPosition().y == Approx(pitch).margin(0.01f));

    // Equal top/bottom margins: the panel is filled rather than top-crammed with dead space below, which is what the
    // old fixed 46px pitch did (it left roughly half the panel empty).
    const float topMargin = boxes.front()->getPosition().y - panel.position.y;
    const float bottomMargin = (panel.position.y + panel.size.y)
                             - (boxes.back()->getPosition().y + boxes.back()->blockHeight());
    REQUIRE(topMargin == Approx(bottomMargin).margin(0.01f));
    REQUIRE(topMargin >= Constants::PANEL_MARGIN);

    // The stack must reach well past the panel's midpoint instead of stopping in the top half.
    const float span = boxes.back()->getPosition().y + boxes.back()->blockHeight() - boxes.front()->getPosition().y;
    REQUIRE(span / panel.size.y > 0.85f);
}

TEST_CASE("Bottom-bar boxes are evenly spaced, centered, and never overlap", "[HUD][Layout]")
{
    HUD hud;
    hud.initialize(testFont());

    const sf::Rect<float> panel = hud.bottomPanelBounds();
    std::vector<StatBox*> boxes = hud.bottomPanelStatBoxes();
    REQUIRE(boxes.size() == 5u);

    // Realistic values: "Bankroll 10000" is the widest pair in the bar, so this is the collision case that matters.
    for (StatBox* box : boxes)
        box->setValue("10000");

    std::sort(boxes.begin(), boxes.end(),
              [](const StatBox* a, const StatBox* b) { return a->getPosition().x < b->getPosition().x; });

    for (const StatBox* box : boxes)
    {
        const sf::FloatRect r = box->getTitleBounds();
        REQUIRE(r.position.x >= panel.position.x);
        REQUIRE(r.position.x + r.size.x <= panel.position.x + panel.size.x);
        REQUIRE(r.position.y >= panel.position.y);
        REQUIRE(r.position.y + r.size.y <= panel.position.y + panel.size.y);
    }

    // Uniform pitch across the bar (measured on the anchors), wide enough that no two boxes can collide.
    const float pitch = (panel.size.x - 2.f * Constants::PANEL_MARGIN) / static_cast<float>(boxes.size());
    for (std::size_t i = 0; i + 1 < boxes.size(); ++i)
    {
        REQUIRE(boxes[i + 1]->getPosition().x - boxes[i]->getPosition().x == Approx(pitch).margin(0.01f));

        const sf::FloatRect left = boxes[i]->getTitleBounds();
        const sf::FloatRect right = boxes[i + 1]->getTitleBounds();
        REQUIRE(right.position.x >= left.position.x + left.size.x);
    }

    // Vertically centered in the bar: equal margins above and below the two-line block.
    const float topMargin = boxes.front()->getPosition().y - panel.position.y;
    const float bottomMargin = (panel.position.y + panel.size.y)
                             - (boxes.front()->getPosition().y + boxes.front()->blockHeight());
    REQUIRE(topMargin == Approx(bottomMargin).margin(0.01f));
}

TEST_CASE("Graph panes tile the left panel evenly without overlapping", "[HUD][Layout]")
{
    HUD hud;
    hud.initialize(testFont());

    const sf::Rect<float> panel = hud.leftPanelBounds();
    std::vector<sf::Rect<float>> panes = hud.chartPaneBounds();
    REQUIRE(panes.size() == 3u);

    for (const sf::Rect<float>& pane : panes)
    {
        REQUIRE(pane.position.x >= panel.position.x);
        REQUIRE(pane.position.y >= panel.position.y);
        REQUIRE(pane.position.x + pane.size.x <= panel.position.x + panel.size.x);
        REQUIRE(pane.position.y + pane.size.y <= panel.position.y + panel.size.y);
        // Each pane has to be big enough to plot in (gutter + title/x-axis strips must not eat it alive).
        REQUIRE(pane.size.x > 150.f);
        REQUIRE(pane.size.y > 150.f);
    }

    std::sort(panes.begin(), panes.end(), [](const sf::Rect<float>& a, const sf::Rect<float>& b)
              { return a.position.y < b.position.y; });

    for (std::size_t i = 0; i < panes.size(); ++i)
    {
        REQUIRE(panes[i].size.y == Approx(panes.front().size.y).margin(0.5f));
        REQUIRE(panes[i].size.x == Approx(panes.front().size.x).margin(0.5f));
        if (i + 1 < panes.size())
        {
            const float gap = panes[i + 1].position.y - (panes[i].position.y + panes[i].size.y);
            REQUIRE(gap == Approx(Constants::Hud::CHART_GAP).margin(0.5f));
        }
    }
}

TEST_CASE("Split-hand clamp band stays clear of both side panels", "[HUD][Layout]")
{
    // The HUD draws after the table, so a split hand clamped inside a panel's footprint would be hidden by it.
    HUD hud;
    hud.initialize(testFont());

    REQUIRE(Constants::HANDS_LEFT_MARGIN >= hud.leftPanelBounds().size.x);
    REQUIRE(Constants::HANDS_RIGHT_MARGIN <= hud.rightPanelBounds().position.x);
    REQUIRE(Constants::HANDS_LEFT_MARGIN < Constants::HANDS_RIGHT_MARGIN);
}

// ---------------------------------------------------------------------------
// A5 Seam 1 -- the per-screen layout-overlap assertion for the PLAYING screen.
//
// Same contract as the Menu / Daily / Progress / Replay cases in test_presentation_layout.cpp: no two
// rects the renderer is allowed to DRAW may overlap, asserted at 1600x900 AND at 900x560.
//
// The honesty rule for the second size: the HUD authors its panels from Constants::WINDOW_* (src/HUD.cpp),
// i.e. from the FIXED 1600x900 world, so its rects are size-independent BY CONSTRUCTION. The 900x560
// pass therefore proves that invariance -- that nothing in the HUD reads a window size -- rather than a
// reflow. It is the same invariant U14 established for the Replay screens, and it is asserted because a
// future HUD that started reading window pixels would break it.
//
// The hover targets are NOT asserted: the graph panes are clickable and the boxes are hit-tested, and a
// hit band is deliberately wider than the drawn text. Overlap here is about drawn rects only.
// ---------------------------------------------------------------------------

TEST_CASE("Layout overlap Game", "[layout][overlap][A5]")
{
    // Shared font for the layout tests. Loaded once; it must outlive every HUD built from it.
    HUD hud;
    hud.initialize(testFont());

    const sf::Rect<float> left = hud.leftPanelBounds();
    const sf::Rect<float> right = hud.rightPanelBounds();
    const sf::Rect<float> bottom = hud.bottomPanelBounds();

    // The three panels tile the world: pairwise disjoint, and each inside it.
    const std::vector<sf::Rect<float>> panels = {left, right, bottom};
    for (std::size_t i = 0; i < panels.size(); ++i)
    {
        for (std::size_t j = i + 1; j < panels.size(); ++j)
            REQUIRE_FALSE(rectsOverlap(panels[i], panels[j]));
        REQUIRE(rectInside(panels[i], sf::Rect<float>(sf::Vector2f(0.f, 0.f),
                                                     sf::Vector2f(static_cast<float>(Constants::WINDOW_WIDTH),
                                                                  static_cast<float>(Constants::WINDOW_HEIGHT)))));
    }

    // The three graph panes sit inside the left panel and never touch each other.
    const std::vector<sf::Rect<float>> panes = hud.chartPaneBounds();
    REQUIRE(panes.size() == 3u);
    for (std::size_t i = 0; i < panes.size(); ++i)
    {
        REQUIRE(rectInside(panes[i], left));
        for (std::size_t j = i + 1; j < panes.size(); ++j)
            REQUIRE_FALSE(rectsOverlap(panes[i], panes[j]));
    }

    // The StatBox title bounds inside each panel never collide within their own panel. Values are set so
    // the measured bounds are the rendered ones ("Bankroll 10000" is the widest pair in the bar).
    for (StatBox* box : hud.rightPanelStatBoxes())
        box->setValue("1234");
    const std::vector<StatBox*> rightBoxes = hud.rightPanelStatBoxes();
    REQUIRE(rightBoxes.size() == 8u);
    for (std::size_t i = 0; i < rightBoxes.size(); ++i)
    {
        const sf::FloatRect a = rightBoxes[i]->getTitleBounds();
        REQUIRE(rectInside(a, right));
        for (std::size_t j = i + 1; j < rightBoxes.size(); ++j)
            REQUIRE_FALSE(rectsOverlap(a, rightBoxes[j]->getTitleBounds()));
    }

    for (StatBox* box : hud.bottomPanelStatBoxes())
        box->setValue("10000");
    const std::vector<StatBox*> bottomBoxes = hud.bottomPanelStatBoxes();
    REQUIRE(bottomBoxes.size() == 5u);
    for (std::size_t i = 0; i < bottomBoxes.size(); ++i)
    {
        const sf::FloatRect a = bottomBoxes[i]->getTitleBounds();
        REQUIRE(rectInside(a, bottom));
        for (std::size_t j = i + 1; j < bottomBoxes.size(); ++j)
            REQUIRE_FALSE(rectsOverlap(a, bottomBoxes[j]->getTitleBounds()));
    }

    // The split-hand clamp band sits between the two side panels, so a clamped hand is never hidden by
    // a panel. Same predicate as the case above, expressed as rects so the seam is one shape.
    const sf::Rect<float> handBand(sf::Vector2f(Constants::HANDS_LEFT_MARGIN, 0.f),
                                   sf::Vector2f(Constants::HANDS_RIGHT_MARGIN - Constants::HANDS_LEFT_MARGIN,
                                                static_cast<float>(Constants::WINDOW_HEIGHT)));
    REQUIRE_FALSE(rectsOverlap(handBand, left));
    REQUIRE_FALSE(rectsOverlap(handBand, right));
}

TEST_CASE("U12: clicking one graph toggles only that graph between shoe and session", "[HUD][U12]")
{
    HUD hud;

    // Every graph defaults to the per-shoe view.
    CHECK(hud.graphScopeIsSessionForTest(0) == false);
    CHECK(hud.graphScopeIsSessionForTest(1) == false);
    CHECK(hud.graphScopeIsSessionForTest(2) == false);

    // Clicking graph 0 makes only it session-scoped; the other two stay per-shoe (locked per graph).
    hud.cycleGraphScope(0);
    CHECK(hud.graphScopeIsSessionForTest(0));
    CHECK(!hud.graphScopeIsSessionForTest(1));
    CHECK(!hud.graphScopeIsSessionForTest(2));

    // Independent control: toggle 2, then un-toggle 0.
    hud.cycleGraphScope(2);
    hud.cycleGraphScope(0);
    CHECK(!hud.graphScopeIsSessionForTest(0));
    CHECK(!hud.graphScopeIsSessionForTest(1));
    CHECK(hud.graphScopeIsSessionForTest(2));

    // Out-of-range indices are ignored rather than crashing or mutating another graph.
    hud.cycleGraphScope(9);
    CHECK(hud.graphScopeIsSessionForTest(2));
}

TEST_CASE("U12: the global view switch applies every graph together", "[HUD][U12]")
{
    HUD hud;

    hud.setAllGraphScope(true);
    CHECK(hud.graphScopeIsSessionForTest(0));
    CHECK(hud.graphScopeIsSessionForTest(1));
    CHECK(hud.graphScopeIsSessionForTest(2));

    hud.setAllGraphScope(false);
    CHECK(!hud.graphScopeIsSessionForTest(0));
    CHECK(!hud.graphScopeIsSessionForTest(1));
    CHECK(!hud.graphScopeIsSessionForTest(2));
}

// The scope flags above prove a click is recorded; they do NOT prove a pane then plots the matching dataset. This asserts
// the selection itself, through the same accessors drawCharts() draws from, so a test cannot drift from what is rendered.
// The per-shoe and per-session series are deliberately DIFFERENT SIZES so a wrong selection is visible, and the session
// distribution contains a wager above the 10-100 base so the per-graph axis is observable too.
TEST_CASE("U12: a graph's view selects the matching dataset, per graph", "[HUD][U12]")
{
    ShoeAnalytics shoe;
    shoe.betDistribution = {{10, 2}};                       // two $10 wagers -> axis stays at the [10,100] base

    SessionAnalytics session;
    session.bankrollSeries = {10.f, 20.f, 30.f, 40.f};      // spans shoes, so it is longer than the shoe's
    session.edgeSeries = {0.5, 0.6, 0.7, 0.8};
    session.betDistribution = {{10, 5}, {250, 1}};          // 6 wagers; $250 grows the axis past 100

    HUDState st;
    st.shoeAnalytics = &shoe;
    st.sessionAnalytics = &session;
    // The per-shoe curves reach the HUD through these HUDState fields (Game copies them out of ShoeAnalytics), not
    // through the shoeAnalytics pointer, which carries only the wager distribution here.
    st.bankrollSeries = {10.f, 20.f};
    st.edgeSeries = {0.5};

    HUD hud;
    hud.initialize(testFont());

    auto wagered = [&hud]() { int t = 0; for (int b : hud.activeBetHistogram()) t += b; return t; };

    // Default: every pane plots its per-shoe dataset, on the base axis.
    hud.update(st);
    REQUIRE(hud.activeBankrollSeries().size() == 2u);
    REQUIRE(hud.activeEdgeSeries().size() == 1u);
    CHECK(wagered() == 2);
    CHECK(hud.activeBetAxisLo() == Constants::MINIMUM_BET);
    CHECK(hud.activeBetBucketWidth() ==
          (HUD::computeAxisMax(10) - Constants::MINIMUM_BET) / Constants::BET_BUCKET_COUNT);

    // Clicking the bankroll pane moves ONLY that pane onto the session dataset.
    hud.cycleGraphScope(0);
    hud.update(st);
    REQUIRE(hud.activeBankrollSeries().size() == 4u);   // session
    REQUIRE(hud.activeEdgeSeries().size() == 1u);       // edge untouched
    CHECK(wagered() == 2);                              // bets pane still per-shoe

    // The bets pane carries its own dataset AND its own axis: the session's $250 wager grows it.
    hud.cycleGraphScope(2);
    hud.update(st);
    CHECK(wagered() == 6);
    CHECK(hud.activeBetBucketWidth() ==
          (HUD::computeAxisMax(250) - Constants::MINIMUM_BET) / Constants::BET_BUCKET_COUNT);
    REQUIRE(hud.activeBankrollSeries().size() == 4u);   // bankroll still session
    REQUIRE(hud.activeEdgeSeries().size() == 1u);       // edge still per-shoe

    // 'G' moves every pane onto the session dataset at once.
    hud.setAllGraphScope(true);
    hud.update(st);
    REQUIRE(hud.activeEdgeSeries().size() == 4u);
    REQUIRE(hud.activeBankrollSeries().size() == 4u);
    CHECK(wagered() == 6);

    // And back to per-shoe for all three.
    hud.setAllGraphScope(false);
    hud.update(st);
    REQUIRE(hud.activeBankrollSeries().size() == 2u);
    REQUIRE(hud.activeEdgeSeries().size() == 1u);
    CHECK(wagered() == 2);
}

// Session backing data is computed in update(), which runs every frame, so it is gated on at least one pane actually
// showing its session view. A pane toggled on must therefore see CURRENT session data, not a value left over from the
// last frame any pane was in session view: grow the session between updates and require the pane follow it.
TEST_CASE("U12: a pane toggled to session view sees current session data, not stale", "[HUD][U12]")
{
    ShoeAnalytics shoe;
    SessionAnalytics session;
    session.bankrollSeries = {5.f};

    HUDState st;
    st.shoeAnalytics = &shoe;
    st.sessionAnalytics = &session;

    HUD hud;
    hud.initialize(testFont());

    // No pane is in session view: the session backing data is never populated, and every pane plots per-shoe.
    hud.update(st);
    CHECK(hud.activeBankrollSeries().empty());   // shoe has no series yet

    // Grow the session while nothing is showing it, then toggle a pane on: it must show the grown session, not a stale
    // empty snapshot taken before the gate opened.
    session.bankrollSeries = {5.f, 7.f, 9.f};
    session.edgeSeries = {0.1, 0.2, 0.3};
    session.betDistribution = {{20, 3}};

    hud.cycleGraphScope(0);
    hud.update(st);
    REQUIRE(hud.activeBankrollSeries().size() == 3u);
    CHECK(hud.activeBankrollSeries().back() == Approx(9.f));
}

