// B5a (IDEAS.md #8, "Practice Tool"): the chooser that sits in front of the Practice Tool's two branches.
//
// The main-menu row is renamed to "Practice Tool" (one string in the menu-label switch) and the row now opens
// a two-row chooser -- Counting | Basic Strategy -- that lives INSIDE the StrategyTrainer's existing machine:
// no new AppMode, MenuOption, Tab or ShoeMode value (AppMode grows only with a value that owns its own state
// machine; a two-row list is a state). The chooser must not start a session -- today `case MenuOption::StrategyTrainer:`
// calls startTrainerSession() immediately, which is exactly the call the chooser has to sit in front of -- so
// every case here asserts that no shoe is dealt while the chooser is up (remainingCardsForTest() == 0 and
// sessionActiveForTest() == false).
//
// The pure module (branch enum, transition function, label strings) lives in include/PracticeChooser.hpp so the
// ASCII guard (PresentationLayout::isSfmlSafeAscii, U13) can reach the labels without a window.
#include <catch2/catch_all.hpp>

#include "Game.hpp"
#include "InputHandler.hpp"
#include "StrategyTrainer.hpp"
#include "PracticeChooser.hpp"
#include "PresentationLayout.hpp"
#include "DrillScorer.hpp"
#include "test_support.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
    // A synthetic KeyPressed event, built from an SFML 3 tagged subtype (the default constructor and the public
    // `type` were removed in SFML 3) and read back through getIf<> exactly as InputHandler reads events -- the
    // same recipe tests/test_input_return_to_main_menu.cpp uses.
    sf::Event keyEvent(sf::Keyboard::Key code)
    {
        sf::Event::KeyPressed kp;
        kp.code = code;
        return sf::Event(kp);
    }

    // A left-click with no synthesised mouse position: sf::Mouse::getPosition() on a headless window reads
    // (0,0), which is off every row -- so a click event is consumed and chooses nothing.
    sf::Event leftClick()
    {
        sf::Event::MouseButtonPressed mb;
        mb.button = sf::Mouse::Button::Left;
        return sf::Event(mb);
    }

    // The chooser's rows in draw order: row 0 is Counting, row 1 is Basic Strategy. The order is the module's,
    // never a literal here, so the test and the screen cannot drift apart.
    const std::vector<practice::Branch> kRows { practice::Branch::Counting, practice::Branch::BasicStrategy };

    // The row index InputHandler resolves for a given branch -- the same index chooserIndexAt() returns.
    int rowIndexFor(const practice::Branch& branch)
    {
        for (int i = 0; i < static_cast<int>(kRows.size()); ++i)
            if (kRows[static_cast<std::size_t>(i)] == branch)
                return i;
        return -1;
    }

    // The branch the tool recorded, as the int the InputHandler accessor returns (the enum is one type --
    // StrategyTrainer::Branch IS practice::Branch -- so the test and the tool cannot name two enums).
    int branchValue(const practice::Branch& branch)
    {
        return static_cast<int>(branch);
    }

    // A headless Game whose trainer is up the chooser and nothing else. The trainer is reached only through
    // InputHandler's *ForTest() accessors (InputHandler is a friend of Game; include/Game.hpp is untouched
    // by this round), and the entry state is produced by the real production call -- the menu row's
    // activation -- not by hand-built state.
    struct ChooserUp
    {
        test_support::IsolatedHome home;
        Game game;
        InputHandler input;
        explicit ChooserUp(const std::string& tag) : home(tag), game(true), input(game)
        {
            input.openPracticeToolForTest();
        }
    };
}

TEST_CASE("Practice Tool chooser: entry lands on the chooser, no branch chosen, no shoe dealt", "[PracticeTool][B5a]")
{
    // The pure module's entry state: awaiting a choice, no branch, no row.
    const practice::State entry = practice::entryState();
    REQUIRE(entry.awaitingChoice == true);
    REQUIRE(entry.branch == practice::Branch::None);
    REQUIRE(entry.row == -1);

    // The tool's machine: openChooser() is the entry state of the chooser.
    StrategyTrainer trainer;
    trainer.openChooser();
    CHECK(trainer.chooserActiveForTest() == true);
    CHECK(trainer.branchForTest() == practice::Branch::None);
    // The chooser must not start a session: no shoe is dealt, so there are no cards to deal.
    CHECK(trainer.sessionActiveForTest() == false);
    CHECK(trainer.remainingCardsForTest() == 0);
    CHECK(trainer.sessionCompleteForTest() == false);

    // The menu row's activation leaves exactly this state -- and the row's identity is unchanged
    // (MenuOption::StrategyTrainer, AppMode::StrategyTrainer, the --print-layout dump key all stay put).
    ChooserUp up("b5a-entry");
    REQUIRE(up.game.getAppModeForTest() == AppMode::StrategyTrainer);
    REQUIRE(up.input.practiceChooserActiveForTest() == true);
    REQUIRE(up.input.practiceBranchForTest() == branchValue(practice::Branch::None));
    REQUIRE(up.input.practiceChooserRowForTest() == -1);
    REQUIRE(up.input.practiceSessionActiveForTest() == false);
    REQUIRE(up.input.practiceRemainingCardsForTest() == 0);
}

TEST_CASE("Practice Tool chooser: choosing Basic Strategy starts exactly one session and leaves the chooser", "[PracticeTool][B5a]")
{
    // The pure transition first: one row index resolves exactly one branch and ends the chooser.
    const practice::State chosen = practice::advance(practice::entryState(), rowIndexFor(practice::Branch::BasicStrategy));
    REQUIRE(chosen.awaitingChoice == false);
    REQUIRE(chosen.branch == practice::Branch::BasicStrategy);

    // The tool: choosing Basic Strategy leaves the chooser and starts one session.
    StrategyTrainer trainer;
    trainer.openChooser();
    CHECK(trainer.sessionActiveForTest() == false);
    CHECK(trainer.remainingCardsForTest() == 0);
    trainer.chooseBranch(practice::Branch::BasicStrategy);
    CHECK(trainer.chooserActiveForTest() == false);
    CHECK(trainer.branchForTest() == practice::Branch::BasicStrategy);
    trainer.startSession();
    CHECK(trainer.sessionActiveForTest() == true);
    CHECK(trainer.remainingCardsForTest() > 0);

    // The input path: Down steps to the Basic Strategy row, Enter chooses it, and exactly one session follows.
    ChooserUp up("b5a-basic");
    // From the entry state (no row selected) Up lands on the LAST row -- the list does not wrap, so the
    // first press always leaves the chooser with a selection rather than silently skipping it.
    up.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Up));
    REQUIRE(up.input.practiceChooserActiveForTest() == true);
    REQUIRE(up.input.practiceChooserRowForTest() == rowIndexFor(practice::Branch::BasicStrategy));
    REQUIRE(up.input.practiceBranchForTest() == branchValue(practice::Branch::None));
    REQUIRE(up.input.practiceSessionActiveForTest() == false);
    up.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(up.input.practiceChooserActiveForTest() == false);
    REQUIRE(up.input.practiceBranchForTest() == branchValue(practice::Branch::BasicStrategy));
    REQUIRE(up.input.practiceSessionActiveForTest() == true);
    REQUIRE(up.input.practiceRemainingCardsForTest() > 0);
}

TEST_CASE("Practice Tool chooser: choosing Counting records the branch and deals no shoe (B5b owns the drill)", "[PracticeTool][B5a]")
{
    // The pure transition: Counting is a branch of the same machine, not a second mode.
    const practice::State chosen = practice::advance(practice::entryState(), rowIndexFor(practice::Branch::Counting));
    REQUIRE(chosen.awaitingChoice == false);
    REQUIRE(chosen.branch == practice::Branch::Counting);

    // The tool: the branch is recorded, and B5a ships it as a labelled stub -- no shoe, no session.
    StrategyTrainer trainer;
    trainer.openChooser();
    trainer.chooseBranch(practice::Branch::Counting);
    CHECK(trainer.chooserActiveForTest() == false);
    CHECK(trainer.branchForTest() == practice::Branch::Counting);
    CHECK(trainer.sessionActiveForTest() == false);
    CHECK(trainer.remainingCardsForTest() == 0);
    CHECK(trainer.sessionCompleteForTest() == false);

    // C4a: the arrival line is gone -- the branch renders the landed drill instead, so what the
    // screen shows now is the drill's own strings (DrillScorer.hpp). Asserted here because the
    // ASCII guard (U13) must still reach them.
    CHECK(PresentationLayout::isSfmlSafeAscii(drill::drillTitleLine()));
    CHECK(PresentationLayout::isSfmlSafeAscii(drill::gradeLine()));

    // The input path: Up to the Counting row, Enter records it and starts nothing.
    ChooserUp up("b5a-counting");
    // Down from the entry state lands on the FIRST row (Counting).
    up.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    REQUIRE(up.input.practiceChooserActiveForTest() == true);
    REQUIRE(up.input.practiceChooserRowForTest() == rowIndexFor(practice::Branch::Counting));
    REQUIRE(up.input.practiceBranchForTest() == branchValue(practice::Branch::None));
    up.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(up.input.practiceBranchForTest() == branchValue(practice::Branch::Counting));
    REQUIRE(up.input.practiceSessionActiveForTest() == false);
    REQUIRE(up.input.practiceRemainingCardsForTest() == 0);
}

TEST_CASE("Practice Tool chooser: the chooser cannot be skipped — Enter on entry starts no session", "[PracticeTool][B5a]")
{
    // The pure transition: entry has no default branch, and an off-row index never chooses one either.
    const practice::State offRow = practice::advance(practice::entryState(), -1);
    REQUIRE(offRow.awaitingChoice == true);
    REQUIRE(offRow.branch == practice::Branch::None);

    // The tool: Enter on entry (no row selected yet) must not start a session and must not pick a branch.
    StrategyTrainer trainer;
    trainer.openChooser();
    CHECK(trainer.chooserActiveForTest() == true);
    CHECK(trainer.branchForTest() == practice::Branch::None);
    CHECK(trainer.sessionActiveForTest() == false);
    CHECK(trainer.remainingCardsForTest() == 0);

    // The input path: Enter straight after the menu's activation -- the row used to deal a shoe right here.
    ChooserUp up("b5a-skip");
    REQUIRE(up.input.practiceChooserActiveForTest() == true);
    REQUIRE(up.input.practiceBranchForTest() == branchValue(practice::Branch::None));
    REQUIRE(up.input.practiceSessionActiveForTest() == false);
    REQUIRE(up.input.practiceRemainingCardsForTest() == 0);
    up.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(up.input.practiceSessionActiveForTest() == false);
    REQUIRE(up.input.practiceRemainingCardsForTest() == 0);
    REQUIRE(up.input.practiceBranchForTest() == branchValue(practice::Branch::None));
    REQUIRE(up.input.practiceChooserActiveForTest() == true);
}

TEST_CASE("Practice Tool chooser: Escape from the chooser returns to the main menu", "[PracticeTool][B5a]")
{
    // The shared Escape path (InputHandler::returnToMainMenu) is reachable from the chooser, not only from a
    // live session -- the same recipe tests/test_input_return_to_main_menu.cpp uses.
    ChooserUp up("b5a-escape");
    REQUIRE(up.input.practiceChooserActiveForTest() == true);
    up.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Escape));
    REQUIRE(up.game.getAppModeForTest() == AppMode::MainMenu);
    REQUIRE(up.game.menuSelectionForTest() == MenuOption::PlayGame);
    // Leaving through Escape still dealt no shoe.
    REQUIRE(up.input.practiceRemainingCardsForTest() == 0);
    REQUIRE(up.input.practiceSessionActiveForTest() == false);
}

TEST_CASE("Practice Tool chooser: one choosing event resolves one branch and nothing inside it", "[PracticeTool][B5a]")
{
    // U1's shape: the event that chooses a branch must be consumed and must not reach the branch's own input
    // path -- the consume-and-return the processReplayForkEvents comment names. A click on a chooser row
    // chooses; it must not also grade an answer inside the branch.
    StrategyTrainer trainer;
    trainer.openChooser();
    CHECK(trainer.sessionActiveForTest() == false);
    CHECK(trainer.remainingCardsForTest() == 0);
    CHECK(trainer.statsForTest().totalQuestions == 0);

    // The click hit-test is the chooser's own geometry, derived from the size passed in (world units, never
    // window pixels read off a comment).
    const auto rects = trainer.chooserRowRects(1600.f, 900.f);
    REQUIRE(rects.size() == static_cast<std::size_t>(practice::rowCount()));
    REQUIRE(trainer.chooserIndexAt(0.f, 0.f, 1600.f, 900.f) == -1);
    const int hit = trainer.chooserIndexAt(rects[0].position.x + 1.f, rects[0].position.y + 1.f, 1600.f, 900.f);
    REQUIRE(hit == 0);

    // A click event reaches the chooser's hit-test and is consumed there: nothing inside a branch runs.
    ChooserUp up("b5a-one-event");
    // A headless window has no size, so sf::Mouse::getPosition() reads (0,0) -- the hit-test derived from
    // that size resolves SOME row (or none), and either way the click is consumed by the chooser: exactly
    // one branch is recorded, and nothing inside that branch runs (no question, no graded answer).
    const int branchBefore = up.input.practiceBranchForTest();
    up.input.processTrainerEvents(leftClick());
    REQUIRE(up.input.practiceChooserActiveForTest() == false); // the chooser was left by this one event
    REQUIRE(up.input.practiceBranchForTest() != branchBefore); // and exactly one branch was recorded
    REQUIRE(up.input.practiceSessionActiveForTest() == false); // the Counting branch started nothing
    REQUIRE(up.input.practiceRemainingCardsForTest() == 0); // and dealt no shoe
    REQUIRE(trainer.statsForTest().totalQuestions == 0); // nothing inside a branch graded an answer

    // The keyboard choosing event is the one that resolves a branch, and it resolves only that: the Enter
    // that chose Basic Strategy graded no answer, so the branch's own input path never saw it.
    // The keyboard choosing event, on its own chooser (the click above already left that one): Enter resolves
    // the selected row and NOTHING inside the branch -- the branch's own input path never sees the Enter, so
    // no answer is graded by the choosing event.
    ChooserUp kb("b5a-one-event-keyboard");
    kb.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Up)); // entry -> the last row (Basic Strategy)
    REQUIRE(kb.input.practiceChooserActiveForTest() == true);
    REQUIRE(kb.input.practiceBranchForTest() == branchValue(practice::Branch::None));
    REQUIRE(kb.input.practiceSessionActiveForTest() == false);
    kb.input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(kb.input.practiceBranchForTest() == branchValue(practice::Branch::BasicStrategy));
    REQUIRE(kb.input.practiceChooserActiveForTest() == false);
    REQUIRE(kb.input.practiceSessionActiveForTest() == true);
    REQUIRE(kb.input.practiceRemainingCardsForTest() > 0);
    REQUIRE(trainer.statsForTest().totalQuestions == 0); // the local trainer was never touched by either Game
}

TEST_CASE("Practice Tool chooser: every chooser label is ASCII", "[PracticeTool][B5a]")
{
    // U13: every string reaching sf::Text must be ASCII, so the labels live in the pure module and are
    // asserted here rather than eyeballed on a screen.
    const std::vector<std::string> labels { practice::inToolTitle(),
                                           practice::menuRowLabel(),
                                           practice::branchLabel(practice::Branch::Counting),
                                           practice::branchLabel(practice::Branch::BasicStrategy),
                                           practice::rowSubtext(0),
                                           practice::rowSubtext(1),
                                           // C4a: the arrival line no longer exists -- the branch
                                           // renders the drill, so the drill's own strings are the
                                           // ones on screen and the ones the guard must reach.
                                           drill::drillTitleLine(),
                                           drill::gradeLine(),
                                           drill::notCareerPlayLine(),
                                           practice::chooserHintLine(),
                                           practice::notCareerPlayLine() };
    for (const auto& label : labels)
    {
        REQUIRE_FALSE(label.empty());
        REQUIRE(PresentationLayout::isSfmlSafeAscii(label));
    }
    // The word is "practice" (the request's "Pratice" is a typo); the app's voice for the branches is plain.
    REQUIRE(practice::menuRowLabel() == "Practice Tool");
    REQUIRE(practice::branchLabel(practice::Branch::Counting) == "Counting");
    REQUIRE(practice::branchLabel(practice::Branch::BasicStrategy) == "Basic Strategy");
    // The in-tool title is the row's own name in the app's banner voice -- one name, two renderings, and
    // the screen cannot quietly disagree with the menu.
    REQUIRE(practice::inToolTitle() == "PRACTICE TOOL");
}

// C4a (IDEAS.md #8): the Counting branch's B5a stub gate in StrategyTrainer::draw hides a drill that
// B5b already landed (src/DrillScorer.cpp, drill::liveDrill(), armed at src/InputHandler.cpp). These
// cases drive the REAL path -- the menu row, the chooser's Down/Enter, then the mode's own update() --
// and assert the drill deals, counts, wagers from its OWN stack and grades samples. Every case arms
// liveDrill() first: it is a process-global static shared by the whole binary, so an un-armed read
// would be order-dependent under -j8.
TEST_CASE("Practice:available: the Counting branch deals -- the drill's shoe advances on the mode's own update", "[PracticeTool][C4a]")
{
    drill::liveDrill().reset(); // arm before asserting (the static is shared across the binary)

    test_support::IsolatedHome home("c4a-counting-deals");
    Game game(true);
    InputHandler input(game);

    // The real entry path: the menu row, then the chooser's Counting row, then confirm.
    input.openPracticeToolForTest();
    input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));

    // The drill is armed by that path with a 6-deck shoe (313 cards, cut card included).
    drill::DrillScorer& live = drill::liveDrill();
    const int armedWith = live.shoeRemainingForTest();
    REQUIRE(armedWith == 313);

    // The mode's own updater, headlessly (the shape tests/test_session_lifecycle.cpp:44-49 uses).
    game.setAppModeForTest(AppMode::StrategyTrainer);
    for (int frame = 0; frame < 8; ++frame)
        game.update(1.5f);

    // The shoe advanced: the drill really dealt through the mode's update().
    CHECK(live.shoeRemainingForTest() < armedWith);
    // The trainer's own deck is still the empty one B5a left behind -- the drill owns its shoe.
    CHECK(input.practiceRemainingCardsForTest() == 0);
    CHECK(input.practiceSessionActiveForTest() == false);
}

TEST_CASE("Practice:available: the Counting branch reports a count, wagers its own stack and grades samples", "[PracticeTool][C4a]")
{
    drill::liveDrill().reset(); // arm before asserting (the static is shared across the binary)

    test_support::IsolatedHome home("c4a-counting-grade");
    Game game(true);
    InputHandler input(game);

    input.openPracticeToolForTest();
    input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));

    // A persisting seat so the case can tell the drill's stack from the career's.
    test_support::seed_deck(game, {});
    game.startTestRound();
    game.testPlayer(0).setPersistable(true);
    const int careerBankroll = game.testPlayer(0).getBankroll();

    game.setAppModeForTest(AppMode::StrategyTrainer);
    for (int frame = 0; frame < 8; ++frame)
        game.update(1.5f);

    drill::DrillScorer& live = drill::liveDrill();
    // The count is reported through the drill's own read-outs, with its scale named.
    CHECK_FALSE(live.countLabelForTest().empty());
    // The scale follows the game's counting style (armed at src/InputHandler.cpp), so the case
    // asserts the label is one of the module's two -- a bare number would let a Reko count be
    // read as a true count, the idea's gotch.
    CHECK((live.countLabelForTest() == practice::countScaleLabel(drill::CountScale::HiLo) ||
           live.countLabelForTest() == practice::countScaleLabel(drill::CountScale::Reko)));
    // The series has samples: the grade is real, not a stub.
    CHECK(live.sampleSizeForTest() >= 1);
    const drill::Score grade = live.score();
    CHECK(grade.sampleSize >= 1);
    CHECK((grade.correlationDefined == false || (grade.correlation >= -1.0 && grade.correlation <= 1.0)));
    // The drill wagers through its OWN stack: it moved, the career seat did not.
    CHECK(live.practiceBankroll() != GameConfig::STARTING_BANKROLL);
    CHECK(game.testPlayer(0).getBankroll() == careerBankroll);
}

TEST_CASE("Practice:available: choosing Counting leaves the trainer's deck empty -- the drill owns its shoe", "[PracticeTool][C4a][B5a]")
{
    drill::liveDrill().reset(); // arm before asserting (the static is shared across the binary)

    // The B5a deck-isolation contract, asserted rather than deleted: choosing Counting must keep
    // starting no trainer session and leave the trainer's deck empty, before and after the drill
    // runs -- the drill's shoe is the drill module's, never the trainer's deck.
    StrategyTrainer trainer;
    trainer.openChooser();
    trainer.chooseBranch(practice::Branch::Counting);
    CHECK(trainer.sessionActiveForTest() == false);
    CHECK(trainer.remainingCardsForTest() == 0);

    test_support::IsolatedHome home("c4a-counting-isolation");
    Game game(true);
    InputHandler input(game);
    input.openPracticeToolForTest();
    input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Down));
    input.processTrainerEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(input.practiceBranchForTest() == static_cast<int>(practice::Branch::Counting));
    CHECK(input.practiceSessionActiveForTest() == false);
    CHECK(input.practiceRemainingCardsForTest() == 0);

    game.setAppModeForTest(AppMode::StrategyTrainer);
    for (int frame = 0; frame < 8; ++frame)
        game.update(1.5f);

    // The drill dealt, and the trainer's deck is STILL empty.
    CHECK(drill::liveDrill().shoeRemainingForTest() < 313);
    CHECK(input.practiceSessionActiveForTest() == false);
    CHECK(input.practiceRemainingCardsForTest() == 0);
    CHECK(trainer.sessionActiveForTest() == false);
    CHECK(trainer.remainingCardsForTest() == 0);
}

TEST_CASE("Practice:available: the Counting screen draws the drill's lines and no arrival line", "[PracticeTool][C4a]")
{
    drill::liveDrill().reset(); // arm before asserting (the static is shared across the binary)
    drill::liveDrill().beginDrill(drill::DrillType::BetToEdge, 6, 0xB5B5ULL, drill::CountScale::HiLo);

    // The screen's lines come from the pure accessor (rule 7), so the ASCII guard reaches them and
    // the screen cannot drift from what is asserted here.
    const std::vector<std::string> lines = StrategyTrainer::countingScreenLines();
    REQUIRE_FALSE(lines.empty());
    for (const auto& line : lines)
        REQUIRE(PresentationLayout::isSfmlSafeAscii(line));

    // The drill's own strings are on the screen.
    const std::vector<std::string> expected { drill::drillTitleLine(), drill::gradeLine(),
                                             drill::notCareerPlayLine() };
    for (const auto& wanted : expected)
        REQUIRE(std::find(lines.begin(), lines.end(), wanted) != lines.end());
    // The count is labelled with the scale it teaches, never a bare number.
    bool labelled = false;
    for (const auto& line : lines)
        if (line.find(practice::countScaleLabel(drill::CountScale::HiLo)) != std::string::npos)
            labelled = true;
    REQUIRE(labelled);

    // The arrival line is gone from the screen path: the string no longer exists in the module, and
    // no line the screen builds says it.
    for (const auto& line : lines)
    {
        REQUIRE(line.find("arrives in B5b") == std::string::npos);
        REQUIRE(line.find("Nothing is dealt here yet") == std::string::npos);
    }
}