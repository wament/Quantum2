// Pure pixel-geometry helpers for the replay history list. Shared by Replay (hover hit-testing +
// scroll queries) and ReplayView (drawing)
// row can never drift out of sync with the rows that are hoverable/clickable. Header-only, no SFML
// runtime types -> fully headless-testable and usable behind the Graphics link without rendering.

#pragma once

namespace ReplayLayout {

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
};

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

} // namespace ReplayLayout
