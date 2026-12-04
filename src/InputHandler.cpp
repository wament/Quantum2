#include "InputHandler.hpp"
#include "Game.hpp"
#include "Constants.hpp"
#include "BasicStrategy.hpp"
#include "Replay.hpp"
#include "FontManager.hpp"
#include "Logger.hpp"
#include "StrategyTrainer.hpp"
#include "Tournament.hpp"
// B5a: the Practice Tool's chooser is a pure module (branch enum, transition function, label strings);
// StrategyTrainer.hpp pulls it in for the tool, and this file names the branch enum directly, so the
// include is explicit -- the input path and the screen read the SAME enum, never a parallel one.
#include "PracticeChooser.hpp"
// B5b: the Counting branch's drill is a pure module (its own shoe, its own practice stack, its own
// grade) reached through drill::liveDrill() -- include/StrategyTrainer.hpp is off-limits this round,
// so the drill gets no trainer members. Pure-logic header, no include cycle.
#include "DrillScorer.hpp"
// included here so activateMainMenuOption can start it and processStatsDashboardEvents can
// drive its tab switching. Pure-logic + no new include cycle.
#include "StatsDashboard.hpp"
// processRulesEvents edits the in-game rules-config panel's selected row via applyGameRuleEdit,
// so it needs these helpers. Pure-logic header, no include cycle.
#include "GameRules.hpp"
// The shoe-code entry screen decodes through the pure import layer, and the pause panel's copy key
// writes the clipboard. Both are the only places a code enters or leaves this machine.
#include "ShoeImport.hpp"
// B4c: the Simulation Lab's setup screen edits a bet POLICY, so it needs the policy identity
// list and its display names — the same seam the Lab's run prices bets with (B4a).
#include "BetPolicy.hpp"
// The Lab's rows, series and geometry — the pure surface helper (rule 7), so the screen,
// the input path and the test all index the same setup rows.
#include "SimLabSurface.hpp"
// D0b: the shared on-screen editable-value control. D2c's run-history switch is one of
// its authored Specs, so the click rect, the hit test and the value string come from
// that table rather than from a hand-placed band here.
#include "ValueControl.hpp"
// The Daily summary's Copy-shoe row writes a shoe RECORD (not a code) through the same guarded
// format the Replay paste reads. IDEAS.md #4 milestone 4a.
#include "ShoeShare.hpp"
#include <SFML/Window/Clipboard.hpp>
#include <algorithm> // std::min on the past-dailies window
// R5 (refactor1): the felt's key block, half of it as data. The pure (key -> single action)
// subset of processGameEvents' key chain is one table -- the guarded branches stay code and the
// handler reads table-first. The header is data-only and pulls in no SFML and no Game.hpp; the
// `run` bodies live HERE, inside InputHandler's constructor, which is the only member of the
// one friend of Game that this round may reach (include/InputHandler.hpp is off-limits, so the
// builder cannot be a new member) -- see the note at the constructor below.
#include "GameKeyDispatch.hpp"

// R5 (refactor1): the felt's key table, half of processGameEvents' key chain as data.
//
// The storage is at namespace scope, but its BUILD happens inside the constructor below, and that
// split is the whole point: every `run` body names the engine's private state (`appMode`,
// `pauseSelection`, `players`, `roundState`), and the only friend of Game this round may reach is
// InputHandler -- include/InputHandler.hpp is off-limits, so the builder cannot be a new member,
// and a lambda at namespace scope in this file is not a friend either. A lambda written inside a
// member function of a friend DOES inherit that access, so the rows are authored in the
// constructor and handed to this storage. The table exists before any event can be processed, it
// is built once per process, and it is the same object the tests read through gamekey::kTable().
// Nothing about the engine's shape changes: the bodies are the shipped statements, moved.
namespace gamekey
{
// Empty until the constructor fills it, which is what a TU that never builds an InputHandler sees:
// lookup answers null for every pair, so the retained code path is the only thing that can act --
// the behaviour of this file before this round.
std::vector<Entry> kBuiltinTable;

const std::vector<Entry>& kTable()
{
    return kBuiltinTable;
}
} // namespace gamekey

InputHandler::InputHandler(Game& game) : game(game)
{
    // The felt's key table, built once per process. Every body below is the shipped statement
    // for that key, MOVED -- not rewritten, not reordered, not widened. The keys listed here are
    // exactly the pure (key -> single action) subset with no nested state guard; the guarded and
    // multi-statement keys (R, Y, PlaceBets{Left,Z,X,V}, PlayerTurn{I}) are absent by design and
    // stay as code in processGameEvents, where their guards are stated plainly.
    //
    // The order of the rows is the source order the branches were written in: Escape then G, both
    // above the auto-play gate and above the non-human-seat return, because neither is an action
    // you take with the hand; then the round-state rows in the order their switches list them.
    // The state is the int value of a RoundState, or gamekey::kNoRoundState for the two
    // pre-gate rows -- the key and the state are ints so this stays a data table that names no
    // SFML type (see include/GameKeyDispatch.hpp).
    static const std::vector<gamekey::Entry> kRows = {
        // Escape: the felt's OWN pause action -- appMode = Paused plus the Resume row the pause
        // screen then acts on. This is not the pause screen's Escape (processPauseEvents:2141
        // leaves by setting appMode = Playing) and not activatePauseOption's Resume row (:517-544,
        // which does the same); it is the entry INTO that screen, and the pause screen's own rows
        // are pinned by the shipped pause-menu tests.
        {static_cast<int>(sf::Keyboard::Key::Escape), gamekey::kNoRoundState, "pause: enter the pause screen, Resume row selected",
         [](Game& g)
         {
             Logger::info() << "Game paused.";
             g.appMode = AppMode::Paused;
             g.pauseSelection = PauseOption::Resume;
         }},
        // G: cycle the side-panel graphs between per-shoe and per-session accumulation.
        {static_cast<int>(sf::Keyboard::Key::G), gamekey::kNoRoundState, "cycle the side-panel graph view",
         [](Game& g)
         {
             g.cycleGraphView();
             Logger::info() << "Side-panel graph view: "
                            << (g.hudState.graphView == HUDState::GraphViewMode::Session ? "session" : "per-shoe") << ".";
         }},
        // PlaceBets: the human seat's wager, then the commit. Up/Down are one call to
        // Player::adjustHandBet; Right is one call to Game::confirmBet. Left (optimal-bet compute),
        // Z (the side-bet kind cycle) and X/V (the bankroll clamp) are NOT here -- multi-statement
        // bodies stay code.
        {static_cast<int>(sf::Keyboard::Key::Up), static_cast<int>(RoundState::PlaceBets), "raise the hand bet by one chip",
         [](Game& g)
         {
            g.players[0].adjustHandBet(5);
         }},
        {static_cast<int>(sf::Keyboard::Key::Down), static_cast<int>(RoundState::PlaceBets), "lower the hand bet by one chip",
         [](Game& g)
         {
             g.players[0].adjustHandBet(-5);
         }},
        {static_cast<int>(sf::Keyboard::Key::Right), static_cast<int>(RoundState::PlaceBets), "confirm the bet on the table",
         [](Game& g)
         {
             g.confirmBet();
         }},
        // OfferInsurance: the four rows of the insurance offer, each one call.
        {static_cast<int>(sf::Keyboard::Key::Up), static_cast<int>(RoundState::OfferInsurance), "raise the insurance bet",
         [](Game& g)
         {
             g.players[g.activePlayerIndex].raiseInsurance();
         }},
        {static_cast<int>(sf::Keyboard::Key::Down), static_cast<int>(RoundState::OfferInsurance), "lower the insurance bet",
         [](Game& g)
         {
             g.players[g.activePlayerIndex].lowerInsurance();
         }},
        {static_cast<int>(sf::Keyboard::Key::Right), static_cast<int>(RoundState::OfferInsurance), "confirm the insurance bet",
         [](Game& g)
         {
             g.confirmInsurance();
         }},
        {static_cast<int>(sf::Keyboard::Key::Left), static_cast<int>(RoundState::OfferInsurance), "decline insurance",
         [](Game& g)
         {
             g.declineInsurance();
         }},
        // PlayerTurn: the four decision keys, each one call to the engine. I (advice + the HUD
        // hint write) is NOT here.
        {static_cast<int>(sf::Keyboard::Key::H), static_cast<int>(RoundState::PlayerTurn), "hit",
         [](Game& g)
         {
             g.hit();
         }},
        {static_cast<int>(sf::Keyboard::Key::S), static_cast<int>(RoundState::PlayerTurn), "stand",
         [](Game& g)
         {
             g.stand();
         }},
        {static_cast<int>(sf::Keyboard::Key::D), static_cast<int>(RoundState::PlayerTurn), "double down",
         [](Game& g)
         {
             g.doubleDown();
         }},
        {static_cast<int>(sf::Keyboard::Key::P), static_cast<int>(RoundState::PlayerTurn), "split",
         [](Game& g)
         {
             g.split();
         }},
    };

    // Built once; every later InputHandler (the windowed loop builds one per frame) reuses it.
    if (gamekey::kBuiltinTable.empty())
        gamekey::kBuiltinTable = kRows;
}

// Shared "Escape returns to main menu" collapse of the five duplicated blocks across processTrainer/Tournament/StatsDashboard/
// Achievement/Rules events. One log line naming the source mode (kept distinct per caller via `fromMode`) plus a single
// AppMode/selection reset, so every mode's escape path is one call instead of three repeated statements.
void InputHandler::returnToMainMenu(Game& game, const char* fromMode)
{
    Logger::info() << "Returned to main menu from the " << fromMode << ".";
    // B7 — persist on exit via Game::persistOnExit() (the single choke point) so every Escape->menu route keeps this
    // session's bankroll / shoe record / settings, matching the window-close save that already happened. Runs before the
    // mode reset so the profile is durable even if the following state changes are later extended.
    game.persistOnExit();
    // D5c: the tournament's speed boundary, on the exit side. A tournament never runs on a
    // continuous-autoplay tier, so the run clamped the player's request at entry; leaving back
    // to the main menu must put that request back EXACTLY, or the player's setting silently
    // changes every time they visit the tournament. Gated on the entry snapshot, so every other
    // mode's exit is byte-identical. Runs after persistOnExit() so the run's own (clamped)
    // settings are what the finished session books, and only the live Game's speed is restored.
    game.restoreSpeedAfterTournament();
    // B5b (rule 5): a practice session says so with the shared predicate -- setPersistsProgress(false)
    // on entry -- and leaving it RESTORES the gate, so no later ordinary session inherits a practice
    // run's opt-out. persistOnExit() above already ran, so the practice run's own exit write was
    // suppressed by the gate; this only re-opens it for the NEXT session. The Decision Fork's
    // throwaway Game (DecisionFork.cpp) and the imported-shoe setup (ShoeImport.cpp) set the gate
    // through their own paths, never through this one, so this restore is the only exit that needs it.
    game.setPersistsProgress(true);
    game.appMode = AppMode::MainMenu;
    game.menuSelection = MenuOption::PlayGame;
}

// B5a: the Practice Tool row's activation, through the public door tests use. The windowed run loop keeps
// calling the private activateMainMenuOption() below; this is only the test's side door to it -- the same
// shape the other per-mode handlers have, so a headless test drives the REAL entry path rather than
// hand-building the state the chooser needs.
void InputHandler::openPracticeToolForTest()
{
    activateMainMenuOption(game, MenuOption::StrategyTrainer);
}

// C2b: the Achievements screen's entry through the REAL main-menu path, mirroring
// openPracticeToolForTest(). The prior attempt declared this and never defined it,
// which is why that round could not link. A headless test drives the entry the app
// takes -- activateMainMenuOption's `case MenuOption::Achievements:` -- rather than
// hand-building the state, which is what lets it assert the section is reset there.
void InputHandler::openAchievementsForTest()
{
    activateMainMenuOption(game, MenuOption::Achievements);
}

// B5a: the chooser's read-outs. The chooser is a STATE inside StrategyTrainer's machine, so it has no AppMode
// and no Game accessor of its own (include/Game.hpp is untouched by this round); InputHandler is a friend of
// Game, so these are the *ForTest() read-out side for that one member. Every one is nullptr-safe -- no
// trainer means no chooser, which is what a headless Game that never entered the tool looks like.
bool InputHandler::practiceChooserActiveForTest() const
{
    return game.trainer && game.trainer->chooserActiveForTest();
}

int InputHandler::practiceChooserRowForTest() const
{
    return game.trainer ? game.trainer->chooserRowForTest() : -1;
}

int InputHandler::practiceBranchForTest() const
{
    return game.trainer ? static_cast<int>(game.trainer->branchForTest()) : -1;
}

bool InputHandler::practiceSessionActiveForTest() const
{
    return game.trainer && game.trainer->sessionActiveForTest();
}

int InputHandler::practiceRemainingCardsForTest() const
{
    return game.trainer ? game.trainer->remainingCardsForTest() : 0;
}

// B5b: the drill's read-outs. The drill is NOT a trainer member (include/StrategyTrainer.hpp is
// off-limits, so the drill gets no new members and draw()'s signature stays fixed) -- the live
// instance is the module-scope accessor in DrillScorer.hpp, which is also the door the branch uses
// at runtime. These three are the *ForTest() side of it, so a headless test asserts what the
// screen shows without reaching the drill header itself (rule 7: the read-out is pure).
int InputHandler::practiceDrillBankrollForTest() const
{
    return drill::liveDrill().practiceBankroll();
}

int InputHandler::practiceDrillRoundsForTest() const
{
    return drill::liveDrill().sampleSizeForTest();
}

int InputHandler::practiceDrillCountForTest() const
{
    return drill::liveDrill().runningCountForTest();
}

// Single code path for keyboard (Enter) and mouse (left-click) menu activation
// behaves identically. Reads Game's private members directly: hence the friendship access that
// lets the other process* methods touch them too. This is the source of truth for selection.
void InputHandler::activateMainMenuOption(Game &game, MenuOption option)
{
    switch (option)
    {
    case MenuOption::PlayGame:
        Logger::info() << "Starting game from menu.";
        game.startNewGame();
        break;
    case MenuOption::DailyChallenge:
    {
        // The one-attempt gate. The DECISION is Daily::gateFor(), a pure function that is asserted
        // directly; this is the dispatch that turns a decision into a session. startDailySession()
        // sets AppMode::Playing itself, mirroring the other entry points, and marks the seat ephemeral
        // so the run cannot reach the career file.
        const std::string today = Daily::todayDateKey();
        const PlayerProfile profile =
            game.players.empty() ? PlayerProfile(std::string{}) : game.players[0].getProfile();

        switch (Daily::gateFor(today, profile.dailyHasActiveShoe(), profile.dailyActiveDateKey,
                               profile.dailyLastPlayed))
        {
        case Daily::GateAction::ResumeActive:
            // Resume THE SHOE THAT WAS STARTED, whatever day it belongs to.
            Logger::info() << "Resuming the Daily shoe started on " << profile.dailyActiveDateKey << ".";
            game.startDailySession(profile.dailyActiveDateKey, /*practice=*/false);
            break;
        case Daily::GateAction::PracticeYesterday:
        {
            // Today is scored: no second scored attempt, so offer yesterday's shoe as PRACTICE --
            // labelled, recorded in history, and it never moves the streak. Without an escape hatch a
            // loss is punitive and players stop playing the Daily. The GATE no longer routes here (a
            // scored day opens the summary); this is the action the summary's list of past dailies
            // fires, with the day the PLAYER chose.
            const std::string yesterday = Daily::previousDateKey(today);
            Logger::info() << "Daily already scored today; starting " << yesterday << " as practice.";
            game.startDailySession(yesterday, /*practice=*/true);
            break;
        }
        case Daily::GateAction::ShowSummary:
            // One shoe per day: a scored day shows the run, it does not deal another one.
            Logger::info() << "Daily already scored today; showing the summary.";
            game.openDailySummary();
            break;
        case Daily::GateAction::StartToday:
            Logger::info() << "Entering daily challenge.";
            game.startDailySession(today, /*practice=*/false);
            break;
        case Daily::GateAction::Nothing:
            Logger::info() << "Daily already scored today; nothing available to replay.";
            break;
        }
        break;
    }
    case MenuOption::PlayerCount:
    case MenuOption::GameSpeed:
        // Left/Right adjust these values; nothing to activate on Enter/click.
        break;
    case MenuOption::ReviewHistory:
    {
        Logger::info() << "Entering replay history.";
        auto profile = game.players[0].getProfile();
        game.replay->loadHistory(profile.getLongHistory(), profile.getDailyShoes(),
                                 profile.getTournamentShoes());
        game.replay->setStartingBankroll(game.players[0].getBankroll());
        game.appMode = AppMode::ReplayHistory;
        break;
    }
    case MenuOption::StrategyTrainer:
    {
        Logger::info() << "Entering strategy trainer.";
        // B5a: the row is the Practice Tool, and the chooser sits IN FRONT of the session. The row used to
        // call startTrainerSession() here, which dealt a shoe before the player chose anything; the shoe is
        // dealt only once a branch is chosen. The nullptr-guard mirrors SessionLifecycle's own build (src/
        // SessionLifecycle.cpp:17-18) rather than going through Game::startTrainerSession(), because that
        // entry point starts a session -- and include/Game.hpp is untouched by this round.
        if (!game.trainer)
            game.trainer = std::make_unique<StrategyTrainer>();
        game.trainer->openChooser();
        game.appMode = AppMode::StrategyTrainer;
        break;
    }
    case MenuOption::Tournament:
    {
        Logger::info() << "Entering tournament mode.";
        game.startTournamentSession();
        game.appMode = AppMode::Tournament;
        break;
    }
    case MenuOption::Achievements:
    {
        Logger::info() << "Entering achievements.";
        game.appMode = AppMode::Achievements;
        // C2b: entering the screen starts it on Achievements, so a visit never
        // inherits the section the last visit left behind. The switcher is state
        // inside this one mode; nothing about AppMode changes. This is InputHandler's
        // own member, so it is written directly -- no Game accessor, no new AppMode.
        achievementsSection_ = PresentationLayout::AchievementsSection::Achievements;
        break;
    }
    case MenuOption::GameRules:
    {
        Logger::info() << "Entering custom game rules.";
        game.appMode = AppMode::GameRules;
        game.gameRulesSelectedRow = 0;
        break;
    }
    case MenuOption::Statistics:
    {
        Logger::info() << "Entering statistics dashboard.";
        game.startStatsSession();
        // C1d -- the Hands tab's feeder. The Progress tab and the Leaks tab are fed at
        // SessionLifecycle's stats-dashboard entry with the recorded history; that entry
        // point is off-limits this round, and this is the round's own mouse-input file,
        // so the same read-once-at-entry shape lives here instead: the profile is read
        // ONCE on entering the dashboard, never per frame (the B28 defect), and stored
        // BY VALUE on the dashboard because getProfile() returns by value.
        if (game.statsDashboard)
        {
            const PlayerProfile entered = game.players[0].getProfile();
            game.statsDashboard->setHandsHistory(entered.getLongHistory());
        }
        game.appMode = AppMode::StatsDashboard;
        break;
    }
    case MenuOption::LoadShoeCode:
    {
        // The entry screen, not a session: a shoe cannot start until a code decodes. The buffer and any
        // previous rejection reason are cleared on entry, so the screen always opens clean.
        Logger::info() << "Entering shoe-code entry.";
        game.shoeCodeEntryClear();
        game.appMode = AppMode::ShoeCodeEntry;
        break;
    }
    case MenuOption::SimulationLab:
    {
        // The Lab's own entry: the mode owns its state machine, so the row's Enter/click
        // opens the SETUP screen (Phase::Setup) rather than starting a run. startSimulationLabSession
        // refuses FIRST (a Daily is a solved puzzle, rule 8) and sets persistsProgress(false)
        // before anything runs (rule 5), so nothing here is conditional.
        Logger::info() << "Entering the Simulation Lab.";
        game.startSimulationLabSession(0, 0, BetPolicyId::Flat, 0);
        break;
    }
    }
}

// ---------------------------------------------------------------------------
// B4c — the Simulation Lab's input path (AppMode::Simulation).
//
// A9 #5 is answered MODE, so the mode owns its input path exactly as it owns its state
// machine and its tick path: this handler is reached from its OWN case in processEvents(),
// and it consumes the choosing event rather than forwarding it. Setup editing: Up/Down
// choose the row, Left/Right adjust the selected value, Return starts the run, Escape
// returns to the menu. The rows are simlab::setupRows() — the same table the renderer
// draws and --print-layout emits (rule 7), so keyboard and click agree.
// ---------------------------------------------------------------------------

void InputHandler::processSimulationEvents(const sf::Event& event)
{
    if (auto clicked = event.getIf<sf::Event::MouseButtonPressed>())
    {
        if (clicked->button == sf::Mouse::Button::Left)
        {
            const int hovered = game.renderer.getHoveredSimulationLabRowIndex(game);
            if (hovered >= 0)
            {
                game.setSimulationLabRowForTest(hovered);
                activateSimulationLabOption(hovered);
            }
            // D2c — the run-history switch's click path. The rect, the hit test and
            // the click's meaning are the authored table's (valuecontrol::rect /
            // valuecontrol::clickAction), in WORLD units from mapPixelToCoords —
            // never window pixels (A3). The draw size is the view's own rect, read
            // through the same view transform the cursor uses, so the two cannot
            // separate at any window size.
            const sf::Vector2f topLeft =
                game.window.mapPixelToCoords(sf::Vector2i(0, 0));
            const sf::Vector2f bottomRight =
                game.window.mapPixelToCoords(
                    sf::Vector2i(static_cast<int>(game.window.getSize().x),
                                 static_cast<int>(game.window.getSize().y)));
            const sf::Vector2f world(bottomRight.x - topLeft.x, bottomRight.y - topLeft.y);
            const sf::Vector2f cursor =
                game.window.mapPixelToCoords(sf::Mouse::getPosition(game.window));
            for (const valuecontrol::Spec& s : valuecontrol::authoredControls())
            {
                if (s.name != "keep_run_history")
                    continue;
                const valuecontrol::ClickAction action =
                    valuecontrol::clickAction(s, cursor, world);
                if (action == valuecontrol::ClickAction::Up)
                    game.setKeepRunHistoryForTest(true);
                else if (action == valuecontrol::ClickAction::Down)
                    game.setKeepRunHistoryForTest(false);
                break;
            }
        }
        return;
    }

    const auto pressed = event.getIf<sf::Event::KeyPressed>();
    if (!pressed)
        return;

    if (pressed->code == sf::Keyboard::Key::Escape)
    {
        // The Lab's own exit: it writes nothing, so this is the one Escape path that must
        // NOT route through returnToMainMenu() (that path persists, and a Lab run has
        // nothing to persist — results are ephemeral).
        // D2c — from the history screen, Escape returns to Results; from Results it still
        // exits the Lab. The Results path is unchanged.
        if (game.simulationLabPhaseForTest() == simlab::Phase::History)
            game.returnSimulationLabToResults();
        else
            game.exitSimulationLabSession();
        return;
    }

    // C2a — the results screen's Enter re-runs the SAME seeded run, in place.
    // D2a — the results screen's Enter starts the SAME settings with a NEW seed.
    //
    // The operator's decision (DECISIONS_07.md D2a-1 + D2a-2, ANSWER 1): re-running the
    // same shoe never gives a different result, so the same-seed path is DELETED — there
    // is no key, no branch and no dead path left for it. Enter keeps its shape (Results
    // -> Running DIRECTLY, not back through Setup: the settings stay editable where they
    // are today, on simlab::Phase::Setup, and Enter from Results does NOT return there)
    // but what it starts is the NEXT run of the series: the seed is minted as
    // simlabSeedFor(setup) + the run counter, so the screen prints "seed #N" and run #3
    // of a setup is always the same shoe. The run goes through the ONE session starter,
    // Game::startSimulationLabSession, which calls the ONE run-begin helper, sets
    // persistsProgress(false) before anything runs, and owns the Daily refusal. No new
    // session starter, no new seed source, no second RNG, no OS RNG, and NOT
    // exitSimulationLabSession() (that zeroes the setup, so the re-run would silently
    // run 0 hands).
    if (game.simulationLabPhaseForTest() == simlab::Phase::Results)
    {
        if (pressed->code == sf::Keyboard::Key::Enter ||
            pressed->code == sf::Keyboard::Key::Space)
        {
            // The setup survives the re-run: these are the values the last run used.
            game.startSimulationLabSession(game.simulationLabHandsForTest(),
                                          game.simulationLabDecksForTest(),
                                          game.simulationLabPolicyForTest(),
                                          game.simulationLabBankrollForTest());
        }
        // D2c — the history screen is reached FROM Results (the operator's answer 2).
        // The Enter/Space path above is unchanged, byte for byte.
        else if (pressed->code == sf::Keyboard::Key::H)
            game.openSimulationLabHistory();
        return;
    }
    // Phase::Running: a run in flight swallows everything but Escape, so the app stays
    // responsive while the progress bar advances.
    if (game.simulationLabPhaseForTest() == simlab::Phase::Running)
        return;

    // D2c — the history screen's own keys. H or Enter returns to Results; everything
    // else is swallowed there, so the Results/Running paths below stay byte-identical.
    if (game.simulationLabPhaseForTest() == simlab::Phase::History)
    {
        if (pressed->code == sf::Keyboard::Key::H || pressed->code == sf::Keyboard::Key::Enter)
            game.returnSimulationLabToResults();
        return;
    }

    // D2c — the run-history switch, toggled by its authored key. The Spec's key and
    // its value strings are the table's, so nothing here repeats them.
    for (const valuecontrol::Spec& s : valuecontrol::authoredControls())
    {
        if (s.name != "keep_run_history")
            continue;
        if (pressed->code == static_cast<sf::Keyboard::Key>(s.key))
        {
            game.setKeepRunHistoryForTest(!game.keepRunHistory());
            return;
        }
        break;
    }
    const int n = static_cast<int>(simlab::setupRows().size());
    switch (pressed->code)
    {
    case sf::Keyboard::Key::Up:
    case sf::Keyboard::Key::W:
        game.setSimulationLabRowForTest((game.simulationLabRowForTest() - 1 + n) % n);
        break;
    case sf::Keyboard::Key::Down:
    case sf::Keyboard::Key::S:
        game.setSimulationLabRowForTest((game.simulationLabRowForTest() + 1) % n);
        break;
    case sf::Keyboard::Key::Left:
    case sf::Keyboard::Key::Right:
    {
        const int dir = pressed->code == sf::Keyboard::Key::Right ? 1 : -1;
        activateSimulationLabOption(game.simulationLabRowForTest(), dir);
        break;
    }
    case sf::Keyboard::Key::Enter:
    case sf::Keyboard::Key::Space:
        // Return starts the run. The mode owns the transition, so the handler only asks
        // for it — and the mode refuses by name rather than starting an empty run.
        game.confirmSimulationLabSetup();
        break;
    default:
        break;
    }
}

// The Lab's setup rows, shared by keyboard and click so both agree, exactly like
// activateMainMenuOption() does for the main menu. `direction` is the Left/Right step;
// 0 means "select this row" (click/Enter on a row), which is what the click path wants.
void InputHandler::activateSimulationLabOption(int index, int direction)
{
    const auto& rows = simlab::setupRows();
    if (index < 0 || static_cast<std::size_t>(index) >= rows.size())
        return;
    const std::string key = rows[static_cast<std::size_t>(index)].key;

    if (key == "hands")
    {
        const auto& options = simlab::handsOptions();
        const int count = static_cast<int>(options.size());
        int at = 0;
        for (int i = 0; i < count; ++i)
            if (options[static_cast<std::size_t>(i)] == game.simulationLabHandsForTest())
            {
                at = i;
                break;
            }
        if (direction != 0)
            at = (at + direction + count) % count;
        game.setSimulationLabHandsForTest(options[static_cast<std::size_t>(at)]);
        return;
    }
    if (key == "policy")
    {
        // The four B4a policies, cycled in the identity list's order — appended, never
        // inserted, so the Lab's list and BetPolicy.hpp's list cannot drift apart.
        // StrategyPolicy::CountAwareDeviations is a label with no deviation tables (B4a
        // §7), so it may be shown but cannot change a bet: it is not offered here.
        static const BetPolicyId cycle[] = {BetPolicyId::Flat, BetPolicyId::Kelly,
                                            BetPolicyId::RekoRamp, BetPolicyId::BasicStrategyNoCount};
        const int count = static_cast<int>(sizeof(cycle) / sizeof(cycle[0]));
        int at = 0;
        for (int i = 0; i < count; ++i)
            if (cycle[i] == game.simulationLabPolicyForTest())
            {
                at = i;
                break;
            }
        if (direction != 0)
            at = (at + direction + count) % count;
        game.setSimulationLabPolicyForTest(cycle[static_cast<std::size_t>(at)]);
        return;
    }
    if (key == "bankroll")
    {
        const auto& options = simlab::bankrollOptions();
        const int count = static_cast<int>(options.size());
        int at = 0;
        for (int i = 0; i < count; ++i)
            if (options[static_cast<std::size_t>(i)] == game.simulationLabBankrollForTest())
            {
                at = i;
                break;
            }
        if (direction != 0)
            at = (at + direction + count) % count;
        game.setSimulationLabBankrollForTest(options[static_cast<std::size_t>(at)]);
    }
}

// Pause-menu activation for Enter/click: see activateMainMenuOption(). Only runs while paused
// (AppMode::Paused); Restart/QuitToMenu persist the finished shoe record before changing mode.
void InputHandler::activatePauseOption(Game &game, PauseOption option)
{
    switch (option)
    {
    case PauseOption::Resume:
        game.appMode = AppMode::Playing;
        break;
    case PauseOption::Restart:
        game.bookShoeProgress(false);
        game.startNewGame();
        break;
    case PauseOption::QuitToMenu:
    {
        // Stamp the current table settings first: this is the last save on the way out
        // the player count / speed / counting style survive to the next launch.
        game.rememberTableSettings();
        game.bookShoeProgress(true);
        // D5c: the tournament's second exit route. Same gate as returnToMainMenu's -- a
        // tournament that refused the player's speed at entry has to hand it back on every
        // way out, so pausing and quitting restores exactly what the player asked for.
        game.restoreSpeedAfterTournament();
        game.appMode = AppMode::MainMenu;
        game.menuSelection = MenuOption::PlayGame;
        break;
    }
    }
}

// Shared by keyboard arrows and the mouse wheel. `forward` = "advance" (like Down/Right): step once
// around the main-menu cycle.
//
// Index-driven off mainMenuItems(), which is already the single source of truth for rows, hover bands
// and click selection. The previous body was a hand-written switch over every option in both
// directions, and it is the reason three options (Achievements / Custom Game Rules / Statistics) were
// unreachable by arrow keys -- a new row had to be added to two switches, and was not. Navigation now
// cannot drift from the table: adding a row here is the only edit a new menu option needs.
void InputHandler::navigateMenu(bool forward)
{
    const auto& items = mainMenuItems();
    const int n = static_cast<int>(items.size());
    if (n == 0)
        return;

    int index = -1;
    for (int i = 0; i < n; ++i)
    {
        if (items[static_cast<std::size_t>(i)].option == game.menuSelection)
        {
            index = i;
            break;
        }
    }

    // A selection that is not in the table (a value option, or a stale value) snaps to the top row
    // rather than stepping through an index that does not exist.
    if (index < 0)
    {
        game.menuSelection = items[0].option;
        return;
    }

    index = (index + (forward ? 1 : -1) + n) % n;
    game.menuSelection = items[static_cast<std::size_t>(index)].option;
}

// D5c: the name of a refused speed, for the line the tournament screen shows. File-local, the
// same grounds as every other screen-local helper in this file: the enum has no operator<< and
// the string is read back through Game's accessor rather than rebuilt anywhere else. ASCII only.
static const char* speedNameOf(GameSpeed speed)
{
    switch (speed)
    {
    case GameSpeed::Fast:      return "Fast";
    case GameSpeed::Normal:    return "Normal";
    case GameSpeed::Slow:      return "Slow";
    case GameSpeed::AutoPlay:  return "AutoPlay";
    case GameSpeed::Hyper:     return "Hyper";
    case GameSpeed::Gamer:     return "Gamer";
    }
    return "Normal";
}

// Single source of truth for cycling the main menu's Speed row (Fast -> Normal -> Slow -> AutoPlay -> Fast).
// Shared by arrow keys, the mouse wheel, and Left/Right
// stopping at either end. `direction` is +1 to advance or -1 to step back; +4 keeps the index positive
// before modulo so wraparound works in both directions.
void InputHandler::cycleGameSpeed(Game &game, int direction)
{
    constexpr const GameSpeed order[6] = {
        GameSpeed::Fast, GameSpeed::Normal, GameSpeed::Slow, GameSpeed::AutoPlay, GameSpeed::Hyper, GameSpeed::Gamer};

    int idx = 0;
    for (int i = 0; i < 6; ++i)
        if (order[i] == game.gameSpeed)
        {
            idx = i;
            break;
        }

    idx = (idx + direction + 6) % 6;

    GameSpeed next = order[idx];
    // D5c: the tournament's speed boundary. The 6-value table above is NOT edited -- the main
    // game keeps AutoPlay, Hyper and Gamer. Only while a tournament is live does the lever step
    // through the three playable values, and a step that WOULD have landed on a refused tier
    // arms the same line the banner shows, so the operator sees why nothing moved (the named
    // predicate Game::tournamentAllowsAutoPlay is the single source of that decision).
    if (game.tournamentActive_)
    {
        constexpr const GameSpeed playable[3] = {GameSpeed::Fast, GameSpeed::Normal, GameSpeed::Slow};
        int pidx = 1;
        for (int i = 0; i < 3; ++i)
            if (playable[i] == game.gameSpeed)
            {
                pidx = i;
                break;
            }
        const GameSpeed landed = playable[(pidx + direction + 3) % 3];
        if (landed != next)
            game.tournamentSpeedRefusal_ = std::string(speedNameOf(next)) + " is refused in a tournament - speed is Normal";
        next = landed;
    }

    if (game.gameSpeed != next)
    {
        game.gameSpeed = next;
        switch (next)
        {
        case GameSpeed::Fast:      Logger::info() << "Game speed set to Fast."; break;
        case GameSpeed::Normal:    Logger::info() << "Game speed set to Normal."; break;
        case GameSpeed::Slow:      Logger::info() << "Game speed set to Slow."; break;
        case GameSpeed::AutoPlay:  Logger::info() << "Game speed set to AutoPlay."; break;
        case GameSpeed::Hyper:     Logger::info() << "Game speed set to Hyper."; break;
        case GameSpeed::Gamer:     Logger::info() << "Game speed set to Gamer."; break;
        }
    }
}

// Advances a value option (player count or game speed) in the given direction, matching the
// Left/Right handling so mouse-wheel scrolling changes values exactly like the arrow keys do.
// `option` is whichever row is under the cursor when called from scroll handling
// changes a value without that row having to be keyboard-selected first (game.menuSelection).
void InputHandler::adjustValue(bool forward, MenuOption option)
{
    switch (option)
    {
    case MenuOption::PlayerCount:
        if (forward && game.playerCount < 6)
            game.setPlayerCount(game.playerCount + 1);
        else if (!forward && game.playerCount > 1)
            game.setPlayerCount(game.playerCount - 1);
        break;
    case MenuOption::GameSpeed:
        // Cycle Fast -> Normal -> Slow -> AutoPlay -> Fast (and reverse) with wraparound: see cycleGameSpeed().
        cycleGameSpeed(game, forward ? 1 : -1);
        break;
    }
}

// =============================================================================
// C3a: the review screen's SECOND copy action. Two copy actions, two names, two
// producers -- `C` (the full replay record) stays exactly where it is, in
// Replay::processEvents, and is not moved, renamed or re-routed here. `S` is the
// seed-only copy: it hands a friend the shoe to REBUILD (rule 1: a seed rebuilds a
// shoe only together with its deck count), not the result. It lives here rather
// than in Replay because src/Replay.cpp is another round's file, and the record
// is reached through Replay's one header-only accessor. The record is passed in
// rather than read here because a file-local static is not a member of InputHandler
// and so cannot reach Game's private replay; the call site resolves it.
// File-local on the same grounds as every other screen-local handler in this file:
// no new InputHandler.hpp member.
// =============================================================================
static void copySelectedShoeSeedOnly(const ShoeRecord* record)
{
    if (record == nullptr)
    {
        Logger::warn() << "Seed-only copy refused: no shoe is selected.";
        return;
    }

    const std::string text = shoeshare::seedOnlyText(*record);
    if (text.empty())
    {
        // A refusal leaves the clipboard exactly as it was: losing what the player
        // had already copied is worse than a key that does nothing.
        Logger::info() << "Seed-only copy refused: this shoe's order is not reproducible from a seed "
                          "(a continued shoe, a Daily, or a guest).";
        return;
    }

    sf::Clipboard::setString(sf::String(text));
    // The byte count is the artifact: clipboard CONTENTS are not measurable headless,
    // so the log line is what proves the copy ran and what it wrote.
    Logger::info() << "Shuffle seed copied to the clipboard (" << text.size() << " bytes).";
}

void InputHandler::processEvents()
{
    // Decay the rules-config mouse-wheel rate-limit cooldown by this frame's real elapsed time (once per frame)
    // scrolling is throttled to at most one action per SCROLL_RATE_LIMIT_SECONDS regardless of frame rate. See processRulesEvents().
    scrollCooldown_ = scrollCooldown_ > game.deltaTime ? scrollCooldown_ - game.deltaTime : 0.f;

    while (true)
    {
        auto event = game.window.pollEvent();
        
        if (!event.has_value())
            break;

        if (event->is<sf::Event::Closed>())
        {
            Logger::info("=== Closing game ===");
            PlayerProfile closeProfile = game.players[0].getProfile();
            // stamp the current unlocked-achievement ids before saving on exit.
            game.achievementManager_.persistUnlockedTo(closeProfile.unlockedAchievementIds);
            game.players[0].updateProfile(closeProfile);
            game.saveProgress();
            game.window.close();
            return;
        }

        if (event->is<sf::Event::Resized>())
        {
            game.renderer.resizeView(game.window, game.gameView);
            continue;
        }

        switch (game.appMode)
        {
        case AppMode::MainMenu:
            processMenuEvents(event.value());
            break;
        case AppMode::Playing:
            processGameEvents(event.value());
            break;
        case AppMode::Paused:
            processPauseEvents(event.value());
            break;
        case AppMode::StrategyTrainer:
            processTrainerEvents(event.value());
            break;
        case AppMode::Tournament:
            processTournamentEvents(event.value());
            break;
        case AppMode::StatsDashboard:
            processStatsDashboardEvents(event.value());
            break;
        case AppMode::Achievements:
            processAchievementEvents(event.value());
            break;
        case AppMode::GameRules:
            processRulesEvents(event.value());
            break;
        case AppMode::NameEntry:
            processNameEntryEvents(event.value());
            break;
        case AppMode::ShoeCodeEntry:
            processShoeCodeEntryEvents(event.value());
            break;
        case AppMode::DailySummary:
            processDailySummaryEvents(event.value());
            break;
        case AppMode::DailyHistory:
            processDailyHistoryEvents(event.value());
            break;
        // B2b: a SEPARATE case -- the Replay pair above forwards every event into
        // replay->processEvents(), which is the double-fire defect (the click that
        // chooses a branch would also act inside the branch). This mode's handler
        // consumes the choosing event and returns.
        case AppMode::ReplayFork:
            processReplayForkEvents(event.value());
            break;
        // B4c: the Simulation Lab's OWN case and OWN handler -- the mode owns its input
        // path exactly like it owns its state machine and its tick path (A9 #5 is answered
        // MODE). Consuming the event here is what keeps the Enter that starts a run from
        // also acting inside the run.
        case AppMode::Simulation:
            processSimulationEvents(event.value());
            break;
        case AppMode::ReplayHistory:
        case AppMode::ReplayPlaying:
        {
            sf::Event replayEvent = event.value();
            // `S` is intercepted BEFORE the forward: the seed-only copy is this round's action,
            // and Replay's own key switch (which owns `C`, the full record) is not touched.
            // Only the HistoryList view has a selected row, so only there does the key mean
            // anything -- in Playing mode S keeps meaning whatever the replay gives it.
            if (game.appMode == AppMode::ReplayHistory &&
                game.replay->getMode() == Replay::Mode::HistoryList &&
                replayEvent.is<sf::Event::KeyPressed>() &&
                replayEvent.getIf<sf::Event::KeyPressed>()->code == sf::Keyboard::Key::S)
            {
                copySelectedShoeSeedOnly(game.replay->selectedShoeRecord());
                break; // consumed: the key cannot also act inside the list
            }
            game.replay->processEvents(replayEvent);
            if (game.appMode == AppMode::ReplayHistory &&
                replayEvent.is<sf::Event::KeyPressed>() &&
                replayEvent.getIf<sf::Event::KeyPressed>()->code == sf::Keyboard::Key::Escape)
            {
                game.appMode = AppMode::MainMenu;
                game.menuSelection = MenuOption::PlayGame;
            }
            break;
        }
        }
    }
}

// keyboard drives the trainer directly. H/S/D/P/Y/I choose the play to grade; Enter/Space starts or restarts a fresh shoe; Escape returns the main menu. Grading uses submitAction(char)
// B5a: while the chooser is up it owns the screen -- Up/Down move the selection, Enter/Space or a click
// confirms it, Escape leaves. The choosing event is CONSUMED here and returns, so the click/Enter that
// picks a branch cannot also act inside the branch (U1's shape, the same consume-and-return
// processReplayForkEvents uses). H/S/D/P/R stay reachable only after the chooser is gone.
void InputHandler::processTrainerEvents(const sf::Event& event)
{
    if (game.trainer && game.trainer->chooserActiveForTest())
    {
        if (auto clicked = event.getIf<sf::Event::MouseButtonPressed>())
        {
            if (clicked->button == sf::Mouse::Button::Left)
            {
                auto pos = sf::Mouse::getPosition(game.window);
                const int row = game.trainer->chooserIndexAt(static_cast<float>(pos.x), static_cast<float>(pos.y),
                                                            static_cast<float>(game.window.getSize().x),
                                                            static_cast<float>(game.window.getSize().y));
                if (row >= 0)
                {
                    const practice::Branch chosen = practice::branchOf(row);
                    game.trainer->chooseBranch(chosen);
                    if (chosen == practice::Branch::BasicStrategy)
                        game.startTrainerSession(); // exactly one session, and only for the branch that runs one
                    else if (chosen == practice::Branch::Counting)
                    {
                        // B5b (milestone 5): the Counting branch arms the drill -- its OWN shoe and
                        // its OWN practice stack, never a trainer session (tests/test_practice_chooser
                        // .cpp pins that the trainer's deck stays empty) and never Game::confirmBet,
                        // which is what escrows career money. The scale follows the game's counting
                        // style so the drill teaches the number the player's own screen shows.
                        // rule 5: the session says so with the shared predicate -- the gate is
                        // restored in returnToMainMenu, so no later session inherits the opt-out.
                        // D6e (the DECK-SEAM): the deck count and the seed are the trainer's NAMED
                        // state -- the authored control's value and the session's counter-minted
                        // seed -- never a literal at a call site. The one door is
                        // StrategyTrainer::startDrill, which mints the seed and applies any count
                        // stepped mid-shoe.
                        game.trainer->startDrill(game.countingStyleForTest() ==
                                                     static_cast<int>(BasicStrategy::CountingStyle::REKO)
                                                 ? drill::CountScale::Reko
                                                 : drill::CountScale::HiLo);
                        // D6b: the drill trains the COUNT, so the number is hidden from the first
                        // card -- the arm site states the default rather than leaving it implied.
                        // The drill's own speed stays at its default (Steady); the main game's
                        // speed is never read or written here (milestone 4: the round-trip).
                        game.trainer->setCountRevealedForTest(false);
                        // D6c: the quiz is ON for this branch (no modifier, no toggle built this
                        // round -- a HUD switch is D6d's valuecontrol shape), and its ENTRY state
                        // is no box: the first one opens at the end of the first round. The arm
                        // site states that default rather than leaving it implied.
                        StrategyTrainer::setQuizForTest(StrategyTrainer::QuizStage::Off);
                        // D6d: the same stated default for the prompt modifier -- OFF is named at
                        // the arm site, not implied by the header.
                        game.trainer->setPromptOnForTest(false);
                        game.setPersistsProgress(false);
                    }
                }
            }
            return; // a click is handled here; it never reaches the branch's own input path
        }

        auto pressed = event.getIf<sf::Event::KeyPressed>();
        if (!pressed)
            return;

        switch (pressed->code)
        {
        case sf::Keyboard::Key::Up:
            game.trainer->moveChooserRow(-1);
            return;
        case sf::Keyboard::Key::Down:
            game.trainer->moveChooserRow(+1);
            return;
        case sf::Keyboard::Key::Space:
        case sf::Keyboard::Key::Enter:
        {
            // The chooser cannot be skipped: with no row selected, Enter chooses nothing and starts nothing.
            const int row = game.trainer->chooserRowForTest();
            if (row < 0)
                return;
            const practice::Branch chosen = practice::branchOf(row);
            game.trainer->chooseBranch(chosen);
            if (chosen == practice::Branch::BasicStrategy)
                game.startTrainerSession();
            else if (chosen == practice::Branch::Counting)
            {
                // B5b (milestone 5): the same arm as the click path -- one branch, one door. The
                // drill owns its shoe and its practice stack, so no trainer session is started and
                // the trainer's deck stays empty (tests/test_practice_chooser.cpp stays green).
                // D6e (the DECK-SEAM): the same one door as the click path -- the deck count is
                // the trainer's named value and the seed is the session's counter-minted one.
                game.trainer->startDrill(game.countingStyleForTest() ==
                                             static_cast<int>(BasicStrategy::CountingStyle::REKO)
                                         ? drill::CountScale::Reko
                                         : drill::CountScale::HiLo);
                // D6b: the same arm as the click path -- one branch, one door. The count is hidden
                // on entry, and the drill's own speed is left at its default.
                game.trainer->setCountRevealedForTest(false);
                // D6c: the same arm as the click path -- the quiz is ON for this branch and its
                // entry state is no box (the first one opens at the end of the first round).
                StrategyTrainer::setQuizForTest(StrategyTrainer::QuizStage::Off);
                // D6d: the same stated default as the click path -- the prompt is OFF on entry.
                game.trainer->setPromptOnForTest(false);
                game.setPersistsProgress(false);
            }
            return; // the Enter that chose a branch graded nothing inside it
        }
        case sf::Keyboard::Key::Escape:
            returnToMainMenu(game, "practice tool");
            return;
        }
        return; // while the chooser is up, nothing else reaches the branch's own input path
    }

    // Mouse clicks on the action buttons (drawn by the trainer). The five plays remain available via keyboard below; this lets
    // D6c (the focus rule): while the count box is open the click IS the fifth play, so it is
    // suspended here -- the box owns the input, and on close the path below runs byte-for-byte as
    // today (restored EXACTLY, no reordering, no new case).
    if (game.trainer && StrategyTrainer::quizActive() && event.getIf<sf::Event::MouseButtonPressed>())
        return;
    // either input grade an answer. buttonIndexAt() recomputes the same button geometry draw() renders
    // exactly. submitAction() is a no-op while no question is live
    if (auto clicked = event.getIf<sf::Event::MouseButtonPressed>())
    {
        if (clicked->button == sf::Mouse::Button::Left)
        {
            // D6d: an open prompt owns the click -- it resolves through the prompt's own boxes and
            // returns, so the click that answers the prompt never also grades an action through
            // buttonIndexAt/submitAction (the consume-and-return shape the chooser uses).
            if (game.trainer->promptActive())
            {
                const auto pos = sf::Mouse::getPosition(game.window);
                const int idx = game.trainer->promptIndexAt(static_cast<float>(pos.x), static_cast<float>(pos.y),
                                                           static_cast<float>(game.window.getSize().x),
                                                           static_cast<float>(game.window.getSize().y));
                if (idx >= 0)
                    game.trainer->clickPrompt(idx);
                return;
            }
            // D6d: the drill's own HUD switch, clicked through the authored table -- the rect, the
            // hit test and the click's meaning are the Spec's, in WORLD units from mapPixelToCoords
            // (the D2c shape at :313-339), never window pixels.
            {
                const sf::Vector2f topLeft = game.window.mapPixelToCoords(sf::Vector2i(0, 0));
                const sf::Vector2f bottomRight = game.window.mapPixelToCoords(
                    sf::Vector2i(static_cast<int>(game.window.getSize().x),
                                 static_cast<int>(game.window.getSize().y)));
                const sf::Vector2f world(bottomRight.x - topLeft.x, bottomRight.y - topLeft.y);
                const sf::Vector2f cursor = game.window.mapPixelToCoords(sf::Mouse::getPosition(game.window));
                for (const valuecontrol::Spec& s : valuecontrol::authoredControls())
                {
                    if (s.name != "drill_npc_prompt")
                        continue;
                    const valuecontrol::ClickAction action = valuecontrol::clickAction(s, cursor, world);
                    if (action == valuecontrol::ClickAction::Up)
                        game.trainer->setPromptOnForTest(true);
                    else if (action == valuecontrol::ClickAction::Down)
                        game.trainer->setPromptOnForTest(false);
                    break;
                }
            }
            auto pos = sf::Mouse::getPosition(game.window);
            int idx = game.trainer->buttonIndexAt(static_cast<float>(pos.x), static_cast<float>(pos.y),
                                                  static_cast<float>(game.window.getSize().x),
                                                  static_cast<float>(game.window.getSize().y));
            if (idx >= 0)
                game.trainer->submitAction(game.trainer->buttonActions()[idx]);
            // D6e: the deck count's CLICK path -- the rect, the hit test and the click's meaning
            // are D0b's authored table (valuecontrol::rect / valuecontrol::clickAction), in WORLD
            // units from mapPixelToCoords -- never window pixels (the shape at :300-:345). The
            // step goes through the trainer's own stepper, so the clamp is the Spec's.
            if (game.trainer && game.trainer->branchForTest() == practice::Branch::Counting)
            {
                const sf::Vector2f topLeft = game.window.mapPixelToCoords(sf::Vector2i(0, 0));
                const sf::Vector2f bottomRight = game.window.mapPixelToCoords(
                    sf::Vector2i(static_cast<int>(game.window.getSize().x),
                                 static_cast<int>(game.window.getSize().y)));
                const sf::Vector2f world(bottomRight.x - topLeft.x, bottomRight.y - topLeft.y);
                const sf::Vector2f cursor =
                    game.window.mapPixelToCoords(sf::Mouse::getPosition(game.window));
                for (const valuecontrol::Spec& s : valuecontrol::authoredControls())
                {
                    if (s.name != "drill_decks")
                        continue;
                    const valuecontrol::ClickAction action = valuecontrol::clickAction(s, cursor, world);
                    if (action == valuecontrol::ClickAction::Up)
                        game.trainer->stepDrillDeckCount(1);
                    else if (action == valuecontrol::ClickAction::Down)
                        game.trainer->stepDrillDeckCount(-1);
                    break;
                }
            }
        }
        return; // a left-click is handled here; everything else falls through to the key handling below
    }

    auto pressed = event.getIf<sf::Event::KeyPressed>();
    if (!pressed)
        return;

    // D6c (the focus rule): while the count box is open it owns the input. The digit keys,
    // `Add` (+) and `Subtract` (-) feed the box, Backspace edits it, Enter/Space submits the
    // answer, Escape leaves the branch (which restores the persistence gate exactly as the switch
    // below does) -- and EVERY other key returns, so the five plays (H/D/S/P/R + Enter/Space),
    // the reveal key and the speed key reach nothing. When the box is closed this branch is not
    // taken at all and the switch below runs byte-for-byte as today: the plays are restored
    // EXACTLY, with no reordering and no new case.
    if (game.trainer && StrategyTrainer::quizActive())
    {
        switch (pressed->code)
        {
        case sf::Keyboard::Key::Num0: StrategyTrainer::appendQuizKey('0'); return;
        case sf::Keyboard::Key::Num1: StrategyTrainer::appendQuizKey('1'); return;
        case sf::Keyboard::Key::Num2: StrategyTrainer::appendQuizKey('2'); return;
        case sf::Keyboard::Key::Num3: StrategyTrainer::appendQuizKey('3'); return;
        case sf::Keyboard::Key::Num4: StrategyTrainer::appendQuizKey('4'); return;
        case sf::Keyboard::Key::Num5: StrategyTrainer::appendQuizKey('5'); return;
        case sf::Keyboard::Key::Num6: StrategyTrainer::appendQuizKey('6'); return;
        case sf::Keyboard::Key::Num7: StrategyTrainer::appendQuizKey('7'); return;
        case sf::Keyboard::Key::Num8: StrategyTrainer::appendQuizKey('8'); return;
        case sf::Keyboard::Key::Num9: StrategyTrainer::appendQuizKey('9'); return;
        case sf::Keyboard::Key::Add: StrategyTrainer::appendQuizKey('+'); return;
        case sf::Keyboard::Key::Subtract: StrategyTrainer::appendQuizKey('-'); return;
        case sf::Keyboard::Key::Backspace: StrategyTrainer::quizBackspace(); return;
        case sf::Keyboard::Key::Space:
        case sf::Keyboard::Key::Enter:
            StrategyTrainer::submitQuizAnswer(); // Enter submits the ANSWER, not a session
            return;
        case sf::Keyboard::Key::Escape:
            returnToMainMenu(game, "strategy trainer");
            return;
        default:
            return; // the five plays and the branch's two controls are suspended
        }
    }

    // D6e: the deck count's KEY is the authored Spec's key -- never a literal key code here (the
    // D2c shape at :411). The case is gated to the Counting branch, so the Basic Strategy branch's
    // 'D' below stays its Double action: one key, two meanings, one branch each.
    if (game.trainer && game.trainer->branchForTest() == practice::Branch::Counting)
    {
        for (const valuecontrol::Spec& s : valuecontrol::authoredControls())
        {
            if (s.name != "drill_decks")
                continue;
            if (pressed->code == static_cast<sf::Keyboard::Key>(s.key))
            {
                game.trainer->stepDrillDeckCount(1);
                return;
            }
            break;
        }
    }

    switch (pressed->code)
    {
    case sf::Keyboard::Key::H: game.trainer->submitAction('H'); break;
    case sf::Keyboard::Key::S: game.trainer->submitAction('S'); break;
    case sf::Keyboard::Key::D: game.trainer->submitAction('D'); break;
    case sf::Keyboard::Key::P: game.trainer->submitAction('P'); break;
    case sf::Keyboard::Key::Y:
    case sf::Keyboard::Key::R: game.trainer->submitAction('R'); break;
    // D6b: the Counting branch's two controls, both unbound in this handler (C's only other
    // bindings are in other handlers at :1443/:1981; F appears nowhere in the repo). Each case
    // names its action, and the footer line countingScreenLines() appends names them too. Neither
    // reads nor writes the main game's speed -- the drill's 3 speeds are its own state.
    case sf::Keyboard::Key::C: game.trainer->toggleCountRevealed(); break;
    case sf::Keyboard::Key::F: game.trainer->cycleDrillSpeed(1); break;
    case sf::Keyboard::Key::Space:
    case sf::Keyboard::Key::Enter:
        // D6e (milestone 5): the manual HUD restart. On the Counting branch it RE-ENTERS the shoe
        // at the CURRENT deck count with a fresh counter-minted seed printed on screen -- the one
        // door, startDrill. On the Basic Strategy branch the key keeps starting its session.
        if (game.trainer && game.trainer->branchForTest() == practice::Branch::Counting)
            game.trainer->startDrill(game.countingStyleForTest() ==
                                        static_cast<int>(BasicStrategy::CountingStyle::REKO)
                                    ? drill::CountScale::Reko
                                    : drill::CountScale::HiLo);
        else
            game.startTrainerSession();
        break;
    case sf::Keyboard::Key::Escape:
        returnToMainMenu(game, "strategy trainer");
        break;
    // D6d: the drill's own HUD switch. The key is the authored Spec's (77 = 'M'); nothing here
    // repeats the number, and the click path above reads the same Spec.
    case sf::Keyboard::Key::M: game.trainer->togglePrompt(); break;
    }
}

// keyboard drives the tournament. Enter/Space steps to the next round immediately (the mode
// B2b — the Decision Fork study mode. Its OWN handler, reached from its OWN case above:
// the Replay pair forwards every event into replay->processEvents(), so routing this mode
// through that case would let the click that chooses a branch also act INSIDE the branch
// (the double-fire defect). Consume-and-return, exactly like processTrainerEvents: one
// choosing event resolves exactly one branch and nothing else runs. Escape leaves through
// the mode's own exit path -- ReplayPlaying, never the main menu, and never
// returnToMainMenu (that path persists).
void InputHandler::processReplayForkEvents(const sf::Event& event)
{
    if (auto pressed = event.getIf<sf::Event::KeyPressed>())
    {
        if (pressed->code == sf::Keyboard::Key::Escape)
        {
            game.exitReplayFork();
            return;
        }
        // One case per key, each naming its action char -- the shape processTrainerEvents
        // uses (src/InputHandler.cpp:396-401). sf::Keyboard::Key is an enum and does NOT
        // convert to the `char action` parameter; collapsing the cases and forwarding
        // pressed->code is the defect that broke the build.
        switch (pressed->code)
        {
        case sf::Keyboard::Key::H: game.selectReplayForkBranch('H'); break;
        case sf::Keyboard::Key::S: game.selectReplayForkBranch('S'); break;
        case sf::Keyboard::Key::D: game.selectReplayForkBranch('D'); break;
        case sf::Keyboard::Key::P: game.selectReplayForkBranch('P'); break;
        case sf::Keyboard::Key::R: game.selectReplayForkBranch('R'); break;
        }
        return; // a key is handled here; nothing falls through to the live round
    }

    if (event.getIf<sf::Event::MouseButtonPressed>())
    {
        // The strip's branch buttons: the click resolves the ONE fork on screen. No
        // window geometry is needed here -- the mode has exactly one active fork, and
        // the renderer (B2c) draws the buttons over it.
        game.selectReplayForkBranch('S');
        return;
    }
}
// also auto-advances hands via Game::update); Escape returns to the main menu. Guards the shared tournament
// games - which never build it - can't crash when input is processed.
// Drives tournament play through the SAME input path as an ordinary game (betting arrows + H/S/D/P/Y/side-bets), so a tournament
// really plays like a normal shoe with the human seat making decisions -- only the rules differ (see Tournament). While the
// tournament is running, processGameEvents handles everything including Escape-to-pause; once it is complete, only Escape does
// anything (it leaves straight back to the main menu) so the leaderboard holds until the player quits. N starts the next
// stage from a parked table -- the same seam the shoe end fires -- and is handled BEFORE the completion gate, so the
// operator always has a visible way to start the next stage (the Daily's R-at-GameOver key is the precedent).
void InputHandler::processTournamentEvents(const sf::Event& event)
{
    // Escape always returns to the main menu -- exactly like the other four per-mode handlers (a single shared call instead of
    // a duplicated block), so test_input_return_to_main_menu.cpp's shared assertion still holds. Live betting arrows + H/S/D/P/Y
    // and side-bets below share ordinary play through processGameEvents, so the human seat makes real decisions on the same path.
    if (auto pressed = event.getIf<sf::Event::KeyPressed>())
    {
        if (pressed->code == sf::Keyboard::Key::Escape)
            returnToMainMenu(game, "tournament mode");
        // D5b: the run's own tempo, stepped by its authored key. The key code comes
        // from the Spec (never a literal), the step goes through the SAME seam the
        // click takes, and the case sits before the completion gate so the operator
        // can set the pace from the parked table the shoe end leaves behind.
        else if (const valuecontrol::Spec* tempo = game.tournamentTempoSpec();
                 tempo && pressed->code == static_cast<sf::Keyboard::Key>(tempo->key))
            game.stepTournamentTempo(1);
        // Handled before the completion gate and before processGameEvents, so it works from the parked table
        // the shoe end leaves behind and never collides with ordinary play's key set. One key, one case.
        else if (pressed->code == sf::Keyboard::Key::N)
            game.startNextTournamentStage();
        else if (!game.tournament || !game.tournament->isComplete())
            processGameEvents(event);   // a live stage: ordinary betting/decision input
        // once the final stage has run out, Escape is the only key handled here so the leaderboard holds.
        return;
    }

    // Mouse clicks likewise share ordinary play while a stage is live; after completion nothing but Escape is handled.
    // D5b: the HUD tempo control's click path first -- the rect, the hit test and the
    // click's meaning are the authored table's (valuecontrol::rect / valuecontrol::clickAction),
    // in WORLD units from mapPixelToCoords, never window pixels (A3). A click inside the
    // rect is consumed by the control; every other click still reaches ordinary play.
    if (auto clicked = event.getIf<sf::Event::MouseButtonPressed>())
    {
        if (clicked->button == sf::Mouse::Button::Left && game.tournamentActive_ && game.tournament)
        {
            const sf::Vector2f topLeft = game.window.mapPixelToCoords(sf::Vector2i(0, 0));
            const sf::Vector2f bottomRight =
                game.window.mapPixelToCoords(sf::Vector2i(static_cast<int>(game.window.getSize().x),
                                                         static_cast<int>(game.window.getSize().y)));
            const sf::Vector2f world(bottomRight.x - topLeft.x, bottomRight.y - topLeft.y);
            const sf::Vector2f cursor = game.window.mapPixelToCoords(sf::Mouse::getPosition(game.window));
            if (const valuecontrol::Spec* tempo = game.tournamentTempoSpec())
            {
                const valuecontrol::ClickAction action = valuecontrol::clickAction(*tempo, cursor, world);
                if (action == valuecontrol::ClickAction::Up)
                {
                    game.stepTournamentTempo(1);
                    return;
                }
                if (action == valuecontrol::ClickAction::Down)
                {
                    game.stepTournamentTempo(-1);
                    return;
                }
            }
        }
    }
    if (!game.tournament || !game.tournament->isComplete())
        processGameEvents(event);
}

// keyboard drives the tabbed browse view. Left/Right cycle tabs (advanceTab); Escape
// returns to the main menu. Guards the shared dashboard
// is processed, mirroring processTournamentEvents().
// D1a -- the Profits tab's scroll rate limit, the same pattern as
// gameRulesScrollRateLimitSeconds below: the cooldown decays by real time once per
// frame in processEvents() (:603), so a fast wheel cannot skip the whole history.
constexpr float profitsScrollRateLimitSeconds = 0.15f; // ~6 scrolls/sec cap
void InputHandler::processStatsDashboardEvents(const sf::Event& event)
{
    if (auto pressed = event.getIf<sf::Event::KeyPressed>())
    {
        switch (pressed->code)
        {
        case sf::Keyboard::Key::Left:
            if (game.statsDashboard)
                game.statsDashboard->prevTabForTest();
            break;
        case sf::Keyboard::Key::Right:
            if (game.statsDashboard)
                game.statsDashboard->nextTabForTest();
            break;
        // The Progress tab's two axes, on two separate controls. Up/Down moves the SOURCE (which
        // recorded history the top chart reads); S moves the SCOPE (this shoe vs this session, the U12
        // axis). They are deliberately not one switch: a source names a recorded history and a scope
        // names a play window, and offering them as siblings is offering two incommensurable things
        // (decided in CONTEXT §5; the idea is `IDEAS.md` #6).
        case sf::Keyboard::Key::Up:
            if (game.statsDashboard)
                game.statsDashboard->cycleProgressSource();
            break;
        case sf::Keyboard::Key::Down:
            if (game.statsDashboard)
                game.statsDashboard->cycleProgressSource();
            break;
        case sf::Keyboard::Key::S:
            if (game.statsDashboard)
                game.statsDashboard->toggleProgressScope();
            break;
        // D1a -- the Profits tab's scroll, on the keyboard. Left/Right already cycle
        // tabs (:921-928), so the scroll is PageUp/PageDown -- up = NEWER, one screen
        // per press (D1a-1 = (b)); the wheel does the same thing. A control that is
        // not printed in the tab's hint is a control that is never found, and the
        // Profits hint prints these two.
        case sf::Keyboard::Key::PageUp:
            if (game.statsDashboard && game.statsDashboard->currentTabForTest() == StatsDashboard::Tab::Profits &&
                scrollCooldown_ <= 0.f)
            {
                const sf::Vector2f view = game.window.getView().getSize();
                game.statsDashboard->scrollProfits(1, view.x, view.y);
                scrollCooldown_ = profitsScrollRateLimitSeconds;
            }
            break;
        case sf::Keyboard::Key::PageDown:
            if (game.statsDashboard && game.statsDashboard->currentTabForTest() == StatsDashboard::Tab::Profits &&
                scrollCooldown_ <= 0.f)
            {
                const sf::Vector2f view = game.window.getView().getSize();
                game.statsDashboard->scrollProfits(-1, view.x, view.y);
                scrollCooldown_ = profitsScrollRateLimitSeconds;
            }
            break;
        case sf::Keyboard::Key::Escape:
            returnToMainMenu(game, "statistics dashboard");
            break;
        }
    }

    // D1a -- the wheel scrolls the Profits tab through the full history. The
    // hit-test and the rate limit are the same world-unit idiom the Game Rules
    // wheel uses (:1427-1438, decayed once per frame at :603) -- one pattern,
    // two call sites, so a fast wheel cannot skip the whole history in a frame.
    // Wheel up = NEWER (the operator's answer, D1a-1 = (b)); the replay shoe
    // list's wheel stays up = EARLIER (R2-5 = (a): each direction is right for
    // its content, and the replay list's is covered by a green test).
    if (auto wheel = event.getIf<sf::Event::MouseWheelScrolled>())
    {
        if (game.appMode != AppMode::StatsDashboard)
            return;
        if (!game.statsDashboard)
            return;
        if (game.statsDashboard->currentTabForTest() != StatsDashboard::Tab::Profits)
            return;
        if (scrollCooldown_ > 0.f)
            return;
        const sf::Vector2f view = game.window.getView().getSize();
        game.statsDashboard->scrollProfits(wheel->delta > 0.f ? 1 : -1, view.x, view.y);
        scrollCooldown_ = profitsScrollRateLimitSeconds;
        Logger::info() << "Statistics dashboard: Profits window scrolled "
                       << (wheel->delta > 0.f ? "newer" : "older") << ", offset "
                       << game.statsDashboard->profitsScrollOffsetForTest() << ".";
    }

    // C1d -- the operator's ask: "clicking the graph pane toggles smoothing".
    // The click is handled here rather than in the dashboard because this file
    // owns every control of this mode, and the hit-test is done in WORLD units
    // through mapPixelToCoords (the same idiom the HUD's graph panes use at
    // :1431) -- never window pixels, which is the U3 defect class.
    //
    // Only the Profits tab answers: the pane belongs to that chart, so a click
    // on another tab is not a control that tab has. No new key, no new AppMode
    // or Tab value -- the mode is a property of the panel, and the panel names
    // it on screen next to the axis caption.
    if (auto clicked = event.getIf<sf::Event::MouseButtonPressed>())
    {
        if (game.appMode != AppMode::StatsDashboard)
            return;
        if (!game.statsDashboard)
            return;
        if (game.statsDashboard->currentTabForTest() != StatsDashboard::Tab::Profits)
            return;
        if (clicked->button != sf::Mouse::Button::Left)
            return;

        const sf::Vector2f world = game.window.mapPixelToCoords(sf::Mouse::getPosition(game.window));
        const sf::Vector2f viewSize = game.window.getView().getSize();
        const sf::FloatRect pane = StatsDashboard::profitsPlotRect(viewSize.x, viewSize.y);
        if (pane.contains(world))
        {
            game.statsDashboard->toggleSmoothing();
            Logger::info() << "Statistics dashboard: Profits smoothing toggled to "
                           << (game.statsDashboard->smoothingMode() == 1 ? "smoothed" : "raw") << ".";
        }
    }
}

// U7 name-entry screen input: character capture via TextEntered (enabled on the window), plus Enter/Space to commit + save,
// Escape to cancel and clear, and Backspace to edit. Editing goes through Game::nameEntryAppendChar/backspace so the same
// clamped buffer both draws (GameRenderer) and commits; committing calls Game::commitPlayerName which persists the name before
// returning to the main menu.
void InputHandler::processNameEntryEvents(const sf::Event& event)
{
    if (auto text = event.getIf<sf::Event::TextEntered>())
    {
        // Only printable ASCII advances the buffer; control characters are ignored and nameEntryAppendChar also clamps length.
        if (text->unicode >= 32 && text->unicode < 127)
            game.nameEntryAppendChar(static_cast<char>(text->unicode));
        return;
    }

    if (auto pressed = event.getIf<sf::Event::KeyPressed>())
    {
        switch (pressed->code)
        {
        case sf::Keyboard::Key::Enter:
        case sf::Keyboard::Key::Space:
            game.commitPlayerName(game.nameEntryText());
            returnToMainMenu(game, "name entry");
            break;
        case sf::Keyboard::Key::Escape:
            while (!game.nameEntryText().empty())   // cancel: drop any in-progress text (no save) before leaving
                game.nameEntryBackspace();
            returnToMainMenu(game, "name entry");
            break;
        case sf::Keyboard::Key::Backspace:
            game.nameEntryBackspace();
            break;
        default:
            break;
        }
    }
}

// The shoe-code entry screen (IDEAS.md #4 milestone 2b). TextEntered appends printable ASCII, so a
// typed code works; Ctrl+V appends the clipboard in one go, because hand-typing a 26-character token
// is the thing players will not do. Enter decodes: a code that decodes starts the GUEST shoe, and a
// code that is REFUSED stays on the screen with the reason printed and the text kept, so one mistyped
// character is correctable. The decoder never repairs, so the reason IS the interface. Escape clears
// the buffer and leaves, exactly like the name entry above.
void InputHandler::processShoeCodeEntryEvents(const sf::Event& event)
{
    if (auto pressed = event.getIf<sf::Event::KeyPressed>())
    {
        if (pressed->control && pressed->code == sf::Keyboard::Key::V)
        {
            // Paste, through the SAME sanitizer as the button: key and button cannot
            // drift into two paste behaviours. The paste REPLACES the buffer -- a
            // truncated clipboard is a refusal, and a refusal must never concatenate
            // with a stale partial code and reach a load.
            const shoeshare::PasteText pasted =
                shoeshare::sanitizeShoeCodePaste(sf::Clipboard::getString().toAnsiString());
            if (!pasted.ok)
            {
                game.setShoeCodeEntryStatus(pasted.error);
                Logger::warn() << "Shoe-code paste refused: " << pasted.error;
                return;
            }
            game.shoeCodeEntryClear();
            for (char c : pasted.text)
                game.shoeCodeEntryAppendChar(c);
            game.setShoeCodeEntryStatus({});
            Logger::info() << "Shoe-code paste accepted: " << pasted.text.size() << " characters.";
            return;
        }

        switch (pressed->code)
        {
        case sf::Keyboard::Key::Enter:
        case sf::Keyboard::Key::Space:
        {
            const shoeimport::ImportResult result = shoeimport::prepare(game.shoeCodeEntryText());
            if (!result.ok)
            {
                // Refused. Nothing has been built, so no session state and no profile byte has moved;
                // the reason goes to the screen and the text stays for editing.
                game.setShoeCodeEntryStatus(result.error);
                Logger::info() << "Shoe code refused: " << result.error;
                return;
            }
            Logger::info() << "Shoe code accepted: " << result.setup.decks << "-deck shoe, seed "
                           << result.setup.seed << ".";
            game.shoeCodeEntryClear();
            game.startImportedShoe(result.setup);
            return;
        }
        case sf::Keyboard::Key::Escape:
            game.shoeCodeEntryClear(); // cancel: drop any in-progress text (nothing is loaded)
            returnToMainMenu(game, "shoe-code entry");
            return;
        case sf::Keyboard::Key::Backspace:
            game.shoeCodeEntryBackspace();
            game.setShoeCodeEntryStatus({});
            return;
        default:
            return;
        }
    }

    if (auto text = event.getIf<sf::Event::TextEntered>())
    {
        // Printable ASCII only. Spaces a player types stay in the buffer: shoecode::normalize()
        // strips whitespace before decoding, which is why the clamp sits above the token length.
        if (text->unicode >= 32 && text->unicode < 127)
            game.shoeCodeEntryAppendChar(static_cast<char>(text->unicode));
    }

    // The paste BUTTON. Same basis as the draw site -- window pixels, because this
    // screen keeps its documented window-pixel basis (re-basing it is A3/U14 work)
    // -- and the same shoeshare::pasteButtonRect, so a drawn button and its click
    // target cannot separate. On a hit the buffer is REPLACED by the sanitized text
    // (never appended to a stale partial), and a refusal keeps the buffer and says
    // why, exactly like a refused code above.
    if (auto clicked = event.getIf<sf::Event::MouseButtonPressed>())
    {
        if (clicked->button != sf::Mouse::Button::Left)
            return;
        const sf::Vector2u view = game.window.getSize();
        const shoeshare::PasteRect button =
            shoeshare::pasteButtonRect(static_cast<float>(view.x), static_cast<float>(view.y));
        const float px = static_cast<float>(clicked->position.x);
        const float py = static_cast<float>(clicked->position.y);
        if (button.w <= 0.0f || button.h <= 0.0f)
            return;
        if (px < button.x || px > button.x + button.w || py < button.y || py > button.y + button.h)
            return; // a click off the button is not a paste

        const shoeshare::PasteText pasted =
            shoeshare::sanitizeShoeCodePaste(sf::Clipboard::getString().toAnsiString());
        if (!pasted.ok)
        {
            game.setShoeCodeEntryStatus(pasted.error);
            Logger::warn() << "Shoe-code paste refused: " << pasted.error;
            return;
        }
        game.shoeCodeEntryClear();
        for (char c : pasted.text)
            game.shoeCodeEntryAppendChar(c);
        game.setShoeCodeEntryStatus({});
        Logger::info() << "Shoe-code paste accepted from the button: " << pasted.text.size()
                       << " characters.";
    }
}

// =============================================================================
// The Daily's one-and-done screens.
//
// The summary is where a scored day leads: the run, the copy button, and the door to the past runs.
// The past-runs list is where practice and replay live -- a run row plays that day as practice (the
// escape hatch the Daily has always had, now with the player choosing WHICH day), and its Replay row
// opens the recorded shoe in the replay. Keyboard and click share the activation path, as they do for
// the main menu.
// =============================================================================

void InputHandler::copyDailySummaryToClipboard()
{
    const Daily::SummaryData data = game.dailySummaryData();
    const std::string text = Daily::summaryText(data);
    sf::Clipboard::setString(sf::String(text));
    Logger::info() << "Daily summary copied to the clipboard.";
}

void InputHandler::copyDailyShoeToClipboard()
{
    // The RECORDED SHOE, not the shoe code. A code shares how to build a shoe; the record shares
    // what happened on it, and it carries the cards -- so the receiver's Replay can play it with no
    // seed and no code. Pairing is by dateKey, the same way the summary pairs a run to its shoe:
    // dailyHistory and dailyShoes are capped independently, so index correspondence drifts.
    const Daily::SummaryData data = game.dailySummaryData();
    if (data.dateKey.empty() || game.players.empty())
    {
        Logger::info() << "No Daily run to copy a shoe for.";
        return;
    }

    const PlayerProfile profile = game.players[0].getProfile();
    const std::vector<ShoeRecord>& shoes = profile.getDailyShoes();
    for (const auto& shoe : shoes)
    {
        if (shoe.dateKey != data.dateKey)
            continue;

        const std::string text = shoeshare::textFor(shoe);
        sf::Clipboard::setString(sf::String(text));
        // The byte count is the artifact a visual check can read: clipboard CONTENTS are not
        // measurable under Xvfb (no xclip/xsel), so this line is what proves the copy ran.
        Logger::info() << "Daily shoe copied to the clipboard (" << text.size() << " bytes, "
                       << shoe.rounds.size() << " rounds).";
        return;
    }

    Logger::info() << "No recorded shoe for " << data.dateKey << "; nothing to copy.";
}

void InputHandler::activateDailySummaryOption(int index)
{
    const auto& rows = dailySummaryRows();
    if (index < 0 || index >= static_cast<int>(rows.size()))
        return;

    switch (rows[static_cast<std::size_t>(index)].option)
    {
    case DailySummaryOption::Copy:
        copyDailySummaryToClipboard();
        break;
    case DailySummaryOption::CopyShoe:
        copyDailyShoeToClipboard();
        break;
    case DailySummaryOption::History:
        game.openDailyHistory();
        break;
    case DailySummaryOption::Menu:
        returnToMainMenu(game, "daily summary");
        break;
    }
}

void InputHandler::processDailySummaryEvents(const sf::Event& event)
{
    if (auto clicked = event.getIf<sf::Event::MouseButtonPressed>())
    {
        if (clicked->button == sf::Mouse::Button::Left)
        {
            const int hovered = game.renderer.getHoveredDailySummaryIndex(game);
            if (hovered >= 0)
            {
                game.setDailySummarySelection(hovered);
                activateDailySummaryOption(hovered);
            }
        }
        return;
    }

    auto pressed = event.getIf<sf::Event::KeyPressed>();
    if (!pressed)
        return;

    const int n = static_cast<int>(dailySummaryRows().size());
    switch (pressed->code)
    {
    case sf::Keyboard::Key::Up:
    case sf::Keyboard::Key::W:
        game.setDailySummarySelection((game.dailySummarySelection() - 1 + n) % n);
        break;
    case sf::Keyboard::Key::Down:
    case sf::Keyboard::Key::S:
        game.setDailySummarySelection((game.dailySummarySelection() + 1) % n);
        break;
    case sf::Keyboard::Key::Enter:
    case sf::Keyboard::Key::Space:
        activateDailySummaryOption(game.dailySummarySelection());
        break;
    case sf::Keyboard::Key::C:
        copyDailySummaryToClipboard();
        break;
    case sf::Keyboard::Key::X:
        // X, not S: S already moves the selection down on this screen (Up/W, Down/S).
        copyDailyShoeToClipboard();
        break;
    case sf::Keyboard::Key::Escape:
        returnToMainMenu(game, "daily summary");
        break;
    default:
        break;
    }
}

// Open the RECORDED shoe for a date in the replay. The pairing is by ShoeRecord::dateKey, not by
// index: dailyHistory and dailyShoes are capped independently, so index correspondence drifts the
// moment one list drops an entry. The starting bankroll is the Daily's fixed stack, so the replayed
// bankroll curve matches the run the player actually played.
void InputHandler::openDailyReplay(const std::string& dateKey)
{
    if (!game.replay)
    {
        Logger::info() << "Replay is not available here.";
        return;
    }
    if (game.players.empty())
        return;

    const PlayerProfile profile = game.players[0].getProfile();
    const std::vector<ShoeRecord>& shoes = profile.getDailyShoes();
    for (std::size_t i = 0; i < shoes.size(); ++i)
    {
        if (shoes[i].dateKey != dateKey)
            continue;

        game.replay->loadHistory(profile.getLongHistory(), profile.getDailyShoes(),
                                 profile.getTournamentShoes(), Replay::HistorySource::Daily);
        game.replay->setStartingBankroll(Daily::kStartingBankroll);
        game.replay->loadShoe(shoes[i], static_cast<int>(i));
        game.appMode = AppMode::ReplayPlaying;
        Logger::info() << "Replaying the Daily shoe for " << dateKey << ".";
        return;
    }

    Logger::info() << "No recorded shoe for " << dateKey << "; nothing to replay.";
}

void InputHandler::processDailyHistoryEvents(const sf::Event& event)
{
    const std::vector<dailyhistory::Row>& rows = game.dailyHistoryRows();
    const int total = static_cast<int>(rows.size());
    const int visible = std::min(kDailyHistoryVisibleRows, total);

    if (auto clicked = event.getIf<sf::Event::MouseButtonPressed>())
    {
        if (clicked->button != sf::Mouse::Button::Left)
            return;
        const int hovered = game.renderer.getHoveredDailyHistoryIndex(game);
        if (hovered < 0)
            return;
        const int index = game.dailyHistoryScroll() + hovered;
        if (index < 0 || index >= total)
            return;
        game.setDailyHistorySelection(index);
        // The row list is a reference into Game's cache (B28), and acting on a row can rebuild it, so
        // the row's data is COPIED out before the action -- the same reason the header says a caller
        // must not hold a Row& across an action.
        const dailyhistory::Row row = rows[static_cast<std::size_t>(index)];
        if (row.kind == dailyhistory::Row::Kind::Replay)
            openDailyReplay(row.dateKey);
        else
            game.startDailySession(row.dateKey, /*practice=*/true);
        return;
    }

    auto pressed = event.getIf<sf::Event::KeyPressed>();
    if (!pressed)
        return;

    int sel = game.dailyHistorySelection();
    int scroll = game.dailyHistoryScroll();
    switch (pressed->code)
    {
    case sf::Keyboard::Key::Up:
    case sf::Keyboard::Key::W:
        if (sel > 0)
            --sel;
        break;
    case sf::Keyboard::Key::Down:
    case sf::Keyboard::Key::S:
        if (sel < total - 1)
            ++sel;
        break;
    case sf::Keyboard::Key::PageUp:
        sel -= visible;
        scroll -= visible;
        break;
    case sf::Keyboard::Key::PageDown:
        sel += visible;
        scroll += visible;
        break;
    case sf::Keyboard::Key::Escape:
        // Back through the summary's own entry point, so its cache is rebuilt on the way (B28) -- the
        // list's rows and the summary's numbers come from the same read of the career file.
        game.openDailySummary();
        return;
    case sf::Keyboard::Key::Enter:
    case sf::Keyboard::Key::Space:
        if (sel >= 0 && sel < total)
        {
            const dailyhistory::Row row = rows[static_cast<std::size_t>(sel)];
            if (row.kind == dailyhistory::Row::Kind::Replay)
                openDailyReplay(row.dateKey);
            else
                game.startDailySession(row.dateKey, /*practice=*/true);
        }
        return;
    default:
        return;
    }

    // Keep the cursor inside the list, and the list's window around the cursor.
    if (sel < 0)
        sel = 0;
    if (sel > total - 1)
        sel = total > 0 ? total - 1 : 0;
    if (sel < scroll)
        scroll = sel;
    if (visible > 0 && sel >= scroll + visible)
        scroll = sel - visible + 1;
    if (scroll > total - visible)
        scroll = total > visible ? total - visible : 0;
    game.setDailyHistorySelection(sel);
    game.setDailyHistoryScroll(scroll);
}

// The achievements list is a read-only view, and C2b gives it one more control: an
// in-screen switcher between its two SECTIONS (Achievements / Challenges). Escape
// still leaves the screen the shared way; Left/Right (and Tab, for keyboard users)
// move the section. No other key moves it -- the state is sticky inside the screen,
// not recomputed per frame, and it is NOT a new AppMode (AppMode is append-only and
// the dispatch table at GameRenderer.cpp:123-145 keys off its last value).
void InputHandler::processAchievementEvents(const sf::Event& event)
{
    if (auto pressed = event.getIf<sf::Event::KeyPressed>())
    {
        if (pressed->code == sf::Keyboard::Key::Escape)
        {
            returnToMainMenu(game, "achievements list");
            return;
        }
        // SWITCHER-KEY: Left/Right (Tab also accepted) -- harness.py:20-25's KEY table
        // has no Tab, so Left/Right is the only key the on-screen check can press.
        if (pressed->code == sf::Keyboard::Key::Right || pressed->code == sf::Keyboard::Key::Tab)
        {
            achievementsSection_ = PresentationLayout::nextAchievementsSection(achievementsSection_);
            Logger::info() << "Achievements screen: switched to the "
                           << PresentationLayout::achievementsSectionLabel(achievementsSection_)
                           << " section.";
        }
        else if (pressed->code == sf::Keyboard::Key::Left)
        {
            achievementsSection_ = PresentationLayout::prevAchievementsSection(achievementsSection_);
            Logger::info() << "Achievements screen: switched to the "
                           << PresentationLayout::achievementsSectionLabel(achievementsSection_)
                           << " section.";
        }
    }
}

// drives the rules-config panel using the SAME baseline as the main menu
// selects it (applyMenuRowSelection + getHoveredGameRulesRowIndex) and the wheel edits that row's value forward/back, exactly like
// Left/Right. Esc persists changes and returns to the main menu as an edge trigger. Up/Down/Left/Right navigation stay in
// Game::update() because they are held-key state (not edge-triggered). Sharing applyMenuRowSelection() is why future menus inherit
// consistent hover+wheel behavior without re-implementing it.
constexpr float gameRulesScrollRateLimitSeconds = 0.15f; // ~6 edits/sec cap

void InputHandler::processRulesEvents(const sf::Event& event)
{
    // Hover selects the rule under the cursor, exactly like the main menu updates selection on mouse move.
    if (event.getIf<sf::Event::MouseMoved>())
        applyMenuRowSelection(game.renderer.getHoveredGameRulesRowIndex(game), game.gameRulesSelectedRow);

    // Mouse wheel edits whichever rule is under the cursor, else the arrow-selected one
    // resolution as processMenuEvents' wheel. Rate-limited
    // land in a frame or the wheel spins fast (cooldown decays by real time once per frame in processEvents()).
    if (auto wheel = event.getIf<sf::Event::MouseWheelScrolled>())
    {
        if (scrollCooldown_ <= 0.f)
        {
            int targetRow = game.gameRulesSelectedRow; // fall back to the arrow-selected row when nothing is hovered
            int hoveredIndex = game.renderer.getHoveredGameRulesRowIndex(game);
            if (hoveredIndex >= 0 && hoveredIndex < static_cast<int>(gameRuleRows().size()))
                targetRow = hoveredIndex;

            if (targetRow >= 0 && targetRow < static_cast<int>(gameRuleRows().size()))
                applyGameRuleEdit(game.gameRules_, gameRuleRows()[targetRow].id, wheel->delta > 0.f);
            scrollCooldown_ = gameRulesScrollRateLimitSeconds;
        }
    }

    if (auto pressed = event.getIf<sf::Event::KeyPressed>())
    {
        if (pressed->code == sf::Keyboard::Key::Escape)
        {
            game.rememberTableSettings(); // persist any rule changes before leaving the panel
            returnToMainMenu(game, "the custom game rules");
        }
    }
}

void InputHandler::processMenuEvents(const sf::Event& event)
{
    if (auto clicked = event.getIf<sf::Event::MouseButtonPressed>())
    {
        if (clicked->button == sf::Mouse::Button::Left)
        {
            // Left-click activates whichever row the cursor hovers over: see activateMainMenuOption().
            int hoveredIndex = game.renderer.getHoveredMenuItemIndex(game);
            if (hoveredIndex >= 0 && hoveredIndex < static_cast<int>(mainMenuItems().size()))
            {
                MenuOption option = mainMenuItems()[hoveredIndex].option;
                game.menuSelection = option;
                activateMainMenuOption(game, option);
                return;
            }
        }
    }

    // U1: hover is a VISUAL affordance only -- it must not move the keyboard selection. It used to, via
    // applyMenuRowSelection() on every MouseMoved, which made "the row under the cursor" and "the row Enter
    // will activate" the same variable. That is the real root cause of two rows looking selected at once: the
    // renderer could not distinguish the two states because the game had only one. Gold now marks the keyboard
    // selection (what Enter activates) and the hover pill + chevron mark what a click activates, so the player
    // can see exactly what each input will do. No MouseMoved handler is needed at all: drawMainMenu() already
    // asks the shared hit-test for the hovered row every frame, clicking activates the hovered row directly
    // (above), and the wheel below keeps its own hover authority -- so no pointer path loses functionality.

    // Mouse wheel scrubs PlayerCount / GameSpeed rows via hover authority (hovered row if under the
    // cursor, else game.menuSelection): same row-selection rule as click in activateMainMenuOption().
    // Positive delta scrolls up and increases the value, mirroring the Left/Right keys.
    auto scrolled = event.getIf<sf::Event::MouseWheelScrolled>();
    if (scrolled && game.appMode == AppMode::MainMenu)
    {
        MenuOption target = game.menuSelection;
        int hoveredIndex = game.renderer.getHoveredMenuItemIndex(game);
        if (hoveredIndex >= 0 && hoveredIndex < static_cast<int>(mainMenuItems().size()))
            target = mainMenuItems()[hoveredIndex].option;

        if (target == MenuOption::PlayerCount || target == MenuOption::GameSpeed)
            adjustValue(scrolled->delta > 0.f, target);
    }

    auto pressed = event.getIf<sf::Event::KeyPressed>();
    if (!pressed)
        return;

    switch (pressed->code)
    {
    case sf::Keyboard::Key::Up:
        navigateMenu(false);
        break;
    case sf::Keyboard::Key::Down:
        navigateMenu(true);
        break;
    case sf::Keyboard::Key::Left:
        if (game.menuSelection == MenuOption::PlayerCount && game.playerCount > 1)
            game.setPlayerCount(game.playerCount - 1);
        else if (game.menuSelection == MenuOption::GameSpeed)
            cycleGameSpeed(game, -1);  // Left steps back around the Speed cycle
        break;
    case sf::Keyboard::Key::Right:
        if (game.menuSelection == MenuOption::PlayerCount && game.playerCount < 6)
            game.setPlayerCount(game.playerCount + 1);
        else if (game.menuSelection == MenuOption::GameSpeed)
            cycleGameSpeed(game, 1);  // Right advances around the Speed cycle
        break;
    case sf::Keyboard::Key::Enter:
        activateMainMenuOption(game, game.menuSelection);
        break;
    case sf::Keyboard::Key::Escape:
        game.window.close();
        break;
    }
}

void InputHandler::processGameEvents(const sf::Event& event)
{ 
    if (auto clicked = event.getIf<sf::Event::MouseButtonPressed>())
    {
        // Clicking the count-style label ("Count (Hi-Lo)") toggles which counting system is shown. Both
        // systems are counted in the background.
        //
        // The left-panel charts are clickable again, but now per-graph rather than as an all-at-once overlay: clicking a
        // graph toggles ONLY that graph between its per-shoe view and its session view (U12 part 1). A click anywhere else
        // on the table lands outside every chart pane, so it is ignored. Handled before the key auto-play gate below, so
        // viewing/toggling never has to coincide with taking a hand action.
        if (clicked->button == sf::Mouse::Button::Left)
        {
            sf::Vector2f world = game.window.mapPixelToCoords(sf::Mouse::getPosition(game.window));
            if (game.hud.countTitleBounds().contains(world))
            {
                game.toggleCountingStyle();
            }

            // chartPaneBounds() returns the three panes in draw order: bankroll-curve, edge-over-time, bets-placed.
            // Taken once, not per iteration: it builds a fresh vector on every call.
            const std::vector<sf::Rect<float>> panes = game.hud.chartPaneBounds();
            for (std::size_t i = 0; i < panes.size(); ++i)
            {
                if (panes[i].contains(world))
                {
                    game.hud.cycleGraphScope(i);
                    Logger::info() << "Side-panel graph view toggled: graph " << i << ".";
                    break;   // a click lands in exactly one pane
                }
            }
        }
    }

    if (auto key = event.getIf<sf::Event::KeyPressed>())
    {
        if (key->code == sf::Keyboard::Key::R)
        {
            if (game.gameState == GameState::GameOver)
            {
                if (game.dailyComplete())
                {
                    // A finished Daily has no next shoe: one shoe per day is the feature. R opens the
                    // summary of the run -- the screen with the copy button -- instead of silently
                    // dealing a second shoe.
                    Logger::info() << "Daily complete: opening the summary.";
                    game.openDailySummary();
                }
                else
                {
                    // Fresh shoe. startNewShoe() is the single shoe-boundary path shared by auto-play, the mid-shoe
                    // reshuffle and a new game: it rebuilds the shoe AND resets the per-shoe analytics (the
                    // shoeGeneration recalibration signal, the bankroll/edge series and the running count)
                    // Edge % readout and the Edge Over Time curve fall back to their baseline here instead of carrying
                    // the previous shoe's drift forward. The player's bankroll is deliberately kept: this continues the
                    // same session rather than restarting the game.
                    Logger::info() << "Starting new shoe.";
                    game.startNewShoe();
                }
            }
            else if (game.roundState == RoundState::Cleanup && game.gameState != GameState::LastHand)
            {
                Logger::info() << "Starting next round.";
                game.nextRound();
            }
        }
        // R5 (refactor1): the table's two pre-gate rows -- Escape and G -- resolve HERE, above
        // the auto-play gate and above the non-human-seat return, exactly where the two
        // `if (key->code == ...)` branches they replace lived: neither is an action you take
        // with the hand, so pausing and viewing a graph work at any round state, under
        // auto-play, and from an NPC seat. The table's row order IS the source order.
        if (const gamekey::Entry* entry = gamekey::lookup(gamekey::kNoRoundState, static_cast<int>(key->code)))
        {
            entry->run(game);
        }

        // In auto-play mode (AutoPlay or refresh-rate Gamer), player cannot take actions (except R and Escape handled above)
        if (GameTiming::isAutoPlaying(game.gameSpeed))
            return;

        if (game.activePlayerIndex != 0)
            return;

        if (game.roundState == RoundState::PlaceBets)
        {
            // R5 (refactor1): the table first, then the retained switch. The rows this resolves are
            // the pure (key -> single action) ones -- Up/Down adjust the hand bet, Right confirms
            // it. The switch below keeps the multi-statement bodies unchanged: Left (optimal-bet
            // compute), Z (the side-bet kind cycle), X/V (the bankroll clamp). A key the table
            // handles never reaches the switch, and the switch's remaining cases are byte-identical
            // to what they were, in the same order.
            if (const gamekey::Entry* entry = gamekey::lookup(static_cast<int>(game.roundState), static_cast<int>(key->code)))
            {
                entry->run(game);
            }
            else
            switch (key->code)
            {
            case sf::Keyboard::Key::Left:
            {
                float tc = game.activeTrueCount();
                int optimal = game.calculateOptimalBet(tc, GameConfig::KELLY_FRACTION, game.players[0].getBankroll() + game.players[0].hands[0].getBet(),
                                                      Constants::MINIMUM_BET, Constants::MAXIMUM_BET);
                game.players[0].hands[0].setBet(optimal);
                Logger::info() << "Optimal bet (TC=" << tc << ") set to " << optimal << ".";
                break;
            }
            // Right (confirm the bet) is tabled above, so it never reaches this switch.
            case sf::Keyboard::Key::Z:
            {
                // Cycle the side-bet kind: Off -> Perfect Pairs -> 21+3 -> Off. Reads the live hand state that placeSideBet
                // keeps updated, so the HUD/renderer reflect each change instantly during PlaceBets.
                auto& p = game.players[0];
                SideBetKind next;
                switch (p.hands[0].getSideBetKind())
                {
                case SideBetKind::None:          next = SideBetKind::PerfectPairs; break;
                case SideBetKind::PerfectPairs:  next = SideBetKind::TwentyOneThree; break;
                default:                         next = SideBetKind::None; break; // 21+3 -> off
                }
                game.placeSideBet(next, (next == SideBetKind::None) ? 0 : p.hands[0].getSideBetWager());
                Logger::info() << "Side bet type set to "
                               << (next == SideBetKind::None ? std::string("off")
                                   : (next == SideBetKind::PerfectPairs ? std::string("Perfect Pairs") : std::string("21+3")))
                               << ".";
                break;
            }
            case sf::Keyboard::Key::X: // increase the side-bet wager by a chip
            {
                auto& p = game.players[0];
                int nextWager = p.hands[0].getSideBetWager() + 10;
                if (p.getBankroll() < nextWager)
                    nextWager = p.getBankroll(); // clamp to what the seat can afford
                game.placeSideBet(p.hands[0].getSideBetKind(), nextWager);
                break;
            }
            case sf::Keyboard::Key::V: // decrease the side-bet wager by a chip
            {
                auto& p = game.players[0];
                int nextWager = p.hands[0].getSideBetWager() - 10;
                if (nextWager < 0)
                    nextWager = 0;
                game.placeSideBet(p.hands[0].getSideBetKind(), nextWager);
                break;
            }
            default:
                break;
            }
        }
        else if (game.roundState == RoundState::OfferInsurance)
        {
            // R5 (refactor1): all four rows of the insurance offer are the pure (key -> single
            // action) kind, so the table owns the whole switch and nothing is retained below it --
            // the switch had no default, so an unlisted key did nothing here and still does. The
            // round-state test above is this branch's guard and stays code: it is a state guard,
            // not a key, and the table never claims it.
            if (const gamekey::Entry* entry = gamekey::lookup(static_cast<int>(game.roundState), static_cast<int>(key->code)))
            {
                entry->run(game);
            }
        }
        else if (game.roundState == RoundState::PlayerTurn)
        {
            // R5 (refactor1): the table first, then the retained switch. H/S/D/P are one engine
            // call each and are tabled; I (advice + the HUD hint write) is multi-statement and
            // stays code below, unchanged and in the same position.
            if (const gamekey::Entry* entry = gamekey::lookup(static_cast<int>(game.roundState), static_cast<int>(key->code)))
            {
                entry->run(game);
            }
            else
            switch (key->code)
            {
            case sf::Keyboard::Key::I:
            {
                char choice = game.giveBasicStrategyAdvice(game.players[game.activePlayerIndex].hands[game.players[game.activePlayerIndex].currentHand], game.dealer);
                game.hudState.basicStrategyHint = "Book says: " + std::string(1, choice);
                Logger::info() << "Basic strategy advice: " << choice;
                break;
            }
            }
        }

        if (key->code == sf::Keyboard::Key::Y)
        {
            if (game.roundState == RoundState::PlayerTurn)
            {
                game.surrender();
            }
        }
    }
}

void InputHandler::processPauseEvents(const sf::Event& event)
{
    if (auto clicked = event.getIf<sf::Event::MouseButtonPressed>())
    {
        // Hover-highlight drives the paused row; left-click activates: see activateMainMenuOption().
        int hoveredIndex = game.renderer.getHoveredPauseMenuItemIndex(game);
        if (clicked->button == sf::Mouse::Button::Left && hoveredIndex >= 0)
        {
            const PauseMenuItem &item = pauseMenuItems()[hoveredIndex];
            activatePauseOption(game, item.option);
        }
    }

    auto pressed = event.getIf<sf::Event::KeyPressed>();
    if (!pressed)
        return;

    switch (pressed->code)
    {
    case sf::Keyboard::Key::Up:
    case sf::Keyboard::Key::W:
        if (game.pauseSelection == PauseOption::Resume)
            game.pauseSelection = PauseOption::QuitToMenu;
        else if (game.pauseSelection == PauseOption::Restart)
            game.pauseSelection = PauseOption::Resume;
        else
            game.pauseSelection = PauseOption::Restart;
        break;
    case sf::Keyboard::Key::Down:
    case sf::Keyboard::Key::S:
        if (game.pauseSelection == PauseOption::Resume)
            game.pauseSelection = PauseOption::Restart;
        else if (game.pauseSelection == PauseOption::Restart)
            game.pauseSelection = PauseOption::QuitToMenu;
        else
            game.pauseSelection = PauseOption::Resume;
        break;
    case sf::Keyboard::Key::Enter:
    case sf::Keyboard::Key::Space:
        activatePauseOption(game, game.pauseSelection);
        break;
    case sf::Keyboard::Key::Escape:
        game.appMode = AppMode::Playing;
        break;
    case sf::Keyboard::Key::C:
    {
        // IDEAS.md #4: copy the shoe's code to the clipboard, so a friend can paste it under Load Shoe
        // Code. An empty code means this shoe cannot be encoded at all -- a continuation shoe (rule 2)
        // or a Daily (rule 8) -- and then the clipboard is left exactly as it was rather than cleared,
        // because losing what the player had copied is worse than a key that does nothing.
        const std::string code = game.importedActive() ? game.importedCode() : game.currentShoeCode();
        if (!code.empty())
        {
            sf::Clipboard::setString(sf::String(code)); // SFML 3's setter (getString() is its pair)
            Logger::info() << "Shoe code copied to the clipboard.";
        }
        else
        {
            Logger::info() << "This shoe has no code to copy: a continued shoe's order is not "
                              "reproducible from a seed.";
        }
        break;
    }
    }
}