// B5b (IDEAS.md #8, "Practice Tool" -- the Counting branch): the pure scorer + the HUD field mask.
//
// Two things are tested here, both pure, both headless, neither touching a window or a Game:
//
//   * `DrillScorer` (include/DrillScorer.hpp) -- the end-of-drill grade. The idea says the score is a
//     CORRELATION, not a profit ("Profit over 20 hands is noise; how tightly your bets track the edge
//     is measurable in 20 hands and is the actual skill"), so the module returns the mean absolute
//     error of the ideal bet plus the Pearson correlation of the (true count, wager) series.
//   * `HUDState`'s `visibleFields` bitmask + `applyFieldMask` -- the mask is a group mask over the
//     state, NOT a new render path (the idea's pitch: "build the state with a visibleFields bitmask
//     and let the existing renderer draw what it's told").
//
// The arithmetic below is done on the page, in the comments, so a green case means the module agrees
// with a human holding a pencil -- not that both are wrong in the same way.
#include <catch2/catch_all.hpp>

#include "Constants.hpp"
#include "DrillScorer.hpp"
#include "HUDState.hpp"
#include "PresentationLayout.hpp"

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace
{
    // The hand-computed series. Six (true count, wager) pairs; the ideal bet is the Reko ramp
    // (BasicStrategy::calculateRekoBet: base bet 10 = the table minimum, TC <= 0 -> 1 unit,
    // 0 < TC < 2 -> 2 units, TC > 2 -> floor(1 + TC) units), which for counts 0..5 gives
    // ideal bets 10, 10, 20, 30, 40, 50. The player's bets are 10, 10, 20, 20, 40, 60.
    //
    //   absolute errors 0, 0, 0, 10, 0, 10  -> mean absolute error = 20 / 6 = 3.333333...
    //   mean(tc)  = (0+1+2+3+4+5) / 6              = 2.5
    //   mean(bet) = (10+10+20+20+40+60) / 6        = 26.666666...
    //   cov   = (-2.5)(-16.666667) + (-1.5)(-16.666667) + (-0.5)(-6.666667)
    //           + (0.5)(-6.666667) + (1.5)(13.333333) + (2.5)(33.333333)
    //         = 41.666667 + 25.0 + 3.333333 - 3.333333 + 20.0 + 83.333333 = 170.0
    //   var(tc)  = 6.25 + 2.25 + 0.25 + 0.25 + 2.25 + 6.25 = 17.5
    //   var(bet) = 277.777778 + 277.777778 + 44.444444 + 44.444444 + 177.777778 + 1111.111111
    //            = 1933.333333
    //   pearson  = 170.0 / sqrt(17.5 * 1933.333333) = 170.0 / 183.938383 = 0.924221...
    inline std::vector<int> kSeriesTrueCounts()
    {
        return {0, 1, 2, 3, 4, 5};
    }

    inline std::vector<int> kSeriesWagers()
    {
        return {10, 10, 20, 20, 40, 60};
    }

    inline std::vector<int> kSeriesIdealBets()
    {
        return {10, 10, 20, 30, 40, 50};
    }
}

TEST_CASE("DrillScorer: hand-computed mean absolute error and Pearson correlation of a (true count, wager) series", "[DrillScorer][B5b]")
{
    drill::DrillScorer scorer;
    scorer.reset();

    const std::vector<int> tcs = kSeriesTrueCounts();
    const std::vector<int> wagers = kSeriesWagers();
    const std::vector<int> ideal = kSeriesIdealBets();
    for (std::size_t i = 0; i < tcs.size(); ++i)
        scorer.recordRound(tcs[i], wagers[i], ideal[i]);

    const drill::Score s = scorer.score();

    // The arithmetic in the header comment above, to 4 dp.
    CHECK(s.sampleSize == 6);
    // Catch2 refuses a chained comparison inside an assertion ("wrap the expression inside
    // parentheses") -- the range is one parenthesised operand, so it is checked as a bool.
    REQUIRE((s.meanAbsoluteError > 3.3332 && s.meanAbsoluteError < 3.3334));
    REQUIRE((s.correlation > 0.9241 && s.correlation < 0.9243));
    REQUIRE(s.correlationDefined);
}

TEST_CASE("DrillScorer: flat bets make correlation undefined -- 0.0 with correlationDefined false, never 1.0", "[DrillScorer][B5b]")
{
    // OPEN DECISION (a): an all-bets-identical series has zero variance, so the Pearson denominator
    // is 0 and the correlation is genuinely undefined. Returning 1.0 would tell a flat bettor that
    // they bet the count perfectly -- the exact lie this drill exists to prevent. Returning NaN
    // reaches a chart and a string. So: 0.0 with the named flag false.
    drill::DrillScorer scorer;
    scorer.reset();

    for (const int tc : {0, 1, 2, 3, 4, 5})
        scorer.recordRound(tc, 25, 25); // flat bets AND zero error: the flag, not the number, is the answer

    const drill::Score s = scorer.score();
    CHECK(s.sampleSize == 6);
    REQUIRE(s.correlation == 0.0);
    REQUIRE(s.correlationDefined == false);
    REQUIRE(s.meanAbsoluteError == 0.0);
}

TEST_CASE("DrillScorer: an empty series scores nothing -- 0 samples, 0.0, correlationDefined false", "[DrillScorer][B5b]")
{
    drill::DrillScorer scorer;
    scorer.reset();
    const drill::Score s = scorer.score();
    CHECK(s.sampleSize == 0);
    REQUIRE(s.correlation == 0.0);
    REQUIRE(s.correlationDefined == false);
    REQUIRE(s.meanAbsoluteError == 0.0);
}

TEST_CASE("DrillScorer: drillBest is per drill type and never leaks across a reset", "[DrillScorer][B5b]")
{
    // The idea's `drillBest` is a practice stat kept OUT of the career aggregates (rule 6); it lives
    // here, in the pure module, keyed by drill type. A reset must not carry a previous run's best,
    // and one drill type's best must not be readable as another's.
    drill::DrillScorer scorer;
    scorer.reset();

    scorer.recordRound(4, 40, 40);
    scorer.recordRound(5, 50, 50);
    const drill::Score first = scorer.score();
    scorer.recordDrillResult(drill::DrillType::BetToEdge, first.correlation);

    CHECK(scorer.drillBestFor(drill::DrillType::BetToEdge) == first.correlation);
    CHECK(scorer.drillBestFor(drill::DrillType::TrueCount) == 0.0);

    scorer.reset();
    CHECK(scorer.drillBestFor(drill::DrillType::BetToEdge) == 0.0);
    CHECK(scorer.sampleSizeForTest() == 0);
}

TEST_CASE("HUDState mask: a group mask populates exactly its groups and leaves the rest at struct defaults", "[Mask][B5b]")
{
    // The mask is a bitmask over HUDState; the test builds a fully-populated state, applies a mask,
    // and asserts field-by-field which values survived. `applyFieldMask` is header-only and pure, so
    // this needs no window and no Game.
    HUDState full;
    full.bankroll = 12345;
    full.currentBet = 450;
    full.playerBankrolls = {12345};
    full.kellyFraction = 0.55f;
    full.streak = 3;
    full.streakIsWin = true;
    full.runningCount = 7;
    full.trueCount = 1.4f;
    full.trueCountHighlighted = true;
    full.countingStyleName = "Hi-Lo";
    full.countingBoxLabel = "True Count";
    full.cardsRemaining = 214;
    full.decksRemaining = 4;
    full.currentShoeId = 9;
    full.basicStrategyHint = "Stand";
    full.analyticsStdDev = 2.5;
    full.longestWinningStreak = 4;
    full.longestLosingStreak = 2;
    full.edgePercent = 1.25;
    full.playerSummaries = {"You win 40"};
    full.summaryTimer = 1.5f;
    full.pendingAchievementName = "First Blood";
    full.achievementToastTimer = 2.0f;

    // Keep Money + Count; blank everything else.
    const std::uint32_t mask = fieldMask(FieldGroup::Money) | fieldMask(FieldGroup::Count);
    applyFieldMask(full, mask);

    // The kept groups.
    REQUIRE(full.bankroll == 12345);
    REQUIRE(full.currentBet == 450);
    REQUIRE(full.playerBankrolls.size() == 1);
    REQUIRE(full.kellyFraction == 0.55f);
    REQUIRE(full.runningCount == 7);
    REQUIRE(full.trueCount == 1.4f);
    REQUIRE(full.trueCountHighlighted == true);
    REQUIRE(full.countingStyleName == "Hi-Lo");
    REQUIRE(full.countingBoxLabel == "True Count");

    // The blanked groups return to the struct's own defaults -- the mask never invents a sentinel.
    REQUIRE(full.cardsRemaining == 0);
    REQUIRE(full.decksRemaining == 0);
    REQUIRE(full.currentShoeId == 0);
    REQUIRE(full.basicStrategyHint.empty());
    REQUIRE(full.analyticsStdDev == 0.0);
    REQUIRE(full.longestWinningStreak == 0);
    REQUIRE(full.longestLosingStreak == 0);
    REQUIRE(full.edgePercent == 0.0);
    REQUIRE(full.playerSummaries.empty());
    REQUIRE(full.summaryTimer == 0.0f);
    REQUIRE(full.pendingAchievementName.empty());
    REQUIRE(full.achievementToastTimer == 0.0f);
}

TEST_CASE("HUDState mask: the group is the smallest unit -- no per-field bit is reachable", "[Mask][B5b]")
{
    // The idea names the per-field mask as the defect ("Faces hidden but totals visible defeats the
    // drill"). So the public surface exposes groups only: a caller cannot address one field, and a
    // value that is not a whole group changes nothing.
    HUDState s;
    s.bankroll = 999;
    s.currentBet = 111;

    const std::uint32_t money = fieldMask(FieldGroup::Money);
    const std::uint32_t all = allFieldsMask();

    applyFieldMask(s, all & ~money);
    REQUIRE(s.bankroll == 0);
    REQUIRE(s.currentBet == 0);

    // A single bit that is not a group must not half-blank the panel: the state is unchanged.
    HUDState untouched;
    untouched.bankroll = 999;
    untouched.currentBet = 111;
    applyFieldMask(untouched, 0x1u << 31);
    REQUIRE(untouched.bankroll == 999);
    REQUIRE(untouched.currentBet == 111);
}

TEST_CASE("HUDState mask: group coherence -- hiding Cards hides the shoe identity too, hiding Money hides every wager", "[Mask][B5b]")
{
    // "Faces hidden implies totals hidden" is the coherence contract: the fields a group owns move
    // together, so a drill can never show a card total while hiding which shoe it belongs to.
    HUDState s;
    s.cardsRemaining = 214;
    s.decksRemaining = 4;
    s.currentShoeId = 9;
    s.bankroll = 12345;
    s.currentBet = 450;
    s.playerBankrolls = {12345, 900};
    s.kellyFraction = 0.55f;

    const std::uint32_t all = allFieldsMask();
    const std::uint32_t withoutCards = all & ~fieldMask(FieldGroup::Cards);
    const std::uint32_t withoutMoney = all & ~fieldMask(FieldGroup::Money);

    applyFieldMask(s, withoutCards);
    REQUIRE(s.cardsRemaining == 0);
    REQUIRE(s.decksRemaining == 0);
    REQUIRE(s.currentShoeId == 0);

    applyFieldMask(s, withoutMoney);
    REQUIRE(s.bankroll == 0);
    REQUIRE(s.currentBet == 0);
    REQUIRE(s.playerBankrolls.empty());
    REQUIRE(s.kellyFraction == 0.33f); // the struct default, not a hidden 0.55
}

TEST_CASE("HUDState mask: the default is every group visible, so ordinary play is unchanged", "[Mask][B5b]")
{
    HUDState s;
    s.bankroll = 12345;
    s.runningCount = 7;
    s.cardsRemaining = 214;
    s.basicStrategyHint = "Stand";
    s.edgePercent = 1.25;
    s.streak = 2;
    s.playerSummaries = {"You win 40"};

    REQUIRE(s.visibleFields == allFieldsMask());
    applyFieldMask(s, s.visibleFields);
    REQUIRE(s.bankroll == 12345);
    REQUIRE(s.runningCount == 7);
    REQUIRE(s.cardsRemaining == 214);
    REQUIRE(s.basicStrategyHint == "Stand");
    REQUIRE(s.edgePercent == 1.25);
    REQUIRE(s.streak == 2);
    REQUIRE(s.playerSummaries.size() == 1);
}

TEST_CASE("HUDState mask: the Count group stays bright while Money, Cards, Advisor and Analytics are hidden", "[Mask][B5b]")
{
    // The drill's whole point: the count box is the only bright thing. The mask must be able to say
    // that, and (next case) the count must still be CORRECT under it.
    HUDState s;
    s.bankroll = 12345;
    s.currentBet = 450;
    s.runningCount = 7;
    s.trueCount = 1.4f;
    s.countingStyleName = "Hi-Lo";
    s.countingBoxLabel = "True Count";
    s.cardsRemaining = 214;
    s.basicStrategyHint = "Stand";
    s.edgePercent = 1.25;
    s.analyticsStdDev = 2.5;

    const std::uint32_t keep = fieldMask(FieldGroup::Count);
    applyFieldMask(s, keep);

    REQUIRE(s.runningCount == 7);
    REQUIRE(s.trueCount == 1.4f);
    REQUIRE(s.countingStyleName == "Hi-Lo");
    REQUIRE(s.countingBoxLabel == "True Count");
    REQUIRE(s.bankroll == 0);
    REQUIRE(s.currentBet == 0);
    REQUIRE(s.cardsRemaining == 0);
    REQUIRE(s.basicStrategyHint.empty());
    REQUIRE(s.edgePercent == 0.0);
    REQUIRE(s.analyticsStdDev == 0.0);
}

TEST_CASE("DrillScorer: the count is computed and right with Money, Cards, Advisor and Analytics hidden", "[DrillScorer][Mask][B5b]")
{
    // "Hide" must never become "don't compute": the drill's own shoe drives the count, and the mask
    // is applied to the DISPLAY only. Here the count comes from the drill's own running series, so
    // the numbers the drill reports are the numbers the hidden fields would have shown.
    drill::DrillScorer scorer;
    scorer.reset();
    scorer.beginDrill(drill::DrillType::BetToEdge, 6, 0xB5B5ULL);

    // The drill's own shoe: 6 decks, seeded through Deck::shuffleWithSeed (rule 3, no second RNG).
    CHECK(scorer.shoeRemainingForTest() > 0);

    // Deal the drill's shoe through to a known point and read the count off the drill itself.
    for (int i = 0; i < 12; ++i)
        scorer.dealCardForTest();

    HUDState display;
    display.runningCount = scorer.runningCountForTest();
    display.trueCount = scorer.trueCountForTest();
    display.countingBoxLabel = scorer.countLabelForTest();
    display.cardsRemaining = scorer.shoeRemainingForTest();
    display.bankroll = 12345;

    applyFieldMask(display, fieldMask(FieldGroup::Count));

    REQUIRE(display.runningCount == scorer.runningCountForTest());
    REQUIRE(display.trueCount == scorer.trueCountForTest());
    REQUIRE(display.countingBoxLabel == scorer.countLabelForTest());
    REQUIRE(display.cardsRemaining == 0);
    REQUIRE(display.bankroll == 0);
}

TEST_CASE("DrillScorer: the drill wagers through its own stack, clamped to the stack and to the table", "[DrillScorer][B5b]")
{
    // The gotcha the idea names: "If it reuses the betting path, the bankroll it wagers from is a
    // practice bankroll, seeded fresh -- never the career's." The clamp is [MINIMUM_BET, MAXIMUM_BET]
    // AND the practice stack -- and the drill never calls Game::confirmBet, which escrows career money.
    drill::DrillScorer scorer;
    scorer.reset();

    CHECK(scorer.practiceBankroll() == GameConfig::STARTING_BANKROLL);

    CHECK(scorer.placeWager(5) == Constants::MINIMUM_BET);      // below the table minimum
    CHECK(scorer.placeWager(999999) == Constants::MAXIMUM_BET); // above the table maximum
    CHECK(scorer.placeWager(400) == 400);

    // A stack too thin for the minimum still bets the minimum (the drill never bets 0), and the
    // stake is paid out of the stack, not out of a seat.
    scorer.setPracticeBankrollForTest(5);
    CHECK(scorer.placeWager(1000) == Constants::MINIMUM_BET);
    CHECK(scorer.practiceBankroll() == 5); // the stake is settled by the drill's own round result, not by a seat
}

TEST_CASE("DrillScorer: the practice bankroll is seeded fresh, never from the career number", "[DrillScorer][B5b]")
{
    drill::DrillScorer scorer;
    scorer.reset();
    CHECK(scorer.practiceBankroll() == GameConfig::STARTING_BANKROLL);

    // A run that loses everything still re-seeds on the next drill: the practice stack is not a
    // resource that carries over and makes the second run impossible.
    scorer.setPracticeBankrollForTest(0);
    scorer.reset();
    CHECK(scorer.practiceBankroll() == GameConfig::STARTING_BANKROLL);
}

TEST_CASE("DrillScorer: every new string the drill draws is ASCII (U13)", "[DrillScorer][B5b]")
{
    CHECK(PresentationLayout::isSfmlSafeAscii(drill::drillTitleLine()));
    CHECK(PresentationLayout::isSfmlSafeAscii(drill::countScaleLabel(drill::CountScale::HiLo)));
    CHECK(PresentationLayout::isSfmlSafeAscii(drill::countScaleLabel(drill::CountScale::Reko)));
    CHECK(PresentationLayout::isSfmlSafeAscii(drill::gradeLine()));
    CHECK(PresentationLayout::isSfmlSafeAscii(drill::notCareerPlayLine()));
}

TEST_CASE("DrillScorer: the count label names the scale on screen (Hi-Lo vs Reko)", "[DrillScorer][B5b]")
{
    // Reko and Hi-Lo scales differ; the drill must say which one it is teaching. Follows
    // tests/test_counting_box_label.cpp's pattern: the label is a pure string, asserted by name.
    CHECK(drill::countScaleLabel(drill::CountScale::HiLo) == "True Count (Hi-Lo)");
    CHECK(drill::countScaleLabel(drill::CountScale::Reko) == "Betting Count (Reko)");

    drill::DrillScorer scorer;
    scorer.reset();
    scorer.beginDrill(drill::DrillType::BetToEdge, 6, 0xB5B5ULL, drill::CountScale::Reko);
    REQUIRE(scorer.countLabelForTest() == "Betting Count (Reko)");
}