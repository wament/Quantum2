//
// Betting core (Feature): pure-logic betting sizing + true-count derivation, with no SFML dependency.
//
// These methods are faithful re-exports of the logic that lived in Game::activeTrueCount / hiLoTrueCount /
// calculateOptimalBet: they take shared game state as parameters (Game owns players/shoe/count) and apply the same
// counting-system rules, so betting behavior is byte-for-byte identical to before the split.
//
// B4a: the sizing itself no longer lives here at all -- it lives in the BetPolicy seam (include/BetPolicy.hpp,
// src/BetPolicy.cpp). calculateOptimalBet keeps its exact signature and body shape (Reko -> the RekoRamp ramp,
// Hi-Lo -> the Kelly criterion) but reaches those numbers through a policy, so no betting formula is duplicated in
// this file. The bankroll is still passed through as the sizing input; the seam's bankroll CAP is not applied on
// this path, which is what keeps every pre-extraction number byte-identical (the live felt floor is escrowed by
// Game::confirmBet).

#include "BettingHandler.hpp"

float BettingHandler::activeTrueCount(const Deck& deck, int runningCount, BasicStrategy::CountingStyle style) const
{
    if (style == BasicStrategy::CountingStyle::REKO)
        return static_cast<float>(runningCount);

    return BasicStrategy::computeTrueCount(runningCount, static_cast<int>(deck.size()));
}

float BettingHandler::hiLoTrueCount(const Deck& deck, int hiloRunning, int backgroundRunning, BasicStrategy::CountingStyle style) const
{
    // Hi-Lo is calibrated in its own buffer when active; otherwise the background (Reko) buffer carries that value.
    const int hilo = (style == BasicStrategy::CountingStyle::HI_LO) ? hiloRunning : backgroundRunning;
    return BasicStrategy::computeTrueCount(hilo, static_cast<int>(deck.size()));
}

int BettingHandler::calculateOptimalBet(float trueCount, float kellyFraction, int bankroll, int minBet, int maxBet,
                                        BasicStrategy::CountingStyle style) const
{
    // Reko: one unit is the table minimum, so a default-constructed RekoRamp (unit <= 0) is the right policy.
    // bankroll = -1 on the sizing call means "no bankroll constraint", i.e. the pre-extraction clamp pair
    // [minBet, maxBet] only. The bankroll still drives the Kelly formula itself, which is why the numbers below
    // are unchanged from before the extraction.
    if (style == BasicStrategy::CountingStyle::REKO)
    {
        const RekoRamp policy;
        // The Reko ramp sizes off the count, so the bankroll is irrelevant to it; the clamp is priced with -1
        // ("no bankroll constraint") to match the pre-extraction pair [minBet, maxBet] only.
        return clampBet(policy.rawBetFor(trueCount, -1, minBet), minBet, maxBet, -1);
    }

    // The bankroll drives the Kelly FORMULA; the seam's third clamp is not applied on this path, which is what
    // Game's pre-extraction path did (the felt floor is escrowed by Game::confirmBet).
    const Kelly policy(kellyFraction);
    return clampBet(policy.rawBetFor(trueCount, bankroll, minBet), minBet, maxBet, -1);
}

// The seam-driven overload: the caller names the policy instead of the counting style, so a tool (the Simulation Lab,
// B4b) can price a bet with any policy directly -- Flat, Kelly(fraction), RekoRamp(unit), BasicStrategyNoCount.
// The policy's own bankroll convention applies here (bankroll < 0 means unbounded), because this is the seam's
// contract rather than the pre-extraction Game path above.
int BettingHandler::calculateOptimalBet(float trueCount, const BetPolicy& policy, int bankroll, int minBet, int maxBet) const
{
    return policy.betFor(trueCount, bankroll, minBet, maxBet);
}