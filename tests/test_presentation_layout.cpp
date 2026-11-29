// Phase 0.4 vision-critical presentation seam: U1 (hover vs selection), U2 (pause panel), U3 (list reflow),
// U6 (card fan + hand-total pill) and U11 (one cursor coordinate basis).
//
// These assert on the SAME layout values GameRenderer consumes when it draws, so a drawn row can never drift
// from its hover target and no list can grow past its footer. Everything here is pure geometry: no window, no
// font, no render target -- the same headless contract as test_replay_layout.cpp / test_hud_layout.cpp.
//
// The invariant that ties it to the screen: for every supported world size, the row centre the renderer draws
// at is the row centre the hit-test resolves, and no drawn rect overlaps the footer/panel boundary.

#include <catch2/catch_all.hpp>

#include <string>
#include <vector>
#include <sstream>

// Include order matters: Game.hpp owns AppMode and includes GameRenderer.hpp from inside its own guard, so
// GameRenderer.hpp must not be the first of the pair to be included (the repo convention, see test_rendering.cpp).
#include "Constants.hpp"
#include "Game.hpp"
#include "GameRenderer.hpp"
#include "GameRules.hpp"
#include "PresentationLayout.hpp"
#include "ChartPrimitives.hpp"
#include "ReplayLayout.hpp"

// D2b — the Simulation Lab's results screen: the surface owns the row strings and the
// slot accessors, so the plot/label cases below can build the SAME strings the renderer
// draws and assert the layout model's bands against them.
#include "SimLabSurface.hpp"
#include "BetPolicy.hpp"
#include <iostream>

using Catch::Approx;
using namespace PresentationLayout;

namespace {

// The world sizes the game can end up in. gameView is a fixed 1600x900, but resizeView() letterboxes it, and
// the layout helpers are resolution-parameterised precisely so the invariant can be checked at a squashed world
// too -- that is the case that used to break (Achievements' footer at window-pixel h-28 vs rows at world 96..816).
std::vector<sf::Vector2f> worldSizes()
{
    return {
        sf::Vector2f(1600.f, 900.f),  // the default
        sf::Vector2f(1280.f, 800.f),
        sf::Vector2f(900.f, 560.f),   // the squashed case from the playtest
        sf::Vector2f(800.f, 1200.f),  // tall/narrow
    };
}

float cxOf(const sf::Vector2f& ws) { return ws.x / 2.f; }

// A centred text block, as every one of these screens places it.
sf::Rect<float> textRect(float cx, float cy, float w, float h)
{
    return sf::Rect<float>(sf::Vector2f(cx - w / 2.f, cy - h / 2.f), sf::Vector2f(w, h));
}

// The footer hint strip: a full-width band starting at its own y and 16px tall.
sf::Rect<float> footerRect(float worldW, float footerY)
{
    return sf::Rect<float>(sf::Vector2f(0.f, footerY), sf::Vector2f(worldW, 16.f));
}

} // namespace

// ---------------------------------------------------------------------------
// U1 -- hover and selection must be visually distinct
// ---------------------------------------------------------------------------

TEST_CASE("U1: hover is not the same visual state as selection", "[U1][menu][hover]")
{
    // The defect: drawMenuItem used `if (hovered || selected)` -> both gold, hover only added Bold, so two rows
    // looked selected at once and Enter was ambiguous about what a click would do.
    REQUIRE(menuRowVisualFor(true, false) == MenuRowVisual::Hovered);
    REQUIRE(menuRowVisualFor(false, true) == MenuRowVisual::Selected);
    REQUIRE(menuRowVisualFor(false, false) == MenuRowVisual::Normal);

    // Gold is reserved for selection: hovering must NOT resolve to the selected state.
    REQUIRE(menuRowVisualFor(true, false) != MenuRowVisual::Selected);

    // Selection wins the tie (cursor over the keyboard-selected row -> it is the selected row).
    REQUIRE(menuRowVisualFor(true, true) == MenuRowVisual::Selected);

    // Hover carries its own affordances: a background pill and a leading marker.
    const sf::Rect<float> pill = menuRowPill(800.f, 300.f, 160.f, 24.f);
    REQUIRE(pill.size.x > 160.f);
    REQUIRE(pill.size.y > 24.f);
    REQUIRE(rectInside(textRect(800.f, 300.f, 160.f, 24.f), pill));
    REQUIRE(std::string(menuHoverMarker()).size() >= 1u);
}

// ---------------------------------------------------------------------------
// U2 -- the pause menu needs a panel that contains its rows
// ---------------------------------------------------------------------------

TEST_CASE("U2: pause panel contains every pause row, the title and the hint", "[U2][pause][panel]")
{
    const int rows = static_cast<int>(pauseMenuItems().size());
    REQUIRE(rows == 3);  // Resume / Restart / Quit to Menu

    for (const sf::Vector2f& ws : worldSizes())
    {
        const PausePanelLayout L = pausePanelLayout(ws.x, ws.y, rows);
        const float cx = cxOf(ws);

        // The panel must be on screen.
        REQUIRE(L.panel.position.x >= 0.f);
        REQUIRE(L.panel.position.y >= 0.f);
        REQUIRE(L.panel.position.x + L.panel.size.x <= ws.x);
        REQUIRE(L.panel.position.y + L.panel.size.y <= ws.y);

        // Title, every row and the instruction line sit inside the panel -- this is the "Quit to Menu collides
        // with the seat-name labels" fix: the rows now sit on an opaque panel, not on the felt.
        REQUIRE(rectInside(textRect(cx, L.titleY, 200.f, 36.f), L.panel));
        REQUIRE(rectInside(textRect(cx, L.instrY, 320.f, L.instrHeight), L.panel));
        for (int i = 0; i < rows; ++i)
        {
            const float rowY = pauseRowYAt(ws.y, i);
            REQUIRE(rectInside(rowRect(cx, rowY, 240.f, L.rowHalfHeight), L.panel));
        }

        // Rows are strictly ordered top to bottom.
        for (int i = 1; i < rows; ++i)
            REQUIRE(pauseRowYAt(ws.y, i) > pauseRowYAt(ws.y, i - 1));
    }
}

// ---------------------------------------------------------------------------
// U3 -- Achievements and Game Rules reflow
// ---------------------------------------------------------------------------

TEST_CASE("U3: achievements list never overlaps its footer, at any world size", "[U3][reflow][overlap]")
{
    const int rows = 12;  // Achievement::Id has 12 entries

    for (const sf::Vector2f& ws : worldSizes())
    {
        const ListLayout L = achievementListLayout(ws.x, ws.y, rows);
        const float cx = cxOf(ws);

        // The regression: 12 rows of 60px from y=96 ran to 816 while the footer sat at h-28 = 532 at 900x560.
        REQUIRE(L.footerY <= ws.y);
        REQUIRE(L.startRowY > L.titleY);
        REQUIRE(L.rowHeight >= 26.f);

        // No row the renderer is allowed to draw may touch the footer strip.
        const sf::Rect<float> footer = footerRect(ws.x, L.footerY);
        for (int i = 0; i < L.visibleRows; ++i)
        {
            const sf::Rect<float> row =
                rowRect(cx, L.startRowY + static_cast<float>(i) * L.rowHeight, 600.f, L.rowHeight / 2.f);
            REQUIRE_FALSE(rectsOverlap(row, footer));
        }

        // The list stays usable: at the real world size all 12 achievements are visible.
        if (ws.x == 1600.f && ws.y == 900.f)
            REQUIRE(L.visibleRows >= rows);
    }
}

TEST_CASE("U3: game rules rows never overlap the instruction line, at any world size", "[U3][reflow][overlap]")
{
    const int rows = static_cast<int>(gameRuleRows().size());
    REQUIRE(rows == 7);

    for (const sf::Vector2f& ws : worldSizes())
    {
        const ListLayout L = gameRulesLayout(ws.x, ws.y, rows);
        const float cx = cxOf(ws);

        // The regression: rows ran to 444 while the instruction line sat at h*0.78 = 436.8 at 900x560.
        REQUIRE(L.footerY <= ws.y);
        REQUIRE(L.startRowY > L.titleY + 36.f);
        REQUIRE(L.rowHeight >= 22.f);

        // A 24pt rule line is ~30px tall, so its band is +/-15 around the row centre.
        const sf::Rect<float> instr = rowRect(cx, L.footerY, 420.f, 8.f);
        for (int i = 0; i < L.visibleRows; ++i)
        {
            const sf::Rect<float> row =
                rowRect(cx, L.startRowY + static_cast<float>(i) * L.rowHeight, 840.f, 15.f);
            REQUIRE_FALSE(rectsOverlap(row, instr));
        }
    }
}

// ---------------------------------------------------------------------------
// U6 -- card fan step and hand-total pill
// ---------------------------------------------------------------------------

TEST_CASE("U6: card fan shows more than a sliver of each card", "[U6][cards][fan]")
{
    // It used to be 16px on a 64px card: a third card showed a quarter of itself.
    REQUIRE(kCardFanStep > 16.f);
    REQUIRE(kCardFanStep >= static_cast<float>(Constants::CARD_WIDTH) / 2.f);

    // Fan width grows by exactly one step per card; a 1-card fan is one card wide.
    REQUIRE(cardFanWidth(0) == 0.f);
    REQUIRE(cardFanWidth(1) == Approx(static_cast<float>(Constants::CARD_WIDTH)));
    REQUIRE(cardFanWidth(3) - cardFanWidth(2) == Approx(kCardFanStep));

    // The centring shift lands the fan's centre on the anchor's centre.
    for (int n = 1; n <= 8; ++n)
    {
        const float anchor = 800.f;
        const float left = anchor + cardFanCenterShift(n);
        const float fanCentre = left + cardFanWidth(n) / 2.f;
        const float anchorCentre = anchor + static_cast<float>(Constants::CARD_WIDTH) / 2.f;
        REQUIRE(fanCentre == Approx(anchorCentre));
    }
}

TEST_CASE("U6: hand total gets a dark pill that fully backs the number", "[U6][cards][total]")
{
    const sf::Rect<float> pill = totalPillRect(500.f, 300.f, 22.f, 18.f);
    REQUIRE(rectInside(textRect(500.f, 300.f, 22.f, 18.f), pill));
    REQUIRE(pill.size.x > 22.f);
    REQUIRE(pill.size.y > 18.f);
}


// ---------------------------------------------------------------------------
// U11 -- one coordinate basis for every menu hit-test
// ---------------------------------------------------------------------------

TEST_CASE("U11: every menu hit-test resolves the row the renderer draws, at every world size",
          "[U11][menu][hover][resize]")
{
    GameRenderer renderer;

    for (const sf::Vector2f& ws : worldSizes())
    {
        const float cx = cxOf(ws);

        // Main menu: the drawn row centre must be the hovered index.
        for (int i = 0; i < static_cast<int>(mainMenuItems().size()); ++i)
        {
            const float y = renderer.mainMenuRowYForTest(i, ws);
            REQUIRE(y >= 0.f);
            REQUIRE(renderer.hoveredMainRowAt(sf::Vector2f(cx, y), ws) == i);
        }

        // Pause menu. This is the one that used raw sf::Mouse::getPosition (window pixels) against a
        // world-space pauseRowY, so it drifted the moment the window was resized.
        for (int i = 0; i < static_cast<int>(pauseMenuItems().size()); ++i)
        {
            const float y = renderer.pauseMenuRowYForTest(i, ws);
            REQUIRE(renderer.hoveredPauseRowAt(sf::Vector2f(cx, y), ws) == i);
        }

        // Game rules rows.
        for (int i = 0; i < static_cast<int>(gameRuleRows().size()); ++i)
        {
            const float y = renderer.gameRulesRowYForTest(i, ws);
            REQUIRE(renderer.hoveredRulesRowAt(sf::Vector2f(cx, y), ws) == i);
        }

        // A cursor well outside every band resolves to nothing rather than to a stale row.
        REQUIRE(renderer.hoveredMainRowAt(sf::Vector2f(cx, ws.y - 2.f), ws) == -1);
        REQUIRE(renderer.hoveredPauseRowAt(sf::Vector2f(4.f, ws.y / 2.f), ws) == -1);
        REQUIRE(renderer.hoveredRulesRowAt(sf::Vector2f(cx, 2.f), ws) == -1);
    }
}

TEST_CASE("U11: the main menu reflows so its last row and its hint stay on screen", "[U11][U3][menu][reflow]")
{
    GameRenderer renderer;
    const int last = static_cast<int>(mainMenuItems().size()) - 1;

    for (const sf::Vector2f& ws : worldSizes())
    {
        const float lastRowY = renderer.mainMenuRowYForTest(last, ws);
        REQUIRE(lastRowY >= 0.f);
        REQUIRE(lastRowY + 20.f <= ws.y);
        REQUIRE(mainMenuHintYAt(ws.y) > lastRowY);
        REQUIRE(mainMenuHintYAt(ws.y) + 16.f <= ws.y);
    }
}

TEST_CASE("U11: the renderer's layout accessors return the same values as the pure helpers",
          "[U11][layout][single-source]")
{
    GameRenderer renderer;
    const sf::Vector2f ws(900.f, 560.f);

    // One source of truth: the renderer must not keep its own copy of the geometry it draws with.
    REQUIRE(renderer.cardFanStepForTest() == kCardFanStep);
    REQUIRE(renderer.cardFanWidthForTest(5) == cardFanWidth(5));
    REQUIRE(renderer.menuRowVisualForTest(true, false) == menuRowVisualFor(true, false));
    REQUIRE(renderer.menuRowVisualForTest(true, true) == menuRowVisualFor(true, true));

    const ListLayout ach = renderer.achievementListLayoutForTest(12, ws);
    const ListLayout achRef = achievementListLayout(ws.x, ws.y, 12);
    REQUIRE(ach.rowHeight == Approx(achRef.rowHeight));
    REQUIRE(ach.visibleRows == achRef.visibleRows);
    REQUIRE(ach.footerY == Approx(achRef.footerY));

    const ListLayout rules = renderer.gameRulesLayoutForTest(7, ws);
    const ListLayout rulesRef = gameRulesLayout(ws.x, ws.y, 7);
    REQUIRE(rules.rowHeight == Approx(rulesRef.rowHeight));
    REQUIRE(rules.visibleRows == rulesRef.visibleRows);

    const PausePanelLayout pp = renderer.pausePanelLayoutForTest(ws);
    const PausePanelLayout ppRef = pausePanelLayout(ws.x, ws.y, 3);
    REQUIRE(pp.panel.size.x == Approx(ppRef.panel.size.x));
    REQUIRE(pp.panel.position.y == Approx(ppRef.panel.position.y));
    REQUIRE(pp.instrY == Approx(ppRef.instrY));
}

// ---------------------------------------------------------------------------
// U13 -- text that reaches sf::Text must be ASCII (found while verifying U1 on screen)
// ---------------------------------------------------------------------------

TEST_CASE("U13: every hint string that reaches sf::Text is ASCII-only", "[presentation][U13][text]")
{
    // sf::String(const std::string&) is documented as an ANSI string converted through std::locale (SFML 3,
    // include/SFML/System/String.hpp:173). A UTF-8 literal in the source therefore decodes to SEVERAL code
    // points, and the 0x80-range byte in the middle has no glyph -- the tofu boxes seen on screen. The shipped
    // UI font additionally has no U+2191/U+2193 at all (fontTools: assets/fonts/noto/NotoSans-Regular.ttf).
    // Both facts make ASCII the correct form for these lines; a non-ASCII label must be built as
    // sf::String(U"...")/std::u32string instead, never as a UTF-8 const char*.
    Game game(true); // headless: the hint helpers are pure

    REQUIRE(isSfmlSafeAscii(game.bettingControlsHint()));
    REQUIRE(isSfmlSafeAscii(game.sideBetControlsHint()));
    REQUIRE(isSfmlSafeAscii(nameEntryHintText(Constants::MAX_PLAYER_NAME_LENGTH)));
    REQUIRE(isSfmlSafeAscii(menuHoverMarker()));

    // Pin the replacements so the fix cannot silently regress to the mojibake originals.
    REQUIRE(game.bettingControlsHint().find("Up Increase Bet") != std::string::npos);
    REQUIRE(game.bettingControlsHint().find("Down Decrease Bet") != std::string::npos);
    REQUIRE(game.bettingControlsHint().find("\xE2\x86\x91") == std::string::npos); // no UTF-8 up arrow
    REQUIRE(game.bettingControlsHint().find("\xE2\x86\x93") == std::string::npos); // no UTF-8 down arrow
    REQUIRE(nameEntryHintText(3).find("3 left") != std::string::npos);
    REQUIRE(nameEntryHintText(3).find("\xE2\x80\xA2") == std::string::npos); // no UTF-2022 bullet
}

// ---------------------------------------------------------------------------
// A5 Seam 1 -- per-screen layout-overlap assertions ("Layout overlap <screen>")
//
// The class 0.4's testing strategy named and never built: for every screen the slate touches, assert
// that no two rects the renderer is actually allowed to DRAW overlap, at the default world AND at the
// squashed one. This is the generalisation of U3 -- U3 was one screen (Achievements) where a fixed
// pitch overran a footer; this is the same predicate applied to every screen, so the next screen that
// grows cannot ship without it.
//
// Two rules these cases inherit, and both are load-bearing:
//   * Assert on DRAWN rects, never on hover bands. The hover bands overlap BY DESIGN -- hoveredMainRowAt
//     uses a 30-unit band on a 40-unit pitch and hoveredDailyHistoryRowAt a 44-unit band on a 30.8-unit
//     pitch, and hitTestRowBand resolves the ambiguity by nearest centre. A seam that asserted on bands
//     would report false positives on the menu forever.
//   * World units only. HUD and Replay lay out in the FIXED 1600x900 world (ReplayLayout::geometryFor
//     normalises any positive size to it; src/HUD.cpp authors from Constants::WINDOW_*), so their rects
//     are size-independent BY CONSTRUCTION -- for those two, the 900x560 pass proves the invariance, not
//     a reflow. Menu / Daily / Progress ARE resolution-parameterised, so 900x560 is a genuine reflow
//     there and is the case that used to break.
// ---------------------------------------------------------------------------

// A row's drawn rect for the Menu / Daily cases: the same shape rowRect() already gives, kept local so
// the cases read as "the rect the renderer draws at this y".
static sf::Rect<float> drawnRow(float cx, float centreY, float width, float halfHeight)
{
    return rowRect(cx, centreY, width, halfHeight);
}

// Pairwise-disjoint helper: no two rects on the list may overlap.
static void requirePairwiseDisjoint(const std::vector<sf::Rect<float>>& rects)
{
    for (std::size_t i = 0; i < rects.size(); ++i)
        for (std::size_t j = i + 1; j < rects.size(); ++j)
            REQUIRE_FALSE(rectsOverlap(rects[i], rects[j]));
}

TEST_CASE("Layout overlap Replay", "[layout][overlap][A5]")
{
    // The five bands ReplayView draws on the Review-History screen, read off the SAME geometryFor the
    // seven draws read: src/ReplayView.cpp:294-296 (the analysis panel background), :485-490 (the round-
    // slider track), :559-564 (the control bar), :125-137 (the list's scroll track) and the row band
    // :105-116 draws its selection highlight into.
    //
    // RED TODAY, and the reason is a real defect: geometryFor sets panelH = worldH - 60 = 840 and the
    // panel is drawn from y = 10, so its band runs to world y 850 -- it crosses the slider track (y 750-
    // 766) and the control bar (y 840). The panel's own content ends near world y 480, so the band was
    // 370 units of empty background painted over the controls. A5 fixes it in the header (panelTop +
    // panelH = worldH - 220); the drawn rect follows because ReplayView reads g.panelH.
    //
    // The two sizes below are the two the acceptance layer names. Replay is size-independent by
    // construction -- geometryFor normalises any positive size to the fixed 1600x900 world -- so the
    // 900x560 pass proves that invariance holds, which is exactly what U14 was about (the same screen
    // drawing at three places at three window sizes).
    const std::vector<sf::Vector2f> sizes = {sf::Vector2f(1600.f, 900.f), sf::Vector2f(900.f, 560.f)};

    for (const sf::Vector2f& ws : sizes)
    {
        const ReplayLayout::Geometry g = ReplayLayout::geometryFor(ws.x, ws.y);

        // The panel band exactly as drawAnalysisOverlay draws it: the position is hard-coded y = 10 in
        // ReplayView today, which is why geometryFor now carries panelTop.
        const sf::Rect<float> panel(sf::Vector2f(g.panelX, g.panelTop), sf::Vector2f(260.f, g.panelH));
        const sf::Rect<float> slider(sf::Vector2f(g.sliderLeft, g.sliderTop), sf::Vector2f(g.sliderW, g.sliderH));
        const sf::Rect<float> controls(sf::Vector2f(60.f, g.controlsTop), sf::Vector2f(g.barW, 30.f));

        // The list's scroll track sits just right of the selectable row band (kListRightX + 8, the
        // drawn trackX), and the row band is the selectable band itself. Neither may touch the panel,
        // the slider or the control bar.
        const sf::Rect<float> scrollTrack(sf::Vector2f(ReplayLayout::kListRightX + 8.f, ReplayLayout::kRowTopStart),
                                         sf::Vector2f(10.f, g.scrollTrackH));
        const sf::Rect<float> rowBand(sf::Vector2f(ReplayLayout::kListLeftX, ReplayLayout::kRowTopStart),
                                      sf::Vector2f(ReplayLayout::kListRightX - ReplayLayout::kListLeftX, g.scrollTrackH));

        // The five rects, and the pairs that are NOT asserted: the list column (rowBand) and the
        // scroll track legitimately contain the slider band and the control bar -- the scrollbar is
        // drawn behind the round-slider track (src/ReplayView.cpp:123-137 runs before :479-494) and the
        // control bar sits under the rows (:556-564) -- so those pairs overlap by construction and are
        // excluded, with the reason stated here rather than hidden. What must hold, and what the A5
        // defect breaks, is that the analysis panel touches none of the four.
        // Containment is asserted against the geometry's OWN world (g.worldW x g.worldH), not against the
        // size that was passed in: geometryFor normalises any positive size to the fixed 1600x900 view
        // rect, so at 900x560 the world is still 1600x900 and resizeView letterboxes it. Asserting
        // containment against 900x560 would be the window-pixel mistake U14 was about.
        const sf::Rect<float> world(sf::Vector2f(0.f, 0.f), sf::Vector2f(g.worldW, g.worldH));
        const std::vector<sf::Rect<float>> drawn = {panel, slider, controls, scrollTrack, rowBand};
        for (const sf::Rect<float>& r : drawn)
            REQUIRE(rectInside(r, world));

        const std::vector<sf::Rect<float>> panelMustClear = {slider, controls, scrollTrack, rowBand};
        for (const sf::Rect<float>& other : panelMustClear)
            REQUIRE_FALSE(rectsOverlap(panel, other));

        // The control bar and the round-slider track are two bands of one control cluster: they may not
        // merge into one another at any size.
        REQUIRE_FALSE(rectsOverlap(slider, controls));
    }
}

TEST_CASE("Layout overlap Menu", "[layout][overlap][A5]")
{
    // The main menu's drawn rows. mainMenuRowYAt() scales the authored 900-height table by worldH/900,
    // so this screen IS resolution-parameterised and 900x560 is a genuine reflow: the 40-unit design
    // pitch becomes 24.9, and a 24-unit row band clears it by 0.9 units. That thin margin is the point
    // of the case -- the menu grows downward (LoadShoeCode was appended), so a row that grew taller or a
    // hint line that moved up would collide at the squashed size and not at the default one.
    //
    // The hover bands are NOT asserted: hoveredMainRowAt uses a 30-unit half-height on a 40-unit design
    // pitch, so adjacent hover bands overlap by design and hitTestRowBand resolves it by nearest centre.
    const std::vector<sf::Vector2f> sizes = {sf::Vector2f(1600.f, 900.f), sf::Vector2f(900.f, 560.f)};

    for (const sf::Vector2f& ws : sizes)
    {
        const float cx = cxOf(ws);
        const int count = static_cast<int>(mainMenuItems().size());

        std::vector<sf::Rect<float>> rows;
        rows.reserve(static_cast<std::size_t>(count));
        for (int i = 0; i < count; ++i)
            rows.push_back(drawnRow(cx, mainMenuRowYAt(i, ws.y), 500.f, 12.f));

        requirePairwiseDisjoint(rows);

        // The whole set lies inside the world.
        const sf::Rect<float> world(sf::Vector2f(0.f, 0.f), ws);
        for (const sf::Rect<float>& row : rows)
            REQUIRE(rectInside(row, world));

        // The last row clears the hint line below it -- U3's shape, asserted on the drawn rect rather
        // than on the hover band.
        const sf::Rect<float> hint = rowRect(cx, mainMenuHintYAt(ws.y), 500.f, 8.f);
        REQUIRE_FALSE(rectsOverlap(rows.back(), hint));
        REQUIRE(rectInside(rows.back(), world));
    }
}

TEST_CASE("Layout overlap Daily", "[layout][overlap][A5]")
{
    // The Daily's two screens: the summary menu (four options at fixed fractions of the world height) and
    // the past-dailies window (kDailyHistoryVisibleRows rows on a 0.055 pitch). Both ARE resolution-
    // parameterised, so 900x560 is a real reflow -- the summary pitch drops to 39.2 units and the history
    // pitch to 30.8, which is exactly the case U3's fixed-pitch list used to overrun its footer in.
    //
    // The history hover bands are deliberately NOT asserted: hoveredDailyHistoryRowAt uses half-height 22
    // on that 30.8-unit pitch at 560, so adjacent bands overlap by design and hitTestRowBand picks the
    // nearest centre. Asserting on bands here would be a false positive on a correct screen.
    const std::vector<sf::Vector2f> sizes = {sf::Vector2f(1600.f, 900.f), sf::Vector2f(900.f, 560.f)};

    for (const sf::Vector2f& ws : sizes)
    {
        const float cx = cxOf(ws);
        const sf::Rect<float> world(sf::Vector2f(0.f, 0.f), ws);

        // --- The summary menu: the four options, at the y the renderer draws them at ---
        const int summaryCount = static_cast<int>(dailySummaryRows().size());
        REQUIRE(summaryCount == 4);
        std::vector<sf::Rect<float>> summary;
        for (int i = 0; i < summaryCount; ++i)
            summary.push_back(drawnRow(cx, dailySummaryRowYAt(i, ws.y), 500.f, 12.f));
        requirePairwiseDisjoint(summary);
        for (const sf::Rect<float>& row : summary)
            REQUIRE(rectInside(row, world));

        // --- The past-dailies window ---
        std::vector<sf::Rect<float>> history;
        for (int i = 0; i < kDailyHistoryVisibleRows; ++i)
            history.push_back(drawnRow(cx, dailyHistoryRowYAt(i, ws.y), 700.f, 12.f));
        requirePairwiseDisjoint(history);
        for (const sf::Rect<float>& row : history)
            REQUIRE(rectInside(row, world));

        // The last visible row clears the hint band the renderer draws at 0.88 * worldH -- the same
        // promise the list's pitch was derived against (0.30 + 0.055*9 = 0.795).
        const sf::Rect<float> hint = rowRect(cx, 0.88f * ws.y, 700.f, 8.f);
        REQUIRE_FALSE(rectsOverlap(history.back(), hint));
    }
}

TEST_CASE("Layout overlap Progress", "[layout][overlap][A5]")
{
    // The Progress tab's two stacked charts. The fractions below are LITERALS mirroring the two calls in
    // src/StatsDashboard.cpp -- the dashboard does not expose them, so the duplication is deliberate and
    // is this case's contract: if the dashboard's fractions move, this case must move with it. Extracting
    // a StatsLayout header is the cheap follow-up (rule 7) and is deliberately not built in A5.
    const std::vector<sf::Vector2f> sizes = {sf::Vector2f(1600.f, 900.f), sf::Vector2f(900.f, 560.f)};

    for (const sf::Vector2f& ws : sizes)
    {
        const chart::Frame top = chart::frame(ws, 0.12f, 0.88f, 0.28f, 0.55f);
        const chart::Frame bottom = chart::frame(ws, 0.12f, 0.88f, 0.66f, 0.90f);

        const sf::Rect<float> topRect(sf::Vector2f(top.left, top.top),
                                      sf::Vector2f(top.right - top.left, top.bottom - top.top));
        const sf::Rect<float> bottomRect(sf::Vector2f(bottom.left, bottom.top),
                                         sf::Vector2f(bottom.right - bottom.left, bottom.bottom - bottom.top));

        REQUIRE_FALSE(rectsOverlap(topRect, bottomRect));

        const sf::Rect<float> world(sf::Vector2f(0.f, 0.f), ws);
        REQUIRE(rectInside(topRect, world));
        REQUIRE(rectInside(bottomRect, world));

        // The title strip each chart draws at frame.top - 26 must be on screen, not clipped off the top.
        REQUIRE(top.top - 26.f >= 0.f);
        REQUIRE(bottom.top - 26.f >= 0.f);

        // The hint line the tab draws at worldH - 24 must clear the lower frame.
        REQUIRE(ws.y - 24.f >= bottomRect.position.y + bottomRect.size.y);
    }
}

// ---------------------------------------------------------------------------
// D2b — the Lab's results screen: the plot gets a NAMED minimum height instead of
// the row block's leftover, and the 12 result rows are laid out in TWO COLUMNS
// whose pitch is derived from each row's measured line box rather than floored at
// a constant. Both halves are asserted on the PURE layout: no window, no font, no
// render target.
// ---------------------------------------------------------------------------

// The three sizes the operator's complaint names: the default, an intermediate and
// the squashed one. Legibility is asserted at the two small ones, not at 1600x900.
static std::vector<sf::Vector2f> labWorldSizes()
{
    return {
        sf::Vector2f(1600.f, 900.f),
        sf::Vector2f(1280.f, 720.f),
        sf::Vector2f(1024.f, 640.f),
    };
}

// The strings the results screen draws, built the way the draw site builds them.
static std::vector<std::string> labRowTexts()
{
    const simlab::RunSummary s = simlab::demoSummary(0xB4C5EEDULL, 100, BetPolicyId::Flat);
    std::vector<std::string> texts;
    for (const simlab::Row& row : simlab::resultRows(s))
        texts.push_back(row.label + "   " + row.value);
    return texts;
}

// The row keys in draw order, read from the surface rather than typed.
static std::vector<std::string> labRowKeys()
{
    const simlab::RunSummary s = simlab::demoSummary(0xB4C5EEDULL, 100, BetPolicyId::Flat);
    std::vector<std::string> keys;
    for (const simlab::Row& row : simlab::resultRows(s))
        keys.push_back(row.key);
    return keys;
}

TEST_CASE("SimLab:plot: the plot honours its minimum height at 1600x900, 1280x720 and 1024x640",
          "[SimLab][plot][D2b]")
{
    // THE NAMED RED TEST. Today the plot is the row block's LEFTOVER, so it lands on
    // the 24-unit floor at every size. Every size is measured and printed BEFORE any
    // assertion, so the red state names the numbers rather than the first one only.
    std::vector<std::string> lines;
    std::vector<float> fractions;
    for (const sf::Vector2f& ws : labWorldSizes())
    {
        const PresentationLayout::SimLabResultsLayout L =
            simLabResultsLayout(ws.x, ws.y, simlab::kResultRowCount);
        const float height = L.plotBottom - L.plotTop;
        const float hFrac = height / ws.y;
        fractions.push_back(hFrac);
        std::ostringstream out;
        out << "[SimLab:plot] " << int(ws.x) << "x" << int(ws.y)
            << " plot height (world units): " << height
            << "  fraction of world height: " << hFrac;
        lines.push_back(out.str());
    }
    for (const std::string& line : lines)
        std::cout << line << "\n";
    for (const float hFrac : fractions)
        REQUIRE(hFrac >= 0.30f);
}

TEST_CASE("SimLab:plot: the plot's height:width ratio clears the 1:6 floor at all three sizes",
          "[SimLab][plot][D2b]")
{
    std::vector<std::string> lines;
    std::vector<float> ratios;
    for (const sf::Vector2f& ws : labWorldSizes())
    {
        const PresentationLayout::SimLabResultsLayout L =
            simLabResultsLayout(ws.x, ws.y, simlab::kResultRowCount);
        const float width = ws.x * 0.80f;
        const float height = L.plotBottom - L.plotTop;
        const float ratio = height / width;
        ratios.push_back(ratio);
        std::ostringstream out;
        out << "[SimLab:plot] " << int(ws.x) << "x" << int(ws.y)
            << " height:width ratio: 1:" << (1.f / ratio);
        lines.push_back(out.str());
    }
    for (const std::string& line : lines)
        std::cout << line << "\n";
    for (const float ratio : ratios)
        REQUIRE(ratio >= 1.f / 6.f);
}

TEST_CASE("SimLab:plot: the 12 rows sit in two columns and adjacent rows in a column never touch",
          "[SimLab][plot][D2b]")
{
    const std::vector<std::string> texts = labRowTexts();
    REQUIRE(texts.size() == static_cast<std::size_t>(simlab::kResultRowCount));

    for (const sf::Vector2f& ws : labWorldSizes())
    {
        const PresentationLayout::SimLabResultsLayout L = simLabResultsLayout(ws.x, ws.y, texts);
        REQUIRE(L.columns == 2);
        REQUIRE(L.rowColumns.size() == texts.size());
        REQUIRE(L.rowTops.size() == texts.size());
        REQUIRE(L.rowHeights.size() == texts.size());

        // The column index is layout, never data: the keys and their order are the
        // surface's, and the surface's x seam resolves the model's column centre.
        const std::vector<std::string> keys = labRowKeys();
        REQUIRE(keys.size() == texts.size());
        for (std::size_t i = 0; i < texts.size(); ++i)
        {
            REQUIRE(L.rowCentresX.size() == texts.size());
            REQUIRE(simlab::slotXAt(keys[i], ws.x) >= 0.f);
            REQUIRE(simlab::slotXAt(keys[i], ws.x) == Approx(L.rowCentresX[i]).margin(0.01f));
        }

        for (std::size_t i = 0; i + 1 < texts.size(); ++i)
        {
            if (L.rowColumns[i] != L.rowColumns[i + 1])
                continue;
            const float ownBottom = L.rowTops[i] + L.rowHeights[i];
            const float nextTop = L.rowTops[i + 1];
            std::cout << "[SimLab:plot] " << int(ws.x) << "x" << int(ws.y)
                      << " column " << L.rowColumns[i] << " pair " << i << "/" << (i + 1)
                      << " own band [" << L.rowTops[i] << ", " << ownBottom << ")"
                      << " next band [" << nextTop << ", "
                      << L.rowTops[i + 1] + L.rowHeights[i + 1] << ")"
                      << " pitch " << (L.rowTops[i + 1] - L.rowTops[i]) << "\n";
            REQUIRE(ownBottom <= nextTop + 0.01f);
        }
    }
}

TEST_CASE("SimLab:plot: a long value in column 1 never runs under column 2's label",
          "[SimLab][plot][D2b]")
{
    const std::vector<std::string> texts = labRowTexts();

    for (const sf::Vector2f& ws : labWorldSizes())
    {
        const PresentationLayout::SimLabResultsLayout L = simLabResultsLayout(ws.x, ws.y, texts);
        REQUIRE(L.rowLefts.size() == texts.size());
        REQUIRE(L.rowRights.size() == texts.size());

        const float columnWidth = L.textWidth / static_cast<float>(L.columns);
        float widest = 0.f;
        for (std::size_t i = 0; i < texts.size(); ++i)
            widest = std::max(widest, L.rowRights[i] - L.rowLefts[i]);
        std::cout << "[SimLab:plot] " << int(ws.x) << "x" << int(ws.y)
                  << " column width: " << columnWidth
                  << "  widest measured row: " << widest << "\n";

        for (std::size_t i = 0; i < texts.size(); ++i)
            for (std::size_t j = 0; j < texts.size(); ++j)
            {
                if (L.rowColumns[i] == L.rowColumns[j])
                    continue;
                const float iBottom = L.rowTops[i] + L.rowHeights[i];
                const float jBottom = L.rowTops[j] + L.rowHeights[j];
                if (!(L.rowTops[i] < jBottom && L.rowTops[j] < iBottom))
                    continue;
                std::cout << "[SimLab:plot] " << int(ws.x) << "x" << int(ws.y)
                          << " cross-column pair " << i << "/" << j
                          << " x bands [" << L.rowLefts[i] << ", " << L.rowRights[i] << ")"
                          << " and [" << L.rowLefts[j] << ", " << L.rowRights[j] << ")\n";
                const bool disjoint = (L.rowRights[i] <= L.rowLefts[j]) ||
                                     (L.rowRights[j] <= L.rowLefts[i]);
                REQUIRE(disjoint);
            }
    }
}

TEST_CASE("SimLab:plot: the Lab's 12 rows fit at all three sizes and the layout reports what cannot fit",
          "[SimLab][plot][D2b]")
{
    const std::vector<std::string> texts = labRowTexts();

    for (const sf::Vector2f& ws : labWorldSizes())
    {
        const PresentationLayout::SimLabResultsLayout L = simLabResultsLayout(ws.x, ws.y, texts);
        std::cout << "[SimLab:plot] " << int(ws.x) << "x" << int(ws.y)
                  << " visibleRows: " << L.visibleRows
                  << " fits: " << (L.fits ? "yes" : "no")
                  << " firstOverflowingRow: " << L.firstOverflowingRow
                  << " plot minimum (world units): " << (L.plotBottom - L.plotTop)
                  << " pitch: " << L.rowPitch << "\n";
        std::cout << "[SimLab:plot] " << int(ws.x) << "x" << int(ws.y)
                  << " honoured plot minimum fraction: " << L.plotMinHeightFrac << "\n";
        REQUIRE(L.fits);
        REQUIRE(L.visibleRows >= 6);
        REQUIRE(L.firstOverflowingRow == -1);
    }
}
