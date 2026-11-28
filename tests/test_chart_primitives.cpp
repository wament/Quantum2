// The Progress tab's geometry, tested as pure maths with no window.
//
// This is the seam the whole chart feature hangs from. IDEAS #6 lists three ways a bankroll chart lies:
// a one-point series dividing by zero, downsampling hiding a spike, and a chart whose drawdown
// disagrees with the "Max drawdown" number on the same screen. All three are arithmetic, so all three
// are locked here rather than eyeballed. The layout assertions use the window sizes U3 was found at:
// 1600x900 and 900x560.

#include <catch2/catch_all.hpp>

#include "ChartPrimitives.hpp"
#include "GameRecord.hpp"

#include <SFML/System/Vector2.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

chart::Frame frameAt(unsigned w, unsigned h, float l, float r, float t, float b)
{
    // The size is in WORLD units (the view size), which is what the dashboard passes in production.
    return chart::frame(sf::Vector2f(static_cast<float>(w), static_cast<float>(h)), l, r, t, b);
}

ShoeRecord shoeEndingAt(int bankroll)
{
    ShoeRecord s;
    s.bankrollAtShoeEnd = bankroll;
    return s;
}

} // namespace

TEST_CASE("range: empty, flat and normal series", "[ChartPrimitives]")
{
    const chart::Range empty = chart::range({});
    CHECK(empty.lo == 0.0);
    CHECK(empty.hi == 0.0);
    CHECK(chart::isFlat(empty));                       // empty has no extent: never divide by it

    const chart::Range flat = chart::range({7.0, 7.0, 7.0});
    CHECK(flat.lo == 7.0);
    CHECK(flat.hi == 7.0);
    CHECK(chart::isFlat(flat));

    const chart::Range r = chart::range({5.0, -20.0, 3.0, 12.0});
    CHECK(r.lo == -20.0);
    CHECK(r.hi == 12.0);
    CHECK_FALSE(chart::isFlat(r));
}

TEST_CASE("scaling never divides by zero: one point, flat series, empty series", "[ChartPrimitives]")
{
    const chart::Frame f = frameAt(1600, 900, 0.12f, 0.88f, 0.28f, 0.55f);

    // A one-point series is IDEAS #6's gotcha stated verbatim: "a one-point chart must not divide by
    // zero when scaling".
    const std::vector<double> one{42.0};
    const chart::Range rOne = chart::range(one);
    const float y = chart::scaleY(42.0, rOne, f);
    CHECK(std::isfinite(y));
    CHECK(y == Catch::Approx((f.top + f.bottom) * 0.5f));   // a flat range maps to the vertical centre

    const chart::Frame f2 = frameAt(900, 560, 0.12f, 0.88f, 0.28f, 0.55f);
    CHECK(std::isfinite(chart::scaleY(0.0, chart::range({}), f2)));

    // count 0 and 1 must not divide by (count - 1).
    CHECK(std::isfinite(chart::scaleX(0, 0, f)));
    CHECK(std::isfinite(chart::scaleX(0, 1, f)));
    CHECK(chart::scaleX(0, 1, f) == Catch::Approx((f.left + f.right) * 0.5f));

    // A normal series maps its min to the bottom of the plot and its max to the top.
    const std::vector<double> s{-100.0, 0.0, 50.0};
    const chart::Range rs = chart::range(s);
    CHECK(chart::scaleY(-100.0, rs, f) == Catch::Approx(f.bottom));
    CHECK(chart::scaleY(50.0, rs, f) == Catch::Approx(f.top));
}

TEST_CASE("polyline: one vertex per sample, empty in empty out", "[ChartPrimitives]")
{
    const chart::Frame f = frameAt(1600, 900, 0.12f, 0.88f, 0.28f, 0.55f);
    CHECK(chart::polyline({}, f, sf::Color(255, 255, 255)).empty());

    const std::vector<double> s{1.0, 5.0, 3.0};
    const std::vector<sf::Vertex> line = chart::polyline(s, f, sf::Color(255, 255, 255));
    REQUIRE(line.size() == s.size());
    for (const auto& v : line)
        CHECK(std::isfinite(v.position.y));

    // x increases monotonically across the samples.
    for (std::size_t i = 1; i < line.size(); ++i)
        CHECK(line[i].position.x > line[i - 1].position.x);
}

TEST_CASE("running peak and drawdowns match the dashboard's max-drawdown definition",
          "[ChartPrimitives]")
{
    // StatsDashboard::feed() computes maxDrawdown as the worst peak-to-current decline, the peak
    // running from the series start. The chart must use the SAME base, or the shaded region and the
    // Overview tab's number disagree on screen and one of them is visibly wrong.
    const std::vector<double> s{0.0, 100.0, 40.0, 60.0, -20.0, 30.0};
    const std::vector<double> peaks = chart::runningPeak(s);
    REQUIRE(peaks.size() == s.size());
    CHECK(peaks == std::vector<double>{0.0, 100.0, 100.0, 100.0, 100.0, 100.0});

    const std::vector<double> dd = chart::drawdowns(s);
    CHECK(dd == std::vector<double>{0.0, 0.0, 60.0, 40.0, 120.0, 70.0});

    // The deepest band equals ComputedStats::maxDrawdown for the same series.
    double worst = 0.0;
    for (const double d : dd)
        worst = std::max(worst, d);
    CHECK(worst == 120.0);

    // Monotone non-decreasing, and never below the value it peaks from.
    for (std::size_t i = 0; i < peaks.size(); ++i)
    {
        CHECK(peaks[i] >= s[i]);
        if (i > 0)
            CHECK(peaks[i] >= peaks[i - 1]);
    }
}

TEST_CASE("drawdown bands: pixel depth equals (peak - value) at every sample", "[ChartPrimitives]")
{
    const chart::Frame f = frameAt(1600, 900, 0.0f, 1.0f, 100.0f, 300.0f);   // 200 px tall
    const std::vector<double> s{0.0, -50.0, -100.0, -50.0};
    const chart::Range r = chart::range(s);
    const float pixelsPerUnit = (f.bottom - f.top) / static_cast<float>(r.hi - r.lo);   // 200 / 100 = 2

    const std::vector<sf::Vertex> bands = chart::drawdownBands(s, f, sf::Color(255, 0, 0));
    REQUIRE(bands.size() == (s.size() - 1) * 6);          // two triangles per band

    const std::vector<double> dd = chart::drawdowns(s);
    for (std::size_t b = 0; b + 1 < s.size(); ++b)
    {
        const sf::Vertex& peak = bands[b * 6 + 0];        // left edge, on the peak line
        const sf::Vertex& val = bands[b * 6 + 1];         // left edge, on the value line
        CHECK(peak.position.x == Catch::Approx(val.position.x));
        const float depth = val.position.y - peak.position.y;
        CHECK(depth == Catch::Approx(static_cast<float>(dd[b]) * pixelsPerUnit));
    }

    // A series that never falls from its peak shades nothing.
    const std::vector<double> rising{0.0, 10.0, 20.0};
    const std::vector<sf::Vertex> none = chart::drawdownBands(rising, f, sf::Color(255, 0, 0));
    REQUIRE(none.size() == (rising.size() - 1) * 6);
    for (std::size_t i = 0; i < none.size(); i += 6)
        CHECK(std::abs(none[i + 1].position.y - none[i].position.y) < 0.001f);

    // Fewer than two samples shades nothing at all, and stays finite.
    CHECK(chart::drawdownBands({}, f, sf::Color(255, 0, 0)).empty());
    CHECK(chart::drawdownBands({5.0}, f, sf::Color(255, 0, 0)).empty());
}


TEST_CASE("bucketExtremes preserves the true max AND min of every bucket", "[ChartPrimitives]")
{
    CHECK(chart::bucketExtremes({}, 10).empty());
    CHECK(chart::bucketExtremes({1.0, 2.0, 3.0}, 0).empty());

    // One value in, one bucket out, exact.
    const std::vector<chart::Extreme> single = chart::bucketExtremes({-9.0}, 4);
    REQUIRE(single.size() == 1);
    CHECK(single[0].max == -9.0);
    CHECK(single[0].min == -9.0);

    // The spike case IDEAS #6 warns about. It asks for "max-per-bucket so spikes survive"; a spike
    // DOWN is just as real on a bankroll curve, so a deep single value has to survive in the min line.
    std::vector<double> series(40, 100.0);
    series[23] = -500.0;
    const std::vector<chart::Extreme> buckets = chart::bucketExtremes(series, 8);
    REQUIRE(buckets.size() == 8);

    double globalMax = -1e18, globalMin = 1e18;
    for (const auto& b : buckets)
    {
        globalMax = std::max(globalMax, b.max);
        globalMin = std::min(globalMin, b.min);
        CHECK(b.max >= b.min);
    }
    CHECK(globalMax == 100.0);
    CHECK(globalMin == -500.0);                       // the spike DOWN survived

    // Buckets cover every value exactly once, with none empty.
    std::size_t total = 0;
    for (std::size_t b = 0; b < buckets.size(); ++b)
    {
        const std::size_t start = buckets[b].firstIndex;
        const std::size_t end = (b + 1 < buckets.size()) ? buckets[b + 1].firstIndex : series.size();
        CHECK(end > start);
        total += end - start;
    }
    CHECK(total == series.size());

    // More buckets than values: one bucket per value, never an empty one.
    const std::vector<chart::Extreme> many = chart::bucketExtremes({3.0, 1.0, 2.0}, 10);
    REQUIRE(many.size() == 3);
    CHECK(many[0].max == 3.0);
    CHECK(many[1].min == 1.0);
}

TEST_CASE("careerSeries reads bankrollAtShoeEnd oldest first", "[ChartPrimitives]")
{
    const std::vector<ShoeRecord> shoes{shoeEndingAt(1000), shoeEndingAt(950), shoeEndingAt(1200)};
    const std::vector<double> series = chart::careerSeries(shoes);
    CHECK(series == std::vector<double>{1000.0, 950.0, 1200.0});
    CHECK(chart::careerSeries({}).empty());
}

// ---------------------------------------------------------------------------
// D0a -- the axis / tick / axis-label / legend furniture. Every case below is
// named with the shared "Chart" + "axes" prefix (the literal prefix is what the
// feature gate's -R filter runs, and it appears in this file ONLY in real TEST_CASE
// names), and tagged [ChartPrimitives][axes]. The rubric being satisfied is the
// operator's five-point graph audit (critiques.md:28-32): title, axes+units,
// evenly spaced intervals, plotted data, legend key. Nothing here draws: the
// assertions are on the geometry a chart would draw from.

namespace {

// A rect overlap printed into the failure output, so a red run names the pair
// rather than just failing (milestone 1).
std::string rectOf(const chart::Frame& f)
{
    return std::string("L") + std::to_string(f.left) + " R" + std::to_string(f.right) +
           " T" + std::to_string(f.top) + " B" + std::to_string(f.bottom);
}

bool intersects(const chart::Frame& a, const chart::Frame& b)
{
    return !(a.right <= b.left || b.right <= a.left || a.bottom <= b.top || b.bottom <= a.top);
}

bool insideDraw(const chart::Frame& f, float w, float h)
{
    return f.left >= 0.0f && f.top >= 0.0f && f.right <= w && f.bottom <= h;
}

bool finiteBox(const chart::Frame& f)
{
    return std::isfinite(f.left) && std::isfinite(f.right) && std::isfinite(f.top) && std::isfinite(f.bottom);
}

// The two sizes the rubric is asserted at -- NOT 1600x900, which is the size
// the old hand-placed fractions happened to fit at.
const sf::Vector2f kDrawLarge{1280.f, 720.f};
const sf::Vector2f kDrawSmall{1024.f, 640.f};

// A chart frame built the way the tree builds one today (src/StatsDashboard.cpp:1351
// passes world fractions of the draw size).
chart::Frame plotFor(float w, float h)
{
    return chart::frame(sf::Vector2f(w, h), 0.12f, 0.88f, 0.28f, 0.72f);
}

std::vector<chart::LegendEntry> threeSeries()
{
    std::vector<chart::LegendEntry> s(3);
    s[0].name = "gold line: bankroll at each shoe end, in chips";
    s[1].name = "blue line: per-round net profit, in chips";
    s[2].name = "red bars: losses, in chips";
    return s;
}

} // namespace

TEST_CASE("Chart:axes: ticks are evenly spaced across a Range", "[ChartPrimitives][axes]")
{
    const chart::Frame f = plotFor(1280.f, 720.f);
    const chart::Range r{0.0, 1000.0};
    const std::vector<chart::Tick> t = chart::axisTicks(r, true, 5, f, chart::Axis::Y);

    REQUIRE(t.size() == 5);
    CHECK(t[0].value == 0.0);
    CHECK(t[1].value == 250.0);
    CHECK(t[2].value == 500.0);
    CHECK(t[3].value == 750.0);
    CHECK(t[4].value == 1000.0);

    // "Evenly spaced intervals along each axis so distances accurately represent
    // equal changes in value" -- a constant |delta| of position, and the same
    // constant change of value, so a distance on the axis IS a fixed value step.
    const float step = t[1].pos - t[0].pos;
    REQUIRE(step != 0.0f);
    for (std::size_t i = 1; i < t.size(); ++i)
    {
        CHECK(std::isfinite(t[i].pos));
        CHECK(t[i].pos - t[i - 1].pos == Catch::Approx(step));
        CHECK(t[i].value - t[i - 1].value == Catch::Approx(250.0));
    }

    // The x axis obeys the same rule.
    const std::vector<chart::Tick> x = chart::axisTicks(r, true, 5, f, chart::Axis::X);
    REQUIRE(x.size() == 5);
    const float xstep = x[1].pos - x[0].pos;
    REQUIRE(xstep != 0.0f);
    for (std::size_t i = 1; i < x.size(); ++i)
        CHECK(x[i].pos - x[i - 1].pos == Catch::Approx(xstep));
}

TEST_CASE("Chart:axes: a flat range yields at least one tick and never divides by zero",
          "[ChartPrimitives][axes]")
{
    const chart::Frame f = plotFor(1024.f, 640.f);
    const chart::Range flat = chart::range({7.0, 7.0, 7.0});
    REQUIRE(chart::isFlat(flat));

    const std::vector<chart::Tick> t = chart::axisTicks(flat, true, 5, f, chart::Axis::Y);
    REQUIRE_FALSE(t.empty());
    for (const chart::Tick& tick : t)
    {
        CHECK(std::isfinite(tick.pos));
        CHECK(tick.value == 7.0);
    }

    // count <= 1 is the other divide-by-zero: step = (hi-lo)/(count-1).
    CHECK(chart::axisTicks(flat, true, 1, f, chart::Axis::Y).empty());
    CHECK(chart::axisTicks(flat, true, 0, f, chart::Axis::Y).empty());
}

TEST_CASE("Chart:axes: an empty series yields an empty tick set and finite boxes",
          "[ChartPrimitives][axes]")
{
    const chart::Frame f = plotFor(1024.f, 640.f);
    const chart::Range empty = chart::range({});
    const std::vector<chart::LegendEntry> none;

    // hasData == false: there is nothing to read a scale off, so no ticks at all.
    CHECK(chart::axisTicks(empty, false, 5, f, chart::Axis::Y).empty());

    const chart::AxisLayout out =
        chart::axesLayout("Bankroll at shoe end - career", "bankroll, in chips",
                          "x: recorded shoes, oldest at the left", empty, false, none, f,
                          kDrawSmall, 17.f, 20.f);

    CHECK(out.yTicks.empty());
    CHECK(out.xTicks.empty());
    CHECK(finiteBox(out.plot));
    CHECK(finiteBox(out.title.box));
    CHECK(finiteBox(out.labels.x.box));
    CHECK(finiteBox(out.labels.y.box));
    for (const chart::LegendRow& row : out.legend)
    {
        CHECK(finiteBox(row.swatch));
        CHECK(finiteBox(row.text));
    }
}

TEST_CASE("Chart:axes: a 3-series legend's rows are disjoint from each other and from the plot at 1280x720 and 1024x640",
          "[ChartPrimitives][axes]")
{
    for (const sf::Vector2f& size : {kDrawLarge, kDrawSmall})
    {
        const chart::Frame plot = plotFor(size.x, size.y);
        const std::vector<chart::LegendRow> rows = chart::legendRows(threeSeries(), plot, size, 20.f);

        REQUIRE(rows.size() == threeSeries().size());
        for (const chart::LegendRow& row : rows)
        {
            CHECK(finiteBox(row.swatch));
            CHECK(finiteBox(row.text));
            // The key lives in the RIGHT gutter: strictly right of the plot, so it
            // never occludes the curve (D0a-2 = (b)).
            // The rects are CAPTUREd so a red run prints the colliding pair
            // (milestone 1) rather than only failing.
            INFO("colliding rects at " << size.x << "x" << size.y
                 << ": legend swatch " << rectOf(row.swatch) << " vs plot " << rectOf(plot));
            CHECK(row.swatch.left >= plot.right);
            INFO("colliding rects at " << size.x << "x" << size.y
                 << ": legend text " << rectOf(row.text) << " vs plot " << rectOf(plot));
            CHECK(row.text.left >= plot.right);
            CHECK(insideDraw(row.swatch, size.x, size.y));
            CHECK(insideDraw(row.text, size.x, size.y));
            CHECK_FALSE(intersects(row.swatch, plot));
            CHECK_FALSE(intersects(row.text, plot));
        }
        for (std::size_t a = 0; a < rows.size(); ++a)
            for (std::size_t b = a + 1; b < rows.size(); ++b)
            {
                INFO("colliding legend rects at " << size.x << "x" << size.y
                     << ": row " << a << " " << rectOf(rows[a].text) << " vs row " << b
                     << " " << rectOf(rows[b].text));
                CHECK_FALSE(intersects(rows[a].swatch, rows[b].swatch));
                CHECK_FALSE(intersects(rows[a].text, rows[b].text));
                CHECK_FALSE(intersects(rows[a].swatch, rows[b].text));
                CHECK_FALSE(intersects(rows[b].swatch, rows[a].text));
                // Rows stack top-to-bottom.
                CHECK(rows[a].text.top <= rows[b].text.top);
            }
    }
}

TEST_CASE("Chart:axes: an axis label reserves its measured box and pushes the plot in",
          "[ChartPrimitives][axes]")
{
    const std::string yText = "bankroll at each shoe end, in chips";
    const std::string xText = "x: rounds played in this session, oldest at the left";

    for (const sf::Vector2f& size : {kDrawLarge, kDrawSmall})
    {
        const chart::Frame plot = plotFor(size.x, size.y);
        const chart::AxisLabels labels = chart::axisLabels(xText, yText, 13.f, plot, size);

        // The box is MEASURED from the text, not assumed: a longer label is wider.
        CHECK(labels.y.box.right > labels.y.box.left);
        CHECK(labels.y.box.bottom > labels.y.box.top);
        CHECK(labels.x.box.right > labels.x.box.left);
        CHECK(labels.x.box.bottom > labels.x.box.top);
        CHECK(labels.y.text == yText);
        CHECK(labels.x.text == xText);
        CHECK(labels.y.fits);
        CHECK(labels.x.fits);
        CHECK(insideDraw(labels.y.box, size.x, size.y));
        CHECK(insideDraw(labels.x.box, size.x, size.y));
        // The y label lives in the LEFT gutter, vertically centred on the plot.
        CHECK(labels.y.box.left >= 0.0f);
        CHECK(labels.y.box.right <= plot.left);
        CHECK(labels.y.box.top >= plot.top);
        CHECK(labels.y.box.bottom <= plot.bottom);
        // The x label lives in the strip below the plot.
        CHECK(labels.x.box.top >= plot.bottom);
        CHECK(labels.x.box.bottom <= size.y);

        // The plot is pushed in so no label box can be drawn over the curve.
        const chart::Frame inset = chart::insetForLabels(plot, labels);
        CHECK(inset.left >= plot.left);
        CHECK(inset.top >= plot.top);
        CHECK(inset.right <= plot.right);
        CHECK(inset.bottom <= plot.bottom);
        CHECK(inset.right > inset.left);
        CHECK(inset.bottom > inset.top);
        CHECK_FALSE(intersects(inset, labels.y.box));
        CHECK_FALSE(intersects(inset, labels.x.box));
    }
}

TEST_CASE("Chart:axes: autoTickCount is density-driven and clamped 3-7", "[ChartPrimitives][axes]")
{
    // D0a-1 = (c): one y tick per ~60 world units, clamped to [3,7]. Asserted at
    // the Progress plot band at 1024x640 -- the size a fixed count was unreadable at.
    CHECK(chart::autoTickCount(172.8f) == 3u);   // the Progress band at 1024x640
    CHECK(chart::autoTickCount(320.f) == 5u);
    CHECK(chart::autoTickCount(778.f) == 7u);
    CHECK(chart::autoTickCount(10.f) == 3u);
    CHECK(chart::autoTickCount(0.f) == 3u);

    // The density rule is what the assertion above is made of: the plot band the
    // tree draws at 1024x640 asks for 3, and a wide plot asks for the clamp.
    const chart::Frame small = plotFor(1024.f, 640.f);
    const std::size_t n = chart::autoTickCount(small.bottom - small.top);
    CHECK(n >= 3u);
    CHECK(n <= 7u);
    const std::vector<chart::Tick> t = chart::axisTicks(chart::Range{0.0, 1000.0}, true, n, small, chart::Axis::Y);
    REQUIRE(t.size() == n);
}

TEST_CASE("Chart:axes: the title slot sits above the plot and pushes it down", "[ChartPrimitives][axes]")
{
    for (const sf::Vector2f& size : {kDrawLarge, kDrawSmall})
    {
        const chart::Frame plot = plotFor(size.x, size.y);
        const chart::LabelSlot title = chart::titleSlot("Bankroll at shoe end - career", 17.f, plot, size);

        CHECK(title.text.size() > 0u);
        CHECK(title.box.right > title.box.left);
        CHECK(title.box.bottom > title.box.top);
        CHECK(title.fits);
        CHECK(insideDraw(title.box, size.x, size.y));
        CHECK(title.box.bottom <= plot.top);   // the strip is ABOVE the plot

        // The push: a plot that would sit over the strip is moved down off it.
        chart::Frame pushed = plot;
        if (pushed.top < title.box.bottom)
            pushed.top = title.box.bottom;
        CHECK(pushed.bottom > pushed.top);
        CHECK_FALSE(intersects(title.box, pushed));
        CHECK(insideDraw(pushed, size.x, size.y));
    }
}

TEST_CASE("Chart:axes: axesLayout is the one call and its parts never collide", "[ChartPrimitives][axes]")
{
    for (const sf::Vector2f& size : {kDrawLarge, kDrawSmall})
    {
        const chart::Frame plot = plotFor(size.x, size.y);
        const chart::Range r = chart::range({0.0, 250.0, 120.0, 900.0});
        const chart::AxisLayout out =
            chart::axesLayout("Bankroll at shoe end - career", "bankroll, in chips",
                              "x: recorded shoes, oldest at the left", r, true, threeSeries(),
                              plot, size, 17.f, 20.f);

        CHECK(finiteBox(out.plot));
        CHECK(out.plot.right > out.plot.left);
        CHECK(out.plot.bottom > out.plot.top);
        CHECK(insideDraw(out.plot, size.x, size.y));
        CHECK(out.title.text == std::string("Bankroll at shoe end - career"));
        CHECK(out.labels.y.text == std::string("bankroll, in chips"));
        CHECK(out.labels.x.text == std::string("x: recorded shoes, oldest at the left"));

        // The ticks are the density rule, on the inset plot, and inside it.
        // Each axis gets ITS OWN density: a tick per ~60 world units of that
        // axis, clamped 3-7 (D0a-1). The counts are asserted against the plot
        // the layout actually returns -- the inset one -- so a caller cannot
        // quietly draw the y ticks it computed for a different width.
        const std::size_t yWant = chart::autoTickCount(out.plot.bottom - out.plot.top);
        const std::size_t xWant = chart::autoTickCount(out.plot.right - out.plot.left);
        REQUIRE(out.yTicks.size() == yWant);
        REQUIRE(out.xTicks.size() == xWant);
        REQUIRE(yWant >= 3u);
        REQUIRE(yWant <= 7u);
        REQUIRE(xWant >= 3u);
        REQUIRE(xWant <= 7u);
        for (const chart::Tick& t : out.yTicks)
        {
            CHECK(std::isfinite(t.pos));
            INFO("y tick " << t.value << " at " << t.pos << " vs plot " << rectOf(out.plot));
            CHECK(t.pos >= out.plot.top);
            CHECK(t.pos <= out.plot.bottom);
            CHECK(t.value >= r.lo);
            CHECK(t.value <= r.hi);
        }
        for (const chart::Tick& t : out.xTicks)
        {
            CHECK(std::isfinite(t.pos));
            CHECK(t.pos >= out.plot.left);
            CHECK(t.pos <= out.plot.right);
        }
        REQUIRE(out.legend.size() == threeSeries().size());

        // Every part is pairwise disjoint from the plot and inside the draw size.
        CHECK(insideDraw(out.title.box, size.x, size.y));
        CHECK(insideDraw(out.labels.x.box, size.x, size.y));
        CHECK(insideDraw(out.labels.y.box, size.x, size.y));
        CHECK_FALSE(intersects(out.title.box, out.plot));
        CHECK_FALSE(intersects(out.labels.x.box, out.plot));
        CHECK_FALSE(intersects(out.labels.y.box, out.plot));
        CHECK_FALSE(intersects(out.title.box, out.labels.x.box));
        CHECK_FALSE(intersects(out.title.box, out.labels.y.box));
        CHECK_FALSE(intersects(out.labels.x.box, out.labels.y.box));
        for (const chart::LegendRow& row : out.legend)
        {
            CHECK(insideDraw(row.swatch, size.x, size.y));
            CHECK(insideDraw(row.text, size.x, size.y));
            CHECK_FALSE(intersects(row.swatch, out.plot));
            CHECK_FALSE(intersects(row.text, out.plot));
            CHECK_FALSE(intersects(row.swatch, out.title.box));
            CHECK_FALSE(intersects(row.text, out.title.box));
            CHECK_FALSE(intersects(row.swatch, out.labels.x.box));
            CHECK_FALSE(intersects(row.text, out.labels.x.box));
            CHECK_FALSE(intersects(row.swatch, out.labels.y.box));
            CHECK_FALSE(intersects(row.text, out.labels.y.box));
        }
        for (std::size_t a = 0; a < out.legend.size(); ++a)
            for (std::size_t b = a + 1; b < out.legend.size(); ++b)
            {
                INFO("colliding rects at " << size.x << "x" << size.y
                     << ": legend row " << a << " " << rectOf(out.legend[a].text)
                     << " vs legend row " << b << " " << rectOf(out.legend[b].text));
                CHECK_FALSE(intersects(out.legend[a].swatch, out.legend[b].swatch));
                CHECK_FALSE(intersects(out.legend[a].text, out.legend[b].text));
                CHECK_FALSE(intersects(out.legend[a].swatch, out.legend[b].text));
                CHECK_FALSE(intersects(out.legend[b].swatch, out.legend[a].text));
            }
    }
}

TEST_CASE("the two Progress chart bands stay disjoint and on screen at every window size",
          "[ChartPrimitives][layout]")
{
    // U3's defect class: layout that fits one window size and overlaps at another. The Progress tab
    // gives its two charts disjoint vertical bands; this asserts they cannot collide, and that both
    // sit inside the window -- at 1600x900, at 900x560, and at an in-between size.
    const sf::Vector2u sizes[] = {sf::Vector2u(1600, 900), sf::Vector2u(900, 560), sf::Vector2u(1280, 720)};
    for (const sf::Vector2u& size : sizes)
    {
        const chart::Frame top = chart::frame(sf::Vector2f(static_cast<float>(size.x), static_cast<float>(size.y)),
                                              0.12f, 0.88f, 0.28f, 0.55f);
        const chart::Frame bottom = chart::frame(sf::Vector2f(static_cast<float>(size.x), static_cast<float>(size.y)),
                                                 0.12f, 0.88f, 0.66f, 0.90f);

        CHECK(top.bottom < bottom.top);                 // disjoint: the charts cannot overlap
        CHECK(top.left >= 0.0f);
        CHECK(top.right <= static_cast<float>(size.x));
        CHECK(top.top >= 0.0f);
        CHECK(bottom.bottom <= static_cast<float>(size.y));
        CHECK(top.right > top.left);
        CHECK(bottom.bottom > bottom.top);

        // The footer hint sits below the lower chart, inside the window.
        const float hintY = static_cast<float>(size.y) - 24.0f;
        CHECK(hintY > bottom.bottom);
    }
}

