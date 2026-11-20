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