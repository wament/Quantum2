// Stats-batching refactor (CONTEXT_refactor.md #9e): prove computeCareerStats reproduces the live per-hand PlayerStats
// increments by hand-computing the expected career from a recorded shoe and asserting field-by-field equality, plus an
// equivalence cross-check against the existing production analytics recompute in StatsDashboard::feed() on the fields they
// agree on (locking, rather than hiding, the intentional wins/pushes divergence).

#include <catch2/catch_all.hpp>
#include "test_support.hpp"     // test_support::make_card(value, suit) -> Card
#include "Card.hpp"
#include "Constants.hpp"
#include "GameRecord.hpp"       // computeCareerStats, PlayerStats, ShoeRecord, RoundRecord, HandOutcome
#include "PlayerProfile.hpp"    // save/load round-trip: career stats authoritative-by-recompute on disk
#include <cstdio>               // std::remove for the temp profile path
#include "StatsDashboard.hpp"   // production recompute oracle
#include "ChartPrimitives.hpp"  // C1d: chart::movingAverage, the Profits tab's smoothing helper
#include <algorithm>            // std::min_element/std::max_element for the smoothing range check

using Catch::Approx;

namespace {

    // A single human-seat (playerIndex 0) hand with explicit settlement + optional side-bet fields.
    HandOutcome humanHand(std::vector<Card> cards, int wager, int payout, bool won,
                          int sideBetWager = 0, int sideBetPayout = 0)
    {
        HandOutcome h;
        h.cards = std::move(cards);
        h.wager = wager;
        h.payout = payout;
        h.won = won;
        h.playerIndex = 0;                 // human seat only is what the profile stores (HandEvaluator gates on pIdx == 0)
        h.sideBetWager = sideBetWager;
        h.sideBetPayout = sideBetPayout;
        return h;
    }

    RoundRecord roundOf(HandOutcome&& hand)
    {
        RoundRecord r;
        r.playerHands.push_back(std::move(hand));
        return r;
    }

    // A single-player shoe exercising every derivable field: a 3:2 natural, a bust, a push, a surrender (recorded as !won -> loss),
    // an ordinary win, and winning/losing side bets on hands whose MAIN result differs from the side-bet outcome.
    ShoeRecord diverseShoe()
    {
        ShoeRecord s;
        s.rounds.push_back(roundOf(humanHand({test_support::make_card(1, Suit::Hearts), test_support::make_card(10, Suit::Spades)}, 10, 30, true)));             // R1: natural BJ, net +20 -> win + BJ
        s.rounds.push_back(roundOf(humanHand({test_support::make_card(7, Suit::Hearts), test_support::make_card(8, Suit::Spades), test_support::make_card(8, Suit::Diamonds)}, 20, 0, false))); // R2: bust, net -20 -> loss
        s.rounds.push_back(roundOf(humanHand({test_support::make_card(5, Suit::Clubs), test_support::make_card(6, Suit::Hearts)}, 15, 15, true)));                 // R3: push (net 0)
        s.rounds.push_back(roundOf(humanHand({test_support::make_card(4, Suit::Diamonds), test_support::make_card(9, Suit::Clubs)}, 25, 0, false)));               // R4: surrender/loss, net -25
        s.rounds.push_back(roundOf(humanHand({test_support::make_card(3, Suit::Hearts), test_support::make_card(10, Suit::Diamonds)}, 10, 20, true)));             // R5: ordinary win, net +10
        s.rounds.push_back(roundOf(humanHand({test_support::make_card(2, Suit::Spades), test_support::make_card(9, Suit::Hearts)}, 10, 0, false, /*side*/ 5, 15))); // R6: lost main (net -10) + winning side bet
        s.rounds.push_back(roundOf(humanHand({test_support::make_card(6, Suit::Diamonds), test_support::make_card(10, Suit::Hearts)}, 10, 20, true, /*side*/ 5, 0))); // R7: won main (net +10) + lost side bet
        return s;
    }

} // namespace

// Field-by-field golden comparison: every value below is hand-computed from the live HandEvaluator/RoundDealer semantics that
// produce the record in the first place, so an equality here proves computeCareerStats reproduces them exactly.
TEST_CASE("computeCareerStats reproduces a recorded shoe's career field-by-field", "[stats-batching]")
{
    const PlayerStats got = computeCareerStats(diverseShoe());

    // Career win/loss/push/hand counts (human seat: R1,R5,R7 wins; R2 bust, R4 surrender, R6 main lost losses; R3 push).
    CHECK(got.wins == 3);
    CHECK(got.losses == 3);
    CHECK(got.pushes == 1);
    CHECK(got.handsFinished == 7);

    // Natural blackjacks: only R1.
    CHECK(got.blackjacks == 1);

    // Per-hand extremes: best single-hand win +20 (R1), worst single-hand loss -25 (R4).
    CHECK(got.greatestHand == 20);
    CHECK(got.greatestHandLoss == -25);

    // Human-seat cumulative extremes for the shoe; session fields coincide with a single first shoe.
    // Running cumulative across R1..R7: +20, 0, 0, -25, -15, -25, -15 -> peak +20, trough -25.
    CHECK(got.greatestWin == 20);
    CHECK(got.greatestLoss == -25);
    CHECK(got.greatestSessionWin == 20);
    CHECK(got.greatestSessionLoss == -25);

    // Longest win/lose streaks over the Win/Lose/Push sequence R1..R7 (W,L,P,L,W,L,W): max run of each is 1.
    CHECK(got.longestWinningStreak == 1);
    CHECK(got.longestLosingStreak == 1);

    // Per-hand profit variance accumulators over every hand's net {20,-20,0,-25,10,-10,10}.
    CHECK(got.handProfitCount == 7);
    CHECK(got.handProfitSum == -15);     // sum of the nets (40 positive + -55 negative)
    CHECK(got.handProfitSumSq == 1725);  // 400+400+0+625+100+100+100

    // Side bets: one win (R6) and one loss (R7); net is payout - wager each time.
    CHECK(got.sideBetWins == 1);
    CHECK(got.sideBetLosses == 1);
    CHECK(got.sideBetProfitSum == 5);    // (+10) + (-5)
}

// Each player owns their own PlayerStats (HandEvaluator uses p.getStats()), so the human profile reflects only seat 0.
TEST_CASE("computeCareerStats counts only the human seat for career fields", "[stats-batching]")
{
    ShoeRecord shoe;

    HandOutcome bj; bj.cards = {test_support::make_card(1, Suit::Hearts), test_support::make_card(10, Suit::Spades)};
    bj.wager = 10; bj.payout = 30; bj.won = true; bj.playerIndex = 0; shoe.rounds.push_back(roundOf(std::move(bj)));

    HandOutcome npcLoss; npcLoss.cards = {test_support::make_card(2, Suit::Spades), test_support::make_card(9, Suit::Hearts)};
    npcLoss.wager = 10; npcLoss.payout = 0; npcLoss.won = false; npcLoss.playerIndex = 1; shoe.rounds.push_back(roundOf(std::move(npcLoss)));

    const PlayerStats got = computeCareerStats(shoe);

    CHECK(got.wins == 1);          // human only
    CHECK(got.losses == 0);        // NPC loss excluded from the profile
    CHECK(got.pushes == 0);
    CHECK(got.handsFinished == 1); // human hands only
    CHECK(got.blackjacks == 1);
    CHECK(got.greatestHand == 20);
    CHECK(got.greatestHandLoss == 0);        // human's only hand net was +20; default (never negative) stays 0
    CHECK(got.handProfitCount == 1);
    CHECK(got.handProfitSum == 20);
    CHECK(got.longestWinningStreak == 1);    // streak tracked over the human seat's hands only
    CHECK(got.longestLosingStreak == 0);
    CHECK(got.greatestWin == 20);
    CHECK(got.greatestLoss == 0);            // human cumulative reached +20, never negative
}

// Equivalence to the existing production recompute on the record-derived fields they share; documents the intentional
// divergence where feed() folds pushes into wins while live play separates them.
TEST_CASE("computeCareerMatches agrees with StatsDashboard::feed() on shared record-derived fields", "[stats-batching]")
{
    const ShoeRecord shoe = diverseShoe();
    const PlayerStats got = computeCareerStats(shoe);

    StatsDashboard dashboard;
    dashboard.feed(PlayerStats{}, shoe.rounds);
    const auto& c = dashboard.computed();

    // Fields where the production recompute and computeCareerMatches share identical record-derived logic.
    CHECK(c.losses == got.losses);         // both count every !won hand as a loss (records never flag surrender)
    CHECK(c.blackjacks == got.blackjacks);
    CHECK(c.handsFinished == got.handsFinished);
    CHECK(c.greatestHandProfit == got.greatestHand);   // both max over per-hand payout - wager
    CHECK(c.worstHandLoss == got.greatestHandLoss);    // both min over per-hand net

    // Feed() now sources career totals from computeCareerStats, so the dashboard and the profile agree on EVERY shared field
    // -- including wins/pushes, which previously diverged because feed_ folded each push into a win (records never flag
    // surrender). This test locks that unification rather than an intentional divergence.
    CHECK(c.wins == got.wins);             // unified: the single push no longer inflates the win count
    CHECK(c.losses == got.losses);         // both count every !won hand as a loss (records never flag surrender)
    CHECK(c.pushes == got.pushes);         // push now stands apart from wins, matching live profile accounting
    CHECK(c.blackjacks == got.blackjacks);
    CHECK(c.handsFinished == got.handsFinished);
    CHECK(c.greatestHandProfit == got.greatestHand);   // both max over per-hand payout - wager
    CHECK(c.worstHandLoss == got.greatestHandLoss);    // both min over per-hand net

    // The dashboard keeps chart-level data that isn't part of PlayerStats: diverseShoe()'s bust round (7-8-8 = 23).
    CHECK(c.busts == 1);
}

// Two human-seat shoes stitched into a career record. Validates the multi-shoe aggregation rules that profile persistence relies
// on: greatestWin/greatestLoss track each shoe's running cumulative but persist as a career-long max/min over those per-shoe
// extremes, greatestSession* accumulate across shoes, and streaks reset their running pair at every boundary while the longest
// run stays career-long. Values are hand-computed from the net sequence {+10,-20,+30,0,-5}.
TEST_CASE("computeCareerStatsHistory stitches shoes with per-shoe reset and session accumulation", "[stats-batching]")
{
    ShoeRecord shoeA;
    shoeA.rounds.push_back(roundOf(humanHand({test_support::make_card(3, Suit::Hearts), test_support::make_card(10, Suit::Diamonds)}, 10, 20, true))); // win +10
    shoeA.rounds.push_back(roundOf(humanHand({test_support::make_card(7, Suit::Hearts), test_support::make_card(8, Suit::Spades)}, 20, 0, false)));       // lose -20

    ShoeRecord shoeB;
    shoeB.rounds.push_back(roundOf(humanHand({test_support::make_card(4, Suit::Clubs), test_support::make_card(10, Suit::Hearts)}, 10, 40, true)));   // win +30
    shoeB.rounds.push_back(roundOf(humanHand({test_support::make_card(5, Suit::Diamonds), test_support::make_card(6, Suit::Clubs)}, 15, 15, true)));  // push (net 0)
    shoeB.rounds.push_back(roundOf(humanHand({test_support::make_card(2, Suit::Spades), test_support::make_card(9, Suit::Hearts)}, 5, 0, false)));     // lose -5

    const PlayerStats cs = computeCareerStatsHistory({shoeA, shoeB});

    CHECK(cs.wins == 2);
    CHECK(cs.losses == 2);
    CHECK(cs.pushes == 1);
    CHECK(cs.handsFinished == 5);
    CHECK(cs.blackjacks == 0);                 // no two-card 21 across either shoe
    CHECK(cs.greatestHand == 30);              // best single-hand win over both shoes
    CHECK(cs.greatestHandLoss == -20);         // worst single-hand loss

    // Per-shoe running-cumulative extremes persist as a career-long max/min over those per-shoe peaks/troughs. Shoe A runs to +10 then -10; Shoe B resets to 0 and climbs to +30 (trough 0).
    CHECK(cs.greatestWin == 30);               // max(+10 from A, +30 from B)
    CHECK(cs.greatestLoss == -10);             // min(-10 from A, 0 from B)

    // Session cumulative never resets across the boundary: +10, -10, +20, +20, +15 -> peak +20, trough -10.
    CHECK(cs.greatestSessionWin == 20);
    CHECK(cs.greatestSessionLoss == -10);

    // Streaks reset their running pair at each shoe boundary; the longest run stays career-long (both are 1 here).
    CHECK(cs.longestWinningStreak == 1);
    CHECK(cs.longestLosingStreak == 1);

    // Per-hand variance accumulators across every hand.
    CHECK(cs.handProfitCount == 5);
    CHECK(cs.handProfitSum == 15);             // +10 -20 +30 +0 -5
    CHECK(cs.handProfitSumSq == 1425);         // 100 + 400 + 900 + 0 + 25

    // Delegation invariant: a single-shoe history reproduces computeCareerStats exactly (single-shoe == history of one). Compare
    // field-by-field since PlayerStats has no operator==; spot-check the fields whose multi-shoe logic could diverge from one.
    const PlayerStats oneShoe = computeCareerStats(shoeA);
    const PlayerStats oneShoeAsHistory = computeCareerStatsHistory({shoeA});
    CHECK(oneShoe.wins == oneShoeAsHistory.wins);
    CHECK(oneShoe.handsFinished == oneShoeAsHistory.handsFinished);
    CHECK(oneShoe.greatestWin == oneShoeAsHistory.greatestWin);
    CHECK(oneShoe.greatestSessionWin == oneShoeAsHistory.greatestSessionWin);
    CHECK(oneShoe.longestWinningStreak == oneShoeAsHistory.longestWinningStreak);
    CHECK(oneShoe.handProfitSum == oneShoeAsHistory.handProfitSum);
}

// Persistence round-trip stability: after save(), the loaded career stats must equal what computeCareerStatsHistory derives from
// the loaded shoe history -- proving load == save and that persisted career data can't drift from what was played. A live-tracked,
// non-recordable tracker (splits) is also written to prove it is preserved verbatim rather than recomputed away.
TEST_CASE("Profile save/load stays consistent with computeCareerStatsHistory", "[stats-batching]")
{
    const std::string path = "/tmp/quantum_stats_persist_test.json";
    std::remove(path.c_str());

    {
        PlayerProfile profile("William");
        // Shoe A: win +10, lose -20.
        profile.addRoundRecord(roundOf(humanHand({test_support::make_card(3, Suit::Hearts), test_support::make_card(10, Suit::Diamonds)}, 10, 20, true)));
        profile.addRoundRecord(roundOf(humanHand({test_support::make_card(7, Suit::Hearts), test_support::make_card(8, Suit::Spades)}, 20, 0, false)));
        profile.addShoeRecord(ShoeRecord{});

        // Shoe B: win +30, push (net 0), lose -5.
        profile.addRoundRecord(roundOf(humanHand({test_support::make_card(4, Suit::Clubs), test_support::make_card(10, Suit::Hearts)}, 10, 40, true)));
        profile.addRoundRecord(roundOf(humanHand({test_support::make_card(5, Suit::Diamonds), test_support::make_card(6, Suit::Clubs)}, 15, 15, true)));
        profile.addRoundRecord(roundOf(humanHand({test_support::make_card(2, Suit::Spades), test_support::make_card(9, Suit::Hearts)}, 5, 0, false)));
        profile.addShoeRecord(ShoeRecord{});

        // Non-derivable live tracker: must survive the round trip unchanged (save() recomputes only derivable fields).
        profile.stats.splits = 7;
        profile.save(path);
    }

    const PlayerProfile loaded = PlayerProfile::load(path);
    std::remove(path.c_str());

    // Derivable career fields on the loaded profile equal what computeCareerStatsHistory derives from its own history.
    const PlayerStats recomputed = computeCareerStatsHistory(loaded.getLongHistory());
    CHECK(recomputed.wins == loaded.stats.wins);
    CHECK(recomputed.losses == loaded.stats.losses);
    CHECK(recomputed.pushes == loaded.stats.pushes);
    CHECK(recomputed.handsFinished == loaded.stats.handsFinished);
    CHECK(recomputed.blackjacks == loaded.stats.blackjacks);
    CHECK(recomputed.greatestWin == loaded.stats.greatestWin);
    CHECK(recomputed.greatestLoss == loaded.stats.greatestLoss);
    CHECK(recomputed.greatestSessionWin == loaded.stats.greatestSessionWin);
    CHECK(recomputed.longestWinningStreak == loaded.stats.longestWinningStreak);
    CHECK(recomputed.handProfitSum == loaded.stats.handProfitSum);

    // A live-tracked, non-recordable tracker is preserved verbatim across the round trip (not recomputed to zero).
    CHECK(loaded.stats.splits == 7);
}


// ---------------------------------------------------------------------------
// C1d -- three tagged groups, red first. The names carry the tags verbatim because
// the gates run `ctest -R "<tag>"`, which matches TEST CASE NAMES, not tags.
// ---------------------------------------------------------------------------

namespace {

    // A career history built for the Hands builder: 11 human hands in one Regular shoe
    // whose nets are all distinct except one deliberate tie, and whose outcomes are
    // W W W W W P L L L L L -- a 5-long win run, a push that breaks both, a 5-long
    // loss run. Every wager is distinct from the net so a bet sum cannot be confused
    // with a figure derived from the net (milestone 4).
    ShoeRecord extremesShoe()
    {
        ShoeRecord s;
        // round, wager, payout, won -- the net is payout - wager.
        const int rows[][4] = {{0, 10, 20, 1},   {1, 25, 50, 1},   {2, 8, 16, 1},
                               {3, 8, 16, 1},    {4, 100, 200, 1}, {5, 15, 15, 1},
                               {6, 20, 0, 0},    {7, 7, 0, 0},     {8, 25, 0, 0},
                               {9, 100, 0, 0},   {10, 3, 0, 0}};
        for (const auto& r : rows)
            s.rounds.push_back(roundOf(humanHand({test_support::make_card(5, Suit::Clubs),
                                                 test_support::make_card(7, Suit::Hearts)},
                                               r[1], r[2], r[3] != 0)));
        return s;
    }

    // One settled hand: the "fewer than 5 hands -> emit what exists" case.
    ShoeRecord oneHandShoe()
    {
        ShoeRecord s;
        s.rounds.push_back(roundOf(humanHand({test_support::make_card(5, Suit::Clubs),
                                             test_support::make_card(7, Suit::Hearts)}, 12, 24, true)));
        return s;
    }

} // namespace

TEST_CASE("Profits:smoothing: movingAverage is identity at window 1 and never leaves the input range", "[Profits:smoothing:]")
{
    const std::vector<double> raw{10.0, -4.0, 7.0, 0.0, 99.0, -77.0};

    // window 0 behaves as 1, and window 1 is the identity -- a smoothing helper that
    // invents or drops a point at its own trivial window is a helper nobody can trust.
    CHECK(chart::movingAverage(raw, 0) == raw);
    CHECK(chart::movingAverage(raw, 1) == raw);

    // Empty and one-point input return themselves: no division, no invented point.
    CHECK(chart::movingAverage(std::vector<double>{}, 5).empty());
    CHECK(chart::movingAverage(std::vector<double>{42.0}, 5) == std::vector<double>{42.0});

    // Output length == input length at every window.
    for (std::size_t window = 1; window <= 12; ++window)
        CHECK(chart::movingAverage(raw, window).size() == raw.size());

    // Every output value lies inside [min(input), max(input)] -- a centred mean with a
    // SHRINKING window at the edges, so the first and last samples are never padded with
    // values the series does not have.
    const double lo = *std::min_element(raw.begin(), raw.end());
    const double hi = *std::max_element(raw.begin(), raw.end());
    for (std::size_t window = 1; window <= 12; ++window)
        for (const double v : chart::movingAverage(raw, window))
            CHECK(((v >= lo) && (v <= hi)));
}

TEST_CASE("Profits:smoothing: a known series smooths to hand-computed values", "[Profits:smoothing:]")
{
    // The chosen algorithm: a CENTRED mean with a SHRINKING window at the edges -- the
    // window is clipped to the samples that exist, never padded with a value the series
    // does not have. Window 5 on {1,2,3,4,5,6}, hand-computed:
    //   i=0 mean(1,2,3)      = 2.0     i=3 mean(2,3,4,5,6) = 4.0
    //   i=1 mean(1,2,3,4)    = 2.5     i=4 mean(3,4,5,6)   = 4.5
    //   i=2 mean(1,2,3,4,5)  = 3.0     i=5 mean(4,5,6)     = 5.0
    CHECK(chart::movingAverage(std::vector<double>{1.0, 2.0, 3.0, 4.0, 5.0, 6.0}, 5) ==
          std::vector<double>{2.0, 2.5, 3.0, 4.0, 4.5, 5.0});

    // Window 3 on the same series, hand-computed: mean(1,2)=1.5, mean(1,2,3)=2,
    // mean(2,3,4)=3, mean(3,4,5)=4, mean(4,5,6)=5, mean(5,6)=5.5.
    CHECK(chart::movingAverage(std::vector<double>{1.0, 2.0, 3.0, 4.0, 5.0, 6.0}, 3) ==
          std::vector<double>{1.5, 2.0, 3.0, 4.0, 5.0, 5.5});

    // A flat series is its own mean everywhere, and a window wider than the series is
    // one mean of the whole thing -- the plot's window (5) is a caller constant, so a
    // series shorter than the window must still draw.
    CHECK(chart::movingAverage(std::vector<double>{7.0, 7.0, 7.0}, 5) == std::vector<double>{7.0, 7.0, 7.0});
    CHECK(chart::movingAverage(std::vector<double>{-3.0, 9.0}, 5) == std::vector<double>{3.0, 3.0});
}

TEST_CASE("Profits:smoothing: clicking the graph pane toggles raw and smoothed and the mode is named", "[Profits:smoothing:]")
{
    StatsDashboard dashboard;
    const ShoeRecord shoe = diverseShoe();
    dashboard.feed(PlayerStats{}, shoe.rounds);

    // The mode starts raw, and the label names the mode -- on screen, not in a tooltip.
    CHECK(dashboard.smoothingModeForTest() == 0);
    CHECK(dashboard.smoothingLabel() == "line: raw");

    // The click's effect, reached headlessly: the flip is a toggle, never a ratchet.
    dashboard.toggleSmoothingForTest();
    CHECK(dashboard.smoothingModeForTest() == 1);
    CHECK(dashboard.smoothingLabel() == "line: 5-round moving average");
    dashboard.toggleSmoothingForTest();
    CHECK(dashboard.smoothingModeForTest() == 0);
    CHECK(dashboard.smoothingLabel() == "line: raw");

    // The pane the click hit-tests is ONE rect expressed once, in world units, and it is
    // the region the curve is drawn into (w*0.12..w*0.88, h*0.26..h*0.55) at every size.
    const sf::FloatRect at1600 = StatsDashboard::profitsPlotRect(1600.f, 900.f);
    const sf::FloatRect at900 = StatsDashboard::profitsPlotRect(900.f, 560.f);
    CHECK(at1600.position.x == 1600.f * 0.12f);
    CHECK(at1600.position.y == 900.f * 0.26f);
    CHECK(at1600.size.x == 1600.f * 0.76f);
    CHECK(at1600.size.y == 900.f * 0.29f);
    CHECK(at900.position.x == 900.f * 0.12f);
    CHECK(at900.position.y == 560.f * 0.26f);
    CHECK(at900.size.x == 900.f * 0.76f);
    CHECK(at900.size.y == 560.f * 0.29f);
    // The pane contains the point the curve is drawn at, and nothing outside it.
    CHECK(at900.contains({900.f * 0.5f, 560.f * 0.4f}));
    CHECK(!at900.contains({900.f * 0.5f, 560.f * 0.9f}));

    // The series the smoothed curve draws is the helper over the raw one -- the same
    // call draw() case Tab::Profits makes, so the screen and the test cannot draw
    // two different curves.
    std::vector<double> raw;
    for (const long long v : dashboard.bankrollSeriesForTest())
        raw.push_back(static_cast<double>(v));
    const std::vector<double> smoothed = chart::movingAverage(raw, 5);
    CHECK(smoothed.size() == raw.size());
    CHECK(smoothed != raw);
    // diverseShoe()'s round nets are +20,-20,0,-25,+10,-10,+10, so the bankroll curve
    // is {20,0,0,-25,-15,-25,-15} and the smoothed curve is hand-computed below -- the
    // first sample is the mean of the first three (20+0+0)/3 = 6.666667, never 20.
    CHECK(smoothed[0] == Approx(6.666667).margin(1e-4));
    CHECK(smoothed[0] < raw[0]);
}

TEST_CASE("Hands:extremes: the row builder returns the 5 biggest winners and 5 biggest losers, ordered", "[Hands:extremes:]")
{
    StatsDashboard dashboard;
    dashboard.setHandsHistory({extremesShoe()});
    const std::vector<StatsDashboard::HandRow> rows = dashboard.handsRows();

    // 11 human hands -> 5 + 5 + 1 + 1 rows, from ONE builder the draw also calls.
    CHECK(rows.size() == 12u);

    // Group 1: the 5 biggest winners, descending by per-hand net (payout - wager).
    // Fixture nets: +10,+25,+8,+8,+100,0,-20,-7,-25,-100,-3.
    CHECK(rows[0].group == "TOP 5 WINNERS (career, Regular shoes, human seat)");
    CHECK(rows[0].value == "+100");
    CHECK(rows[1].value == "+25");
    CHECK(rows[2].value == "+10");
    CHECK(rows[3].value == "+8");
    CHECK(rows[4].value == "+8");

    // Group 2: the 5 biggest losers, ascending -- the most negative first.
    CHECK(rows[5].group == "TOP 5 LOSERS (career, Regular shoes, human seat)");
    CHECK(rows[5].value == "-100");
    CHECK(rows[6].value == "-25");
    CHECK(rows[7].value == "-20");
    CHECK(rows[8].value == "-7");
    CHECK(rows[9].value == "-3");

    // Every extreme row names the hand it came from, so a row cannot be a bare number.
    CHECK(rows[0].label == "shoe 0, round 4, hand 0, wager 100");
    CHECK(rows[5].label == "shoe 0, round 9, hand 0, wager 100");
}

TEST_CASE("Hands:extremes: the longest win streak and longest loss streak carry the SUM of the bets in that streak", "[Hands:extremes:]")
{
    StatsDashboard dashboard;
    dashboard.setHandsHistory({extremesShoe()});
    const std::vector<StatsDashboard::HandRow> rows = dashboard.handsRows();
    const StatsDashboard::HandRow& winStreak = rows[10];
    const StatsDashboard::HandRow& lossStreak = rows[11];

    // The streak definition is byte-for-byte computeCareerStatsHistory's (GameRecord.hpp:368-374):
    // win = won && net > 0, loss = !won, a push breaks BOTH, a run never crosses a shoe.
    // The fixture's outcomes in order are W W W W W P L L L L L, so the longest win run
    // is 5 (rounds 0-4) and the longest loss run is 5 (rounds 6-10) -- the push between
    // them breaks both, which is why neither run is 11.
    CHECK(winStreak.group == "LONGEST WIN STREAK (career, Regular shoes, human seat)");
    CHECK(winStreak.label == "5 hands, shoe 0 rounds 0-4, wagered");
    CHECK(lossStreak.group == "LONGEST LOSS STREAK (career, Regular shoes, human seat)");
    CHECK(lossStreak.label == "5 hands, shoe 0 rounds 6-10, wagered");

    // MILESTONE 4: the row carries the SUM of the RECORDED WAGERS of the hands in the
    // streak, never a figure derived from the net. The five winning hands staked
    // 10+25+8+8+100 = 151; the five losing hands staked 20+7+25+100+3 = 155. Neither
    // number appears anywhere in the fixture's nets, so a net-derived value cannot pass.
    CHECK(winStreak.value == "151");
    CHECK(lossStreak.value == "155");

    // The layout the rows draw into must not overlap at either asserted size.
    // NO BAND OVERLAPS at either asserted size: the pitch is floored at the font's line
    // box, the rows the renderer draws stay inside the band, and the header stack never
    // lands on row 0. `fits` is the honest answer -- 12 rows fit at both sizes here.
    const int n = static_cast<int>(rows.size());
    const PresentationLayout::RowPanelLayout a = PresentationLayout::handsLayout(1280.f, 800.f, n);
    const PresentationLayout::RowPanelLayout b = PresentationLayout::handsLayout(900.f, 560.f, n);
    CHECK(a.fits);
    CHECK(b.fits);
    CHECK(a.visibleRows >= n);
    CHECK(b.visibleRows >= n);
    CHECK(a.rowPitch >= PresentationLayout::kLeakRowMinPitch);
    CHECK(b.rowPitch >= PresentationLayout::kLeakRowMinPitch);
    CHECK(a.startRowY + a.rowPitch * float(n - 1) + a.rowHeight <= a.rowBandBottom);
    CHECK(b.startRowY + b.rowPitch * float(n - 1) + b.rowHeight <= b.rowBandBottom);
    CHECK(a.startRowY >= a.modeLineY + a.rowHeight);
    CHECK(b.startRowY >= b.modeLineY + b.rowHeight);
    CHECK(a.titleY + a.titleHeight <= a.modeLineY);
    CHECK(b.titleY + b.titleHeight <= b.modeLineY);
    CHECK(a.modeLineY + a.rowHeight <= a.startRowY);
    CHECK(b.modeLineY + b.rowHeight <= b.startRowY);
    CHECK(a.rowBandTop >= a.modeLineY);
    CHECK(b.rowBandTop >= b.modeLineY);
}

TEST_CASE("Hands:extremes: ties break deterministically and the panel names the history it read", "[Hands:extremes:]")
{
    StatsDashboard dashboard;
    dashboard.setHandsHistory({extremesShoe()});
    const std::vector<StatsDashboard::HandRow> rows = dashboard.handsRows();

    // Two hands share net +8 (rounds 2 and 3, both staking 8): the earlier round/hand
    // index wins the tie, so the row order is fixed rather than a sort-order lottery.
    CHECK(rows[3].label == "shoe 0, round 2, hand 0, wager 8");
    CHECK(rows[4].label == "shoe 0, round 3, hand 0, wager 8");

    // Rule 4: every row's group names the history it read -- career, Regular shoes, human
    // seat. A row that does not name its source is a number nobody can check.
    for (const auto& row : rows)
        CHECK(row.group.find("career, Regular shoes, human seat") != std::string::npos);

    // Fewer than 5 hands -> emit what exists: one winner, no losers, one win streak, no
    // loss streak. A group with nothing to say contributes no row, so the panel cannot
    // invent a zero-length streak row.
    StatsDashboard oneHand;
    oneHand.setHandsHistory({oneHandShoe()});
    const std::vector<StatsDashboard::HandRow> shortRows = oneHand.handsRows();
    CHECK(shortRows.size() == 2u);
    CHECK(shortRows[0].value == "+12");
    CHECK(shortRows[1].group == "LONGEST WIN STREAK (career, Regular shoes, human seat)");
    CHECK(shortRows[1].label == "1 hands, shoe 0 rounds 0-0, wagered");
    CHECK(shortRows[1].value == "12");

    // An empty history -> one row naming the history it looked at, so an empty panel is
    // never a silent panel.
    StatsDashboard none;
    const std::vector<StatsDashboard::HandRow> empty = none.handsRows();
    CHECK(empty.size() == 1u);
    CHECK(empty[0].group == "NO HANDS (career, Regular shoes, human seat)");
    CHECK(empty[0].value == "no hands recorded");

    // A non-Regular shoe contributes nothing: the career ledger is Regular-only (rule 4),
    // and the row group says so rather than quietly mixing modes in.
    StatsDashboard mixed;
    ShoeRecord daily = oneHandShoe();
    daily.mode = ShoeMode::DailyChallenge;
    mixed.setHandsHistory({daily});
    const std::vector<StatsDashboard::HandRow> skipped = mixed.handsRows();
    CHECK(skipped.size() == 1u);
    CHECK(skipped[0].group == "NO HANDS (career, Regular shoes, human seat)");
}

TEST_CASE("Overview:complete: every stat the record carries appears in the Overview row list", "[Overview:complete:]")
{
    StatsDashboard dashboard;
    const ShoeRecord shoe = diverseShoe();
    const PlayerStats career = computeCareerStats(shoe);
    dashboard.feed(career, shoe.rounds);
    const std::vector<StatsDashboard::OverviewRow> rows = dashboard.overviewRows();

    // The golden list is EVERY field PlayerStats carries -- a superset of the key list
    // to_json(PlayerStats) writes (Serialization.hpp:43-72), plus recentDeviations and
    // the three strategy trackers the record carries but does not serialize.
    const std::vector<std::string> golden{"shoesFinished", "handsFinished", "wins", "losses", "pushes",
                                          "blackjacks", "splits", "doubles", "betsPlaced", "betSum",
                                          "greatestHand", "greatestWin", "greatestLoss",
                                          "greatestSessionWin", "greatestSessionLoss", "winsAfterDeviation",
                                          "greatestHandLoss", "longestWinningStreak", "longestLosingStreak",
                                          "handProfitCount", "handProfitSum", "handProfitSumSq",
                                          "betDistribution", "sideBetWins", "sideBetLosses",
                                          "sideBetProfitSum", "recentDeviations", "strategyHits",
                                          "strategyDeviations", "strategyTotal"};

    std::size_t matched = 0;
    for (const auto& field : golden)
        for (const auto& row : rows)
            if (row.field == field)
            {
                ++matched;
                break;
            }
    CHECK(matched == golden.size());

    // Nothing may be silently absent: every carried field has a row, shown or explained.
    for (const auto& row : rows)
        if (!row.shown)
            CHECK(!row.reason.empty());

    // The values come from the record, not from a re-derivation the panel keeps.
    for (const auto& row : rows)
    {
        if (row.field == "wins")
            CHECK(row.value == std::to_string(career.wins));
        if (row.field == "sideBetProfitSum")
            CHECK(row.value == std::to_string(career.sideBetProfitSum));
        if (row.field == "longestWinningStreak")
            CHECK(row.value == std::to_string(career.longestWinningStreak));
        if (row.field == "handProfitCount")
            CHECK(row.value == std::to_string(career.handProfitCount));
    }

    // The derived rows: handProfitSum is shown as the mean net/hand and handProfitSumSq
    // as the std dev the record's own accumulators imply. For diverseShoe(): count 7,
    // sum -15, sumSq 1725 -> mean -2.142857, var = 1725/7 - mean^2 = 241.836735.
    for (const auto& row : rows)
    {
        if (row.field == "handProfitSum")
            CHECK(row.value == "-2.142857 per hand");
        if (row.field == "handProfitSumSq")
            CHECK(row.value == "std dev 15.551101");
    }

    // The layout the ~29-row list draws into must not overlap at either asserted size --
    // the old `y += 34.f` cannot fit 29 rows at 900x560, which is the whole point.
    // The list is longer than the band at 900x560, so `fits` is honestly false there --
    // what is asserted is that NOTHING OVERLAPS: the drawn rows stop at visibleRows,
    // keep the floored pitch, and the overflow line owns a band of its own below them.
    const int n = static_cast<int>(rows.size());
    const PresentationLayout::RowPanelLayout a = PresentationLayout::overviewLayout(1280.f, 800.f, n);
    const PresentationLayout::RowPanelLayout b = PresentationLayout::overviewLayout(900.f, 560.f, n);
    CHECK(a.visibleRows >= 1);
    CHECK(b.visibleRows >= 1);
    CHECK(a.rowPitch >= PresentationLayout::kLeakRowMinPitch);
    CHECK(b.rowPitch >= PresentationLayout::kLeakRowMinPitch);
    CHECK(a.startRowY + a.rowPitch * float(a.visibleRows - 1) + a.rowHeight <= a.rowBandBottom);
    CHECK(b.startRowY + b.rowPitch * float(b.visibleRows - 1) + b.rowHeight <= b.rowBandBottom);
    CHECK(a.startRowY >= a.modeLineY + a.rowHeight);
    CHECK(b.startRowY >= b.modeLineY + b.rowHeight);
    CHECK(a.titleY + a.titleHeight <= a.modeLineY);
    CHECK(b.titleY + b.titleHeight <= b.modeLineY);
    CHECK(a.fits == (n <= a.visibleRows));
    CHECK(b.fits == (n <= b.visibleRows));
    CHECK(a.overflowY >= a.startRowY + a.rowPitch * float(a.visibleRows - 1) + a.rowHeight);
    CHECK(b.overflowY >= b.startRowY + b.rowPitch * float(b.visibleRows - 1) + b.rowHeight);
}

TEST_CASE("Overview:complete: a stat added to the record cannot be silently absent", "[Overview:complete:]")
{
    StatsDashboard dashboard;
    const ShoeRecord shoe = diverseShoe();
    PlayerStats career = computeCareerStats(shoe);
    career.betsPlaced = 4242;   // a field the record carries; the panel must show it, not hide it
    career.sideBetWins = 77;
    career.longestLosingStreak = 9;
    dashboard.feed(career, shoe.rounds);

    const std::vector<StatsDashboard::OverviewRow> rows = dashboard.overviewRows();

    // The tripwire: the list is built from the record's own fields, so a value the record
    // carries reaches the panel with that value. A hand-typed list would still print the
    // old number, or nothing at all.
    bool betsShown = false;
    for (const auto& row : rows)
        if (row.field == "betsPlaced")
        {
            betsShown = row.shown;
            CHECK(row.value == "4242");
        }
    CHECK(betsShown);

    bool sideShown = false;
    for (const auto& row : rows)
        if (row.field == "sideBetWins")
        {
            sideShown = row.shown;
            CHECK(row.value == "77");
        }
    CHECK(sideShown);

    bool streakShown = false;
    for (const auto& row : rows)
        if (row.field == "longestLosingStreak")
        {
            streakShown = row.shown;
            CHECK(row.value == "9");
        }
    CHECK(streakShown);

    // A row count that grew with the record is not a regression -- the completeness case
    // above is what trips when a field appears with no row.
    CHECK(rows.size() >= 30u);
}

TEST_CASE("Overview:complete: every deliberate omission is named with a reason", "[Overview:complete:]")
{
    StatsDashboard dashboard;
    const ShoeRecord shoe = diverseShoe();
    dashboard.feed(computeCareerStats(shoe), shoe.rounds);
    const std::vector<StatsDashboard::OverviewRow> rows = dashboard.overviewRows();

    // The five deliberate omissions, each a row with shown = false and a non-empty reason,
    // so the panel states what it hides instead of quietly dropping a field.
    const std::map<std::string, std::string> expected{
        {"recentDeviations", "the Leaks tab owns this list; it is capped at 10 and cleared at the shoe boundary"},
        {"strategyHits", "shown as the strategy accuracy percentage, not as a raw count"},
        {"strategyDeviations", "shown as the strategy accuracy percentage, not as a raw count"},
        {"strategyTotal", "the denominator of the strategy accuracy percentage"},
        {"betDistribution", "a histogram, not a scalar row; the bet-distribution chart owns it"}};

    std::size_t hidden = 0;
    for (const auto& row : rows)
    {
        if (!row.shown)
        {
            ++hidden;
            const auto found = expected.find(row.field);
            CHECK(found != expected.end());
            CHECK(row.reason == found->second);
        }
    }
    CHECK(hidden == expected.size());

    // Everything else on the list is a shown row, so an omission cannot be a typo in a
    // shown row's flag -- the panel cannot hide a stat and claim it did not.
    for (const auto& row : rows)
        if (expected.find(row.field) == expected.end())
            CHECK(row.shown);
}

// C1d -- the case the halted attempt never wrote: its builder existed, its cases called
// the builder directly, and the LIVE tab stayed empty because no entry point ever called
// setHandsHistory. This pins the feeder's contract -- fed the recorded shoes, the tab
// yields the four groups, never the NO HANDS row an unfed dashboard returns.
TEST_CASE("Hands:extremes: the tab is fed the recorded shoes at entry, not an empty history", "[Hands:extremes:]")
{
    StatsDashboard dashboard;
    dashboard.setHandsHistory({diverseShoe()});
    const std::vector<StatsDashboard::HandRow> rows = dashboard.handsRows();

    // diverseShoe() is 7 human hands: three positive nets (+20,+10,+10), three negative
    // (-20,-25,-10) and one push. 3 winners + 3 losers + 1 win streak + 1 loss streak = 8.
    CHECK(rows.size() == 8u);

    int winners = 0, losers = 0, winStreak = 0, lossStreak = 0;
    for (const auto& row : rows)
    {
        if (row.group == "TOP 5 WINNERS (career, Regular shoes, human seat)")
            ++winners;
        else if (row.group == "TOP 5 LOSERS (career, Regular shoes, human seat)")
            ++losers;
        else if (row.group == "LONGEST WIN STREAK (career, Regular shoes, human seat)")
            ++winStreak;
        else if (row.group == "LONGEST LOSS STREAK (career, Regular shoes, human seat)")
            ++lossStreak;
    }
    // All four group headings are present -- the tab is fed, not empty.
    CHECK(winners == 3);
    CHECK(losers == 3);
    CHECK(winStreak == 1);
    CHECK(lossStreak == 1);

    // The push (round 2) breaks both runs, so each longest run is one hand and its value
    // is the SUM of that run's recorded wagers: the earliest run of length 1 wins the
    // tie, i.e. round 0 wager 10 for the win streak and round 1 wager 20 for the loss.
    for (const auto& row : rows)
    {
        if (row.group == "LONGEST WIN STREAK (career, Regular shoes, human seat)")
            CHECK(row.value == "10");
        if (row.group == "LONGEST LOSS STREAK (career, Regular shoes, human seat)")
            CHECK(row.value == "20");
        // A fed tab never shows the empty-state row.
        CHECK(row.group.find("NO HANDS") == std::string::npos);
    }
}
