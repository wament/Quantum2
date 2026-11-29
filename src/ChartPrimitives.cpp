#include "ChartPrimitives.hpp"

#include <algorithm>
#include <limits>

#include <cmath>       // D0a: std::round for autoTickCount's density rule
#include <cstddef>
#include <string>
#include <vector>

namespace chart
{

Range range(const std::vector<double>& values)
{
    if (values.empty())
        return Range{0.0, 0.0};

    Range r{values.front(), values.front()};
    for (const double v : values)
    {
        r.lo = std::min(r.lo, v);
        r.hi = std::max(r.hi, v);
    }
    return r;
}

bool isFlat(const Range& r)
{
    return !(r.hi > r.lo);
}

float scaleY(double value, const Range& r, const Frame& f)
{
    // Flat range (empty, single point, constant series): map to the vertical centre. The guard is the
    // whole point -- the naive (hi - lo) divisor is 0 for every one of those cases.
    if (isFlat(r))
        return (f.top + f.bottom) * 0.5f;

    const double span = r.hi - r.lo;
    const double t = (value - r.lo) / span;             // 0 at the bottom of the plot, 1 at the top
    return f.bottom - static_cast<float>(t) * (f.bottom - f.top);
}

float scaleX(std::size_t index, std::size_t count, const Frame& f)
{
    if (count <= 1)
        return (f.left + f.right) * 0.5f;
    const double t = static_cast<double>(index) / static_cast<double>(count - 1);
    return f.left + static_cast<float>(t) * (f.right - f.left);
}

std::vector<sf::Vertex> polyline(const std::vector<double>& values, const Frame& f, const sf::Color& color)
{
    std::vector<sf::Vertex> out;
    out.reserve(values.size());
    const Range r = range(values);
    for (std::size_t i = 0; i < values.size(); ++i)
        out.push_back(sf::Vertex{sf::Vector2f(scaleX(i, values.size(), f), scaleY(values[i], r, f)), color});
    return out;
}

std::vector<double> runningPeak(const std::vector<double>& values)
{
    std::vector<double> out;
    out.reserve(values.size());
    double peak = -std::numeric_limits<double>::infinity();
    for (const double v : values)
    {
        peak = std::max(peak, v);
        out.push_back(peak);
    }
    return out;
}

std::vector<double> drawdowns(const std::vector<double>& values)
{
    const std::vector<double> peaks = runningPeak(values);
    std::vector<double> out;
    out.reserve(values.size());
    for (std::size_t i = 0; i < values.size(); ++i)
        out.push_back(std::max(0.0, peaks[i] - values[i]));
    return out;
}

std::vector<sf::Vertex> drawdownBands(const std::vector<double>& values, const Frame& f, const sf::Color& color)
{
    std::vector<sf::Vertex> out;
    if (values.size() < 2)
        return out;

    // One scale for the whole band pair: the peak series and the value series share the frame, so the
    // band's pixel height is exactly (peak - value) in data units times the frame's pixels-per-unit.
    const Range r = range(values);
    const std::vector<double> peaks = runningPeak(values);
    const double span = isFlat(r) ? 1.0 : (r.hi - r.lo);
    const float pixelsPerUnit = (f.bottom - f.top) / static_cast<float>(span);

    out.reserve((values.size() - 1) * 6);
    for (std::size_t i = 0; i + 1 < values.size(); ++i)
    {
        const float x0 = scaleX(i, values.size(), f);
        const float x1 = scaleX(i + 1, values.size(), f);
        const float peakY0 = scaleY(peaks[i], r, f);
        const float peakY1 = scaleY(peaks[i + 1], r, f);
        const float valY0 = scaleY(values[i], r, f);
        const float valY1 = scaleY(values[i + 1], r, f);

        // A quad between the peak line and the value line, as two triangles.
        out.push_back(sf::Vertex{sf::Vector2f(x0, peakY0), color});
        out.push_back(sf::Vertex{sf::Vector2f(x0, valY0), color});
        out.push_back(sf::Vertex{sf::Vector2f(x1, peakY1), color});

        out.push_back(sf::Vertex{sf::Vector2f(x1, peakY1), color});
        out.push_back(sf::Vertex{sf::Vector2f(x0, valY0), color});
        out.push_back(sf::Vertex{sf::Vector2f(x1, valY1), color});
    }
    return out;
}

std::vector<Extreme> bucketExtremes(const std::vector<double>& values, std::size_t buckets)
{
    std::vector<Extreme> out;
    if (values.empty() || buckets == 0)
        return out;

    const std::size_t count = std::min(buckets, values.size());
    out.reserve(count);
    for (std::size_t b = 0; b < count; ++b)
    {
        // Integer bucket boundaries that cover every value exactly once, with no empty bucket: the
        // first `values.size() % count` buckets take one extra element.
        const std::size_t start = (b * values.size()) / count;
        const std::size_t extra = (b < values.size() % count) ? 1u : 0u;
        const std::size_t end = start + (values.size() / count) + extra;

        Extreme e;
        e.firstIndex = start;
        e.max = values[start];
        e.min = values[start];
        for (std::size_t i = start; i < end; ++i)
        {
            e.max = std::max(e.max, values[i]);
            e.min = std::min(e.min, values[i]);
        }
        out.push_back(e);
    }
    return out;
}

std::vector<double> careerSeries(const std::vector<ShoeRecord>& shoes)
{
    std::vector<double> out;
    out.reserve(shoes.size());
    for (const auto& shoe : shoes)
        out.push_back(static_cast<double>(shoe.bankrollAtShoeEnd));
    return out;
}

// =============================================================================
// D0a -- the axis / tick / axis-label / legend furniture.
//
// Same two rules the rest of the file obeys: every box is derived from the draw
// size the caller passes (world units) and the plot's fractions -- never a hard-
// coded pixel offset, never window pixels -- and nothing here divides by an
// unguarded span. Text is MEASURED BY CONVENTION (kChartGlyphAdvance /
// kChartLineHeight), not by a font read: there is no sf::Text in this TU, which
// is what makes the boxes assertable headlessly. A visual check that needs real
// ink measures with sf::Text.

// The measured width of a string, in world units, by the convention above.
static float measuredTextWidth(const std::string& text, float fontPx)
{
    return static_cast<float>(text.size()) * fontPx * kChartGlyphAdvance;
}

static float measuredTextHeight(float fontPx)
{
    return fontPx * kChartLineHeight;
}

// The number of lines a label needs when it is wrapped to a width. Greedy on
// word boundaries, falling back to a hard break for a word wider than the line
// (a long unit name has no shorter spelling). Wrapping is part of the
// measurement, not a courtesy: a label that does not fit its gutter is a
// taller box, never a box that grows into the plot.
static std::size_t wrappedLineCount(const std::string& text, float maxWidth, float fontPx)
{
    const float perGlyph = fontPx * kChartGlyphAdvance;
    if (!(maxWidth > 0.0f) || !(perGlyph > 0.0f) || text.empty())
        return 1u;

    const std::size_t maxChars = static_cast<std::size_t>(maxWidth / perGlyph);
    if (maxChars == 0u)
        return text.size();

    std::size_t lines = 1;
    std::size_t used = 0;
    std::size_t i = 0;
    while (i < text.size())
    {
        std::size_t j = i;
        while (j < text.size() && text[j] != ' ')
            ++j;
        const std::size_t wordLen = j - i;

        if (wordLen > maxChars)
        {
            // A word wider than the line: hard-break it.
            lines += (wordLen - 1) / maxChars;
            used = wordLen % maxChars;
            if (used == 0)
                used = maxChars;
        }
        else if (used > 0 && used + 1 + wordLen > maxChars)
        {
            ++lines;
            used = wordLen;
        }
        else
        {
            used = (used == 0) ? wordLen : used + 1 + wordLen;
        }

        j = (j < text.size()) ? j + 1 : text.size();
        i = j;
    }
    return lines;
}

// D0a-1 = (c): one tick per ~60 world units, clamped to [3,7]. A fixed count is
// unreadable at 1024x640 and wasteful at 1920x1080; the axis length is in world
// units, so the density is computable here. D8b-3 inherits this same rule.
std::size_t autoTickCount(float axisLengthWorld)
{
    if (!(axisLengthWorld > 0.0f))
        return kChartMinTicks;

    const float raw = std::round(axisLengthWorld / kChartTickSpacingWorld);
    if (raw <= static_cast<float>(kChartMinTicks))
        return kChartMinTicks;
    if (raw >= static_cast<float>(kChartMaxTicks))
        return kChartMaxTicks;
    return static_cast<std::size_t>(raw);
}

// `count` ticks INCLUSIVE of both ends, so the step is (hi-lo)/(count-1) -- the
// property the test asserts is that a constant change of value accompanies a
// constant change of position, i.e. evenly spaced intervals.
//
// hasData == false -> EMPTY: an empty series has no scale to read, and an empty
// tick set is the caller's "draw no axis" signal (the test's "empty series yields
// an empty tick set"). A FLAT range WITH data -> ONE tick at the constant value:
// the naive step divides by (hi - lo) == 0, which is IDEAS #6's one-point chart.
// count <= 1 -> empty, because (count - 1) is the other zero divisor.
std::vector<Tick> axisTicks(const Range& r, bool hasData, std::size_t count, const Frame& f, Axis axis)
{
    std::vector<Tick> out;
    if (!hasData || count <= 1)
        return out;

    if (isFlat(r))
    {
        // One tick, at the plot's vertical (or horizontal) centre, carrying the
        // constant value -- a flat series still has to say what its value is.
        const float pos = (axis == Axis::Y) ? (f.top + f.bottom) * 0.5f : (f.left + f.right) * 0.5f;
        out.push_back(Tick{r.lo, pos});
        return out;
    }

    const double step = (r.hi - r.lo) / static_cast<double>(count - 1);
    out.reserve(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        // The same orientation the scalers already use: Y grows UPWARD (the
        // largest value at the TOP of the plot, so its position DECREASES), X
        // left to right. Getting this backwards is what puts the axis's own
        // largest value below the plot -- the tick would sit outside the frame.
        // "Inclusive of both ends" is stated exactly: the first tick is the
        // axis's origin and the last is its far edge, so a caller can compare a
        // tick against the frame it was given without a tolerance -- the
        // interpolated middle is where float32 would otherwise land 1e-5 off.
        float pos = 0.0f;
        if (i == 0)
            pos = (axis == Axis::Y) ? f.bottom : f.left;
        else if (i + 1 == count)
            pos = (axis == Axis::Y) ? f.top : f.right;
        else
        {
            const float t = static_cast<float>(i) / static_cast<float>(count - 1);
            pos = (axis == Axis::Y) ? f.bottom - t * (f.bottom - f.top)
                                    : f.left + t * (f.right - f.left);
        }
        out.push_back(Tick{r.lo + step * static_cast<double>(i), pos});
    }
    return out;
}

// The title strip above the plot: measured from the text, clamped into the draw
// size, and reported honestly through `fits` when it does not fit.
LabelSlot titleSlot(const std::string& text, float fontPx, const Frame& plot, sf::Vector2f drawSize)
{
    LabelSlot slot;
    slot.text = text;

    const float height = measuredTextHeight(fontPx);
    const float width = measuredTextWidth(text, fontPx);

    // The strip sits directly above the plot, left-aligned on the plot's left
    // edge, and never above the top of the draw size.
    float top = plot.top - height;
    if (top < 0.0f)
        top = 0.0f;

    float right = plot.left + width;
    if (right > drawSize.x)
        right = drawSize.x;

    slot.box = Frame{plot.left, right, top, top + height};
    slot.fits = (width <= drawSize.x) && (plot.top >= height);
    return slot;
}

// The two axis labels. The y label goes in the LEFT gutter (left of plot.left),
// vertically centred on the plot; the x label in the strip below the plot. Both
// boxes are measured, so a long unit label reserves a long box -- which is what
// makes insetForLabels able to move the plot away from it.
AxisLabels axisLabels(const std::string& xText, const std::string& yText, float fontPx,
                      const Frame& plot, sf::Vector2f drawSize)
{
    AxisLabels labels;
    labels.x.text = xText;
    labels.y.text = yText;

    const float lineH = measuredTextHeight(fontPx);

    // ---- y label, in the left gutter ----
    // The gutter is the room between the left edge of the draw size and the
    // plot. A label wider than it is WRAPPED to it -- a taller box inside the
    // gutter, never a box that grows into the plot -- and right-aligned to the
    // plot's left edge, which is the tree's convention (Constants.hpp:192's
    // CHART_GUTTER comment says "left inset holding right-aligned y-axis value
    // labels"). Vertically centred on the plot: a y label describes the whole
    // axis, not one end of it.
    const float gutter = plot.left;
    const float gutterHeight = plot.bottom - plot.top;
    const float yMeasured = measuredTextWidth(yText, fontPx);
    const float yWidth = (yMeasured < gutter) ? yMeasured : gutter;
    const std::size_t yLines = wrappedLineCount(yText, gutter, fontPx);
    const float yBlockH = lineH * static_cast<float>(yLines);

    const float yCentre = (plot.top + plot.bottom) * 0.5f;
    float yTop = yCentre - yBlockH * 0.5f;
    if (yTop < plot.top)
        yTop = plot.top;
    float yBottom = yTop + yBlockH;
    if (yBottom > plot.bottom)
    {
        // The block is taller than the axis: keep its last line on the axis
        // rather than letting the box spill over the x label's strip.
        yBottom = plot.bottom;
        yTop = yBottom - lineH;
        if (yTop < plot.top)
            yTop = plot.top;
        if (!(yBottom > yTop))
            yBottom = yTop;   // a gutter shorter than one line: a finite, empty box
    }
    if (yBottom > drawSize.y)
        yBottom = drawSize.y;

    // The box spans the gutter it owns, so insetForLabels can move the plot off
    // it: a label is never allowed to share the plot's left edge with the data.
    // `fits` is the honest answer for the box that is RETURNED: the label was
    // wrapped to the gutter, so it fits when that wrapped block fits inside it.
    // A one-line fit is not the requirement -- a one-line fit is what makes a
    // long unit name unreadable.
    labels.y.box = Frame{0.0f, gutter, yTop, yBottom};
    labels.y.fits = (gutter > 0.0f) && (yBlockH <= gutterHeight) && (yBottom > yTop);
    // The strip is the room between the plot's bottom and the bottom of the
    // draw size; the label is measured against the width the plot leaves and
    // wrapped to it, so a long "x: ..." range line reserves a taller strip
    // rather than running off the panel.
    const float xAvail = drawSize.x - plot.left;
    const float xMeasured = measuredTextWidth(xText, fontPx);
    const float xWidth = (xMeasured < xAvail) ? xMeasured : xAvail;
    const std::size_t xLines = wrappedLineCount(xText, xAvail, fontPx);
    const float xBlockH = lineH * static_cast<float>(xLines);

    float xTop = plot.bottom;
    float xBottom = xTop + xBlockH;
    if (xBottom > drawSize.y)
    {
        // The strip is shorter than the label: keep its first line inside the
        // draw size and say so through `fits`.
        xBottom = drawSize.y;
        xTop = xBottom - lineH;
        if (xTop < plot.bottom)
            xTop = plot.bottom;
        if (!(xBottom > xTop))
            xBottom = xTop;   // no strip at all: a finite, empty box
    }

    labels.x.box = Frame{plot.left, plot.left + xWidth, xTop, xBottom};
    labels.x.fits = (xAvail > 0.0f) && (plot.bottom + xBlockH <= drawSize.y) && (xBottom > xTop);
    return labels;
}

// The plot pushed in so no label box can be drawn over the curve. The labels
// were placed against the ORIGINAL plot, so pushing the plot away from them is
// what keeps the two disjoint at every size -- the alternative (shrinking the
// label boxes) is what makes a long unit label unreadable, which is the defect
// the operator's "clear labels and units" asks for.
Frame insetForLabels(const Frame& plot, const AxisLabels& labels)
{
    Frame inset = plot;

    // The y label owns the left gutter up to its right edge; the plot starts
    // after that edge.
    if (labels.y.box.right > inset.left)
        inset.left = labels.y.box.right;

    // The x label owns the strip below the plot; the plot ends above it.
    if (labels.x.box.top < inset.bottom)
        inset.bottom = labels.x.box.top;

    // A degenerate plot is not a plot: never invert it.
    if (!(inset.right > inset.left))
        inset.right = plot.right;
    if (!(inset.bottom > inset.top))
        inset.bottom = plot.bottom;

    return inset;
}

// D0a-2 = (b): the legend column sits in the plot's RIGHT GUTTER -- strictly
// right of plot.right, inside drawSize.x, rows stacked top-to-bottom, pairwise
// disjoint. If the gutter has no room, the rows are returned with ZERO-AREA
// boxes: finite, non-overlapping, and never over the plot. The swatch is the
// colour key; the text box is the box the tree's named text line would draw
// into (R2-3(a): that line stays the naming mechanism, this is only the key).
std::vector<LegendRow> legendRows(const std::vector<LegendEntry>& series, const Frame& plot,
                                  sf::Vector2f drawSize, float rowHeightWorld)
{
    std::vector<LegendRow> out;
    if (series.empty())
        return out;

    const float rowH = (rowHeightWorld > 0.0f) ? rowHeightWorld : 0.0f;
    const float gutter = drawSize.x - plot.right;
    const float columnTop = plot.top;
    const float columnBottom = plot.bottom;

    // No room in the gutter: zero-area boxes stacked below the plot, so the
    // caller draws nothing and nothing overlaps the data.
    if (!(gutter > 0.0f) || !(rowH > 0.0f) || (columnBottom - columnTop) < rowH * static_cast<float>(series.size()))
    {
        out.reserve(series.size());
        for (std::size_t i = 0; i < series.size(); ++i)
        {
            const float y = columnBottom + static_cast<float>(i) * 0.0f;
            out.push_back(LegendRow{Frame{plot.right, plot.right, y, y},
                                    Frame{plot.right, plot.right, y, y}});
        }
        return out;
    }

    // The swatch column: a short bar of the entry's colour, then the box its
    // name draws into. Both live in the gutter, so neither can occlude the
    // curve -- which is exactly the Lab's thin band (D2b) and the Profits
    // pane's two-series plot.
    const float swatchW = (gutter < 24.0f) ? gutter : 24.0f;
    const float swatchH = (rowH < 8.0f) ? rowH : 8.0f;

    out.reserve(series.size());
    for (std::size_t i = 0; i < series.size(); ++i)
    {
        const float top = columnTop + static_cast<float>(i) * rowH;
        const float bottom = top + rowH;

        const float swatchTop = top + (rowH - swatchH) * 0.5f;
        const float swatchBottom = swatchTop + swatchH;

        const Frame swatch{plot.right, plot.right + swatchW, swatchTop, swatchBottom};
        const Frame text{plot.right + swatchW, drawSize.x, top, bottom};
        out.push_back(LegendRow{swatch, text});
    }
    return out;
}

// THE ONE CALL a chart makes. Order matters: the title strip is measured first
// and pushes the plot DOWN, the labels are measured against that plot and push
// it IN, and the ticks are generated for the plot that is left -- so the tick
// set can never be drawn over a label, and a chart that calls this satisfies
// the rubric's five points by construction.
AxisLayout axesLayout(const std::string& title, const std::string& yText, const std::string& xText,
                      const Range& r, bool hasData, const std::vector<LegendEntry>& series,
                      const Frame& plot, sf::Vector2f drawSize, float fontPx, float rowHeightWorld)
{
    AxisLayout out;

    // 1. the title strip, and the plot pushed down off it.
    out.title = titleSlot(title, fontPx, plot, drawSize);
    Frame working = plot;
    if (working.top < out.title.box.bottom)
        working.top = out.title.box.bottom;
    if (!(working.bottom > working.top))
        working.bottom = plot.bottom;

    // 2. the axis labels, measured against the pushed plot.
    out.labels = axisLabels(xText, yText, fontPx, working, drawSize);

    // 3. the plot pushed in so no label box can be drawn over the curve.
    out.plot = insetForLabels(working, out.labels);

    // 4. the density ticks, on the plot that is left.
    const std::size_t count = autoTickCount(out.plot.bottom - out.plot.top);
    out.yTicks = axisTicks(r, hasData, count, out.plot, Axis::Y);
    out.xTicks = axisTicks(r, hasData, autoTickCount(out.plot.right - out.plot.left), out.plot, Axis::X);

    // 5. the legend, keyed in the right gutter of the plot that is left.
    out.legend = legendRows(series, out.plot, drawSize, rowHeightWorld);
    return out;
}

// =============================================================================
// D1b -- the gain/loss fills and the area measure.
//
// One helper draws both directions: the gain fill and the loss fill are the
// same question asked of the two sides of the baseline, and a mirror written
// twice is two places that can drift apart. The baseline is a parameter -- the
// caller passes the START BANKROLL -- because "am I above where I started" is a
// different question from "how far below my running peak", which drawdownBands
// above already answers. Both are drawn on the same panel, so the base cannot
// be guessed here.
//
// The scale is chart::range(values) -- the SAME scale the curve is drawn at --
// so the fill's top edge sits exactly on the curve at every x. Including the
// baseline in the range would move the curve, and a fill that does not touch
// the line it belongs to is the defect class this file exists to prevent.

// The part of one straight segment that lies strictly on one side of the
// baseline, as a [t0, t1] sub-interval of that segment. A straight segment
// crosses a level at most once, so the two endpoint tests are the whole answer:
// both on the side -> the segment, neither -> nothing, one -> the crossing found
// by linear interpolation. v0 == v1 is handled by the two endpoint tests before
// any division, so the divisor below is never 0.
static bool sideInterval(double v0, double v1, double baseline, bool above, double& t0, double& t1)
{
    const bool a0 = above ? (v0 > baseline) : (v0 < baseline);
    const bool a1 = above ? (v1 > baseline) : (v1 < baseline);

    if (a0 && a1)
    {
        t0 = 0.0;
        t1 = 1.0;
        return true;
    }
    if (!a0 && !a1)
        return false;

    const double t = (baseline - v0) / (v1 - v0);
    t0 = a0 ? 0.0 : t;
    t1 = a0 ? t : 1.0;
    return t1 > t0;
}

// The fill between the curve and the baseline on the requested side. Triangles
// in the same 6-per-quad shape drawdownBands emits, so the renderer's one
// window.draw(..., Triangles) call serves every band on the panel.
static void appendFill(std::vector<sf::Vertex>& out, const std::vector<double>& values,
                       const Frame& f, const sf::Color& color, const chart::Range& r,
                       double baseline, bool above)
{
    const float baseY = scaleY(baseline, r, f);
    for (std::size_t i = 0; i + 1 < values.size(); ++i)
    {
        double t0 = 0.0;
        double t1 = 0.0;
        if (!sideInterval(values[i], values[i + 1], baseline, above, t0, t1))
            continue;

        // The sub-segment's endpoints, interpolated in BOTH coordinates: x is a
        // fraction along the segment, y is the value at that fraction scaled by
        // the curve's own range. Interpolating y through scaleY and interpolating
        // the value then scaling are the same thing -- scaleY is affine -- so the
        // fill's edge and the curve's edge meet exactly.
        const float x0 = scaleX(i, values.size(), f);
        const float x1 = scaleX(i + 1, values.size(), f);
        const float xa = x0 + static_cast<float>(t0) * (x1 - x0);
        const float xb = x0 + static_cast<float>(t1) * (x1 - x0);
        const float ya = scaleY(values[i] + t0 * (values[i + 1] - values[i]), r, f);
        const float yb = scaleY(values[i] + t1 * (values[i + 1] - values[i]), r, f);

        out.push_back(sf::Vertex{sf::Vector2f(xa, ya), color});
        out.push_back(sf::Vertex{sf::Vector2f(xa, baseY), color});
        out.push_back(sf::Vertex{sf::Vector2f(xb, yb), color});

        out.push_back(sf::Vertex{sf::Vector2f(xb, yb), color});
        out.push_back(sf::Vertex{sf::Vector2f(xa, baseY), color});
        out.push_back(sf::Vertex{sf::Vector2f(xb, baseY), color});
    }
}

std::vector<sf::Vertex> gainBands(const std::vector<double>& values, const Frame& f,
                                  const sf::Color& color, double baseline)
{
    std::vector<sf::Vertex> out;
    if (values.size() < 2)
        return out;

    // The same guard as scaleY: a flat series has no span to divide by, and
    // scaleY maps it to the frame's centre rather than dividing by zero.
    const chart::Range r = range(values);

    // "No sample above the base" is the honest empty answer -- an empty vector,
    // not a vector of zero-area triangles. A straight segment cannot reach above
    // the base without one of its endpoints being above it, so the endpoint test
    // below is exhaustive and needs no second pass.
    bool any = false;
    for (const double v : values)
        if (v > baseline)
            any = true;
    if (!any)
        return out;

    out.reserve((values.size() - 1) * 6);
    appendFill(out, values, f, color, r, baseline, true);
    return out;
}

std::vector<sf::Vertex> lossBands(const std::vector<double>& values, const Frame& f,
                                  const sf::Color& color, double baseline)
{
    std::vector<sf::Vertex> out;
    if (values.size() < 2)
        return out;

    const chart::Range r = range(values);

    bool any = false;
    for (const double v : values)
        if (v < baseline)
            any = true;
    if (!any)
        return out;

    out.reserve((values.size() - 1) * 6);
    appendFill(out, values, f, color, r, baseline, false);
    return out;
}

// The summed triangle area in world units squared. This is the measure that makes
// "the band is empty" and "the band has zero area" two different, both
// testable, claims -- drawdownBands emits 6 vertices per segment even at zero
// height, so a size-based emptiness claim cannot tell them apart and is vacuous.
double bandArea(const std::vector<sf::Vertex>& triangles)
{
    double total = 0.0;
    for (std::size_t i = 0; i + 2 < triangles.size(); i += 3)
    {
        const sf::Vector2f& a = triangles[i].position;
        const sf::Vector2f& b = triangles[i + 1].position;
        const sf::Vector2f& c = triangles[i + 2].position;
        const double cross = static_cast<double>(b.x - a.x) * static_cast<double>(c.y - a.y) -
                             static_cast<double>(b.y - a.y) * static_cast<double>(c.x - a.x);
        total += (cross < 0.0 ? -cross : cross) * 0.5;
    }
    return total;
}

} // namespace chart
