// Pure pixel-geometry helpers for the replay history list. Shared by Replay (hover hit-testing +
// scroll queries) and ReplayView (drawing)
// row can never drift out of sync with the rows that are hoverable/clickable. Header-only, no SFML
// runtime types -> fully headless-testable and usable behind the Graphics link without rendering.

#pragma once

namespace ReplayLayout {

// D7c adds measured-text line boxes to this header, so the stack builder's rows are named
// strings and the stack itself is an ordered list. Both come from the standard library only --
// still no SFML runtime type, still reachable from a headless test TU (the A3 rule).
#include <string>
#include <vector>
#include <algorithm> // std::max for the panel's width clamp below

inline constexpr float kRowTopStart = 120.f; // y above which the title/instructions header sits
inline constexpr float kRowHeight = 40.f;    // height of each history-list row in window pixels
inline constexpr float kListLeftX = 50.f;    // left edge of the selectable row band
inline constexpr float kListRightX = 1250.f; // right edge of the selectable row band

// Top pixel of list row `rowIndex` at `scrollOffset`, or -1 if it would clip into the header.
// Mirrors the original per-row formula exactly: topStart + i*height - scroll*height.
inline float historyRowTop(int rowIndex, int scrollOffset)
{
    float top = kRowTopStart + static_cast<float>(rowIndex) * kRowHeight -
                static_cast<float>(scrollOffset) * kRowHeight;
    return top < kRowTopStart ? -1.f : top;
}

// Whether `x` lies inside the selectable row band (hover/click hit-test).
inline bool inSelectableXBand(float x)
{
    return x >= kListLeftX && x <= kListRightX;
}

// Number of history-list rows that fit below the header in a window `windowHeight` pixels tall.
// Mirrors the original: floor((windowHeight - topStart - height) / height) + 1, or 0 when it does
// not even clear the header.
inline int visibleHistoryRows(int windowHeight)
{
    if (windowHeight <= static_cast<int>(kRowTopStart + kRowHeight))
        return 0;
    return static_cast<int>((static_cast<float>(windowHeight) - kRowTopStart - kRowHeight) /
                            kRowHeight) +
           1;
}

// --- U14 / A3: the Replay screens' single coordinate basis -------------------
// Every Replay screen used to lay itself out from window.getSize(), so the SAME screen drew at
// three different places at 1600x900, 1280x800 and 900x560 (at 900x560 the table covered 56% of
// the view and the panel/controls/slider landed mid-table). The rule the rest of the renderer
// already follows (GameRenderer::worldSizeOf, StatsDashboard::worldDrawSize) is "draw in WORLD
// units, convert the cursor with mapPixelToCoords" -- Game::gameView is a FIXED 1600x900 world
// rect letterboxed into the OS window, so window pixels and world units coincide at exactly one
// size. This is the geometry half of that rule: one struct, derived from the VIEW size, that
// Replay::update(), ReplayView's seven draws and (later) B2/A2 all read, so no site can drift
// from another. Deliberately SFML-free and Game&-free -- plain floats in, so it is reachable
// from a headless test TU and from behind the Graphics link without rendering.
struct Geometry
{
    float worldW, worldH;         // the view rect the Replay draws into (the world), never the window
    float tableW, tableH;         // the full-table backdrop rect
    float sliderLeft, sliderTop;  // round-slider track top-left
    float sliderW, sliderH;       // track extent
    float controlsTop;            // control-bar baseline (worldH - 60)
    float barW;                   // control-bar width
    float legendRightX;           // right anchor the keyboard legend hangs off
    float panelX, panelH;         // analysis-panel left edge and height
    float panelTop;               // analysis-panel top edge (the value ReplayView hard-coded as y = 10)
    float tableCenterX;           // dealer/player column centre
    float dealerY, playerY;       // dealer / player row baselines
    float summaryTop;             // step-summary line
    float scrollTrackH;           // history-list scroll track height
    int visibleRows;              // history rows visible below the header, in world units

    // --- B2c: the Decision Fork strip band (world units, never window pixels) ----------
    // The strip sits ABOVE the step-summary band so it cannot collide with any live control:
    // at world 900 the four lines land at 620 / 644 / 668 / 692, text bottom ~708, clear of
    // summaryTop 720, sliderTop 750 and controlsTop 840, and stripRight (panelX - 20 = 1300)
    // stays left of the analysis panel's edge at 1320. Derived from the world rect only --
    // the A3 rule; a band in window pixels fits exactly one window size.
    float stripTop;               // top line of the strip band (worldH - 280)
    float stripLeft;              // left edge of the strip band (shares the summary's x = 60)
    float stripLineH;             // the strip's line pitch
    float stripRight;             // right edge of the strip band (panelX - 20)
    float stripH;                 // the strip band's own height (four rows)
    // The label and the caveat are the strip's first two lines; carrying their y here rather
    // than as `stripTop + k * stripLineH` at the two draw sites is what keeps the drawn band
    // and tests/test_fork_render.cpp reading ONE table (the A3 coordinate-basis rule).
    float labelTop;               // the study label's baseline row (== stripTop)
    float caveatTop;              // the drift caveat's row, the line under the label
    // --- D7c: the analysis panel's own measured-text metrics (world units) ------------------
    // APPENDED at the END of Geometry -- the fields above keep their order, which is what
    // tests/test_replay_layout.cpp:104-113 (the field-for-field sameGeometry) and
    // tests/test_presentation_layout.cpp compare. Never reorder, never insert.
    float panelW;                 // the analysis panel's width: the measured widest string plus
                                  // twice the inner padding, but never so wide that the panel's
                                  // RIGHT edge moves off world x 1580 (check_replay_sizes.py R2
                                  // crops 1330-1570 and test_presentation_layout.cpp:401 pins
                                  // 260.f, so shrinking the panel breaks both)
};

// --- D7c: the analysis panel's line pitch, width and stack, in world units ------------------
// The defect this round exists to fix: drawAnalysisOverlay stacked its twelve lines on a
// hard-coded 22-unit pitch starting at a hard-coded y = 45, so the 18 pt "Surrender" line and
// the 16 pt "$" line below it collided, the stack started below the panel's own top, and the
// panel's width was another literal. A line box is not a number -- it is the font's own
// measured extent (ascent + descent at the drawn size), which is the basis the operator
// adopted for D8a-2 = (a). Everything below is SFML-free on that basis: the CALLER measures
// the box with the real font (tests/test_hud_layout.cpp:20-29 is the precedent) and passes
// the number in, so this header stays headless-testable and no site re-derives the pitch.

// The gap between two adjacent line boxes. Named so the pitch is a function of the measured
// box rather than a literal someone typed.
inline constexpr float kAnalysisLineGap = 4.f;

// The panel's inner padding: the drawn text starts at panelX + this, so the content width is
// the panel width minus twice it.
inline constexpr float kAnalysisInnerPadding = 10.f;

// The one-line gap that opens a section (the Basic Strategy block, D7c-2 = (a): its own
// header and a gap, never a divider).
inline constexpr float kAnalysisSectionGap = 1.f;

// The widest string the panel ever draws, measured with the real font at its drawn size by
// tests/test_replay_layout.cpp ("Actual: Surrender (deviation)" at 14 pt = 177 units).
// Pinned by that test, so a longer string makes the test red rather than the panel clip.
inline constexpr float kAnalysisWidestStringWidth = 177.f;

// The line pitch for a MEASURED line box: the box plus the gap. Never a literal -- the pitch
// is a function of what the font actually occupies.
inline float analysisLinePitch(float measuredLineHeight)
{
    return measuredLineHeight + kAnalysisLineGap;
}

// The panel width that fits the widest MEASURED string: the string plus twice the inner
// padding. The caller clamps this so the panel's right edge stays anchored at world x 1580.
inline float analysisPanelWidth(float widestMeasuredString)
{
    return widestMeasuredString + 2.f * kAnalysisInnerPadding;
}

// One panel line as the caller describes it: its name, the MEASURED height of its text box
// (ascent + descent at that line's drawn size), and whether it opens a section.
struct AnalysisLineSpec
{
    std::string key;              // the name the layout dump and the on-screen check resolve
    float measuredLineHeight;     // the real font's box for this line, in world units
    bool startsSection;           // true for a block header (Basic Strategy): gap above, no divider
};

// One panel line's drawn box: where it lands and how tall its measured text box is.
struct AnalysisLineBox
{
    std::string key;
    float top;                    // world y of the box's top edge
    float height;                 // the measured box height, so the gap band is between boxes
    bool startsSection;
};

// The panel's ordered line boxes. This is the FIRST measured-text line-box table in this
// header -- D8a's TextOverlapGuard must reuse it, not re-derive it.
//
// The stack starts at the panel's OWN top (`panelTop`, the geometry's value) rather than at
// the literal 45 the overlay used, and every line after a section header gets one line of
// gap above it (kAnalysisSectionGap) with no divider drawn. `scrollOffset` is the panel
// scroll: lines above it are scrolled past, and `scrolledPastLines` counts them so
// truncation is never silent.
struct AnalysisStack
{
    std::vector<AnalysisLineBox> boxes;   // the ordered boxes, in panel order
    float contentHeight;                  // the whole stack's height at zero scroll
    int scrolledPastLines;                // lines the scroll moved above the panel top
    int visibleLines;                     // lines with any part of themselves inside the band
};

inline AnalysisStack analysisStack(const std::vector<AnalysisLineSpec> &lines, float panelTop,
                                   float panelH, int scrollOffset)
{
    AnalysisStack stack;
    stack.contentHeight = 0.f;
    stack.scrolledPastLines = 0;

    float cursor = panelTop;
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        const AnalysisLineSpec &spec = lines[i];
        // A section header opens with a one-line gap above it and NO divider (D7c-2 = (a)).
        // The gap is one line box of the PRECEDING line, so it scales with the font too.
        if (spec.startsSection && i > 0 && !stack.boxes.empty())
            cursor += kAnalysisSectionGap * stack.boxes.back().height;

        AnalysisLineBox box;
        box.key = spec.key;
        box.top = cursor;
        box.height = spec.measuredLineHeight;
        box.startsSection = spec.startsSection;
        stack.boxes.push_back(box);

        // The stepped cursor the table draws from: one index, no second counter.
        cursor += analysisLinePitch(spec.measuredLineHeight);
    }

    // The stack's own height is the distance from its first top to the last box's bottom,
    // so the trailing pitch gap after the last line is not counted as content.
    if (!stack.boxes.empty())
        stack.contentHeight = stack.boxes.back().top + stack.boxes.back().height - panelTop;

    // The stack's own height is the distance from its first top to the last box's bottom,
    // so the trailing pitch gap after the last line is not counted as content.
    if (!stack.boxes.empty())
        stack.contentHeight = stack.boxes.back().top + stack.boxes.back().height - panelTop;

    // The panel scrolls by LINES, exactly as the history list scrolls by rows
    // (ReplayLayout::historyRowTop takes the row index and the scroll offset and shifts the
    // row UP by the rows above it). Here the shift is the accumulated pitch of the lines
    // above, so a measured pitch moves the whole stack coherently.
    const int total = static_cast<int>(stack.boxes.size());
    const int scrolled = scrollOffset > 0 ? (scrollOffset < total ? scrollOffset : total) : 0;
    if (scrolled > 0)
    {
        float shift = 0.f;
        for (int i = 0; i < scrolled; ++i)
            shift += analysisLinePitch(lines[static_cast<std::size_t>(i)].measuredLineHeight);
        for (AnalysisLineBox &box : stack.boxes)
            box.top -= shift;
    }

    // Counting what is past the top edge and what is inside the band HERE -- rather than
    // letting a caller guess -- is what makes silent truncation impossible: the layout dump
    // carries both numbers, so a screen that dropped a line says so (rule 7).
    stack.scrolledPastLines = 0;
    stack.visibleLines = 0;
    for (const AnalysisLineBox &box : stack.boxes)
    {
        if (box.top + box.height <= panelTop)
            ++stack.scrolledPastLines;
        if (box.top + box.height > panelTop && box.top < panelTop + panelH)
            ++stack.visibleLines;
    }
    return stack;
}

// The panel's clamp, in the shape of Replay::maxHistoryScrollOffset() (src/Replay.cpp:902-904:
// `entries - visibleRows`, floored at 0). The panel's content is a stack of measured line
// boxes rather than a list of rows, so "entries" is the stack's line count and "visibleRows"
// is how many of those boxes fit inside the panel band -- both read from the SAME stack the
// draw asks, so the clamp and the drawing cannot disagree about what is on screen. The
// stack's content height is carried alongside so the caller can see the same "content minus
// panel" quantity the history list sees.
inline int analysisMaxScrollOffset(const AnalysisStack &stack, float panelH)
{
    if (stack.boxes.empty())
        return 0;
    const int total = static_cast<int>(stack.boxes.size());
    // "entries - visibleRows", floored at 0 (Replay::maxHistoryScrollOffset, src/Replay.cpp:902-904).
    // "visible" is counted by walking the boxes' OWN heights down the band from its top --
    // measured boxes, never a row-height constant -- so the count does not depend on where
    // the stack currently sits: a scrolled stack clamps to the same number the unscrolled
    // one does, and a stale offset can never hide every line.
    int visible = 0;
    float used = 0.f;
    float previousHeight = 0.f;
    for (const AnalysisLineBox &box : stack.boxes)
    {
        float needed = box.height;
        if (used > 0.f)
            needed += kAnalysisLineGap;
        if (box.startsSection && previousHeight > 0.f)
            needed += kAnalysisSectionGap * previousHeight;
        if (used + needed > panelH)
            break;
        used += needed;
        previousHeight = box.height;
        ++visible;
    }
    const int maxOffset = total - visible;
    return maxOffset > 0 ? maxOffset : 0;
}

// The Replay geometry for a window of `winW`x`winH` pixels. The world is the view rect --
// kWorldWidth x kWorldHeight for EVERY positive size -- so the geometry is identical at 1600x900,
// 1280x800 and 900x560; the window only decides how that rect is letterboxed, which is resizeView's
// job. A non-positive size (a view that does not exist yet) falls back to the Constants default
// 1600x900 -- deliberately NOT window.getSize(), which would reintroduce the window-pixel basis.
inline constexpr float kWorldWidth = 1600.f;
inline constexpr float kWorldHeight = 900.f;

// Constants::WINDOW_WIDTH/WINDOW_HEIGHT restated so this header stays free of the Constants
// include (and of SFML). Keep in step with Constants.hpp.
inline constexpr float kFallbackWidth = 1600.f;
inline constexpr float kFallbackHeight = 900.f;

inline Geometry geometryFor(float winW, float winH)
{
    Geometry g{};
    // The caller passes whatever size it has on hand -- the view size, or (a caller bug) a window
    // size. Either way the basis is the fixed view rect: resizeView keeps Game::gameView at
    // Constants::WINDOW_WIDTH x Constants::WINDOW_HEIGHT and letterboxes it into the OS window, so
    // a window-sized argument is normalised here rather than propagated. A non-positive size (a
    // view that does not exist yet) falls back to the same Constants default -- deliberately NOT
    // window.getSize(), which would reintroduce the window-pixel basis the nine sites had.
    const bool hasSize = (winW > 0.0f && winH > 0.0f);
    g.worldW = hasSize ? kWorldWidth : kFallbackWidth;
    g.worldH = hasSize ? kWorldHeight : kFallbackHeight;

    g.tableW = g.worldW;
    g.tableH = g.worldH;

    g.sliderLeft = 60.f;
    g.sliderTop = g.worldH - 150.f;
    g.sliderW = g.worldW - 120.f;
    g.sliderH = 16.f;

    g.controlsTop = g.worldH - 60.f;
    g.barW = g.worldW - 120.f;
    g.legendRightX = g.worldW - 70.f;

    g.panelX = g.worldW - 280.f;
    // A5 (the "Layout overlap Replay" seam caught this): the panel band used to run worldH - 60 tall
    // from y = 10, i.e. to world y 850, so the analysis panel's background was painted ACROSS the round-
    // slider track (sliderTop 750) and the control bar (controlsTop 840) -- 370 units of empty panel over
    // live controls. drawAnalysisOverlay's own content ends near world y 480, so the band now stops at
    // world y 690 (panelTop 10 + panelH worldH - 220), clearing sliderTop and controlsTop with room to
    // spare while leaving 680 units of panel, which is ample for the overlay's lines.
    // panelTop is carried here rather than left as ReplayView's hard-coded 10.f so B2/A2, which draw
    // their panes into this band, read the same two values instead of new literals.
    g.panelTop = 10.f;
    g.panelH = g.worldH - 220.f;

    // D7c: the panel's WIDTH is the measured widest string plus twice the inner padding, but
    // never less than the band that reaches from panelX to world x 1580 -- the right edge is
    // ANCHORED there (check_replay_sizes.py R2 crops world x 1330-1570 and
    // tests/test_presentation_layout.cpp:401 builds the rect with the literal 260.f), so the
    // panel only grows when a measured string demands more than that band. Measured at this
    // round's start the widest string is 177 units, so analysisPanelWidth gives 197 and the
    // max below keeps the shipped 260 -- the panel did NOT grow, and the right edge did not
    // move. The 177 comes from tests/test_replay_layout.cpp measuring the real font.
    g.panelW = std::max(analysisPanelWidth(kAnalysisWidestStringWidth),
                        kWorldWidth - 20.f - g.panelX);

    g.tableCenterX = g.worldW / 2.f - 200.f;
    g.dealerY = 100.f;
    g.playerY = g.worldH - 300.f;

    g.summaryTop = g.worldH - 180.f;
    g.scrollTrackH = g.worldH - kRowTopStart;

    // --- B2c: the Decision Fork strip band, in world units (the A3 rule) -----------------
    // The strip is the two-line "what would have happened" readout plus the study label and
    // the drift caveat, drawn by ReplayView::drawForkStrip (the Replay PLAYING pane) and by
    // GameRenderer::drawReplayFork (the AppMode::ReplayFork pane) from the SAME ForkStrip
    // strings. The band deliberately sits ABOVE summaryTop so it cannot collide with any live
    // control: at world 900 the four lines land at stripTop 620, +24 = 644, +48 = 668, +72 =
    // 692, with a text bottom of ~708 -- clear of summaryTop 720, sliderTop 750 and controlsTop
    // 840 -- and stripRight (panelX - 20 = 1300) stays left of the analysis panel at 1320.
    // stripLeft shares the step-summary's x = 60 so the two readouts align.
    g.stripTop = g.worldH - 280.f;
    g.stripLeft = 60.f;
    g.stripLineH = 24.f;
    g.stripRight = g.panelX - 20.f;
    // The band's own height and the two operator-string rows, carried here so the two draw
    // sites and the test read ONE table rather than each recomputing stripTop + k * pitch.
    g.stripH = 4.f * g.stripLineH; // four rows: label, caveat, taken line, what-if line
    g.labelTop = g.stripTop;
    g.caveatTop = g.stripTop + g.stripLineH;

    g.visibleRows = visibleHistoryRows(static_cast<int>(g.worldH));
    return g;
}

// --- D7c: the panel's NAMED line table, font-free ------------------------------------
// The twelve lines drawAnalysisOverlay draws, keyed by the names the layout dump and the
// on-screen check resolve, with the size each is drawn at and whether it opens a section.
// This is the ONE table three readers share: the draw site (which measures the boxes with
// the live font and stacks them), the layout dump (which uses the pinned boxes below so
// --print-layout and the draw read one table), and the tests. The order here IS the draw
// order -- the stack's stepped cursor walks it, so a line added here moves on the screen.
struct AnalysisPanelLine
{
    std::string key;                    // the name the dump and the on-screen check resolve
    unsigned size;                      // the drawn character size
    bool startsSection;                 // opens a block: one-line gap above, no divider
};

inline const std::vector<AnalysisPanelLine>& analysisPanelLines()
{
    static const std::vector<AnalysisPanelLine> lines = {
        {"analysis_title", 16u, false},
        {"running_count", 14u, false},
        {"true_count", 14u, false},
        {"cards_remaining", 14u, false},
        {"basic_strategy_header", 14u, true},
        {"book_action", 18u, false},
        {"actual_action", 13u, false},
        {"kelly_title", 14u, false},
        {"kelly_bet", 16u, false},
        {"profit_title", 14u, false},
        {"shoe_profit", 14u, false},
        {"shoe_context", 12u, false},
    };
    return lines;
}

// The MEASURED box (ascent - descent) for a drawn size, pinned here so the header stays
// SFML-free and the dump can build the stack without a font. These are not typed guesses:
// they are what the real font -- assets/fonts/roboto/RobotoFlex-VariableFont.ttf, upm 2048,
// hhea 1900 / -500 -- reports through SFML's getAscent(size) - getDescent(size), measured
// at this round's start. tests/test_replay_layout.cpp ("the pinned reference table equals
// the live font measurements") asserts each one against the live font, so a font swap turns
// THAT test red rather than letting the panel silently overlap again.
inline float analysisMeasuredBox(unsigned size)
{
    switch (size)
    {
    case 12u: return 14.078125f;
    case 13u: return 15.234375f;
    case 14u: return 16.406250f;
    case 16u: return 18.750000f;
    case 18u: return 21.093750f;
    default: break;
    }
    // A size the panel never draws: the font's own box ratio (2400 / 2048 upm units per
    // em), which is what the five pinned values above are. The pinned cases come first
    // because FreeType rounds per size, so the ratio is a fallback, not a substitute.
    return static_cast<float>(size) * 1.171875f;
}

// The font-free stack the DUMP builds: analysisMeasuredBox mapped over the panel's line
// table. The draw site measures the same boxes with the live font instead -- the test above
// pins the two together -- so --print-layout and the screen describe one stack.
inline std::vector<AnalysisLineSpec> analysisReferenceSpecs()
{
    std::vector<AnalysisLineSpec> specs;
    for (const AnalysisPanelLine& line : analysisPanelLines())
        specs.push_back({line.key, analysisMeasuredBox(line.size), line.startsSection});
    return specs;
}

} // namespace ReplayLayout
