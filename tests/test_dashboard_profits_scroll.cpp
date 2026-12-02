// D1a -- the Profits tab's scroll window: the full history is reachable, the y axis
// rescales to the VISIBLE window, and the window clamps at the series' end.
//
// WHY THIS IS RED FIRST. `grep -n profitsVisibleWindow src/StatsDashboard.cpp` is empty
// at HEAD: the draw site scales the curve to the min/max of the ENTIRE bankrollSeries
// (src/StatsDashboard.cpp:1219-1221) and sizes every bar at
// `(w * 0.76f) / perRoundProfit.size()` (:1254), so a 600-round career draws 2.03 px
// bars at 1600x900 -- `std::max(1.f, barW - 1.f)` collapses every one of them to a
// 1 px hairline -- and compresses the bankroll into one flat band. Both are asserted
// here against the PURE accessor the panel will own, headlessly, through feed().
//
// The fixture is 600 synthetic rounds, one human-seat HandOutcome each, alternating
// nets: the WHOLE-series bankroll span is large (the defect), while every visible
// page's span is small (what the fix must recover). The test asserts the accessor's
// returned range equals the min/max of the VISIBLE slice, not of the whole series.

#include <catch2/catch_all.hpp>
#include "test_support.hpp"     // test_support::make_card(value, suit) -> Card
#include "Card.hpp"
#include "Constants.hpp"
#include "GameRecord.hpp"       // RoundRecord, HandOutcome, RoundRecord::netProfit()
#include "StatsDashboard.hpp"   // the panel: feed(), the window accessor, profitsPlotRect
#include "ChartPrimitives.hpp"  // chart::range -- the oracle the returned range is checked against
#include <algorithm>
#include <cmath>

namespace {

    // One human-seat hand with an explicit net: net = payout - wager (RoundRecord::netProfit()).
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

    std::vector<RoundRecord> longCareer(int rounds)
    {
        std::vector<RoundRecord> out;
        out.reserve(static_cast<std::size_t>(rounds));
        for (int i = 0; i < rounds; ++i)
        {
            // The first 300 rounds drift DOWN hard (-25/+1), so the whole-series
            // span is ~3,600 chips; the last 300 drift up gently (+11/-9), so the
            // page the operator lands on spans ~300. A y axis scaled to the
            // WHOLE series squeezes that page into 8% of its own height -- the
            // range-compression half of the vanishing-line defect.
            const bool early = i < rounds / 2;
            const int net = early ? ((i % 2 == 0) ? -25 : 1) : ((i % 2 == 0) ? 11 : -9);
            out.push_back(roundOfNet(net));
        }
        return out;
    }

    // The min/max of a slice, computed here so the test is an oracle the accessor
    // cannot share by construction.
    chart::Range sliceRange(const std::vector<long long>& series, std::size_t first, std::size_t count)
    {
        std::vector<double> values;
        for (std::size_t i = first; i < first + count && i < series.size(); ++i)
            values.push_back(static_cast<double>(series[i]));
        return chart::range(values);
    }

    // The world sizes the acceptance layer names: the small ones are the point (rule 3).
    struct WorldSize { float w; float h; };
    const WorldSize kWorlds[] = {{1280.f, 720.f}, {1024.f, 640.f}};

} // namespace

TEST_CASE("Profits:scroll: the visible window is strictly smaller than the series so no bar is under one pixel",
          "[Profits:scroll:]")
{
    StatsDashboard dashboard;
    const std::vector<RoundRecord> rounds = longCareer(600);
    dashboard.feed(PlayerStats{}, rounds);
    REQUIRE(dashboard.perRoundProfitForTest().size() == 600u);
    REQUIRE(dashboard.bankrollSeriesForTest().size() == 600u);

    for (const WorldSize& world : kWorlds)
    {
        const StatsDashboard::ProfitsWindow win =
            dashboard.profitsVisibleWindow(world.w, world.h, 0);
        const std::size_t series = dashboard.bankrollSeriesForTest().size();

        INFO("world " << world.w << "x" << world.h << ": window " << win.count << " of " << series);
        CHECK(win.count < series);
        CHECK(win.count > 0u);
        // The page is derived from the pane's pixel budget: a bar plus its gap must
        // reach one pixel, so the page can never exceed half the pane's width.
        const sf::FloatRect pane = StatsDashboard::profitsPlotRect(world.w, world.h);
        INFO("pane width " << pane.size.x << " vs page " << win.count);
        CHECK(win.count <= static_cast<std::size_t>(pane.size.x / 2.0f));
        CHECK(win.curveSamples.size() == win.count);
        CHECK(win.barNets.size() == win.count);
        CHECK(win.first + win.count <= series);
    }
}

TEST_CASE("Profits:scroll: one notch moves the window and the y range is the VISIBLE slice, not the whole series",
          "[Profits:scroll:]")
{
    StatsDashboard dashboard;
    const std::vector<RoundRecord> rounds = longCareer(600);
    dashboard.feed(PlayerStats{}, rounds);
    const std::vector<long long>& series = dashboard.bankrollSeriesForTest();

    for (const WorldSize& world : kWorlds)
    {
        const StatsDashboard::ProfitsWindow atEnd = dashboard.profitsVisibleWindow(world.w, world.h, 0);
        const StatsDashboard::ProfitsWindow older =
            dashboard.profitsVisibleWindow(world.w, world.h, -static_cast<int>(atEnd.count));

        // (b) the window moved.
        CHECK(older.first < atEnd.first);
        CHECK(older.count == atEnd.count);

        // (b) the y range comes from the VISIBLE samples. The whole-series range is
        // printed side by side with the visible one when this is red -- that pair IS
        // the vanishing-line evidence, so it is printed, not hidden behind a CHECK.
        const chart::Range whole = chart::range(std::vector<double>(series.begin(), series.end()));
        const chart::Range visible = sliceRange(series, atEnd.first, atEnd.count);
        INFO("whole-series range lo=" << whole.lo << " hi=" << whole.hi << " span=" << whole.hi - whole.lo
             << " | visible-window range lo=" << visible.lo << " hi=" << visible.hi
             << " span=" << visible.hi - visible.lo
             << " | accessor returned lo=" << atEnd.yRange.lo << " hi=" << atEnd.yRange.hi);
        CHECK(atEnd.yRange.lo == visible.lo);
        CHECK(atEnd.yRange.hi == visible.hi);
        CHECK(atEnd.yRange.hi - atEnd.yRange.lo < whole.hi - whole.lo);

        const chart::Range olderVisible = sliceRange(series, older.first, older.count);
        CHECK(older.yRange.lo == olderVisible.lo);
        CHECK(older.yRange.hi == olderVisible.hi);

        // The bars scroll with the curve (D1a-2 = (a)): the visible bar slice is the
        // same window as the visible curve slice.
        for (std::size_t i = 0; i < older.count; ++i)
            CHECK(older.barNets[i] ==
                  dashboard.perRoundProfitForTest()[older.first + i]);
    }
}

TEST_CASE("Profits:scroll: the live scroll path steps by the page the live view size implies and clamps",
          "[Profits:scroll:]")
{
    for (const WorldSize& world : kWorlds)
    {
        StatsDashboard dashboard;
        dashboard.feed(PlayerStats{}, longCareer(600));

        // The live path is what the wheel and PageUp/PageDown call: it takes the
        // view size, so its notch is the SAME page profitsVisibleWindow() derives
        // from that size -- one screen per notch, never a second page rule.
        const StatsDashboard::ProfitsWindow page = dashboard.profitsVisibleWindow(world.w, world.h, 0);
        dashboard.scrollProfits(-1, world.w, world.h);
        const StatsDashboard::ProfitsWindow older = dashboard.profitsVisibleWindow(world.w, world.h, -static_cast<int>(page.count));
        // One notch is exactly one page of the LIVE view size -- or the clamp, when
        // the series is only a little longer than one page.
        const int maxBack = static_cast<int>(600u - page.count);
        CHECK(dashboard.profitsScrollOffsetForTest() == std::max(-maxBack, -static_cast<int>(page.count)));
        CHECK(older.first == page.first - static_cast<std::size_t>(std::min(page.count, page.first)));
        CHECK(older.count == page.count);

        // Scrolling past the oldest page clamps; scrolling back to the newest clamps at 0.
        for (int i = 0; i < 100; ++i)
            dashboard.scrollProfits(-1, world.w, world.h);
        CHECK(dashboard.profitsScrollOffsetForTest() ==
              -dashboard.profitsMaxScrollOffsetForTest(world.w, world.h));
        const StatsDashboard::ProfitsWindow oldest = dashboard.profitsVisibleWindow(world.w, world.h,
                                                                   dashboard.profitsScrollOffsetForTest());
        CHECK(oldest.first == 0u);
        for (int i = 0; i < 100; ++i)
            dashboard.scrollProfits(1, world.w, world.h);
        CHECK(dashboard.profitsScrollOffsetForTest() == 0);
    }
}

TEST_CASE("Profits:scroll: the window clamps at the series' end and at its start",
          "[Profits:scroll:]")
{
    StatsDashboard dashboard;
    const std::vector<RoundRecord> rounds = longCareer(600);
    dashboard.feed(PlayerStats{}, rounds);
    const std::size_t series = dashboard.bankrollSeriesForTest().size();

    for (const WorldSize& world : kWorlds)
    {
        const StatsDashboard::ProfitsWindow newest = dashboard.profitsVisibleWindow(world.w, world.h, 0);
        const StatsDashboard::ProfitsWindow pastEnd =
            dashboard.profitsVisibleWindow(world.w, world.h, 100000);
        const StatsDashboard::ProfitsWindow pastStart =
            dashboard.profitsVisibleWindow(world.w, world.h, -100000);

        // Never past the last sample, never below 0.
        CHECK(pastEnd.first == newest.first);
        CHECK(pastEnd.first + pastEnd.count == series);
        CHECK(pastStart.first == 0u);
        CHECK(pastStart.count == newest.count);
        CHECK(pastStart.first >= 0u);
    }
}

TEST_CASE("Profits:empty: the tab names the history it read when it has nothing to draw",
          "[Profits][empty][D8a]")
{
    // D8a -- the vision pass scored the Profits tab's content area CRITICAL at 1600x900:
    // with no history the tab drew NOTHING under the tab bar. Every sibling tab says why
    // it is empty -- the Hands tab returns a NO HANDS row (src/StatsDashboard.cpp:1135-1139),
    // the Leaks tab draws "No leaks recorded yet." (:2312), the Progress tab encodes the
    // sentence as a chart-spec title (:483). The rule is stated in the Hands tab's own
    // comment: "An empty panel must say what it looked at, not be silent."
    StatsDashboard dashboard;
    const StatsDashboard::ProfitsWindow emptyWin =
        dashboard.profitsVisibleWindow(1600.f, 900.f, 0);

    // The window is honestly empty -- this is the state the draw site returns early on.
    CHECK(emptyWin.count == 0u);
    CHECK(emptyWin.curveSamples.empty());

    const std::string text = StatsDashboard::profitsEmptyText();

    // It says something, and it names the SOURCE the graph reads. A bare "no data" would
    // clear the blank screen and still tell a player nothing about where the data comes from.
    CHECK_FALSE(text.empty());
    CHECK(text.find("career") != std::string::npos);
    CHECK(text.find("No rounds recorded yet") != std::string::npos);

    // ASCII only (U13): the tab's strings are drawn with the shipped font. The cast is
    // required -- `char` is signed on x86, so `ch < '\x80'` compares against -128 and is
    // false for EVERY byte, which is a check that can never pass.
    for (const char ch : text)
        CHECK(static_cast<unsigned char>(ch) < 0x80u);

    // The line is drawn into profitsPlotRect -- the ONE rect the click and the curve read
    // -- and NOT into the graph's axes: with no data profitsVisibleWindow() returns a
    // DEFAULT window whose plot is (0,0,0,0) (src/StatsDashboard.cpp:1584), so axesLayout's
    // titleSlot computes plot.top - height and CLAMPS IT TO y 0 (src/ChartPrimitives.cpp:301-320).
    // A line drawn at the axes' title slot would land on the dashboard title. The rect is
    // fractions of the world only, so it is valid with no career: 0.12*w, 0.26*h.
    const sf::FloatRect band = StatsDashboard::profitsPlotRect(1600.f, 900.f);
    CHECK(band.position.x == 1600.f * 0.12f);
    CHECK(band.position.y == 900.f * 0.26f);
    CHECK(band.position.y >= 900.f * 0.16f);   // below the tab bar's top
    CHECK(band.position.y < 900.f);            // inside the world
    CHECK(band.position.x >= 0.f);
    CHECK(band.position.x + band.size.x <= 1600.f);

    // And the axes really are unusable in this state -- which is WHY the draw site must
    // not read them. Asserted, not assumed.
    const StatsDashboard::ProfitsGraphLayout g = dashboard.profitsGraphLayout(1600.f, 900.f);
    CHECK(g.axes.title.box.top == 0.f);
}

TEST_CASE("Profits:scroll: the smoothing click's pane is the SAME rect the curve is drawn into",

          "[Profits:scroll:]")
{
    for (const WorldSize& world : kWorlds)
    {
        // The fractions test_stats_batching.cpp locks at 1600x900 and 900x560 must
        // survive: profitsPlotRect is the ONE rect both the click and the curve read.
        const sf::FloatRect pane = StatsDashboard::profitsPlotRect(world.w, world.h);
        CHECK(pane.position.x == world.w * 0.12f);
        CHECK(pane.position.y == world.h * 0.26f);
        CHECK(pane.size.x == world.w * 0.76f);
        CHECK(pane.size.y == world.h * 0.29f);

        StatsDashboard dashboard;
        dashboard.feed(PlayerStats{}, longCareer(60));
        const StatsDashboard::ProfitsWindow win = dashboard.profitsVisibleWindow(world.w, world.h, 0);
        // The window's plot rect is DERIVED from that rect, never re-derived from
        // fresh fractions.
        CHECK(win.plot.position.x == pane.position.x);
        CHECK(win.plot.position.y == pane.position.y);
        CHECK(win.plot.size.x == pane.size.x);
        CHECK(win.plot.size.y == pane.size.y);

        // The smoothing toggle still works inside the window: the mode is panel state
        // and the accessor reads it, so the curve and the label cannot disagree.
        const StatsDashboard::ProfitsWindow raw = dashboard.profitsVisibleWindow(world.w, world.h, 0);
        dashboard.toggleSmoothingForTest();
        const StatsDashboard::ProfitsWindow smoothed = dashboard.profitsVisibleWindow(world.w, world.h, 0);
        CHECK(smoothed.curveSamples.size() == raw.curveSamples.size());
        CHECK(smoothed.curveSamples != raw.curveSamples);
        CHECK(smoothed.yRange.hi <= raw.yRange.hi);
        CHECK(smoothed.yRange.lo >= raw.yRange.lo);
    }
}