// B6b (IDEAS.md #7): the challenge SCREEN's wiring -- the arm/disarm control, the constraint
// reaching the next shoe, the record carrying the tag, the Daily never being offered a challenge,
// the streak readout coming from the manager, and the saved profile being untouched by a visit.
//
// RED BEFORE THE CODE: `Game::armChallengeForTest` / `Game::disarmChallengeForTest` /
// `Game::activeChallengeForTest` / `Game::challengesForTest` / `Game::currentShoeRecordForTest`
// do not exist at the start of this round, and `Game` has no `ChallengeManager` member -- so this
// TU does not compile. That compile failure is the red (named in RESULT.md).
//
// Everything here runs headless (`Game game(true)`) inside an `IsolatedHome`, so the profile the
// app writes is a temp file, never the developer's.
#include <catch2/catch_all.hpp>

#include "Game.hpp"
#include "Challenge.hpp"
#include "ChallengeManager.hpp"
#include "Constants.hpp"
#include "GameRecord.hpp"
#include "DailyChallenge.hpp"    // Daily::dailyRules -- the fixed set the Daily owns
#include "PresentationLayout.hpp" // isSfmlSafeAscii: the U13 guard on every new label

#include "PlayerProfile.hpp"     // the profile's challenge fields (rides on PlayerProfile's own json include)

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include "test_support.hpp"

namespace fs = std::filesystem;

// All seven fields a Constraint may overlay, compared field by field (GameRules has no operator==,
// and adding one to a read-only header is not this round's to do).
static bool sameRules(const GameRules& a, const GameRules& b)
{
    return a.numDecks == b.numDecks && a.dealerStandsOnSoft17 == b.dealerStandsOnSoft17 &&
        a.doublesAfterSplitAllowed == b.doublesAfterSplitAllowed && a.resplitAcesAllowed == b.resplitAcesAllowed &&
        a.resplitTensAllowed == b.resplitTensAllowed && a.surrenderType == b.surrenderType &&
        a.maxSplitHands == b.maxSplitHands;
}

// ---------------------------------------------------------------------------
// The seven fields a Constraint may overlay (Challenge's Constraint::FieldMask), as a per-field
// comparison so "differs from the player's rules on EXACTLY the flagged fields" is a real
// assertion. A constraint that is only a label -- the feature's most likely failure mode -- fails
// here rather than passing a whole-struct equality.
// ---------------------------------------------------------------------------
static bool rulesMatchOutsideFlags(const GameRules& got, const GameRules& base, std::uint32_t mask)
{
    using C = Constraint; // the FieldMask enum lives on Challenge's Constraint
    if (mask & C::kNumDecks)
    {
        if (got.numDecks == base.numDecks)
            return false; // the flagged field MUST reach the table
    }
    else if (got.numDecks != base.numDecks)
        return false;

    if (mask & C::kDealerStandsOnSoft17)
    {
        if (got.dealerStandsOnSoft17 == base.dealerStandsOnSoft17)
            return false;
    }
    else if (got.dealerStandsOnSoft17 != base.dealerStandsOnSoft17)
        return false;

    if (mask & C::kDoublesAfterSplit)
    {
        if (got.doublesAfterSplitAllowed == base.doublesAfterSplitAllowed)
            return false;
    }
    else if (got.doublesAfterSplitAllowed != base.doublesAfterSplitAllowed)
        return false;

    if (mask & C::kResplitAces)
    {
        if (got.resplitAcesAllowed == base.resplitAcesAllowed)
            return false;
    }
    else if (got.resplitAcesAllowed != base.resplitAcesAllowed)
        return false;

    if (mask & C::kResplitTens)
    {
        if (got.resplitTensAllowed == base.resplitTensAllowed)
            return false;
    }
    else if (got.resplitTensAllowed != base.resplitTensAllowed)
        return false;

    if (mask & C::kSurrenderType)
    {
        if (got.surrenderType == base.surrenderType)
            return false;
    }
    else if (got.surrenderType != base.surrenderType)
        return false;

    if (mask & C::kMaxSplitHands)
    {
        if (got.maxSplitHands == base.maxSplitHands)
            return false;
    }
    else if (got.maxSplitHands != base.maxSplitHands)
        return false;

    return true;
}

// ---------------------------------------------------------------------------
// The app's own save path under an IsolatedHome -- what a real visit would write.
// ---------------------------------------------------------------------------
static fs::path appProfilePath(const fs::path& home)
{
    return home / ".local/share/blackjack/saves/player_profile.json";
}

// The profile's CHALLENGE state as a canonical string -- the part a challenge is allowed to write.
// The Daily's one-attempt gate legitimately rewrites the career file's Daily keys (SessionLifecycle
// line 435-438), so a whole-file md5 across a Daily run is false by construction; the rule-5 claim
// at stake is that a challenge armed before a Daily writes NO challenge state. (Decision recorded in
// RESULT.md.)
static std::string challengeStateOf(const fs::path& path)
{
    std::ifstream in(path);
    nlohmann::json j;
    if (!(in >> j))
        return "<no profile>";
    std::ostringstream out;
    out << (j.contains("challengesMetIds") ? j["challengesMetIds"].dump() : std::string("null"))
        << (j.contains("challengeProgress") ? j["challengeProgress"].dump() : std::string("null"));
    return out.str();
}

// A whole file as a string -- the byte-identity check.
static std::string readFile(const fs::path& path)
{
    std::ifstream in(path);
    if (!in)
        return {};
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// ---------------------------------------------------------------------------
// Arming applies the constraint to the NEXT shoe and tags its record. The constraint reaching the
// table is the feature's most likely failure mode (a label that changes nothing), so the rules are
// compared field by field against the player's own.
// ---------------------------------------------------------------------------
TEST_CASE("[ChallengeScreen] arming applies the constraint to the next shoe and tags its record", "[ChallengeScreen][Arm]")
{
    test_support::IsolatedHome home("challenge_screen_arm");
    Game game(true);

    const GameRules playerRules = game.getGameRulesForTest();
    REQUIRE(game.armChallengeForTest(0)); // id 0: two decks + surrender off
    const ChallengeDef* def = Challenge::find(0);
    REQUIRE(def != nullptr);
    CHECK(game.activeChallengeForTest() == 0);

    game.startNewShoeWithSeedForTest(1234ULL);

    // The constraint reached the table: the played rules differ from the player's on EXACTLY the
    // flagged fields -- a constraint that is only a label fails here.
    CHECK(rulesMatchOutsideFlags(game.getGameRulesForTest(), playerRules, def->constraint.applies));

    // The record carries the tag (B6a's field, stamped at shoe creation by B6b).
    const ShoeRecord played = game.currentShoeRecordForTest();
    CHECK(played.underConstraint == true);
    CHECK(played.constraintId == 0);
}

// ---------------------------------------------------------------------------
// Disarming leaves the NEXT shoe under the player's own rules and clears the tag.
// ---------------------------------------------------------------------------
TEST_CASE("[ChallengeScreen] disarming leaves the shoe under the player's own rules and clears the tag", "[ChallengeScreen][Disarm]")
{
    test_support::IsolatedHome home("challenge_screen_disarm");
    Game game(true);

    const GameRules playerRules = game.getGameRulesForTest();
    REQUIRE(game.armChallengeForTest(0));
    game.startNewShoeWithSeedForTest(1234ULL);
    CHECK(game.currentShoeRecordForTest().underConstraint == true);

    game.disarmChallengeForTest();
    CHECK(game.activeChallengeForTest() == -1);

    game.startNewShoeWithSeedForTest(4321ULL);
    const GameRules plain = game.getGameRulesForTest();
    CHECK(plain.numDecks == playerRules.numDecks);
    CHECK(plain.surrenderType == playerRules.surrenderType);
    CHECK(plain.maxSplitHands == playerRules.maxSplitHands);
    CHECK(plain.dealerStandsOnSoft17 == playerRules.dealerStandsOnSoft17);
    CHECK(plain.doublesAfterSplitAllowed == playerRules.doublesAfterSplitAllowed);
    CHECK(plain.resplitAcesAllowed == playerRules.resplitAcesAllowed);
    CHECK(plain.resplitTensAllowed == playerRules.resplitTensAllowed);
    CHECK(game.currentShoeRecordForTest().underConstraint == false);
    CHECK(game.currentShoeRecordForTest().constraintId == -1);
}

// ---------------------------------------------------------------------------
// The Daily is never offered a challenge (B6 hard rule 4 -- a rule, not a v1 shortcut, and it is
// said in the UI in the exact locked phrase). armChallenge() refuses while dailyActive_, and a
// Daily's rules are its own fixed set, never an overlay.
// ---------------------------------------------------------------------------
TEST_CASE("[ChallengeScreen] the Daily is never offered a challenge", "[ChallengeScreen][Daily]")
{
    test_support::IsolatedHome home("challenge_screen_daily");
    Game game(true);

    game.startDailySession("2026-11-21", false);
    CHECK(game.dailyActive() == true);
    CHECK(game.activeChallengeForTest() == -1);
    CHECK(game.armChallengeForTest(0) == false); // arm refuses while a Daily is running
    CHECK(game.activeChallengeForTest() == -1);

    // The Daily's rules are its own fixed set -- an armed constraint never reaches them.
    const GameRules daily = game.getGameRulesForTest();
    CHECK(sameRules(daily, Daily::dailyRules()));
}

// ---------------------------------------------------------------------------
// The streak readout comes from the manager's currentStreak/bestStreak -- one source of truth, no
// second counter. The screen's numbers are asserted to BE the manager's, and the streak moves only
// at the shoe boundary (a continuation moves nothing, which test_challenge_streak.cpp already locks
// for the manager itself).
// ---------------------------------------------------------------------------
TEST_CASE("[ChallengeScreen] the streak readout comes from currentStreak/bestStreak", "[ChallengeScreen][Streak]")
{
    test_support::IsolatedHome home("challenge_screen_streak");
    Game game(true);
    REQUIRE(game.armChallengeForTest(0));

    // The screen's numbers ARE the manager's -- the accessors below are the manager's own readouts,
    // not a second counter kept for the screen.
    CHECK(game.challengeCurrentStreakForTest(0) == game.challengeManagerForTest().currentStreak(0));
    CHECK(game.challengeBestStreakForTest(0) == game.challengeManagerForTest().bestStreak(0));
    CHECK(game.challengeCurrentStreakForTest(0) == 0);

    // Drive a real shoe through the round machine so the boundary resolves the predicate.
    game.startNewShoeWithSeedForTest(77ULL);
    game.startTestRound();
    game.testPlayer(0).setPersistable(true);
    for (int r = 0; r < 12; ++r)
    {
        if (r > 0)
            game.nextRoundForTest();
        game.confirmBet();
        game.stand();
        test_support::settleRound(game);
    }

    // The boundary is the ONE place a streak moves: the finished shoe is booked, the verdict is
    // surfaced, and the readout follows the manager.
    const ShoeRecord finished = game.currentShoeRecordForTest();
    CHECK(game.challengeCurrentStreakForTest(0) == game.challengeManagerForTest().currentStreak(0));
    CHECK(game.challengeBestStreakForTest(0) >= game.challengeCurrentStreakForTest(0));
    CHECK(finished.underConstraint == true); // the booked shoe carries the tag into the history
}

// ---------------------------------------------------------------------------
// Rule 5 (a session that opts out leaves the file untouched byte for byte) + the B25 rule (a
// session-scoped preference set on one entry is cleared on EVERY other entry).
//
// DECISION (recorded in RESULT.md): "byte-identical" is asserted over the profile's CHALLENGE
// state, not over the whole file, for the Daily half. The Daily's one-attempt gate rewrites the
// career file's Daily keys on every entry (SessionLifecycle.cpp:435-438 -- beginDailyShoe writes
// dailyStartedOn/dailyActiveSeed/dailyActiveDateKey), so a whole-file md5 across a Daily run is
// false BY CONSTRUCTION, before any challenge code exists. The claim at stake -- the one a
// challenge could break -- is that a challenge armed before a Daily writes NO challenge state.
// The visit half IS asserted over the whole file: a screen is a view and writes nothing.
// ---------------------------------------------------------------------------
TEST_CASE("[ChallengeScreen] a Daily run with a challenge armed leaves the saved profile byte-identical", "[ChallengeScreen][Rule5]")
{
    test_support::IsolatedHome home("challenge_screen_rule5");
    // IsolatedHome is an RAII HOME guard, not a path: the accessor is path(), the convention every
    // other profile test in the suite already uses (test_challenge.cpp:296, test_challenge_streak.cpp:121).
    const fs::path path = appProfilePath(home.path());

    // Seed a profile that HAS challenge state, so "unchanged" cannot pass vacuously.
    PlayerProfile seeded("Ada");
    seeded.challengesMetIds = std::vector<int>(1, 0);
    seeded.challengeProgress.push_back(ChallengeProgress{0, 2, 2});
    seeded.save(path.string());

    const std::string beforeBytes = readFile(path);
    const std::string beforeChallenge = challengeStateOf(path);

    // The visit: arm, move the cursor, disarm. A screen is a view; it writes nothing.
    Game game(true);
    REQUIRE(game.armChallengeForTest(0));
    game.setChallengeCursorForTest(2);
    CHECK(game.challengeCursorForTest() == 2);
    game.disarmChallengeForTest();
    game.saveProgress(); // an ordinary save on the way out -- the ONE write path

    const std::string afterBytes = readFile(path);
    CHECK(afterBytes == beforeBytes); // byte-identical across the visit

    // The Daily: a challenge armed before the entry is cleared BY the entry (B25), and the Daily
    // writes no challenge state.
    Game daily(true);
    REQUIRE(daily.armChallengeForTest(0));
    daily.startDailySession("2026-11-21", false);
    CHECK(daily.activeChallengeForTest() == -1); // cleared on the other entry, not leaked
    CHECK(challengeStateOf(path) == beforeChallenge); // the challenge wrote nothing
}