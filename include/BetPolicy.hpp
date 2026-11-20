//
// BetPolicy (Feature): the betting-sizing seam.
//
// This is an EXTRACTION, not a rewrite: the four pricing rules below are the logic that used to live scattered across
// BettingHandler::calculateOptimalBet and BasicStrategy::calculateKellyBet / calculateRekoBet. Every number is
// byte-for-byte the pre-extraction value; nothing here "improves" the Kelly edge model, the Reko tiers,
// Constants::MINIMUM_BET / Constants::MAXIMUM_BET, Constants::BLACKJACK_VARIANCE, or GameConfig::KELLY_FRACTION.
//
// Pure module (rule 7): no SFML type, no Game&, no Deck&, no RNG, no filesystem, no I/O. A test translation unit can
// reach this header on its own, which is what makes each policy directly unit-testable. This module touches no RNG at
// all (rule 3): it never seeds, shuffles, or draws anything.
//
// The seam's shape (from the Simulation Lab design notes): betFor(trueCount, bankroll, minBet, maxBet).
// B4b (the Lab) consumes it by constructing a policy directly or through
// BettingHandler::calculateOptimalBet(trueCount, const BetPolicy&, bankroll, minBet, maxBet).
//
// ---------------------------------------------------------------------------
// Policy identity list -- the list #5 and #9 extend. New policies are APPENDED to BetPolicyId, never inserted, and
// any range bound names the LAST value. Each entry: id, betPolicyName string, constructor arguments.
//   Flat                 "Flat"                   explicit Flat(int stake = 0)
//   Kelly                "Kelly"                  explicit Kelly(float fraction = 0.33f)
//   RekoRamp             "RekoRamp"               explicit RekoRamp(int unit = 0)
//   BasicStrategyNoCount "BasicStrategyNoCount"   no arguments
// ---------------------------------------------------------------------------
//
// Clamp order, shared by every policy and defined once in src/BetPolicy.cpp:
//   (1) floor to minBet, (2) cap to maxBet, (3) cap to bankroll when bankroll >= 0.
// The bankroll cap is LAST on purpose: you cannot bet money you do not have, so with bankroll < minBet the result is
// the bankroll, i.e. BELOW the table minimum. A caller that must honour the felt floor has to check it (the live
// escrow is Game::confirmBet). bankroll < 0 means "no bankroll constraint" -- that is the convention the
// BasicStrategy compatibility wrappers pass, which is why every pre-extraction number is unchanged.
//
// NOT in this seam, so nobody looks for them here: Player's progressive strategies (Fibonacci / Paroli /
// Martingale) size off internal state (Player::calculateNextBet), not the true count.

#pragma once

enum class BetPolicyId
{
    Flat,
    Kelly,
    RekoRamp,
    BasicStrategyNoCount
};

// Display name for a policy. ASCII only. Used by the Lab's run header and by any future UI row.
const char* betPolicyName(BetPolicyId policy);

// ---------------------------------------------------------------------------
// The seam's bankroll has TWO roles, and they are spelled apart on purpose:
//   * the Kelly FORMULA input -- how much money there is to size a bet off;
//   * the third CLAMP -- never bet more than you have.
// A caller that wants the sizing WITHOUT the third clamp (the pre-extraction BasicStrategy entry points, whose felt
// floor is escrowed by Game::confirmBet) uses the unbounded form below: the formula keeps the real bankroll, the
// clamp is told "no bankroll constraint". Passing -1 as the bankroll to betFor instead would feed -1 into the
// formula too, which prices every Kelly bet at the minimum -- a defect, not a shortcut.
// ---------------------------------------------------------------------------

// The shared clamp, in the documented order: (1) floor to minBet, (2) cap to maxBet,
// (3) cap to bankroll when bankroll >= 0. bankroll < 0 means "no bankroll constraint".
// Defined once, in src/BetPolicy.cpp, and used by every policy AND by the BasicStrategy compatibility wrappers,
// which clamp with bankroll = -1 so the pre-extraction pair [minBet, maxBet] is all they ever applied.
int clampBet(int wager, int minBet, int maxBet, int bankroll);

// The abstract pricing seam. betFor is pure: same arguments, same answer, no state touched.
//
// rawBetFor is the SAME policy's wager BEFORE the clamp -- the formula half, spelled out so a caller can keep the
// bankroll as a FORMULA input while declining the third clamp. betFor() is exactly
// clampBet(rawBetFor(tc, bankroll, minBet), minBet, maxBet, bankroll).
//
// Why that matters: the pre-extraction entry points (BasicStrategy::calculateKellyBet / calculateRekoBet, and through
// them Player, ReplayView, RoundEngine, InputHandler, Game) clamped only to [minBet, maxBet] -- the bankroll never
// capped them; the felt floor is escrowed by Game::confirmBet. So those wrappers price rawBetFor() and clamp with
// bankroll = -1. Passing -1 to betFor instead would feed -1 into the Kelly formula too, pricing every bet at the
// minimum -- a defect, not a shortcut.
//
// rawBetFor takes minBet because two policies' defaults are defined in terms of it ("stake <= 0 means the table
// minimum", "unit <= 0 means one unit = the minimum"); the returned wager is still unclamped.
class BetPolicy
{
  public:
    virtual ~BetPolicy() = default;
    virtual int rawBetFor(float trueCount, int bankroll, int minBet) const = 0;
    virtual int betFor(float trueCount, int bankroll, int minBet, int maxBet) const = 0;
    virtual BetPolicyId id() const = 0;
};

// Flat: a fixed stake, the count ignored. This is what BettingStrategy::Flat's base bet maps to.
// stake <= 0 means "the table minimum".
class Flat : public BetPolicy
{
  public:
    explicit Flat(int stake = 0);
    int rawBetFor(float trueCount, int bankroll, int minBet) const override;
    int betFor(float trueCount, int bankroll, int minBet, int maxBet) const override;
    BetPolicyId id() const override;

  private:
    int stake_;
};

// Kelly: the extracted BasicStrategy::calculateKellyBet body. fraction is the Kelly multiplier
// (0.0-1.0 = 0% to full Kelly); the default is GameConfig::KELLY_FRACTION.
class Kelly : public BetPolicy
{
  public:
    explicit Kelly(float fraction = 0.33f);
    int rawBetFor(float trueCount, int bankroll, int minBet) const override;
    int betFor(float trueCount, int bankroll, int minBet, int maxBet) const override;
    BetPolicyId id() const override;

  private:
    float fraction_;
};

// RekoRamp: the extracted BasicStrategy::calculateRekoBet body. unit is the spread unit;
// unit <= 0 means "one unit = minBet", which is what the live Reko path always used.
class RekoRamp : public BetPolicy
{
  public:
    explicit RekoRamp(int unit = 0);
    int rawBetFor(float trueCount, int bankroll, int minBet) const override;
    int betFor(float trueCount, int bankroll, int minBet, int maxBet) const override;
    BetPolicyId id() const override;

  private:
    int unit_;
};

// BasicStrategyNoCount: the baseline that measures what counting buys. Always the table minimum, count ignored.
class BasicStrategyNoCount : public BetPolicy
{
  public:
    BasicStrategyNoCount() = default;
    int rawBetFor(float trueCount, int bankroll, int minBet) const override;
    int betFor(float trueCount, int bankroll, int minBet, int maxBet) const override;
    BetPolicyId id() const override;
};

// ---------------------------------------------------------------------------
// The STRATEGY axis -- deliberately SEPARATE from the betting axis, so a run can price bets like a counter while
// playing basic strategy, which is what makes "the cost of counting" measurable.
//
// LABEL ONLY this round: no deviation tables exist and getRecommendedAction's behaviour is unchanged, so
// CountAwareDeviations is a name, not a playing strength. B4b cannot measure a count-aware playing strength until
// someone writes those tables. Asserted in tests/test_bet_policy.cpp: this axis never reaches the bet, i.e.
// betFor(tc, bankroll, min, max) is identical under both values.
// ---------------------------------------------------------------------------
enum class StrategyPolicy
{
    BasicOnly,
    CountAwareDeviations
};

const char* strategyPolicyName(StrategyPolicy strategy);