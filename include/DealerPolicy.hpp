/*
 * Pure dealer stand policy -- the round's one truth about what the dealer draws.
 *
 * Free of any window type, any Game&, and SFML entirely: the answer is a function of three
 * values the caller already reads (its own total, whether that total is soft, and the table
 * rule), so it is assertable from a headless TU and readable by anything else that needs the
 * same answer -- the NPC soft play in E0b reads THIS, never a second ladder.
 *
 * The rule, stated once: the dealer hits only below 17, plus the ONE exceptional soft 17
 * under the hit-soft-17 setting. A hard 17 or above always stands, and a soft total ABOVE
 * 17 can never draw under either setting.
 */
#pragma once

namespace dealer
{
    // The operator's predicate, verbatim in shape (E0a-2): equality on the soft side, so no
    // range can reach 16 and flip a HARD answer.
    inline bool shouldHit(int total, bool isSoft, bool standsOnSoft17)
    {
        return total < 17 || (total == 17 && isSoft && !standsOnSoft17);
    }
}
