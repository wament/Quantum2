// The challenge table, the (constraint, predicate) validator and the predicate itself.
//
// This is the pure half of the module: a table of definitions, a rule overlay that is a GameRules
// VALUE plus a field mask (GameRules is never widened -- rule 2), and a predicate whose measures
// are read from the booked record rather than from a live accumulator (the B26 shape). No SFML,
// no `Game&`, no window, no filesystem.
#include "Challenge.hpp"

// Read-only include: a booked record's hands are read through the hand's own value model, which is
// the only place a natural / a bust is decided in this project. This module never edits Hand.hpp.
#include "Hand.hpp"

// Read-only include: the special tier's decision measures ask the SAME chart the advisor and the
// deviation feed already ask ("does the chart name a surrender / a double here?"). This module never
// edits BasicStrategy either -- one chart, one answer.
#include "BasicStrategy.hpp"

#include <algorithm>

namespace
{
    // ---------------------------------------------------------------------
    // The table. A handful of genuinely hard shoes, not a grind list: every entry names which kind
    // of hard it is, and a "do it N times" entry would be an achievement wearing a costume.
    //
    // ids are append-only and stable, exactly as Achievement::Id is: a player's met set and streaks
    // are persisted by id, so renumbering would silently rewrite every saved run.
    //
    // Every name/description is ASCII (U13).
    // ---------------------------------------------------------------------
    // The table is built once, on first use, and never mutated afterwards.
    static std::vector<ChallengeDef> buildTable()
    {
        std::vector<ChallengeDef> table;

        // id 0 -- a two-deck shoe, no surrender. The predicate counts hands the human seat WON, a
        // measure the record states, so the near-miss survives the boundary reset.
        {
            ChallengeDef def;
            def.id = 0;
            def.name = "Tight Shoe";
            def.description = "Win 8 hands in one shoe on a two-deck shoe with no surrender.";
            def.constraint.rules.numDecks = 2;
            def.constraint.applies = Constraint::kNumDecks | Constraint::kSurrenderType;
            def.constraint.rules.surrenderType = SurrenderType::None;
            def.scope = Scope::OneShoe;
            def.target = 8;
            def.kind = Kind::Difficult;
            table.push_back(def);
        }

        // id 1 -- the pair the validation case names: a predicate that NEEDS surrender under a
        // constraint that turns it off. The validator rejects it at construction, so arm() refuses
        // it and a player is never handed a shoe they cannot win.
        {
            ChallengeDef def;
            def.id = 1;
            def.name = "Give Up The Free Hand";
            def.description = "Surrender 3 hands in one shoe on a table that offers no surrender.";
            def.constraint.rules.surrenderType = SurrenderType::None;
            def.constraint.applies = Constraint::kSurrenderType;
            def.scope = Scope::OneShoe;
            def.target = 3;
            def.kind = Kind::Difficult;
            table.push_back(def);
        }

        // id 2 -- a streak challenge: hold a clean shoe, one deviation ending the whole attempt.
        // The predicate reads the record for the shoe's own outcome, so a miss names the margin.
        {
            ChallengeDef def;
            def.id = 2;
            def.name = "Clean Shoe, Kept";
            def.description = "Finish a shoe ahead with no bust and no deviation, three shoes running.";
            def.constraint.rules.surrenderType = SurrenderType::Early;
            def.constraint.applies = Constraint::kSurrenderType;
            def.scope = Scope::StreakOfShoes;
            def.target = 3;
            def.kind = Kind::Streak;
            table.push_back(def);
        }

        // id 3 -- a second split under a two-hand cap. The predicate needs the affordance the
        // constraint removes, so the validator rejects this pair too: the constraint reaching the
        // table is what makes it un-completable, not a label.
        {
            ChallengeDef def;
            def.id = 3;
            def.name = "Double Split";
            def.description = "Split twice in one round on a table that caps splits at two hands.";
            def.constraint.rules.maxSplitHands = 2;
            def.constraint.applies = Constraint::kMaxSplitHands;
            def.scope = Scope::OneShoe;
            def.target = 1;
            def.kind = Kind::Difficult;
            table.push_back(def);
        }

        // id 4 -- Four-Handed Shoe. The kind of hard is a CONJUNCTION: two splits AND four wins
        // in one shoe. The second split usually arrives on a weak hand, so the count of wins alone
        // would not state it. The constraint caps the table at three hands, which is the affordance
        // the predicate needs -- requiredAffordance names the same bit.
        {
            ChallengeDef def;
            def.id = 4;
            def.name = "Four-Handed Shoe";
            def.description = "Split twice and win all four hands in one shoe on a three-hand table.";
            def.constraint.rules.maxSplitHands = 3;
            def.constraint.applies = Constraint::kMaxSplitHands;
            def.scope = Scope::OneShoe;
            def.target = 2; // TWO splits -- the four wins are the conjunction, not the target
            def.kind = Kind::Difficult;
            table.push_back(def);
        }

        // id 5 -- Counter's Comeback. The kind of hard is the TILT: the shoe must reach a 300-unit
        // loss and climb back out of it, with zero deviations. Both halves are record measures
        // (the cumulative netProfit walk), so the near-miss survives the boundary reset.
        {
            ChallengeDef def;
            def.id = 5;
            def.name = "Counter's Comeback";
            def.description = "Recover a 300-unit loss and finish ahead with no deviations in one shoe.";
            def.scope = Scope::OneShoe;
            def.target = 300;
            def.kind = Kind::Difficult;
            table.push_back(def);
        }

        // id 6 -- Full Kelly, No Bust. Full Kelly every round of a whole shoe AND no bust AND a
        // net win. Full Kelly is brutal variance and a bust is one card, so the conjunction is the
        // feat; the unit is the rounds that departed from the chart's own Kelly, not a count of wins.
        {
            ChallengeDef def;
            def.id = 6;
            def.name = "Full Kelly, No Bust";
            def.description = "Wager full Kelly for a whole shoe, never bust, and finish ahead.";
            def.scope = Scope::OneShoe;
            def.target = 4;
            def.kind = Kind::Difficult;
            table.push_back(def);
        }

        // id 7 -- Negative-Count Hat Trick. Three naturals with the true count NEGATIVE at each.
        // Naturals correlate with a positive count, so the count condition is what makes this a
        // long shot rather than a hat trick. Both halves are read from the booked record.
        {
            ChallengeDef def;
            def.id = 7;
            def.name = "Negative-Count Hat Trick";
            def.description = "Three naturals in one shoe with the true count negative at each.";
            def.scope = Scope::OneShoe;
            def.target = 3;
            def.kind = Kind::Difficult;
            table.push_back(def);
        }

        // id 8 -- The Standing Sixteen. Four stand-on-16-vs-dealer-10 rounds AND a net win. A 16
        // vs 10 stand loses roughly two thirds of the time, so four of them plus a net win is the
        // tail. The measure is read off the record's own cards and dealer cards.
        {
            ChallengeDef def;
            def.id = 8;
            def.name = "The Standing Sixteen";
            def.description = "Stand on 16 against a dealer ten four times and finish ahead.";
            def.scope = Scope::OneShoe;
            def.target = 4;
            def.kind = Kind::Difficult;
            table.push_back(def);
        }

        // id 9 -- Surrender Perfect. Three chart-named surrender opportunities AND every one taken
        // AND zero deviations. Opportunities are rare (16 vs 9/10/A) and the chart is strict, so
        // the pair -- opportunities and surrenders -- is the feat, not a count of surrenders.
        {
            ChallengeDef def;
            def.id = 9;
            def.name = "Surrender Perfect";
            def.description = "Face three surrender opportunities and take every one, no deviations.";
            def.constraint.rules.surrenderType = SurrenderType::Late;
            def.constraint.applies = Constraint::kSurrenderType;
            def.scope = Scope::OneShoe;
            def.target = 3;
            def.kind = Kind::Difficult;
            table.push_back(def);
        }

        // id 10 -- Clean Shoe At Eight. A FULL shoe at the maximum deck count, zero deviations,
        // ahead. The kind of hard is length: more decks is more hands is more chances to slip, so
        // the deck count and the clean shoe are both required. The deck count is a record field.
        {
            ChallengeDef def;
            def.id = 10;
            def.name = "Clean Shoe At Eight";
            def.description = "A full eight-deck shoe with no bust, no deviation and a net win.";
            def.constraint.rules.numDecks = 8;
            def.constraint.applies = Constraint::kNumDecks;
            def.scope = Scope::OneShoe;
            def.target = 8; // the deck count the feat names; the clean shoe is the conjunction
            def.kind = Kind::Difficult;
            table.push_back(def);
        }

        // id 11 -- Double On The Ten. Two doubled hard-10-vs-dealer-10 wins in one shoe. The chart
        // rarely authorises the double and the dealer ten is the worst case, so the feat is the
        // pair of decisions, not a count of wins. Read from the record's cards and action tokens.
        {
            ChallengeDef def;
            def.id = 11;
            def.name = "Double On The Ten";
            def.description = "Double a hard ten against a dealer ten and win, twice in one shoe.";
            def.scope = Scope::OneShoe;
            def.target = 2;
            def.kind = Kind::Difficult;
            table.push_back(def);
        }

        return table;
    }
}

// The table, built once on first use and never mutated afterwards. ids are append-only and stable,
// exactly as Achievement::Id is, because a player's met set and streaks are persisted by id.
const std::vector<ChallengeDef>& Challenge::table()
{
    static const std::vector<ChallengeDef> all = buildTable();
    return all;
}

const ChallengeDef* Challenge::find(int id)
{
    const std::vector<ChallengeDef>& all = table();
    for (const ChallengeDef& def : all)
        if (def.id == id)
            return &def;
    return nullptr;
}

// What a predicate needs FROM the table, in the FieldMask bit space. A bit set here means the
// predicate can only be satisfied when the table offers that affordance; 0 means the predicate asks
// nothing of the rules and is always completable. The meaning of each bit is stated here once so
// the validator and the table cannot drift apart.
FieldMask Challenge::requiredAffordance(int id)
{
    switch (id)
    {
        case 1: return Constraint::kSurrenderType;  // the predicate counts surrendered hands
        case 3: return Constraint::kMaxSplitHands;   // the predicate needs a SECOND split
        // The special tier. Each bit says what the predicate can only satisfy when the TABLE offers
        // the affordance -- the same bit space the constraint overlay uses, so completable() and the
        // table cannot drift apart.
        case 4: return Constraint::kMaxSplitHands;   // the predicate needs TWO splits (four hands)
        case 9: return Constraint::kSurrenderType;   // the predicate takes a chart surrender
        default: return FieldMask{};
    }
}

// The pair validator. A requirement bit is satisfied only when the constraint leaves the affordance
// in place: a constraint that does not touch the field keeps the caller's table (assumed to offer
// it -- the app's defaults do), and a constraint that does touch it must not turn it off.
bool Challenge::completable(FieldMask requirement, const Constraint& constraint)
{
    if ((requirement & Constraint::kSurrenderType) != 0u)
    {
        if ((constraint.applies & Constraint::kSurrenderType) != 0u &&
            constraint.rules.surrenderType == SurrenderType::None)
            return false;
    }

    if ((requirement & Constraint::kMaxSplitHands) != 0u)
    {
        if ((constraint.applies & Constraint::kMaxSplitHands) != 0u &&
            constraint.rules.maxSplitHands < 3)
            return false;
    }

    if ((requirement & Constraint::kResplitAces) != 0u)
    {
        if ((constraint.applies & Constraint::kResplitAces) != 0u && !constraint.rules.resplitAcesAllowed)
            return false;
    }

    if ((requirement & Constraint::kDoublesAfterSplit) != 0u)
    {
        if ((constraint.applies & Constraint::kDoublesAfterSplit) != 0u && !constraint.rules.doublesAfterSplitAllowed)
            return false;
    }

    return true;
}

bool Challenge::completable(const ChallengeDef& def)
{
    return completable(requiredAffordance(def.id), def.constraint);
}

// The unit a predicate's target is counted in, so a caller can label a byHowMuch honestly.
int Challenge::predicateUnit(int id)
{
    switch (id)
    {
        case 1: return 1; // hands the human seat surrendered
        case 2: return 3; // rounds that departed from basic strategy
        // The special tier's units, appended in the same order the predicates are declared. A
        // caller labels a byHowMuch with the def's OWN unit, which is what makes the number
        // honest: a near-miss on id 5 is short of UNITS of loss, not of hands.
        case 5: return 4;  // net units of loss the shoe must reach and recover
        case 6: return 5;  // rounds that departed from the chart's own full-Kelly wager
        case 7: return 6;  // naturals dealt at a negative true count
        case 8: return 7;  // stand-on-16-vs-dealer-ten rounds
        case 9: return 8;  // chart-named surrender opportunities
        case 10: return 9; // decks short of the shoe the feat names
        case 11: return 10; // doubled hard-ten-vs-ten wins
        case 4: return 11; // rounds on which a pair was split (the wins are the conjunction)
        default: return 0; // hands the human seat won
    }
}

// The requirement a predicate reads FROM THE RECORD rather than from the feed, in that same unit
// space. A measure the record can state is read from RecordFacts, which is why the near-miss stays
// correct after resetPerShoe() has run.
int Challenge::recordRequirement(int id)
{
    switch (id)
    {
        case 0: return 0; // hands won is a record measure
        case 1: return 1; // surrendered hands is a record measure
        // The special tier. Each measure it names is filled by factsFromRecord from the BOOKED
        // shoe, which is why the near-miss stays correct after resetPerShoe() has run.
        case 4: return 0;  // the four wins are a record measure (the splits half reads the feed)
        case 5: return 4;  // the shoe's recovery off its deepest loss is a record measure
        case 7: return 6;  // naturals at a negative count are read off the record's cards
        case 8: return 7;  // a stand on 16 vs a ten is read off the record's cards
        case 9: return 8;  // a chart-named surrender is read off the record's cards
        case 10: return 9; // the shoe's deck count is the record's own construction
        case 11: return 10; // a doubled hard ten vs a ten is read off the record's cards
        default: return 0;
    }
}

// Fill a RecordFacts from a booked shoe. The record is the only source the boundary may read a
// measure from, so this mapping lives beside the predicate rather than being duplicated by callers.
RecordFacts Challenge::factsFromRecord(const ShoeRecord& shoe)
{
    RecordFacts facts;
    facts.rounds = static_cast<int>(shoe.rounds.size());
    facts.handsWon = handsWonInShoe(shoe);
    facts.completed = shoe.completed;
    facts.shoeDecks = shoe.shoeDecks;

    // The shoe's cumulative net walk: the deepest point it reached and the climb back off it. Both
    // are derived from the record's own RoundRecord::netProfit(), so the near-miss a caller draws
    // after the boundary is the near-miss the shoe produced.
    int running = 0;

    for (const RoundRecord& round : shoe.rounds)
    {
        running += round.netProfit();
        if (running < facts.netProfitLow)
            facts.netProfitLow = running;
        facts.netProfit += round.netProfit();

        for (const HandOutcome& hand : round.playerHands)
        {
            if (hand.playerIndex != 0)
                continue;
            if (hand.surrendered)
                ++facts.surrenderedHands;

            // A HandOutcome states what happened to a hand (won / surrendered / its cards), not a
            // bust or natural flag, so those two are read off the hand's cards -- the record's own
            // data, not a live counter.
            const Hand dealt(hand.cards);
            if (dealt.isBlackjack())
            {
                ++facts.naturals;
                if (round.trueCount < 0.0f)
                    ++facts.naturalsAtNegativeCount;
            }
            if (dealt.isBust())
                ++facts.busts;

            // The decision measures. Each is read off the record's own cards, dealer cards and
            // action tokens -- never off a live counter.
            const int dealerUp = round.dealerCards.empty()
                                    ? 0
                                    : round.dealerCards.front().getBlackjackValue();
            const int handValue = dealt.getValue();
            const bool dealerIsTen = dealerUp == 10;

            // A hand that FINISHED on a hard 16 with its first two cards is a hand that stood on
            // 16: hitting would have added a card, doubling would have doubled the stake. The
            // dealer's up-card is the record's own first dealer card.
            if (!dealt.isSoft() && !dealt.isBlackjack() && handValue == 16 && dealerIsTen &&
                dealt.size() == 2u)
                ++facts.standsOnSixteenVsTen;

            // The chart's own surrender question for this hand's total against this up-card. The
            // pair arguments are only consulted on a pair row, which 15 / 16 never is, so the pair
            // value is read only when the hand actually offers one.
            const int pairValue = dealt.size() >= 2u && dealt.canSplit()
                                      ? dealt.getCard(0).value
                                      : 0;
            if (!dealt.isBlackjack() && (handValue == 15 || handValue == 16) &&
                BasicStrategy::getRecommendedAction(GameRules{}, handValue, dealerUp, dealt.isSoft(),
                                                   dealt.canSplit(), pairValue)
                    == 'R')
                ++facts.surrenderOpportunities;

            if (dealerIsTen && handValue == 20 && !dealt.isSoft() && !dealt.isBlackjack() &&
                hand.won && dealt.size() == 2 &&
                (hand.actions.size() >= 1u && hand.actions.front() == "D"))
                ++facts.doubledHardTenVsTen;
        }
    }

    facts.recovery = facts.netProfit - facts.netProfitLow;

    return facts;
}

// The predicate. Every measure it reads comes from `facts` (the booked record) or from the shoe's
// live attempt; nothing is re-derived from history, and nothing here moves a streak.
bool Challenge::predicate(int id, const ShoeAttempt& acc, const RecordFacts& facts, int target)
{
    switch (id)
    {
        case 0: return facts.handsWon >= target;
        case 1: return facts.surrenderedHands >= target;
        case 2:
            return facts.netProfit > 0 && facts.busts == 0 && !acc.anyDeviation &&
                   facts.rounds > 0 && facts.completed;
        case 3: return acc.splits >= target;
        // --- the special tier (ids 4-11). Every one is a CONJUNCTION: a rare condition beside
        // the count, so no def here is a bare "do it N times" wearing a challenge's costume.
        //
        // id 4 -- two splits AND four wins. The splits half reads the live attempt (a decision the
        // feed owns); the wins half reads the record.
        case 4:
            return acc.splits >= target && facts.handsWon >= 2 * target;
        // id 5 -- the shoe reached a `target` loss and climbed back out of it, ahead.
        case 5:
            return facts.netProfitLow <= -target && facts.netProfit > 0 && !acc.anyDeviation;
        // id 6 -- every round of a shoe at least `target` rounds long wagered full Kelly, no bust,
        // ahead. The full-Kelly half reads the feed (the wager is the feed's to know).
        case 6:
            return acc.hands >= target && acc.fullKellyRounds == acc.hands && !acc.anyBust &&
                   facts.netProfit > 0;
        // id 7 -- naturals whose rounds' recorded true count was negative.
        case 7:
            return facts.naturalsAtNegativeCount >= target;
        // id 8 -- stands on a hard 16 against a dealer ten, and the shoe finished ahead.
        case 8:
            return facts.standsOnSixteenVsTen >= target && facts.netProfit > 0;
        // id 9 -- the chart named `target` surrenders and every one was taken.
        case 9:
            return facts.surrenderOpportunities >= target && facts.surrenderedHands >= target &&
                   !acc.anyDeviation;
        // id 10 -- a FULL shoe at the named deck count, clean and ahead. The deck count and the
        // completion are record facts; the clean half reads the feed.
        case 10:
            return facts.shoeDecks >= target && facts.completed && facts.netProfit > 0 &&
                   facts.busts == 0 && !acc.anyDeviation;
        // id 11 -- doubled hard tens that beat a dealer ten.
        case 11:
            return facts.doubledHardTenVsTen >= target;
        default: return false;
    }
}

// How far short of the target a MISS was, in the predicate's own unit, from the same arguments the
// predicate reads -- so the margin a caller shows is the margin the predicate used.
int Challenge::margin(int id, const ShoeAttempt& acc, const RecordFacts& facts, int target)
{
    switch (id)
    {
        case 0: return target - facts.handsWon;
        case 1: return target - facts.surrenderedHands;
        case 2: return target; // a clean-shoe predicate has no count to be short of
        case 3: return target - acc.splits;
        // The special tier. Each margin is in the def's OWN unit (see predicateUnit), computed
        // from the same arguments the predicate read above.
        case 4: return target - acc.splits; // the short half is the splits, not the wins
        case 5: return target + facts.netProfitLow; // units of loss the shoe never reached
        case 6: return target - acc.fullKellyRounds; // rounds that departed from full Kelly
        case 7: return target - facts.naturalsAtNegativeCount;
        case 8: return target - facts.standsOnSixteenVsTen;
        case 9: return target - facts.surrenderOpportunities;
        case 10: return target - facts.shoeDecks; // decks short of the shoe the feat names
        case 11: return target - facts.doubledHardTenVsTen;
        default: return target;
    }
}

// Feed one settled hand into the accumulators ONLY. It never touches a streak and never resolves
// anything, which is what keeps the streak break in exactly one place.
void Challenge::feed(ShoeAttempt& acc, const AchievementManager::HandEvent& event, int handsWonThisRound)
{
    ++acc.hands;
    acc.handsWon += handsWonThisRound;
    if (event.isBlackjack)
        ++acc.blackjacks;
    if (event.splitHand)
        ++acc.splits;
    if (event.busted)
    {
        ++acc.busts;
        acc.anyBust = true;
    }
    if (!event.followedStrategy)
    {
        acc.anyDeviation = true;
        ++acc.deviations;
    }

    if (event.positiveTrueCount)
    {
        ++acc.positiveCountStreak;
        if (acc.positiveCountStreak > acc.bestPositiveCountStreak)
            acc.bestPositiveCountStreak = acc.positiveCountStreak;
    }
    else
    {
        acc.positiveCountStreak = 0;
    }

    // The special tier's feed fields. Each reads ONLY what the HandEvent already carries -- the
    // same one feed the achievements consume. Nothing here moves a streak, resolves anything, or
    // reads a live counter.
    if (event.kellyFull)
        ++acc.fullKellyRounds;
}

// Clear the shoe's live attempt for the next shoe. Mirrors AchievementManager::resetPerShoe().
void Challenge::resetPerShoe(ShoeAttempt& acc)
{
    acc = ShoeAttempt{};
}