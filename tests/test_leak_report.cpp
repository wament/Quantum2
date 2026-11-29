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
#include "Hand.hpp"
// D3a: the reader's own advisor call. The evidence print names the recommended
// action per hand, so the test TU needs the rules-aware overload's declaration.
#include "BasicStrategy.hpp"

#include <string>
#include <vector>

#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <iostream>

using Catch::Approx;
using namespace PresentationLayout;

namespace fs = std::filesystem;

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

// The evidence the verdict is read from: every field the row was built from,
// and the rendered string, for both paths.
void printEvidence(const char* path, const std::vector<DeviationRecord>& records,
                   const std::vector<std::string>& rows)
{
    std::cout << "EVIDENCE[" << path << "] source records:" << std::endl;
    for (const auto& r : records)
    {
        std::cout << "  playerValue=" << r.playerValue << " dealerUpValue=" << r.dealerUpValue
                  << " wasSoft=" << (r.wasSoft ? 1 : 0) << " wasPair=" << (r.wasPair ? 1 : 0)
                  << " pairValue=" << r.pairValue << " actionTaken=" << r.actionTaken
                  << " correctAction=" << r.correctAction << " bet=" << r.bet << std::endl;
    }
    std::cout << "EVIDENCE[" << path << "] rendered rows:" << std::endl;
    for (const auto& row : rows)
        std::cout << "  " << row << std::endl;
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

// ---------------------------------------------------------------------------
// C1b -- the leak row "'21 vs 10, you hit and stand was right'".
//
// The question this item asks is which side of the pipeline is broken: the RECORD
// (the fields the row is built from), the STRING (the row built from the right
// fields but the wrong ones), or only the WORDING. The fixture is the reproducing
// record -- a 10-10 hand that was HIT (the player saw 20 at that moment) and then
// stood at 21. HandEvaluator::evaluateHands stamps HandOutcome::cards from the
// FINISHED hand (src/HandEvaluator.cpp:50), so the reader's rebuild sees 21, not
// the 20 the player was looking at when they chose; Game::logStrategyDeviation
// (src/Game.cpp:1852) fires BEFORE dealCardToPlayer, so the live path saw 20.
//
// The fixture is read from disk -- tests/fixtures/leak_impossible.json, addressed
// through __FILE__ because the test binary runs from build/ (the convention
// test_decision_fork.cpp:65 follows).
namespace {

fs::path leakFixturePath()
{
    return fs::path(__FILE__).parent_path() / "fixtures" / "leak_impossible.json";
}

// The fixture's records, verbatim: the nine DeviationRecord fields plus the
// cards/actions the recorded-shoe path is built from.
struct FixtureRecord
{
    DeviationRecord asBuilt;
    std::vector<int> cardValues;
    std::vector<std::string> actions;
};

std::vector<FixtureRecord> readLeakFixture()
{
    std::ifstream in(leakFixturePath());
    if (!in)
        throw std::runtime_error("fixture: cannot open " + leakFixturePath().string());

    nlohmann::json root;
    in >> root;

    std::vector<FixtureRecord> records;
    for (const auto& item : root.at("records"))
    {
        FixtureRecord f;
        DeviationRecord& r = f.asBuilt;
        r.playerValue = item.at("playerValue").get<int>();
        r.dealerUpValue = item.at("dealerUpValue").get<int>();
        r.wasSoft = item.at("wasSoft").get<bool>();
        r.wasPair = item.at("wasPair").get<bool>();
        r.pairValue = item.at("pairValue").get<int>();
        r.actionTaken = item.at("actionTaken").get<std::string>().front();
        r.correctAction = item.at("correctAction").get<std::string>().front();
        r.bet = item.at("bet").get<int>();
        r.won = item.at("won").get<bool>();
        for (const auto& c : item.at("cards"))
            f.cardValues.push_back(c.get<int>());
        for (const auto& action : item.at("actions"))
            f.actions.push_back(action.get<std::string>());
        records.push_back(f);
    }
    return records;
}

// The fixture's hand as a recorded Regular shoe: the shape the career ledger is
// actually fed, dealer up-card included.
ShoeRecord fixtureShoe(const FixtureRecord& f)
{
    ShoeRecord shoe;
    shoe.mode = ShoeMode::Regular;
    shoe.isContinuation = false;

    RoundRecord round;
    round.dealerCards = {Card{10, Suit::Hearts}};
    HandOutcome hand;
    for (const int value : f.cardValues)
        hand.cards.push_back(Card{value, Suit::Clubs});
    hand.actions = f.actions;
    hand.wager = f.asBuilt.bet;
    hand.playerIndex = 0;
    round.playerHands.push_back(hand);
    shoe.rounds.push_back(round);
    return shoe;
}

// The total the player was looking at when they chose: replay the recorded
// actions and stop at the play that produced the flagged action. The first
// cards are the deal; every later card belongs to the play before it.

// The same rebuild the reader uses (src/StatsDashboard.cpp:38) -- a Hand built
// from a card vector, so "the total" here means Hand::getValue, not a second
// implementation of the card maths.
Hand handFromCards(const std::vector<Card>& cards)
{
    Hand h;
    for (const auto& c : cards)
        h.addCard(c);
    return h;
}

std::vector<Card> cardsFromValues(const std::vector<int>& values)
{
    std::vector<Card> cards;
    for (const int value : values)
        cards.push_back(Card{value, Suit::Clubs});
    return cards;
}

int totalAtDecision(const std::vector<int>& cardValues, const std::vector<std::string>& actions,
                    char taken)
{
    std::vector<Card> seen;
    for (std::size_t i = 0; i < cardValues.size(); ++i)
        seen.push_back(Card{cardValues[i], Suit::Clubs});

    const std::size_t plays = actions.size();
    for (std::size_t p = 0; p < plays; ++p)
    {
        const std::size_t cardsBefore = 2 + p; // the deal, then one card per earlier play
        if (cardsBefore > seen.size())
            break;
        const std::vector<Card> atDecision(seen.begin(), seen.begin() + cardsBefore);
        if (actions[p][0] == taken)
            return handFromCards(atDecision).getValue();
    }
    return handFromCards(seen).getValue();
}

} // namespace

TEST_CASE("Leaks:impossible: no leak row recommends hit or double on a hard 21",
          "[Leaks][impossible]")
{
    const GameRules rules;
    const std::vector<FixtureRecord> fixture = readLeakFixture();
    REQUIRE(!fixture.empty());

    // The recorded play: 10-10, hit, then stand. The player hit a pair of tens
    // and the book says stand, so the ledger MUST price it -- an empty ledger
    // is as wrong as a row about 21.
    const std::vector<DeviationRecord> ledger =
        statsdashboard::leakDeviationsFromShoes({fixtureShoe(fixture[0])}, rules);
    REQUIRE(ledger.size() == 1u);

    StatsDashboard dash;
    dash.setLeakShoes({fixtureShoe(fixture[0])}, rules);
    const std::vector<std::string> rows = dash.leakRowsForTest();
    REQUIRE(rows.size() == 1u);

    // A hard 21 cannot be improved: BasicStrategy's hard grid stops at 17 and its
    // default for 18+ is stand, and hitting a 21 busts. So no row may name a hard
    // 21, and no row may price hit-or-double as the correct play on one.
    for (const auto& row : rows)
    {
        CHECK(row.find("21 vs 10") == std::string::npos);
        CHECK(PresentationLayout::isSfmlSafeAscii(row));
    }
    for (const auto& leak : ActionEV::leakReportFor(ledger, rules))
    {
        const bool hardTwentyOne = leak.playerValue == 21 && !leak.wasSoft && !leak.wasPair;
        if (hardTwentyOne)
            CHECK(leak.actionTaken != 'H');
        if (hardTwentyOne)
            CHECK(leak.actionTaken != 'D');
    }
}

TEST_CASE("Leaks:impossible: no leak row recommends double on a hard 20",
          "[Leaks][impossible]")
{
    const GameRules rules;
    const std::vector<FixtureRecord> fixture = readLeakFixture();
    REQUIRE(fixture.size() >= 2u);

    // The recorded play: a ten and a ten, doubled against a ten. The ledger must
    // price it -- the player put a second unit on the table where the book says
    // stand -- and must price the hand the player was holding, not a bare 20.
    const std::vector<DeviationRecord> ledger =
        statsdashboard::leakDeviationsFromShoes({fixtureShoe(fixture[1])}, rules);
    REQUIRE(ledger.size() == 1u);

    StatsDashboard dash;
    dash.setLeakShoes({fixtureShoe(fixture[1])}, rules);
    const std::vector<std::string> rows = dash.leakRowsForTest();
    REQUIRE(rows.size() == 1u);

    // Doubling a hard 20 is not a play the rules-aware advisor ever advises:
    // BasicStrategy's hard grid stops at 17 and its default for 18+ is stand, so
    // a row that reads as a plain hard 20 prices a play the table does not offer.
    for (const auto& row : rows)
    {
        CHECK(row.find("20 vs 10") == std::string::npos);
        CHECK(PresentationLayout::isSfmlSafeAscii(row));
    }
    for (const auto& leak : ActionEV::leakReportFor(ledger, rules))
    {
        const bool hardTwenty = leak.playerValue == 20 && !leak.wasSoft && !leak.wasPair;
        if (hardTwenty)
            CHECK(leak.actionTaken != 'D');
    }
}

TEST_CASE("Leaks:impossible: the recorded hand's total is the total the player saw when they chose",
          "[Leaks][impossible]")
{
    const GameRules rules;
    const std::vector<FixtureRecord> fixture = readLeakFixture();
    REQUIRE(!fixture.empty());

    // What the player saw: the 10-10 they were holding when they chose to hit.
    const int sawWhenChoosing = totalAtDecision(fixture[0].cardValues, fixture[0].actions, 'H');
    CHECK(sawWhenChoosing == 20);

    // What the reader rebuilds, and what the panel prices from it.
    const std::vector<DeviationRecord> ledger =
        statsdashboard::leakDeviationsFromShoes({fixtureShoe(fixture[0])}, rules);
    StatsDashboard dash;
    dash.setLeakShoes({fixtureShoe(fixture[0])}, rules);
    const std::vector<std::string> rows = dash.leakRowsForTest();

    // The measurement that separates RECORD from STRING: the total the reader
    // rebuilds. The finished hand is 21 (10 + 10 + ace); the player chose at 20.
    // A ledger entry that says 21 is a record of a total nobody was looking at.
    REQUIRE(ledger.size() == 1u);
    CHECK(ledger[0].playerValue == sawWhenChoosing);
    CHECK(ledger[0].actionTaken == 'H');
    CHECK(ledger[0].correctAction == 'S');
    CHECK(ledger[0].bet == 100);
    CHECK(rows.size() == 1u);
}

TEST_CASE("Leaks:impossible: the fixture record reproduces the row from the shipped code",
          "[Leaks][impossible]")
{
    const GameRules rules;
    const std::vector<FixtureRecord> fixture = readLeakFixture();
    REQUIRE(!fixture.empty());

    // (a) The fixture's own nine fields, fed straight in: the shipped row builder
    // turns them into a row. This is the leak -- it reproduces from the shipped
    // code, so the row is real and not a paraphrase.
    StatsDashboard asRecorded;
    asRecorded.setLeakData({fixture[0].asBuilt}, rules);
    const std::vector<std::string> asRecordedRows = asRecorded.leakRowsForTest();

    // (b) The same record as a shoe: the reader must reproduce the row too.
    // Today it returns nothing, because the rebuilt 21 vs 10 makes the last
    // recorded action 'S', which equals the advisor's answer -- the hand that
    // contains the mistake is not priced. That is the red this item asks for.
    StatsDashboard fromShoe;
    fromShoe.setLeakShoes({fixtureShoe(fixture[0])}, rules);
    const std::vector<std::string> fromShoeRows = fromShoe.leakRowsForTest();

    // The discriminating measurement: the total the reader rebuilds from the
    // finished hand, against the total the player saw at the decision.
    const int rebuiltFromFinishedHand = handFromCards(cardsFromValues(fixture[0].cardValues)).getValue();
    const int sawWhenChoosing = totalAtDecision(fixture[0].cardValues, fixture[0].actions, 'H');
    std::cout << "EVIDENCE[discriminator] rebuilt-from-finished-hand=" << rebuiltFromFinishedHand
              << " total-at-decision=" << sawWhenChoosing << std::endl;

    const std::vector<DeviationRecord> ledger =
        statsdashboard::leakDeviationsFromShoes({fixtureShoe(fixture[0])}, rules);
    printEvidence("a-fixture-fields", {fixture[0].asBuilt}, asRecordedRows);
    printEvidence("b-from-recorded-shoe", ledger, fromShoeRows);

    // The assertions come after the evidence so that a red run still shows the
    // rows and the fields they were built from -- the verdict is read from the
    // print, not from a bare "0 == 1".
    REQUIRE(asRecordedRows.size() == 1u);
    REQUIRE(fromShoeRows.size() == 1u);
    REQUIRE(ledger.size() == 1u);
    // The reader must describe the play the player made, at the total they saw.
    REQUIRE(ledger.size() == 1u);
    CHECK(ledger[0].playerValue == sawWhenChoosing);
    CHECK(ledger[0].dealerUpValue == 10);
    CHECK(ledger[0].actionTaken == 'H');
    CHECK(ledger[0].correctAction == 'S');
    CHECK(ledger[0].bet == 100);

    // The row the reader prices must not be the row about a total nobody held.
    for (const auto& row : fromShoeRows)
    {
        CHECK(PresentationLayout::isSfmlSafeAscii(row));
        CHECK(row.find("21 vs 10") == std::string::npos);
    }
}

// ---------------------------------------------------------------------------
// D3a -- leak rows that describe a decision a player could NOT have faced.
//
// C1b aligned the hit/stand phase: the reader now walks the recorded plays and
// prices each one at the total the cards in hand add up to at that moment. The
// residual is the SPLIT path specifically. Game::split() (src/Game.cpp:1869-1935)
// pushes "P" into the ORIGINAL hand's action vector and moves the pair's second
// card into a NEW hand that starts with an empty vector, and HandEvaluator::evaluateHands
// (src/HandEvaluator.cpp:49-51) stamps outcome.cards from the FINISHED hand -- so
// a 7,7 split that drew an 8 to each half records as cards [7,8] actions ["P","S"].
// The reader prices actions[0] ('P') at 15, a total that is not a pair: "15 vs 2,
// you split". A split-ace pair that drew a ten records as cards [1,10] actions
// ["P","S"] and prices at soft 21: "soft 21 vs 4, you split". Both rows describe
// a decision nobody was facing, and the pair the player DID face -- 7,7 and A,A --
// is in the record: the first card of each of the seat's hands in one round.
//
// The fixture is the reproducing RECORD -- tests/fixtures/leak_split.json, a
// recorded Regular shoe, read through __FILE__/fixtures exactly as C1b's
// leak_impossible.json is read (tests/test_leak_report.cpp:490).
namespace {

fs::path splitFixturePath()
{
    return fs::path(__FILE__).parent_path() / "fixtures" / "leak_split.json";
}

// The fixture's shoe, in the shape the career ledger is fed: rounds of hands,
// each hand carrying its own cards, its own actions, its seat and its wager.
ShoeRecord readSplitShoe()
{
    std::ifstream in(splitFixturePath());
    if (!in)
        throw std::runtime_error("fixture: cannot open " + splitFixturePath().string());

    nlohmann::json root;
    in >> root;

    ShoeRecord shoe;
    shoe.mode = ShoeMode::Regular;
    shoe.isContinuation = false;

    for (const auto& item : root.at("shoe").at("rounds"))
    {
        RoundRecord round;
        round.dealerCards = {Card{item.at("dealerUp").get<int>(), Suit::Hearts}};
        for (const auto& handJson : item.at("hands"))
        {
            HandOutcome outcome;
            for (const auto& c : handJson.at("cards"))
                outcome.cards.push_back(Card{c.get<int>(), Suit::Clubs});
            for (const auto& action : handJson.at("actions"))
                outcome.actions.push_back(action.get<std::string>());
            outcome.wager = handJson.at("wager").get<int>();
            outcome.playerIndex = handJson.at("playerIndex").get<int>();
            round.playerHands.push_back(outcome);
        }
        shoe.rounds.push_back(round);
    }
    return shoe;
}

// The fixture's third round (tens vs 6) on its own: the one round whose split
// IS a real leak, so its row is the only way to see the reconstructed pair.
ShoeRecord shoeWithTheTensSplit()
{
    ShoeRecord shoe = readSplitShoe();
    shoe.rounds.erase(shoe.rounds.begin(), shoe.rounds.begin() + 2);
    return shoe;
}

// The fixture's first round (7,7 vs 2) plus a round holding ONLY a hand that
// was recorded as split but is not a splittable pair. No engine produces that
// hand -- Game::split() refuses a hand that cannot split (src/Game.cpp:1886) --
// and it has no sibling hand whose first card could complete the pair, so the
// reader must refuse it rather than price it at a bare total. The 7,7 round
// beside it is correct-by-chart, so the whole shoe must produce nothing at all.
ShoeRecord shoeWithTheImpossibleSplit()
{
    ShoeRecord shoe = readSplitShoe();
    shoe.rounds.erase(shoe.rounds.begin() + 1, shoe.rounds.end());
    RoundRecord anomaly;
    anomaly.dealerCards = {Card{2, Suit::Hearts}};
    HandOutcome hand;
    hand.cards = {Card{7, Suit::Clubs}, Card{8, Suit::Diamonds}};
    hand.actions = {"P"};
    hand.wager = 100;
    hand.playerIndex = 0;
    anomaly.playerHands.push_back(hand);
    shoe.rounds.push_back(anomaly);
    return shoe;
}

// The fixture's second round (split aces vs 4) on its own.
ShoeRecord shoeWithTheAceSplit()
{
    ShoeRecord shoe = readSplitShoe();
    ShoeRecord only;
    only.mode = ShoeMode::Regular;
    only.isContinuation = false;
    only.rounds.push_back(shoe.rounds[1]);
    return only;
}

// The fixture's first round (7,7 vs 2) on its own.
ShoeRecord shoeWithTheSevenSplit()
{
    ShoeRecord shoe = readSplitShoe();
    ShoeRecord only;
    only.mode = ShoeMode::Regular;
    only.isContinuation = false;
    only.rounds.push_back(shoe.rounds[0]);
    return only;
}

// The record's fields as the reader saw them, per round: the dealer's up-card,
// then every hand of that seat -- cards, the total the cards add up to, soft,
// splittable, pairValue, the recorded actions and the advisor's answer for the
// hand as recorded. This is the print that names the wrong field: the verdict is
// read from it, not from a guess.
void printHandEvidence(const char* path, const ShoeRecord& shoe, const GameRules& rules,
                       const std::vector<std::string>& rows)
{
    std::cout << "EVIDENCE[" << path << "] recorded hands:" << std::endl;
    for (const auto& round : shoe.rounds)
    {
        if (round.dealerCards.empty())
            continue;
        const int dealerUp = round.dealerCards[0].isAce() ? 11 : round.dealerCards[0].getBlackjackValue();
        for (const auto& hand : round.playerHands)
        {
            if (hand.playerIndex != 0)
                continue;
            const Hand finished = handFromCards(hand.cards);
            const bool splittable = statsdashboard::handIsSplittable(finished);
            std::cout << "  up=" << dealerUp << " cards:";
            for (const auto& card : hand.cards)
                std::cout << " " << card.getBlackjackValue();
            std::cout << " total=" << finished.getValue()
                      << " soft=" << (finished.isSoft() ? 1 : 0)
                      << " splittable=" << (splittable ? 1 : 0)
                      << " pairValue=" << (splittable ? finished.getCard(0).getBlackjackValue() : 0)
                      << " actions:";
            for (const auto& action : hand.actions)
                std::cout << " " << action;
            std::cout << " recommended-at-recorded-hand="
                      << BasicStrategy::getRecommendedAction(rules, finished.getValue(), dealerUp,
                                                             finished.isSoft(), splittable,
                                                             splittable ? finished.getCard(0).getBlackjackValue() : 0)
                      << std::endl;
        }
    }
    std::cout << "EVIDENCE[" << path << "] produced rows:" << std::endl;
    for (const auto& row : rows)
        std::cout << "  " << row << std::endl;
}

} // namespace

TEST_CASE("Leaks:phase: handIsSplittable is the splittability guard and refuses a non-pair split",
          "[Leaks][phase]")
{
    const GameRules rules;
    const ShoeRecord shoe = shoeWithTheImpossibleSplit();

    // The guard mirrors Hand::canSplit() (src/Hand.cpp:67-70): exactly two cards
    // with equal blackjack values. It is the reader's own question, so it is
    // asserted directly -- a row may only name a split when this says yes.
    CHECK(!statsdashboard::handIsSplittable(handFromCards({Card{7, Suit::Clubs}, Card{8, Suit::Diamonds}})));
    CHECK(statsdashboard::handIsSplittable(handFromCards({Card{7, Suit::Clubs}, Card{7, Suit::Hearts}})));
    CHECK(statsdashboard::handIsSplittable(handFromCards({Card{10, Suit::Clubs}, Card{13, Suit::Hearts}})));
    CHECK(statsdashboard::handIsSplittable(handFromCards({Card{1, Suit::Clubs}, Card{1, Suit::Hearts}})));
    CHECK(!statsdashboard::handIsSplittable(handFromCards({Card{7, Suit::Clubs}, Card{7, Suit::Hearts}, Card{8, Suit::Spades}})));
    CHECK(!statsdashboard::handIsSplittable(handFromCards({Card{10, Suit::Clubs}})));

    // The anomaly: a hand of 7,8 recorded as split. It is not a splittable pair,
    // so the reader must refuse it -- an empty ledger is the only correct answer.
    const std::vector<DeviationRecord> ledger = statsdashboard::leakDeviationsFromShoes({shoe}, rules);
    StatsDashboard dash;
    dash.setLeakShoes({shoe}, rules);
    const std::vector<std::string> rows = dash.leakRowsForTest();
    printHandEvidence("a-impossible-split", shoe, rules, rows);

    CHECK(ledger.empty());
    CHECK(rows.empty());
}

TEST_CASE("Leaks:phase: a split hand's first decision is priced at the pair it split",
          "[Leaks][phase]")
{
    const GameRules rules;
    const ShoeRecord shoe = shoeWithTheTensSplit();

    const std::vector<DeviationRecord> ledger = statsdashboard::leakDeviationsFromShoes({shoe}, rules);
    StatsDashboard dash;
    dash.setLeakShoes({shoe}, rules);
    const std::vector<std::string> rows = dash.leakRowsForTest();
    printHandEvidence("b-tens-split", shoe, rules, rows);

    // Splitting tens is never the advisor's answer (BasicStrategy's PAIRS row 1
    // is all 'N'), so the round IS a leak and its row is the only way to see
    // what the reader priced the split at.
    REQUIRE(ledger.size() >= 1u);
    REQUIRE(rows.size() >= 1u);

    const DeviationRecord& splitPlay = ledger[0];
    CHECK(splitPlay.actionTaken == 'P');
    CHECK(splitPlay.wasPair);
    CHECK(splitPlay.pairValue == 10);
    CHECK(splitPlay.playerValue == 20);
    CHECK(splitPlay.dealerUpValue == 6);
    CHECK(splitPlay.correctAction == 'S');

    const std::vector<ActionEV::Leak> ranked = ActionEV::leakReportFor(ledger, rules);
    bool priced = false;
    for (const auto& leak : ranked)
        if (leak.actionTaken == 'P' && leak.wasPair && leak.pairValue == 10 && leak.playerValue == 20)
            priced = true;
    CHECK(priced);

    bool namedPair = false;
    for (const auto& row : rows)
        if (row.find("pair 10,10 (20) vs 6") != std::string::npos)
            namedPair = true;
    CHECK(namedPair);
}

TEST_CASE("Leaks:phase: no leak row prints a split on a hand that is not a splittable pair",
          "[Leaks][phase]")
{
    const GameRules rules;
    const ShoeRecord shoe = shoeWithTheImpossibleSplit();

    StatsDashboard dash;
    dash.setLeakShoes({shoe}, rules);
    const std::vector<std::string> rows = dash.leakRowsForTest();
    printHandEvidence("c-no-impossible-split", shoe, rules, rows);

    // The operator's two rows: "15 vs 2   you split" (a 7,8 hand) and
    // "soft 21 vs 4   you split" (an A,10 hand). Neither total is a splittable
    // pair, so neither may be printed as a split.
    for (const auto& row : rows)
    {
        CHECK(row.find("15 vs 2") == std::string::npos);
        CHECK(row.find("soft 21 vs 4") == std::string::npos);
        CHECK(row.find("21 vs 4") == std::string::npos);
        CHECK(row.find("21 vs 6") == std::string::npos);
        CHECK(PresentationLayout::isSfmlSafeAscii(row));
    }

    for (const auto& leak : ActionEV::leakReportFor(statsdashboard::leakDeviationsFromShoes({shoe}, rules), rules))
    {
        if (leak.actionTaken == 'P')
            CHECK(statsdashboard::handIsSplittable(handFromCards({Card{leak.pairValue, Suit::Clubs}, Card{leak.pairValue, Suit::Hearts}})));
        if (leak.actionTaken == 'P')
            CHECK(leak.wasPair);
    }
}

TEST_CASE("Leaks:phase: no leak row prints a two-card 21 as a decision",
          "[Leaks][phase]")
{
    const GameRules rules;
    const ShoeRecord shoe = readSplitShoe();

    StatsDashboard dash;
    dash.setLeakShoes({shoe}, rules);
    const std::vector<std::string> rows = dash.leakRowsForTest();
    printHandEvidence("d-no-two-card-21", shoe, rules, rows);

    // A two-card 21 is a finished hand, not a decision: the split-ace round's
    // A,10 hand is exactly that, and it is where "soft 21 vs 4, you split" came
    // from. No row may name a two-card 21, soft-labelled or bare.
    for (const auto& row : rows)
    {
        CHECK(row.find("21 vs") == std::string::npos);
        CHECK(PresentationLayout::isSfmlSafeAscii(row));
    }
    for (const auto& leak : ActionEV::leakReportFor(statsdashboard::leakDeviationsFromShoes({shoe}, rules), rules))
    {
        const bool twoCardTwentyOne = leak.playerValue == 21 && !leak.wasPair;
        CHECK(!twoCardTwentyOne);
    }
}

TEST_CASE("Leaks:phase: each post-split hand is priced at its own first two cards with no split attributed",
          "[Leaks][phase]")
{
    const GameRules rules;
    const ShoeRecord shoe = shoeWithTheSevenSplit();

    const std::vector<DeviationRecord> ledger = statsdashboard::leakDeviationsFromShoes({shoe}, rules);
    StatsDashboard dash;
    dash.setLeakShoes({shoe}, rules);
    const std::vector<std::string> rows = dash.leakRowsForTest();
    printHandEvidence("e-post-split-hands", shoe, rules, rows);

    // 7,7 vs 2 is correct-by-chart, so the round prices nothing at all: neither
    // half's stand is a leak, and no row may attribute a split to a hand whose
    // own cards are 7,8.
    CHECK(ledger.empty());
    CHECK(rows.empty());
    for (const auto& row : rows)
        CHECK(row.find("15 vs 2") == std::string::npos);
}

TEST_CASE("Leaks:phase: the split-ace pair is priced as a split and its forced stand is not a leak",
          "[Leaks][phase]")
{
    const GameRules rules;
    const ShoeRecord shoe = shoeWithTheAceSplit();

    const std::vector<DeviationRecord> ledger = statsdashboard::leakDeviationsFromShoes({shoe}, rules);
    StatsDashboard dash;
    dash.setLeakShoes({shoe}, rules);
    const std::vector<std::string> rows = dash.leakRowsForTest();
    printHandEvidence("f-split-aces", shoe, rules, rows);

    // The pair the player split was A,A -- reconstructible only from this hand's
    // first card plus the sibling hand's first card, because Game::split() moved
    // one ace into the new hand. The reader must see that pair, not the A,10 the
    // finished hand holds.
    CHECK(statsdashboard::handIsSplittable(handFromCards({Card{1, Suit::Clubs}, Card{1, Suit::Hearts}})));
    CHECK(!statsdashboard::handIsSplittable(handFromCards({Card{1, Suit::Clubs}, Card{10, Suit::Hearts}})));

    // Splitting aces is always the advisor's answer (PAIRS row 0 is all 'Y'), and
    // a split ace receives exactly one card then stands, so the round is clean.
    CHECK(ledger.empty());
    CHECK(rows.empty());
    for (const auto& row : rows)
        CHECK(row.find("21 vs 4") == std::string::npos);
}

TEST_CASE("Leaks:phase: a row whose action is a split names the pair and keeps the total",
          "[Leaks][phase]")
{
    const GameRules rules;
    const ShoeRecord shoe = shoeWithTheTensSplit();

    StatsDashboard dash;
    dash.setLeakShoes({shoe}, rules);
    const std::vector<std::string> rows = dash.leakRowsForTest();
    printHandEvidence("g-label-names-the-pair", shoe, rules, rows);

    // The operator's answer D3a-1 = (c): the pair is named AND the total is kept,
    // because the chart that grades the row is keyed on the total. The existing
    // "pair N,N" bytes stay the prefix.
    REQUIRE(!rows.empty());
    bool labelled = false;
    for (const auto& row : rows)
    {
        CHECK(PresentationLayout::isSfmlSafeAscii(row));
        if (row.find("you split") != std::string::npos)
        {
            CHECK(row.find("pair 10,10 (20) vs 6") != std::string::npos);
            labelled = true;
        }
    }
    CHECK(labelled);
    CHECK(rows[0].find("you split, stood was right") != std::string::npos);
}

TEST_CASE("Leaks:phase: the rows the chart says are right are priced as correct, not as leaks",
          "[Leaks][phase]")
{
    const GameRules rules;
    const ShoeRecord shoe = readSplitShoe();

    StatsDashboard dash;
    dash.setLeakShoes({shoe}, rules);
    const std::vector<std::string> rows = dash.leakRowsForTest();
    printHandEvidence("h-correct-by-chart", shoe, rules, rows);

    // The operator's two "wrong-looking" rows are CORRECT-BY-CHART, cited against
    // the shipped tables (which this round does not touch, in either file):
    //   * 9,9 vs 2 -> split. The pair branch (src/BasicStrategy.cpp:121-144) maps
    //     row = 11 - pairValue, so pairValue 9 -> row 2, the /* 9,9 */ row;
    //     dealerIdx = dealerUpValue - 2 = 0; PAIRS[2][0] = 'Y'; 'Y' returns 'P'.
    //   * soft 20 vs 6 -> stand. The soft branch (:104-118) maps row = playerValue
    //     - 13, so 20 -> row 7, the /* A9 */ row, whose every column is 'S';
    //     SOFT[7][4] = 'S'.
    //   * the operator's "soft 19 should be a double" is the A8 / row-6 case:
    //     19 -> row 6, SOFT[6][4] = 'D'. That is a different row from the one the
    //     ledger printed, so the printed row is not contradicted by the chart.
    CHECK(BasicStrategy::getRecommendedAction(rules, 18, 2, false, true, 9) == 'P');
    CHECK(BasicStrategy::getRecommendedAction(rules, 20, 6, true, false, 0) == 'S');
    CHECK(BasicStrategy::getRecommendedAction(rules, 19, 6, true, false, 0) == 'D');

    for (const auto& row : rows)
    {
        CHECK(row.find("18 vs 2") == std::string::npos);
        CHECK(row.find("19 vs 6") == std::string::npos);
        CHECK(row.find("soft 19 vs 6") == std::string::npos);
        CHECK(PresentationLayout::isSfmlSafeAscii(row));
    }
}