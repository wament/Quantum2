#pragma once

#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/Vertex.hpp>
#include <SFML/System/Vector2.hpp>

#include <cstddef>
#include <vector>
#include <algorithm>   // C1d: std::min for movingAverage's clipped window

#include <string>      // D0a: LabelSlot/LegendEntry carry the text they measure

#include "GameRecord.hpp"   // ShoeRecord, for careerSeries()

// Pure chart geometry for the dashboard's Progress tab.
//
// Deliberately free of sf::RenderWindow: every function returns geometry (vertices, points, scalars)
// rather than drawing, so the maths is assertable from a headless test TU. That is the same seam
// ReplayLayout.hpp, PresentationLayout.hpp and HistoryBrowser.hpp exist for -- the presentation layer
// is where this project's defects have lived precisely because nothing above it could be tested.
//
// Two rules the whole file obeys, both from defects this project already shipped:
//   * Every frame is derived from the WINDOW SIZE, never from a hard-coded pixel offset. U3 was
//     exactly "hard-coded offsets overlap at 900x560 while the table reflows fine".
//   * Every scale divides by a guarded span. A one-point, flat or empty series must map somewhere,
//     not divide by zero (IDEAS #6's "a one-point chart must not divide by zero when scaling").
namespace chart
{
    // A plot rectangle in pixels.
    struct Frame
    {
        float left = 0.0f;
        float right = 0.0f;
        float top = 0.0f;
        float bottom = 0.0f;
    };

    // A value range with lo <= hi always. An empty series yields {0, 0}.
    struct Range
    {
        double lo = 0.0;
        double hi = 0.0;
    };

    // A plot rectangle as fractions of the DRAW SIZE. Fractions in, coordinates out, so a chart laid
    // out through this cannot overlap at one resolution and not another. The size is in world units
    // (the caller passes the view size, not window pixels) -- see StatsDashboard::worldDrawSize.
    inline Frame frame(sf::Vector2f drawSize, float leftFrac, float rightFrac, float topFrac, float bottomFrac)
    {
        return Frame{drawSize.x * leftFrac, drawSize.x * rightFrac,
                     drawSize.y * topFrac, drawSize.y * bottomFrac};
    }

    // The min/max of a series. Empty -> {0, 0}.
    Range range(const std::vector<double>& values);

    // True when the series has no vertical extent (empty, one point, or all-equal values). Callers use
    // this to decide whether to draw a curve at all; scaleY never divides by zero either way.
    bool isFlat(const Range& r);

    // The y pixel for a value. A flat range maps to the frame's vertical centre, so a constant series
    // renders as a level line instead of NaN.
    float scaleY(double value, const Range& r, const Frame& f);

    // The x pixel for sample `index` of a `count`-sample series. count <= 1 maps to the horizontal
    // centre, which is what keeps a single point on screen rather than off the left edge.
    float scaleX(std::size_t index, std::size_t count, const Frame& f);

    // A connected line through the series, scaled to its own range. Empty -> empty; one point -> one
    // vertex (a Lines primitive with one vertex draws nothing, which is the honest answer).
    std::vector<sf::Vertex> polyline(const std::vector<double>& values, const Frame& f, const sf::Color& color);

    // peak[i] = max(values[0..i]). Drawdown is measured from the RUNNING peak, which is the same base
    // ComputedStats::maxDrawdown uses -- so the shaded region and the "Max drawdown" number on the
    // Overview tab can never disagree on screen.
    std::vector<double> runningPeak(const std::vector<double>& values);

    // The drawdown as a positive magnitude per sample: runningPeak[i] - values[i], floored at 0.
    std::vector<double> drawdowns(const std::vector<double>& values);

    // Filled drawdown shading: two vertices per sample (a triangle pair) spanning from the running peak
    // down to the value, in the band between sample i and i+1. The band's pixel height therefore equals
    // (peak - value) scaled by the range, which is the property the test asserts.
    // Returned as sf::PrimitiveType::Triangles-ready vertex triples, 6 per band.
    std::vector<sf::Vertex> drawdownBands(const std::vector<double>& values, const Frame& f, const sf::Color& color);

    // One bucket of a downsampled series.
    struct Extreme
    {
        double max = 0.0;
        double min = 0.0;
        std::size_t firstIndex = 0;   // the index the bucket starts at, for labelling
    };

    // Downsample to `buckets` buckets, preserving the true max AND the true min of every bucket.
    // IDEAS #6 asks for "max-per-bucket so spikes survive"; a spike DOWN is just as real on a bankroll
    // curve, so both extremes are kept and the caller draws the max line and the min line.
    // Empty input or buckets == 0 -> empty. Fewer values than buckets -> one bucket per value.
    std::vector<Extreme> bucketExtremes(const std::vector<double>& values, std::size_t buckets);

    // The across-shoes career curve: bankrollAtShoeEnd per shoe, oldest first (the stored vectors are
    // already chronological -- addCareerShoe erases from the front, which is what keeps it so).
    //
    // IDEAS #6's stated trap -- "bankrollAtShoeEnd defaults to 0 for pre-existing profiles, so treat 0
    // as a gap and break the line" -- is MOOT on this schema: the history was wiped when the seed
    // fields landed, so every shoe on disk records a real value. Recorded here so the next reader does
    // not re-add gap handling for a case that cannot occur, and so it is obvious where to add it if a
    // future schema change makes an unknown bankroll representable again.
    std::vector<double> careerSeries(const std::vector<ShoeRecord>& shoes);

    // C1d -- the Profits tab's smoothing. ONE pure helper, window-free: the window is a
    // caller constant (the plot passes 5 samples), so the maths has no opinion about the
    // plot's geometry and a headless test can assert it over any series.
    //
    // A CENTRED MEAN WITH A SHRINKING WINDOW AT THE EDGES. The window is clipped to the
    // samples that exist rather than padded, so the helper never invents a point the
    // series does not have: output length == input length, it is the identity at window
    // 1 (and window 0 behaves as 1), empty/one-point input returns itself, and every
    // output value is a mean of a subset of the input, hence inside [min(input),
    // max(input)] -- a smoothed bankroll curve can never claim a high the player never
    // reached.
    inline std::vector<double> movingAverage(const std::vector<double>& values, std::size_t window)
    {
        std::vector<double> out;
        if (values.empty())
            return out;

        const std::size_t n = values.size();
        out.resize(n);

        // window 0 behaves as 1: a half-window of 0 is the identity, which is what makes
        // "no smoothing" and "window 1" the same code path rather than a special case.
        const std::size_t half = window <= 1 ? 0 : window / 2;

        // Running sums, so the cost is O(n) rather than O(n * window) -- the curve is
        // drawn every frame and a quadratic helper is a per-frame cost nobody named.
        std::vector<double> prefix(n + 1, 0.0);
        for (std::size_t i = 0; i < n; ++i)
            prefix[i + 1] = prefix[i] + values[i];

        for (std::size_t i = 0; i < n; ++i)
        {
            const std::size_t lo = (half >= i) ? 0 : (i - half);
            const std::size_t hi = std::min(n - 1, i + half);
            const double sum = prefix[hi + 1] - prefix[lo];
            out[i] = sum / static_cast<double>(hi - lo + 1);
        }
        return out;
    }

    // =========================================================================
    // D0a -- the axis / tick / axis-label / legend furniture.
    //
    // The operator's rubric (critiques.md:28-32) asks every graph for five things:
    // a title, axes with labels and units, evenly spaced intervals, the plotted
    // data, and a legend key when more than one series is drawn. The first, second,
    // third and fifth are GEOMETRY -- they are boxes and tick positions, and a
    // chart that computes them cannot overlap at one window size and not another,
    // which is U3's defect class. So they live here, assertable from a headless
    // TU, and D1a/D1b/D2b/D8b call chart::axesLayout instead of hand-placing a
    // caption again (src/StatsDashboard.cpp:1239 and :1265 hand-place 15 pt
    // captions at a fixed -14 px offset today; that is the defect this replaces).
    //
    // Text measurement here is a CONVENTION, not a font read -- there is no
    // sf::Text in this file, so a headless test can assert the boxes. A visual
    // check that needs real ink must measure with sf::Text; the constants below
    // are the same convention PresentationLayout.hpp states (kProgressTitleHeight
    // etc.), expressed as a per-point ratio so they hold at any font size.
    inline constexpr float kChartGlyphAdvance = 0.55f;   // width = text.size() * fontPx * 0.55f
    inline constexpr float kChartLineHeight = 1.25f;    // height = fontPx * 1.25f

    // D0a-1 = (c), the operator's answer: one y tick per ~60 world units, clamped
    // 3-7. A fixed count is unreadable at 1024x640 and wasteful at 1920x1080; the
    // frame is in world units, so the density is computable here. D8b-3 inherits
    // this same rule -- one rule, one assertion site.
    inline constexpr float kChartTickSpacingWorld = 60.f;
    inline constexpr std::size_t kChartMinTicks = 3;
    inline constexpr std::size_t kChartMaxTicks = 7;

    // Which axis a tick set belongs to.
    enum class Axis
    {
        X,
        Y
    };

    // One tick: the VALUE it stands for, and the position on the axis. The pair is
    // the rubric's "evenly spaced intervals" property stated as data -- a constant
    // |delta| of pos must accompany a constant change of value.
    struct Tick
    {
        double value = 0.0;
        float pos = 0.0f;
    };

    // `count` ticks across r, INCLUSIVE of both ends, step (hi-lo)/(count-1).
    // hasData == false -> EMPTY (there is nothing to read a scale off; an empty
    // tick set is what tells the caller to draw no axis at all). A FLAT range with
    // data -> ONE tick at the constant value, never a division by a zero span
    // (IDEAS #6's one-point-chart rule, same guard as scaleY). count <= 1 -> empty.
    std::vector<Tick> axisTicks(const Range& r, bool hasData, std::size_t count, const Frame& f, Axis axis);

    // The tick count a caller gets when it asks for "auto": round(axisLengthWorld /
    // kChartTickSpacingWorld) clamped to [kChartMinTicks, kChartMaxTicks].
    std::size_t autoTickCount(float axisLengthWorld);

    // A reserved box plus the text that owns it. `fits` is the honest answer to
    // "does the measured box fit where it was placed" -- a caller that ignores it
    // draws an unreadable label.
    struct LabelSlot
    {
        Frame box;
        std::string text;
        bool fits = true;
    };

    // The title strip ABOVE the plot (rubric point 1: "states what the graph shows").
    LabelSlot titleSlot(const std::string& text, float fontPx, const Frame& plot, sf::Vector2f drawSize);

    // The two axis labels (rubric point 2: "clear labels and units of measurement").
    // The y label sits in the LEFT gutter, vertically centred on the plot; the x
    // label in the strip below it. Both boxes are MEASURED from the text.
    struct AxisLabels
    {
        LabelSlot x;
        LabelSlot y;
    };
    AxisLabels axisLabels(const std::string& xText, const std::string& yText, float fontPx,
                          const Frame& plot, sf::Vector2f drawSize);

    // The plot pushed in so no label box can be drawn over the curve. This is the
    // "reserves its measured box" half of the rubric: a long unit label cannot
    // overlap the data because the data area moved away from it.
    Frame insetForLabels(const Frame& plot, const AxisLabels& labels);

    // A legend entry: the NAME (the tree's naming mechanism -- ProgressChartSpec::legend
    // and the layout-reserved text line at src/StatsDashboard.cpp:1343-1345 stay that
    // mechanism per R2-3(a)) and the COLOUR, which is the key the text cannot express.
    struct LegendEntry
    {
        std::string name;
        sf::Color color{};
    };

    // One legend row: the swatch (the colour key) and the box its name would draw
    // into. Kept apart so a caller can draw the swatch and the tree's text line.
    struct LegendRow
    {
        Frame swatch;
        Frame text;
    };

    // D0a-2 = (b): the column sits in the plot's RIGHT GUTTER -- strictly right of
    // plot.right, inside drawSize.x, rows stacked top-to-bottom, pairwise disjoint.
    // If the gutter has no room, return rows with ZERO-AREA boxes (finite,
    // non-overlapping) -- never a row that overlaps the plot. The gameplay HUD's
    // three charts are exempt from this rule (one series each: src/HUD.cpp:358,
    // :388; grep -i legend src/HUD.cpp is empty), so they pass an empty series.
    std::vector<LegendRow> legendRows(const std::vector<LegendEntry>& series, const Frame& plot,
                                      sf::Vector2f drawSize, float rowHeightWorld);

    // Everything a self-describing chart needs, from ONE call.
    struct AxisLayout
    {
        Frame plot;
        LabelSlot title;
        AxisLabels labels;
        std::vector<Tick> yTicks;
        std::vector<Tick> xTicks;
        std::vector<LegendRow> legend;
    };

    // THE ONE CALL a chart makes: title strip, axis labels, inset plot, density
    // ticks, gutter legend, in that order. A chart that calls this satisfies the
    // rubric's five points by construction; a chart that hand-places captions does
    // not, and cannot be tested for it.
    AxisLayout axesLayout(const std::string& title, const std::string& yText, const std::string& xText,
                          const Range& r, bool hasData, const std::vector<LegendEntry>& series,
                          const Frame& plot, sf::Vector2f drawSize, float fontPx, float rowHeightWorld);

    // =========================================================================
    // D1b -- the gain/loss fills and the area measure that makes "empty"
    // testable.
    //
    // The Progress tab's defect was that a bankroll curve's GAINS have no ink
    // while its drawdowns are a band: the reader sees the losses and infers
    // nothing about the wins. The encoding is a fill under the curve split at a
    // BASELINE -- the start bankroll -- so the two directions of the same
    // quantity get the same amount of ink.
    //
    // The base is a PARAMETER, never a running peak: the drawdown band above
    // answers "how far below my best have I fallen", the gain/loss fills here
    // answer "am I above or below where I started". Both are drawn on one panel,
    // and a helper that quietly picked the wrong base would make one of the two
    // a lie. The caller passes career.front(); the guard that stops a falling
    // career claiming a gain band lives in StatsDashboard, next to hasDrawdown.
    //
    // Clipping: a segment that crosses the baseline is cut at the crossing by
    // linear interpolation, so the fill never invents ink on the far side of the
    // base and never extrapolates past the samples it has.
    //
    // "Empty" is measurable, not asserted by size: drawdownBands already emits
    // 6 vertices per segment even at zero height (locked by
    // tests/test_chart_primitives.cpp), so a size-based emptiness claim is
    // vacuous. bandArea is the honest measure, in world units squared.
    std::vector<sf::Vertex> gainBands(const std::vector<double>& values, const Frame& f,
                                      const sf::Color& color, double baseline);
    std::vector<sf::Vertex> lossBands(const std::vector<double>& values, const Frame& f,
                                      const sf::Color& color, double baseline);
    double bandArea(const std::vector<sf::Vertex>& triangles);
} // namespace chart
