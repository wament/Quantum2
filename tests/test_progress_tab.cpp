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

#include <string>
#include <vector>
#include <algorithm>
#include <iostream>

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
