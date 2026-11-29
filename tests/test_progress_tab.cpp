// The Progress tab's AXIS SELECTION, tested headlessly through the same accessors drawProgressTab()
// reads.
//
// The tab has two axes and the whole point of the design is that they are never conflated:
//   SOURCE = which recorded history the top chart reads (Career / Daily Challenge / Tournament) --
//          across shoes, across play windows. This is historybrowser::Source, the Replay browser's
//          model, reused.
//   SCOPE  = the bottom chart's window (this shoe / this session) -- within ONE open play window.
//          This is U12's axis.
// The vocabulary decision (CONTEXT.md §5) was opened because both concepts are now in the product, and a single switch
// offering "session" and "Daily" as siblings would be offering two incommensurable things. These tests
// are the executable form of that decision: the axes are independent, and every series is labelled.

#include <catch2/catch_all.hpp>

#include "StatsDashboard.hpp"
#include "HistoryBrowser.hpp"
#include "GameRecord.hpp"
#include "PresentationLayout.hpp"

// D1b -- the colour helpers live in the chart namespace, and the new cases read them
// directly (gainBands / lossBands / bandArea) alongside the panel's own accessors.
// StatsDashboard.hpp already includes this header; the include is stated here so the
// TU says what it uses rather than leaning on a transitive one.
#include "ChartPrimitives.hpp"

#include <string>
#include <vector>
#include <algorithm>
#include <iostream>
#include <cmath>   // D1b: std::fmod in the hue test

namespace {

ShoeRecord shoeEndingAt(int bankroll)
{
    ShoeRecord s;
    s.bankrollAtShoeEnd = bankroll;
    return s;
}

StatsDashboard::ProgressData dataWith(bool career, bool daily, bool tournament)
{
    StatsDashboard::ProgressData d;
    if (career)
        d.career = {shoeEndingAt(1000), shoeEndingAt(900), shoeEndingAt(1100)};
    if (daily)
        d.daily = {shoeEndingAt(500), shoeEndingAt(600)};
    if (tournament)
        d.tournament = {shoeEndingAt(700)};
    d.shoeBankroll = {0.0, 10.0, -5.0};
    d.sessionBankroll = {0.0, 10.0, -5.0, 20.0, 15.0};
    return d;
}

bool asciiOnly(const char* text)
{
    for (const char* p = text; *p; ++p)
        if (static_cast<unsigned char>(*p) >= 0x80)
            return false;
    return true;
}

// Look a drawn element up BY ID. A pointer into the caller's vector, so `->title` reads
// the element the tab would draw; a miss throws, which is how "the builder forgot an
// element" reports. hasSpec() is the membership half the first case asks for.
const StatsDashboard::ProgressChartSpec* findSpec(const std::vector<StatsDashboard::ProgressChartSpec>& specs,
                                                  const std::string& id)
{
    for (const auto& s : specs)
        if (s.id == id)
            return &s;
    throw std::runtime_error("no spec element named " + id);
}

bool hasSpec(const std::vector<StatsDashboard::ProgressChartSpec>& specs, const std::string& id)
{
    for (const auto& s : specs)
        if (s.id == id)
            return true;
    return false;
}

} // namespace

TEST_CASE("Progress is a fourth tab and the existing tab order is unchanged", "[ProgressTab]")
{
    StatsDashboard dash;
    CHECK(dash.currentTabForTest() == StatsDashboard::Tab::Overview);

    dash.nextTabForTest();
    CHECK(dash.currentTabForTest() == StatsDashboard::Tab::Hands);
    dash.nextTabForTest();
    CHECK(dash.currentTabForTest() == StatsDashboard::Tab::Profits);
    dash.nextTabForTest();
    CHECK(dash.currentTabForTest() == StatsDashboard::Tab::Progress);

    // Updated when the Leaks tab was appended: the cycle is five tabs, so the forward wrap from
    // Progress lands on Leaks and the backward wrap from Overview lands on Leaks, not Progress.
    // The contract is unchanged -- cycling wraps in both directions and visits every tab -- and
    // Progress keeps its index 3, which the checks above already prove.
    dash.nextTabForTest();
    CHECK(dash.currentTabForTest() == StatsDashboard::Tab::Leaks);
    dash.nextTabForTest();
    CHECK(dash.currentTabForTest() == StatsDashboard::Tab::Overview);

    dash.prevTabForTest();
    CHECK(dash.currentTabForTest() == StatsDashboard::Tab::Leaks);
}

TEST_CASE("the source axis opens on the first NON-EMPTY recorded history", "[ProgressTab]")
{
    // The Replay browser's rule, reused: the three histories are populated by three different session
    // kinds, so "exactly one is non-empty" is the common case, and a chart that opens on an empty list
    // reads as a broken feature.
    StatsDashboard careerOnly;
    careerOnly.setProgressData(dataWith(true, false, false));
    CHECK(careerOnly.progressSource() == historybrowser::Source::Career);

    StatsDashboard dailyOnly;
    dailyOnly.setProgressData(dataWith(false, true, false));
    CHECK(dailyOnly.progressSource() == historybrowser::Source::Daily);

    StatsDashboard tournamentOnly;
    tournamentOnly.setProgressData(dataWith(false, false, true));
    CHECK(tournamentOnly.progressSource() == historybrowser::Source::Tournament);

    // Nothing recorded at all: Career, which is the honest answer (an empty list, labelled as such).
    StatsDashboard empty;
    empty.setProgressData(StatsDashboard::ProgressData{});
    CHECK(empty.progressSource() == historybrowser::Source::Career);
    CHECK(empty.progressCareerSeries().empty());
}

TEST_CASE("cycling the source skips empty histories and is a no-op when only one is populated",
          "[ProgressTab]")
{
    StatsDashboard dash;
    dash.setProgressData(dataWith(true, false, true));

    CHECK(dash.progressSource() == historybrowser::Source::Career);
    dash.cycleProgressSource();
    CHECK(dash.progressSource() == historybrowser::Source::Tournament);   // Daily is empty: skipped
    dash.cycleProgressSource();
    CHECK(dash.progressSource() == historybrowser::Source::Career);

    // All three populated: a full cycle visits each.
    StatsDashboard all;
    all.setProgressData(dataWith(true, true, true));
    std::vector<int> seen;
    for (int i = 0; i < 3; ++i)
    {
        seen.push_back(static_cast<int>(all.progressSource()));
        all.cycleProgressSource();
    }
    CHECK(seen == std::vector<int>{0, 1, 2});

    // One populated source: cycling must not move onto an empty list. It stays put, so the keypress is
    // a no-op rather than a flicker onto a chart with nothing in it.
    StatsDashboard one;
    one.setProgressData(dataWith(true, false, false));
    for (int i = 0; i < 4; ++i)
        one.cycleProgressSource();
    CHECK(one.progressSource() == historybrowser::Source::Career);
}

TEST_CASE("the top chart reads exactly the selected source's shoes", "[ProgressTab]")
{
    StatsDashboard dash;
    dash.setProgressData(dataWith(true, true, true));

    dash.cycleProgressSource();   // Career -> Daily
    CHECK(dash.progressSource() == historybrowser::Source::Daily);
    CHECK(dash.progressCareerSeriesForTest() == std::vector<double>{500.0, 600.0});

    dash.cycleProgressSource();   // Daily -> Tournament
    CHECK(dash.progressCareerSeriesForTest() == std::vector<double>{700.0});

    dash.cycleProgressSource();   // Tournament -> Career
    CHECK(dash.progressCareerSeriesForTest() == std::vector<double>{1000.0, 900.0, 1100.0});
}

TEST_CASE("the scope axis is independent of the source axis", "[ProgressTab]")
{
    // The §G #6 decision, as an assertion: two axes, two controls, and moving one never moves the
    // other. A single switch over {Career, Daily, Tournament, session} is exactly what this rules out.
    StatsDashboard dash;
    dash.setProgressData(dataWith(true, true, true));

    CHECK_FALSE(dash.progressScopeIsSession());
    CHECK(dash.progressLiveSeriesForTest().size() == 3);      // this shoe

    dash.toggleProgressScope();
    CHECK(dash.progressScopeIsSession());
    CHECK(dash.progressLiveSeriesForTest().size() == 5);      // this session
    CHECK(dash.progressSource() == historybrowser::Source::Career);   // source untouched

    dash.cycleProgressSource();
    CHECK(dash.progressSource() == historybrowser::Source::Daily);
    CHECK(dash.progressScopeIsSession());                     // scope untouched
}

TEST_CASE("every chart is labelled with the axis it is showing", "[ProgressTab]")
{
    // The "any surface reading shoe history must say which mode it reads" rule, and the reason the
    // scope label names the window: an unlabelled career curve silently omits Daily play, and an
    // unlabelled live curve reads as a career curve when in fact it resets at every shoe boundary.
    StatsDashboard dash;
    dash.setProgressData(dataWith(true, true, true));

    CHECK(std::string(dash.progressSourceLabel()) == "Career");
    CHECK(std::string(dash.progressLiveLabel()).find("shoe") != std::string::npos);

    dash.cycleProgressSource();
    CHECK(std::string(dash.progressSourceLabel()) == "Daily Challenge");

    dash.toggleProgressScope();
    CHECK(std::string(dash.progressLiveLabel()).find("session") != std::string::npos);
    CHECK(std::string(dash.progressSourceLabel()) == "Daily Challenge");   // scope moved, source label did not

    // U13: every string that reaches sf::Text must be ASCII -- SFML 3 decodes std::string as ANSI.
    CHECK(asciiOnly(dash.progressSourceLabel()));
    CHECK(asciiOnly(dash.progressLiveLabel()));
}

// ---------------------------------------------------------------------------
// C1c -- name every string the Progress tab draws, and prove each chart communicates.
//
// The operator's words (critiques.MD line 7): "The progress tab is really confusing, I'm not
// sure what is even being conveyed with these graphs, maybe we can remove them unless you can
// explain what they mean." The 2026-11-13 evidence capture (tools/visual_check/capture_progress_tab.py)
// checked that against the screen and agreed: the tab drew a title, a jagged shape, a red blob
// and a 13px range caption -- no units, no legend, nothing naming the shading or the two strokes.
// So the fix is not a retheme: it is a NAME for every drawn element, from a builder the tab
// draws from and a test asserts on -- one source of truth (rule 7).
//
// The gate is the spec, not the pixels: `progressChartSpec()` returns, for every element the
// tab draws, its id, title, y quantity, unit, x range and legend line. The band geometry
// (PresentationLayout::progressPanelLayout) is asserted at 1280x800 and 900x560 -- never at
// the 1600x900 design size, which is the one size at which a hand-placed panel fits.
// ---------------------------------------------------------------------------

TEST_CASE("Progress:meaning: every chart the tab draws is named by a spec with title, quantity, unit and range",
          "[ProgressMeaning]")
{
    StatsDashboard dash;
    dash.setProgressData(dataWith(true, true, true));

    const std::vector<StatsDashboard::ProgressChartSpec> specs = dash.progressChartSpecForTest();

    // Every element the tab draws is in the list, by id -- not a subset the builder forgot.
    for (const char* id : {"top-career-curve", "top-drawdown-shading", "top-maxmin-strokes",
                           "bottom-live-curve", "top-empty-line", "bottom-empty-line", "hint-line"})
        CHECK(hasSpec(specs, id));

    // A named element is a described element: no empty field, no non-ASCII field.
    for (const auto& s : specs)
    {
        CHECK_FALSE(s.id.empty());
        CHECK_FALSE(s.title.empty());
        CHECK_FALSE(s.yQuantity.empty());
        CHECK_FALSE(s.unit.empty());
        CHECK_FALSE(s.xRange.empty());
        CHECK(PresentationLayout::isSfmlSafeAscii(s.id));
        CHECK(PresentationLayout::isSfmlSafeAscii(s.title));
        CHECK(PresentationLayout::isSfmlSafeAscii(s.yQuantity));
        CHECK(PresentationLayout::isSfmlSafeAscii(s.unit));
        CHECK(PresentationLayout::isSfmlSafeAscii(s.xRange));
        CHECK(PresentationLayout::isSfmlSafeAscii(s.legend));
    }

    // The strings come from the accessors the renderer reads, so the spec and the screen
    // cannot name different things: the top chart's title carries the source label, the
    // bottom chart's carries the scope label.
    CHECK(findSpec(specs, "top-career-curve")->title.find(dash.progressSourceLabel()) != std::string::npos);
    CHECK(findSpec(specs, "bottom-live-curve")->title.find(dash.progressLiveLabel()) != std::string::npos);
}

TEST_CASE("Progress:meaning: no chart is drawn without a title", "[ProgressMeaning]")
{
    StatsDashboard dash;
    dash.setProgressData(dataWith(true, false, false));

    // The rule as an assertion: a chart that puts ink on the panel has a name, and the
    // spec's plotsData flag is the tab's own "am I drawing this" answer, so a test that
    // moves the data moves the flag with it.
    CHECK(findSpec(dash.progressChartSpecForTest(), "top-career-curve")->plotsData);
    CHECK_FALSE(findSpec(dash.progressChartSpecForTest(), "top-career-curve")->title.empty());

    // Nothing recorded: the chart stops plotting, and the empty line takes its place.
    StatsDashboard empty;
    empty.setProgressData(StatsDashboard::ProgressData{});
    const std::vector<StatsDashboard::ProgressChartSpec> specs = empty.progressChartSpecForTest();
    CHECK_FALSE(findSpec(specs, "top-career-curve")->plotsData);
    CHECK_FALSE(findSpec(specs, "bottom-live-curve")->plotsData);
    CHECK_FALSE(findSpec(specs, "top-empty-line")->title.empty());
    CHECK_FALSE(findSpec(specs, "bottom-empty-line")->title.empty());

    // A chart is never drawn by the renderer without the spec naming it: the count of
    // titled chart elements equals the count of chart elements, at every selection.
    for (const auto& s : specs)
        CHECK_FALSE(s.title.empty());
}

TEST_CASE("Progress:meaning: the drawdown shading is a named element with its own legend line",
          "[ProgressMeaning]")
{
    StatsDashboard dash;
    dash.setProgressData(dataWith(true, false, false));
    const std::vector<StatsDashboard::ProgressChartSpec> specs = dash.progressChartSpecForTest();

    const StatsDashboard::ProgressChartSpec& shading = *findSpec(specs, "top-drawdown-shading");
    const StatsDashboard::ProgressChartSpec& curve = *findSpec(specs, "top-career-curve");

    // The shading is not a decoration: it is an element with its own name, its own quantity
    // and unit, and it is named on the legend line the chart draws.
    CHECK(shading.plotsData);
    CHECK(shading.title.find("drawdown") != std::string::npos);
    CHECK(shading.yQuantity.find("running peak") != std::string::npos);
    CHECK(shading.unit == curve.unit);
    CHECK(shading.xRange == curve.xRange);
    CHECK(curve.legend.find(shading.title) != std::string::npos);

    // The shading is only drawn when the series actually declines -- a rising career has no
    // drawdown to shade, so the element must not claim one.
    StatsDashboard rising;
    StatsDashboard::ProgressData up;
    up.career = {shoeEndingAt(100), shoeEndingAt(200), shoeEndingAt(300)};
    rising.setProgressData(up);
    CHECK_FALSE(findSpec(rising.progressChartSpecForTest(), "top-drawdown-shading")->plotsData);
}

TEST_CASE("Progress:meaning: the max and min strokes collapse to one series when a bucket is one shoe wide",
          "[ProgressMeaning]")
{
    // The two strokes over the curve are a DOWNSAMPLING device, not two data series: they are
    // the max and the min of each bucket. When a bucket holds one shoe, max == min and the
    // pair is one line -- and a legend that still says "highest and lowest" is then a lie.
    // `short` and `long` are alternative tokens (reserved keywords), so they cannot name an
    // object -- the narrow/bucket variables are named narrowTab / wideTab instead.
    StatsDashboard narrowTab;
    narrowTab.setProgressData(dataWith(true, false, false));   // three shoes: one bucket each
    const std::string narrow = findSpec(narrowTab.progressChartSpecForTest(), "top-maxmin-strokes")->legend;
    CHECK(narrow.find("one series") != std::string::npos);
    CHECK(narrow.find("two series") == std::string::npos);

    // A career longer than the tab's pixel budget: buckets hold many shoes, so the strokes
    // really are two series and the legend must say so.
    StatsDashboard::ProgressData wide;
    for (int i = 0; i < 400; ++i)
        wide.career.push_back(shoeEndingAt(1000 + (i % 7) * 37 - (i % 3) * 11));
    StatsDashboard wideTab;
    wideTab.setProgressData(wide);
    const std::string broad = findSpec(wideTab.progressChartSpecForTest(), "top-maxmin-strokes")->legend;
    CHECK(broad.find("two series") != std::string::npos);
    CHECK(broad.find("one series") == std::string::npos);
}

TEST_CASE("Progress:meaning: every spec string is ASCII-safe", "[ProgressMeaning]")
{
    // U13: SFML 3 decodes std::string as ANSI, so a non-ASCII literal reaches the screen as
    // control characters. The tab's own strings are asserted through the shipped predicate,
    // for every selection -- the labels are built from progressSourceLabel()/progressLiveLabel(),
    // which change with the axes.
    for (int source = 0; source < 3; ++source)
    {
        StatsDashboard dash;
        dash.setProgressData(dataWith(true, true, true));
        for (int move = 0; move <= source; ++move)
            dash.cycleProgressSource();
        for (int scope = 0; scope < 2; ++scope)
        {
            if (scope == 1)
                dash.toggleProgressScope();
            for (const auto& s : dash.progressChartSpecForTest())
                CHECK(PresentationLayout::isSfmlSafeAscii(s.id + s.title + s.yQuantity +
                                                          s.unit + s.xRange + s.legend));
        }
    }
}

TEST_CASE("Progress:meaning: the label bands do not overlap at 1280x800 and 900x560",
          "[ProgressMeaning]")
{
    // The band model, asserted at the two sizes the defect class was measured at -- never at
    // the 1600x900 design size, which is the one size a hand-placed panel fits (U3/U11).
    struct Size { float w; float h; } sizes[] = {{1280.f, 800.f}, {900.f, 560.f}};
    for (const auto& s : sizes)
    {
        const PresentationLayout::ProgressPanelLayout top =
            PresentationLayout::progressPanelLayout(s.w, s.h, true);
        const PresentationLayout::ProgressPanelLayout bottom =
            PresentationLayout::progressPanelLayout(s.w, s.h, false);

        CHECK(top.fits);
        CHECK(bottom.fits);

        // Every band contains its own line box, and the pitch never shrinks with the size.
        CHECK(top.titleHeight >= PresentationLayout::kProgressTitleHeight);
        CHECK(top.captionHeight >= PresentationLayout::kProgressCaptionHeight);
        CHECK(top.legendHeight >= PresentationLayout::kProgressLegendHeight);
        CHECK(top.plotBottom > top.plotTop);
        CHECK(bottom.plotBottom > bottom.plotTop);

        // Disjoint by construction: title < plot < caption < legend < next panel.
        CHECK(top.titleY + top.titleHeight <= top.plotTop);
        CHECK(top.plotBottom <= top.captionY);
        CHECK(top.captionY + top.captionHeight <= top.legendY);
        CHECK(top.legendY + top.legendHeight <= bottom.titleY);
        CHECK(bottom.titleY + bottom.titleHeight <= bottom.plotTop);
        CHECK(bottom.plotBottom <= bottom.captionY);
        CHECK(bottom.captionY + bottom.captionHeight <= bottom.legendY);

        // Everything is inside the world rect and inside the panel's columns.
        CHECK(top.titleY >= 0.f);
        CHECK(bottom.legendY + bottom.legendHeight <= s.h - 24.f);
        CHECK(bottom.textLeft >= 0.f);
        CHECK(bottom.textLeft + bottom.textWidth <= s.w);

        // The two charts' bands never share ink, in either order.
        CHECK(top.legendY + top.legendHeight <= bottom.titleY);
        CHECK(top.plotBottom <= bottom.titleY);
    }
}

TEST_CASE("Progress:meaning: an empty chart says what is missing and over what range",
          "[ProgressMeaning]")
{
    // "Nothing here" is only honest if it says where "here" is: the source it looked for and
    // the window it looked over. An empty chart that says nothing reads as a broken feature.
    StatsDashboard dash;
    StatsDashboard::ProgressData d;
    d.career = {shoeEndingAt(10)};   // career populated, daily is not
    dash.setProgressData(d);
    dash.cycleProgressSource();      // lands on the next NON-EMPTY source
    CHECK(dash.progressSource() == historybrowser::Source::Career);

    StatsDashboard empty;
    empty.setProgressData(StatsDashboard::ProgressData{});
    const auto specs = empty.progressChartSpecForTest();
    const StatsDashboard::ProgressChartSpec& topEmpty = *findSpec(specs, "top-empty-line");
    const StatsDashboard::ProgressChartSpec& bottomEmpty = *findSpec(specs, "bottom-empty-line");

    CHECK(topEmpty.title.find("No ") == 0u);
    CHECK(topEmpty.title.find(empty.progressSourceLabel()) != std::string::npos);
    CHECK(topEmpty.title.find("recorded") != std::string::npos);
    CHECK_FALSE(topEmpty.xRange.empty());
    CHECK(topEmpty.xRange.find("shoes") != std::string::npos);

    CHECK(bottomEmpty.title.find("Nothing played") == 0u);
    CHECK(bottomEmpty.title.find("this shoe") != std::string::npos);
    CHECK_FALSE(bottomEmpty.xRange.empty());
    CHECK(bottomEmpty.xRange.find("rounds") != std::string::npos);

    // The scope axis moves the empty line's range with it -- the two windows are never the
    // same sentence.
    empty.toggleProgressScope();
    const auto session = empty.progressChartSpecForTest();
    CHECK(findSpec(session, "bottom-empty-line")->title.find("this session") != std::string::npos);
    CHECK(findSpec(session, "bottom-empty-line")->xRange.find("session") != std::string::npos);
    CHECK(findSpec(session, "top-empty-line")->title == topEmpty.title);   // source untouched
}

// ---------------------------------------------------------------------------
// C1c step 3 -- the tab's OWN VOCABULARY, printed. The investigation item's point is that
// the operator must be able to READ what the tab conveys, so the strings are dumped, not
// merely asserted non-empty. The dump is generated by walking progressChartSpecForTest() at
// the two non-1600x900 world bases the defect class was measured at -- never hand-written,
// so what lands in RESULT.md is what the code draws.
// ---------------------------------------------------------------------------
TEST_CASE("Progress:meaning: print every string the tab draws at 1280x800 and 900x560",
          "[ProgressMeaning]")
{
    StatsDashboard dash;
    dash.setProgressData(dataWith(true, true, true));

    // The two sizes the band model is asserted at (U3/U11: never the 1600x900 design size).
    struct Size { float w; float h; } sizes[] = {{1280.f, 800.f}, {900.f, 560.f}};

    for (const auto& s : sizes)
    {
        const PresentationLayout::ProgressPanelLayout top =
            PresentationLayout::progressPanelLayout(s.w, s.h, true);
        const PresentationLayout::ProgressPanelLayout bottom =
            PresentationLayout::progressPanelLayout(s.w, s.h, false);

        std::cout << "PROGRESS-STRINGS[" << static_cast<int>(s.w) << "x" << static_cast<int>(s.h)
                  << "] elements:" << std::endl;

        // Walk the spec -- the same vector the renderer reads -- and print every string.
        const auto specs = dash.progressChartSpecForTest();
        for (const auto& e : specs)
            std::cout << "  " << e.id << " | " << e.title << " | y: " << e.yQuantity << " in "
                      << e.unit << " | " << e.xRange << " | " << e.legend << std::endl;

        // The world-unit y of the bands the labels are placed in, so the dump shows the
        // positions are derived from the world rect rather than from window pixels.
        std::cout << "  bands | top.titleY=" << top.titleY << " top.plotTop=" << top.plotTop
                  << " top.plotBottom=" << top.plotBottom << " top.captionY=" << top.captionY
                  << " top.legendY=" << top.legendY << " bottom.titleY=" << bottom.titleY
                  << " bottom.legendY=" << bottom.legendY << " bottom.legendBottom="
                  << bottom.legendY + bottom.legendHeight << std::endl;

        // Non-vacuity of the dump itself: the walk found the elements the tab draws.
        CHECK_FALSE(specs.empty());
        CHECK(specs.size() >= 7u);
        CHECK(top.fits);
        CHECK(bottom.fits);
    }
}

// =========================================================================
// D1b -- the COLOUR half of the Progress tab.
//
// The operator's complaint was that the gains are invisible while the drawdowns
// are a red band: "shading must mean drawdown, not everything red". The
// encoding is a fill under the curve split at the START BANKROLL, blue above
// and orange below, and the drawdown band keeps its peak-to-trough geometry
// while losing its red. Every colour the panel puts down has a legend entry
// naming it, so the screen and the legend cannot drift.
// =========================================================================

TEST_CASE("Progress:color: a rising series yields a gain band with positive area and a falling one yields none",
          "[ProgressColor]")
{
    // The frame is in world units, and the baseline is the START bankroll -- the
    // same base the operator reads a bankroll curve against.
    const chart::Frame frame{100.0f, 700.0f, 100.0f, 500.0f};
    const sf::Color gain(33, 102, 172, 90);

    const std::vector<double> rising{100.0, 200.0, 300.0};
    const std::vector<double> falling{300.0, 200.0, 100.0};

    // A rising series is ABOVE its start bankroll everywhere: the fill is real
    // ink, so it must be non-empty AND have area. Area, never size -- see below.
    const std::vector<sf::Vertex> up = chart::gainBands(rising, frame, gain, rising.front());
    CHECK_FALSE(up.empty());
    CHECK(chart::bandArea(up) > 0.0);

    // A falling series never goes above its start bankroll, so it claims no gain
    // band at all: the honest answer is an empty vector, not a zero-height one.
    const std::vector<sf::Vertex> none = chart::gainBands(falling, frame, gain, falling.front());
    CHECK(none.size() == 0u);
    CHECK(chart::bandArea(none) == 0.0);

    // The mirror half: a falling series fills below the start bankroll, a rising
    // one claims no loss band.
    const std::vector<sf::Vertex> down = chart::lossBands(falling, frame, gain, falling.front());
    CHECK_FALSE(down.empty());
    CHECK(chart::bandArea(down) > 0.0);
    CHECK(chart::lossBands(rising, frame, gain, rising.front()).size() == 0u);

    // The guards the rest of the file insists on: no samples, one sample, and a
    // series that never crosses the baseline are all "nothing to fill".
    CHECK(chart::gainBands({}, frame, gain, 0.0).size() == 0u);
    CHECK(chart::gainBands({10.0}, frame, gain, 0.0).size() == 0u);
    const std::vector<double> flat{250.0, 250.0, 250.0};
    CHECK(chart::bandArea(chart::gainBands(flat, frame, gain, 250.0)) == 0.0);
    CHECK(chart::bandArea(chart::lossBands(flat, frame, gain, 250.0)) == 0.0);

    // A crossing series is clipped at the baseline, not extrapolated: the area is
    // the part of the curve on that side of the base, so a series half above and
    // half below yields strictly less area than the whole plot.
    const std::vector<double> crossing{100.0, 300.0, 100.0};
    const double clipped = chart::bandArea(chart::gainBands(crossing, frame, gain, 200.0));
    CHECK(clipped > 0.0);
    CHECK(clipped < chart::bandArea(chart::gainBands(crossing, frame, gain, 100.0)));
}

TEST_CASE("Progress:color: the drawdown band stays peak-to-trough: area for a falling series, zero area for a rising one",
          "[ProgressColor]")
{
    const chart::Frame frame{100.0f, 700.0f, 100.0f, 500.0f};
    const sf::Color orange(217, 119, 6, 120);

    const std::vector<double> rising{100.0, 200.0, 300.0};
    const std::vector<double> falling{300.0, 200.0, 100.0};

    // The band keeps its MEANING: it is measured from the running peak, so a
    // series that declines has area between the peak and the trough.
    CHECK(chart::bandArea(chart::drawdownBands(falling, frame, orange)) > 0.0);

    // A rising series never falls below its own peak, so the band is honest:
    // zero AREA. Never size() -- drawdownBands emits 6 vertices per segment
    // even at zero height (src/ChartPrimitives.cpp:100-117), which is exactly
    // why a size-based "empty" claim here would be vacuous.
    CHECK(chart::bandArea(chart::drawdownBands(rising, frame, orange)) == 0.0);

    // The recolouring is the ONLY thing that changed: the same series gives the
    // same area under the old red and under the new orange, so the geometry
    // gate cannot be satisfied by a narrower band.
    const double oldRed = chart::bandArea(chart::drawdownBands(falling, frame, sf::Color(120, 40, 40, 120)));
    const double newOrange = chart::bandArea(chart::drawdownBands(falling, frame, orange));
    CHECK(oldRed == newOrange);

    // The two encodings are different questions: the gain fill is measured from
    // the start bankroll, the drawdown from the running peak. A series that
    // rises then falls has both, and neither is the other.
    const std::vector<double> riseThenFall{100.0, 300.0, 200.0};
    CHECK(chart::bandArea(chart::gainBands(riseThenFall, frame, orange, riseThenFall.front())) > 0.0);
    CHECK(chart::bandArea(chart::drawdownBands(riseThenFall, frame, orange)) > 0.0);
    CHECK(chart::bandArea(chart::gainBands(riseThenFall, frame, orange, riseThenFall.front())) !=
          chart::bandArea(chart::drawdownBands(riseThenFall, frame, orange)));
}

TEST_CASE("Progress:color: every colour the panel emits has a legend entry naming it",
          "[ProgressColor]")
{
    StatsDashboard dash;
    dash.setProgressData(dataWith(true, false, false));
    const std::vector<StatsDashboard::ProgressChartSpec> specs = dash.progressChartSpecForTest();
    const std::vector<chart::LegendEntry> entries = dash.progressLegendEntries();
    const std::vector<sf::Color> emitted = dash.progressColors();

    // A colour nobody names is the defect: every colour the panel puts down
    // appears in the legend, and the entry count can never be below it.
    CHECK_FALSE(entries.empty());
    CHECK(entries.size() >= emitted.size());
    for (const sf::Color& c : emitted)
    {
        bool named = false;
        for (const chart::LegendEntry& e : entries)
            if (e.color == c)
                named = true;
        CHECK(named);
    }

    // Every element the tab draws is named by an entry, and the entry's name
    // carries the element's own title -- the legend and the chart cannot call
    // the same ink two different things.
    for (const auto& s : specs)
    {
        if (!s.plotsData)
            continue;
        bool named = false;
        for (const chart::LegendEntry& e : entries)
            if (e.name.find(s.title) != std::string::npos)
                named = true;
        CHECK(named);
    }

    // The fills, the curve, the two strokes and the live curve are the ink on
    // this panel; each is named by its own element's title.
    for (const char* id : {"top-career-curve", "top-gain-shading", "top-loss-shading",
                           "top-drawdown-shading", "top-maxmin-strokes", "bottom-live-curve"})
    {
        const StatsDashboard::ProgressChartSpec& s = *findSpec(specs, id);
        CHECK(s.plotsData);
        bool named = false;
        for (const chart::LegendEntry& e : entries)
            if (e.name.find(s.title) != std::string::npos)
                named = true;
        CHECK(named);
    }

    // The names are ASCII (U13) and never empty -- an entry that draws nothing
    // is a colour key with no key.
    for (const chart::LegendEntry& e : entries)
    {
        CHECK_FALSE(e.name.empty());
        CHECK(PresentationLayout::isSfmlSafeAscii(e.name));
    }

    // The legend lines the new colours need must not steal the panel's stack:
    // the count moved from 2 to 4, and the band model solves BOTH panels from
    // ONE count, so the count is passed to both calls. Measured: plotEach 43.2
    // world units at 900x560 and 144.0 at 1280x800, fits true at both. This is
    // the band case above with the new count -- it is not weakened.
    const float sizes[][2] = {{1280.f, 800.f}, {900.f, 560.f}};
    for (const auto& s : sizes)
    {
        const PresentationLayout::ProgressPanelLayout top =
            PresentationLayout::progressPanelLayout(s[0], s[1], true, 4);
        const PresentationLayout::ProgressPanelLayout bottom =
            PresentationLayout::progressPanelLayout(s[0], s[1], false, 4);
        CHECK(top.fits);
        CHECK(bottom.fits);
        CHECK(top.plotBottom > top.plotTop);
        CHECK(bottom.plotBottom > bottom.plotTop);
        CHECK(top.legendY + top.legendHeight <= bottom.titleY);
        CHECK(bottom.legendY + bottom.legendHeight <= s[1] - 24.f);
    }

    // The guards, asserted at the two extremes of the axis. A career that only
    // climbs is ABOVE its start bankroll everywhere, so it claims a gain band
    // and no loss band -- and no drawdown band, because it never falls below
    // its own peak. Three questions, three answers, one series.
    StatsDashboard rising;
    StatsDashboard::ProgressData up;
    up.career = {shoeEndingAt(100), shoeEndingAt(200), shoeEndingAt(300)};
    rising.setProgressData(up);
    // A career that only climbs is ABOVE its start bankroll everywhere: it claims
    // a gain band and no loss band, and no drawdown band -- the three guards
    // answer three different questions about the same series.
    CHECK(findSpec(rising.progressChartSpecForTest(), "top-gain-shading")->plotsData);
    CHECK_FALSE(findSpec(rising.progressChartSpecForTest(), "top-loss-shading")->plotsData);
    CHECK_FALSE(findSpec(rising.progressChartSpecForTest(), "top-drawdown-shading")->plotsData);

    // A falling career claims no gain band either: the base is the START bankroll,
    // so "falling from the start" is all-loss.
    StatsDashboard falling;
    StatsDashboard::ProgressData down;
    down.career = {shoeEndingAt(300), shoeEndingAt(200), shoeEndingAt(100)};
    falling.setProgressData(down);
    CHECK_FALSE(findSpec(falling.progressChartSpecForTest(), "top-gain-shading")->plotsData);
    CHECK(findSpec(falling.progressChartSpecForTest(), "top-loss-shading")->plotsData);

    // Nothing recorded: no element that needs data claims ink, and the legend
    // emits no fill colour.
    StatsDashboard empty;
    empty.setProgressData(StatsDashboard::ProgressData{});
    for (const char* id : {"top-career-curve", "top-gain-shading", "top-loss-shading",
                           "top-drawdown-shading", "top-maxmin-strokes", "bottom-live-curve"})
        CHECK_FALSE(findSpec(empty.progressChartSpecForTest(), id)->plotsData);
    for (const sf::Color& c : empty.progressColors())
        CHECK(c != sf::Color(33, 102, 172, 90));
}

TEST_CASE("Progress:color: the gain and loss encodings differ in hue by at least 90 degrees, not only in luminance",
          "[ProgressColor]")
{
    // HSL hue of an sf::Color, the same maths every colour picker uses. The
    // question the operator asked is separability, and luminance alone cannot
    // answer it: a dark red and a dark green have the same luma.
    auto hueOf = [](const sf::Color& c) {
        const double r = static_cast<double>(c.r) / 255.0;
        const double g = static_cast<double>(c.g) / 255.0;
        const double b = static_cast<double>(c.b) / 255.0;
        const double mx = std::max({r, g, b});
        const double mn = std::min({r, g, b});
        if (!(mx > mn))
            return 0.0;   // achromatic: no hue to separate
        const double d = mx - mn;
        double h = 0.0;
        if (mx == r)
            h = std::fmod((g - b) / d, 6.0);
        else if (mx == g)
            h = (b - r) / d + 2.0;
        else
            h = (r - g) / d + 4.0;
        double degrees = h * 60.0;
        if (degrees < 0.0)
            degrees += 360.0;
        return degrees;
    };
    auto hueMargin = [](double a, double b) {
        const double d = (a > b ? a - b : b - a);
        return d > 180.0 ? 360.0 - d : d;
    };

    // A panel WITH data: progressColors() emits the ink the panel would draw,
    // so an empty panel emits no fills and the margin below would be a margin
    // between two constants nobody draws. The fixture's curve crosses its start
    // bankroll, so it has ink on both sides of the base.
    StatsDashboard dash;
    dash.setProgressData(dataWith(true, false, false));
    const std::vector<sf::Color> emitted = dash.progressColors();

    // The two directions of the SAME quantity, separated by hue rather than by
    // brightness: Okabe-Ito blue and orange, which deuteranopes and protanopes
    // tell apart, unlike red/green.
    const sf::Color gain(33, 102, 172, 90);
    const sf::Color loss(217, 119, 6, 120);
    CHECK(hueMargin(hueOf(gain), hueOf(loss)) >= 90.0);

    // The gain encoding is blue, not green: a green-dominant fill would repeat
    // the red/green pair the operator's screen already cannot read.
    // The gain colour's LARGEST channel is blue, so it is not green-dominant:
    // a green-dominant fill would put the tab back into the red/green pair the
    // operator's screen already cannot read.
    CHECK(gain.b > gain.g);
    CHECK(gain.b > gain.r);
    CHECK_FALSE(gain.g > gain.b);

    // The red-fill predicate, the same shape the on-screen probe G5 counts with:
    // a colour whose RED channel dominates is a red fill, whatever its alpha.
    auto isRedFill = [](const sf::Color& c) {
        const int r = c.r, g = c.g, b = c.b;
        return r > 90 && g < 70 && b < 70 && r > 2 * g;
    };

    // The panel carries no red at all -- the old (120,40,40) drawdown fill is
    // gone, and no second red has been added in its place.
    for (const sf::Color& c : emitted)
    {
        CHECK(c != sf::Color(120, 40, 40, 120));
        CHECK_FALSE(isRedFill(c));
    }

    // The fills are the two colours the panel emits, so the margin asserted
    // above is a margin between INK on the screen, not between two constants
    // nobody draws.
    bool gainEmitted = false;
    bool lossEmitted = false;
    for (const sf::Color& c : emitted)
    {
        if (c == gain)
            gainEmitted = true;
        if (c == loss)
            lossEmitted = true;
    }
    CHECK(gainEmitted);
    CHECK(lossEmitted);
}
