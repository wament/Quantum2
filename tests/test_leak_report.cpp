// B1b -- the Leak Report panel, tested headlessly through the same accessors drawLeaksTab() reads.
//
// The whole point of the design is that the panel has ONE source of truth: the rows on screen are
// ActionEV::leakReportFor()'s output formatted by the panel's own row builder, and nothing else. A
// second sort, a second dollar figure or a second grouping is how a screen starts disagreeing with
// the module that priced the mistake. So the byte-identity test below is the load-bearing one.
//
// The career ledger is derived from RECORDED SHOES, not from PlayerStats::recentDeviations: that list
// is capped at ten (src/Game.cpp:1351-1353) and cleared at the shoe boundary (src/HandEvaluator.cpp:194),
// so a career number built from it would silently price the last ten decisions of the last shoe.

#include <catch2/catch_all.hpp>

#include "StatsDashboard.hpp"
#include "ActionEV.hpp"
#include "GameRecord.hpp"
#include "PresentationLayout.hpp"

#include <string>
#include <vector>

using Catch::Approx;
using namespace PresentationLayout;

namespace {

// A hand-built deviation: hard 16 vs a 10, HIT when the book says stand. 16 vs 10 is the genuine
// near-zero pair (0.000604 per unit), so at a $100 wager it is a real $0.06 leak -- above the one-cent
// suppression floor, so it is priced. The idea doc's "soft 18 vs 2" example is NOT EV-equivalent
// (0.058837/unit), so the panel never repeats it.
DeviationRecord hitSixteenVsTen(int bet)
{
    DeviationRecord r;
    r.playerValue = 16;
    r.dealerUpValue = 10;
    r.actionTaken = 'H';
    r.correctAction = 'S';
    r.bet = bet;
    return r;
}

// A hand with a real, large leak: hard 11 vs a 6, stood instead of doubled (0.776/unit).
DeviationRecord standOnElevenVsSix(int bet)
{
    DeviationRecord r;
    r.playerValue = 11;
    r.dealerUpValue = 6;
    r.actionTaken = 'S';
    r.correctAction = 'D';
    r.bet = bet;
    return r;
}

// A recorded Regular shoe whose first hand is a real deviation: hard 16 (9c + 7d) against a 10
// up-card, HIT when the rules-aware advisor says stand. 16 vs 10 is the genuine near-zero pair
// (0.000604/unit), so at $100 it is a real $0.06 leak -- the idea doc's "soft 18 vs 2" example is not.
ShoeRecord regularShoeWithTheLeak()
{
    ShoeRecord shoe;
    shoe.mode = ShoeMode::Regular;
    shoe.isContinuation = false;

    RoundRecord round;
    round.dealerCards = {Card{10, Suit::Hearts}};
    HandOutcome hand;
    hand.cards = {Card{9, Suit::Clubs}, Card{7, Suit::Diamonds}};
    hand.actions = {"H"};
    hand.wager = 100;
    hand.playerIndex = 0;
    round.playerHands.push_back(hand);
    shoe.rounds.push_back(round);
    return shoe;
}

// The same hand played in a Daily Challenge shoe: the career ledger must not price it (rule 4).
ShoeRecord dailyShoeWithTheLeak()
{
    ShoeRecord shoe = regularShoeWithTheLeak();
    shoe.mode = ShoeMode::DailyChallenge;
    return shoe;
}

} // namespace

TEST_CASE("LeakReport: Leaks is the fifth tab and the existing tab indices are unchanged", "[LeakReport]")
{
    // Append, never insert: the four existing views keep their numeric values, Leaks is 4.
    CHECK(static_cast<int>(StatsDashboard::Tab::Overview) == 0);
    CHECK(static_cast<int>(StatsDashboard::Tab::Hands) == 1);
    CHECK(static_cast<int>(StatsDashboard::Tab::Profits) == 2);
    CHECK(static_cast<int>(StatsDashboard::Tab::Progress) == 3);
    CHECK(static_cast<int>(StatsDashboard::Tab::Leaks) == 4);

    StatsDashboard dash;
    CHECK(dash.currentTabForTest() == StatsDashboard::Tab::Overview);
    dash.nextTabForTest();
    CHECK(dash.currentTabForTest() == StatsDashboard::Tab::Hands);
    dash.nextTabForTest();
    CHECK(dash.currentTabForTest() == StatsDashboard::Tab::Profits);
    dash.nextTabForTest();
    CHECK(dash.currentTabForTest() == StatsDashboard::Tab::Progress);
    dash.nextTabForTest();
    CHECK(dash.currentTabForTest() == StatsDashboard::Tab::Leaks);
    dash.nextTabForTest();
    CHECK(dash.currentTabForTest() == StatsDashboard::Tab::Overview);

    // The backward wrap from Overview lands on the NEW last tab, not on Progress.
    dash.prevTabForTest();
    CHECK(dash.currentTabForTest() == StatsDashboard::Tab::Leaks);
}

TEST_CASE("LeakReport: the panel's rows are built by the SAME call the renderer uses", "[LeakReport]")
{
    const GameRules rules; // the app's defaults: H17, 6 decks, surrender on
    const std::vector<DeviationRecord> deviations = {hitSixteenVsTen(100),
                                                     standOnElevenVsSix(50)};

    StatsDashboard dash;
    dash.setLeakData(deviations, rules);

    // The module's own output, ranked by leakReportFor(), formatted by the panel's row builder --
    // the exact chain drawLeaksTab() walks. Byte-identical, so the screen cannot re-sort or re-price.
    const std::vector<ActionEV::Leak> ranked = ActionEV::leakReportFor(deviations, rules);
    CHECK(dash.leakRowsForTest() == StatsDashboard::formatLeakRows(ranked));

    // The ranked order and the total come from the same call, not from a second computation.
    REQUIRE(!ranked.empty());
    for (std::size_t i = 1; i < ranked.size(); ++i)
        CHECK(ranked[i - 1].dollars >= ranked[i].dollars);

    double sum = 0.0;
    for (const auto& leak : ranked)
        sum += static_cast<double>(leak.dollars);
    CHECK(dash.leakTotalForTest() == sum);
}

TEST_CASE("LeakReport: the honesty label is in the panel's own data, not a tooltip", "[LeakReport]")
{
    StatsDashboard dash;
    const std::string label = dash.leakHonestyLabel();
    CHECK(label.find("approximate, count ignored") != std::string::npos);
    CHECK(PresentationLayout::isSfmlSafeAscii(label));
}

TEST_CASE("LeakReport: the panel names the mode it is pricing", "[LeakReport]")
{
    StatsDashboard dash;
    const std::string mode = dash.leakModeLabel();
    CHECK(mode.find("Regular shoes only") != std::string::npos);
    CHECK(PresentationLayout::isSfmlSafeAscii(mode));

    // Every string the panel can put on screen is ASCII (U13).
    for (const auto& row : dash.leakRowsForTest())
        CHECK(PresentationLayout::isSfmlSafeAscii(row));
    for (const auto& row : StatsDashboard::formatLeakRows(
             ActionEV::leakReportFor({hitSixteenVsTen(100), standOnElevenVsSix(50)}, GameRules{})))
        CHECK(PresentationLayout::isSfmlSafeAscii(row));
}

TEST_CASE("LeakReport: the leak ledger is derived from recorded shoes, not from recentDeviations",
          "[LeakReport]")
{
    const GameRules rules;
    StatsDashboard dash;

    // The career path: a Regular shoe prices its hand; a Daily shoe of the same hand does not.
    dash.setLeakShoes({regularShoeWithTheLeak()}, rules);
    CHECK(!dash.leakRowsForTest().empty());

    dash.setLeakShoes({regularShoeWithTheLeak(), dailyShoeWithTheLeak()}, rules);
    const std::vector<std::string> rows = dash.leakRowsForTest();
    CHECK(rows.size() == 1u); // the Daily shoe is excluded, so the ledger still prices one hand

    // And the ledger itself -- the reader the panel is fed from -- prices one hand, the Regular
    // one, at the stake it was actually wagered. recentDeviations could not say this: it is capped
    // at ten and cleared at the shoe boundary.
    const std::vector<DeviationRecord> ledger =
        statsdashboard::leakDeviationsFromShoes({regularShoeWithTheLeak(), dailyShoeWithTheLeak()}, rules);
    REQUIRE(ledger.size() == 1u);
    CHECK(ledger[0].playerValue == 16);   // 9c + 7d, rebuilt by Hand, not by a re-implementation
    CHECK(ledger[0].dealerUpValue == 10); // the ten up-card, read off the recorded dealer hand
    CHECK(ledger[0].actionTaken == 'H');  // the last recorded action
    // The rules-aware advisor's own call, not a hard-coded chart: with Late surrender on,
    // surrendering 16 vs a 10 is the right play.
    CHECK(ledger[0].correctAction == 'R');
    CHECK(ledger[0].bet == 100);          // the stake actually wagered
}

TEST_CASE("LeakReport: the panel's total equals the sum of its ranked rows", "[LeakReport]")
{
    const GameRules rules;
    const std::vector<DeviationRecord> deviations = {hitSixteenVsTen(100),
                                                     standOnElevenVsSix(50)};

    StatsDashboard dash;
    dash.setLeakData(deviations, rules);

    const std::vector<ActionEV::Leak> ranked = ActionEV::leakReportFor(deviations, rules);
    double sum = 0.0;
    for (const auto& leak : ranked)
        sum += static_cast<double>(leak.dollars);

    // One source of truth: the headline number is the sum of the rows, not a second pass over the
    // deviations.
    CHECK(dash.leakTotalForTest() == sum);

    // An empty ledger prices nothing, and the panel says so rather than showing a blank screen.
    StatsDashboard empty;
    CHECK(empty.leakRowsForTest().empty());
    CHECK(empty.leakTotalForTest() == 0.0);
}

// ---------------------------------------------------------------------------
// C1a -- the Leaks tab's world-unit layout. The defect: drawLeaksTab() hand-placed
// its header stack at h*0.155 / 0.185 / 0.225 and its rows at h*0.27 + i*(h*0.045),
// so at 1024x640 the mode line, the honesty label and the headline collapse onto
// each other AND onto the tab bar (which occupies h*0.16 .. h*0.16 + 0.035*h), and
// the 0.045*h pitch (28.8 world units at 640) leaves a 15 pt row touching its
// neighbour. The fix is the same one-basis contract PresentationLayout.hpp enforces
// everywhere else: one band per string the panel owns, every y a fraction of the
// world rect, a pitch floored at the font's line box, and an over-long row cut to
// its band with a visible marker rather than drawn over the next one.
//
// These cases are the gate: `ctest -R "Leaks:legibility:"`.
// ---------------------------------------------------------------------------

namespace {

// The tab-bar band the Leaks header used to sit inside: tabTop = h*0.16, and the
// underline bar is drawn a text-height below the label (draw() :507-521), which the
// manifest measures as 0.035*h.
sf::Rect<float> leakTabBarBand(float w, float h)
{
    return sf::Rect<float>(sf::Vector2f(0.f, h * 0.16f),
                           sf::Vector2f(w, h * 0.035f));
}

// The footer hint strip: drawn at h - 24 with a 14 pt line box (draw() :673).
sf::Rect<float> leakFooterBand(float w, float h)
{
    return sf::Rect<float>(sf::Vector2f(0.f, h - 24.f), sf::Vector2f(w, 16.f));
}

// The sizes the layout must honour: the default, and the two the manifest names.
std::vector<sf::Vector2f> leakWorldSizes()
{
    return {sf::Vector2f(1600.f, 900.f), sf::Vector2f(1280.f, 720.f),
            sf::Vector2f(1024.f, 640.f)};
}

// Every band the panel owns, as the rect it draws into. The title is centred with a
// top origin; the header lines and the rows share the panel's left text column.
std::vector<sf::Rect<float>> leakBands(const PresentationLayout::LeakPanelLayout& L,
                                       float w, float h)
{
    std::vector<sf::Rect<float>> out;
    out.push_back(sf::Rect<float>(sf::Vector2f(0.f, L.titleY),
                                  sf::Vector2f(w, L.titleHeight)));
    out.push_back(sf::Rect<float>(sf::Vector2f(L.rowBandLeft, L.modeLineY),
                                  sf::Vector2f(L.rowBandWidth, kLeakLineHeight)));
    out.push_back(sf::Rect<float>(sf::Vector2f(L.rowBandLeft, L.honestyY),
                                  sf::Vector2f(L.rowBandWidth, kLeakLineHeight)));
    out.push_back(sf::Rect<float>(sf::Vector2f(L.rowBandLeft, L.headlineY),
                                  sf::Vector2f(L.rowBandWidth, L.headlineHeight)));
    for (int i = 0; i < L.visibleRows; ++i)
        out.push_back(sf::Rect<float>(sf::Vector2f(L.rowBandLeft,
                                                   L.startRowY + static_cast<float>(i) * L.rowPitch),
                                      sf::Vector2f(L.rowBandWidth, kLeakLineHeight)));
    out.push_back(sf::Rect<float>(sf::Vector2f(L.rowBandLeft, L.overflowY),
                                  sf::Vector2f(L.rowBandWidth, kLeakOverflowHeight)));
    return out;
}

} // namespace

TEST_CASE("Leaks:legibility: leakLayout bands never overlap at 1280x720",
          "[Leaks][legibility]")
{
    const sf::Vector2f ws(1280.f, 720.f);
    for (const int rows : {1, 5, 20})
    {
        const LeakPanelLayout L = leakLayout(ws.x, ws.y, rows);
        const std::vector<sf::Rect<float>> bands = leakBands(L, ws.x, ws.y);

        // No two bands the panel owns share ink.
        for (std::size_t a = 0; a < bands.size(); ++a)
            for (std::size_t b = a + 1; b < bands.size(); ++b)
                REQUIRE_FALSE(rectsOverlap(bands[a], bands[b]));

        // Nothing the panel owns may sit in the tab bar's band or the footer hint.
        const sf::Rect<float> tabBar = leakTabBarBand(ws.x, ws.y);
        const sf::Rect<float> footer = leakFooterBand(ws.x, ws.y);
        for (const sf::Rect<float>& band : bands)
        {
            REQUIRE_FALSE(rectsOverlap(band, tabBar));
            REQUIRE_FALSE(rectsOverlap(band, footer));
        }

        // The whole panel stays inside the world rect.
        const sf::Rect<float> world(sf::Vector2f(0.f, 0.f), ws);
        for (const sf::Rect<float>& band : bands)
            REQUIRE(rectInside(band, world));
    }
}

TEST_CASE("Leaks:legibility: leakLayout bands never overlap at 1024x640",
          "[Leaks][legibility]")
{
    const sf::Vector2f ws(1024.f, 640.f);
    for (const int rows : {1, 5, 20})
    {
        const LeakPanelLayout L = leakLayout(ws.x, ws.y, rows);
        const std::vector<sf::Rect<float>> bands = leakBands(L, ws.x, ws.y);

        for (std::size_t a = 0; a < bands.size(); ++a)
            for (std::size_t b = a + 1; b < bands.size(); ++b)
                REQUIRE_FALSE(rectsOverlap(bands[a], bands[b]));

        const sf::Rect<float> tabBar = leakTabBarBand(ws.x, ws.y);
        const sf::Rect<float> footer = leakFooterBand(ws.x, ws.y);
        for (const sf::Rect<float>& band : bands)
        {
            REQUIRE_FALSE(rectsOverlap(band, tabBar));
            REQUIRE_FALSE(rectsOverlap(band, footer));
            REQUIRE(rectInside(band, sf::Rect<float>(sf::Vector2f(0.f, 0.f), ws)));
        }

        // The regression itself: the old header stack ran h*0.155 / h*0.185 / h*0.225
        // -- 99.2, 118.4 and 144 at 640 -- inside the tab-bar band (102.4 .. 124.8)
        // and on top of each other. The mode line now starts BELOW that band.
        REQUIRE(L.modeLineY >= ws.y * 0.16f + ws.y * 0.035f);
        REQUIRE(L.honestyY > L.modeLineY);
        REQUIRE(L.headlineY > L.honestyY);
        REQUIRE(L.startRowY > L.headlineY);
    }
}

TEST_CASE("Leaks:legibility: row pitch is at least the font line height at every size",
          "[Leaks][legibility]")
{
    for (const sf::Vector2f& ws : leakWorldSizes())
        for (const int rows : {1, 5, 20, 200})
        {
            const LeakPanelLayout L = leakLayout(ws.x, ws.y, rows);
            // The 15 pt row's line box, not a fraction of the window.
            REQUIRE(L.rowPitch >= PresentationLayout::kLeakRowMinPitch);
            // The old pitch at 1024x640 was h*0.045 = 28.8 and it SHRANK with the
            // row count; a derived pitch must never fall below the line box.
            REQUIRE(L.startRowY + static_cast<float>(L.visibleRows) * L.rowPitch <=
                    L.rowBandBottom + 0.5f);
            REQUIRE(L.visibleRows >= 0);
            REQUIRE(L.fits == (rows <= L.visibleRows));
        }
}

TEST_CASE("Leaks:legibility: an over-long row truncates with the visible marker and stays inside its band",
          "[Leaks][legibility]")
{
    const std::string marker = PresentationLayout::leakTruncationMarker();
    CHECK(marker == "...");
    // A typographic ellipsis decodes to tofu (PresentationLayout.hpp:103-111).
    CHECK(PresentationLayout::isSfmlSafeAscii(marker));

    const GameRules rules;
    StatsDashboard dash;
    dash.setLeakData({hitSixteenVsTen(100), standOnElevenVsSix(50)}, rules);
    const std::vector<std::string> rows = dash.leakRowsForTest();
    REQUIRE(!rows.empty());

    for (const sf::Vector2f& ws : leakWorldSizes())
    {
        const LeakPanelLayout L = leakLayout(ws.x, ws.y, static_cast<int>(rows.size()));
        for (const std::string& row : rows)
        {
            const std::string cut = PresentationLayout::truncateLeakRow(row, L.rowBandWidth);
            // A row that fits is untouched; one that does not carries the marker.
            if (row.size() <= cut.size())
                CHECK(row == cut);
            else
                CHECK(cut.find(marker) != std::string::npos);
            CHECK(cut.size() <= row.size());
            CHECK(PresentationLayout::isSfmlSafeAscii(cut));
        }
    }

    // The over-long case, forced: a row far wider than the narrowest band. The
    // panel must cut it WITH the marker and keep the cut inside the band -- never
    // draw it over its neighbour.
    const std::string overlong(200, 'x');
    for (const sf::Vector2f& ws : leakWorldSizes())
    {
        const LeakPanelLayout L = leakLayout(ws.x, ws.y, 1);
        const std::string cut = PresentationLayout::truncateLeakRow(overlong, L.rowBandWidth);
        REQUIRE(cut.size() < overlong.size());
        CHECK(cut.compare(cut.size() - marker.size(), marker.size(), marker) == 0);
        // The cut must actually fit the band it is drawn into, on the measured
        // worst-case glyph advance -- this is the "stays inside its band" half.
        CHECK(static_cast<float>(cut.size()) * PresentationLayout::kLeakGlyphAdvance <=
              L.rowBandWidth + PresentationLayout::kLeakGlyphAdvance);
        CHECK(PresentationLayout::isSfmlSafeAscii(cut));
    }
}

TEST_CASE("Leaks:legibility: every string the panel draws is ASCII-safe",
          "[Leaks][legibility]")
{
    StatsDashboard dash;
    dash.setLeakData({hitSixteenVsTen(100), standOnElevenVsSix(50)}, GameRules{});

    CHECK(PresentationLayout::isSfmlSafeAscii(dash.leakModeLabelForTest()));
    CHECK(PresentationLayout::isSfmlSafeAscii(dash.leakHonestyLabelForTest()));
    for (const std::string& row : dash.leakRowsForTest())
    {
        CHECK(PresentationLayout::isSfmlSafeAscii(row));
        for (const sf::Vector2f& ws : leakWorldSizes())
            CHECK(PresentationLayout::isSfmlSafeAscii(
                PresentationLayout::truncateLeakRow(row, leakLayout(ws.x, ws.y, 2).rowBandWidth)));
    }
}

TEST_CASE("Leaks:legibility: the panel's geometry is leakLayout, not draw-site literals",
          "[Leaks][legibility]")
{
    // The single-source pattern of test_presentation_layout.cpp:274 -- the accessor
    // the renderer reads must BE the pure helper, not a second copy of the maths.
    for (const int rows : {0, 1, 5, 20})
    {
        const LeakPanelLayout pure = leakLayout(1600.f, 900.f, rows);
        const LeakPanelLayout drawn = StatsDashboard::leakLayoutForTest(rows);
        REQUIRE(drawn.titleY == Approx(pure.titleY));
        REQUIRE(drawn.modeLineY == Approx(pure.modeLineY));
        REQUIRE(drawn.honestyY == Approx(pure.honestyY));
        REQUIRE(drawn.headlineY == Approx(pure.headlineY));
        REQUIRE(drawn.startRowY == Approx(pure.startRowY));
        REQUIRE(drawn.rowPitch == Approx(pure.rowPitch));
        REQUIRE(drawn.rowBandBottom == Approx(pure.rowBandBottom));
        REQUIRE(drawn.overflowY == Approx(pure.overflowY));
        REQUIRE(drawn.rowBandLeft == Approx(pure.rowBandLeft));
        REQUIRE(drawn.rowBandWidth == Approx(pure.rowBandWidth));
        REQUIRE(drawn.visibleRows == pure.visibleRows);
        REQUIRE(drawn.fits == pure.fits);
    }
}