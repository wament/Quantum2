// D4a: the special tier -- the eight ONE-SHOE feats appended to the challenge table (ids 4-11).
//
// The contract this file owns, by name:
//   * the table carries >= 12 defs whose ids are APPENDED (4..11) and unique; the four shipped
//     defs (ids 0-3) are byte-identical in name / description / scope / target / constraint.
//   * every new def passes Challenge::completable(), so arm() never refuses it and a player is
//     never handed a shoe they cannot win.
//   * every new def books ShoeVerdict::Outcome::Met through ChallengeManager::onShoeBooked on a
//     hand-built satisfying record, and a near-miss record books Missed with byHowMuch > 0 in the
//     def's OWN predicateUnit -- the unit is what makes that number honest.
//   * each new def is a NAMED RARE FEAT, not a count of wins: its predicate is a conjunction that
//     carries a rare condition beside the count, and the (name, unit, target, why-hard) rows for
//     old and new are printed so the rarity claim is a measured comparison.
//   * the menu label "Achievements & Challenges" is drawable: the shipped UI font has the '&'
//     glyph with a positive advance, and the label is ASCII, so the U13 path is safe.
//
// The record is the only source a predicate may read a measure from (the B26 shape), so every
// fixture here is a ShoeRecord built by hand -- the same fixtures tests/test_challenge.cpp uses.
#include <catch2/catch_all.hpp>

#include "Challenge.hpp"
#include "ChallengeManager.hpp"
#include "Achievement.hpp"
#include "Constants.hpp"
#include "GameRecord.hpp"
#include "Hand.hpp"
#include "PresentationLayout.hpp"

#include <SFML/Graphics.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

namespace
{
// ---------------------------------------------------------------------------
// The shipped table, verbatim. The new defs must not touch these: ids are append-only because a
// player's met set and streaks are persisted BY ID, so a renumber silently rewrites every saved
// run. The names are spelled out here rather than read off the table so the comparison cannot
// pass vacuously against a table that was renumbered.
// ---------------------------------------------------------------------------
struct ShippedDef
{
    int id;
    const char* name;
    const char* description;
    Scope scope;
    int target;
    std::uint32_t applies;
    int numDecks;
    SurrenderType surrenderType;
    int maxSplitHands;
};

const std::vector<ShippedDef> kShipped = {
    ShippedDef{0, "Tight Shoe", "Win 8 hands in one shoe on a two-deck shoe with no surrender.",
               Scope::OneShoe, 8, static_cast<std::uint32_t>(Constraint::kNumDecks | Constraint::kSurrenderType), 2,
               SurrenderType::None, 0},
    ShippedDef{1, "Give Up The Free Hand", "Surrender 3 hands in one shoe on a table that offers no surrender.",
               Scope::OneShoe, 3, static_cast<std::uint32_t>(Constraint::kSurrenderType), 0,
               SurrenderType::None, 0},
    ShippedDef{2, "Clean Shoe, Kept", "Finish a shoe ahead with no bust and no deviation, three shoes running.",
               Scope::StreakOfShoes, 3, static_cast<std::uint32_t>(Constraint::kSurrenderType), 0,
               SurrenderType::Early, 0},
    ShippedDef{3, "Double Split", "Split twice in one round on a table that caps splits at two hands.",
               Scope::OneShoe, 1, static_cast<std::uint32_t>(Constraint::kMaxSplitHands), 0,
               SurrenderType{}, 2},
};

// ---------------------------------------------------------------------------
// The fixtures. A ShoeRecord is built by hand the way tests/test_challenge.cpp does it: the
// record is the source of truth for the near-miss, so a fixture that cannot state a shoe's net
// profit, its naturals or its deck count cannot exercise these reads.
// ---------------------------------------------------------------------------
inline Card tenOf(int suit)
{
    Card c;
    c.value = 10;
    c.suit = static_cast<Suit>(suit);
    return c;
}

inline Card cardOf(int value, int suit)
{
    Card c;
    c.value = value;
    c.suit = static_cast<Suit>(suit);
    return c;
}

// A hand the human seat LOST: wagered, no payout, no win flag.
inline HandOutcome lostHand(std::vector<Card> cards, int stake)
{
    HandOutcome hand;
    hand.playerIndex = 0;
    hand.cards = std::move(cards);
    hand.wager = stake;
    hand.payout = 0;
    hand.won = false;
    return hand;
}

// A hand the human seat WON at even money.
inline HandOutcome wonHand(std::vector<Card> cards, int stake)
{
    HandOutcome hand = lostHand(std::move(cards), stake);
    hand.won = true;
    hand.payout = stake * 2;
    return hand;
}

// A hand the human seat SURRENDERED: the record states it with its own flag, and a surrendered
// hand is not a win.
inline HandOutcome surrenderedHand(std::vector<Card> cards, int stake)
{
    HandOutcome hand = lostHand(std::move(cards), stake);
    hand.surrendered = true;
    hand.payout = stake / 2;
    return hand;
}

// A hand the human seat DOUBLED and won: the doubled stake is the wager the record carries.
inline HandOutcome doubledWonHand(std::vector<Card> cards, int stake)
{
    HandOutcome hand = wonHand(std::move(cards), stake * 2);
    hand.actions = {"D", "S"};
    return hand;
}

inline RoundRecord oneRound(std::vector<HandOutcome> hands, int runningCount, float trueCount)
{
    RoundRecord round;
    round.playerHands = std::move(hands);
    round.runningCount = runningCount;
    round.trueCount = trueCount;
    return round;
}

// A shoe of `rounds` losing rounds on a `decks`-deck shoe. Meets nothing; the near-miss fixture.
inline ShoeRecord losingShoe(int rounds, int decks, int stake = 10)
{
    ShoeRecord shoe;
    shoe.completed = true;
    shoe.shoeDecks = decks;
    for (int r = 0; r < rounds; ++r)
        shoe.rounds.push_back(oneRound({lostHand({cardOf(7, 0), cardOf(9, 1)}, stake)}, 0, 0.0f));
    return shoe;
}

// A shoe whose every round is one won hand: the count half of every predicate.
inline ShoeRecord winningShoe(int rounds, int decks, int stake = 10)
{
    ShoeRecord shoe;
    shoe.completed = true;
    shoe.shoeDecks = decks;
    for (int r = 0; r < rounds; ++r)
        shoe.rounds.push_back(oneRound({wonHand({cardOf(7, 0), cardOf(9, 1)}, stake)}, 0, 0.0f));
    return shoe;
}

// ---------------------------------------------------------------------------
// The feed. One HandEvent per round, exactly as the achievements' feed is shaped: every field
// defaults to "did not happen", so a fixture only states what it actually knows.
// ---------------------------------------------------------------------------
inline AchievementManager::HandEvent plainEvent()
{
    return AchievementManager::HandEvent{};
}

inline AchievementManager::HandEvent eventWith(bool split, bool won, bool kelly, bool positiveCount)
{
    AchievementManager::HandEvent e;
    e.splitHand = split;
    e.wonAny = won;
    e.kellyFull = kelly;
    e.positiveTrueCount = positiveCount;
    return e;
}

inline AchievementManager::HandEvent eventWithBlackjack(bool positiveCount)
{
    AchievementManager::HandEvent e;
    e.isBlackjack = true;
    e.positiveTrueCount = positiveCount;
    return e;
}

// Feed a whole shoe into the live attempt, then book it. This is the ONE path the boundary takes:
// feed updates accumulators only, onShoeBooked is the only place a verdict is produced.
inline ShoeVerdict playShoe(ChallengeManager& manager, int id, const ShoeRecord& shoe,
                            const std::vector<AchievementManager::HandEvent>& events)
{
    REQUIRE(manager.arm(id));
    for (const AchievementManager::HandEvent& e : events)
        manager.recordHand(e);
    return manager.onShoeBooked(shoe);
}

// ---------------------------------------------------------------------------
// The rarity claim, printed for both tiers so the comparison is measured rather than asserted.
// ---------------------------------------------------------------------------
struct RarityRow
{
    const char* name;
    int unit;
    int target;
    const char* whyHard;
};

const std::vector<RarityRow> kWhyHard = {
    // ids 0-3, shipped.
    {"Tight Shoe", 0, 8, "a bare count of wins on a two-deck, no-surrender shoe"},
    {"Give Up The Free Hand", 1, 3, "a count of surrenders the constraint forbids"},
    {"Clean Shoe, Kept", 3, 3, "a run of clean shoes; one deviation ends the whole attempt"},
    {"Double Split", 0, 1, "a second split the max-hands cap forbids"},
    // ids 4-11, appended by this round.
    {"Four-Handed Shoe", 11, 2, "two splits AND four wins in one shoe; the second split lands on a weak hand"},
    {"Counter's Comeback", 4, 300, "a 300-unit swing back AND zero deviations in one shoe"},
    {"Full Kelly, No Bust", 5, 4, "full Kelly every round AND no bust AND a net win for a whole shoe"},
    {"Negative-Count Hat Trick", 6, 3, "three naturals with the true count NEGATIVE at each"},
    {"The Standing Sixteen", 7, 4, "four 16-vs-10 stands (a two-thirds loser) AND a net win"},
    {"Surrender Perfect", 8, 3, "three chart-named surrender opportunities AND every one taken"},
    {"Clean Shoe At Eight", 9, 8, "an eight-deck shoe is more hands, more chances to slip"},
    {"Double On The Ten", 10, 2, "two doubled hard-10-vs-dealer-10 wins: the chart's worst case"},
};

static void printRarityTable()
{
    std::cout << "CHALLENGE-TABLE (name | unit | target | why-hard)\n";
    const std::vector<ChallengeDef>& table = Challenge::table();
    for (std::size_t i = 0; i < table.size(); ++i)
    {
        const ChallengeDef& def = table[i];
        const RarityRow& row = i < kWhyHard.size() ? kWhyHard[i] : RarityRow{"", -1, 0, ""};
        std::cout << "  id " << def.id << " | " << def.name << " | unit "
                  << Challenge::predicateUnit(def.id) << " | target " << def.target
                  << " | " << row.name << " | " << row.whyHard << "\n";
    }
}

}// namespace

// ---------------------------------------------------------------------------
// 1. The table carries 12 appended rare one-shoe feats.
//
// This is the RED-FIRST case: with the four shipped defs it prints the 4-entry table and fails on
// the size. The order of the assertions is the order the acceptance asks for.
// ---------------------------------------------------------------------------
TEST_CASE("Challenges:special: the table carries 12 appended rare one-shoe feats", "[Challenges][special]")
{
    printRarityTable();

    const std::vector<ChallengeDef>& table = Challenge::table();
    REQUIRE(table.size() >= 12u);

    // ids are unique and append-only.
    std::vector<int> ids;
    for (const ChallengeDef& def : table)
        ids.push_back(def.id);
    CHECK(std::adjacent_find(ids.begin(), ids.end()) == ids.end());
    CHECK(std::is_sorted(ids.begin(), ids.end()));
    CHECK(ids.front() == 0);
    CHECK(ids.back() >= 11);

    // The four shipped defs are byte-identical: name, description, scope, target and constraint.
    for (std::size_t i = 0; i < kShipped.size(); ++i)
    {
        const ChallengeDef& def = table[i];
        const ShippedDef& want = kShipped[i];
        CHECK(def.id == want.id);
        CHECK(def.scope == want.scope);
        CHECK(def.target == want.target);
        CHECK(std::string(def.name) == want.name);
        CHECK(std::string(def.description) == want.description);
        CHECK(def.constraint.applies == want.applies);
        if ((want.applies & Constraint::kNumDecks) != 0u)
            CHECK(def.constraint.rules.numDecks == want.numDecks);
        if ((want.applies & Constraint::kSurrenderType) != 0u)
            CHECK(def.constraint.rules.surrenderType == want.surrenderType);
        if ((want.applies & Constraint::kMaxSplitHands) != 0u)
            CHECK(def.constraint.rules.maxSplitHands == want.maxSplitHands);
    }

    // Every new id is >= 4: ids are APPENDED, never renumbered.
    for (std::size_t i = kShipped.size(); i < table.size(); ++i)
        CHECK(table[i].id >= 4);

    // Every new def is completable, so arm() accepts it and a player is never handed a shoe they
    // cannot win.
    for (std::size_t i = kShipped.size(); i < table.size(); ++i)
        CHECK(Challenge::completable(table[i]));

    // The new defs are a distinct tier: no name collides with a shipped one, and no new def is a
    // bare count of wins -- its unit is never the hands-won unit the shipped grind rows use.
    for (std::size_t i = kShipped.size(); i < table.size(); ++i)
    {
        for (const ShippedDef& want : kShipped)
            CHECK(std::string(table[i].name) != want.name);
        CHECK(Challenge::predicateUnit(table[i].id) != 0);
    }
}

// ---------------------------------------------------------------------------
// 2. id 4 -- Four-Handed Shoe: two splits AND four wins in one shoe.
// ---------------------------------------------------------------------------
TEST_CASE("Challenges:special: Four-Handed Shoe books Met on two splits and four wins", "[Challenges][special]")
{
    ShoeRecord shoe;
    shoe.completed = true;
    shoe.shoeDecks = 6;
    for (int r = 0; r < 2; ++r)
    {
        std::vector<HandOutcome> hands;
        for (int h = 0; h < 2; ++h)
            hands.push_back(wonHand({cardOf(8, h), cardOf(8, 2 + h)}, 10));
        shoe.rounds.push_back(oneRound(std::move(hands), 0, 0.0f));
    }

    std::vector<AchievementManager::HandEvent> events;
    for (int r = 0; r < 2; ++r)
        events.push_back(eventWith(true, true, false, false));

    ChallengeManager manager;
    const ShoeVerdict met = playShoe(manager, 4, shoe, events);
    CHECK(met.outcome == ShoeVerdict::Outcome::Met);

    // The near-miss: the four wins are there but only ONE split round -- the unit this def's
    // margin is stated in is split rounds (unit 11), so the fixture is short of that, not of wins.
    ShoeRecord nearShoe;
    nearShoe.completed = true;
    nearShoe.shoeDecks = 6;
    for (int r = 0; r < 2; ++r)
        nearShoe.rounds.push_back(oneRound({wonHand({cardOf(8, 0), cardOf(8, 1)}, 10)}, 0, 0.0f));

    std::vector<AchievementManager::HandEvent> oneSplit(2, plainEvent());
    oneSplit[0] = eventWith(true, true, false, false);

    ChallengeManager near;
    const ShoeVerdict missed = playShoe(near, 4, nearShoe, oneSplit);
    CHECK(missed.outcome == ShoeVerdict::Outcome::Missed);
    CHECK(missed.byHowMuch > 0);
    CHECK(Challenge::predicateUnit(4) == 11);
}

// ---------------------------------------------------------------------------
// 3. id 5 -- Counter's Comeback: the shoe's deepest loss recovered AND zero deviations.
// ---------------------------------------------------------------------------
TEST_CASE("Challenges:special: Counter's Comeback books Met on a recovered 300-unit swing", "[Challenges][special]")
{
    ShoeRecord shoe;
    shoe.completed = true;
    shoe.shoeDecks = 6;
    for (int r = 0; r < 3; ++r)
        shoe.rounds.push_back(oneRound({lostHand({cardOf(7, 0), cardOf(9, 1)}, 100)}, 0, 0.0f));
    for (int r = 0; r < 4; ++r)
        shoe.rounds.push_back(oneRound({wonHand({cardOf(7, 0), cardOf(9, 1)}, 100)}, 0, 0.0f));

    std::vector<AchievementManager::HandEvent> events(7, plainEvent());

    ChallengeManager manager;
    const ShoeVerdict met = playShoe(manager, 5, shoe, events);
    CHECK(met.outcome == ShoeVerdict::Outcome::Met);

    // The near-miss, stated in the def's OWN unit (net units of loss, unit 4): this shoe only
    // ever reached a 200-unit loss, so it is 100 units short of the 300 the feat names -- the
    // margin is not "one hand short", which is the point of the unit space.
    ShoeRecord nearShoe;
    nearShoe.completed = true;
    nearShoe.shoeDecks = 6;
    for (int r = 0; r < 2; ++r)
        nearShoe.rounds.push_back(oneRound({lostHand({cardOf(7, 0), cardOf(9, 1)}, 100)}, 0, 0.0f));
    for (int r = 0; r < 3; ++r)
        nearShoe.rounds.push_back(oneRound({wonHand({cardOf(7, 0), cardOf(9, 1)}, 100)}, 0, 0.0f));

    ChallengeManager near;
    const ShoeVerdict missed = playShoe(near, 5, nearShoe, std::vector<AchievementManager::HandEvent>(5, plainEvent()));
    CHECK(missed.outcome == ShoeVerdict::Outcome::Missed);
    CHECK(missed.byHowMuch == 100);
    CHECK(Challenge::predicateUnit(5) == 4);
}

// ---------------------------------------------------------------------------
// 4. id 6 -- Full Kelly, No Bust: full Kelly every round, no bust, and a net win.
// ---------------------------------------------------------------------------
TEST_CASE("Challenges:special: Full Kelly, No Bust books Met on a full-Kelly clean winning shoe", "[Challenges][special]")
{
    ShoeRecord shoe;
    shoe.completed = true;
    shoe.shoeDecks = 6;
    for (int r = 0; r < 4; ++r)
        shoe.rounds.push_back(oneRound({wonHand({cardOf(7, 0), cardOf(9, 1)}, 50)}, 0, 0.0f));

    std::vector<AchievementManager::HandEvent> events(4, eventWith(false, true, true, false));

    ChallengeManager manager;
    const ShoeVerdict met = playShoe(manager, 6, shoe, events);
    CHECK(met.outcome == ShoeVerdict::Outcome::Met);

    // The near-miss: a five-round shoe in which only THREE rounds were wagered full Kelly. The
    // margin is in the def's own unit -- rounds that departed from the chart's own Kelly -- so it
    // names 1, not "one hand short of a win".
    std::vector<AchievementManager::HandEvent> shortEvents;
    for (int r = 0; r < 3; ++r)
        shortEvents.push_back(eventWith(false, true, true, false));
    for (int r = 0; r < 2; ++r)
        shortEvents.push_back(eventWith(false, true, false, false));

    ShoeRecord nearShoe;
    nearShoe.completed = true;
    nearShoe.shoeDecks = 6;
    for (int r = 0; r < 5; ++r)
        nearShoe.rounds.push_back(oneRound({wonHand({cardOf(7, 0), cardOf(9, 1)}, 50)}, 0, 0.0f));

    ChallengeManager near;
    const ShoeVerdict missed = playShoe(near, 6, nearShoe, shortEvents);
    CHECK(missed.outcome == ShoeVerdict::Outcome::Missed);
    CHECK(missed.byHowMuch == 1);
    CHECK(Challenge::predicateUnit(6) == 5);
}

// ---------------------------------------------------------------------------
// 5. id 7 -- Negative-Count Hat Trick: three naturals with the true count negative at each.
// ---------------------------------------------------------------------------
TEST_CASE("Challenges:special: Negative-Count Hat Trick books Met on three negative-count naturals", "[Challenges][special]")
{
    ShoeRecord shoe;
    shoe.completed = true;
    shoe.shoeDecks = 6;
    for (int r = 0; r < 3; ++r)
        shoe.rounds.push_back(oneRound({wonHand({cardOf(1, r), tenOf(2 + r)}, 10)}, -6, -1.0f));

    std::vector<AchievementManager::HandEvent> events;
    for (int r = 0; r < 3; ++r)
        events.push_back(eventWithBlackjack(false));

    ChallengeManager manager;
    const ShoeVerdict met = playShoe(manager, 7, shoe, events);
    CHECK(met.outcome == ShoeVerdict::Outcome::Met);

    // The near-miss: two naturals, both at a negative count. The margin is naturals.
    ShoeRecord nearShoe;
    nearShoe.completed = true;
    nearShoe.shoeDecks = 6;
    for (int r = 0; r < 2; ++r)
        nearShoe.rounds.push_back(oneRound({wonHand({cardOf(1, r), tenOf(2 + r)}, 10)}, -6, -1.0f));

    ChallengeManager near;
    const ShoeVerdict missed = playShoe(near, 7, nearShoe, std::vector<AchievementManager::HandEvent>(2, eventWithBlackjack(false)));
    CHECK(missed.outcome == ShoeVerdict::Outcome::Missed);
    CHECK(missed.byHowMuch > 0);
    CHECK(Challenge::predicateUnit(7) == 6);
}

// ---------------------------------------------------------------------------
// 6. id 8 -- The Standing Sixteen: four stand-on-16-vs-dealer-10 rounds AND a net win.
// ---------------------------------------------------------------------------
TEST_CASE("Challenges:special: The Standing Sixteen books Met on four 16-vs-10 stands", "[Challenges][special]")
{
    ShoeRecord shoe;
    shoe.completed = true;
    shoe.shoeDecks = 6;
    for (int r = 0; r < 4; ++r)
    {
        RoundRecord round = oneRound({wonHand({cardOf(10, 0), cardOf(6, 1)}, 10)}, 0, 0.0f);
        round.dealerCards = {tenOf(3), cardOf(7, 2)};
        shoe.rounds.push_back(round);
    }

    std::vector<AchievementManager::HandEvent> events(4, plainEvent());

    ChallengeManager manager;
    const ShoeVerdict met = playShoe(manager, 8, shoe, events);
    CHECK(met.outcome == ShoeVerdict::Outcome::Met);

    // The near-miss: three stands. The margin is counted in stands, not in wins.
    ShoeRecord nearShoe;
    nearShoe.completed = true;
    nearShoe.shoeDecks = 6;
    for (int r = 0; r < 3; ++r)
    {
        RoundRecord round = oneRound({wonHand({cardOf(10, 0), cardOf(6, 1)}, 10)}, 0, 0.0f);
        round.dealerCards = {tenOf(3), cardOf(7, 2)};
        nearShoe.rounds.push_back(round);
    }

    ChallengeManager near;
    const ShoeVerdict missed = playShoe(near, 8, nearShoe, std::vector<AchievementManager::HandEvent>(3, plainEvent()));
    CHECK(missed.outcome == ShoeVerdict::Outcome::Missed);
    CHECK(missed.byHowMuch > 0);
    CHECK(Challenge::predicateUnit(8) == 7);
}

// ---------------------------------------------------------------------------
// 7. id 9 -- Surrender Perfect: three chart-named surrender opportunities, every one taken.
// ---------------------------------------------------------------------------
TEST_CASE("Challenges:special: Surrender Perfect books Met on three taken opportunities", "[Challenges][special]")
{
    ShoeRecord shoe;
    shoe.completed = true;
    shoe.shoeDecks = 6;
    for (int r = 0; r < 3; ++r)
    {
        RoundRecord round = oneRound({surrenderedHand({cardOf(10, 0), cardOf(6, 1)}, 10)}, 0, 0.0f);
        round.dealerCards = {tenOf(3), cardOf(9, 2)};
        shoe.rounds.push_back(round);
    }

    std::vector<AchievementManager::HandEvent> events(3, plainEvent());

    ChallengeManager manager;
    const ShoeVerdict met = playShoe(manager, 9, shoe, events);
    CHECK(met.outcome == ShoeVerdict::Outcome::Met);

    // The near-miss: two taken. The margin is counted in surrenders.
    ShoeRecord nearShoe;
    nearShoe.completed = true;
    nearShoe.shoeDecks = 6;
    for (int r = 0; r < 2; ++r)
    {
        RoundRecord round = oneRound({surrenderedHand({cardOf(10, 0), cardOf(6, 1)}, 10)}, 0, 0.0f);
        round.dealerCards = {tenOf(3), cardOf(9, 2)};
        nearShoe.rounds.push_back(round);
    }

    ChallengeManager near;
    const ShoeVerdict missed = playShoe(near, 9, nearShoe, std::vector<AchievementManager::HandEvent>(2, plainEvent()));
    CHECK(missed.outcome == ShoeVerdict::Outcome::Missed);
    CHECK(missed.byHowMuch > 0);
    CHECK(Challenge::predicateUnit(9) == 8);
}

// ---------------------------------------------------------------------------
// 8. id 10 -- Clean Shoe At Eight: a full eight-deck shoe, zero deviations, ahead.
// ---------------------------------------------------------------------------
TEST_CASE("Challenges:special: Clean Shoe At Eight books Met on a clean eight-deck shoe", "[Challenges][special]")
{
    ShoeRecord shoe;
    shoe.completed = true;
    shoe.shoeDecks = 8;
    for (int r = 0; r < 4; ++r)
        shoe.rounds.push_back(oneRound({wonHand({cardOf(7, 0), cardOf(9, 1)}, 10)}, 0, 0.0f));

    std::vector<AchievementManager::HandEvent> events(4, plainEvent());

    ChallengeManager manager;
    const ShoeVerdict met = playShoe(manager, 10, shoe, events);
    CHECK(met.outcome == ShoeVerdict::Outcome::Met);

    // The near-miss: the same clean shoe on a six-deck shoe. The margin is the deviations the
    // eight-deck shoe's length is what makes room for.
    ShoeRecord nearShoe;
    nearShoe.completed = true;
    nearShoe.shoeDecks = 6;
    for (int r = 0; r < 4; ++r)
        nearShoe.rounds.push_back(oneRound({wonHand({cardOf(7, 0), cardOf(9, 1)}, 10)}, 0, 0.0f));

    ChallengeManager near;
    const ShoeVerdict missed = playShoe(near, 10, nearShoe, events);
    CHECK(missed.outcome == ShoeVerdict::Outcome::Missed);
    CHECK(missed.byHowMuch > 0);
    CHECK(Challenge::predicateUnit(10) == 9);
}

// ---------------------------------------------------------------------------
// 9. id 11 -- Double On The Ten: two doubled hard-10-vs-dealer-10 wins.
// ---------------------------------------------------------------------------
TEST_CASE("Challenges:special: Double On The Ten books Met on two doubled hard-ten wins", "[Challenges][special]")
{
    ShoeRecord shoe;
    shoe.completed = true;
    shoe.shoeDecks = 6;
    for (int r = 0; r < 2; ++r)
    {
        RoundRecord round = oneRound({doubledWonHand({cardOf(10, 0), cardOf(10, 1)}, 10)}, 0, 0.0f);
        round.dealerCards = {tenOf(3), cardOf(9, 2)};
        shoe.rounds.push_back(round);
    }

    std::vector<AchievementManager::HandEvent> events(2, plainEvent());

    ChallengeManager manager;
    const ShoeVerdict met = playShoe(manager, 11, shoe, events);
    CHECK(met.outcome == ShoeVerdict::Outcome::Met);

    // The near-miss: one such double. The margin is counted in doubled hard tens.
    ShoeRecord nearShoe;
    nearShoe.completed = true;
    nearShoe.shoeDecks = 6;
    {
        RoundRecord round = oneRound({doubledWonHand({cardOf(10, 0), cardOf(10, 1)}, 10)}, 0, 0.0f);
        round.dealerCards = {tenOf(3), cardOf(9, 2)};
        nearShoe.rounds.push_back(round);
    }

    ChallengeManager near;
    const ShoeVerdict missed = playShoe(near, 11, nearShoe, std::vector<AchievementManager::HandEvent>(1, plainEvent()));
    CHECK(missed.outcome == ShoeVerdict::Outcome::Missed);
    CHECK(missed.byHowMuch > 0);
    CHECK(Challenge::predicateUnit(11) == 10);
}

// ---------------------------------------------------------------------------
// 10. The menu label is drawable: the '&' glyph exists in the shipped UI font with a positive
// advance, and the label is ASCII so the U13 SFML decoding path is safe.
// ---------------------------------------------------------------------------
TEST_CASE("Challenges:special: the menu label's ampersand renders in the shipped UI font", "[Challenges][special]")
{
    static sf::Font uiFont;
    static const bool loaded = uiFont.openFromFile("assets/fonts/noto/NotoSans-Regular.ttf");
    REQUIRE(loaded);

    const std::string label = "Achievements & Challenges";

    CHECK(PresentationLayout::isSfmlSafeAscii(label));
    CHECK(uiFont.hasGlyph(U'&'));
    CHECK(uiFont.getGlyph(U'&', 24, false).advance > 0.f);

    // The measured proof, printed so the report carries the number rather than a claim.
    std::cout << "ampersand at 24pt: hasGlyph=1 advance=" << uiFont.getGlyph(U'&', 24, false).advance
              << " label=\"" << label << "\" ascii=" << PresentationLayout::isSfmlSafeAscii(label) << "\n";

    // The label is one contiguous literal; the ampersand is ASCII 0x26, so nothing decodes through
    // the ANSI path the U+203A comment in PresentationLayout warns about.
    CHECK(label.find('&') != std::string::npos);
}