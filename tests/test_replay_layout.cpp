#include <catch2/catch_all.hpp>
#include "ReplayLayout.hpp"

// D7c (the analysis panel's line pitch) measures the TEXT BOX with the real font -- the
// tests/test_hud_layout.cpp:20-29 precedent -- and asserts the boxes with the shared
// PresentationLayout predicates rather than re-deriving them (the repo-wide rule).
#include <SFML/Graphics.hpp>
#include <PresentationLayout.hpp>
#include <algorithm>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// Follow-up #8 (replay layout): Replay::hoveredHistoryRow()/historyVisibleRowCount() and
// ReplayView::drawHistoryList() used to duplicate the history-list row geometry (topStart=120,
// lineHeight=40, the per-row top formula + header clip, and the x hit-test band). That logic now
// lives once in ReplayLayout so a drawn row can never drift from its hover target. These cases lock
// every branch of the shared geometry AND re-derive the ORIGINAL formulas to prove byte-for-byte
// identity after the extraction (no behavior change to scrolling / hover / scrollbar height).
// ---------------------------------------------------------------------------

namespace
{
// Faithful copies of the pre-extraction expressions, used only to prove the helpers match them.
float originalRowTop(int rowIndex, int scrollOffset)
{
    constexpr float topStart = 120.f;
    constexpr float lineHeight = 40.f;
    return topStart + static_cast<float>(rowIndex) * lineHeight -
           static_cast<float>(scrollOffset) * lineHeight;
}

int originalVisibleRows(int windowHeight)
{
    constexpr float topStart = 120.f;
    constexpr float lineHeight = 40.f;
    if (windowHeight <= topStart + lineHeight)
        return 0;
    return static_cast<int>((windowHeight - topStart - lineHeight) / lineHeight) + 1;
}
} // namespace

TEST_CASE("ReplayLayout: fixed history-list geometry constants", "[Replay][ReplayLayout]")
{
    REQUIRE(ReplayLayout::kRowTopStart == 120.f);
    REQUIRE(ReplayLayout::kRowHeight == 40.f);
    REQUIRE(ReplayLayout::kListLeftX == 50.f);
    REQUIRE(ReplayLayout::kListRightX == 1250.f);
}

TEST_CASE("ReplayLayout: history row top matches the original formula and clips into the header", "[Replay][ReplayLayout]")
{
    // Row 0 at scroll 0 sits exactly at the header boundary; higher rows step down by lineHeight.
    REQUIRE(ReplayLayout::historyRowTop(0, 0) == 120.f);
    REQUIRE(ReplayLayout::historyRowTop(1, 0) == 160.f);
    REQUIRE(ReplayLayout::historyRowTop(3, 0) == 240.f);

    // Scrolling up shifts rows by whole lineHeight steps; once a row's top would fall under the
    // header (top < 120) the helper returns -1 so callers skip it.
    REQUIRE(ReplayLayout::historyRowTop(0, 1) == -1.f);
    REQUIRE(ReplayLayout::historyRowTop(0, 2) == -1.f);
    REQUIRE(ReplayLayout::historyRowTop(3, 1) == 200.f);

    // Byte-for-byte vs the original per-row expression over a representative index/scroll grid:
    // raw rows (>= header) match exactly; rows scrolled under the header become -1 (skipped).
    for (int i = 0; i < 24; ++i)
        for (int s = 0; s < 8; ++s)
        {
            float raw = originalRowTop(i, s);
            if (raw < 120.f)
                REQUIRE(ReplayLayout::historyRowTop(i, s) == -1.f);
            else
                REQUIRE(ReplayLayout::historyRowTop(i, s) == raw);
        }
}

TEST_CASE("ReplayLayout: x hit-test band is inclusive at both edges", "[Replay][ReplayLayout]")
{
    REQUIRE(ReplayLayout::inSelectableXBand(50.f));
    REQUIRE(ReplayLayout::inSelectableXBand(1250.f));
    REQUIRE(!ReplayLayout::inSelectableXBand(49.9f));
    REQUIRE(!ReplayLayout::inSelectableXBand(1250.1f));
    REQUIRE(ReplayLayout::inSelectableXBand(640.f));
}

TEST_CASE("ReplayLayout: visible row count matches the original formula", "[Replay][ReplayLayout]")
{
    // A window that only clears the header (<= 160px) shows nothing.
    REQUIRE(ReplayLayout::visibleHistoryRows(160) == 0);
    REQUIRE(ReplayLayout::visibleHistoryRows(159) == 0);
    // Just over the header -> exactly one row; larger windows scale by lineHeight.
    REQUIRE(ReplayLayout::visibleHistoryRows(161) == 1);
    REQUIRE(ReplayLayout::visibleHistoryRows(720) == 15);

    for (int h = 100; h <= 1080; h += 7)
        REQUIRE(ReplayLayout::visibleHistoryRows(h) == originalVisibleRows(h));
}

// ---------------------------------------------------------------------------
// U14 / A3 (the Replay coordinate basis): every Replay screen laid itself out from
// window.getSize(), so the SAME screen drew at three different places at 1600x900, 1280x800 and
// 900x560 -- at 900x560 the table covered 56% of the view and the panel/controls/slider landed
// mid-table. The rule the rest of the renderer already follows (GameRenderer::worldSizeOf,
// StatsDashboard::worldDrawSize) is "draw in WORLD units, convert the cursor". This case locks
// the new ReplayLayout::Geometry / geometryFor helper: the geometry is the fixed 1600x900 view
// rect for EVERY window size, so the three geometries below are identical field-for-field.
// The OLD basis is pinned inside the case (the row counts the window-pixel read produced at
// each size: 19 / 17 / 11) so a helper that just echoed the window cannot pass vacuously.
// ---------------------------------------------------------------------------

namespace
{
// Field-for-field comparison so "identical at every size" is one assertion, not 18 copies.
bool sameGeometry(const ReplayLayout::Geometry& a, const ReplayLayout::Geometry& b)
{
    return a.worldW == b.worldW && a.worldH == b.worldH && a.tableW == b.tableW &&
           a.tableH == b.tableH && a.sliderLeft == b.sliderLeft && a.sliderTop == b.sliderTop &&
           a.sliderW == b.sliderW && a.sliderH == b.sliderH && a.controlsTop == b.controlsTop &&
           a.barW == b.barW && a.legendRightX == b.legendRightX && a.panelX == b.panelX &&
           a.panelH == b.panelH && a.panelTop == b.panelTop && a.tableCenterX == b.tableCenterX && a.dealerY == b.dealerY &&
           a.playerY == b.playerY && a.summaryTop == b.summaryTop &&
           a.scrollTrackH == b.scrollTrackH && a.visibleRows == b.visibleRows;
}
} // namespace

TEST_CASE("ReplayLayout: the Replay geometry is the same world layout at 1600x900, 1280x800 and 900x560",
          "[Replay][ReplayLayout][U14]")
{
    // The old basis, pinned: what historyVisibleRowCount() returned from window.getSize().y at
    // each window size. These are the numbers a window-sized helper would still produce.
    REQUIRE(ReplayLayout::visibleHistoryRows(900) == 19);
    REQUIRE(ReplayLayout::visibleHistoryRows(800) == 17);
    REQUIRE(ReplayLayout::visibleHistoryRows(560) == 11);

    const ReplayLayout::Geometry atLarge = ReplayLayout::geometryFor(1600.f, 900.f);
    const ReplayLayout::Geometry atMedium = ReplayLayout::geometryFor(1280.f, 800.f);
    const ReplayLayout::Geometry atSmall = ReplayLayout::geometryFor(900.f, 560.f);

    // The world is the view rect, never the window: 1600x900 at every window size.
    REQUIRE(atLarge.worldW == 1600.f);
    REQUIRE(atLarge.worldH == 900.f);
    REQUIRE(atMedium.worldW == 1600.f);
    REQUIRE(atMedium.worldH == 900.f);
    REQUIRE(atSmall.worldW == 1600.f);
    REQUIRE(atSmall.worldH == 900.f);

    // The row count is the world height's, so it is 19 at every size -- and specifically NOT
    // the 11 the window-pixel read produced at 900x560. This is the non-vacuity pin.
    REQUIRE(atLarge.visibleRows == 19);
    REQUIRE(atMedium.visibleRows == 19);
    REQUIRE(atSmall.visibleRows == 19);
    REQUIRE(atSmall.visibleRows != ReplayLayout::visibleHistoryRows(560));

    // Every derived field is identical across the three window sizes.
    REQUIRE(sameGeometry(atLarge, atMedium));
    REQUIRE(sameGeometry(atMedium, atSmall));

    // The fields the nine converted sites read, derived from the world with the existing
    // constants -- the exact numbers the converted draws must land on at all three sizes.
    REQUIRE(atLarge.sliderLeft == 60.f);
    REQUIRE(atLarge.sliderTop == 750.f); // worldH - 150
    REQUIRE(atLarge.sliderW == 1480.f);  // worldW - 120
    REQUIRE(atLarge.sliderH == 16.f);
    REQUIRE(atLarge.controlsTop == 840.f); // worldH - 60
    REQUIRE(atLarge.barW == 1480.f);      // worldW - 120
    REQUIRE(atLarge.legendRightX == 1530.f);
    REQUIRE(atLarge.panelX == 1320.f);    // worldW - 280
    // A5 changed this one: the analysis panel's band used to run worldH - 60 = 840 tall from y = 10,
    // i.e. to world y 850, painting empty panel across the round-slider track (sliderTop 750) and the
    // control bar (controlsTop 840). The "Layout overlap Replay" seam caught it; the band now stops at
    // world y 690, which clears both. The A3 invariant above -- one basis, identical at every window
    // size -- is unchanged and still holds; only the band's extent moved.
    REQUIRE(atLarge.panelTop == 10.f);    // the value ReplayView::drawAnalysisOverlay draws at
    REQUIRE(atLarge.panelH == 680.f);     // worldH - 220, so panelTop + panelH = 690 < sliderTop 750
    REQUIRE(atLarge.tableCenterX == 600.f);
    REQUIRE(atLarge.dealerY == 100.f);
    REQUIRE(atLarge.playerY == 600.f);
    REQUIRE(atLarge.summaryTop == 720.f);
    REQUIRE(atLarge.scrollTrackH == 780.f); // worldH - kRowTopStart
    REQUIRE(atLarge.tableW == 1600.f);
    REQUIRE(atLarge.tableH == 900.f);

    // A non-positive size falls back to the Constants default (1600x900), never to a window read.
    const ReplayLayout::Geometry fallback = ReplayLayout::geometryFor(0.f, 0.f);
    REQUIRE(sameGeometry(fallback, atLarge));
}

// ---------------------------------------------------------------------------
// D7c (the analysis panel's line pitch): drawAnalysisOverlay stacked its twelve lines on a
// hard-coded 22-unit pitch starting at a hard-coded y = 45, so the 18 pt "Surrender" line and
// the 16 pt "$" line under it nearly touched, the stack started BELOW the panel's own top, and
// the panel's width was another literal. A line box is not a number -- it is the font's own
// measured extent, which is the basis the operator adopted for D8a-2 = (a): ascent + descent
// from the font. The numbers below are MEASURED, not typed in: the real font is the one the
// renderer loads (tests/test_hud_layout.cpp:20-29 is the precedent), and the box is what
// SFML's own Font reports for it -- getAscent(size) - getDescent(size), i.e. the font's
// hhea pair (RobotoFlex upm 2048, hhea 1900 / -500 = 1.1719 x size), which is the extent the
// renderer actually occupies. Measured at this round's start with that font:
//   12 pt 14.0781   13 pt 15.2344   14 pt 16.4062   16 pt 18.75   18 pt 21.0938
// against the shipped 22-unit pitch, so the 18 pt line leaves 0.9062 units of gap -- the
// boxes TOUCH, which is the overlap seam this round exists to close. The win-metric pair the
// task quotes (winAscent 2461 / winDescent 600 = 1.4946 x size -> 26.9 at 18 pt) is a
// LARGER box the same font declares; the test asserts the smaller hhea box, so the fix holds
// on both bases and the red proof below is the smaller, harder one to close.
// ---------------------------------------------------------------------------

namespace
{
// The shared font, loaded once and kept alive past every case (the test_hud_layout precedent).
sf::Font& analysisFont()
{
    static sf::Font font;
    static const bool loaded = font.openFromFile("assets/fonts/roboto/RobotoFlex-VariableFont.ttf");
    REQUIRE(loaded);
    return font;
}

// The MEASURED line box for a drawn size: the font's own ascent plus the depth below the
// baseline. This is the only place the number is produced -- the layout takes it as an
// argument, so no site in the engine or the header carries a pitch literal.
float measuredLineBox(const sf::Font& font, unsigned size)
{
    return font.getAscent(size) - font.getDescent(size);
}

// The MEASURED width of a string at a drawn size, from the real rendered bounds.
float measuredStringWidth(const sf::Font& font, const std::string& text, unsigned size)
{
    const sf::Text text_(font, text, size);
    return text_.getLocalBounds().size.x;
}

// The panel's twelve lines exactly as drawAnalysisOverlay draws them: the key it draws under,
// the size it draws at, and whether the line opens a section (the Basic Strategy header,
// D7c-2 = (a)). One table, read by the draw, the layout dump and the on-screen check.
struct PanelLine
{
    const char* key;
    unsigned size;
    bool startsSection;
};

const std::vector<PanelLine> panelLines = {
    {"analysis_title", 16, false},
    {"running_count", 14, false},
    {"true_count", 14, false},
    {"cards_remaining", 14, false},
    {"basic_strategy_header", 14, true},
    {"book_action", 18, false},
    {"actual_action", 13, false},
    {"kelly_title", 14, false},
    {"kelly_bet", 16, false},
    {"profit_title", 14, false},
    {"shoe_profit", 14, false},
    {"shoe_context", 12, false},
};

std::vector<ReplayLayout::AnalysisLineSpec> specsFor(const sf::Font& font)
{
    std::vector<ReplayLayout::AnalysisLineSpec> specs;
    for (const PanelLine& line : panelLines)
        specs.push_back({line.key, measuredLineBox(font, line.size), line.startsSection});
    return specs;
}
} // namespace

TEST_CASE("Replay:analysis: the panel's line boxes never touch, at 1600x900, 1280x720 and 1024x640",
          "[Replay][ReplayLayout][analysis]")
{
    // RED TODAY: the shipped pitch is the literal 22 the overlay hard-codes, and the 18 pt
    // book-action line's measured box is 21.0938, so the gap to the next line's box is 0.9062
    // -- the boxes touch. The case pins that literal INSIDE the case (the repo's "pin the
    // original formula inside the case so the case cannot pass vacuously" idiom) and asserts
    // the gap the layout's own pitch leaves instead.
    constexpr float shippedPitch = 22.f;
    const sf::Font& font = analysisFont();

    const ReplayLayout::Geometry atLarge = ReplayLayout::geometryFor(1600.f, 900.f);
    const ReplayLayout::Geometry atMedium = ReplayLayout::geometryFor(1280.f, 720.f);
    const ReplayLayout::Geometry atSmall = ReplayLayout::geometryFor(1024.f, 640.f);

    const std::vector<ReplayLayout::AnalysisLineSpec> specs = specsFor(font);
    const ReplayLayout::AnalysisStack stack =
        ReplayLayout::analysisStack(specs, atLarge.panelTop, atLarge.panelH, 0);

    // The measured box of the 18 pt line, and the pitch the layout derives from it.
    const float eighteenBox = measuredLineBox(font, 18u);
    const float derivedPitch = ReplayLayout::analysisLinePitch(eighteenBox);
    // The colliding pair, named in the failure output so the red proof says what collided:
    // the 18 pt book-action line ("Surrender") and the 16 pt Kelly "$" line under it.
    INFO("colliding pair: 18 pt Surrender box=" << eighteenBox
         << " then 16 pt $ box=" << measuredLineBox(font, 16u)
         << " against the shipped pitch " << shippedPitch
         << " -> gap " << shippedPitch - eighteenBox);
    REQUIRE(derivedPitch > eighteenBox);
    REQUIRE(derivedPitch > shippedPitch);

    // No adjacent box intersects, at any of the three sizes the acceptance names. The world is
    // the fixed 1600x900 view at every one of them, so the same stack is asserted three times
    // -- that IS the invariant (the A3 rule), and the three sizes are what the on-screen check
    // measures.
    for (const ReplayLayout::Geometry& g : {atLarge, atMedium, atSmall})
    {
        const ReplayLayout::AnalysisStack at =
            ReplayLayout::analysisStack(specs, g.panelTop, g.panelH, 0);
        REQUIRE(at.boxes.size() == specs.size());
        for (std::size_t i = 0; i + 1 < at.boxes.size(); ++i)
        {
            const sf::Rect<float> upper(sf::Vector2f(g.panelX, at.boxes[i].top),
                                        sf::Vector2f(g.panelW, at.boxes[i].height));
            const sf::Rect<float> lower(sf::Vector2f(g.panelX, at.boxes[i + 1].top),
                                        sf::Vector2f(g.panelW, at.boxes[i + 1].height));
            REQUIRE_FALSE(PresentationLayout::rectsOverlap(upper, lower));
            // The gap between two boxes is at least the named gap, so "never touch" is not
            // satisfied by a hairline.
            const float gap = at.boxes[i + 1].top - (at.boxes[i].top + at.boxes[i].height);
            REQUIRE(gap >= ReplayLayout::kAnalysisLineGap);
        }
    }
}

TEST_CASE("Replay:analysis: every line box sits inside the panel rect",
          "[Replay][ReplayLayout][analysis]")
{
    const sf::Font& font = analysisFont();
    const ReplayLayout::Geometry g = ReplayLayout::geometryFor(1600.f, 900.f);
    const std::vector<ReplayLayout::AnalysisLineSpec> specs = specsFor(font);
    const ReplayLayout::AnalysisStack stack =
        ReplayLayout::analysisStack(specs, g.panelTop, g.panelH, 0);

    const sf::Rect<float> panel(sf::Vector2f(g.panelX, g.panelTop), sf::Vector2f(g.panelW, g.panelH));
    for (const ReplayLayout::AnalysisLineBox& box : stack.boxes)
    {
        // The line box is the MEASURED extent of the string that line draws, at the panel's
        // content left edge -- not a band the test invented. The widest string the panel ever
        // draws bounds every line, so the box asserted here is the widest one any line can
        // have, and it must still sit inside the panel rect.
        const float widest = measuredStringWidth(font, "Actual: Surrender (deviation)", 14u);
        const sf::Rect<float> line(sf::Vector2f(g.panelX + ReplayLayout::kAnalysisInnerPadding, box.top),
                                   sf::Vector2f(widest, box.height));
        REQUIRE(PresentationLayout::rectInside(line, panel));
    }
    // The stack's own extent is what the panel must contain -- the shipped stack ended near
    // world y 480 inside a 680-unit band, so this is a bound, not a tautology: a taller
    // measured stack that no longer fits is RED, and the panel scrolls instead (D7c-3 = (d)).
    REQUIRE(stack.contentHeight <= g.panelH);
}

TEST_CASE("Replay:analysis: the widest string fits the panel's named width",
          "[Replay][ReplayLayout][analysis]")
{
    const sf::Font& font = analysisFont();
    // The widest string the panel draws, measured with the real font at its drawn size.
    const float widest = measuredStringWidth(font, "Actual: Surrender (deviation)", 14u);
    REQUIRE(widest > 0.f);
    REQUIRE(ReplayLayout::analysisPanelWidth(widest) ==
            widest + 2.f * ReplayLayout::kAnalysisInnerPadding);

    const ReplayLayout::Geometry g = ReplayLayout::geometryFor(1600.f, 900.f);
    // The panel's content width is its width minus twice the padding, and the widest string
    // must fit it. The right edge stays anchored at world x 1580, so the panel only grows
    // when a measured string demands more than that band.
    REQUIRE(g.panelX + g.panelW == ReplayLayout::kWorldWidth - 20.f);
    REQUIRE(g.panelW - 2.f * ReplayLayout::kAnalysisInnerPadding >= widest);
    // The pinned constant is the measured width, so a longer string makes THIS case red
    // rather than letting the panel clip silently.
    REQUIRE(ReplayLayout::kAnalysisWidestStringWidth >= widest);
}

TEST_CASE("Replay:analysis: the stack starts at the panel's top, not at a literal 45",
          "[Replay][ReplayLayout][analysis]")
{
    const sf::Font& font = analysisFont();
    const ReplayLayout::Geometry g = ReplayLayout::geometryFor(1600.f, 900.f);
    const std::vector<ReplayLayout::AnalysisLineSpec> specs = specsFor(font);
    const ReplayLayout::AnalysisStack stack =
        ReplayLayout::analysisStack(specs, g.panelTop, g.panelH, 0);

    REQUIRE(!stack.boxes.empty());
    // The shipped start, pinned inside the case: the overlay's first line landed at 45,
    // 35 units below the panel's own top edge.
    constexpr float shippedStart = 45.f;
    REQUIRE(stack.boxes.front().top == g.panelTop);
    REQUIRE(stack.boxes.front().top != shippedStart);
    REQUIRE(g.panelTop == 10.f); // the geometry's value, which the draw must read
}

TEST_CASE("Replay:analysis: the Basic Strategy block opens with its own header and a one-line gap",
          "[Replay][ReplayLayout][analysis]")
{
    const sf::Font& font = analysisFont();
    const ReplayLayout::Geometry g = ReplayLayout::geometryFor(1600.f, 900.f);
    const std::vector<ReplayLayout::AnalysisLineSpec> specs = specsFor(font);
    const ReplayLayout::AnalysisStack stack =
        ReplayLayout::analysisStack(specs, g.panelTop, g.panelH, 0);

    const ReplayLayout::AnalysisLineBox* header = nullptr;
    const ReplayLayout::AnalysisLineBox* before = nullptr;
    for (std::size_t i = 0; i < stack.boxes.size(); ++i)
    {
        if (stack.boxes[i].key == "basic_strategy_header")
        {
            header = &stack.boxes[i];
            if (i > 0)
                before = &stack.boxes[i - 1];
        }
    }
    REQUIRE(header != nullptr);
    REQUIRE(header->startsSection);
    REQUIRE(before != nullptr);
    // The gap above a section header is one line box of the preceding line (D7c-2 = (a)):
    // a gap, never a divider, and it scales with the font rather than being a literal 8.
    const float gap = header->top - (before->top + before->height);
    REQUIRE(gap >= ReplayLayout::kAnalysisSectionGap * before->height);
    // Only the header opens a section, so no other line carries the flag.
    int sections = 0;
    for (const ReplayLayout::AnalysisLineBox& box : stack.boxes)
        if (box.startsSection)
            ++sections;
    REQUIRE(sections == 1);
}

TEST_CASE("Replay:analysis: the wheel scrolls the panel and the clamp mirrors maxHistoryScrollOffset",
          "[Replay][ReplayLayout][analysis]")
{
    const sf::Font& font = analysisFont();
    const ReplayLayout::Geometry g = ReplayLayout::geometryFor(1600.f, 900.f);
    const std::vector<ReplayLayout::AnalysisLineSpec> specs = specsFor(font);
    const ReplayLayout::AnalysisStack stack =
        ReplayLayout::analysisStack(specs, g.panelTop, g.panelH, 0);

    const int total = static_cast<int>(specs.size());
    const int maxOffset = ReplayLayout::analysisMaxScrollOffset(stack, g.panelH);
    // The clamp's shape is Replay::maxHistoryScrollOffset() (src/Replay.cpp:902-904):
    // entries minus visible, floored at 0. The panel's twelve lines fit its 680-unit band,
    // so nothing may be scrolled past -- a clamp that let the wheel hide the whole panel
    // would be the silent-truncation defect this round names.
    REQUIRE(maxOffset == 0);
    REQUIRE(maxOffset <= total);
    REQUIRE(maxOffset >= 0);

    // A stale offset is clamped on every read, so it can never hide lines.
    // The caller clamps the offset through analysisMaxScrollOffset BEFORE it reads the stack
    // -- that is the seam's contract, and it is what makes a stale offset harmless. The
    // clamp's shape is maxHistoryScrollOffset()'s: entries minus visible, floored at 0.
    const int wheelWants = total * 4; // a wheel that asked for far more than exists
    const int clamped = wheelWants < maxOffset ? wheelWants : maxOffset;
    const ReplayLayout::AnalysisStack scrolled =
        ReplayLayout::analysisStack(specs, g.panelTop, g.panelH, clamped);
    REQUIRE(clamped <= maxOffset);
    REQUIRE(scrolled.scrolledPastLines <= maxOffset);
    REQUIRE(scrolled.visibleLines >= 1);
}

TEST_CASE("Replay:analysis: the layout reports the lines scrolled past, so truncation is never silent",
          "[Replay][ReplayLayout][analysis]")
{
    const sf::Font& font = analysisFont();
    const ReplayLayout::Geometry g = ReplayLayout::geometryFor(1600.f, 900.f);
    const std::vector<ReplayLayout::AnalysisLineSpec> specs = specsFor(font);

    const ReplayLayout::AnalysisStack none =
        ReplayLayout::analysisStack(specs, g.panelTop, g.panelH, 0);
    REQUIRE(none.scrolledPastLines == 0);
    REQUIRE(none.visibleLines == static_cast<int>(specs.size()));

    // The count is a real number for a real scroll, so the dump's `scrolled_past` row cannot
    // be a constant zero that makes truncation look like nothing happened.
    const ReplayLayout::AnalysisStack one =
        ReplayLayout::analysisStack(specs, g.panelTop, g.panelH, 1);
    REQUIRE(one.scrolledPastLines == 1);
    REQUIRE(one.visibleLines == static_cast<int>(specs.size()) - 1);
    REQUIRE(one.contentHeight == none.contentHeight);
}

TEST_CASE("Replay:analysis: the pinned reference table equals the live font measurements",
          "[Replay][ReplayLayout][analysis]")
{
    // The header's analysisMeasuredBox is a PINNED table so the layout dump can build the
    // panel's stack without a font (LayoutDump.hpp is SFML-free). A pinned table drifts, so
    // this case is the drift guard: it asserts every pinned number against the live font the
    // renderer loads. Swap the font and this turns red -- which is the point, not a silent
    // panel that overlaps again.
    const sf::Font& font = analysisFont();
    for (const ReplayLayout::AnalysisPanelLine& line : ReplayLayout::analysisPanelLines())
        REQUIRE(ReplayLayout::analysisMeasuredBox(line.size) ==
                Catch::Approx(measuredLineBox(font, line.size)).margin(0.01f));

    // The reference stack is exactly the panel's lines -- one row per drawn line, no more.
    REQUIRE(ReplayLayout::analysisReferenceSpecs().size() == ReplayLayout::analysisPanelLines().size());
}
