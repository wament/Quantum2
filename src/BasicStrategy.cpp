#include "BasicStrategy.hpp"
#include "BetPolicy.hpp"
#include "Constants.hpp"
#include <algorithm>
#include <cmath>

namespace BasicStrategy
{
    const char HARD[10][10] =
        {
            // 2 3 4 5 6 7 8 9 T A

            /* 8 */  {'H', 'H', 'H', 'H', 'H', 'H', 'H', 'H', 'H', 'H'},

            /* 9 */  {'H', 'D', 'D', 'D', 'D', 'H', 'H', 'H', 'H', 'H'},

            /* 10 */ {'D', 'D', 'D', 'D', 'D', 'D', 'D', 'D', 'H', 'H'},

            /* 11 */ {'D', 'D', 'D', 'D', 'D', 'D', 'D', 'D', 'D', 'D'},

            /* 12 */ {'H', 'H', 'S', 'S', 'S', 'H', 'H', 'H', 'H', 'H'},

            /* 13 */ {'S', 'S', 'S', 'S', 'S', 'H', 'H', 'H', 'H', 'H'},

            /* 14 */ {'S', 'S', 'S', 'S', 'S', 'H', 'H', 'H', 'H', 'H'},

            /* 15 */ {'S', 'S', 'S', 'S', 'S', 'H', 'H', 'H', 'H', 'H'},

            /* 16 */ {'S', 'S', 'S', 'S', 'S', 'H', 'H', 'H', 'H', 'H'},

            /* 17 */ {'S', 'S', 'S', 'S', 'S', 'S', 'S', 'S', 'S', 'S'}

    };

    const char SOFT[8][10] =
        {
            // 2 3 4 5 6 7 8 9 T A

            /* A2 */ {'H', 'H', 'H', 'D', 'D', 'H', 'H', 'H', 'H', 'H'},

            /* A3 */ {'H', 'H', 'H', 'D', 'D', 'H', 'H', 'H', 'H', 'H'},

            /* A4 */ {'H', 'H', 'D', 'D', 'D', 'H', 'H', 'H', 'H', 'H'},

            /* A5 */ {'H', 'H', 'D', 'D', 'D', 'H', 'H', 'H', 'H', 'H'},

            /* A6 */ {'H', 'D', 'D', 'D', 'D', 'H', 'H', 'H', 'H', 'H'},

            /* A7 */ {'D', 'D', 'D', 'D', 'D', 'S', 'S', 'H', 'H', 'H'},

            /* A8 */ {'S', 'S', 'S', 'S', 'D', 'S', 'S', 'S', 'S', 'S'},

            /* A9 */ {'S', 'S', 'S', 'S', 'S', 'S', 'S', 'S', 'S', 'S'}

    };

    // if DAS is not allowed, M = Hit. Otherwise M = Y (split)
    const char PAIRS[10][10] =
        {
            // 2 3 4 5 6 7 8 9 T A

            /* A,A */ {'Y', 'Y', 'Y', 'Y', 'Y', 'Y', 'Y', 'Y', 'Y', 'Y'},

            /* 10 */  {'N', 'N', 'N', 'N', 'N', 'N', 'N', 'N', 'N', 'N'},

            /* 9,9 */ {'Y', 'Y', 'Y', 'Y', 'Y', 'N', 'Y', 'Y', 'N', 'N'},

            /* 8,8 */ {'Y', 'Y', 'Y', 'Y', 'Y', 'Y', 'Y', 'Y', 'Y', 'Y'},

            /* 7,7 */ {'Y', 'Y', 'Y', 'Y', 'Y', 'Y', 'N', 'N', 'N', 'N'},

            /* 6,6 */ {'M', 'Y', 'Y', 'Y', 'Y', 'N', 'N', 'N', 'N', 'N'},

            /* 5,5 */ {'N', 'N', 'N', 'N', 'N', 'N', 'N', 'N', 'N', 'N'},

            /* 4,4 */ {'N', 'N', 'N', 'M', 'M', 'N', 'N', 'N', 'N', 'N'},

            /* 3,3 */ {'M', 'M', 'Y', 'Y', 'Y', 'Y', 'N', 'N', 'N', 'N'},

            /* 2,2 */ {'M', 'M', 'Y', 'Y', 'Y', 'Y', 'N', 'N', 'N', 'N'}

    };

    const char SURRENDER[2][10] =
        {
            // 15
            {' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', 'R', ' '},
            // 16
            {' ', ' ', ' ', ' ', ' ', ' ', ' ', 'R', 'R', 'R'}};

    char getRecommendedAction(int playerValue, int dealerUpValue, bool hasAce, bool isPair, int pairValue)
    {
        // Legacy signature: advise with the default table rules
        return getRecommendedAction(GameRules{}, playerValue, dealerUpValue, hasAce, isPair, pairValue);
    }

    char getRecommendedAction(const GameRules& rules, int playerValue, int dealerUpValue, bool hasAce, bool isPair, int pairValue)
    {
        if (dealerUpValue < 2 || dealerUpValue > 11)
            return playerValue >= 17 ? 'S' : 'H';

        int dealerIdx = dealerUpValue - 2;

        // Soft hands (Ace counting as 11, value 13-20)
        if (hasAce && playerValue >= 13 && playerValue <= 20)
        {
            int row = playerValue - 13;
            if (row >= 0 && row < 8 && dealerIdx >= 0 && dealerIdx < 10)
            {
                char result = SOFT[row][dealerIdx];
                if (result == 'Y')
                    return 'H';
                if (result == 'M')
                    return 'S';
                return result; // H, D, S
            }
            return playerValue >= 17 ? 'S' : 'H';
        }

        // Pair splitting
        if (isPair)
        {
            int row = -1;
            if (pairValue == 11)
                row = 0;
            else if (pairValue == 10)
                row = 1;
            else
                row = 11 - pairValue; // 9->2, 8->3, ..., 2->9

            if (row >= 0 && row < 10 && dealerIdx >= 0 && dealerIdx < 10)
            {
                char result = PAIRS[row][dealerIdx];
                if (result == 'Y')
                    return 'P';
                if (result == 'M')
                    // 'M' = split if double-after-split is allowed, else hit. Reads the live rule, not a compile-time constant.
                    if (rules.doublesAfterSplitAllowed)
                        return 'P';
                    else
                        return 'H';
                // 'N' = don't split, fall through to hard hand logic
            }
        }

        // Surrender check for 15 and 16: only offered when surrender is enabled by the active rules.
        if (rules.surrenderEnabled() && dealerIdx >= 0 && dealerIdx < 10)
        {
            if (playerValue == 15 && SURRENDER[0][dealerIdx] != ' ')
                return SURRENDER[0][dealerIdx];
            if (playerValue == 16 && SURRENDER[1][dealerIdx] != ' ')
                return SURRENDER[1][dealerIdx];
        }

        // Hard hands 8-17
        if (playerValue >= 8 && playerValue <= 17)
        {
            int row = playerValue - 8;
            if (row >= 0 && row < 10 && dealerIdx >= 0 && dealerIdx < 10)
                return HARD[row][dealerIdx];
        }

        // Defaults
        return playerValue >= 17 ? 'S' : 'H';
    }

    int calculateKellyBet(float trueCount, float kellyFraction, int bankroll, int minBet, int maxBet)
    {
        // B4a extraction: the Kelly sizing now lives in the BetPolicy seam (see include/BetPolicy.hpp). This wrapper is
        // the compatibility entry point for the pre-extraction call sites (Player, ReplayView, RoundEngine, InputHandler,
        // Game), which must keep seeing byte-identical numbers.
        //
        // DECISION (recorded, not asked): the bankroll is a FORMULA input here, so it is passed through unchanged --
        // dropping it would make every Kelly bet the minimum and move test_game's scaling numbers. What the wrapper
        // suppresses is the seam's THIRD clamp (cap to bankroll): pre-extraction this function clamped only to
        // [minBet, maxBet], and the felt floor is escrowed by Game::confirmBet. So the wrapper prices the policy's
        // unclamped wager with the real bankroll and clamps it with bankroll = -1, the seam's "no bankroll constraint"
        // convention. Every pre-extraction number is therefore byte-identical. See BetPolicy's clamp order for the full
        // contract.
        const Kelly policy(kellyFraction);
        const int unclamped = policy.rawBetFor(trueCount, bankroll, minBet);
        return clampBet(unclamped, minBet, maxBet, -1);
    }

    int calculateHiLoValue(const int bjValue)
    {
        if (bjValue > 1 && bjValue < 7)
            return 1;
        else if (bjValue > 9 || bjValue == 1)
            return -1;
        return 0;
    }

    int updateHiLo(int currentCount, const int bjValue)
    {
        return currentCount + calculateHiLoValue(bjValue);
    }

    int calculateRekoValue(const int bjValue)
    {
        // User's Reko variant (unbalanced, compensated by a -4/deck starting offset):
        // 2-7 -> +1 ; 8,9 -> 0 ; ten-value cards and Aces -> -1.
        if (bjValue >= 2 && bjValue <= 7)
            return 1;
        else if (bjValue == 8 || bjValue == 9)
            return 0;
        else // Ace (1) and ten-value cards (T, J, Q, K all map to a blackjack value of 10)
            return -1;
    }

    int rekoStartingOffset(int decks)
    {
        // Roadmap table: 1 deck -1, 2 decks -5, 4 decks -12, 6 decks -20, 8 decks -27.
        // Bucketed so any deck count resolves to the nearest lower bracket; counts beyond 8 stay capped.
        if (decks <= 1) return -1;
        if (decks <= 2) return -5;
        if (decks <= 4) return -12;
        if (decks <= 6) return -20;
        return -27;
    }

    int calculateRekoBet(float trueCount, int baseBet, int minBet, int maxBet)
    {
        // B4a extraction: the Reko ramp now lives in the BetPolicy seam (RekoRamp). This wrapper is the compatibility
        // entry point for the pre-extraction call sites, which must keep seeing byte-identical numbers. baseBet becomes
        // the policy's explicit spread unit; the clamp is priced with bankroll = -1 ("no bankroll constraint"), i.e.
        // the pre-extraction pair [minBet, maxBet] only.
        const RekoRamp policy(baseBet);
        const int unclamped = policy.rawBetFor(trueCount, -1, minBet);
        return clampBet(unclamped, minBet, maxBet, -1);
    }

    int updateCount(int currentCount, const int bjValue, CountingStyle style)
    {
        switch (style)
        {
        case CountingStyle::HI_LO:
            return updateHiLo(currentCount, bjValue);
        case CountingStyle::REKO:
            return currentCount + calculateRekoValue(bjValue);
        }
        return currentCount;
    }

    const char* countingStyleName(CountingStyle style)
    {
        switch (style)
        {
        case CountingStyle::HI_LO:  return "Hi-Lo";
        case CountingStyle::REKO:   return "Reko";
        }
        return "";
    }

    float computeTrueCount(int runningCount, int cardsRemaining)
    {
        float decksRemaining = cardsRemaining / 52.0f;
        if (decksRemaining < 0.5f)
            decksRemaining = 0.5f;
        return static_cast<float>(runningCount) / decksRemaining;
    }

    float estimateEdgePercent(float trueCount)
    {
        // Linear in the count: the fresh-shoe edge plus the count's worth of player advantage. Deliberately not
        // summed across rounds - each caller samples this at the moment it matters.
        return static_cast<float>(Constants::BASE_PLAYER_EDGE_PERCENT +
                                  Constants::EDGE_PERCENT_PER_TRUE_COUNT * static_cast<double>(trueCount));
    }
}

