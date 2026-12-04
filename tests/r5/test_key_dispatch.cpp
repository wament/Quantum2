// R5 (refactor1): the table-driven half of the felt's key block in
// src/InputHandler.cpp's processGameEvents. This is the RED-first TU for that pass: it names
// gamekey::Entry / gamekey::lookup / gamekey::isTabled / gamekey::kTable, none of which exist
// before this round, so the TU does not compile until include/GameKeyDispatch.hpp lands --
// that compile failure IS the red proof, and the two ctest groups this file creates
// (`Input:`, `Menu:`) match zero tests today.
//
// The cases drive the REAL path -- Game(true) + test_support::IsolatedHome +
// InputHandler(game).processGameEvents(keyEvent(...)) -- and assert the read-outs, never a
// re-implementation of the table. Two things this must keep true, and each is broken on purpose
// in the non-vacuity proof:
//   * every tabled key does exactly the one action the felt does today, and
//   * the auto-play / non-human-seat gates stay where they are, so the tabled action keys
//     are still gated while Escape and G are not.

#include <catch2/catch_all.hpp>

// The std headers whose class bodies would be re-parsed with different access come in BEFORE
// the door below, which is what keeps the rest of the include graph at its normal access
// (see the note at the door).
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <streambuf>

// The door to the felt's key handler. InputHandler::processGameEvents is PRIVATE
// (include/InputHandler.hpp:162) and that header is off-limits this round -- the round may not
// add a `processGameEventsForTest()` member to it -- so this TU opens the private handler with
// the standard test-only access door: `private` is redefined only while InputHandler.hpp is
// parsed, and the four std headers above are what keep the rest of the include graph at its
// normal access. Access specifiers change no layout, no mangled name and no behaviour, so the
// object code is the shipped one; the .cpp's out-of-line definition is unchanged.
// InputHandler.hpp must be parsed BEFORE Game.hpp here, because Game.hpp includes it at :100 and
// `#pragma once` would otherwise consume it before the door is open.
#define private public
#include "InputHandler.hpp"
#undef private

#include "Game.hpp"
#include "GameKeyDispatch.hpp"
#include "Constants.hpp"
#include "test_support.hpp" // test_support::IsolatedHome (B17: hermetic, per-process-unique HOME)

#include <SFML/Window/Event.hpp>

#include <array>
#include <cstddef>

namespace
{
    // A synthetic KeyPressed event, built from an SFML 3 tagged subtype (the default constructor
    // and the public `type` were removed in SFML 3) and read back through getIf<> exactly as
    // InputHandler reads events -- the same recipe tests/test_practice_chooser.cpp and
    // tests/test_input_return_to_main_menu.cpp use.
    sf::Event keyEvent(sf::Keyboard::Key code)
    {
        sf::Event::KeyPressed kp;
        kp.code = code;
        return sf::Event(kp);
    }

    // A shoe with enough cards for a deal; the values are irrelevant to these assertions --
    // they only need the deal to complete.
    std::vector<Card> filler_shoe(int n)
    {
        std::vector<Card> deck;
        for (int i = 0; i < n; ++i)
        {
            Card c;
            c.value = 5;
            c.suit = Suit::Hearts;
            deck.push_back(c);
        }
        return deck;
    }
} // anonymous namespace

// ---------------------------------------------------------------------------
// The tabled pre-gate entry: Escape on the felt enters the pause screen.
//
// This is the felt's OWN action, not the pause screen's: processPauseEvents' Escape
// (src/InputHandler.cpp:2141) leaves the pause screen by setting appMode = Playing, and
// activatePauseOption's Resume row (:517-544) does the same. The felt's Escape must land the
// OTHER way -- AppMode::Paused -- and it must do it before the auto-play gate, because pausing
// is never an action you take with the hand. The pause screen's own Resume row is pinned by the
// shipped pause-menu tests; Game::pauseSelection has no *ForTest() accessor and include/Game.hpp
// is off-limits, so the Resume write is asserted through the mode change alone (see RESULT).
// ---------------------------------------------------------------------------
TEST_CASE("Input:R5: Escape on the felt enters the pause screen", "[R5][InputHandler][KeyDispatch]")
{
    test_support::IsolatedHome home("r5-escape");
    Game game(true);
    InputHandler input(game);

    game.startNewGame(); // a real table: appMode Playing, players[0] exists
    REQUIRE(game.getAppModeForTest() == AppMode::Playing);

    input.processGameEvents(keyEvent(sf::Keyboard::Key::Escape));
    REQUIRE(game.getAppModeForTest() == AppMode::Paused);

    // The entry is not gated by auto-play: a paused AutoPlay table still pauses.
    game.startNewGame();
    game.setGameSpeedForTest(GameSpeed::AutoPlay);
    input.processGameEvents(keyEvent(sf::Keyboard::Key::Escape));
    REQUIRE(game.getAppModeForTest() == AppMode::Paused);

    // Nor by the non-human-seat gate.
    game.startNewGame();
    game.setActivePlayerIndexForTest(0);
    game.startTestRound(2); // seats up an NPC behind the human
    game.setActivePlayerIndexForTest(1);
    input.processGameEvents(keyEvent(sf::Keyboard::Key::Escape));
    REQUIRE(game.getAppModeForTest() == AppMode::Paused);
}

// ---------------------------------------------------------------------------
// The second tabled pre-gate entry: G cycles the graph view at every round state and under
// auto-play. Game::cycleGraphView flips hudState.graphView AND applies that scope to every
// side-panel graph at once (src/Game.cpp:1201-1209), so the case reads both halves -- a table
// entry that reached only one of them is half a fix (see A5's note on the reset sweep).
// ---------------------------------------------------------------------------
TEST_CASE("Input:R5: G cycles the graph view at every round state and under auto-play", "[R5][InputHandler][KeyDispatch]")
{
    test_support::IsolatedHome home("r5-graph-view");
    Game game(true);
    InputHandler input(game);

    game.startNewGame();
    game.setGameSpeedForTest(GameSpeed::Normal);

    // Every round state, including the ones no hand action is legal in.
    const std::array<RoundState, 5> states = {RoundState::PlaceBets,
                                              RoundState::OfferInsurance,
                                              RoundState::PlayerTurn,
                                              RoundState::DealerTurn,
                                              RoundState::Cleanup};
    for (RoundState at : states)
    {
        game.setRoundStateForTest(at);
        const auto before = game.graphViewForTest();
        input.processGameEvents(keyEvent(sf::Keyboard::Key::G));
        const auto after = game.graphViewForTest();
        REQUIRE(after != before);
        // The per-pane scope follows the window's view (Game::cycleGraphView's side effect).
        for (std::size_t pane = 0; pane < 3; ++pane)
            REQUIRE(game.graphScopeIsSessionForTest(pane) ==
                    (after == HUDState::GraphViewMode::Session));
    }

    // Under auto-play: G is handled BEFORE GameTiming::isAutoPlaying returns, so viewing a
    // graph never has to coincide with an action the machine takes with the hand.
    game.setGameSpeedForTest(GameSpeed::AutoPlay);
    const auto before = game.graphViewForTest();
    input.processGameEvents(keyEvent(sf::Keyboard::Key::G));
    REQUIRE(game.graphViewForTest() != before);

    // And from a non-human seat.
    game.startNewGame();
    game.setGameSpeedForTest(GameSpeed::Normal);
    game.startTestRound(2);
    game.setActivePlayerIndexForTest(1);
    const auto fromSeat = game.graphViewForTest();
    input.processGameEvents(keyEvent(sf::Keyboard::Key::G));
    REQUIRE(game.graphViewForTest() != fromSeat);
}

// ---------------------------------------------------------------------------
// The tabled PlaceBets keys: Up/Down move the human seat's wager and Right confirms it.
// The read-outs are the ones the shipped analytics tests use -- testHand(0,0).getBet() and
// testPlayer(0).getStats().betsPlaced -- so this asserts the same observable the bet-histogram
// chart is built from, not a table-internal detail.
// ---------------------------------------------------------------------------
TEST_CASE("Input:R5: the tabled PlaceBets keys move the wager and confirm it", "[R5][InputHandler][KeyDispatch]")
{
    test_support::IsolatedHome home("r5-place-bets");
    Game game(true);
    InputHandler input(game);

    test_support::seed_deck(game, filler_shoe(210));
    game.startTestRound();
    game.setRoundStateForTest(RoundState::PlaceBets);
    game.setActivePlayerIndexForTest(0);
    game.setGameSpeedForTest(GameSpeed::Normal);

    const int start = game.testHand(0, 0).getBet();
    REQUIRE(start == Constants::MINIMUM_BET);

    input.processGameEvents(keyEvent(sf::Keyboard::Key::Up));
    REQUIRE(game.testHand(0, 0).getBet() == start + 5);
    input.processGameEvents(keyEvent(sf::Keyboard::Key::Up));
    REQUIRE(game.testHand(0, 0).getBet() == start + 10);
    input.processGameEvents(keyEvent(sf::Keyboard::Key::Down));
    REQUIRE(game.testHand(0, 0).getBet() == start + 5);

    // Right confirms the wager that is on the table -- one bet recorded, at the moved amount.
    input.processGameEvents(keyEvent(sf::Keyboard::Key::Right));
    REQUIRE(game.testPlayer(0).getStats().betsPlaced == 1);
    REQUIRE(game.testPlayer(0).getStats().betDistribution.count(start + 5) == 1u);

    // The tabled keys are gated: under auto-play the machine takes the hand, so Up must not
    // move the wager. (This is the same gate the guarded keys sit behind.)
    game.setGameSpeedForTest(GameSpeed::AutoPlay);
    const int gated = game.testHand(0, 0).getBet();
    input.processGameEvents(keyEvent(sf::Keyboard::Key::Up));
    REQUIRE(game.testHand(0, 0).getBet() == gated);
}

// ---------------------------------------------------------------------------
// The tabled PlayerTurn and OfferInsurance keys are the single-call actions: one key, one
// engine call, no state guard of their own -- the guard is the round-state branch they live in.
// H grows the hand, S finishes it, and the insurance rows move the seat's insurance bet.
// ---------------------------------------------------------------------------
TEST_CASE("Input:R5: the tabled PlayerTurn and OfferInsurance keys are the single-call actions", "[R5][InputHandler][KeyDispatch]")
{
    test_support::IsolatedHome home("r5-turn-actions");
    Game game(true);
    InputHandler input(game);

    test_support::seed_deck(game, filler_shoe(210));
    game.startTestRound();
    game.setGameSpeedForTest(GameSpeed::Normal);
    game.setActivePlayerIndexForTest(0);

    // PlayerTurn: H is one call to Game::hit(), which draws exactly one card.
    game.setRoundStateForTest(RoundState::PlayerTurn);
    const std::size_t dealt = game.testHand(0, 0).size();
    input.processGameEvents(keyEvent(sf::Keyboard::Key::H));
    REQUIRE(game.testHand(0, 0).size() == dealt + 1);
    input.processGameEvents(keyEvent(sf::Keyboard::Key::H));
    REQUIRE(game.testHand(0, 0).size() == dealt + 2);

    // S is one call to Game::stand(): it finishes the hand, it does not draw.
    const std::size_t afterHits = game.testHand(0, 0).size();
    input.processGameEvents(keyEvent(sf::Keyboard::Key::S));
    REQUIRE(game.testHand(0, 0).size() == afterHits);
    REQUIRE(game.testHand(0, 0).isFinished());

    // OfferInsurance: Up/Down raise/lower the active hand's insurance bet (clamped by Player::
    // raiseInsurance/lowerInsurance to [0, half the main bet]), and Right/Left settle the intent.
    game.setRoundStateForTest(RoundState::OfferInsurance);
    input.processGameEvents(keyEvent(sf::Keyboard::Key::Up));
    REQUIRE(game.testHand(0, 0).getInsuranceBet() == 1);
    input.processGameEvents(keyEvent(sf::Keyboard::Key::Up));
    REQUIRE(game.testHand(0, 0).getInsuranceBet() == 2);
    input.processGameEvents(keyEvent(sf::Keyboard::Key::Down));
    REQUIRE(game.testHand(0, 0).getInsuranceBet() == 1);
    input.processGameEvents(keyEvent(sf::Keyboard::Key::Left));
    REQUIRE(game.testHand(0, 0).getInsuranceBet() == 0);
}

// ---------------------------------------------------------------------------
// The guarded keys are NOT tabled: lookup() must answer null for every one of them, so the
// retained code path is the only thing that can act on them. R's nested
// gameState == GameOver / dailyComplete() / Cleanup && != LastHand guard, Y's nested
// roundState == PlayerTurn guard, and the multi-statement PlaceBets{Left,Z,X,V} and advice
// PlayerTurn{I} cases stay code -- this case does not re-assert what they do (the shipped
// tests do), it asserts that the table refuses to take them.
// ---------------------------------------------------------------------------
TEST_CASE("Input:R5: the guarded keys are NOT tabled", "[R5][InputHandler][KeyDispatch]")
{
    // The table is authored inside InputHandler's constructor (see the note in src/InputHandler.cpp
    // for why it lives there), so this case builds the real pair first -- the same door every
    // other case in this TU drives -- and then asks the table the question it must refuse.
    test_support::IsolatedHome home("r5-guarded-keys");
    Game game(true);
    InputHandler input(game);

    using Round = int;
    const Round placeBets = static_cast<int>(RoundState::PlaceBets);
    const Round offerInsurance = static_cast<int>(RoundState::OfferInsurance);
    const Round playerTurn = static_cast<int>(RoundState::PlayerTurn);

    // The pre-gate entries ARE tabled -- at the no-round-state sentinel the table owns them.
    REQUIRE(gamekey::isTabled(gamekey::kNoRoundState, static_cast<int>(sf::Keyboard::Key::Escape)));
    REQUIRE(gamekey::isTabled(gamekey::kNoRoundState, static_cast<int>(sf::Keyboard::Key::G)));
    REQUIRE(gamekey::lookup(gamekey::kNoRoundState, static_cast<int>(sf::Keyboard::Key::Escape)) != nullptr);
    REQUIRE(gamekey::lookup(gamekey::kNoRoundState, static_cast<int>(sf::Keyboard::Key::G)) != nullptr);

    // The pure round-state subset IS tabled.
    REQUIRE(gamekey::isTabled(placeBets, static_cast<int>(sf::Keyboard::Key::Up)));
    REQUIRE(gamekey::isTabled(placeBets, static_cast<int>(sf::Keyboard::Key::Down)));
    REQUIRE(gamekey::isTabled(placeBets, static_cast<int>(sf::Keyboard::Key::Right)));
    REQUIRE(gamekey::isTabled(offerInsurance, static_cast<int>(sf::Keyboard::Key::Up)));
    REQUIRE(gamekey::isTabled(offerInsurance, static_cast<int>(sf::Keyboard::Key::Down)));
    REQUIRE(gamekey::isTabled(offerInsurance, static_cast<int>(sf::Keyboard::Key::Left)));
    REQUIRE(gamekey::isTabled(offerInsurance, static_cast<int>(sf::Keyboard::Key::Right)));
    REQUIRE(gamekey::isTabled(playerTurn, static_cast<int>(sf::Keyboard::Key::H)));
    REQUIRE(gamekey::isTabled(playerTurn, static_cast<int>(sf::Keyboard::Key::S)));
    REQUIRE(gamekey::isTabled(playerTurn, static_cast<int>(sf::Keyboard::Key::D)));
    REQUIRE(gamekey::isTabled(playerTurn, static_cast<int>(sf::Keyboard::Key::P)));

    // The guarded / multi-statement keys are NOT: lookup returns null for every one.
    for (Round state : {static_cast<Round>(RoundState::PlaceBets),
                        static_cast<Round>(RoundState::OfferInsurance),
                        static_cast<Round>(RoundState::PlayerTurn),
                        static_cast<Round>(RoundState::DealerTurn),
                        static_cast<Round>(RoundState::Cleanup),
                        gamekey::kNoRoundState})
    {
        for (int key : {static_cast<int>(sf::Keyboard::Key::R),
                        static_cast<int>(sf::Keyboard::Key::Y),
                        static_cast<int>(sf::Keyboard::Key::I)})
            REQUIRE(gamekey::lookup(state, key) == nullptr);
    }
    for (int key : {static_cast<int>(sf::Keyboard::Key::Left),
                    static_cast<int>(sf::Keyboard::Key::Z),
                    static_cast<int>(sf::Keyboard::Key::X),
                    static_cast<int>(sf::Keyboard::Key::V)})
        REQUIRE(gamekey::lookup(placeBets, key) == nullptr);
    REQUIRE(gamekey::lookup(playerTurn, static_cast<int>(sf::Keyboard::Key::I)) == nullptr);

    // The table's shape is the record: every entry names its action, and no entry is a
    // guarded key in disguise.
    for (const gamekey::Entry& e : gamekey::kTable())
    {
        REQUIRE(e.run != nullptr);
        REQUIRE(e.name != nullptr);
    }
}

// ---------------------------------------------------------------------------
// The auto-play gate still gates the tabled action keys. The table sits INSIDE the round-state
// branches, i.e. after GameTiming::isAutoPlaying and after the activePlayerIndex != 0 return,
// so a tabled key must not act while the machine holds the hand -- and must not act when the
// active seat is an NPC. Escape and G, which live above both gates, must still work there.
// ---------------------------------------------------------------------------
TEST_CASE("Input:R5: the auto-play gate still gates the tabled action keys", "[R5][InputHandler][KeyDispatch]")
{
    test_support::IsolatedHome home("r5-auto-play-gate");
    Game game(true);
    InputHandler input(game);

    test_support::seed_deck(game, filler_shoe(210));
    game.startTestRound();
    game.setRoundStateForTest(RoundState::PlaceBets);
    game.setActivePlayerIndexForTest(0);

    // Auto-play: no tabled action key may move the wager or confirm it.
    game.setGameSpeedForTest(GameSpeed::AutoPlay);
    const int untouched = game.testHand(0, 0).getBet();
    for (sf::Keyboard::Key key : {sf::Keyboard::Key::Up,
                                  sf::Keyboard::Key::Down,
                                  sf::Keyboard::Key::Right})
    {
        input.processGameEvents(keyEvent(key));
        REQUIRE(game.testHand(0, 0).getBet() == untouched);
    }
    REQUIRE(game.testPlayer(0).getStats().betsPlaced == 0);

    // The two pre-gate entries still work under auto-play -- the gate is after them, not before
    // them, and moving the table above the gate would break the case above instead.
    const auto before = game.graphViewForTest();
    input.processGameEvents(keyEvent(sf::Keyboard::Key::G));
    REQUIRE(game.graphViewForTest() != before);
    input.processGameEvents(keyEvent(sf::Keyboard::Key::Escape));
    REQUIRE(game.getAppModeForTest() == AppMode::Paused);

    // The non-human-seat gate likewise refuses the tabled action keys.
    game.startNewGame();
    game.setGameSpeedForTest(GameSpeed::Normal);
    test_support::seed_deck(game, filler_shoe(210));
    game.startTestRound(2);
    game.setRoundStateForTest(RoundState::PlaceBets);
    game.setActivePlayerIndexForTest(1);
    const int seatOne = game.testHand(0, 0).getBet();
    input.processGameEvents(keyEvent(sf::Keyboard::Key::Up));
    REQUIRE(game.testHand(0, 0).getBet() == seatOne);
}

// ---------------------------------------------------------------------------
// Menu:R5 -- the shipped main-menu cycle is unchanged by the key table. This is the second
// group gate (`ctest -R "Menu:"`); it re-drives the 12-row mainMenuItems() cycle through the
// public navigateMenu() so the table's landing cannot be what made the menu work.
// ---------------------------------------------------------------------------
TEST_CASE("Menu:R5: the main-menu cycle is unchanged by the key table", "[R5][MenuNavigation][MainMenu]")
{
    Game game(true);
    InputHandler input(game);

    // B4c: the Simulation Lab row is APPENDED, so the array grows, it is never reordered.
    const std::array<MenuOption, 12> expected = {
        MenuOption::PlayGame,        MenuOption::DailyChallenge,   MenuOption::PlayerCount,
        MenuOption::GameSpeed,       MenuOption::ReviewHistory,    MenuOption::StrategyTrainer,
        MenuOption::Tournament,      MenuOption::Achievements,     MenuOption::GameRules,
        MenuOption::Statistics,      MenuOption::LoadShoeCode,     MenuOption::SimulationLab};
    REQUIRE(mainMenuItems().size() == expected.size());
    for (int i = 0; i < static_cast<int>(expected.size()); ++i)
        REQUIRE(mainMenuItems()[static_cast<std::size_t>(i)].option == expected[static_cast<std::size_t>(i)]);

    // Forward (Down) visits every row in order and wraps back to the top.
    game.setMenuSelectionForTest(MenuOption::PlayGame);
    for (int step = 1; step <= static_cast<int>(expected.size()); ++step)
    {
        input.navigateMenu(true);
        REQUIRE(game.menuSelectionForTest() == expected[step % static_cast<int>(expected.size())]);
    }

    // Backward (Up) from the first row wraps to the LAST row, then steps back through all of them.
    game.setMenuSelectionForTest(MenuOption::PlayGame);
    input.navigateMenu(false);
    REQUIRE(game.menuSelectionForTest() == MenuOption::SimulationLab);
    for (int step = 1; step <= static_cast<int>(expected.size()); ++step)
    {
        input.navigateMenu(false);
        int index = ((static_cast<int>(expected.size()) - 1) - step) % static_cast<int>(expected.size());
        index = (index + static_cast<int>(expected.size())) % static_cast<int>(expected.size());
        REQUIRE(game.menuSelectionForTest() == expected[index]);
    }
}