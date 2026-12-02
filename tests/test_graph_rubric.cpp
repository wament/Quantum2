// D8b -- the graph rubric: every graph states five things, and the audit
// reads the SAME accessors the renderer reads.
//
// WHY THIS IS RED FIRST. `grep -n graphRubricTitle src/StatsDashboard.cpp`
// is empty at HEAD, as are `simlab::plotLabels` and `HUD::chartRubric`:
// the tree has no registry naming the graphs, the Lab plot has no title /
// axis-label / unit / legend strings at all (src/GameRenderer.cpp:2411
// hand-places bucket-max numbers as its only axis furniture), and the three
// HUD panes hand-place a title, a y-axis label set and x ticks of their own
// (src/HUD.cpp:442, :527, :556). So the TU does not compile -- that is the
// red. The fix is the ONE call D0a published: chart::axesLayout, reached
// through StatsDashboard::graphRubricTitle.
//
// The five points, per graph, asserted headlessly at 1280x720 and 1024x640
// (rule 3: never the 1600x900 design size, the one size a hand-placed
// panel fits): (1) a non-empty title; (2) both axis labels, non-empty, each
// naming a unit; (3) an evenly spaced tick set of >= 3 finite unique values
// across the plotted range, at D0a-1's density; (4) a non-empty series with
// every point inside the frame; (5) a legend with one entry per series --
// EXEMPT for the three gameplay-HUD panes only (D0a-2's carve-out is
// legend-only: they stay in the rubric for the other four points).
//
// Overview and Hands are declared NOT graphs: they are row panels -- text
// rows from overviewRows() / handsRows(), no plotted series, no frame, no
// axes. The registry says so, with a reason, and the case asserts the
// reason rather than pretending they pass.

#include <catch2/catch_all.hpp>
#include "test_support.hpp"      // test_support::IsolatedHome -- a real Game never reads the player's saves
#include "Game.hpp"              // the fixture: a real seeded Game feeds the record the dashboard reads
#include "GameRecord.hpp"        // RoundRecord, HandOutcome
#include "Card.hpp"
#include "Constants.hpp"
#include "StatsDashboard.hpp"    // the registry, the seam, the Progress charts' furniture
#include "SimLabSurface.hpp"    // the Lab plot's labels (D8b-4)
#include "HUD.hpp"               // the three HUD panes' rubric accessor (D8b-5)
#include "ChartPrimitives.hpp"   // chart::axesLayout / autoTickCount -- the oracle the furniture is checked against
#include <SFML/Graphics.hpp>      // the font the HUD panes are built with (the layout tests' convention)
#include "HUDState.hpp"          // the HUD fixture: the series the panes plot
#include <algorithm>
#include <cmath>
#include <set>
#include <sstream>
#include <iostream>
#include <string>

namespace {

    // The shared font of tests/test_hud_layout.cpp:26 -- the HUD fixture needs a
    // real font because the panes' furniture is measured from glyph boxes.
    sf::Font& testFont()
    {
        static sf::Font font;
        static const bool loaded = font.openFromFile("assets/fonts/roboto/RobotoFlex-VariableFont.ttf");
        return font;
    }

    // The world sizes the acceptance layer names (rule 3).
    struct WorldSize { float w; float h; };
    const WorldSize kWorlds[] = {{1280.f, 720.f}, {1024.f, 640.f}};

    // One human-seat hand with an explicit net, so the fed record is a
    // deterministic bankroll curve rather than a shuffled shoe.
    HandOutcome humanNet(int wager, int payout)
    {
        HandOutcome h;
        h.cards = {test_support::make_card(10, Suit::Hearts), test_support::make_card(7, Suit::Spades)};
        h.wager = wager;
        h.payout = payout;
        h.won = payout > wager;
        h.playerIndex = 0; // the human seat only is what the profile stores
        return h;
    }

    RoundRecord roundOfNet(int net)
    {
        RoundRecord r;
        r.playerHands.push_back(humanNet(10, 10 + net));
        return r;
    }

    // D8b (a) -- the Progress charts' fixture. axesLayout returns an EMPTY tick
    // set when hasData == false and exactly ONE tick for a flat range, so rubric
    // points 3 and 4 are unreachable unless the dashboard is fed the record the
    // renderer reads: >= 12 shoes with distinct bankrollAtShoeEnd (the career
    // curve) and >= 12 distinct cumulative values (the live curve). This is the
    // shoeEndingAt()/dataWith() fixture of tests/test_progress_tab.cpp, widened
    // so the series is non-empty AND non-flat at both world sizes.
    ShoeRecord shoeEndingAt(int bankroll)
    {
        ShoeRecord s;
        s.bankrollAtShoeEnd = bankroll;
        return s;
    }

    StatsDashboard::ProgressData progressFixture()
    {
        StatsDashboard::ProgressData d;
        for (int i = 0; i < 14; ++i)
            d.career.push_back(shoeEndingAt(1000 + (i % 2 == 0 ? -1 : 1) * 40 * i));
        for (int i = 0; i < 14; ++i)
            d.shoeBankroll.push_back(static_cast<double>(i) * 15.0 - (i % 3) * 22.0);
        for (int i = 0; i < 14; ++i)
            d.sessionBankroll.push_back(static_cast<double>(i) * 25.0 - (i % 4) * 31.0);
        return d;
    }

    void feedProgress(StatsDashboard& dashboard)
    {
        dashboard.setProgressData(progressFixture());
    }

    // D8b (b) -- the test composes the ten: the dashboard names its own six,
    // the Lab surface names its one, the HUD names its three. One module
    // describing another's graph is how two surfaces start meaning different
    // things, so the composition lives here rather than in any of them.
    std::vector<StatsDashboard::GraphRubricEntry>
    composeRegistry(StatsDashboard& dashboard, float w, float h)
    {
        std::vector<StatsDashboard::GraphRubricEntry> reg = dashboard.graphRubricRegistry(w, h);

        {
            const simlab::RunSummary summary = simlab::demoSummary(0xB4C5EEDULL, 4000, BetPolicyId::Flat);
            const simlab::RubricEntry r = simlab::plotRubricEntry(summary, w, h);
            StatsDashboard::GraphRubricEntry e;
            e.id = r.id;
            e.title = r.title;
            e.xLabel = r.xLabel;
            e.yLabel = r.yLabel;
            e.unit = r.unit;
            e.series = r.series;
            e.frame = r.frame;
            e.plotted = r.plotted;
            e.axes = r.axes;
            reg.push_back(e);
        }

        {
            HUD hud;
            hud.initialize(testFont());
            ShoeAnalytics shoe;
            SessionAnalytics session;
            shoe.betDistribution = {{10, 2}, {25, 3}, {50, 4}};
            session.betDistribution = {{10, 5}, {250, 1}};
            HUDState st;
            st.shoeAnalytics = &shoe;
            st.sessionAnalytics = &session;
            for (int i = 0; i < 14; ++i)
            {
                st.bankrollSeries.push_back(static_cast<float>(i) * 12.f - (i % 3) * 17.f);
                st.edgeSeries.push_back(0.5 + 0.05 * static_cast<double>(i));
            }
            hud.update(st);
            for (const HUD::ChartRubricEntry& c : hud.chartRubric(w, h))
            {
                StatsDashboard::GraphRubricEntry e;
                e.id = c.id;
                e.title = c.title;
                e.xLabel = c.xLabel;
                e.yLabel = c.yLabel;
                e.unit = c.unit;
                e.plotted = c.plotted;
                e.frame = c.frame;
                e.axes = c.axes;
                reg.push_back(e);
            }
        }

        return reg;
    }

    // D8b (c) -- the seam's coverage. graphRubricTitle answers the four
    // dashboard-owned graphs; lab-plot and the three HUD panes reach the same
    // one-call property through their own module's accessor.
    bool dashboardOwns(const std::string& id)
    {
        return id == "profits-curve" || id == "profits-bars" || id == "progress-top" ||
               id == "progress-bottom";
    }

    // The unit vocabulary the project actually uses. D8b widens this with
    // "shoes": the top Progress chart's real x quantity is recorded shoes
    // (src/StatsDashboard.cpp:362, the top-career-curve row's xRange).
    bool hasUnit(const std::string& s)
    {
        for (const char* u : {"chips", "rounds", "hands", "percent", "count", "shoes"})
            if (s.find(u) != std::string::npos)
                return true;
        return false;
    }

    // A career long enough to be downsampled into several buckets, with a
    // drawdown AND a gain so both fills are drawn -- a fixture whose every
    // point is real rather than a fixture tuned to pass.
    std::vector<RoundRecord> longCareer(int rounds)
    {
        std::vector<RoundRecord> out;
        out.reserve(static_cast<std::size_t>(rounds));
        for (int i = 0; i < rounds; ++i)
        {
            const bool early = i < rounds / 2;
            const int net = early ? ((i % 2 == 0) ? -25 : 1) : ((i % 2 == 0) ? 11 : -9);
            out.push_back(roundOfNet(net));
        }
        return out;
    }

    // Point 3 stated as data: finite, unique, evenly spaced, inside the
    // frame. A constant |delta| of pos must accompany the walk -- D0a-1's
    // "intervals" property.
    bool evenTicks(const std::vector<chart::Tick>& ticks, const chart::Frame& f, bool isY)
    {
        if (ticks.size() < 3u)
            return false;
        std::set<double> seen;
        for (std::size_t i = 0; i < ticks.size(); ++i)
        {
            if (!std::isfinite(ticks[i].pos) || !std::isfinite(ticks[i].value))
                return false;
            if (!seen.insert(ticks[i].value).second)
                return false;
            const float lo = isY ? f.top : f.left;
            const float hi = isY ? f.bottom : f.right;
            if (ticks[i].pos < lo - 0.5f || ticks[i].pos > hi + 0.5f)
                return false;
        }
        const double step = std::abs(ticks[1].pos - ticks[0].pos);
        if (step <= 0.0)
            return false;
        for (std::size_t i = 1; i < ticks.size(); ++i)
            if (std::abs(std::abs(ticks[i].pos - ticks[i - 1].pos) - step) > 0.5)
                return false;
        return true;
    }

    // Point 4: the series the renderer draws, inside the frame it draws
    // into -- the same scaleY/scaleX the renderer scales with, so the
    // assertion measures the drawn geometry rather than a copy of it.
    bool seriesInside(const std::vector<double>& values, const chart::Frame& f)
    {
        if (values.size() < 2u)
            return false;
        const chart::Range r = chart::range(values);
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            const float x = chart::scaleX(i, values.size(), f);
            const float y = chart::scaleY(values[i], r, f);
            if (x < f.left - 0.5f || x > f.right + 0.5f)
                return false;
            if (y < f.top - 0.5f || y > f.bottom + 0.5f)
                return false;
        }
        return true;
    }

    // The graph ids the registry must carry, in draw order, plus the two
    // declared not-graphs.
    const char* kGraphIds[] = {"profits-curve", "profits-bars", "progress-top",
                               "progress-bottom", "lab-plot", "hud-bankroll",
                               "hud-edge", "hud-bets"};
    const char* kExcluded[] = {"overview-rows", "hands-rows"};

    bool isHud(const std::string& id) { return id.rfind("hud-", 0) == 0u; }

} // namespace

TEST_CASE("Graphs:rubric: registry -- every registered graph declares a title, both axis labels with units, a tick set and a legend per series",
          "[Graphs:rubric:]")
{
    test_support::IsolatedHome home("graph_rubric");
    Game game(true);
    StatsDashboard dashboard;
    dashboard.feed(PlayerStats{}, longCareer(600));
    feedProgress(dashboard);

    for (const WorldSize& world : kWorlds)
    {
        const std::vector<StatsDashboard::GraphRubricEntry> reg =
            composeRegistry(dashboard, world.w, world.h);

        // The registry names every graph and both exclusions -- not a subset.
        CHECK(reg.size() == 10u);
        for (const char* id : kGraphIds)
        {
            const StatsDashboard::GraphRubricEntry* e = nullptr;
            for (const auto& c : reg)
                if (c.id == id)
                    e = &c;
            REQUIRE(e != nullptr);
            INFO("graph " << e->id << " at " << world.w << "x" << world.h);
            CHECK(e->isGraph);
            // (1) a title, reached through the seam.
            CHECK_FALSE(e->title.empty());
            // The seam answers the four dashboard-owned graphs; the Lab plot and
            // the HUD panes reach the same one-call property through their own
            // module's accessor, which the entry's own title IS (point c).
            if (dashboardOwns(e->id))
                CHECK(dashboard.graphRubricTitle(e->id) == e->title);
            else
                CHECK(e->title == e->axes.title.text);
            // (2) both axis labels, each naming a unit.
            CHECK_FALSE(e->xLabel.empty());
            CHECK_FALSE(e->yLabel.empty());
            CHECK(hasUnit(e->xLabel));
            CHECK(hasUnit(e->yLabel));
            CHECK_FALSE(e->unit.empty());
            // (3) the tick set, at D0a-1's density on the frame the layout returns.
            CHECK(evenTicks(e->axes.yTicks, e->axes.plot, true));
            CHECK(evenTicks(e->axes.xTicks, e->axes.plot, false));
            const std::size_t yWant = chart::autoTickCount(e->axes.plot.bottom - e->axes.plot.top);
            const std::size_t xWant = chart::autoTickCount(e->axes.plot.right - e->axes.plot.left);
            CHECK(e->axes.yTicks.size() == yWant);
            CHECK(e->axes.xTicks.size() == xWant);
            CHECK(yWant >= 3u);
            CHECK(yWant <= 7u);
            // (4) the plotted series, inside the frame.
            CHECK(seriesInside(e->plotted, e->frame));
            // (5) a legend per series -- exempt for the HUD panes only.
            if (!isHud(e->id))
            {
                CHECK_FALSE(e->series.empty());
                CHECK(e->axes.legend.size() == e->series.size());
            }
        }
        for (const char* id : kExcluded)
        {
            const StatsDashboard::GraphRubricEntry* e = nullptr;
            for (const auto& c : reg)
                if (c.id == id)
                    e = &c;
            REQUIRE(e != nullptr);
            CHECK_FALSE(e->isGraph);
            CHECK_FALSE(e->exclusionReason.empty());
        }
    }
}

TEST_CASE("Graphs:rubric: the seam is one named call", "[Graphs:rubric:]")
{
    test_support::IsolatedHome home("graph_rubric_seam");
    Game game(true);
    StatsDashboard dashboard;
    dashboard.feed(PlayerStats{}, longCareer(600));
    feedProgress(dashboard);

    for (const WorldSize& world : kWorlds)
    {
        const std::vector<StatsDashboard::GraphRubricEntry> reg =
            composeRegistry(dashboard, world.w, world.h);
        for (const auto& e : reg)
        {
            if (!e.isGraph)
                continue;
            // The furniture IS what chart::axesLayout returns for the graph's
            // own declared strings: a graph that hand-placed a title, a label
            // or a tick would not agree with this recomputation.
            CHECK(e.title == e.axes.title.text);
            CHECK(e.xLabel == e.axes.labels.x.text);
            CHECK(e.yLabel == e.axes.labels.y.text);
            CHECK_FALSE(e.axes.title.text.empty());
            CHECK_FALSE(e.axes.labels.x.text.empty());
            CHECK_FALSE(e.axes.labels.y.text.empty());
            // The seam reaches the same string the layout carries.
            if (dashboardOwns(e.id))
                CHECK(dashboard.graphRubricTitle(e.id) == e.axes.title.text);
            else
                CHECK(e.title == e.axes.title.text);
            // The plot the layout returns is the frame the series is drawn
            // into -- the inset one, so a long unit label cannot sit over
            // the data.
            CHECK(e.frame.right == e.axes.plot.right);
            CHECK(e.frame.bottom == e.axes.plot.bottom);
            CHECK(seriesInside(e.plotted, e.frame));
        }
    }
}

TEST_CASE("Graphs:rubric: Hands and Overview are declared not-a-graph with a reason",
          "[Graphs:rubric:]")
{
    StatsDashboard dashboard;
    dashboard.feed(PlayerStats{}, longCareer(20));
    const std::vector<StatsDashboard::GraphRubricEntry> reg = dashboard.graphRubricRegistry(1024.f, 640.f);
    int excluded = 0;
    for (const auto& e : reg)
        if (!e.isGraph)
        {
            ++excluded;
            CHECK((e.id == "overview-rows" || e.id == "hands-rows"));
            CHECK_FALSE(e.exclusionReason.empty());
            // A row panel has no plotted series and no legend -- that IS the
            // reason it is not a graph, stated as data rather than prose.
            CHECK(e.plotted.empty());
            CHECK(e.series.empty());
        }
    CHECK(excluded == 2);
}

TEST_CASE("Graphs:rubric: no graph hand-places a title, axis label, tick or legend",
          "[Graphs:rubric:]")
{
    test_support::IsolatedHome home("graph_rubric_no_hand");
    Game game(true);
    StatsDashboard dashboard;
    dashboard.feed(PlayerStats{}, longCareer(600));
    feedProgress(dashboard);

    for (const WorldSize& world : kWorlds)
    {
        const std::vector<StatsDashboard::GraphRubricEntry> reg =
            composeRegistry(dashboard, world.w, world.h);
        for (const auto& e : reg)
        {
            if (!e.isGraph)
                continue;
            // The tick counts are the density rule on the layout's OWN inset
            // plot -- a hand-placed tick set cannot satisfy this for both
            // axes at both sizes, which is the defect class U3 names.
            const std::size_t yWant = chart::autoTickCount(e.axes.plot.bottom - e.axes.plot.top);
            const std::size_t xWant = chart::autoTickCount(e.axes.plot.right - e.axes.plot.left);
            REQUIRE(e.axes.yTicks.size() == yWant);
            REQUIRE(e.axes.xTicks.size() == xWant);
            REQUIRE(yWant >= 3u);
            REQUIRE(yWant <= 7u);
            REQUIRE(xWant >= 3u);
            REQUIRE(xWant <= 7u);
            // The legend rows are the gutter's, one per series, never a
            // hand-placed line.
            if (!isHud(e.id))
                REQUIRE(e.axes.legend.size() == e.series.size());
            for (const chart::LegendRow& row : e.axes.legend)
            {
                CHECK(std::isfinite(row.swatch.left));
                CHECK(std::isfinite(row.text.top));
            }
            // The title, x label and y label are the layout's own strings.
            REQUIRE(e.title == e.axes.title.text);
            REQUIRE(e.xLabel == e.axes.labels.x.text);
            REQUIRE(e.yLabel == e.axes.labels.y.text);
        }
    }
}