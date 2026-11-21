// B6a: the challenge streak, and the one thing it must never do -- treat a continuation as a shoe.
//
// A streak is settled at BOOKING time, in exactly one place (onShoeBooked), because the per-mode
// history vectors are capped 30/20/20: a streak read by scanning history later would silently read
// a window. A continuation shoe (isContinuation) is NOT a new shoe -- the deck ran out mid-hand and
// the same session continued -- so it advances nothing and breaks nothing. That is the whole
// contract of this TU, and it is the same definition of continuation the rest of the tree uses
// (rule 2: a seed describes a fresh shoe; a continuation is a different object).
//
// The streak body is modelled on PlayerProfile::commitDailyResult(): MET advances, a miss resets to
// 0, and the near-miss names the margin.
#include <catch2/catch_all.hpp>

#include "Challenge.hpp"
#include "ChallengeManager.hpp"
#include "Constants.hpp"
#include "GameRecord.hpp"
#include "PlayerProfile.hpp"
#include "Serialization.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include "test_support.hpp"

namespace fs = std::filesystem;

// ---------------------------------------------------------------------------
// Fixtures. A ShoeRecord is built by hand the way tests/test_shoe_mode.cpp does it, and a
// continuation is the same shoe with isContinuation set -- the record of a session whose deck ran
// out mid-hand. Nothing here redefines what a continuation is.
// ---------------------------------------------------------------------------
static ShoeRecord makeShoe(int rounds, int handsWonPerRound)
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
            won.wager = 10;
            won.payout = 20;
            round.playerHands.push_back(won);
        }
        HandOutcome lost;
        lost.playerIndex = 0;
        lost.won = false;
        lost.wager = 10;
        lost.payout = 0;
        round.playerHands.push_back(lost);
        shoe.rounds.push_back(round);
    }
    return shoe;
}

static ShoeRecord continuationOf(const ShoeRecord& shoe)
{
    ShoeRecord continued = shoe;
    continued.isContinuation = true;
    continued.shoeCardCount = 41;   // a reshuffle of what remained, not a fresh shoe
    return continued;
}

// ---------------------------------------------------------------------------
// The named case: a continuation is not a new shoe.
//
// A deck that runs out mid-hand produces a second ShoeRecord for the SAME session. If that record
// booked a streak, one shoe would count twice -- and, worse, a losing continuation would end a
// streak the player never actually failed. So the boundary must report NotShoe and move nothing,
// in both directions: a met streak stays met, and a broken one is not repaired.
// ---------------------------------------------------------------------------
TEST_CASE("Challenge streak: a continuation shoe advances nothing and breaks nothing", "[Challenge][Streak][Continuation]")
{
    ChallengeManager m;
    REQUIRE(m.arm(0));

    // A met shoe starts the streak at 1.
    const ShoeRecord met = makeShoe(5, 2);   // 10 won
    CHECK(m.onShoeBooked(met).outcome == ShoeVerdict::Outcome::Met);
    CHECK(m.currentStreak(0) == 1);
    CHECK(m.bestStreak(0) == 1);

    // Its continuation: the same session's deck, reshuffled. Nothing moves -- not the streak, not
    // the met set, and the verdict says so rather than reporting a Met twice.
    const ShoeVerdict continued = m.onShoeBooked(continuationOf(met));
    CHECK(continued.outcome == ShoeVerdict::Outcome::NotShoe);
    CHECK(continued.streakAfter == 1);
    CHECK(continued.byHowMuch == 0);
    CHECK(m.currentStreak(0) == 1);
    CHECK(m.bestStreak(0) == 1);
    CHECK(m.met(0));

    // A continuation of a LOSING shoe must not break a streak either -- the player did not fail a
    // shoe, they are still inside one.
    const ShoeVerdict continuedLoss = m.onShoeBooked(continuationOf(makeShoe(2, 1)));
    CHECK(continuedLoss.outcome == ShoeVerdict::Outcome::NotShoe);
    CHECK(continuedLoss.streakAfter == 1);
    CHECK(m.currentStreak(0) == 1);

    // The next REAL shoe is the one that moves the streak.
    const ShoeVerdict next = m.onShoeBooked(makeShoe(6, 2));   // 12 won
    CHECK(next.outcome == ShoeVerdict::Outcome::Met);
    CHECK(next.streakAfter == 2);
    CHECK(m.currentStreak(0) == 2);
    CHECK(m.bestStreak(0) == 2);
}

// ---------------------------------------------------------------------------
// The streak survives a save/reload mid-run, and survives the 30/20/20 eviction, because it was
// settled at booking rather than read back off a history window.
// ---------------------------------------------------------------------------
TEST_CASE("Challenge streak: a mid-run streak survives a save/reload", "[Challenge][Streak][Schema]")
{
    test_support::IsolatedHome home("challenge_streak");
    const std::string path = (home.path() / "midrun.json").string();

    PlayerProfile p("Ada");
    ChallengeManager m;
    REQUIRE(m.arm(0));

    m.onShoeBooked(makeShoe(5, 2));   // met
    m.onShoeBooked(makeShoe(6, 2));   // met: streak 2
    CHECK(m.currentStreak(0) == 2);
    CHECK(m.bestStreak(0) == 2);

    // The profile is the only thing that survives a quit, so the streak has to ride on it.
    p.challengesMetIds = std::vector<int>(1, 0);
    p.challengeProgress.push_back(ChallengeProgress{0, 2, 2});
    p.save(path);

    const PlayerProfile loaded = PlayerProfile::load(path);
    REQUIRE(loaded.challengesMetIds.size() == 1);
    CHECK(loaded.challengesMetIds[0] == 0);
    REQUIRE(loaded.challengeProgress.size() == 1);
    CHECK(loaded.challengeProgress[0].id == 0);
    CHECK(loaded.challengeProgress[0].current == 2);
    CHECK(loaded.challengeProgress[0].best == 2);

    // A fresh manager loads the streak, so the next boundary continues from 2 rather than 0.
    ChallengeManager resumed;
    REQUIRE(resumed.arm(0));
    resumed.loadProgressFrom(loaded.challengeProgress);
    resumed.loadMetIds(loaded.challengesMetIds);
    CHECK(resumed.currentStreak(0) == 2);
    CHECK(resumed.bestStreak(0) == 2);
    CHECK(resumed.met(0));
    CHECK(resumed.onShoeBooked(makeShoe(5, 2)).streakAfter == 3);
    CHECK(resumed.currentStreak(0) == 3);
}

// The additive-schema contract: a save written before the challenge fields existed loads with
// nothing met and no streak -- never a throw, never a wiped profile.
TEST_CASE("A profile saved before the challenge fields existed loads unchanged", "[Challenge][Schema]")
{
    const fs::path path = test_support::temp_path("challenge", "preexisting");

    {
        std::ofstream out(path);
        out << "{ \"name\": \"Ada\", \"bankroll\": 4321, \"gameRules\": { \"numDecks\": 8 } }";
    }

    const PlayerProfile loaded = PlayerProfile::load(path.string());
    CHECK(loaded.getName() == "Ada");
    CHECK(loaded.getBankroll() == 4321);
    CHECK(loaded.gameRules.numDecks == 8);
    CHECK(loaded.challengesMetIds.empty());
    CHECK(loaded.challengeProgress.empty());

    ChallengeManager m;
    CHECK(m.active() == -1);
    CHECK(m.currentStreak(0) == 0);
    CHECK_FALSE(m.met(0));

    fs::remove(path);
}