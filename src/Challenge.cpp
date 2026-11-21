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

    for (const RoundRecord& round : shoe.rounds)
    {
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
                ++facts.naturals;
            if (dealt.isBust())
                ++facts.busts;
        }
    }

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
}

// Clear the shoe's live attempt for the next shoe. Mirrors AchievementManager::resetPerShoe().
void Challenge::resetPerShoe(ShoeAttempt& acc)
{
    acc = ShoeAttempt{};
}