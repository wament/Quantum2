#pragma once

#include "GameRules.hpp"

namespace BasicStrategy
{
    enum class CountingStyle
    {
        HI_LO,
        REKO
    };

    const char* countingStyleName(CountingStyle style);

    char getRecommendedAction(int playerValue,int dealerUpValue,bool hasAce,bool isPair,int pairValue);

    // rules-aware advisor. Identical decision tables to the plain overload, but the
    // double-after-split ('M' pairs) and surrender gates read from `rules` instead of compile-time Constants. The plain
    // overload above delegates here with default rules
    char getRecommendedAction(const GameRules& rules,int playerValue,int dealerUpValue,bool hasAce,bool isPair,int pairValue);

    // The Kelly sizing. The logic now lives in the BetPolicy seam (BetPolicyId::Kelly, include/BetPolicy.hpp);
    // this is the compatibility entry point the pre-extraction call sites keep calling, so the numbers are
    // byte-identical to before the extraction. `kellyFraction` is the Kelly multiplier (0.0-1.0 = 0% to full Kelly);
    // `bankroll` sizes the bet but never caps it -- this entry point clamps only to [minBet, maxBet], and the felt
    // floor is escrowed by Game::confirmBet. Prefer BetPolicy directly for new code.
    int calculateKellyBet(float trueCount, float kellyFraction, int bankroll, int minBet, int maxBet);

    int calculateHiLoValue(const int bjValue);

    int updateHiLo(int currentCount, const int bjValue);

    // Reko: the user's two-level variant (unbalanced, compensated by a -4/deck starting offset). Card
    // values -> +1 for 2-7, 0 for 8/9, and -1 for Aces and ten-value cards.
    int calculateRekoValue(const int bjValue);

    // Reko unbalanced starting running-count offset for a shoe of `decks` decks, per the roadmap table:
    // 1 deck -1, 2 decks -5, 4 decks -12, 6 decks -20, 8 decks -27. Deck counts outside that set fall back to
    // the nearest lower bracket (so 5 decks behaves like 4, 9+ decks stays capped at the 8-deck value).
    int rekoStartingOffset(int decks);

    // The Reko unit ramp: TC <= 0 -> 1 unit, 0 < TC < 2 -> 2 units, TC > 2 -> floor(1 + TC) units. Each unit is
    // `baseBet` (the table minimum), and the result is clamped to [minBet, maxBet].
    // The logic now lives in the BetPolicy seam (BetPolicyId::RekoRamp, include/BetPolicy.hpp); this is the
    // compatibility entry point the pre-extraction call sites keep calling, so the numbers are byte-identical to
    // before the extraction. Prefer BetPolicy directly for new code.
    int calculateRekoBet(float trueCount, int baseBet, int minBet, int maxBet);

    // Generic per-card updater that dispatches on the active counting style.
    int updateCount(int currentCount, const int bjValue, CountingStyle style);

    float computeTrueCount(int runningCount, int cardsRemaining); // hi-lo

    // The player's estimated edge, as a percentage, at a given true count. This is a LEVEL, not a total: the
    // Edge Over Time chart re-estimates it every round from the count as it stands
    // the baseline instead of ramping up round after round. At true count 0 it is the fresh-shoe figure
    // (Constants::BASE_PLAYER_EDGE_PERCENT, about -0.5% for basic strategy), moving by
    // Constants::EDGE_PERCENT_PER_TRUE_COUNT per point of count.
    // `trueCount` must be a Hi-Lo true count - that is what the calibration is measured against. Reko is
    // unbalanced and its raw running count is not on the same scale.
    float estimateEdgePercent(float trueCount);
}
