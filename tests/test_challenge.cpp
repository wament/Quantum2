// B6a: the challenge module's pure half -- the constraint as a GameRules value, the streak settled
// at booking time, the constrained shoe tagged in its record.
//
// The four behaviours this round owes, by name:
//   * rulesForShoe returns a COPY with the constraint applied and the caller's rules unchanged.
//   * onShoeBooked returns MET / MISSED(byHowMuch) exactly, and a streak advances only on MET.
//   * an un-completable (constraint, predicate) pair is rejected at construction.
//   * a continuation shoe advances nothing and breaks nothing (tests/test_challenge_streak.cpp).
//
// A constraint that is only a label is this feature's most likely failure mode, so the first case
// asserts the OVERLAY reaches the returned rules -- that the copy differs from the caller's exactly
// on the flagged fields and agrees with it everywhere else.
#include <catch2/catch_all.hpp>

#include "Challenge.hpp"
#include "ChallengeManager.hpp"
#include "Achievement.hpp"
#include "Constants.hpp"
#include "GameRecord.hpp"
#include "PlayerProfile.hpp"
#include "Serialization.hpp"
#include <string>


#include <filesystem>
#include <fstream>
#include "test_support.hpp"

namespace fs = std::filesystem;
// ---------------------------------------------------------------------------
// Fixtures. A ShoeRecord is built by hand the way tests/test_shoe_mode.cpp does it: the record is
// the source of truth for the near-miss, so a fixture that cannot state a shoe's net profit cannot
// exercise that readout.
// ---------------------------------------------------------------------------

// A shoe whose every round is a loss of `stake` -- a shoe that meets nothing.
static ShoeRecord makeShoe(int rounds, int handsWonPerRound, int stake = 10)
{
    ShoeRecord shoe;
    shoe.mode = ShoeMode::Regular;
    shoe.completed = true;
    for (int r = 0; r < rounds; ++r)
    {
        RoundRecord round;
        round.timestamp = 1000 + r;
        for (int i = 0; i < handsWonPerRound; ++i)
        {
            HandOutcome won;
            won.playerIndex = 0;
            won.won = true;
            won.wager = stake;
            won.payout = stake * 2;
            round.playerHands.push_back(won);
        }
        HandOutcome lost;
        lost.playerIndex = 0;
        lost.won = false;
        lost.wager = stake;
        lost.payout = 0;
        round.playerHands.push_back(lost);
        shoe.rounds.push_back(round);
    }
    return shoe;
}

// A shoe played under a constraint: the tag the record carries so the charts can say so.
static ShoeRecord taggedShoe(int id)
{
    ShoeRecord shoe = makeShoe(2, 3);
    shoe.underConstraint = true;
    shoe.constraintId = id;
    return shoe;
}

// A constraint that turns surrender OFF, and one that turns it on. The pair the validation case
// builds is one of these overlaid on a predicate that needs the affordance.
static Constraint noSurrenderConstraint()
{
    Constraint c;
    c.applies = Constraint::kSurrenderType;
    c.rules.surrenderType = SurrenderType::None;
    return c;
}

static Constraint surrenderOnConstraint()
{
    Constraint c;
    c.applies = Constraint::kSurrenderType;
    c.rules.surrenderType = SurrenderType::Late;
    return c;
}

// ---------------------------------------------------------------------------
// 1. The constraint reaches the table, and only to the copy.
//
// A constraint that is only a label -- a value nobody applies -- is this feature's most likely
// failure mode, so the case asserts the OVERLAY lands on the returned rules (surrender really is
// off, the deck count really is 2) and that the caller's own rules are untouched, which is what
// keeps the career's table intact while a seat plays a rule set that is not the career's.
// ---------------------------------------------------------------------------
TEST_CASE("ChallengeManager: rulesForShoe returns a COPY with the constraint applied and the base rules unchanged", "[Challenge][Rules]")
{
    GameRules base;
    base.numDecks = Constants::NUM_DECKS;               // 6
    base.surrenderType = SurrenderType::Late;           // the app's default
    base.maxSplitHands = Constants::MAX_SPLIT_HANDS;    // 4

    ChallengeManager m;
    REQUIRE(m.arm(0));   // a table def whose constraint overlays deck count + surrender

    const GameRules played = m.rulesForShoe(base);
    CHECK(m.active() == 0);

    // The constraint landed.
    CHECK(played.numDecks == 2);
    CHECK(played.surrenderType == SurrenderType::None);
    CHECK_FALSE(played.surrenderEnabled());

    // Everything the constraint does not flag is the caller's, unchanged.
    CHECK(played.dealerStandsOnSoft17 == base.dealerStandsOnSoft17);
    CHECK(played.doublesAfterSplitAllowed == base.doublesAfterSplitAllowed);
    CHECK(played.resplitAcesAllowed == base.resplitAcesAllowed);
    CHECK(played.resplitTensAllowed == base.resplitTensAllowed);
    CHECK(played.maxSplitHands == base.maxSplitHands);

    // The caller's rules are unchanged -- the career's table is not rewritten by arming.
    CHECK(base.numDecks == Constants::NUM_DECKS);
    CHECK(base.surrenderType == SurrenderType::Late);
    CHECK(base.surrenderEnabled());

    // Nothing armed: the caller's rules come back exactly as they were.
    m.disarm();
    CHECK(m.active() == -1);
    const GameRules untouched = m.rulesForShoe(base);
    CHECK(untouched.numDecks == base.numDecks);
    CHECK(untouched.surrenderType == base.surrenderType);
    CHECK(untouched.maxSplitHands == base.maxSplitHands);
    CHECK(untouched.dealerStandsOnSoft17 == base.dealerStandsOnSoft17);
    CHECK(base.numDecks == Constants::NUM_DECKS);
}

// ---------------------------------------------------------------------------
// 2. The verdict and the streak.
//
// onShoeBooked is the ONLY place a streak moves, and the near-miss must be named from the RECORD
// (the shoe's own net profit / hands won), so the readout is still right after resetPerShoe() has
// run -- the summary is drawn after the boundary, never off a live counter.
// ---------------------------------------------------------------------------
TEST_CASE("ChallengeManager: onShoeBooked returns MET / MISSED(byHowMuch) exactly, and a streak advances only on MET", "[Challenge][Streak]")
{
    ChallengeManager m;
    REQUIRE(m.arm(0));

    // A shoe that meets nothing: the predicate is "win at least 8 hands in the shoe".
    const ShoeRecord shortShoe = makeShoe(3, 2);   // 3 rounds x 2 won = 6
    const ShoeVerdict missed = m.onShoeBooked(shortShoe);
    CHECK(missed.outcome == ShoeVerdict::Outcome::Missed);
    CHECK(missed.byHowMuch == 2);             // 6 of 8: two short, read from the record
    CHECK(missed.streakAfter == 0);
    CHECK(m.currentStreak(0) == 0);
    CHECK(m.bestStreak(0) == 0);
    CHECK_FALSE(m.met(0));

    // A shoe that meets it: the streak starts at 1 and the met set gains the id.
    const ShoeVerdict first = m.onShoeBooked(makeShoe(5, 2));   // 10 won
    CHECK(first.outcome == ShoeVerdict::Outcome::Met);
    CHECK(first.byHowMuch == 0);
    CHECK(first.streakAfter == 1);
    CHECK(m.currentStreak(0) == 1);
    CHECK(m.bestStreak(0) == 1);
    CHECK(m.met(0));

    // A second met shoe extends; a miss resets to 0 and never clears the met set.
    const ShoeVerdict second = m.onShoeBooked(makeShoe(6, 2));  // 12 won
    CHECK(second.outcome == ShoeVerdict::Outcome::Met);
    CHECK(second.streakAfter == 2);
    CHECK(m.currentStreak(0) == 2);
    CHECK(m.bestStreak(0) == 2);

    const ShoeVerdict lapse = m.onShoeBooked(makeShoe(2, 1));   // 2 won
    CHECK(lapse.outcome == ShoeVerdict::Outcome::Missed);
    CHECK(lapse.byHowMuch == 6);
    CHECK(lapse.streakAfter == 0);
    CHECK(m.currentStreak(0) == 0);
    CHECK(m.bestStreak(0) == 2);   // best survives the break
    CHECK(m.met(0));               // a met set member is never taken back

    // The near-miss is record-derived: the accumulators have already been reset by the boundary
    // that produced this verdict, so a byHowMuch read off them would now be a lie.
    CHECK(m.currentStreak(0) == 0);

    // Nothing armed: booking a shoe resolves nothing and moves nothing.
    m.disarm();
    const ShoeVerdict none = m.onShoeBooked(makeShoe(5, 2));
    CHECK(none.outcome == ShoeVerdict::Outcome::NotShoe);
    CHECK(none.streakAfter == 0);
    CHECK(m.currentStreak(0) == 0);
}

// ---------------------------------------------------------------------------
// 3. The (constraint, predicate) pair validator.
//
// A challenge must never be un-completable by accident: a predicate that needs surrender cannot be
// armed under a constraint that turns surrender off, and a predicate that needs a SECOND split
// cannot be armed under maxSplitHands 2. The pair is rejected where the manager is built, and
// arm() refuses it, so a player can never be handed a shoe they cannot win.
// ---------------------------------------------------------------------------
TEST_CASE("ChallengeManager: an un-completable (constraint, predicate) pair is rejected at construction", "[Challenge][Validation]")
{
    // The table is small and every entry is named by id, so the case can ask for one by number.
    CHECK_FALSE(Challenge::table().empty());
    const ChallengeDef* needsSurrender = Challenge::find(1);
    REQUIRE(needsSurrender != nullptr);

    // The pair the table itself carries: a predicate that requires surrender under a constraint
    // that turns it off. The validator catches it.
    CHECK_FALSE(Challenge::completable(*needsSurrender));

    // The same predicate under a constraint that leaves surrender available is fine.
    const Constraint off = noSurrenderConstraint();
    const Constraint on = surrenderOnConstraint();
    CHECK_FALSE(Challenge::completable(Challenge::requiredAffordance(1), off));
    CHECK(Challenge::completable(Challenge::requiredAffordance(1), on));

    // A predicate that asks nothing of the rules is always completable.
    CHECK(Challenge::completable(FieldMask{}, off));

    // Rejected at construction: the manager's armable set never contains it, so arm() refuses it
    // and nothing armed changes.
    ChallengeManager m;
    CHECK_FALSE(m.arm(1));
    CHECK(m.active() == -1);

    // And an id the table does not have at all is refused the same way.
    CHECK_FALSE(m.arm(9999));
    CHECK(m.active() == -1);

    // The completable ones are accepted, and arming a second replaces the first (A9 #9: exactly
    // one at a time -- there is no multi-arm set).
    REQUIRE(m.arm(0));
    CHECK(m.active() == 0);
    REQUIRE(m.arm(2));
    CHECK(m.active() == 2);
}

// ---------------------------------------------------------------------------
// 4. The feed never moves a streak, and the near-miss survives the boundary.
//
// recordHand() updates accumulators only; the streak break lives in exactly one place. And the
// margin a MISS names is computed from the RECORD, so it is still right once resetPerShoe() has
// run -- the summary is drawn after the boundary.
// ---------------------------------------------------------------------------
TEST_CASE("ChallengeManager: recordHand never moves a streak, and the near-miss is read from the record", "[Challenge][Feed]")
{
    ChallengeManager m;
    REQUIRE(m.arm(0));

    // Feed a shoe's worth of winning hands through the SAME HandEvent the achievements consume.
    for (int i = 0; i < 12; ++i)
    {
        AchievementManager::HandEvent e;
        e.wonAny = true;
        e.bet = 10;
        m.recordHand(e, 1);
    }

    // Nothing moved: no streak, no met set, no verdict.
    CHECK(m.currentStreak(0) == 0);
    CHECK(m.bestStreak(0) == 0);
    CHECK_FALSE(m.met(0));

    // The boundary is what resolves, and it resolves from the RECORD it is handed -- the
    // accumulators above are deliberately about a different shoe.
    const ShoeRecord booked = makeShoe(3, 2);   // 6 won: two short of 8
    const ShoeVerdict missed = m.onShoeBooked(booked);
    CHECK(missed.outcome == ShoeVerdict::Outcome::Missed);
    CHECK(missed.byHowMuch == 2);

    // The same verdict a second time: the accumulators have been reset by the boundary that
    // produced the first one, so a margin read off them would now be a lie. The record has not
    // changed, and neither has the number.
    const ShoeVerdict again = m.onShoeBooked(booked);
    CHECK(again.outcome == ShoeVerdict::Outcome::Missed);
    CHECK(again.byHowMuch == 2);
}

// ---------------------------------------------------------------------------
// The tag, additive under the schema policy (rule 6): written unconditionally, read with a default.
// A profile written before the tag exists loads with false / -1 and is otherwise unchanged, and a
// tagged shoe still feeds the career aggregates -- the router is untouched (A9 #8: hiding them would
// make the career history a lie about what was played).
// ---------------------------------------------------------------------------
TEST_CASE("A constrained shoe carries its tag, and a profile saved before the tag loads unchanged", "[Challenge][Schema]")
{
    test_support::IsolatedHome home("challenge_tag");
    const std::string path = (home.path() / "tag.json").string();

    PlayerProfile p("Ada");
    ShoeRecord tagged = taggedShoe(0);
    p.addRoundRecord(tagged.rounds[0]);
    p.addRoundRecord(tagged.rounds[1]);
    p.addShoeRecord(tagged);
    p.save(path);

    const PlayerProfile loaded = PlayerProfile::load(path);
    REQUIRE(loaded.getLongHistory().size() == 1);
    CHECK(loaded.getLongHistory()[0].underConstraint == true);
    CHECK(loaded.getLongHistory()[0].constraintId == 0);
    CHECK(handsWonInShoe(loaded.getLongHistory()[0]) == 6);   // the shoe still feeds career history

    // Strip the tag keys: exactly what a pre-tag save looks like.
    nlohmann::json j;
    { std::ifstream in(path); in >> j; }
    // The tag lives on the recorded SHOE, not on the profile root -- a save written before the tag
    // exists is a shoe entry without those two keys.
    for (auto& shoe : j.at("longHistory"))
    {
        shoe.erase("underConstraint");
        shoe.erase("constraintId");
    }
    { std::ofstream out(path); out << j.dump(); }

    const PlayerProfile before = PlayerProfile::load(path);
    REQUIRE(before.getLongHistory().size() == 1);
    CHECK(before.getLongHistory()[0].underConstraint == false);
    CHECK(before.getLongHistory()[0].constraintId == -1);
    CHECK(before.applyRollup().wins == 6);   // the career half is untouched by the missing tag
}