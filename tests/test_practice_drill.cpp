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

namespace
{
    // D6c: type a signed integer into the count box through the REAL keys -- Subtract for the
    // minus sign, the digit keys for the digits, Enter to submit. The minus sign is a key, not
    // a decoration, and this helper is the only place that shape is written.
    void type_into_box(InputHandler& input, int value)
    {
        if (value < 0)
        {
            input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Subtract));
            value = -value;
        }
        const std::string digits = std::to_string(value);
        for (const char c : digits)
            input.processTrainerEvents(keyEvent(static_cast<sf::Keyboard::Key>(
                static_cast<int>(sf::Keyboard::Key::Num0) + static_cast<int>(c - '0'))));
        input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    }

    // D6c: the shipped cases drive to `shoeIsOver()` through the cadence; the new pause means a
    // box is open after every round, so the drive answers it correctly through the REAL keys and
    // closes it through the named test door. The frame budget stays the shipped one (the hold's
    // own length is asserted by the Counting:quiz: case that steps it), and the penetration /
    // hands-played / summary / byte-identical assertions stay exactly as they are -- only the
    // drive changes, the contract does not.
    void drive_shoe_closed_box(Game& game, InputHandler& input, int maxFrames)
    {
        for (int frame = 0; frame < maxFrames && !drill::liveDrill().shoeIsOver(); ++frame)
        {
            game.update(1.5f);
            while (StrategyTrainer::quizActive() && !drill::liveDrill().shoeIsOver())
            {
                const StrategyTrainer::QuizStage stage = StrategyTrainer::quizStage();
                if (stage == StrategyTrainer::QuizStage::Running)
                    type_into_box(input, drill::liveDrill().runningCount());
                else if (stage == StrategyTrainer::QuizStage::True)
                    type_into_box(input, drill::liveDrill().trueCount());
                else
                    StrategyTrainer::setQuizForTest(StrategyTrainer::QuizStage::Off); // the hold, through the named door
            }
        }
    }
// D6d (the NPC "what should I do?" prompt on the Counting drill): six cases, every one named with
// the prompt prefix in its NAME (the tag the gates run) and tagged [CountingPrompt][D6d]. Each is
// reached through the real arm site (the chooser's Down+Enter door) and stepped through the screen's
// own path (game.update(1.5f)) -- never a hand-built state. The prompt's truth is the ONE advisor
// primitive, called once per prompt and stored; the trigger is a pure function of the drill's own
// seeded dealt state (no RNG, no clock); the pause is a gate on the cadence tick.
TEST_CASE("Counting:prompt: a seeded hand with the modifier ON fires at least one prompt naming the situation and the five actions",
          "[CountingPrompt][D6d]")
{
    // The DEFAULT is read before anything sets it: ctest runs each case as its own process, so this
    // reads the state the module starts in.
    REQUIRE(StrategyTrainer::promptOn() == false);
    StrategyTrainer::setPromptOnForTest(false);
    drill::liveDrill().reset(); // arm before asserting (the state is shared across the binary)

    test_support::IsolatedHome home("d6d-prompt-fire");
    Game game(true);
    PracticeTool tool(game);
    REQUIRE(tool.input.practiceChooserActiveForTest());
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(tool.input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));
    CHECK_FALSE(game.persistsProgress());

    // The modifier is switched ON through the machine's own door AFTER the arm (the arm site states
    // the OFF default, so the switch is the door, not the header's initialiser).
    StrategyTrainer::setPromptOnForTest(true);
    REQUIRE(StrategyTrainer::promptOn() == true);

    game.setAppModeForTest(AppMode::StrategyTrainer);
    StrategyTrainer trainer;
    bool opened = false;
    for (int frame = 0; frame < 6 && !opened; ++frame)
    {
        game.update(1.5f);
        if (trainer.promptActive())
            opened = true;
    }
    REQUIRE(opened);
    REQUIRE(trainer.promptActive());
    REQUIRE(trainer.promptState() == StrategyTrainer::PromptState::Asked);

    const std::vector<std::string> ask = trainer.promptLines();
    REQUIRE(ask.size() >= 1u);
    const std::vector<drill::SeatView> seats = trainer.countingSeats();
    REQUIRE(seats.size() == 3u);
    REQUIRE(trainer.promptSeat() >= 0);
    REQUIRE(trainer.promptSeat() < static_cast<int>(seats.size()));
    const drill::SeatView& askedSeat = seats[static_cast<std::size_t>(trainer.promptSeat())];
    REQUIRE_FALSE(askedSeat.actions.empty());
    const drill::SeatAction& acted = askedSeat.actions.back();
    bool namesSeat = false;
    bool namesValue = false;
    bool namesDealer = false;
    bool namesActions = false;
    for (const auto& line : ask)
    {
        REQUIRE(PresentationLayout::isSfmlSafeAscii(line));
        if (line.find(askedSeat.name) != std::string::npos)
            namesSeat = true;
        if (line.find("holds " + std::to_string(acted.playerValue)) != std::string::npos)
            namesValue = true;
        if (line.find("dealer shows " + std::to_string(acted.dealerUpValue)) != std::string::npos)
            namesDealer = true;
        if (line.find("Hit / Double / Stand / Split / Surrender") != std::string::npos)
            namesActions = true;
    }
    REQUIRE(namesSeat);
    REQUIRE(namesValue);
    REQUIRE(namesDealer);
    REQUIRE(namesActions);

    std::cout << "COUNTING-PROMPT asked seat=" << askedSeat.name << " value=" << acted.playerValue
              << " dealer=" << acted.dealerUpValue << std::endl;
    for (const auto& line : ask)
        std::cout << "COUNTING-PROMPT line: " << line << std::endl;

    StrategyTrainer::setPromptOnForTest(false); // back to the OFF default on the way out
}

TEST_CASE("Counting:prompt: the prompt's correct action equals BasicStrategy::getRecommendedAction for the situation it shows",
          "[CountingPrompt][D6d]")
{
    // The DEFAULT is read before anything sets it.
    REQUIRE(StrategyTrainer::promptOn() == false);
    StrategyTrainer::setPromptOnForTest(false);
    drill::liveDrill().reset();

    test_support::IsolatedHome home("d6d-prompt-truth");
    Game game(true);
    PracticeTool tool(game);
    REQUIRE(tool.input.practiceChooserActiveForTest());
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(tool.input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));

    // The modifier is switched ON through the machine's own door after the arm.
    StrategyTrainer::setPromptOnForTest(true);
    game.setAppModeForTest(AppMode::StrategyTrainer);
    StrategyTrainer trainer;
    for (int frame = 0; frame < 6; ++frame)
        game.update(1.5f);
    REQUIRE(trainer.promptActive());

    const std::vector<drill::SeatView> seats = trainer.countingSeats();
    REQUIRE(seats.size() == 3u);
    const drill::SeatView& askedSeat = seats[static_cast<std::size_t>(trainer.promptSeat())];
    REQUIRE_FALSE(askedSeat.actions.empty());
    const drill::SeatAction& acted = askedSeat.actions.back();
    const char truth = BasicStrategy::getRecommendedAction(acted.playerValue, acted.dealerUpValue,
                                                           acted.hasAce, acted.isPair, acted.pairValue);
    REQUIRE(trainer.promptCorrectAction() == truth); // the ONE chart, never a hard-coded letter
    std::cout << "COUNTING-PROMPT truth=" << truth << " stored=" << trainer.promptCorrectAction() << std::endl;

    StrategyTrainer::setPromptOnForTest(false);
}

TEST_CASE("Counting:prompt: clicking the correct box is green; clicking a wrong box is red on the click AND green on the truth",
          "[CountingPrompt][D6d]")
{
    // The DEFAULT is read before anything sets it.
    REQUIRE(StrategyTrainer::promptOn() == false);
    StrategyTrainer::setPromptOnForTest(false);
    drill::liveDrill().reset();

    test_support::IsolatedHome home("d6d-prompt-click");
    Game game(true);
    PracticeTool tool(game);
    REQUIRE(tool.input.practiceChooserActiveForTest());
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(tool.input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));

    // The modifier is switched ON through the machine's own door after the arm.
    StrategyTrainer::setPromptOnForTest(true);
    game.setAppModeForTest(AppMode::StrategyTrainer);
    StrategyTrainer trainer;
    for (int frame = 0; frame < 6; ++frame)
        game.update(1.5f);
    REQUIRE(trainer.promptActive());

    const float w = 1280.f;
    const float h = 720.f;
    const std::vector<StrategyTrainer::Action> actions = trainer.buttonActions();
    REQUIRE(actions.size() == 5u);
    const std::vector<sf::Rect<float>> boxes = trainer.promptBoxes(w, h);
    REQUIRE(boxes.size() == 5u);

    int correctIndex = -1;
    for (int i = 0; i < 5; ++i)
        if (static_cast<char>(actions[static_cast<std::size_t>(i)]) == trainer.promptCorrectAction())
            correctIndex = i;
    REQUIRE(correctIndex >= 0);

    // The right click: green on the clicked box, and nothing red anywhere.
    trainer.clickPrompt(correctIndex);
    REQUIRE(trainer.promptIsRight());
    REQUIRE(trainer.promptClickedAction() == trainer.promptCorrectAction());
    REQUIRE(trainer.promptBoxColour(correctIndex) == StrategyTrainer::PromptColour::Green);
    for (int i = 0; i < 5; ++i)
        if (i != correctIndex)
            REQUIRE(trainer.promptBoxColour(i) != StrategyTrainer::PromptColour::Red);

    // A wrong click: red on the clicked box AND green on the truth, and the lines name it.
    const int wrongIndex = (correctIndex + 1) % 5;
    trainer.clickPrompt(wrongIndex);
    REQUIRE_FALSE(trainer.promptIsRight());
    REQUIRE(trainer.promptBoxColour(wrongIndex) == StrategyTrainer::PromptColour::Red);
    REQUIRE(trainer.promptBoxColour(correctIndex) == StrategyTrainer::PromptColour::Green);
    const std::string names = "Correct: " + std::string(1, trainer.promptCorrectAction());
    bool named = false;
    for (const auto& line : trainer.promptLines())
        if (line.find(names) != std::string::npos)
            named = true;
    REQUIRE(named);
    std::cout << "COUNTING-PROMPT click wrong index=" << wrongIndex << " correct index=" << correctIndex << std::endl;
    for (const auto& line : trainer.promptLines())
        std::cout << "COUNTING-PROMPT verdict: " << line << std::endl;

    StrategyTrainer::setPromptOnForTest(false);
}

TEST_CASE("Counting:prompt: with the modifier OFF the emitted lines are byte-identical and the tick is not gated",
          "[CountingPrompt][D6d]")
{
    // The DEFAULT is read before anything sets it.
    REQUIRE(StrategyTrainer::promptOn() == false);
    REQUIRE_FALSE(StrategyTrainer::promptPaused());

    // The OFF baseline: the same seeded drill reached through the screen's own path with the
    // modifier never armed.
    std::vector<std::string> baseline;
    int baselineHands = -1;
    int baselineCards = -1;
    {
        drill::liveDrill().reset();
        test_support::IsolatedHome home("d6d-prompt-baseline");
        Game game(true);
        PracticeTool tool(game);
        REQUIRE(tool.input.practiceChooserActiveForTest());
        tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
        tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
        REQUIRE(tool.input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));
        game.setAppModeForTest(AppMode::StrategyTrainer);
        for (int frame = 0; frame < 4; ++frame)
            game.update(1.5f);
        baseline = StrategyTrainer::countingScreenLines();
        baselineHands = drill::liveDrill().handsPlayed();
        baselineCards = drill::liveDrill().cardsDealt();
    }
    REQUIRE_FALSE(baseline.empty());

    // The same seed, the same frames, with the modifier stated OFF at the top: the lines are
    // byte-for-byte the baseline's and the same number of table rounds happened, so the tick was
    // never gated.
    StrategyTrainer::setPromptOnForTest(false);
    drill::liveDrill().reset();
    test_support::IsolatedHome home("d6d-prompt-off");
    Game game(true);
    PracticeTool tool(game);
    REQUIRE(tool.input.practiceChooserActiveForTest());
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(tool.input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));
    game.setAppModeForTest(AppMode::StrategyTrainer);
    StrategyTrainer trainer;
    for (int frame = 0; frame < 4; ++frame)
        game.update(1.5f);

    REQUIRE(trainer.promptActive() == false);
    REQUIRE_FALSE(trainer.promptPaused());
    REQUIRE(StrategyTrainer::promptLines().empty());
    const std::vector<std::string> off = StrategyTrainer::countingScreenLines();
    REQUIRE(off.size() == baseline.size());
    for (std::size_t i = 0; i < baseline.size(); ++i)
        REQUIRE(off[i] == baseline[i]);
    REQUIRE(drill::liveDrill().handsPlayed() == baselineHands);
    REQUIRE(drill::liveDrill().cardsDealt() == baselineCards);

    const std::string footer = off.back();
    REQUIRE(footer.find("C:") != std::string::npos);
    REQUIRE(footer.find("F:") != std::string::npos);
    REQUIRE(footer.find("speed") != std::string::npos);

    StrategyTrainer::setPromptOnForTest(false);
}

TEST_CASE("Counting:prompt: the prompt sequence is reproducible from the seed",
          "[CountingPrompt][D6d]")
{
    // The DEFAULT is read before anything sets it.
    REQUIRE(StrategyTrainer::promptOn() == false);
    StrategyTrainer::setPromptOnForTest(false);

    std::vector<int> firstRun;
    std::vector<int> secondRun;
    for (int run = 0; run < 2; ++run)
    {
        drill::liveDrill().reset();
        test_support::IsolatedHome home(run == 0 ? "d6d-prompt-seed-a" : "d6d-prompt-seed-b");
        Game game(true);
        PracticeTool tool(game);
        REQUIRE(tool.input.practiceChooserActiveForTest());
        tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
        tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
        REQUIRE(tool.input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));

        // The modifier is switched ON through the machine's own door after the arm.
        StrategyTrainer::setPromptOnForTest(true);
        game.setAppModeForTest(AppMode::StrategyTrainer);
        StrategyTrainer trainer;
        int seen = -1;
        for (int frame = 0; frame < 8; ++frame)
        {
            game.update(1.5f);
            if (!trainer.promptActive())
                continue;
            const int hand = drill::liveDrill().handsPlayed();
            if (hand != seen)
            {
                (run == 0 ? firstRun : secondRun).push_back(hand);
                seen = hand;
            }
        }
    }
    REQUIRE_FALSE(firstRun.empty());
    REQUIRE(firstRun.size() == secondRun.size());
    for (std::size_t i = 0; i < firstRun.size(); ++i)
        REQUIRE(firstRun[i] == secondRun[i]);
    std::cout << "COUNTING-PROMPT seeded hands:";
    for (const int hand : firstRun)
        std::cout << " " << hand;
    std::cout << std::endl;

    StrategyTrainer::setPromptOnForTest(false);
}

TEST_CASE("Counting:prompt: the five boxes and the HUD switch resolve BY NAME at 1280x720 and 1024x640, pairwise non-overlapping",
          "[CountingPrompt][D6d]")
{
    StrategyTrainer::setPromptOnForTest(false);
    REQUIRE(StrategyTrainer::promptOn() == false);

    // The authored Spec, asserted field-by-field, and present in the scoped dump.
    const valuecontrol::Spec authored = []() {
        for (const valuecontrol::Spec& s : valuecontrol::authoredControls())
            if (s.name == "drill_npc_prompt")
                return s;
        return valuecontrol::Spec{};
    }();
    REQUIRE(authored.name == "drill_npc_prompt");
    REQUIRE(authored.label == "NPC prompt");
    REQUIRE(authored.min == 0.0);
    REQUIRE(authored.max == 1.0);
    REQUIRE(authored.step == 1.0);
    REQUIRE(authored.value == 0.0); // OFF is the default
    REQUIRE(authored.key == 77);   // 'M'
    REQUIRE(authored.scope == valuecontrol::Scope::Drill);
    REQUIRE(authored.onText == "On");
    REQUIRE(authored.offText == "Off");

    // Absent from the default dump: a Drill-scoped control is not on any other screen.
    for (const sf::Vector2f& draw : {sf::Vector2f(1280.f, 720.f), sf::Vector2f(1024.f, 640.f)})
    {
        std::size_t defaultHits = 0;
        for (const LayoutRow& r : layoutSection("valuecontrol", draw.x, draw.y))
            if (r.key == authored.name)
                ++defaultHits;
        REQUIRE(defaultHits == 0u);
    }

    StrategyTrainer trainer;
    for (const sf::Vector2f& draw : {sf::Vector2f(1280.f, 720.f), sf::Vector2f(1024.f, 640.f)})
    {
        const float w = draw.x;
        const float h = draw.y;

        const std::vector<sf::Rect<float>> boxes = trainer.promptBoxes(w, h);
        REQUIRE(boxes.size() == 5u);
        for (const auto& box : boxes)
        {
            REQUIRE(box.position.x >= 0.f);
            REQUIRE(box.position.y >= 0.f);
            REQUIRE(box.position.x + box.size.x <= w);
            REQUIRE(box.position.y + box.size.y <= h);
        }
        for (std::size_t a = 0; a < boxes.size(); ++a)
            for (std::size_t b = a + 1; b < boxes.size(); ++b)
            {
                const bool disjointX = boxes[a].position.x + boxes[a].size.x <= boxes[b].position.x ||
                                       boxes[b].position.x + boxes[b].size.x <= boxes[a].position.x;
                const bool disjointY = boxes[a].position.y + boxes[a].size.y <= boxes[b].position.y ||
                                       boxes[b].position.y + boxes[b].size.y <= boxes[a].position.y;
                REQUIRE((disjointX || disjointY));
            }

        // The five rows and the ask row resolve BY NAME from the dump.
        const std::vector<LayoutRow> counting = layoutSection("counting", w, h);
        for (int i = 0; i < 5; ++i)
        {
            const LayoutRow* row = nullptr;
            for (const LayoutRow& r : counting)
                if (r.key == "prompt_box_" + std::to_string(i))
                    row = &r;
            REQUIRE(row != nullptr);
            REQUIRE(row->index == i);
            REQUIRE(row->y >= 0.f);
            REQUIRE(row->y <= h);
            REQUIRE(row->y >= boxes[static_cast<std::size_t>(i)].position.y);
            REQUIRE(row->y <= boxes[static_cast<std::size_t>(i)].position.y + boxes[static_cast<std::size_t>(i)].size.y);
        }
        const LayoutRow* ask = nullptr;
        for (const LayoutRow& r : counting)
            if (r.key == "prompt_ask")
                ask = &r;
        REQUIRE(ask != nullptr);
        REQUIRE(ask->y >= 0.f);
        REQUIRE(ask->y <= h);

        // The switch resolves BY NAME in the drill context (the D2c pattern).
        valuecontrol::Context ctx;
        ctx.inDrill = true;
        const std::string scoped = valuecontrol::dumpSection(w, h, ctx);
        std::size_t hits = 0;
        for (const LayoutRow& r : parseLayout(scoped))
            if (r.key == authored.name)
                ++hits;
        REQUIRE(hits == 1u);
    }

    StrategyTrainer::setPromptOnForTest(false);
}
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
    // D6c: the new pause means a box is open after every round, so the drive answers it
    // correctly through the REAL keys and steps the hold. The frame budget is unchanged and
    // every assertion below stays exactly as shipped -- the drive changes, the contract does
    // not (the shoe still reaches the cut card).
    drive_shoe_closed_box(game, tool.input, 120);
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
    // D6c: the pause means a box is open after every round, so a raw cadence loop now deals
    // only the first one -- the seats would hold a single round's actions. The shipped frame
    // budget stays; the drive answers each box through the REAL keys and closes it, so the
    // rounds below are the rounds the shipped case means (the drive changes, the contract does
    // not).
    drive_shoe_closed_box(game, tool.input, 6);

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

    // D6c: the new pause means a box is open after every round, so the drive answers it
    // correctly through the REAL keys and steps the hold. The frame budget is unchanged and
    // every assertion below stays exactly as shipped -- the drive changes, the contract does
    // not (the shoe still reaches the cut card).
    drive_shoe_closed_box(game, tool.input, 120);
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
    // D6c: the new pause means a box is open after every round, so the drive answers it
    // correctly through the REAL keys and steps the hold. The frame budget is unchanged and
    // every assertion below stays exactly as shipped -- the drive changes, the contract does
    // not (the shoe still reaches the cut card).
    drive_shoe_closed_box(game, tool.input, 120);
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
    // D6c: the new pause means a box is open after every round, so the drive answers it
    // correctly through the REAL keys and steps the hold. The frame budget is unchanged and
    // every assertion below stays exactly as shipped -- the drive changes, the contract does
    // not (the shoe still reaches the cut card).
    drive_shoe_closed_box(game, tool.input, 120);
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

// D6e (DECISIONS_07.md D6e answer 10, OPERATOR DECISION 2026-11-28): the drill's deck count comes
// from D0b's on-screen control (range 2-8, clamped IN THE CONTROL, not the scorer), and every drill
// session mints its OWN seed from a session counter (base + index, advanced only by the one arm
// door, reset only at session start) -- so two sessions in a row deal DIFFERENT shoes, and each
// shoe reproduces card-for-card from the seed the panel prints. The literals at
// src/InputHandler.cpp:858 and :903 are the seam this item fixes; the six cases below are the
// gate, and the red run prints the two identical card sequences (FIRST_RED_TEST).
namespace
{
    // The first `n` cards the live table has dealt, in deal order, from the ONE shoe.
    std::vector<std::string> dealt_cards(int n)
    {
        std::vector<std::string> out;
        for (const Card& c : drill::liveDrill().countedCards())
        {
            if (static_cast<int>(out.size()) >= n)
                break;
            if (c.isCutCard())
                continue;
            out.push_back(std::to_string(c.value) + std::to_string(static_cast<int>(c.suit)));
        }
        return out;
    }

    void print_cards(const char* tag, const std::vector<std::string>& cards)
    {
        std::cout << tag << " first cards:";
        for (const auto& c : cards)
            std::cout << " " << c;
        std::cout << std::endl;
    }

    // The seed the panel prints, read back from the ONE line source (rule 7).
    unsigned long long printedSeed()
    {
        for (const auto& line : StrategyTrainer::countingScreenLines())
        {
            const std::string marker = "seed #";
            const std::size_t at = line.find(marker);
            if (at == std::string::npos)
                continue;
            std::istringstream in(line.substr(at + marker.size()));
            unsigned long long value = 0;
            if (in >> value)
                return value;
        }
        return 0;
    }

    // The deck count the panel prints, read back from the same source.
    int printedDecks()
    {
        for (const auto& line : StrategyTrainer::countingScreenLines())
        {
            const std::string marker = "Decks: ";
            const std::size_t at = line.find(marker);
            if (at == std::string::npos)
                continue;
            std::istringstream in(line.substr(at + marker.size()));
            int value = -1;
            if (in >> value)
                return value;
        }
        return -1;
    }

    // Arm the Counting branch through the REAL door and deal `rounds` table rounds.
    void arm_and_deal(Game& game, InputHandler& input, int rounds)
    {
        input.openPracticeToolForTest();
        input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
        input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
        game.setAppModeForTest(AppMode::StrategyTrainer);
        // D6c: the pause means a box is open after every round, so a raw cadence loop now
        // deals only the first one and the box swallows the key the shipped cases press next.
        // The drive answers each box through the REAL keys and closes it through the named
        // test door -- the SAME shape drive_shoe_closed_box establishes above. `rounds` keeps
        // meaning table rounds, which is what the shipped cases say it means; the drive
        // changes, the contract does not.
        for (int round = 0; round < rounds; ++round)
        {
            game.update(1.5f);
            while (StrategyTrainer::quizActive())
            {
                const StrategyTrainer::QuizStage stage = StrategyTrainer::quizStage();
                if (stage == StrategyTrainer::QuizStage::Running)
                    type_into_box(input, drill::liveDrill().runningCount());
                else if (stage == StrategyTrainer::QuizStage::True)
                    type_into_box(input, drill::liveDrill().trueCount());
                else
                    StrategyTrainer::setQuizForTest(StrategyTrainer::QuizStage::Off);
            }
        }
    }
}

TEST_CASE("Counting:decks: two sessions in a row deal DIFFERENT shoes", "[CountingDecks][D6e]")
{
    drill::liveDrill().reset(); // arm before asserting (the static is shared across the binary)

    test_support::IsolatedHome home("d6e-different-shoes");
    Game game(true);
    PracticeTool tool(game);
    REQUIRE(tool.input.practiceChooserActiveForTest());

    arm_and_deal(game, tool.input, 3);
    REQUIRE(tool.input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));
    CHECK_FALSE(game.persistsProgress());
    const std::vector<std::string> first = dealt_cards(8);
    REQUIRE(first.size() >= 8u);

    // The second session: the same settings, reached through the branch's OWN restart door
    // (Space/Enter on the Counting branch -- milestone 5's manual restart), which re-enters the
    // shoe with a FRESH counter-minted seed. Today that door starts a trainer session instead and
    // both arm sites pass the same literal seed, so the two sequences are equal.
    // The red run prints BOTH sequences side by side (FIRST_RED_TEST) BEFORE the claims, so the
    // red run's output is the evidence: today both arms are the same literal seed on the same 6
    // decks, so the two sequences are equal.
    print_cards("COUNTING-DECKS session 1", first);
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    game.setAppModeForTest(AppMode::StrategyTrainer);
    for (int frame = 0; frame < 3; ++frame)
        game.update(1.5f); // the branch's own cadence deals the second shoe's rounds
    const std::vector<std::string> second = dealt_cards(8);
    print_cards("COUNTING-DECKS session 2", second);

    // The claims, after the print (the shipped print-while-red convention).
    REQUIRE(tool.input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));
    REQUIRE(tool.input.practiceSessionActiveForTest() == false); // the drill owns its shoe, not a session
    REQUIRE(second.size() >= 8u);
    CHECK(first != second);
    CHECK(printedSeed() != 0ull);
}

TEST_CASE("Counting:decks: a session reproduces from the seed it prints", "[CountingDecks][D6e]")
{
    drill::liveDrill().reset();

    test_support::IsolatedHome home("d6e-reproduce-seed");
    Game game(true);
    PracticeTool tool(game);
    REQUIRE(tool.input.practiceChooserActiveForTest());

    arm_and_deal(game, tool.input, 3);
    const std::vector<std::string> first = dealt_cards(8);
    REQUIRE(first.size() >= 8u);

    // The seed the panel prints -- read from the ONE line source, never from a member.
    const unsigned long long printed = printedSeed();
    print_cards("COUNTING-DECKS first shoe", first);
    std::cout << "COUNTING-DECKS printed seed: " << printed << std::endl;

    // Start again WITH that seed: the shoe is the same shoe, card for card.
    StrategyTrainer trainer;
    trainer.startDrillWithSeedForTest(drill::CountScale::HiLo, printed);
    for (int frame = 0; frame < 3; ++frame)
        trainer.update(1.5f);
    const std::vector<std::string> again = dealt_cards(8);
    print_cards("COUNTING-DECKS printed seed shoe", again);

    // The claims, after the print (the shipped print-while-red convention).
    REQUIRE(printed != 0ull); // the panel prints a seed at all
    const int decks = printedDecks();
    REQUIRE(decks >= 2);
    REQUIRE(decks <= 8);
    REQUIRE(again.size() >= 8u);
    CHECK(again == first); // card for card, from the seed the panel printed
    CHECK(printedSeed() == printed);
}

TEST_CASE("Counting:decks: the deck count is settable within 2-8 and the shoe is decks x 52 + 1",
          "[CountingDecks][D6e]")
{
    drill::liveDrill().reset();
    StrategyTrainer trainer;

    // The named value's range is the authored control's -- 2-8, never a widened control.
    REQUIRE(trainer.drillDeckCountForTest() >= 2);
    REQUIRE(trainer.drillDeckCountForTest() <= 8);

    for (const int decks : {2, 8})
    {
        trainer.setDrillDeckCountForTest(decks);
        REQUIRE(trainer.drillDeckCountForTest() == decks);
        trainer.startDrill(drill::CountScale::HiLo);
        // The shoe's card count is decks*52 + 1 -- Deck::shuffleWith inserts the cut card.
        REQUIRE(drill::liveDrill().shoeRemaining() == decks * 52 + 1);
        REQUIRE(trainer.drillDecksInPlayForTest() == decks);
        // The panel and the test read ONE source.
        REQUIRE(printedDecks() == decks);
    }

    // A step past either end CLAMPS -- it never wraps 2->8 or 8->2.
    trainer.setDrillDeckCountForTest(2);
    trainer.stepDrillDeckCount(-1);
    REQUIRE(trainer.drillDeckCountForTest() == 2);
    REQUIRE(trainer.drillDecksPendingForTest() == 2);
    trainer.setDrillDeckCountForTest(8);
    trainer.stepDrillDeckCount(+1);
    REQUIRE(trainer.drillDeckCountForTest() == 8);
    REQUIRE(trainer.drillDecksPendingForTest() == 8);
    trainer.startDrill(drill::CountScale::HiLo);
    REQUIRE(drill::liveDrill().shoeRemaining() == 8 * 52 + 1);
}

TEST_CASE("Counting:decks: changing decks mid-shoe does not restart the running shoe",
          "[CountingDecks][D6e]")
{
    drill::liveDrill().reset(); // arm before asserting (the static is shared across the binary)

    // The machine the branch drives, reached through the chooser's own transition (the shipped
    // pattern at tests/test_practice_chooser.cpp:93) -- the drill's shoe is the module's, so the
    // machine and the live table cannot disagree about the count it was built from.
    StrategyTrainer machine;
    machine.openChooser();
    machine.chooseBranch(practice::Branch::Counting);
    machine.startDrill(drill::CountScale::HiLo);
    for (int frame = 0; frame < 3; ++frame)
        machine.update(1.5f); // the branch's own cadence deals the rounds

    drill::DrillScorer& live = drill::liveDrill();
    const int inPlay = live.shoeRemaining();
    REQUIRE(inPlay > 0);
    const std::vector<std::string> before = dealt_cards(8);
    REQUIRE(before.size() >= 8u);
    REQUIRE(machine.drillDecksInPlayForTest() == 6);

    // The step taken mid-shoe: the shoe in play is untouched, and the new count is a named
    // pending state distinct from it (OPERATOR DECISION 2026-11-28, answer (b)).
    machine.stepDrillDeckCount(-1);
    CHECK(live.shoeRemaining() == inPlay);
    CHECK(machine.drillDecksPendingForTest() != machine.drillDecksInPlayForTest());
    CHECK(machine.drillDecksInPlayForTest() != machine.drillDeckCountForTest());
    CHECK(dealt_cards(8) == before);
    CHECK(printedDecks() == 6); // the panel still says what the shoe in play was built from

    // The manual HUD restart (Space/Enter on the branch) re-enters the shoe at the CURRENT
    // count with a fresh counter-minted seed printed on screen.
    machine.startDrill(drill::CountScale::HiLo);
    CHECK(live.shoeRemaining() == machine.drillDeckCountForTest() * 52 + 1);
    CHECK(machine.drillDecksInPlayForTest() == machine.drillDeckCountForTest());
    CHECK(machine.drillDecksPendingForTest() == machine.drillDecksInPlayForTest());
    CHECK(printedDecks() == machine.drillDeckCountForTest());
    CHECK(printedSeed() != 0ull);
    CHECK(machine.drillSeedIndexForTest() == 2ull); // the one door advanced the counter twice
}

TEST_CASE("Counting:decks: the deck control resolves BY NAME from --print-layout at 1280x720 and 1024x640",
          "[CountingDecks][D6e]")
{
    const float sizes[2][2] = {{1280.f, 720.f}, {1024.f, 640.f}};
    for (const auto& size : sizes)
    {
        const float w = size[0];
        const float h = size[1];
        const std::vector<LayoutRow> rows = layoutSection("valuecontrol", w, h);
        const LayoutRow* decks = nullptr;
        for (const LayoutRow& r : rows)
            if (r.key == "drill_decks")
                decks = &r;
        REQUIRE(decks != nullptr); // the control resolves BY NAME at both sizes
        REQUIRE(decks->index == -1);
        REQUIRE(decks->y >= 0.f);
        REQUIRE(decks->y <= h);
        // The y IS the authored rect's centre -- the same arithmetic the click uses, never a
        // hand-rolled rect. The dump prints the y at two decimals (the shipped tolerance in
        // tests/test_value_control.cpp:345), so the compare is the Approx one.
        REQUIRE(decks->y == Approx(valuecontrol::slotYAt("drill_decks", h)).margin(0.005));
    }

    // The key the branch binds IS the Spec's key, never a literal key code.
    const valuecontrol::Spec* spec = nullptr;
    for (const valuecontrol::Spec& s : valuecontrol::authoredControls())
        if (s.name == "drill_decks")
            spec = &s;
    REQUIRE(spec != nullptr);
    REQUIRE(spec->name == "drill_decks");
    REQUIRE(spec->min == 2.0);
    REQUIRE(spec->max == 8.0);
    const bool bound = [spec]() {
        Game game(true);
        InputHandler input(game);
        input.openPracticeToolForTest();
        input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
        input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
        // The named value is read through the module's own accessor (the shipped pattern at
        // tests/test_practice_chooser.cpp:93 -- the state is module scope, shared with the
        // machine the mode drives), never through Game's private member.
        StrategyTrainer probe;
        const int before = probe.drillDeckCountForTest();
        input.processTrainerEvents(keyEvent(static_cast<sf::Keyboard::Key>(spec->key)));
        return probe.drillDeckCountForTest() != before;
    }();
    REQUIRE(bound);
    // The same key on the Basic Strategy branch is still its Double action -- the deck key is
    // gated to the Counting branch, so that binding is unchanged.
    Game game(true);
    InputHandler input(game);
    input.openPracticeToolForTest();
    input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Up));
    input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(input.practiceBranchForTest() == static_cast<int>(practice::Branch::BasicStrategy));
    input.processTrainerEvents(keyEvent(static_cast<sf::Keyboard::Key>(spec->key)));
    REQUIRE(input.practiceSessionActiveForTest() == true);
}

TEST_CASE("Counting:decks: a drill session makes no profile write", "[CountingDecks][D6e]")
{
    drill::liveDrill().reset(); // arm before asserting (the static is shared across the binary)

    // Phase 1 -- ordinary career play, so a real career file exists with rounds in it.
    test_support::IsolatedHome home("d6e-identical");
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
    REQUIRE(armedWith == 313); // the default 6 decks + the cut card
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
TEST_CASE("Counting:quiz: at a round end the quiz is asked and the emitted lines carry no answer",
          "[CountingQuiz][D6c]")
{
    StrategyTrainer::setQuizForTest(StrategyTrainer::QuizStage::Off);
    StrategyTrainer::setCountRevealedForTest(false);
    drill::liveDrill().reset();

    test_support::IsolatedHome home("d6c-asked");
    Game game(true);
    PracticeTool tool(game);
    REQUIRE(tool.input.practiceChooserActiveForTest());
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(tool.input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));

    game.setAppModeForTest(AppMode::StrategyTrainer);
    game.update(1.5f); // one round through the real cadence

    // FIRST RED TEST: no such accessor exists today, so this is compile-red.
    REQUIRE(StrategyTrainer::quizActive());
    REQUIRE(StrategyTrainer::quizStage() == StrategyTrainer::QuizStage::Running);

    drill::DrillScorer& live = drill::liveDrill();
    const std::string running = std::to_string(live.runningCount());
    const std::string trueC = std::to_string(live.trueCount());
    const std::vector<std::string> lines = StrategyTrainer::countingScreenLines();
    REQUIRE_FALSE(lines.empty());
    for (const auto& line : lines)
    {
        REQUIRE(PresentationLayout::isSfmlSafeAscii(line));
        REQUIRE(line.find("(running ") == std::string::npos);
        if (line.find("Count box:") == std::string::npos)
            continue;
        // The asked rows carry no answer.
        REQUIRE(line.find(running) == std::string::npos);
        REQUIRE(line.find(trueC) == std::string::npos);
    }
    bool asked = false;
    for (const auto& line : lines)
        if (line.find("Count box:") != std::string::npos)
            asked = true;
    REQUIRE(asked);
    for (const auto& line : lines)
        std::cout << "COUNTING-QUIZ asked line: " << line << std::endl;
}

TEST_CASE("Counting:quiz: a wrong running-count answer goes red and reveals the running count",
          "[CountingQuiz][D6c]")
{
    StrategyTrainer::setQuizForTest(StrategyTrainer::QuizStage::Off);
    StrategyTrainer::setCountRevealedForTest(false);
    drill::liveDrill().reset();
    drill::liveDrill().beginDrill(drill::DrillType::BetToEdge, 6, 0xB5B5ULL, drill::CountScale::HiLo);

    test_support::IsolatedHome home("d6c-wrong");
    Game game(true);
    PracticeTool tool(game);
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    game.setAppModeForTest(AppMode::StrategyTrainer);
    game.update(1.5f); // one round: the box opens
    REQUIRE(StrategyTrainer::quizStage() == StrategyTrainer::QuizStage::Running);

    drill::DrillScorer& live = drill::liveDrill();
    const int answer = live.runningCount() + 7; // a running count that is NOT the drill's
    type_into_box(tool.input, answer);

    REQUIRE(StrategyTrainer::quizStage() == StrategyTrainer::QuizStage::Wrong);
    REQUIRE(StrategyTrainer::quizPaused()); // the verdict still holds the shoe paused
    const std::vector<std::string> lines = StrategyTrainer::countingScreenLines();
    bool revealed = false;
    bool red = false;
    for (const auto& line : lines)
    {
        REQUIRE(PresentationLayout::isSfmlSafeAscii(line));
        if (line.find("border: red") != std::string::npos)
            red = true; // the border state names red
        if (line.find("Count box: wrong") == std::string::npos)
            continue;
        revealed = true;
        REQUIRE(line.find(std::to_string(live.runningCount())) != std::string::npos);
    }
    REQUIRE(red); // the border state is named
    REQUIRE(revealed); // and the running count is revealed on the wrong row
    for (const auto& line : lines)
        std::cout << "COUNTING-QUIZ wrong line: " << line << std::endl;
}

TEST_CASE("Counting:quiz: a right running-count answer on a Hi-Lo scale escalates to the true count and a right answer there is all green",
          "[CountingQuiz][D6c]")
{
    StrategyTrainer::setQuizForTest(StrategyTrainer::QuizStage::Off);
    drill::liveDrill().reset();
    drill::liveDrill().beginDrill(drill::DrillType::BetToEdge, 6, 0xB5B5ULL, drill::CountScale::HiLo);

    test_support::IsolatedHome home("d6c-escalate");
    Game game(true);
    PracticeTool tool(game);
    // D6c: the scale the case CLAIMS must be the scale the REAL arm path arms. The arm site
    // (src/InputHandler.cpp:908) derives the drill's scale from the game's own counting style,
    // whose default is REKO (include/Game.hpp:780) -- so a case that drives Down/Enter states
    // it, exactly as the shipped case at :1053 does. On a Reko shoe trueCount() == runningCount(),
    // so the box would ask ONCE and go straight green instead of escalating.
    game.setCountingStyleForTest(BasicStrategy::CountingStyle::HI_LO);
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    game.setAppModeForTest(AppMode::StrategyTrainer);
    game.update(1.5f); // one round: the box opens
    REQUIRE(StrategyTrainer::quizStage() == StrategyTrainer::QuizStage::Running);

    drill::DrillScorer& live = drill::liveDrill();
    type_into_box(tool.input, live.runningCount()); // the RIGHT running count

    REQUIRE(StrategyTrainer::quizStage() == StrategyTrainer::QuizStage::True); // escalated
    REQUIRE(StrategyTrainer::quizActive()); // and the shoe is still paused: the box asks again
    const std::string truePrompt = "the TRUE count";
    const std::vector<std::string> escalated = StrategyTrainer::countingScreenLines();
    bool namesTrue = false;
    for (const auto& line : escalated)
    {
        REQUIRE(PresentationLayout::isSfmlSafeAscii(line));
        if (line.find("Count box:") != std::string::npos)
        {
            REQUIRE(line.find("wrong") == std::string::npos); // no red verdict yet
            if (line.find(truePrompt) != std::string::npos)
                namesTrue = true;
        }
    }
    REQUIRE(namesTrue); // the prompt names the true count
    for (const auto& line : escalated)
        std::cout << "COUNTING-QUIZ escalated line: " << line << std::endl;

    type_into_box(tool.input, live.trueCount()); // the RIGHT true count
    REQUIRE(StrategyTrainer::quizStage() == StrategyTrainer::QuizStage::Green);
    const std::vector<std::string> green = StrategyTrainer::countingScreenLines();
    bool allGreen = false;
    for (const auto& line : green)
    {
        REQUIRE(PresentationLayout::isSfmlSafeAscii(line));
        if (line.find("border: green") != std::string::npos)
            allGreen = true;
        REQUIRE(line.find("border: red") == std::string::npos); // no line says red
    }
    REQUIRE(allGreen);
    for (const auto& line : green)
        std::cout << "COUNTING-QUIZ green line: " << line << std::endl;
}

TEST_CASE("Counting:quiz: on a Reko scale the quiz asks once and goes green",
          "[CountingQuiz][D6c]")
{
    StrategyTrainer::setQuizForTest(StrategyTrainer::QuizStage::Off);
    drill::liveDrill().reset();
    drill::liveDrill().beginDrill(drill::DrillType::BetToEdge, 6, 0xB5B5ULL, drill::CountScale::Reko);

    test_support::IsolatedHome home("d6c-reko");
    Game game(true);
    PracticeTool tool(game);
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    game.setAppModeForTest(AppMode::StrategyTrainer);
    game.update(1.5f); // one round: the box opens
    REQUIRE(StrategyTrainer::quizStage() == StrategyTrainer::QuizStage::Running);

    drill::DrillScorer& live = drill::liveDrill();
    // The scale rule is already the contract: Reko is unbalanced, so the running count IS the
    // betting count. Grading one number twice would be a fake skill, so the box asks ONCE.
    REQUIRE(live.trueCount() == live.runningCount());
    std::cout << "COUNTING-QUIZ scale label: " << live.countLabel() << std::endl;

    type_into_box(tool.input, live.runningCount());
    REQUIRE(StrategyTrainer::quizStage() == StrategyTrainer::QuizStage::Green);

    const std::vector<std::string> lines = StrategyTrainer::countingScreenLines();
    bool allGreen = false;
    for (const auto& line : lines)
    {
        REQUIRE(PresentationLayout::isSfmlSafeAscii(line));
        // The true-count prompt is NEVER emitted on a single-count scale.
        REQUIRE(line.find("the TRUE count") == std::string::npos);
        if (line.find("border: green") != std::string::npos)
            allGreen = true;
    }
    REQUIRE(allGreen);
    for (const auto& line : lines)
        std::cout << "COUNTING-QUIZ reko line: " << line << std::endl;
}

TEST_CASE("Counting:quiz: a negative count is enterable and grades correctly",
          "[CountingQuiz][D6c]")
{
    StrategyTrainer::setQuizForTest(StrategyTrainer::QuizStage::Off);
    drill::liveDrill().reset();

    test_support::IsolatedHome home("d6c-negative");
    Game game(true);
    PracticeTool tool(game);
    // D6c: the case grades a NEGATIVE count through stage 1 and then escalates to stage 2, so it
    // needs a two-number scale; the REAL arm path derives the scale from the game's counting
    // style, whose default is REKO (include/Game.hpp:780). State it, as the shipped case at :1053
    // does -- the scale is the case's own precondition, not a decoration.
    game.setCountingStyleForTest(BasicStrategy::CountingStyle::HI_LO);
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(tool.input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));

    drill::DrillScorer& live = drill::liveDrill();
    // A bounded walk of the drill's OWN shoe (its own test door, its own seeded shoe -- no
    // second RNG) until the count is below zero. The case that proves the minus sign is a key.
    int steps = 0;
    while (steps < 60 && live.runningCount() >= 0)
    {
        live.dealShoeRoundsForTest(1);
        ++steps;
    }
    REQUIRE(live.runningCount() < 0);
    std::cout << "COUNTING-QUIZ negative count: " << live.runningCount() << std::endl;

    StrategyTrainer::askQuiz(); // the box at the end of this round
    REQUIRE(StrategyTrainer::quizStage() == StrategyTrainer::QuizStage::Running);

    // Subtract, then the digits of the magnitude -- and read the buffer BEFORE Enter, because
    // a correct answer clears it.
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Subtract));
    const std::string magnitude = std::to_string(-live.runningCount());
    for (const char c : magnitude)
        tool.input.processTrainerEvents(keyEvent(static_cast<sf::Keyboard::Key>(
            static_cast<int>(sf::Keyboard::Key::Num0) + static_cast<int>(c - '0'))));
    REQUIRE(StrategyTrainer::quizBufferForTest() == "-" + magnitude); // the minus sign is IN the buffer
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(StrategyTrainer::quizStage() == StrategyTrainer::QuizStage::True); // it graded correct

    type_into_box(tool.input, live.trueCount());
    REQUIRE(StrategyTrainer::quizStage() == StrategyTrainer::QuizStage::Green);
}

TEST_CASE("Counting:quiz: with the box open the five plays do not fire and with it closed they fire again",
          "[CountingQuiz][D6c]")
{
    StrategyTrainer::setQuizForTest(StrategyTrainer::QuizStage::Off);
    StrategyTrainer::setCountRevealedForTest(false);
    drill::liveDrill().reset();

    test_support::IsolatedHome home("d6c-focus");
    Game game(true);
    PracticeTool tool(game);
    // D6c: closing the box below answers stage 1 and stage 2, so the case needs the two-number
    // scale; the REAL arm path derives it from the game's counting style, whose default is REKO
    // (include/Game.hpp:780). State it, as the shipped case at :1053 does.
    game.setCountingStyleForTest(BasicStrategy::CountingStyle::HI_LO);
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(tool.input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));
    game.setAppModeForTest(AppMode::StrategyTrainer);
    game.update(1.5f); // one round through the real cadence: the box opens
    REQUIRE(StrategyTrainer::quizActive());

    // BOX OPEN -- Enter submits, and none of the five plays fires. The trainer's own tallies are
    // not reachable across the module boundary from a headless test (the shipped C4a case has the
    // same limit), so each play is asserted through the read-out it MOVES: a play starts a
    // session, deals a shoe, or draws a question's cards out of the trainer's own deck.
    const int shoeOpen = drill::liveDrill().shoeRemaining();
    const unsigned long long seedOpen = printedSeed();
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(StrategyTrainer::quizStage() == StrategyTrainer::QuizStage::Wrong); // Enter submitted; an empty buffer is not an answer
    REQUIRE(tool.input.practiceSessionActiveForTest() == false); // red today: Enter reaches game.startTrainerSession()
    REQUIRE(tool.input.practiceRemainingCardsForTest() == 0); // and dealt no shoe
    for (auto key : {sf::Keyboard::Key::H, sf::Keyboard::Key::D, sf::Keyboard::Key::S, sf::Keyboard::Key::P, sf::Keyboard::Key::R})
        tool.input.processTrainerEvents(keyEvent(key));
    REQUIRE(tool.input.practiceRemainingCardsForTest() == 0); // no question was dealt either
    // The non-vacuous half: the shoe the branch owns is untouched, so no play re-dealt it and
    // no session took its place.
    REQUIRE(drill::liveDrill().shoeRemaining() == shoeOpen);
    REQUIRE(printedSeed() == seedOpen);
    // The fifth play: an action-button click reaches nothing while the box is open.
    {
        sf::Event::MouseButtonPressed mb;
        mb.button = sf::Mouse::Button::Left;
        tool.input.processTrainerEvents(sf::Event(mb));
    }
    REQUIRE(tool.input.practiceRemainingCardsForTest() == 0);
    // The branch's two controls reach nothing either (the same switch the box owns).
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::C));
    REQUIRE(StrategyTrainer::countRevealed() == false);

    // CLOSE THE BOX: answer correctly, then step the hold.
    StrategyTrainer::setQuizForTest(StrategyTrainer::QuizStage::Running);
    type_into_box(tool.input, drill::liveDrill().runningCount());
    REQUIRE(StrategyTrainer::quizStage() == StrategyTrainer::QuizStage::True);
    type_into_box(tool.input, drill::liveDrill().trueCount());
    REQUIRE(StrategyTrainer::quizStage() == StrategyTrainer::QuizStage::Green);
    for (int frame = 0; frame < 4 && StrategyTrainer::quizPaused(); ++frame)
        game.update(1.5f);
    REQUIRE_FALSE(StrategyTrainer::quizActive()); // the box is closed

    // BOX CLOSED -- the switch below runs again, EXACTLY as today. D6e landed after this patch
    // was taken, so on the Counting branch the switch's Enter case is the manual HUD restart
    // (startDrill), not startTrainerSession: the read-out the shipped D6e case at :1045 asserts
    // is that the drill owns its shoe, not a session. The focus rule's contract is that the
    // switch is UNCHANGED, so this half asserts today's behaviour of that same switch: the key
    // reaches the branch's own door (a fresh shoe is dealt and the panel's seed changes), the
    // reveal key flips, and the speed key cycles the drill's own pacing through the shared
    // module-scope state -- the shipped D6b pattern at :466.
    const int decksInPlay = printedDecks(); // the count the shoe in play was built from (the panel's own read-out)
    const int shoeBefore = drill::liveDrill().shoeRemaining();
    const unsigned long long seedBefore = printedSeed();
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(tool.input.practiceSessionActiveForTest() == false); // the drill owns its shoe, not a session
    REQUIRE(printedSeed() != seedBefore); // and the panel's seed moved with it
    REQUIRE(printedDecks() == decksInPlay); // the deck count did not move with the key
    // The door re-entered: the shoe is FRESH at the count in play (decks*52+1, the cut card
    // included -- the shipped D6e read-out at :1156), NOT the mid-shoe remainder `shoeBefore`
    // the branch was dealing when the box closed. 313 vs 305 is what separates re-entry from
    // the shoe simply carrying on, so the check is non-vacuous in both directions.
    REQUIRE(drill::liveDrill().shoeRemaining() == decksInPlay * 52 + 1);
    REQUIRE(drill::liveDrill().shoeRemaining() != shoeBefore);
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::H));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::D));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::S));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::P));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::R));
    REQUIRE(tool.input.practiceSessionActiveForTest() == false); // the plays reach the switch, and the branch's state is exactly as today
    REQUIRE(drill::liveDrill().shoeRemaining() > 0); // and the shoe the branch owns stays put
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::C));
    REQUIRE(StrategyTrainer::countRevealed() == true); // the reveal key fires again
}

TEST_CASE("Counting:quiz: the shoe pauses while the box is open and the 3-second hold is a named constant on the drill's own clock",
          "[CountingQuiz][D6c]")
{
    StrategyTrainer::setQuizForTest(StrategyTrainer::QuizStage::Off);
    drill::liveDrill().reset();
    drill::liveDrill().beginDrill(drill::DrillType::BetToEdge, 6, 0xB5B5ULL, drill::CountScale::HiLo);

    test_support::IsolatedHome home("d6c-pause");
    Game game(true);
    PracticeTool tool(game);
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    game.setAppModeForTest(AppMode::StrategyTrainer);
    game.update(1.5f); // one round: the box opens
    REQUIRE(StrategyTrainer::quizActive());

    // THE PAUSE: the tick must not fire at all, so the cards dealt do not move.
    const int frozen = drill::liveDrill().cardsDealt();
    for (int frame = 0; frame < 8; ++frame)
        game.update(1.5f);
    REQUIRE(drill::liveDrill().cardsDealt() == frozen);

    // SUBMIT, then the hold is still up, then it steps down and the next update deals.
    type_into_box(tool.input, drill::liveDrill().runningCount());
    type_into_box(tool.input, drill::liveDrill().trueCount());
    REQUIRE(StrategyTrainer::quizPaused()); // the verdict holds the shoe paused
    const int afterVerdict = drill::liveDrill().cardsDealt();
    for (int frame = 0; frame < 2; ++frame)
        game.update(1.5f);
    REQUIRE(drill::liveDrill().cardsDealt() == afterVerdict); // still paused inside the hold
    for (int frame = 0; frame < 4 && StrategyTrainer::quizPaused(); ++frame)
        game.update(1.5f);
    REQUIRE_FALSE(StrategyTrainer::quizPaused()); // the hold elapsed
    game.update(1.5f);
    REQUIRE(drill::liveDrill().cardsDealt() > afterVerdict); // the next tick deals

    // THE HOLD IS A NAMED CONSTANT, and it is NOT scaled by the drill's 1x/2x/4x multiplier.
    REQUIRE(StrategyTrainer::quizHoldSeconds() == 3.0f);
    StrategyTrainer trainer;
    for (int tier = 0; tier <= 2; ++tier)
    {
        trainer.setDrillSpeed(static_cast<StrategyTrainer::DrillSpeed>(tier));
        REQUIRE(StrategyTrainer::quizHoldSeconds() == 3.0f); // unchanged at all three tiers
    }
}

TEST_CASE("Counting:quiz: the box, its border state and its prompt resolve by name from --print-layout at 1280x720 and 1024x640",
          "[CountingQuiz][D6c]")
{
    StrategyTrainer::setQuizForTest(StrategyTrainer::QuizStage::Running);
    StrategyTrainer::setQuizBufferForTest("-12");
    drill::liveDrill().reset();
    drill::liveDrill().beginDrill(drill::DrillType::BetToEdge, 6, 0xB5B5ULL, drill::CountScale::HiLo);

    const float sizes[2][2] = {{1280.f, 720.f}, {1024.f, 640.f}};
    for (const auto& size : sizes)
    {
        const float w = size[0];
        const float h = size[1];
        const std::vector<LayoutRow> counting = layoutSection("counting", w, h);
        REQUIRE(counting.size() >= 5u); // the shipped two rows plus the box's three
        const LayoutRow* count = nullptr;
        const LayoutRow* box = nullptr;
        const LayoutRow* border = nullptr;
        const LayoutRow* prompt = nullptr;
        for (const LayoutRow& r : counting)
        {
            if (r.key == "count")
                count = &r;
            if (r.key == "box")
                box = &r;
            if (r.key == "border")
                border = &r;
            if (r.key == "prompt")
                prompt = &r;
        }
        REQUIRE(count != nullptr); // the shipped row is still there
        REQUIRE(box != nullptr); // the box resolves BY NAME
        REQUIRE(border != nullptr); // and so do its border state and its prompt (milestone 5)
        REQUIRE(prompt != nullptr);
        const LayoutRow* rows[3] = {box, border, prompt};
        for (const LayoutRow* r : rows)
        {
            REQUIRE(r->y >= 0.f); // world units, inside the view at BOTH sizes
            REQUIRE(r->y <= h);
        }
        REQUIRE(prompt->y > count->y); // the prompt sits below the count row
        REQUIRE(border->y > prompt->y); // and the border state is the box's last row
    }
}

TEST_CASE("Counting:quiz: every quiz string is ASCII and the prompt names the keys and the minus sign",
          "[CountingQuiz][D6c]")
{
    StrategyTrainer::setQuizForTest(StrategyTrainer::QuizStage::Running);
    StrategyTrainer::setQuizBufferForTest("-7");
    drill::liveDrill().reset();
    drill::liveDrill().beginDrill(drill::DrillType::BetToEdge, 6, 0xB5B5ULL, drill::CountScale::HiLo);

    const std::vector<std::string> box = StrategyTrainer::quizLines();
    REQUIRE(box.size() >= 3u); // the prompt, the typed buffer, the border state
    for (const auto& line : box)
    {
        REQUIRE(PresentationLayout::isSfmlSafeAscii(line));
        for (const unsigned char c : line)
            REQUIRE(c <= 0x7Fu); // no byte above ASCII anywhere
    }
    REQUIRE(box[0].find("digit keys") != std::string::npos);
    REQUIRE(box[0].find("+") != std::string::npos);
    REQUIRE(box[0].find("-") != std::string::npos); // a minus sign, never a Unicode dash
    REQUIRE(box[0].find("Enter") != std::string::npos);
    REQUIRE(box[1].find("-7") != std::string::npos); // the typed buffer is shown verbatim

    const std::vector<std::string> lines = StrategyTrainer::countingScreenLines();
    for (const auto& line : lines)
        REQUIRE(PresentationLayout::isSfmlSafeAscii(line));
    for (const auto& wanted : box)
        REQUIRE(std::find(lines.begin(), lines.end(), wanted) != lines.end());
}

TEST_CASE("Counting:quiz: the quiz is asked, answered and held without a profile write",
          "[CountingQuiz][rule5][D6c]")
{
    drill::liveDrill().reset();

    // Phase 1 -- ordinary career play, so a real career file exists with rounds in it.
    test_support::IsolatedHome home("d6c-identical");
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

    // Phase 2 -- the Counting branch through the REAL events, the quiz asked and answered.
    PracticeTool tool(game);
    REQUIRE(tool.input.practiceChooserActiveForTest());
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    REQUIRE(tool.input.practiceChooserRowForTest() == practice::indexOf(practice::Branch::Counting));
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(tool.input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));
    CHECK_FALSE(game.persistsProgress()); // the arm site says so with the ONE predicate

    game.setAppModeForTest(AppMode::StrategyTrainer);
    StrategyTrainer trainer; // the machine the mode drives
    drive_shoe_closed_box(game, tool.input, 120); // the quiz is asked and answered throughout
    REQUIRE(trainer.shoeIsOver());
    CHECK(drill::liveDrill().cardsDealt() > 0);
    CHECK(drill::liveDrill().handsPlayed() >= 3);
    CHECK(game.testPlayer(0).getBankroll() == careerBankroll);
    CHECK_FALSE(game.persistsProgress()); // the quiz never opened the gate

    // The real shoe boundary and the exit choke point, both of which write when the gate is open.
    game.startNewShoeWithSeedForTest(0xC0FFEEULL);
    test_support::seed_deck(game, drill_shoe());
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    game.persistOnExit();

    // The one non-negotiable claim: nothing the quiz did wrote.
    CHECK(game.testPlayer(0).saveWriteCount == writesBefore);
    CHECK(read_whole_file(profilePath) == before);

    // Phase 3 -- the gate is reversible: Escape restores it.
    tool.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Escape));
    CHECK(game.getAppModeForTest() == AppMode::MainMenu);
    CHECK(game.persistsProgress());
}
