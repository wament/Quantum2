// B2b — AppMode::ReplayFork: the mode that hosts the Decision Fork study lens.
//
// Six cases, all headless: Game(true) + the *ForTest() accessors, no window, no audio, no
// filesystem outside test_support::IsolatedHome. The fixture ShoeRecords are BUILT here (the
// fork fixture belongs to B2a and is not needed): a fork is a marker on a record, and the
// record IS the question.

#include <catch2/catch_all.hpp>

#include "test_support.hpp"

#include "Game.hpp"
#include "InputHandler.hpp"
#include "DecisionFork.hpp"
#include "GameRecord.hpp"
#include "GameRules.hpp"
#include "Constants.hpp"
#include "PresentationLayout.hpp"

#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace
{
using test_support::make_card;
using PresentationLayout::isSfmlSafeAscii;

// A deterministic 10/7 shoe: the human's two cards are always a hard 17, so exactly one hand
// settles per driven round (the shape tests/test_persists_progress.cpp pins).
std::vector<Card> neutral_shoe(int n = 240)
{
    const Suit suits[4] = {Suit::Spades, Suit::Hearts, Suit::Diamonds, Suit::Clubs};
    std::vector<Card> shoe;
    shoe.reserve(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
        shoe.push_back(make_card((i % 2 == 0) ? 10 : 7, suits[i % 4]));
    return shoe;
}

void drive_rounds(Game& game, int rounds)
{
    for (int r = 0; r < rounds; ++r)
    {
        game.nextRoundForTest();
        game.confirmBet();
        game.stand();
        test_support::settleRound(game);
    }
}

std::string read_whole_file(const std::filesystem::path& p)
{
    std::ifstream in(p, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// ---------------------------------------------------------------------------
// The fixture: a RECORDED regular shoe whose human hands each carry the actions the
// player actually faced. forkMarkers() reads hand.actions with playerIndex == 0, so
// round r / hand 0 with actions {"H","S"} is two decision points at (r, 0).
// ---------------------------------------------------------------------------
ShoeRecord make_study_shoe(int rounds, unsigned long long seed)
{
    ShoeRecord shoe;
    shoe.mode = ShoeMode::Regular;
    shoe.isContinuation = false;
    shoe.shuffleSeed = seed;
    shoe.shoeDecks = 6;
    shoe.shoeCardCount = 6 * 52 + 1; // a fresh 6-deck shoe plus the cut card
    shoe.rounds.reserve(static_cast<std::size_t>(rounds));
    for (int r = 0; r < rounds; ++r)
    {
        RoundRecord round;
        round.dealerCards = {make_card(10, Suit::Spades), make_card(7, Suit::Hearts)};
        HandOutcome human;
        human.cards = {make_card(10, Suit::Clubs), make_card(7, Suit::Diamonds)};
        human.actions = {"H", "S"};
        human.playerIndex = 0;
        human.wager = 10;
        round.playerHands.push_back(human);
        shoe.rounds.push_back(round);
    }
    return shoe;
}

// A synthetic SFML event: SFML 3 has no public `type`, so build the tagged subtype and wrap it
// (the pattern tests/test_input_return_to_main_menu.cpp uses).
sf::Event keyPress(sf::Keyboard::Key code)
{
    sf::Event::KeyPressed kp;
    kp.code = code;
    return sf::Event(kp);
}

sf::Event leftClick()
{
    sf::Event::MouseButtonPressed mb;
    mb.button = sf::Mouse::Button::Left;
    return sf::Event(mb);
}
} // namespace

// ---------------------------------------------------------------------------
TEST_CASE("entering ReplayFork from a Replay decision point lands in the fork state",
          "[ReplayFork][Mode]")
{
    test_support::IsolatedHome home("fork_mode");
    Game game(true);

    const ShoeRecord shoe = make_study_shoe(2, 0xBEEFULL);
    // The headless seam: the store's shoe list. In the app this is the seat's recorded
    // history (read once in the full ctor); a test injects its fixture shoes here.
    game.setRecordedShoesForTest({shoe});
    game.enterReplayFork(0, 0, 0, 'S');

    REQUIRE(game.getAppModeForTest() == AppMode::ReplayFork);
    REQUIRE(game.replayForkActiveForTest());
    REQUIRE(game.replayForkCountForTest(0) == 1u);
    CHECK(std::string(game.replayForkRefusalForTest()).empty());
    CHECK(isSfmlSafeAscii(game.replayForkStudyLabelForTest()));
}

// ---------------------------------------------------------------------------
TEST_CASE("ReplayFork owns its tick path: update() advances the fork and never the live round",
          "[ReplayFork][Tick]")
{
    test_support::IsolatedHome home("fork_mode");
    Game game(true);
    test_support::start_round(game, neutral_shoe(), 1);

    const RoundState liveBefore = game.roundStateForTest();
    const std::size_t activeBefore = game.activePlayerIndexForTest();

    game.setRecordedShoesForTest({make_study_shoe(2, 0xBEEFULL)});
    game.enterReplayFork(0, 0, 0, 'S');
    REQUIRE(game.getAppModeForTest() == AppMode::ReplayFork);

    game.update(0.0f);
    CHECK(game.getAppModeForTest() == AppMode::ReplayFork);
    CHECK(game.roundStateForTest() == liveBefore);
    CHECK(game.activePlayerIndexForTest() == activeBefore);

    // The positive half: the mode's OWN clock advanced, so the case body is not empty.
    game.update(0.016f);
    CHECK(game.getAppModeForTest() == AppMode::ReplayFork);
    REQUIRE(game.replayForkTicksForTest() > 0u);
    CHECK(game.roundStateForTest() == liveBefore);
}

// ---------------------------------------------------------------------------
TEST_CASE("the click that chooses a branch does not also act inside the branch",
          "[ReplayFork][Input]")
{
    test_support::IsolatedHome home("fork_mode");
    Game game(true);
    InputHandler input(game);
    test_support::start_round(game, neutral_shoe(), 1);

    const RoundState liveBefore = game.roundStateForTest();
    const std::size_t activeBefore = game.activePlayerIndexForTest();

    game.setRecordedShoesForTest({make_study_shoe(2, 0xBEEFULL)});
    game.enterReplayFork(0, 0, 0, 'S');
    REQUIRE(game.getAppModeForTest() == AppMode::ReplayFork);

    input.processReplayForkEvents(leftClick());

    // Exactly one fork resolved -- the choosing event was consumed, not forwarded.
    REQUIRE(game.replayForkCountForTest(0) == 1u);
    CHECK(game.getAppModeForTest() == AppMode::ReplayFork);
    CHECK(game.roundStateForTest() == liveBefore);
    CHECK(game.activePlayerIndexForTest() == activeBefore);

    // A second, different decision point resolves a second fork; the live round still never acts.
    // The key that chooses a branch is consumed too: exactly one fork is on the strip, never
    // a second one, and the live round still never acted.
    input.processReplayForkEvents(keyPress(sf::Keyboard::Key::H));
    CHECK(game.replayForkCountForTest(0) == 1u);
    CHECK(game.roundStateForTest() == liveBefore);
    CHECK(game.activePlayerIndexForTest() == activeBefore);

    // Non-vacuity: the handler really ran -- Escape leaves the mode through the mode's own
    // exit (ReplayPlaying, never the main menu, never returnToMainMenu, which persists).
    input.processReplayForkEvents(keyPress(sf::Keyboard::Key::Escape));
    CHECK(game.getAppModeForTest() == AppMode::ReplayPlaying);
    CHECK(game.replayForkCountForTest(0) == 0u);
    CHECK(game.roundStateForTest() == liveBefore);
    CHECK(game.activePlayerIndexForTest() == activeBefore);
}

// ---------------------------------------------------------------------------
TEST_CASE("forks are keyed (shoeIndex, roundIndex, handIndex) and the 9th concurrent fork on one shoe is refused by name",
          "[ReplayFork][Cap]")
{
    test_support::IsolatedHome home("fork_mode");
    Game game(true);

    const ShoeRecord shoe = make_study_shoe(10, 0xBEEFULL);
    // Two shoes in the store before any fork is entered: the cap is per shoe, so shoe 1
    // must start clean while shoe 0 is full. The key is the triple, not the pair --
    // (0,0) and (1,0) are different entries.
    game.setRecordedShoesForTest({shoe, make_study_shoe(10, 0xABCDULL)});
    for (int round = 0; round < 8; ++round)
    {
        game.enterReplayFork(0, round, 0, 'S');
        REQUIRE(game.replayForkCountForTest(0) == static_cast<std::size_t>(round + 1));
    }
    REQUIRE(game.replayForkCountForTest(0) == 8u);

    // The 9th: refused, never evicted, and the mode is unchanged.
    const AppMode before = game.getAppModeForTest();
    game.enterReplayFork(0, 8, 0, 'S');
    CHECK(game.replayForkCountForTest(0) == 8u);
    CHECK(game.getAppModeForTest() == before);
    REQUIRE(std::string(game.replayForkRefusalForTest()) == "fork-cap-reached");
    CHECK(isSfmlSafeAscii(game.replayForkRefusalForTest()));

    // The cap is per shoe: the key is the triple, so shoe 1 starts clean.
    game.enterReplayFork(1, 0, 0, 'S');
    CHECK(game.replayForkCountForTest(1) == 1u);
    CHECK(game.replayForkCountForTest(0) == 8u);
    CHECK(game.getAppModeForTest() == AppMode::ReplayFork);
}

// ---------------------------------------------------------------------------
TEST_CASE("the Daily is unreachable from ReplayFork", "[ReplayFork][Daily]")
{
    test_support::IsolatedHome home("fork_mode");
    Game game(true);

    ShoeRecord daily = make_study_shoe(2, 0xDA11ULL);
    daily.mode = ShoeMode::DailyChallenge;
    ShoeRecord continued = make_study_shoe(2, 0xCAFEULL);
    continued.isContinuation = true;
    // Three shoes in the store so each refusal is reached by INDEX, not by a missing index:
    // 0 is a Daily (rule 8), 1 is a continuation (rule 2), 2 is a regular shoe whose only
    // decision points are H/S -- so 'X' at (0,0) is not a decision point.
    game.setRecordedShoesForTest({daily, continued, make_study_shoe(2, 0xBEEFULL)});

    game.enterReplayFork(0, 0, 0, 'S');
    game.enterReplayFork(0, 0, 0, 'S');
    CHECK(game.getAppModeForTest() != AppMode::ReplayFork);
    CHECK(game.replayForkCountForTest(0) == 0u);
    const std::string dailyRefusal = game.replayForkRefusalForTest();
    REQUIRE_FALSE(dailyRefusal.empty());
    CHECK(isSfmlSafeAscii(dailyRefusal));
    game.enterReplayFork(1, 0, 0, 'S');
    // 'X' is not in the fixture's action set ({"H","S"}), so this reaches the
    // not-a-decision-point refusal by INDEX on a regular shoe -- exactly what the comment
    // above declares. Passing 'S' here opened a legitimate fork instead (count 1, empty
    // refusal), which is why the two assertions below failed.
    game.enterReplayFork(2, 0, 0, 'X');
    CHECK(game.replayForkCountForTest(1) == 0u);
    CHECK(game.replayForkCountForTest(2) == 0u);
    const std::string continuedRefusal = game.replayForkRefusalForTest();
    REQUIRE_FALSE(continuedRefusal.empty());
    CHECK(isSfmlSafeAscii(continuedRefusal));

    game.enterReplayFork(2, 0, 0, 'X');
    game.enterReplayFork(3, 0, 0, 'X');
    CHECK(game.replayForkCountForTest(2) == 0u);
    CHECK(game.replayForkCountForTest(3) == 0u);
    REQUIRE_FALSE(std::string(game.replayForkRefusalForTest()).empty());
}

// ---------------------------------------------------------------------------
TEST_CASE("a full fork visit leaves the saved profile byte-identical", "[ReplayFork][Persist]")
{
    test_support::IsolatedHome home("fork_mode");
    const std::filesystem::path profilePath = home.profilePath();

    Game game(true);
    test_support::seed_deck(game, neutral_shoe());
    game.startTestRound();
    game.testPlayer(0).setPersistable(true);

    // Phase 1 - ordinary play past the autosave cadence, so a real profile exists.
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    REQUIRE(game.testPlayer(0).saveWriteCount >= 1);
    REQUIRE(std::filesystem::exists(profilePath));
    const std::string before = read_whole_file(profilePath);
    REQUIRE_FALSE(before.empty());
    const int writesBefore = game.testPlayer(0).saveWriteCount;

    // Phase 2 - a full enter -> fork -> tick -> exit visit writes nothing: the gate is the
    // shared predicate, and the fork's own Game reports it off.
    game.setPersistsProgress(false);
    CHECK_FALSE(game.persistsProgress());

    const ShoeRecord fixture = make_study_shoe(2, 0xBEEFULL);
    game.setRecordedShoesForTest({fixture});
    game.enterReplayFork(0, 0, 0, 'S');
    REQUIRE(game.getAppModeForTest() == AppMode::ReplayFork);
    game.update(0.016f);
    REQUIRE(game.replayForkTicksForTest() > 0u);
    game.exitReplayFork();
    CHECK(game.getAppModeForTest() == AppMode::ReplayPlaying);
    CHECK(game.replayForkCountForTest(0) == 0u);

    // The gate is the SHARED predicate, not a fork-specific conditional: the fork's own
    // throwaway Game reports persistsProgress() == false (B2a sets it), and this round
    // adds no persistence logic and no `if` anywhere in Game.cpp / InputHandler.cpp.
    fork::DecisionFork study(fixture, 0, 0, 'S', game.getGameRulesForTest());
    REQUIRE(study.ok());
    CHECK_FALSE(study.gameForTest()->persistsProgress());
    CHECK(isSfmlSafeAscii(study.verdict()));

    CHECK(game.testPlayer(0).saveWriteCount == writesBefore);
    CHECK(read_whole_file(profilePath) == before);

    // Phase 3 - the gate is reversible, so the byte-identical check is not satisfiable by a
    // game that never writes at all.
    game.setPersistsProgress(true);
    CHECK(game.persistsProgress());
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 6);
    CHECK(game.testPlayer(0).saveWriteCount > writesBefore);
    CHECK(read_whole_file(profilePath) != before);
}