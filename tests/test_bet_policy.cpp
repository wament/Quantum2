//
// B4a: the BetPolicy seam -- Flat / Kelly / RekoRamp / BasicStrategyNoCount behind one pure interface, plus the
// separate StrategyPolicy axis (a label this round).
//
// This is an EXTRACTION round: the numbers below are the hand-computed values of the pre-extraction logic that lived
// in BasicStrategy::calculateKellyBet / calculateRekoBet and BettingHandler::calculateOptimalBet. Nothing here re-tunes
// the Kelly edge model, the Reko tiers, the table limits, the variance constant, or the Kelly fraction.
//
// Pure module (rule 7): the header has no SFML type, no Game&, no Deck&, no RNG, no filesystem, so this TU reaches it
// on its own. No simulation code exists here (that is B4b): no Simulator, no SimResult, no threading.
//
// Clamp order, asserted by name below: (1) floor to minBet, (2) cap to maxBet, (3) cap to bankroll when bankroll >= 0.
// bankroll < 0 means "no bankroll constraint".

#include <catch2/catch_all.hpp>
#include <string>

#include "BetPolicy.hpp"

// The extraction lock also reaches the pre-extraction entry points, so this TU pulls them in to prove they did not
// move.
#include "BasicStrategy.hpp"
#include "BettingHandler.hpp"

// ---------------------------------------------------------------------------
// The four policies price the exact hand-computed bets.
// ---------------------------------------------------------------------------

TEST_CASE("BetPolicy: Flat prices a fixed stake at every true count", "[Betting][Policy]")
{
    // stake <= 0 means "the table minimum"; a positive stake is returned as-is, count ignored.
    const Flat defaultStake;
    CHECK(defaultStake.betFor(9.9f, 10000, 10, 1000) == 10);
    CHECK(defaultStake.betFor(-6.0f, 10000, 10, 1000) == 10);
    CHECK(defaultStake.betFor(0.0f, 10000, 25, 1000) == 25); // the (raised) table minimum

    const Flat stake25(25);
    CHECK(stake25.betFor(9.9f, 10000, 10, 1000) == 25);
    CHECK(stake25.betFor(0.0f, 10000, 10, 1000) == 25);
    CHECK(stake25.betFor(-6.0f, 10000, 10, 1000) == 25);
}

TEST_CASE("BetPolicy: Kelly(fraction) prices the exact hand-computed bet", "[Betting][Policy]")
{
    // edge = 0.005*(TC-1) - 0.0005; f* = edge / BLACKJACK_VARIANCE; raw = fraction * f* * bankroll, truncated.
    const Kelly kellyThird(0.33f);
    CHECK(kellyThird.betFor(4.0f, 10000, 10, 100000) == 34); // edge 0.0145 -> 34.927 -> 34
    CHECK(kellyThird.betFor(2.0f, 50000, 10, 100000) == 54); // edge 0.0045 -> 54.197 -> 54
    CHECK(kellyThird.betFor(1.9f, 10000, 10, 1000) == 10);   // below the TC 2 threshold -> min

    // The default fraction is GameConfig::KELLY_FRACTION, so the default-constructed policy agrees.
    const Kelly defaultKelly;
    CHECK(defaultKelly.betFor(4.0f, 10000, 10, 100000) == 34);

    // A raw bet under the floor is the min clamp answering it.
    const Kelly halfKelly(0.5f);
    CHECK(halfKelly.betFor(3.0f, 2000, 10, 500) == 10); // raw 6 -> the min clamp
}

TEST_CASE("BetPolicy: RekoRamp prices the exact unit ramp", "[Betting][Policy]")
{
    // unit <= 0 means one unit = minBet, which is what the live Reko path always used.
    const RekoRamp ramp;
    CHECK(ramp.betFor(0.0f, 100000, 10, 1000) == 10);  // TC <= 0 -> 1 unit
    CHECK(ramp.betFor(-3.5f, 100000, 10, 1000) == 10); // negative -> 1 unit
    CHECK(ramp.betFor(0.1f, 100000, 10, 1000) == 20);  // 0 < TC < 2 -> 2 units
    CHECK(ramp.betFor(1.9f, 100000, 10, 1000) == 20);
    CHECK(ramp.betFor(2.0f, 100000, 10, 1000) == 30); // TC >= 2 -> floor(1 + TC) units
    CHECK(ramp.betFor(3.7f, 100000, 10, 1000) == 40);
    CHECK(ramp.betFor(49.0f, 100000, 10, 100) == 100); // 50 units capped by maxBet

    // An explicit spread unit (what #5 passes) scales the same ramp.
    const RekoRamp twentyUnit(20);
    CHECK(twentyUnit.betFor(0.0f, 100000, 10, 1000) == 20);
    CHECK(twentyUnit.betFor(2.4f, 100000, 10, 1000) == 60);
}

TEST_CASE("BetPolicy: BasicStrategyNoCount ignores the count and bets the floor", "[Betting][Policy]")
{
    // The baseline that measures what counting buys: always the table minimum.
    const BasicStrategyNoCount baseline;
    CHECK(baseline.betFor(9.9f, 10000, 10, 1000) == 10);
    CHECK(baseline.betFor(-6.0f, 10000, 10, 1000) == 10);
    CHECK(baseline.betFor(0.0f, 10000, 25, 1000) == 25);
}

// ---------------------------------------------------------------------------
// The three boundary rules, each asserted BY NAME.
// ---------------------------------------------------------------------------

TEST_CASE("BetPolicy boundary: never below MINIMUM_BET", "[Betting][Policy]")
{
    const Kelly kellyThird(0.33f);
    CHECK(kellyThird.betFor(1.9f, 10000, 10, 1000) == 10); // below the threshold -> the floor
    CHECK(kellyThird.betFor(2.0f, 10, 10, 1000) == 10);    // raw 0 -> the floor

    const RekoRamp ramp;
    CHECK(ramp.betFor(-3.5f, 100000, 10, 1000) == 10);

    const Flat defaultStake;
    CHECK(defaultStake.betFor(0.0f, 10000, 25, 1000) == 25); // stake 0 means the (raised) table minimum

    const BasicStrategyNoCount baseline;
    CHECK(baseline.betFor(0.0f, 10000, 25, 1000) == 25);
}

TEST_CASE("BetPolicy boundary: never above MAXIMUM_BET", "[Betting][Policy]")
{
    const Kelly fullKelly(1.0f);
    CHECK(fullKelly.betFor(10.0f, 1000000, 10, 100) == 100); // raw 32481 -> the max cap

    const RekoRamp ramp;
    CHECK(ramp.betFor(49.0f, 100000, 10, 100) == 100);

    const Flat bigStake(5000);
    CHECK(bigStake.betFor(0.0f, 100000, 10, 1000) == 1000);
}

TEST_CASE("BetPolicy boundary: never above bankroll", "[Betting][Policy]")
{
    // The bankroll drives the Kelly FORMULA, so a raw bet above it is what the cap answers; a raw bet below it
    // stands untouched. Full Kelly sizes at ~3.2% of the bankroll, so a larger multiplier is what makes the
    // bankroll cap bind.
    const Kelly hundredKelly(100.0f); // a deliberately oversized multiplier: it only makes the raw bet big
    CHECK(hundredKelly.betFor(10.0f, 50, 10, 1000) == 50);     // raw 162 -> max 1000 -> bankroll 50
    CHECK(hundredKelly.betFor(10.0f, 5000, 10, 100000) == 5000); // raw 16240 -> bankroll 5000
    CHECK(hundredKelly.betFor(10.0f, 5000, 10, 1000) == 1000);   // raw 16240 -> the max cap, bankroll not binding

    const RekoRamp ramp;
    CHECK(ramp.betFor(3.7f, 25, 10, 1000) == 25); // 4 units = 40 -> bankroll 25

    const Flat bigStake(500);
    CHECK(bigStake.betFor(0.0f, 200, 10, 1000) == 200);

    // bankroll < 0 is the documented "no bankroll constraint" convention.
    CHECK(bigStake.betFor(0.0f, -1, 10, 1000) == 500);
}

TEST_CASE("BetPolicy: the clamp order is min then max then bankroll, and bankroll-last can go below the minimum",
          "[Betting][Policy]")
{
    // The degenerate boundary: bankroll < minBet. The bankroll cap is LAST, so the answer is the bankroll --
    // below the table minimum, because you cannot bet money you do not have.
    CHECK(Kelly(1.0f).betFor(10.0f, 5, 10, 100) == 5);
    CHECK(Flat(50).betFor(0.0f, 5, 10, 100) == 5);
    CHECK(RekoRamp().betFor(0.0f, 5, 10, 100) == 5);
    CHECK(BasicStrategyNoCount().betFor(0.0f, 5, 10, 100) == 5);

    // The order is visible: max binds before the bankroll does.
    CHECK(Flat(5000).betFor(0.0f, 300, 10, 100) == 100); // raw 5000 -> max 100 -> bankroll 300 not binding
}

// ---------------------------------------------------------------------------
// The strategy axis is a SEPARATE axis: it never reaches the bet.
// ---------------------------------------------------------------------------

// betFor() takes no StrategyPolicy argument, so the axis CANNOT reach the bet -- that is the proof, and this helper
// only spells the intent: price a bet "under" a strategy policy and show the answer is the plain betFor() answer.
static int betUnderStrategy(const BetPolicy& policy, StrategyPolicy axis, float trueCount, int bankroll, int minBet,
                           int maxBet)
{
    (axis); // Deliberately unused: StrategyPolicy is a label this round, with no deviation tables to consult.
    return policy.betFor(trueCount, bankroll, minBet, maxBet);
}

TEST_CASE("BetPolicy: the strategy axis (BasicOnly vs CountAwareDeviations) changes no bet", "[Betting][Policy]")
{
    CHECK(std::string(strategyPolicyName(StrategyPolicy::BasicOnly)) == "BasicOnly");
    CHECK(std::string(strategyPolicyName(StrategyPolicy::CountAwareDeviations)) == "CountAwareDeviations");

    const Kelly kellyThird(0.33f);
    const RekoRamp ramp;
    const Flat stake25(25);
    const BasicStrategyNoCount baseline;

    // For each policy, the bet is identical under either axis value.
    CHECK(betUnderStrategy(kellyThird, StrategyPolicy::BasicOnly, 4.0f, 10000, 10, 1000)
          == betUnderStrategy(kellyThird, StrategyPolicy::CountAwareDeviations, 4.0f, 10000, 10, 1000));
    CHECK(betUnderStrategy(ramp, StrategyPolicy::BasicOnly, 3.7f, 10000, 10, 1000)
          == betUnderStrategy(ramp, StrategyPolicy::CountAwareDeviations, 3.7f, 10000, 10, 1000));
    CHECK(betUnderStrategy(stake25, StrategyPolicy::BasicOnly, 4.0f, 10000, 10, 1000)
          == betUnderStrategy(stake25, StrategyPolicy::CountAwareDeviations, 4.0f, 10000, 10, 1000));
    CHECK(betUnderStrategy(baseline, StrategyPolicy::BasicOnly, 4.0f, 10000, 10, 1000)
          == betUnderStrategy(baseline, StrategyPolicy::CountAwareDeviations, 4.0f, 10000, 10, 1000));

    // And the axis is independent of the policy identity: each policy still prices its own bet.
    CHECK(betUnderStrategy(kellyThird, StrategyPolicy::CountAwareDeviations, 4.0f, 10000, 10, 1000) == 34);
    CHECK(betUnderStrategy(ramp, StrategyPolicy::BasicOnly, 3.7f, 10000, 10, 1000) == 40);
    CHECK(betUnderStrategy(stake25, StrategyPolicy::BasicOnly, 4.0f, 10000, 10, 1000) == 25);
    CHECK(betUnderStrategy(baseline, StrategyPolicy::BasicOnly, 4.0f, 10000, 10, 1000) == 10);
}

TEST_CASE("BetPolicy extraction: the seam reproduces BettingHandler's and BasicStrategy's pre-extraction numbers",
          "[Betting][Policy]")
{
    // The regression lock at the seam: the wrappers and the old call path must agree with the policies exactly.
    // The Kelly wrapper keeps the bankroll as a FORMULA input, so betFor() with a bankroll at least minBet is the
    // same answer -- that is what proves the extraction moved no number.
    CHECK(Kelly(0.33f).betFor(2.0f, 50000, 10, 100000) == BasicStrategy::calculateKellyBet(2.0f, 0.33f, 50000, 10, 100000));
    CHECK(Kelly(0.33f).betFor(4.0f, 10000, 10, 100000) == BasicStrategy::calculateKellyBet(4.0f, 0.33f, 10000, 10, 100000));
    CHECK(Kelly(0.33f).betFor(1.9f, 10000, 10, 1000) == BasicStrategy::calculateKellyBet(1.9f, 0.33f, 10000, 10, 1000));
    CHECK(Kelly(1.0f).betFor(10.0f, 1000000, 10, 100) == BasicStrategy::calculateKellyBet(10.0f, 1.0f, 1000000, 10, 100));
    CHECK(RekoRamp(10).betFor(2.4f, -1, 10, 100000) == BasicStrategy::calculateRekoBet(2.4f, 10, 10, 100000));
    CHECK(RekoRamp(10).betFor(3.7f, -1, 10, 100) == BasicStrategy::calculateRekoBet(3.7f, 10, 10, 100));
    CHECK(RekoRamp().betFor(0.0f, -1, 10, 1000) == BasicStrategy::calculateRekoBet(0.0f, 10, 10, 1000));
    CHECK(RekoRamp().betFor(49.0f, -1, 10, 100) == BasicStrategy::calculateRekoBet(49.0f, 10, 10, 100));

    // The wrappers' own clamp pair, spelled through the seam's shared clamp: identical answer, so the wrapper is a
    // wrapper and not a rewrite.
    CHECK(clampBet(Kelly(0.33f).rawBetFor(2.0f, 50000, 10), 10, 100000, -1) == 54);
    CHECK(clampBet(Kelly(1.0f).rawBetFor(10.0f, 1000000, 10), 10, 100, -1) == 100);
    CHECK(clampBet(RekoRamp(10).rawBetFor(2.4f, -1, 10), 10, 100000, -1) == 30);

    // BettingHandler's own path: the counting-style overload must still price the policy's numbers.
    BettingHandler betting;
    CHECK(betting.calculateOptimalBet(2.4f, 0.33f, 100000, 10, 100000, BasicStrategy::CountingStyle::REKO)
          == RekoRamp().betFor(2.4f, -1, 10, 100000));
    CHECK(betting.calculateOptimalBet(2.0f, 0.33f, 50000, 10, 100000, BasicStrategy::CountingStyle::HI_LO)
          == Kelly(0.33f).betFor(2.0f, 50000, 10, 100000));

    // The policy-taking overload drives the same seam directly.
    const Kelly kellyThird(0.33f);
    CHECK(betting.calculateOptimalBet(4.0f, kellyThird, 10000, 10, 100000) == 34);
    const RekoRamp ramp;
    CHECK(betting.calculateOptimalBet(3.7f, ramp, 100000, 10, 1000) == 40);
    const Flat stake25(25);
    CHECK(betting.calculateOptimalBet(9.9f, stake25, 10000, 10, 1000) == 25);
    const BasicStrategyNoCount baseline;
    CHECK(betting.calculateOptimalBet(9.9f, baseline, 10000, 10, 1000) == 10);

    // The identity list is stable and named.
    CHECK(std::string(betPolicyName(BetPolicyId::Flat)) == "Flat");
    CHECK(std::string(betPolicyName(BetPolicyId::Kelly)) == "Kelly");
    CHECK(std::string(betPolicyName(BetPolicyId::RekoRamp)) == "RekoRamp");
    CHECK(std::string(betPolicyName(BetPolicyId::BasicStrategyNoCount)) == "BasicStrategyNoCount");
    CHECK(Kelly(0.33f).id() == BetPolicyId::Kelly);
    CHECK(RekoRamp().id() == BetPolicyId::RekoRamp);
    CHECK(Flat(25).id() == BetPolicyId::Flat);
    CHECK(BasicStrategyNoCount().id() == BetPolicyId::BasicStrategyNoCount);
}