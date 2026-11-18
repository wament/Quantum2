#include <catch2/catch_all.hpp>
#include "ReplayLayout.hpp"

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
