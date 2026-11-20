//
// BetPolicy (Feature): the betting-sizing seam -- see include/BetPolicy.hpp for the policy identity list and the
// contract this file implements.
//
// Extraction, not rewrite: the bodies below are the logic that lived in BasicStrategy::calculateKellyBet and
// BasicStrategy::calculateRekoBet, moved here so those become thin wrappers and no betting formula is duplicated
// anywhere. The numbers must not move; nothing here re-tunes the Kelly edge model, the Reko tiers, the table limits,
// the variance constant, or the Kelly fraction.
//
// Pure module (rule 7): no SFML type, no Game&, no Deck&, no RNG, no filesystem, no I/O.

#include "BetPolicy.hpp"

// Constants.hpp is include-free (it leans on the standard library being pulled in by its includers, e.g.
// nlohmann/json.hpp via GameRules.hpp); a standalone TU therefore names the header it needs up front.
#include <cstddef>
#include "Constants.hpp"

#include <algorithm>
#include <cmath>

// The ONE clamp every policy shares, in the documented order:
//   (1) floor to minBet, (2) cap to maxBet, (3) cap to bankroll when bankroll >= 0.
// bankroll < 0 means "no bankroll constraint" -- the convention the BasicStrategy compatibility wrappers use,
// which is why every pre-extraction number is unchanged.
//
// The bankroll cap is LAST on purpose: you cannot bet money you do not have, so with bankroll < minBet the
// result is the bankroll, i.e. below the table minimum. Callers that must honour the felt floor check it
// themselves (the live escrow is Game::confirmBet).
//
// External linkage on purpose: the BasicStrategy compatibility wrappers clamp through this same function with
// bankroll = -1, so there is exactly one clamp in the tree.
int clampBet(int wager, int minBet, int maxBet, int bankroll)
{
    int bet = std::max(minBet, std::min(maxBet, wager));
    if (bankroll >= 0)
        bet = std::min(bankroll, bet);
    return bet;
}

const char* betPolicyName(BetPolicyId policy)
{
    switch (policy)
    {
    case BetPolicyId::Flat:                 return "Flat";
    case BetPolicyId::Kelly:                return "Kelly";
    case BetPolicyId::RekoRamp:             return "RekoRamp";
    case BetPolicyId::BasicStrategyNoCount: return "BasicStrategyNoCount";
    }
    return "";
}

const char* strategyPolicyName(StrategyPolicy strategy)
{
    switch (strategy)
    {
    case StrategyPolicy::BasicOnly:            return "BasicOnly";
    case StrategyPolicy::CountAwareDeviations: return "CountAwareDeviations";
    }
    return "";
}

// ---------------------------------------------------------------------------
// Flat: a fixed stake, the count ignored. stake <= 0 means "the table minimum".
// ---------------------------------------------------------------------------
Flat::Flat(int stake) : stake_(stake)
{
}

int Flat::betFor(float trueCount, int bankroll, int minBet, int maxBet) const
{
    return clampBet(rawBetFor(trueCount, bankroll, minBet), minBet, maxBet, bankroll);
}

int Flat::rawBetFor(float trueCount, int bankroll, int minBet) const
{
    static_cast<void>(trueCount); // Flat ignores the count by design.
    static_cast<void>(bankroll);  // The bankroll only ever caps; it never sizes a Flat bet.
    return stake_ > 0 ? stake_ : minBet;
}

BetPolicyId Flat::id() const
{
    return BetPolicyId::Flat;
}

// ---------------------------------------------------------------------------
// Kelly: the extracted BasicStrategy::calculateKellyBet body, formula byte-for-byte.
// The player edge is linear in the Hi-Lo true count: ~0.5% per point, offset so TC=2 is ~0.45%.
// f* = edge / variance, then the user's Kelly multiplier, then the bankroll.
// ---------------------------------------------------------------------------
Kelly::Kelly(float fraction) : fraction_(fraction)
{
}

int Kelly::betFor(float trueCount, int bankroll, int minBet, int maxBet) const
{
    return clampBet(rawBetFor(trueCount, bankroll, minBet), minBet, maxBet, bankroll);
}

// The extracted BasicStrategy::calculateKellyBet body, formula byte-for-byte.
// The player edge is linear in the Hi-Lo true count: ~0.5% per point, offset so TC=2 is ~0.45%.
// f* = edge / variance, then the user's Kelly multiplier, then the bankroll.
int Kelly::rawBetFor(float trueCount, int bankroll, int minBet) const
{
    // Below the threshold, or with no player edge, Kelly sizes nothing: the answer is the table minimum,
    // which is what the pre-extraction code returned directly.
    if (trueCount < 2.0f)
        return minBet;

    // Player edge based on the true count (Hi-Lo system).
    const float playerEdge = 0.005f * (trueCount - 1.0f) - 0.0005f;
    if (playerEdge <= 0.0f)
        return minBet;

    // Kelly criterion for multi-outcome bets: f* = edge / variance.
    const float kellyFractionOptimal = playerEdge / Constants::BLACKJACK_VARIANCE;

    // Apply the user's Kelly multiplier (0.0-1.0 = 0% to full Kelly), then the bankroll.
    const float rawBet = fraction_ * kellyFractionOptimal * static_cast<float>(bankroll);
    return static_cast<int>(rawBet);
}

BetPolicyId Kelly::id() const
{
    return BetPolicyId::Kelly;
}

// ---------------------------------------------------------------------------
// RekoRamp: the extracted BasicStrategy::calculateRekoBet body. TC <= 0 -> 1 unit, 0 < TC < 2 -> 2 units,
// TC > 2 -> floor(1 + TC) units. unit <= 0 means one unit is minBet (the table minimum).
// ---------------------------------------------------------------------------
RekoRamp::RekoRamp(int unit) : unit_(unit)
{
}

int RekoRamp::betFor(float trueCount, int bankroll, int minBet, int maxBet) const
{
    return clampBet(rawBetFor(trueCount, bankroll, minBet), minBet, maxBet, bankroll);
}

// The extracted BasicStrategy::calculateRekoBet body. TC <= 0 -> 1 unit, 0 < TC < 2 -> 2 units,
// TC > 2 -> floor(1 + TC) units. unit <= 0 means one unit is minBet (the table minimum).
int RekoRamp::rawBetFor(float trueCount, int bankroll, int minBet) const
{
    static_cast<void>(bankroll); // The Reko ramp sizes off the count, never off the bankroll.
    int units;
    if (trueCount <= 0.f)
        units = 1;
    else if (trueCount < 2.f)
        units = 2;
    else
        units = 1 + static_cast<int>(std::floor(trueCount));

    const int baseBet = unit_ > 0 ? unit_ : minBet;
    return units * baseBet;
}

BetPolicyId RekoRamp::id() const
{
    return BetPolicyId::RekoRamp;
}

// ---------------------------------------------------------------------------
// BasicStrategyNoCount: the baseline that measures what counting buys. Always the table minimum, count ignored.
// ---------------------------------------------------------------------------
int BasicStrategyNoCount::betFor(float trueCount, int bankroll, int minBet, int maxBet) const
{
    return clampBet(rawBetFor(trueCount, bankroll, minBet), minBet, maxBet, bankroll);
}

int BasicStrategyNoCount::rawBetFor(float trueCount, int bankroll, int minBet) const
{
    static_cast<void>(trueCount); // The baseline ignores the count by design.
    static_cast<void>(bankroll);  // The baseline never sizes off the bankroll.
    return minBet;
}

BetPolicyId BasicStrategyNoCount::id() const
{
    return BetPolicyId::BasicStrategyNoCount;
}