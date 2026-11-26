#include <catch2/catch_all.hpp>

#include "Game.hpp"

// Include order matters (the repo convention, see test_presentation_layout.cpp): Game.hpp owns AppMode and
// includes GameRenderer.hpp from inside its own guard, so GameRenderer.hpp must not be the first of the pair.
#include "GameRenderer.hpp"
#include "GameRules.hpp"
#include "PresentationLayout.hpp"

#include <vector>

using Catch::Approx;
using namespace PresentationLayout;

namespace {

// C2c -- the two world sizes the operator's complaint is checked at. 1600x900 is deliberately NOT one of
// them: it is the size at which window pixels and world units coincide, so a defect hidden there is invisible.
std::vector<sf::Vector2f> centringSizes()
{
    return {sf::Vector2f(1280.f, 720.f), sf::Vector2f(1024.f, 640.f)};
}

// The instruction line the panel draws at its footer: "Up/Down: select   Left/Right: change   Esc: done"
// at 14 pt is 312.5 world units wide and is centred on worldW/2, so its band is 16 tall around footerY.
sf::Rect<float> instrBand(float worldW, float footerY)
{
    return sf::Rect<float>(sf::Vector2f(worldW / 2.f - 156.3f, footerY - 8.f), sf::Vector2f(312.5f, 16.f));
}

// The band a rules row draws into: the block's left edge, +/-15 around the row centre (a 24 pt line is ~30 tall).
sf::Rect<float> rowBand(const ListLayout &L, float rowY)
{
    return sf::Rect<float>(sf::Vector2f(L.leftX, rowY - 15.f), sf::Vector2f(L.blockWidth, 30.f));
}

// The two text columns inside a row: the marker column comes first, then the label column, then a gap,
// then the value column. A row whose label column overlapped its value column would print over itself.
sf::Rect<float> labelCol(const ListLayout &L, int rowCount)
{
    const float x = L.leftX + kRulesMarkerWidth;
    return sf::Rect<float>(sf::Vector2f(x, 0.f), sf::Vector2f(rulesLabelColumnWidth(rowCount), 1000.f));
}

sf::Rect<float> valueCol(const ListLayout &L, int rowCount)
{
    const float x = L.leftX + kRulesMarkerWidth + rulesLabelColumnWidth(rowCount) + kRulesLabelValueGap;
    return sf::Rect<float>(sf::Vector2f(x, 0.f), sf::Vector2f(rulesValueColumnWidth(rowCount), 1000.f));
}

} // namespace

TEST_CASE("Rules:centring: every rules row shares ONE left x at 1280x720", "[Rules][centring][layout]")
{
    const sf::Vector2f ws(1280.f, 720.f);
    const int n = static_cast<int>(gameRuleRows().size());
    REQUIRE(n == 7);

    const ListLayout L = gameRulesLayout(ws.x, ws.y, n);
    REQUIRE(L.blockWidth > 0.f);

    // One shared left x for every row: the text is left-aligned at one x, never centred per row.
    GameRenderer renderer;
    for (int i = 0; i < n; ++i)
    {
        const float x = renderer.gameRulesRowLeftXForTest(i, ws);
        REQUIRE(x >= 0.f);
        REQUIRE(x == Approx(L.leftX).margin(0.001f));
        if (i > 0)
            REQUIRE(x == Approx(renderer.gameRulesRowLeftXForTest(0, ws)).margin(0.001f));
    }

    // The renderer's layout accessor IS the pure helper's field -- no second copy of the maths at the draw site.
    REQUIRE(GameRenderer::gameRulesLayoutForTest(n, ws).leftX == Approx(L.leftX).margin(0.001f));
    REQUIRE(renderer.gameRulesRowLeftXForTest(3, ws) == Approx(L.leftX).margin(0.001f));
}

TEST_CASE("Rules:centring: the rules block's centre lands on worldW/2 at 1024x640", "[Rules][centring][layout]")
{
    for (const sf::Vector2f &ws : centringSizes())
    {
        const int n = static_cast<int>(gameRuleRows().size());
        const ListLayout L = gameRulesLayout(ws.x, ws.y, n);
        REQUIRE(L.blockWidth == Approx(rulesBlockWidth(n)).margin(0.001f));
        // Optical centring: the block's CENTRE is the world's centre, so leftX is derived from the block.
        REQUIRE(L.leftX + 0.5f * L.blockWidth == Approx(ws.x / 2.f).margin(0.5f));
    }
}

TEST_CASE("Rules:centring: the block's left edge is derived from the widest row, not a fixed offset",
          "[Rules][centring][layout]")
{
    const int n = static_cast<int>(gameRuleRows().size());

    // The block is the widest shipped row: marker + widest label + gap + widest value.
    REQUIRE(rulesBlockWidth(n) ==
            Approx(kRulesMarkerWidth + rulesLabelColumnWidth(n) + kRulesLabelValueGap +
                   rulesValueColumnWidth(n)).margin(0.001f));

    float firstLeftX = 0.f;
    for (const sf::Vector2f &ws : centringSizes())
    {
        const ListLayout L = gameRulesLayout(ws.x, ws.y, n);
        // A fixed pixel offset would make leftX identical at both sizes; a fixed fraction of worldW would
        // ignore the widest row. Neither is allowed: the centre must land on worldW/2 at BOTH sizes.
        REQUIRE(L.leftX + 0.5f * L.blockWidth == Approx(ws.x / 2.f).margin(0.5f));
        if (firstLeftX == 0.f)
            firstLeftX = L.leftX;
        else
            REQUIRE(L.leftX != Approx(firstLeftX).margin(1.f));
    }
}

TEST_CASE("Rules:centring: no rules row overlaps the instruction line, the footer, or the value column at 1280x720",
          "[Rules][centring][layout]")
{
    const sf::Vector2f ws(1280.f, 720.f);
    const int n = static_cast<int>(gameRuleRows().size());
    const ListLayout L = gameRulesLayout(ws.x, ws.y, n);
    const sf::Rect<float> world(sf::Vector2f(0.f, 0.f), ws);

    // The label column must end before the value column begins -- a row whose columns overlap prints over itself.
    REQUIRE_FALSE(rectsOverlap(labelCol(L, n), valueCol(L, n)));

    for (int i = 0; i < L.visibleRows; ++i)
    {
        const float rowY = L.startRowY + static_cast<float>(i) * L.rowHeight;
        const sf::Rect<float> band = rowBand(L, rowY);
        REQUIRE_FALSE(rectsOverlap(band, instrBand(ws.x, L.footerY)));
        REQUIRE(rectInside(band, world));
    }
    REQUIRE(L.leftX > 0.f);
    REQUIRE(L.leftX + L.blockWidth < ws.x);
}

TEST_CASE("Rules:centring: no rules row overlaps the instruction line, the footer, or the value column at 1024x640",
          "[Rules][centring][layout]")
{
    const sf::Vector2f ws(1024.f, 640.f);
    const int n = static_cast<int>(gameRuleRows().size());
    const ListLayout L = gameRulesLayout(ws.x, ws.y, n);
    const sf::Rect<float> world(sf::Vector2f(0.f, 0.f), ws);

    REQUIRE_FALSE(rectsOverlap(labelCol(L, n), valueCol(L, n)));

    for (int i = 0; i < L.visibleRows; ++i)
    {
        const float rowY = L.startRowY + static_cast<float>(i) * L.rowHeight;
        const sf::Rect<float> band = rowBand(L, rowY);
        REQUIRE_FALSE(rectsOverlap(band, instrBand(ws.x, L.footerY)));
        REQUIRE(rectInside(band, world));
    }
    REQUIRE(L.leftX > 0.f);
    REQUIRE(L.leftX + L.blockWidth < ws.x);
}

TEST_CASE("Rules:centring: the renderer draws from the same leftX the layout computes", "[Rules][centring][layout]")
{
    // The single-source pattern of test_leak_report.cpp:447 -- field by field, accessor == pure helper.
    for (const sf::Vector2f &ws : centringSizes())
    {
        const int n = static_cast<int>(gameRuleRows().size());
        const ListLayout pure = gameRulesLayout(ws.x, ws.y, n);
        const ListLayout drawn = GameRenderer::gameRulesLayoutForTest(n, ws);
        REQUIRE(drawn.leftX == Approx(pure.leftX).margin(0.001f));
        REQUIRE(drawn.blockWidth == Approx(pure.blockWidth).margin(0.001f));
        // The y axis is NOT this item: the rows must keep the y the dump and U3 already lock.
        REQUIRE(drawn.startRowY == Approx(pure.startRowY).margin(0.001f));
        REQUIRE(drawn.rowHeight == Approx(pure.rowHeight).margin(0.001f));
        REQUIRE(drawn.footerY == Approx(pure.footerY).margin(0.001f));
        REQUIRE(drawn.titleY == Approx(pure.titleY).margin(0.001f));
        REQUIRE(drawn.visibleRows == pure.visibleRows);
        REQUIRE(drawn.fits == pure.fits);

        GameRenderer renderer;
        for (int i = 0; i < n; ++i)
            REQUIRE(renderer.gameRulesRowLeftXForTest(i, ws) == Approx(pure.leftX).margin(0.001f));
    }
}

TEST_CASE("Rules:centring: the rules rows' hover band follows the block, not the world centre", "[Rules][centring][layout]")
{
    for (const sf::Vector2f &ws : centringSizes())
    {
        const int n = static_cast<int>(gameRuleRows().size());
        const ListLayout L = gameRulesLayout(ws.x, ws.y, n);
        const float blockCx = L.leftX + 0.5f * L.blockWidth;

        // Every row is still clickable, at the centre of the BLOCK -- not of the world.
        for (int i = 0; i < n; ++i)
        {
            GameRenderer renderer;
            const float rowY = renderer.gameRulesRowYForTest(i, ws);
            REQUIRE(renderer.hoveredRulesRowAt(sf::Vector2f(blockCx, rowY), ws) == i);
        }

        // The band moved with the block: a cursor 40 units LEFT of the block on the LAST row resolves to
        // nothing. With the old world-centred band (halfWidth 420) this point still hit row 6.
        GameRenderer renderer;
        const float lastY = renderer.gameRulesRowYForTest(n - 1, ws);
        REQUIRE(renderer.hoveredRulesRowAt(sf::Vector2f(L.leftX - 40.f, lastY), ws) == -1);
    }
}

// B6 -- the rules-panel keyboard edit is edge-triggered, so holding a direction key for many frames steps the selected rule
// exactly once (one tap = one step), not once per frame. We hold Right down and drive update() across 25 frames; the result
// must be identical to driving it with the key held for just ONE frame. Before the fix every frame re-edited, so holding
// longer stepped many more places through the deck brackets -- the "single tap jumped six decks" symptom. Headless: held-key
// state is injected via setRulesKeyHeldForTest() instead of real SFML hardware keys (isKeyPressed always reads false here).
// Up/Down highlight navigation keeps its held-key repeat by design; only the Left/Right edit was unthrottled.

TEST_CASE("B6: a held rules-panel key edits exactly once regardless of how long it stays down", "[GameRules][Input]")
{
    // Scenario A -- hold Right down for 25 frames while driving update() (simulates an uncapped-fps tap spanning many frames).
    {
        Game game(true);                              // headless: no window / assets / replay / HUD
        game.setAppModeForTest(AppMode::GameRules);   // panel open; gameRulesSelectedRow defaults to the Decks row (0)
        GameRules base;                               // deterministic start
        base.numDecks = 4;                            // a DECK_BRACKETS value so stepping actually moves it
        game.setGameRulesForTest(base);
        game.setRulesKeyHeldForTest(/*left=*/false, /*right=*/true);  // Right held from frame one
        for (int i = 0; i < 25; ++i)
            game.update(0.0f);                        // GameRules case ignores deltaTime and returns before RoundEngine
        const int afterLongHold = game.getGameRulesForTest().numDecks;

        // Scenario B -- identical starting state, hold Right down but drive only ONE frame (a single tap).
        Game other(true);
        other.setAppModeForTest(AppMode::GameRules);
        other.setGameRulesForTest(base);
        other.setRulesKeyHeldForTest(/*left=*/false, /*right=*/true);
        other.update(0.0f);
        const int afterOneTap = other.getGameRulesForTest().numDecks;

        // One tap is exactly one step: holding longer must not step the rule any further (a repeat-storm makes A != B).
        CHECK(afterLongHold == afterOneTap);

        // Injected held state must reset so later tests read real isKeyPressed() again.
        game.resetRulesKeyOverrideForTest();
        other.resetRulesKeyOverrideForTest();
    }
}
