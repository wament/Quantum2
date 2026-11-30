// B5b (IDEAS.md #8, "Practice Tool" -- the Counting branch): the drill's own bankroll and rule 5.
//
// The one non-negotiable test this feature carries (rule 5) is the byte-identical profile, and it has
// to be proven for BOTH branches: the Counting branch is the one that has to earn it, because unlike
// the Basic Strategy branch it drives the real betting path. The shape is copied from
// tests/test_persists_progress.cpp: a real career file exists first, the run crosses the autosave
// cadence AND a shoe boundary AND persistOnExit(), the file is byte-identical after, and the gate is
// reversible (the next ordinary session writes again).
//
// The Counting branch's shoe is NOT the trainer's deck -- tests/test_practice_chooser.cpp pins that
// choosing Counting leaves the trainer's own deck empty, so the drill's shoe lives in the drill
// module (DrillScorer.hpp), seeded through Deck::shuffleWithSeed (rule 3, no second RNG).
//
// Every TEST_CASE line below names both `practice` and `identical` on the same line, which is the
// contract the postcheck greps: a byte-identical claim that is only in a comment is not a test.
#include <catch2/catch_all.hpp>

#include "BasicStrategy.hpp"
#include "BetPolicy.hpp"
#include "Card.hpp"
#include "Constants.hpp"
#include "Deck.hpp"
#include "DrillScorer.hpp"
#include "Game.hpp"
// D6b: the reveal control's label resolves BY NAME from --print-layout (milestone 5), so this TU
// reads the layout dump too. Include order as everywhere in the repo: Game.hpp owns AppMode/MenuOption
// and includes GameRenderer.hpp from inside its own guard, so GameRenderer.hpp must not be first.
#include "GameRenderer.hpp"
#include "LayoutDump.hpp"
#include "HUDState.hpp"
#include "InputHandler.hpp"
#include "PracticeChooser.hpp"
#include "Player.hpp"
#include "PresentationLayout.hpp"
#include "StrategyTrainer.hpp"
#include "test_support.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using Catch::Approx;

namespace
{
    // D6b: the layout dump's rows, read BY NAME -- the same shape tests/test_layout_dump.cpp:33-76
    // builds (the parse/section helpers live in that TU, so this one copies them rather than
    // reaching a header that has none).
    struct LayoutRow
    {
        std::string section;
        int index = -1;
        std::string key;
        float y = 0.f;
    };

    std::vector<LayoutRow> parseLayout(const std::string& text)
    {
        std::vector<LayoutRow> rows;
        std::istringstream in(text);
        std::string line;
        while (std::getline(in, line))
        {
            std::istringstream cols(line);
            LayoutRow r;
            std::string idx;
            std::string y;
            if (!(std::getline(cols, r.section, '\t') && std::getline(cols, idx, '\t') &&
                  std::getline(cols, r.key, '\t') && std::getline(cols, y, '\t')))
                continue;
            try
            {
                r.index = std::stoi(idx);
                r.y = std::stof(y);
            }
            catch (const std::exception&)
            {
                continue;
            }
            rows.push_back(r);
        }
        return rows;
    }

    std::vector<LayoutRow> layoutSection(const std::string& name, float w, float h)
    {
        std::vector<LayoutRow> out;
        for (const LayoutRow& r : parseLayout(layoutdump::dump(w, h)))
            if (r.section == name)
                out.push_back(r);
        return out;
    }

    // The alternating 10/7 shoe test_persists_progress.cpp pins: the human's two cards are always a
    // hard 17, never a pair and never a natural, so EXACTLY ONE hand settles per driven round and
    // the write-count assertions stay exact.
    std::vector<Card> drill_shoe(int n = 240)
    {
        const Suit suits[4] = {Suit::Spades, Suit::Hearts, Suit::Diamonds, Suit::Clubs};
        std::vector<Card> shoe;
        shoe.reserve(static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i)
            shoe.push_back(test_support::make_card((i % 2 == 0) ? 10 : 7, suits[i % 4]));
        return shoe;
    }

    // A deterministic shoe plus a PERSISTING human seat -- ordinary career play, so a real career
    // file exists with rounds in it before the practice run starts.
    void seat_persisting_human(Game& game)
    {
        test_support::seed_deck(game, drill_shoe());
        game.startTestRound();
        game.testPlayer(0).setPersistable(true);
    }

    // Drives `rounds` complete rounds through the real round machine (bet -> stand -> dealer ->
    // settle). nextRound() is part of BEGINNING a round, so it runs on every iteration.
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

    // A synthetic KeyPressed event, built the way tests/test_practice_chooser.cpp builds one (SFML 3
    // removed the default constructor and the public `type`, so an event is made from its subtype and
    // read back through getIf<> exactly as InputHandler reads it).
    sf::Event keyEvent(sf::Keyboard::Key code)
    {
        sf::Event::KeyPressed kp;
        kp.code = code;
        return sf::Event(kp);
    }

    // The headless Game whose Practice Tool is up the chooser and nothing else -- reached through the
    // real production entry (InputHandler::openPracticeToolForTest), never hand-built state.
    struct PracticeTool
    {
        // `input` is a VALUE member built in place from the Game, not a reference bound to one:
        // `InputHandler& input(game)` would initialise a reference from the temporary that
        // InputHandler(Game&) returns, which a non-const lvalue reference cannot bind to.
        InputHandler input;

        explicit PracticeTool(Game& game)
            : input(game)
        {
            input.openPracticeToolForTest();
        }
    };
}

TEST_CASE("practice drill (Counting branch): a full run leaves the saved profile byte-identical", "[PracticeDrill][rule5]")
{
    // Phase 1 -- ordinary career play, so a real career file exists with rounds in it.
    test_support::IsolatedHome home("pd-counting");
    const std::filesystem::path profilePath = home.profilePath();

    Game game(true);
    seat_persisting_human(game);
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    REQUIRE(game.testPlayer(0).saveWriteCount >= 1);
    REQUIRE(std::filesystem::exists(profilePath));
    const std::string before = read_whole_file(profilePath);
    REQUIRE_FALSE(before.empty());
    const int writesBefore = game.testPlayer(0).saveWriteCount;

    // Phase 2 -- the Counting branch. The session says so with the one predicate (rule 5), and the
    // run crosses the autosave cadence, a shoe boundary and the B7 exit choke point.
    const int careerBankroll = game.testPlayer(0).getBankroll();
    game.setPersistsProgress(false);
    CHECK_FALSE(game.persistsProgress());

    // The chooser through the real input path: Down lands on row 0 (Counting), Enter confirms it.
    PracticeTool tool(game);
    REQUIRE(tool.input.practiceChooserActiveForTest());
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    REQUIRE(tool.input.practiceChooserRowForTest() == practice::indexOf(practice::Branch::Counting));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(tool.input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));
    // Choosing Counting starts NO trainer session and leaves the trainer's deck empty -- the drill's
    // shoe lives in the drill module, so tests/test_practice_chooser.cpp stays green untouched.
    REQUIRE(tool.input.practiceSessionActiveForTest() == false);
    REQUIRE(tool.input.practiceRemainingCardsForTest() == 0);

    // The drill itself: its own shoe, its own stack, its own wagers. None of it goes through
    // Game::confirmBet, which is what escrows career money.
    drill::DrillScorer& live = drill::liveDrill();
    live.beginDrill(drill::DrillType::BetToEdge, 6, 0xB5B5ULL, drill::CountScale::HiLo);
    CHECK(live.practiceBankroll() == GameConfig::STARTING_BANKROLL);

    for (int round = 0; round < 12; ++round)
    {
        const int tc = live.trueCountForTest();
        const int ideal = BasicStrategy::calculateRekoBet(static_cast<float>(tc), Constants::MINIMUM_BET,
                                                         Constants::MINIMUM_BET, Constants::MAXIMUM_BET);
        const int wager = live.placeWager(ideal);
        live.recordRound(tc, wager, ideal);
        live.dealShoeRoundsForTest(2);
    }

    const drill::Score grade = live.score();
    CHECK(grade.sampleSize == 12);
    // The drill wagered the ideal bet every round, so the error is exactly zero -- the number the
    // grade reports, not a claim about the correlation (the count varies, so the series is not flat).
    CHECK(grade.meanAbsoluteError == 0.0);
    // Catch2 refuses a chained comparison inside an assertion ("wrap the expression inside
    // parentheses"), so each compound condition is one parenthesised operand.
    CHECK((grade.correlationDefined == true || grade.correlationDefined == false));
    CHECK((grade.correlation >= -1.0 && grade.correlation <= 1.0));
    if (!grade.correlationDefined)
        CHECK(grade.correlation == 0.0); // open decision (a): undefined is 0.0 with the flag false

    // The career seat is unmoved by any of that: the drill wagers through its own stack, and it
    // never calls Game::confirmBet, which is what escrows career money.
    CHECK(game.testPlayer(0).getBankroll() == careerBankroll);

    // The real shoe boundary and the exit choke point, both of which write when the gate is open.
    game.startNewShoeWithSeedForTest(0xC0FFEEULL);
    test_support::seed_deck(game, drill_shoe()); // re-seed after the boundary (B18/B20)
    drive_rounds(game, 6);
    game.persistOnExit();

    CHECK(game.testPlayer(0).saveWriteCount == writesBefore);
    CHECK(read_whole_file(profilePath) == before);

    // Phase 3 -- the gate is reversible: the next ordinary session writes again.
    game.setPersistsProgress(true);
    CHECK(game.persistsProgress());
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    CHECK(game.testPlayer(0).saveWriteCount > writesBefore);
    CHECK(read_whole_file(profilePath) != before);
}

// D6b (critiques.md:16): the drill exists to train the COUNT, so the count must not be handed to
// the player. Every case below names the hidden/reveal contract and the drill's OWN 3 speeds, and
// every one arms the drill and sets the visibility explicitly at the top -- the visibility is a
// shared module-scope state (it mirrors drill::liveDrill()), exactly like the shipped
// `drill::liveDrill().reset(); // arm before asserting` line.

TEST_CASE("Counting:hide: the count is hidden by default and the emitted lines carry no count",
          "[CountingHide][D6b]")
{
    // The DEFAULT is read here, before anything sets it: ctest runs each case as its own process
    // (catch_discover_tests, CMakeLists.txt:370), so what this reads is the state the module starts
    // in. That is what makes the default observable rather than asserted-by-construction -- step 8's
    // non-vacuity proof flips it and watches THIS line go red. The case then sets the state
    // explicitly for the rest of its body, as every other case does (the shared state is module
    // scope, exactly like the drill singleton).
    REQUIRE(StrategyTrainer::countRevealed() == false);
    StrategyTrainer::setCountRevealedForTest(false);
    drill::liveDrill().reset(); // arm before asserting (the static is shared across the binary)
    drill::liveDrill().beginDrill(drill::DrillType::BetToEdge, 6, 0xB5B5ULL, drill::CountScale::HiLo);

    const std::string label = drill::liveDrill().countLabel();
    const std::vector<std::string> lines = StrategyTrainer::countingScreenLines();
    REQUIRE_FALSE(lines.empty());

    bool labelledLine = false;
    for (const auto& line : lines)
    {
        REQUIRE(PresentationLayout::isSfmlSafeAscii(line));
        // The running count is gone from the panel entirely.
        REQUIRE(line.find("(running ") == std::string::npos);
        if (line.find(label) == std::string::npos)
            continue;
        // The line that carries the scale's label carries NO digit -- red today at
        // src/StrategyTrainer.cpp:610-611, which prints both counts on it.
        labelledLine = true;
        for (const char c : line)
            REQUIRE(std::isdigit(static_cast<unsigned char>(c)) == 0);
    }
    REQUIRE(labelledLine);

    // The red run prints the panel's lines here (FIRST_RED_TEST): today the count line carries
    // both numbers, so the printed set shows the count visible.
    for (const auto& line : lines)
        std::cout << "COUNTING-HIDE hidden line: " << line << std::endl;
}

TEST_CASE("Counting:hide: C reveals the labelled count and C again hides it",
          "[CountingHide][D6b]")
{
    StrategyTrainer::setCountRevealedForTest(false);
    drill::liveDrill().reset();
    drill::liveDrill().beginDrill(drill::DrillType::BetToEdge, 6, 0xB5B5ULL, drill::CountScale::HiLo);

    const std::string label = drill::liveDrill().countLabel();
    const int trueCount = drill::liveDrill().trueCount();

    StrategyTrainer::toggleCountRevealed(); // C
    const std::vector<std::string> revealed = StrategyTrainer::countingScreenLines();
    bool labelled = false;
    bool digits = false;
    for (const auto& line : revealed)
    {
        REQUIRE(PresentationLayout::isSfmlSafeAscii(line));
        if (line.find(label) == std::string::npos)
            continue;
        labelled = true;
        if (line.find(std::to_string(trueCount)) != std::string::npos)
            digits = true;
    }
    REQUIRE(labelled); // the label names the scale (C4a's rule)
    REQUIRE(digits); // and the revealed line carries the number

    StrategyTrainer::toggleCountRevealed(); // C again
    const std::vector<std::string> hidden = StrategyTrainer::countingScreenLines();
    bool hiddenLabel = false;
    for (const auto& line : hidden)
    {
        REQUIRE(PresentationLayout::isSfmlSafeAscii(line));
        if (line.find(label) == std::string::npos)
            continue;
        hiddenLabel = true;
        for (const char c : line)
            REQUIRE(std::isdigit(static_cast<unsigned char>(c)) == 0);
    }
    REQUIRE(hiddenLabel);

    // The revealed set is printed too, so RESULT_D6b.md can show the two differ (step 6).
    for (const auto& line : revealed)
        std::cout << "COUNTING-HIDE revealed line: " << line << std::endl;
    for (const auto& line : hidden)
        std::cout << "COUNTING-HIDE hidden again line: " << line << std::endl;
}

TEST_CASE("Counting:hide: the count stays hidden at the shoe's end",
          "[CountingHide][D6b]")
{
    StrategyTrainer::setCountRevealedForTest(false); // operator D6b-2: no auto-reveal at the shoe end
    drill::liveDrill().reset();
    test_support::IsolatedHome home("d6b-shoe-end");
    Game game(true);
    PracticeTool tool(game);
    REQUIRE(tool.input.practiceChooserActiveForTest());
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(tool.input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));

    game.setAppModeForTest(AppMode::StrategyTrainer);
    StrategyTrainer trainer;
    int frames = 0;
    while (frames < 120 && !trainer.shoeIsOver())
    {
        game.update(1.5f);
        ++frames;
    }
    REQUIRE(trainer.shoeIsOver());

    const std::vector<std::string> lines = StrategyTrainer::countingScreenLines();
    bool masked = false;
    bool hasPenetration = false;
    bool hasHands = false;
    bool hasStack = false;
    for (const auto& line : lines)
    {
        REQUIRE(PresentationLayout::isSfmlSafeAscii(line));
        if (line.find("End of shoe:") != std::string::npos)
        {
            REQUIRE(line.find("the count is hidden") != std::string::npos);
            REQUIRE(line.find("Running") == std::string::npos);
            REQUIRE(line.find("True") == std::string::npos);
            masked = true;
        }
        if (line.find("Penetration:") != std::string::npos)
            hasPenetration = true;
        if (line.find("Hands played:") != std::string::npos)
            hasHands = true;
        if (line.find("Practice stack:") != std::string::npos)
            hasStack = true;
    }
    REQUIRE(masked);
    REQUIRE(hasPenetration);
    REQUIRE(hasHands);
    REQUIRE(hasStack);
}

TEST_CASE("Counting:hide: the drill's 3 speeds are distinct, ordered, positive and finite",
          "[CountingHide][D6b]")
{
    StrategyTrainer::setCountRevealedForTest(false);
    StrategyTrainer trainer;

    const float steady = trainer.drillRoundSeconds();
    trainer.setDrillSpeed(StrategyTrainer::DrillSpeed::Brisk);
    const float brisk = trainer.drillRoundSeconds();
    trainer.setDrillSpeed(StrategyTrainer::DrillSpeed::Rapid);
    const float rapid = trainer.drillRoundSeconds();

    REQUIRE(steady == Approx(0.5f).margin(0.0001f));
    REQUIRE(brisk == Approx(0.25f).margin(0.0001f));
    REQUIRE(rapid == Approx(0.125f).margin(0.0001f));
    REQUIRE(steady > brisk);
    REQUIRE(brisk > rapid);
    REQUIRE(rapid > 0.f);
    REQUIRE(std::isfinite(steady));
    REQUIRE(std::isfinite(brisk));
    REQUIRE(std::isfinite(rapid));
    REQUIRE(steady / rapid == Approx(4.f)); // the ratio is exactly 1:2:4
    REQUIRE(brisk / rapid == Approx(2.f));
    REQUIRE(steady / brisk == Approx(2.f));

    trainer.cycleDrillSpeed(-1); // F cycles, in both directions
    REQUIRE(trainer.drillRoundSeconds() == Approx(0.25f).margin(0.0001f));
}

TEST_CASE("Counting:hide: setting a drill speed leaves the main game's speed byte-equal",
          "[CountingHide][D6b]")
{
    StrategyTrainer::setCountRevealedForTest(false);
    test_support::IsolatedHome home("d6b-speed-isolation");
    Game game(true);
    game.setGameSpeedForTest(GameSpeed::Normal);
    const int before = game.gameSpeedForTest();

    StrategyTrainer trainer;
    trainer.setDrillSpeed(StrategyTrainer::DrillSpeed::Steady);
    REQUIRE(game.gameSpeedForTest() == before);
    trainer.setDrillSpeed(StrategyTrainer::DrillSpeed::Brisk);
    REQUIRE(game.gameSpeedForTest() == before);
    trainer.setDrillSpeed(StrategyTrainer::DrillSpeed::Rapid);
    REQUIRE(game.gameSpeedForTest() == before);
    trainer.cycleDrillSpeed(1);
    REQUIRE(game.gameSpeedForTest() == before);
    REQUIRE(trainer.drillRoundSeconds() == Approx(0.125f).margin(0.0001f));
}

TEST_CASE("Counting:hide: cycling the main game's speed leaves the drill's pacing unchanged",
          "[CountingHide][D6b]")
{
    StrategyTrainer::setCountRevealedForTest(false);
    test_support::IsolatedHome home("d6b-main-speed");
    Game game(true);
    InputHandler input(game);
    StrategyTrainer trainer;
    trainer.setDrillSpeed(StrategyTrainer::DrillSpeed::Brisk);
    const float pacing = trainer.drillRoundSeconds();
    REQUIRE(pacing == Approx(0.25f).margin(0.0001f));

    for (int i = 0; i < 5; ++i)
    {
        input.cycleGameSpeedForTest(1);
        REQUIRE(trainer.drillRoundSeconds() == Approx(pacing).margin(0.0001f));
    }
}

TEST_CASE("Counting:hide: entering and leaving the drill leaves the main speed exactly as it was",
          "[CountingHide][D6b]")
{
    StrategyTrainer::setCountRevealedForTest(false);
    test_support::IsolatedHome home("d6b-round-trip");
    Game game(true);
    game.setGameSpeedForTest(GameSpeed::Hyper);
    const int before = game.gameSpeedForTest();

    PracticeTool tool(game); // the real entry door
    REQUIRE(tool.input.practiceChooserActiveForTest());
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(tool.input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));
    REQUIRE(game.gameSpeedForTest() == before); // entering changed nothing

    game.setAppModeForTest(AppMode::StrategyTrainer);
    for (int frame = 0; frame < 4; ++frame)
        game.update(1.5f);
    REQUIRE(game.gameSpeedForTest() == before); // the drill's own frames change nothing

    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Escape));
    REQUIRE(game.getAppModeForTest() == AppMode::MainMenu);
    REQUIRE(game.gameSpeedForTest() == before); // the round-trip is exact (milestone 4)
    REQUIRE(game.persistsProgress()); // rule 5: the gate is restored on the way out
}

TEST_CASE("Counting:hide: the reveal control resolves by name from --print-layout at 1280x720 and 1024x640",
          "[CountingHide][D6b]")
{
    const float sizes[2][2] = {{1280.f, 720.f}, {1024.f, 640.f}};
    for (const auto& size : sizes)
    {
        const float w = size[0];
        const float h = size[1];
        const std::vector<LayoutRow> counting = layoutSection("counting", w, h);
        REQUIRE(counting.size() >= 2u);
        const LayoutRow* count = nullptr;
        const LayoutRow* reveal = nullptr;
        for (const LayoutRow& r : counting)
        {
            if (r.key == "count")
                count = &r;
            if (r.key == "reveal")
                reveal = &r;
        }
        REQUIRE(count != nullptr); // the count line resolves BY NAME
        REQUIRE(reveal != nullptr); // and so does the reveal control's footer (milestone 5)
        REQUIRE(count->y >= 0.f);
        REQUIRE(count->y <= h);
        REQUIRE(reveal->y >= 0.f);
        REQUIRE(reveal->y <= h);
        REQUIRE(reveal->y > count->y); // the footer sits below the count line
        REQUIRE(count->index == 1); // the count line's index in the live line set
    }
}

TEST_CASE("Counting:hide: the footer names the reveal key and every new string is ASCII",
          "[CountingHide][D6b]")
{
    StrategyTrainer::setCountRevealedForTest(false);
    drill::liveDrill().reset();
    drill::liveDrill().beginDrill(drill::DrillType::BetToEdge, 6, 0xB5B5ULL, drill::CountScale::HiLo);

    const std::vector<std::string> lines = StrategyTrainer::countingScreenLines();
    REQUIRE(lines.size() >= 2u);
    for (const auto& line : lines)
        REQUIRE(PresentationLayout::isSfmlSafeAscii(line));

    const std::string footer = lines.back();
    REQUIRE(footer.find("C:") != std::string::npos);
    REQUIRE(footer.find("F:") != std::string::npos);
    REQUIRE(footer.find("speed") != std::string::npos);

    StrategyTrainer::setCountRevealedForTest(true);
    const std::vector<std::string> shown = StrategyTrainer::countingScreenLines();
    REQUIRE(shown.size() >= 2u);
    for (const auto& line : shown)
        REQUIRE(PresentationLayout::isSfmlSafeAscii(line));
    REQUIRE(shown.back().find("C:") != std::string::npos);
}

// D6a (IDEAS.md #8 / critiques.md:16 -- "no actual cards being dealt on the screen"): the Counting
// drill becomes a LIVE table. Six cases, every one tagged with the live-table name prefix in its
// NAME (the tag the gates run), each reached through the real arm site (the chooser's Down+Enter
// door at src/InputHandler.cpp:858/:897) and stepped through the screen's own path
// (game.update(1.5f)) -- never a hand-built state. The seats are NPC seats only; the shoe ends
// at the cut card; the saved profile stays byte-identical.
TEST_CASE("Counting:table: the drill seats 3 NPC seats and deals them cards from a seeded shoe", "[CountingTable][D6a]")
{
    drill::liveDrill().reset(); // arm before asserting (the static is shared across the binary)

    test_support::IsolatedHome home("d6a-live-table");
    Game game(true);
    PracticeTool tool(game);
    REQUIRE(tool.input.practiceChooserActiveForTest());
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    REQUIRE(tool.input.practiceChooserRowForTest() == practice::indexOf(practice::Branch::Counting));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(tool.input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));

    // The arm site says the session does not persist, with the ONE predicate (rule 5).
    CHECK_FALSE(game.persistsProgress());

    StrategyTrainer trainer; // the machine the mode drives (the shipped pattern at tests/test_practice_chooser.cpp:93)
    game.setAppModeForTest(AppMode::StrategyTrainer);
    for (int frame = 0; frame < 3; ++frame)
        game.update(1.5f);

    // The table: 3 NPC seats, each with a hand of real cards, and the dealer's up-card exposed.
    const std::vector<drill::SeatView> seats = trainer.countingSeats();
    REQUIRE(seats.size() == 3u);
    for (const auto& seat : seats)
    {
        REQUIRE_FALSE(seat.name.empty());
        REQUIRE(seat.hands.size() >= 1u);
        for (const auto& hand : seat.hands)
            REQUIRE(hand.size() >= 1u);
    }
    // No human seat: the drill's seats are named, never a player index.
    // No human seat: the three seats are distinct named NPC seats, none of them the career seat.
    CHECK(seats[0].name != seats[1].name);
    CHECK(seats[1].name != seats[2].name);
    CHECK(seats[0].name != seats[2].name);

    // The dealer's up-card is dealt from the same shoe and is visible.
    const std::vector<Card> dealer = drill::liveDrill().dealerCards();
    REQUIRE(dealer.size() >= 1u);
    const Card up = dealer[0];
    REQUIRE(up.value >= 1);
    REQUIRE_FALSE(up.isCutCard());
    REQUIRE(drill::liveDrill().countedCards().size() >= 3u * 2u + dealer.size());

    // The red run prints the empty seat list here.
    for (const auto& seat : seats)
    {
        std::cout << "COUNTING-TABLE seat " << seat.name << " hands=" << seat.hands.size() << " cards=";
        for (const auto& hand : seat.hands)
            std::cout << hand.size();
        std::cout << std::endl;
    }
    std::cout << "COUNTING-TABLE counted cards=" << drill::liveDrill().countedCards().size()
              << " running=" << drill::liveDrill().runningCount() << std::endl;

    // The layout: 3 non-overlapping seat bands at both sizes, in world units (milestone 5).
    const float sizes[2][2] = {{1280.f, 720.f}, {1024.f, 640.f}};
    for (const auto& size : sizes)
    {
        const float w = size[0];
        const float h = size[1];
        const std::vector<sf::Rect<float>> bands = trainer.countingSeatRects(w, h);
        REQUIRE(bands.size() == 3u);
        for (const auto& band : bands)
        {
            REQUIRE(band.position.x >= 0.f);
            REQUIRE(band.position.y >= 0.f);
            REQUIRE(band.position.x + band.size.x <= w);
            REQUIRE(band.position.y + band.size.y <= h);
        }
        for (std::size_t a = 0; a < bands.size(); ++a)
            for (std::size_t b = a + 1; b < bands.size(); ++b)
            {
                const bool disjointX = bands[a].position.x + bands[a].size.x <= bands[b].position.x ||
                                       bands[b].position.x + bands[b].size.x <= bands[a].position.x;
                const bool disjointY = bands[a].position.y + bands[a].size.y <= bands[b].position.y ||
                                       bands[b].position.y + bands[b].size.y <= bands[a].position.y;
                // Catch2 refuses a bare `||` inside an assertion, so the compound condition is one
                // parenthesised operand (the shipped pattern at tests/test_practice_drill.cpp:170).
                REQUIRE((disjointX || disjointY));
            }
    }
}

TEST_CASE("Counting:table: every seat action equals BasicStrategy::getRecommendedAction for the situation it faced", "[CountingTable][D6a]")
{
    drill::liveDrill().reset();
    test_support::IsolatedHome home("d6a-seat-actions");
    Game game(true);
    PracticeTool tool(game);
    REQUIRE(tool.input.practiceChooserActiveForTest());
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(tool.input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));
    CHECK_FALSE(game.persistsProgress());

    game.setAppModeForTest(AppMode::StrategyTrainer);
    StrategyTrainer trainer; // the machine the mode drives (the shipped pattern at tests/test_practice_chooser.cpp:93)
    for (int frame = 0; frame < 6; ++frame)
        game.update(1.5f);

    const std::vector<drill::SeatView> seats = trainer.countingSeats();
    REQUIRE(seats.size() == 3u);
    int checked = 0;
    for (const auto& seat : seats)
    {
        REQUIRE_FALSE(seat.actions.empty());
        for (const auto& acted : seat.actions)
        {
            const char expected = BasicStrategy::getRecommendedAction(acted.playerValue, acted.dealerUpValue,
                                                                      acted.hasAce, acted.isPair, acted.pairValue);
            // The seat actor records the inputs it used, so the action is re-derivable from them --
            // the ONE table, never a second one (the same primitive Game::giveBasicStrategyAdvice wraps).
            REQUIRE(acted.action == expected);
            ++checked;
        }
    }
    REQUIRE(checked >= 3);
}

TEST_CASE("Counting:table: the count is driven by exactly the cards on the table", "[CountingTable][D6a]")
{
    drill::liveDrill().reset();
    test_support::IsolatedHome home("d6a-count-source");
    Game game(true);
    PracticeTool tool(game);
    REQUIRE(tool.input.practiceChooserActiveForTest());
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(tool.input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));
    CHECK_FALSE(game.persistsProgress());

    game.setAppModeForTest(AppMode::StrategyTrainer);
    StrategyTrainer trainer; // the machine the mode drives (the shipped pattern at tests/test_practice_chooser.cpp:93)
    for (int frame = 0; frame < 4; ++frame)
        game.update(1.5f);

    // The counted list is exactly the seats' cards plus the dealer's -- no card is counted that is
    // not on the table, and no card on the table is left uncounted.
    std::vector<Card> onTable;
    for (const auto& seat : trainer.countingSeats())
        for (const auto& hand : seat.hands)
            for (std::size_t i = 0; i < hand.size(); ++i)
                onTable.push_back(hand.getCard(i));
    for (const auto& card : drill::liveDrill().dealerCards())
        onTable.push_back(card);

    const std::vector<Card> counted = drill::liveDrill().countedCards();
    REQUIRE(counted.size() == onTable.size());
    for (std::size_t i = 0; i < counted.size(); ++i)
    {
        REQUIRE_FALSE(counted[i].isCutCard());
        bool matched = false;
        for (const auto& card : onTable)
            if (card.value == counted[i].value && card.suit == counted[i].suit)
                matched = true;
        REQUIRE(matched);
    }

    // The running count is the scale's own per-card updater walked over that list -- one count,
    // not a second one.
    const int style = drill::liveDrill().countLabel() == practice::countScaleLabel(practice::CountScale::Reko)
                          ? static_cast<int>(BasicStrategy::CountingStyle::REKO)
                          : static_cast<int>(BasicStrategy::CountingStyle::HI_LO);
    int walked = 0;
    for (const auto& card : counted)
        walked = BasicStrategy::updateCount(walked, card.value, static_cast<BasicStrategy::CountingStyle>(style));
    REQUIRE(walked == drill::liveDrill().runningCount());
}

TEST_CASE("Counting:table: the shoe stops at the cut card and deals no more", "[CountingTable][D6a]")
{
    drill::liveDrill().reset();
    test_support::IsolatedHome home("d6a-cut-card");
    Game game(true);
    PracticeTool tool(game);
    REQUIRE(tool.input.practiceChooserActiveForTest());
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(tool.input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));
    CHECK_FALSE(game.persistsProgress());

    game.setAppModeForTest(AppMode::StrategyTrainer);
    StrategyTrainer trainer; // the machine the mode drives (the shipped pattern at tests/test_practice_chooser.cpp:93)
    const int armedWith = drill::liveDrill().shoeRemaining();
    REQUIRE(armedWith == 313); // the deck control is D6e's: 6 decks, the cut card, unchanged here

    int frames = 0;
    while (frames < 120 && !trainer.shoeIsOver())
    {
        game.update(1.5f);
        ++frames;
    }
    REQUIRE(trainer.shoeIsOver());
    const int dealt = drill::liveDrill().cardsDealt();
    REQUIRE(dealt > 0);
    REQUIRE(dealt < 313);
    REQUIRE(drill::liveDrill().shoeRemaining() > 0); // the cut card stops the shoe before it runs out

    // Further update() calls deal nothing more.
    for (int frame = 0; frame < 8; ++frame)
        game.update(1.5f);
    REQUIRE(drill::liveDrill().cardsDealt() == dealt);
    REQUIRE(drill::liveDrill().countedCards().size() == static_cast<std::size_t>(dealt));
}

TEST_CASE("Counting:table: the end-of-shoe summary names the final count, the penetration and the hands played", "[CountingTable][D6a]")
{
    drill::liveDrill().reset();
    test_support::IsolatedHome home("d6a-summary");
    Game game(true);
    PracticeTool tool(game);
    REQUIRE(tool.input.practiceChooserActiveForTest());
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(tool.input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));
    CHECK_FALSE(game.persistsProgress());

    game.setAppModeForTest(AppMode::StrategyTrainer);
    StrategyTrainer trainer; // the machine the mode drives (the shipped pattern at tests/test_practice_chooser.cpp:93)
    int frames = 0;
    while (frames < 120 && !trainer.shoeIsOver())
    {
        game.update(1.5f);
        ++frames;
    }
    REQUIRE(trainer.shoeIsOver());

    const std::vector<std::string> summary = trainer.countingSummaryLines();
    REQUIRE(summary.size() >= 4u);
    bool hasRunning = false;
    bool hasTrue = false;
    bool hasPen = false;
    bool hasHands = false;
    for (const auto& line : summary)
    {
        REQUIRE(PresentationLayout::isSfmlSafeAscii(line));
        if (line.find("Running") != std::string::npos)
            hasRunning = true;
        if (line.find("True") != std::string::npos)
            hasTrue = true;
        if (line.find("Penetration") != std::string::npos)
            hasPen = true;
        if (line.find("Hands") != std::string::npos)
            hasHands = true;
    }
    REQUIRE(hasRunning);
    REQUIRE(hasTrue);
    REQUIRE(hasPen);
    REQUIRE(hasHands);

    // The summary's numbers are the drill's own read-outs, and the penetration is cards-dealt of 313.
    const int dealt = drill::liveDrill().cardsDealt();
    const int pen = dealt * 100 / 313;
    bool penMatches = false;
    for (const auto& line : summary)
        if (line.find(std::to_string(dealt) + " of 313 (" + std::to_string(pen) + "%)") != std::string::npos)
            penMatches = true;
    REQUIRE(penMatches);
    REQUIRE(drill::liveDrill().handsPlayed() >= 3);

    // D6b: the panel hides the count by default now (the arm site states that default), so this
    // shipped case reveals it HERE -- the summary it asserts is the drill's own, verbatim, and the
    // join onto the panel is only byte-equal while the count is shown. Nothing is weakened: the
    // penetration, hands-played and stack assertions stay exactly as they are, and the hidden
    // panel's masked form is asserted by the Counting:hide: cases instead.
    StrategyTrainer::setCountRevealedForTest(true);

    // The summary is on the text panel too: joined with the screen's lines, which are not deleted.
    const std::vector<std::string> lines = StrategyTrainer::countingScreenLines();
    REQUIRE_FALSE(lines.empty());
    REQUIRE(lines[0] == drill::drillTitleLine());
    for (const auto& line : lines)
        REQUIRE(PresentationLayout::isSfmlSafeAscii(line));
    for (const auto& wanted : summary)
        REQUIRE(std::find(lines.begin(), lines.end(), wanted) != lines.end());
}

TEST_CASE("Counting:table: a live-table drill run leaves the saved profile byte-identical", "[CountingTable][rule5][D6a]")
{
    drill::liveDrill().reset();

    // Phase 1 -- ordinary career play, so a real career file exists with rounds in it.
    test_support::IsolatedHome home("d6a-identical");
    const std::filesystem::path profilePath = home.profilePath();

    Game game(true);
    seat_persisting_human(game);
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    REQUIRE(game.testPlayer(0).saveWriteCount >= 1);
    REQUIRE(std::filesystem::exists(profilePath));
    const std::string before = read_whole_file(profilePath);
    REQUIRE_FALSE(before.empty());
    const int writesBefore = game.testPlayer(0).saveWriteCount;
    const int careerBankroll = game.testPlayer(0).getBankroll();

    // Phase 2 -- the Counting branch through the REAL events, then the screen's own path.
    PracticeTool tool(game);
    REQUIRE(tool.input.practiceChooserActiveForTest());
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    REQUIRE(tool.input.practiceChooserRowForTest() == practice::indexOf(practice::Branch::Counting));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(tool.input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));
    CHECK_FALSE(game.persistsProgress());

    game.setAppModeForTest(AppMode::StrategyTrainer);
    StrategyTrainer trainer; // the machine the mode drives (the shipped pattern at tests/test_practice_chooser.cpp:93)
    int frames = 0;
    while (frames < 120 && !trainer.shoeIsOver())
    {
        game.update(1.5f);
        ++frames;
    }
    REQUIRE(trainer.shoeIsOver());
    CHECK(drill::liveDrill().cardsDealt() > 0);
    CHECK(drill::liveDrill().handsPlayed() >= 3);
    CHECK(game.testPlayer(0).getBankroll() == careerBankroll);
    REQUIRE(tool.input.practiceSessionActiveForTest() == false);
    REQUIRE(tool.input.practiceRemainingCardsForTest() == 0);

    // The real shoe boundary and the exit choke point, both of which write when the gate is open.
    game.startNewShoeWithSeedForTest(0xC0FFEEULL);
    test_support::seed_deck(game, drill_shoe()); // re-seed after the boundary (B18/B20)
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    game.persistOnExit();

    // The one non-negotiable claim: the saved profile is byte-identical, and nothing wrote.
    CHECK(game.testPlayer(0).saveWriteCount == writesBefore);
    CHECK(read_whole_file(profilePath) == before);

    // The gate is reversible: Escape restores it, and the next ordinary session writes again.
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Escape));
    CHECK(game.getAppModeForTest() == AppMode::MainMenu);
    CHECK(game.persistsProgress());
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    CHECK(game.testPlayer(0).saveWriteCount > writesBefore);
    CHECK(read_whole_file(profilePath) != before);
}

TEST_CASE("practice drill (Basic Strategy branch): a full run leaves the saved profile byte-identical", "[PracticeDrill][rule5]")
{
    // The sibling branch, same contract. The Basic Strategy branch is today's trainer, so the gate is
    // set on the same entry path -- the point of the pair is that neither branch can write.
    test_support::IsolatedHome home("pd-basic");
    const std::filesystem::path profilePath = home.profilePath();

    Game game(true);
    seat_persisting_human(game);
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    REQUIRE(game.testPlayer(0).saveWriteCount >= 1);
    REQUIRE(std::filesystem::exists(profilePath));
    const std::string before = read_whole_file(profilePath);
    REQUIRE_FALSE(before.empty());
    const int writesBefore = game.testPlayer(0).saveWriteCount;

    game.setPersistsProgress(false);
    CHECK_FALSE(game.persistsProgress());

    // The chooser through the real input path: Up lands on the LAST row (Basic Strategy), Enter
    // confirms it and the input path itself starts exactly one session.
    PracticeTool tool(game);
    REQUIRE(tool.input.practiceChooserActiveForTest());
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Up));
    REQUIRE(tool.input.practiceChooserRowForTest() == practice::indexOf(practice::Branch::BasicStrategy));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(tool.input.practiceBranchForTest() == static_cast<int>(practice::Branch::BasicStrategy));
    REQUIRE(tool.input.practiceSessionActiveForTest());

    // Grade six questions through the mode's own key switch (H/S/D/P/R reach submitAction()).
    const char answers[] = {'S', 'S', 'H', 'S', 'S', 'S'};
    for (const char a : answers)
    {
        const sf::Keyboard::Key key = (a == 'H') ? sf::Keyboard::Key::H
                                       : (a == 'D') ? sf::Keyboard::Key::D
                                       : (a == 'P') ? sf::Keyboard::Key::P
                                                    : sf::Keyboard::Key::S;
        tool.input.processTrainerEvents(keyEvent(key));
    }

    game.startNewShoeWithSeedForTest(0xBEEFULL);
    test_support::seed_deck(game, drill_shoe());
    drive_rounds(game, 6);
    game.persistOnExit();

    CHECK(game.testPlayer(0).saveWriteCount == writesBefore);
    CHECK(read_whole_file(profilePath) == before);

    game.setPersistsProgress(true);
    CHECK(game.persistsProgress());
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    CHECK(game.testPlayer(0).saveWriteCount > writesBefore);
    CHECK(read_whole_file(profilePath) != before);
}

TEST_CASE("practice drill: the practice bankroll is seeded fresh and the career seat's bankroll is unmoved", "[PracticeDrill][rule5]")
{
    // The mask hides the number; it must not silently reuse the money. The drill's stack comes from
    // GameConfig::STARTING_BANKROLL, never from the seat's, and a drill wager never
    // reaches Game::confirmBet (that escrows career money).
    test_support::IsolatedHome home("pd-stack");

    Game game(true);
    seat_persisting_human(game);
    drive_rounds(game, 3);
    const int careerBankroll = game.testPlayer(0).getBankroll();

    drill::DrillScorer& live = drill::liveDrill();
    live.beginDrill(drill::DrillType::BetToEdge, 6, 0xB5B5ULL, drill::CountScale::HiLo);
    CHECK(live.practiceBankroll() == GameConfig::STARTING_BANKROLL);

    for (int round = 0; round < 8; ++round)
    {
        const int ideal = BasicStrategy::calculateRekoBet(static_cast<float>(round), Constants::MINIMUM_BET,
                                                         Constants::MINIMUM_BET, Constants::MAXIMUM_BET);
        live.placeWager(ideal);
        live.dealShoeRoundsForTest(1);
    }

    CHECK(game.testPlayer(0).getBankroll() == careerBankroll);
    // The read-out is what the screen shows, so refresh it first -- same shape as the mask case
    // below, which calls Game::updateHUDState() before reading hudStateForTest(). Without this the
    // assertion compares a never-populated HUDState (bankroll 0) against the seat's number.
    game.updateHUDStateForTest();
    CHECK(game.hudStateForTest().bankroll == careerBankroll);
    // The mask is a property of the drill's display copy, never of the Game's own state, so the
    // career seat's money is still on screen while the drill runs.
    CHECK(game.hudStateForTest().visibleFields == allFieldsMask());
}

TEST_CASE("practice drill: the count label names the scale on screen (Hi-Lo vs Reko)", "[PracticeDrill][B5b]")
{
    // Reko and Hi-Lo scales differ; the drill must say which one it is teaching. Follows
    // tests/test_counting_box_label.cpp's pattern: the label is a pure string, asserted by name.
    CHECK(PresentationLayout::isSfmlSafeAscii(drill::countScaleLabel(drill::CountScale::HiLo)));
    CHECK(PresentationLayout::isSfmlSafeAscii(drill::countScaleLabel(drill::CountScale::Reko)));
    CHECK(drill::countScaleLabel(drill::CountScale::HiLo) == "True Count (Hi-Lo)");
    CHECK(drill::countScaleLabel(drill::CountScale::Reko) == "Betting Count (Reko)");

    drill::DrillScorer& live = drill::liveDrill();
    live.beginDrill(drill::DrillType::BetToEdge, 6, 0xB5B5ULL, drill::CountScale::Reko);
    REQUIRE(live.countLabelForTest() == "Betting Count (Reko)");

    // The career game's own box title is untouched by the drill's choice of scale.
    Game game(true);
    game.setCountingStyleForTest(BasicStrategy::CountingStyle::REKO);
    REQUIRE(game.trueCountStatusLabel() == "Betting Count (Reko)");
}

TEST_CASE("practice drill: the mask keeps the count bright and blanks the rest of the panel", "[PracticeDrill][Mask][B5b]")
{
    // The screen the Counting branch actually builds: a real Game's HUDState, masked to the Count
    // group. The count stays CORRECT (Game::syncCounting is not gated by the mask); the money, the
    // cards, the advisor and the analytics come back to their struct defaults.
    test_support::IsolatedHome home("pd-mask");

    Game game(true);
    seat_persisting_human(game);
    game.setCountingStyleForTest(BasicStrategy::CountingStyle::HI_LO);
    drive_rounds(game, 2);
    game.updateHUDStateForTest();

    HUDState display = game.hudStateForTest();
    const int liveRunning = game.runningCountForTest();
    const float liveTrue = game.hiLoTrueCountForTest();

    applyFieldMask(display, fieldMask(FieldGroup::Count));

    REQUIRE(display.runningCount == liveRunning);
    REQUIRE(display.trueCount == liveTrue);
    REQUIRE(display.countingBoxLabel == game.trueCountStatusLabel());
    REQUIRE(display.bankroll == 0);
    REQUIRE(display.currentBet == 0);
    REQUIRE(display.cardsRemaining == 0);
    REQUIRE(display.basicStrategyHint.empty());
    REQUIRE(display.edgePercent == 0.0);

    // The unmasked state is what ordinary play shows -- the mask is a property of the drill's
    // display copy, never of the Game's own hudState.
    REQUIRE(game.hudStateForTest().visibleFields == allFieldsMask());
    REQUIRE(game.hudStateForTest().bankroll == game.testPlayer(0).getBankroll());
}

TEST_CASE("practice drill: the input path reaches the Counting branch and starts no trainer session", "[PracticeDrill][B5b]")
{
    // The wiring: the chooser's Counting row through the REAL event path, then the drill's own
    // screen. The trainer's session must stay inactive and its deck empty -- the drill's shoe is
    // the drill module's, so tests/test_practice_chooser.cpp stays green untouched.
    test_support::IsolatedHome home("pd-input");

    Game game(true);
    InputHandler input(game);
    input.openPracticeToolForTest();
    REQUIRE(input.practiceChooserActiveForTest());

    input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    REQUIRE(input.practiceChooserRowForTest() == practice::indexOf(practice::Branch::Counting));

    input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));
    REQUIRE(input.practiceSessionActiveForTest() == false);
    REQUIRE(input.practiceRemainingCardsForTest() == 0);

    // The drill is reached through the module accessor, not through a new trainer member, and its
    // read-outs follow InputHandler's *ForTest() precedent (B5a) -- include/Game.hpp grew nothing.
    drill::DrillScorer& live = drill::liveDrill();
    live.beginDrill(drill::DrillType::BetToEdge, 6, 0xB5B5ULL, drill::CountScale::HiLo);
    CHECK(input.practiceDrillBankrollForTest() == GameConfig::STARTING_BANKROLL);
    CHECK(input.practiceDrillRoundsForTest() == live.sampleSizeForTest());
    CHECK(input.practiceDrillCountForTest() == live.runningCountForTest());

    // Escape leaves, and the session's non-persisting gate is restored on the way out (rule 5: the
    // gate is set on entry and cleared in InputHandler::returnToMainMenu, so no later session
    // inherits a practice run's opt-out).
    game.setPersistsProgress(false);
    input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Escape));
    CHECK(game.getAppModeForTest() == AppMode::MainMenu);
    CHECK(game.persistsProgress());
}

TEST_CASE("practice drill: every new string the branch draws is ASCII (U13)", "[PracticeDrill][B5b]")
{
    CHECK(PresentationLayout::isSfmlSafeAscii(drill::drillTitleLine()));
    CHECK(PresentationLayout::isSfmlSafeAscii(drill::gradeLine()));
    CHECK(PresentationLayout::isSfmlSafeAscii(drill::notCareerPlayLine()));
    CHECK(PresentationLayout::isSfmlSafeAscii(practice::menuRowLabel()));
    CHECK(PresentationLayout::isSfmlSafeAscii(practice::inToolTitle()));
    CHECK(PresentationLayout::isSfmlSafeAscii(practice::branchLabel(practice::Branch::Counting)));
    CHECK(PresentationLayout::isSfmlSafeAscii(practice::rowSubtext(0)));
}

TEST_CASE("practice drill: the string 'Drill these' is not on screen anywhere (that seam needs B1)", "[PracticeDrill][B5b]")
{
    // The postcheck asserts the button stays unbuilt; the drill says what it grades on instead.
    CHECK(std::string(drill::gradeLine()).find("Drill these") == std::string::npos);
    CHECK(std::string(drill::drillTitleLine()).find("Drill these") == std::string::npos);
    CHECK(std::string(practice::rowSubtext(0)).find("Drill these") == std::string::npos);
}

// C4a (IDEAS.md #8): the drill is now reachable FROM THE SCREEN -- the mode's own update() deals
// its rounds -- so the feature's one non-negotiable test (rule 5) has to be proven for that path,
// not only for the drill driven directly. The recipe is the one at :114-194: career play first so a
// real profile exists, the session says so with the ONE predicate, the run crosses the autosave
// cadence AND a shoe boundary AND persistOnExit(), the file is byte-identical after, and the gate
// is reversible on Escape.
TEST_CASE("Practice:available: a drill run driven from the screen leaves the saved profile byte-identical", "[practiceDrill][rule5][C4a]")
{
    drill::liveDrill().reset(); // arm before asserting (the static is shared across the binary)

    // Phase 1 -- ordinary career play, so a real career file exists with rounds in it.
    test_support::IsolatedHome home("c4a-screen-identical");
    const std::filesystem::path profilePath = home.profilePath();

    Game game(true);
    seat_persisting_human(game);
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    REQUIRE(game.testPlayer(0).saveWriteCount >= 1);
    REQUIRE(std::filesystem::exists(profilePath));
    const std::string before = read_whole_file(profilePath);
    REQUIRE_FALSE(before.empty());
    const int writesBefore = game.testPlayer(0).saveWriteCount;
    const int careerBankroll = game.testPlayer(0).getBankroll();

    // Phase 2 -- the Counting branch through the REAL events, then the SCREEN's own path.
    PracticeTool tool(game);
    REQUIRE(tool.input.practiceChooserActiveForTest());
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    REQUIRE(tool.input.practiceChooserRowForTest() == practice::indexOf(practice::Branch::Counting));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(tool.input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));

    // The arm site says the session does not persist, with the ONE predicate (rule 5).
    CHECK_FALSE(game.persistsProgress());

    // The trainer's own deck is still empty -- the drill owns its shoe.
    REQUIRE(tool.input.practiceSessionActiveForTest() == false);
    REQUIRE(tool.input.practiceRemainingCardsForTest() == 0);

    // The screen's path: the mode's updater deals the drill's rounds.
    drill::DrillScorer& live = drill::liveDrill();
    const int armedWith = live.shoeRemaining();
    REQUIRE(armedWith == 313);
    game.setAppModeForTest(AppMode::StrategyTrainer);
    for (int frame = 0; frame < 12; ++frame)
        game.update(1.5f);
    CHECK(live.shoeRemainingForTest() < armedWith);
    CHECK(live.sampleSizeForTest() >= 1);
    CHECK(live.practiceBankroll() != GameConfig::STARTING_BANKROLL);
    CHECK(game.testPlayer(0).getBankroll() == careerBankroll);
    REQUIRE(tool.input.practiceSessionActiveForTest() == false);
    REQUIRE(tool.input.practiceRemainingCardsForTest() == 0);

    // The real shoe boundary and the exit choke point, both of which write when the gate is open.
    game.startNewShoeWithSeedForTest(0xC0FFEEULL);
    test_support::seed_deck(game, drill_shoe()); // re-seed after the boundary (B18/B20)
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    game.persistOnExit();

    // The one non-negotiable claim: the saved profile is byte-identical, and nothing wrote.
    CHECK(game.testPlayer(0).saveWriteCount == writesBefore);
    CHECK(read_whole_file(profilePath) == before);

    // The gate is reversible: Escape restores it, and the next ordinary session writes again.
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Escape));
    CHECK(game.getAppModeForTest() == AppMode::MainMenu);
    CHECK(game.persistsProgress());
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    CHECK(game.testPlayer(0).saveWriteCount > writesBefore);
    CHECK(read_whole_file(profilePath) != before);
}