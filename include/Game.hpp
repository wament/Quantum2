#pragma once

#include <SFML/Graphics.hpp>
#include <vector>
#include <memory>
#include <optional>
#include <cstddef> // std::size_t on the ReplayFork store's accessors (B2b)

enum class AppMode
{
    MainMenu,
    Playing,
    Paused,
    ReplayHistory,
    ReplayPlaying,
    StrategyTrainer,
    Tournament,
    Achievements,
    GameRules,
    StatsDashboard,
    NameEntry,
    // The shoe-code entry screen (IDEAS.md #4 milestone 2b): a text field that collects a pasted or
    // typed code, decodes it, and starts the shoe it describes as a GUEST session.
    ShoeCodeEntry,
    // The Daily's one-and-done summary: the run that was played, with a copy button for the share text
    // and the door to the list of past dailies. A scored day opens THIS, never another shoe.
    DailySummary,
    // The list of past Daily runs: each row plays that day as practice, and its Replay button opens the
    // recorded shoe in the replay.
    DailyHistory,
    // B2b: the Decision Fork study lens (IDEAS.md #1). A fork is a cheating lens -- it reveals the
    // dealer's hole card -- so it is labelled study and never reachable inside a Daily (rule 8).
    // Appended, never inserted: numeric order drives the mode dispatch and the renderer's label table.
    ReplayFork,
    // B4c: the Simulation Lab (IDEAS.md #2). A9 #5 is answered MODE, not dashboard panel:
    // a thing with its own state machine owns a mode, and the Lab has one (setup, run,
    // progress, results). Appended, never inserted -- AppMode and MenuOption numeric order
    // drive the mode dispatch and the label tables, so inserting would renumber everything.
    Simulation
};
enum class MenuOption
{
    PlayGame,
    PlayerCount,
    GameSpeed,
    ReviewHistory,
    StrategyTrainer,
    Tournament,
    Achievements,
    GameRules,
    Statistics,
    // The Daily Challenge. Appended rather than inserted: the enum's numeric order is used by
    // InputHandler::navigateMenu()'s step-back fallback, so inserting mid-list would silently
    // renumber every option. Menu DISPLAY order comes from mainMenuItems(), which is the source of
    // truth for rows, hover bands and clicks -- navigation is index-driven off that table.
    DailyChallenge,
    // Load a shoe from a copy-pasted shoe code (IDEAS.md #4). Appended for the same reason as
    // DailyChallenge; its row position comes from mainMenuItems().
    LoadShoeCode,
    // B4c: the Simulation Lab's main-menu row. Appended for the same reason as every row
    // above it -- the enum's numeric order is used by navigateMenu()'s step-back fallback, so
    // inserting here would silently renumber every option. DISPLAY order comes from
    // mainMenuItems(), which is the source of truth for rows, hover bands and clicks.
    SimulationLab
};
enum class PauseOption
{
    Resume,
    Restart,
    QuitToMenu
};
#include "Constants.hpp"
#include "BasicStrategy.hpp"
#include "Deck.hpp"
#include "Hand.hpp"
#include "SideBet.hpp"
#include "Player.hpp"
#include "GameRecord.hpp"
#include "DecisionFork.hpp" // the fork module this mode hosts (B2a); pure logic, no window type
#include "ShoeImport.hpp" // shoeimport::Setup in startImportedShoe(); pure, no window
#include "DailyHistoryRows.hpp" // the past-dailies row model (see dailyHistoryRows())
#include "HUD.hpp"
// Forward-declared: unique_ptr<Replay> needs only an incomplete type here. Game's destructor is
// defined in Game.cpp (which includes Replay.hpp) where the type is complete.
class Replay;
class StrategyTrainer;
// like Replay / StrategyTrainer, its state machine is built in full mode only; the
// forward declaration lets Game hold it as a unique_ptr with an incomplete type (destroyed out-of-line in Game.cpp).
class StatsDashboard;

// Betting core (Feature): pure-logic betting sizing + true-count derivation, held like the other composed helpers as a
// unique_ptr with an incomplete type and destroyed out-of-line in Game.cpp. Built in both ctors (no SFML dependency),
// mirroring AchievementManager.
class BettingHandler;
// included fully (not just forward-declared) because Game.hpp exposes a public method
// that takes `Tournament::TournamentConfig`; the header therefore needs the complete type. Tournament.hpp only pulls in
// Deck/Hand/Player, which are already part of this include chain, so there is no new cycle.
#include "Tournament.hpp"
#include "GameRenderer.hpp"
#include "InputHandler.hpp"
#include "HandEvaluator.hpp"
#include "RoundDealer.hpp"
#include "SessionLifecycle.hpp"
// Follow-up #8 (settlement/aftermath): AchievementFeeder drives settlement bookkeeping off game.* members; its own header only
// pulls Achievement/GameRecord (no Game dependency)
#include "AchievementFeeder.hpp"
#include "SoundManager.hpp"
// pure-logic achievement engine. Included fully (value member, not forward-declared)
// because Game owns one by value and exposes it via accessors; Achievement.hpp pulls only <string>/<vector>/<map>
// new include cycle is introduced.
#include "Achievement.hpp"

// the per-table rules struct is pure logic and lightweight; included fully here because
// Game owns a value member and exposes it through *ForTest() accessors. It pulls in Constants only, no new cycle.
#include "GameRules.hpp"

// B6b (IDEAS.md #7): the second evaluator, owned beside achievementManager_ and deliberately NOT
// merged into it. Pure logic (Challenge.hpp/ChallengeManager.hpp pull no window type), so it is a
// value member like AchievementManager: a headless Game must reach the streak/tag readouts through
// the *ForTest() accessors below, and the screen draws the table through challengesForTest().

// B6b (IDEAS.md #7, B6 hard rule 8): the toast queue with a real lifetime. Headless-first like the
// module itself -- no SFML type, no `Game&`, no filesystem -- so it is a plain value member, owned
// by Game (the thing whose HUD it feeds) and ticked only in RoundEngine::tick. The legacy HUD pair
// (HUDState::pendingAchievementName + achievementToastTimer) is a MIRROR of this queue's front,
// never a second source of truth: tests/test_achievements.cpp stays green untouched through it.
#include "ToastQueue.hpp"
#include "ChallengeManager.hpp"

// B4c: the Simulation Lab's pure surface helper (IDEAS.md #2). Included fully because Game owns
// the Lab's state machine — a Phase, a RunSummary and the setup values — and exposes them through
// *ForTest() accessors. It pulls in BetPolicy only: no window type, no Game&, no RNG (rule 7),
// so it adds no cycle (BetPolicy.hpp pulls nothing).
#include "SimLabSurface.hpp"
#include "SimLabHistory.hpp" // D2c: the run-history record, the aggregate and the cap (pure, no window type)

#include "ValueControl.hpp" // D0b: the shared on-screen editable-value control. Included fully because Game owns the
// tournament's tempo seam (D5b) and its HUD-facing accessors name the authored Spec type -- the row is looked up
// BY NAME in valuecontrol::authoredControls(), so the grid, the clamp and the on-screen control cannot drift.

enum class RoundState
{
    PlaceBets,
    OfferInsurance,
    PlayerTurn,
    DealerTurn,
    Cleanup
};

enum class GameState
{
    Started,
    LastHand,
    GameOver
};

class Game
{
  public:
    Game();
    explicit Game(bool headless); // test-only: no SFML window/assets/replay/HUD, pure game state only
    ~Game();

    // ---- Test support: headless construction + deterministic deck injection ----
    // Replace the shoe with an exact card order so tests can deal a fully determined sequence.
    void setDeck(const std::vector<Card>& cards);
    // Set up a single in-memory player with a minimum bet and begin the round (deals the initial two
    // cards plus the dealer up-card from the injected shoe), leaving roundState at PlayerTurn when the
    // dealer's up-card is not an ace. Used to exercise split/hit/stand end-to-end without SFML.
    void startTestRound();
    // Same, but seats up `seats - 1` extra in-memory NPC seats (Alice, Bob, ... from NPC_CONFIGS) behind the human.
    // Used by the analytics tests to prove the HUD readouts follow the human seat alone and ignore the NPCs.
    void startTestRound(int seats);

    const Hand& testHand(size_t playerIndex, size_t handIndex) const; // read a player hand back
    Player& testPlayer(int index = 0) { return players[index]; }      // mutate/read a player (bankroll etc.)
    std::vector<Player>& playersForTest() { return players; }          // mutate the seat vector for deterministic setup
    const Hand& testDealer() const { return dealer; }
    // read the current shoe's card count so a configurable deck count can be asserted
    // headlessly after startNewShoeForTest() rebuilds the shoe with gameRules_.numDecks.
    int deckSizeForTest() const { return static_cast<int>(deck.size()); }
    // The shoe's card order. Needed to prove the Daily's core promise end to end -- the same date must
    // produce the same shoe through the real session path, not just the same seed from the hash.
    std::vector<Card> deckCardsForTest() const { return deck.getCards(); }
    RoundState roundStateForTest() const { return roundState; }
    // Test-only: drive the round-state machine directly
    // without running a full deal/turn/settle cycle. Mirrors setGameSpeedForTest / setGameRulesForTest.
    void setRoundStateForTest(RoundState rs) { roundState = rs; }
    GameState gameStateForTest() const { return gameState; }
    // The symmetric setter: park the table at the shoe end (what the pre-fix boundary
    // left behind) so a test can drive a mode's own end-of-shoe key from there.
    void setGameStateForTest(GameState gs) { gameState = gs; }
    size_t activePlayerIndexForTest() const { return activePlayerIndex; }
    void setActivePlayerIndexForTest(int idx) { activePlayerIndex = idx; }
    // expose the advisor verdict set by logStrategyDeviation (the source of the Book box color).
    AdvisorFeedback advisorFeedbackForTest() const { return advisorFeedback; }
    char advisorActionForTest() const { return advisorAction; }

    // the per-shoe analytics + the shoe-recalibration counter, exposed
    // (edge readout, Edge Over Time curve, streaks, std dev, strategy %, bet histogram) actually returns to
    // baseline at a shoe boundary: and that nothing else clears them mid-shoe.
    // updateHUDStateForTest/edgePercentForTest/hudStateForTest read back what the stat boxes show.
    const std::vector<double>& edgeSeriesForTest() const { return shoe_.edgeSeries; }
    const std::vector<float>& bankrollSeriesForTest() const { return shoe_.bankrollSeries; }
    const ShoeAnalytics& shoeAnalyticsForTest() const { return shoe_; }
    int runningCountForTest() const { return runningCount; }
    int backgroundCountForTest() const { return backgroundRunningCount; }
    float hiLoTrueCountForTest() const { return hiLoTrueCount(); }
    const HUDState& hudStateForTest() const { return hudState; }
    // the round currently being built, so integration tests can assert each hand's side-bet
    // kind/wager/payout without reaching into private state.
    const RoundRecord& currentRoundRecordForTest() const { return currentRoundRecord; }
    int shoeGenerationForTest() const { return shoeGeneration; }
    // The per-hand action log, whose flat indexing (getGlobalHandIndexForPlayer) must stay in step with
    // the seat vectors. Exposed so a test can prove an action call lands INSIDE the vector: an index past
    // the end is UB that ASan sees and a green suite does not.
    std::size_t handActionsSizeForTest() const { return handActions.size(); }
    // Drive the real shoe boundary (the same path the R key and auto-play advance take) from a test.
    void startNewShoeForTest() { startNewShoe(); }
    // Drives the Daily shoe boundary directly. The full path (deal to the cut card) needs a whole shoe
    // dealt through the round machine, which is what the B18 seeded tests do at length; this hook lets
    // the Daily's OWN behaviour -- book the result, deal no further shoe -- be asserted on its own.
    void finishDailyShoeForTest(const ShoeRecord& finishedShoe) { finishDailyShoe(finishedShoe); }
    // The Daily's date key, for booking a run headlessly (the boundary reads it off the session).
    void setDailyDateKeyForTest(const std::string& key) { dailyDateKey_ = key; }
    // The tournament's symmetric hook. A real stage boundary needs a whole shoe dealt through the round
    // machine; this lets the boundary's OWN durable write -- commitTournamentShoe, the run's only one --
    // be asserted on its own. `finishedShoe` is what dealerTurn captures before resetting the record.
    void finishTournamentShoeForTest(const ShoeRecord& finishedShoe) { finishTournamentShoe(finishedShoe); }
    // The stage seam's own hook: start the next stage from a parked table -- exactly what the operator's
    // N key takes. Idempotent: while a stage is already live it deals no second shoe.
    void startNextTournamentStageForTest() { startNextTournamentStage(); }
    // Deterministic variant (B18): the same seam, but the stage shoe is built from `seed` through
    // Deck::shuffleWithSeed so a test pins the order; production keeps the OS seed and never calls it.
    void startNextTournamentStageWithSeedForTest(unsigned long long seed) { startNextTournamentStageWith(seed); }
    // The banner's drawn strings, in draw order: the one source of truth the screen, the layout dump and
    // the tests share. Pure -- no window, no SFML type, ASCII only (U13).
    std::vector<std::string> tournamentScreenLines() const;
    // Deterministic variant (B18): builds the shoe exactly as startNewShoe() does — create + shuffle + shoe record +
    // resetShoeAnalytics — but shuffles from `seed` instead of the OS RNG. For tests that need a REAL shuffled shoe
    // (not an injected card list) with a reproducible order; production never calls it.
    void startNewShoeWithSeedForTest(unsigned long long seed) { startNewShoeWith(seed); }
    // Deal the next round at the same table without touching the shoe (what R does between rounds).
    void nextRoundForTest() { nextRound(); }
    void updateHUDStateForTest() { updateHUDState(); }
    double edgePercentForTest() const { return hudState.edgePercent; }

    // U12 session view: the live session accumulators across every shoe in this play window (distinct from per-shoe).
    const std::vector<float>& sessionBankrollSeriesForTest() const { return session_.bankrollSeries; }
    const std::vector<double>& sessionEdgeSeriesForTest() const { return session_.edgeSeries; }
    const std::map<int, int>& sessionBetDistributionForTest() const { return session_.betDistribution; }
    HUDState::GraphViewMode graphViewForTest() const { return hudState.graphView; }

    // A5: the HUD keeps the same preference per pane (three independent flags), so a reset sweep that
    // clears hudState.graphView without the panes is half a fix. Exposed next to graphViewForTest() so
    // the "State field reset graphView" case can assert both halves. See hud.graphScopeIsSessionForTest().
    bool hudGraphScopeIsSessionForTest(std::size_t i) const { return hud.graphScopeIsSessionForTest(i); }

    // U12 part 1: expose one side-panel graph's current view for tests. See hud.graphScopeIsSessionForTest().
    bool graphScopeIsSessionForTest(unsigned index) const { return hud.graphScopeIsSessionForTest(index); }

    // Table settings as they stand after the profile was applied at launch.
    int playerCountForTest() const { return playerCount; }
    int gameSpeedForTest() const { return static_cast<int>(gameSpeed); }
    // Test-only: select the speed (AutoPlay makes every seat act on basic strategy via npcTakeTurn).
    void setGameSpeedForTest(GameSpeed speed) { gameSpeed = speed; }
    // D5c: the speed the player asked for when the tournament was entered -- the request the
    // run clamps to a playable tier and restores EXACTLY on exit. Read back as an int so the
    // enum needs no operator<< in the test.
    int gameSpeedAtTournamentEntryForTest() const { return static_cast<int>(gameSpeedAtTournamentEntry_); }
    // The one line the tournament screen shows when a continuous-autoplay tier was refused
    // (entry or the lever): the refused speed by name and the replacement. Empty when nothing
    // was refused -- the same string the banner, the layout dump and the tests read (rule 7).
    std::string tournamentSpeedRefusalLineForTest() const { return tournamentSpeedRefusal_; }
    // Refresh rate in Hz used by Gamer speed mode. Headless-safe default; detected from the monitor at full-mode startup
    // and injectable here so pure-logic tests can assert refresh-rate derivation without an SFML window.
    float refreshRateForTest() const { return refreshRateHz; }
    void setRefreshRateForTest(float hz) { refreshRateHz = hz; }
    int countingStyleForTest() const { return static_cast<int>(countingStyle); }
    void setCountingStyleForTest(BasicStrategy::CountingStyle style) { countingStyle = style; }
    // read the live ruleset, and in tests override it before startTestRound() so logic can
    // be driven headlessly with any rule set (soft-17, DAS, resplit, deck count, surrender) without touching disk.
    const GameRules& getGameRulesForTest() const { return gameRules_; }
    void setGameRulesForTest(const GameRules& rules) { gameRules_ = rules; }
    // Main-menu highlighted row: read/select it
    // InputHandler::navigateMenu) without an SFML window or event loop. menuSelection is otherwise private on Game.
    MenuOption menuSelectionForTest() const { return menuSelection; }
    void setMenuSelectionForTest(MenuOption option) { menuSelection = option; }
    // AppMode is otherwise private on Game. Read it
    // and assert the Escape -> main-menu path switched modes (see InputHandler::returnToMainMenu) without an event loop.
    AppMode getAppModeForTest() const { return appMode; }
    void setAppModeForTest(AppMode mode) { appMode = mode; }

    // ---- B2b: the Decision Fork study lens (AppMode::ReplayFork) ------------------
    // A fork is a study lens, never authoritative: it touches no PlayerStats, no longHistory,
    // no achievements, no bankroll, and the gate is the shared persistsProgress() predicate
    // (the fork's own Game is built with setPersistsProgress(false) by DecisionFork, B2a).
    // The store lives on Game as plain members -- NOT behind `replay`, which is null under
    // Game(true) -- so headless tests reach it exactly like betting_ does.
    static constexpr std::size_t kMaxForksPerShoe = 8;
    // The cap refusal is MODE-level: fork::Refusal is frozen in DecisionFork.hpp and has no
    // cap enumerator, so the cap name lives beside the store. ASCII, it reaches sf::Text (U13).
    static constexpr const char* kForkCapRefusal = "fork-cap-reached";

    // Enter the mode at one decision point of one recorded shoe. Refuses FIRST (Daily ->
    // continuation -> not-a-decision-point -> cap) and returns WITHOUT touching appMode;
    // only a fork that resolves changes the mode. Mirrors openDailyHistory()'s entry shape.
    void enterReplayFork(int shoeIndex, int roundIndex, int handIndex, char action);
    // Leave the mode: back to ReplayPlaying, clearing the active fork. It writes nothing.
    void exitReplayFork();

    // Headless seam: the recorded-shoe list the fork store indexes. In the app this is the
    // profile's recorded history; a headless test injects its fixture shoes here, exactly as
    // the other *ForTest() seams let tests drive state the app reads off a profile.
    void setRecordedShoesForTest(const std::vector<ShoeRecord>& shoes);

    // The mode's own readouts (the *ForTest() convention): the last refusal name ("" when the
    // last enter succeeded), whether a fork is live, how many are stored for one shoe, and
    // the mode's own tick counter -- the counter is what makes the routing test non-vacuous.
    const char* replayForkRefusalForTest() const;
    bool replayForkActiveForTest() const;
    std::size_t replayForkCountForTest(int shoeIndex) const;
    std::size_t replayForkTicksForTest() const;
    // The strip's study label (rule 8: a fork reveals the hole card, so it says STUDY). B2c
    // draws it; this round only exposes the data.
    const std::string& replayForkStudyLabelForTest() const;

    // ---- B4c: the Simulation Lab (AppMode::Simulation) ---------------------------------
    // A9 #5 is answered MODE: a thing with its own state machine owns a mode, and the Lab
    // has one (setup, run, progress, results). The mode owns its state machine, its tick
    // path and its input path; it owns NO persistence logic — the gate is the shared
    // persistsProgress() predicate (rule 5), set false BEFORE anything runs, so the byte-
    // identical test is the proof and nothing here is conditional. The autosave cadence
    // (AUTO_SAVE_EVERY_HANDS = 5) is not a substitute: a per-path conditional is the wrong
    // shape.
    //
    // Refuses FIRST and returns WITHOUT touching appMode: a Daily is a solved puzzle to
    // anyone who knows the seed (rule 8), so a Lab run beside one would answer a question
    // the player is not free to ask. The refusal is recorded BY NAME.
    void startSimulationLabSession(std::size_t hands, int decks, BetPolicyId policy,
                                   int bankroll);
    // The progress poll, called from update()'s AppMode::Simulation case. It advances ONLY
    // the Lab's own progress and returns before RoundEngine, so the live round cannot tick.
    void advanceSimulationLab(float deltaTime);
    // Leave the mode: back to the main menu, clearing the Lab's state. It writes nothing —
    // results are EPHEMERAL, there is no `simulations` array on the profile.
    void exitSimulationLabSession();
    // Complete the run on demand (the headless seam; the app reaches Results through
    // advanceSimulationLab). Fills the summary from the run's own data.
    void finishSimulationLabSession();
    // The setup screen's Return: turn the configured setup into a run. Refuses by name if
    // nothing was configured (a run that runs nothing answers nothing).
    void confirmSimulationLabSetup();

    // The mode's own readouts (the *ForTest() convention): the phase, the last refusal name
    // ("" when the last start succeeded), the poll counter — the counter is what makes the
    // routing test non-vacuous — the setup values, and the summary the screen draws.
    simlab::Phase simulationLabPhaseForTest() const;
    // The Lab's setup-row selection (which setup row the player is editing). Shared by
    // keyboard and click so both agree, exactly like menuSelection does for the main menu.
    int simulationLabRowForTest() const;
    void setSimulationLabRowForTest(int row);
    const char* simulationLabRefusalForTest() const;
    std::size_t simulationLabPollsForTest() const;
    std::size_t simulationLabHandsForTest() const;
    int simulationLabDecksForTest() const;
    int simulationLabBankrollForTest() const;
    BetPolicyId simulationLabPolicyForTest() const;
    const simlab::RunSummary& simulationLabSummaryForTest() const;
    // D2a — the run index of the series (appended at the END of the Lab's readout
    // block). The summary carries the index of the result shown; this is the LIVE
    // counter, so a headless test can name which run of a series it is on.
    std::size_t simulationLabRunIndexForTest() const;
    // D2c — the run-history switch and the retained log (appended at the END of the
    // Lab's readout block, after D2a's run index). ONE flag: the operator's answer 3
    // is "just one flag", so there is no per-detail history flag. The flag gates the
    // history FILE and nothing else -- persistsProgress() and isPersistable() stay the
    // only write predicates, and neither is read, flipped or mirrored here.
    bool keepRunHistory() const;
    void setKeepRunHistoryForTest(bool value);
    std::size_t simulationLabHistoryCountForTest() const;
    simlab::history::HistoryAggregate simulationLabHistoryAggregateForTest() const;
    const std::vector<simlab::history::RunRecord>& simulationLabHistoryForTest() const;
    // The setup values the player edits. Shared by keyboard and click so both agree,
    // exactly like setMenuSelectionForTest() does for the main menu.
    void setSimulationLabHandsForTest(std::size_t hands);
    void setSimulationLabPolicyForTest(BetPolicyId policy);
    void setSimulationLabBankrollForTest(int bankroll);

    // B6 headless seam for the rules-panel keyboard edit edge detection: inject held-key state so update() can be driven with a
    // key logically down (held for N frames) without real SFML hardware keys. When override is off (default) update() reads
    // isKeyPressed() unchanged, so gameplay behaviour is identical. resetRulesKeyOverrideForTest() restores that default.
    void setRulesKeyHeldForTest(bool left, bool right);
    void resetRulesKeyOverrideForTest();

    // Tournament hooks (see startTournamentSession): whether the shared play path is running under tournament rules, plus the
    // current stage / completion for tests that drive tournament play headlessly through Game's delegating methods.
    bool tournamentActiveForTest() const { return tournamentActive_; }
    void setTournamentActiveForTest(bool active) { tournamentActive_ = active; }
    int currentTournamentStageForTest() const { return tournament ? tournament->currentStage() : 0; }
    bool isTournamentCompleteForTest() const { return tournament && tournament->isComplete(); }
    // The StrategyTrainer is otherwise private (built only in the full constructor). Exposed out-of-line
    // assert the StrategyTrainer AppMode routes to trainer->update() and advances session time (see Game::trainerElapsedSecondsForTest).
    float trainerElapsedSecondsForTest() const;

    // expose SoundManager state so headless tests can assert the event->queue path without SFML.
    size_t soundPendingForTest() const { return sound_.pendingSounds().size(); }
    const std::vector<std::string>& soundQueueForTest() const { return sound_.pendingSounds(); }
    int soundTotalPlayedForTest() const { return sound_.totalSoundsPlayed(); }
    float soundVolumeForTest() const { return sound_.settings().soundVolume; }
    float musicVolumeForTest() const { return sound_.settings().musicVolume; }
    bool soundMutedForTest() const { return sound_.isMuted(); }
    void setSoundVolumeForTest(float v) { sound_.setSoundVolume(v); }
    void setMusicVolumeForTest(float v) { sound_.setMusicVolume(v); }
    void setMutedForTest(bool m) { sound_.setMuted(m); }

    // ---------------- Player Actions (public

    void hit();
    void stand();
    bool doubleDown();
    bool split();
    bool surrender();

    // place an optional side bet on the human seat's main hand before the deal. The payout is
    // resolved later, inside deal() via resolveSideBets(): BEFORE any main-hand settlement
    // choice (guarded by bankroll). Public + headless-safe: tests drive a full betting->deal cycle with it; the UI calls
    // it from PlaceBets. A zero wager opts out regardless of kind.
    void placeSideBet(SideBetKind kind, int wager);

    // Whether the human seat can currently place bets interactively: round in PlaceBets, active seat is the human
    // (index 0) and betting isn't auto-advanced by AutoPlay/Hyper/Gamer. Mirrors InputHandler's input gate
    // hints use one shared predicate; returns false outside PlaceBets. Used to decide whether to draw the side-bet control line.
    bool canPlaceBets() const;

    // Whether a stage boundary is reachable right now: a live, incomplete tournament whose TABLE is parked at the shoe
    // end (gameState GameOver). The same named predicate the shoe end, the operator's key and the autoplay path all
    // consult, so a stage can never be advanced from a live table and the seam stays idempotent. Safe from any state.
    bool canAdvanceTournamentStage() const;

    // Whether a game speed is allowed while a tournament is running: the three continuous-autoplay tiers
    // GameTiming::isAutoPlaying names (AutoPlay, Hyper, Gamer) drive the human seat from the machine, so
    // inside a live tournament they are REFUSED and the run clamps to a playable tier instead. True for
    // every speed outside a tournament -- the main game keeps all three. The same named predicate the
    // entry clamp, the lever and the tests consult, mirroring canPlaceBets()/canAdvanceTournamentStage().
    bool tournamentAllowsAutoPlay(GameSpeed speed) const;

    // The human seat's active side-bet kind, read off the live main hand when it exists and otherwise off the pending intent so
    // a selection made during PlaceBets (before the deal) still surfaces. Drives SideBetEvaluator::paytableText() for U9. Pure --
    // set in headless tests via placeSideBet(); mirrors canPlaceBets()/activeMinBet() as a thin state accessor.
    SideBetKind activeSideBetKind() const;

    // Minimum bet the human seat must reach before confirming: a tournament's escalating stage minimum when the shared play
    // path is running under tournament rules, otherwise the ordinary table MINIMUM_BET. Consulted by betting so both the UI
    // and auto-play honour the same floor without repeating it.
    int activeMinBet() const;

    void run();

    // B7 — single persist-on-exit choke point. Every route that leaves play back to the main menu funnels through it so a
    // session's bankroll / shoe record / current table settings / unlocked achievements are stamped and saved exactly once,
    // instead of only on the window-close path (before B7 an Escape exit dropped everything). Pure Game state: no SFML
    // window required, which is what makes it headless-testable. Called from InputHandler::returnToMainMenu().
    void persistOnExit();

    // D5c: the exit half of the tournament speed boundary (see startTournamentSession). Called from
    // every exit route that leaves a tournament back to the main menu, right beside persistOnExit(),
    // so the player's own speed is exactly what it was rather than the tier the run clamped to.
    // Gated on the entry snapshot, so an exit that never entered a tournament changes nothing.
    void restoreSpeedAfterTournament();

    // D5b: the tournament's OWN tempo, seen from the HUD side. A separate stored value
    // on the run (Tournament owns the value; see include/Tournament.hpp) -- these four
    // are the seam the screen, the `T` key and the click go through, and every one is
    // nullptr-guarded AND tournament-gated, so ordinary play never reaches any of it and
    // `gameSpeed` is not read or written by a single one. The shape is the one copied
    // from canAdvanceTournamentStage() / tournamentAllowsAutoPlay() beside it.
    int tournamentTempoForTest() const;
    void setTournamentTempoForTest(int index);
    void stepTournamentTempo(int direction);
    // The authored row, looked up BY NAME -- null when the table has no such row, so a
    // consumer never hand-rolls a rect, a label or a key.
    const valuecontrol::Spec* tournamentTempoSpec() const;

    // ---- The shared "this session does not persist progress" seam (IDEAS.md rule 5) ----------
    // True for ordinary career play (the default). Features that run on the LIVE Game and must leave
    // the career profile exactly as they found it -- in-game drills, the simulation lab, a decision
    // fork, the scripted tutorial -- set it false for the duration of the session.
    //
    // It is NOT a mirror of Player::setPersistable(false), and the two gates compose:
    //   * setPersistable(false) is a BLANKET write-off for a seat that builds its own table (the
    //     Daily, the tournament, every NPC). It turns off every write for that seat, so a session
    //     that wants to persist exactly ONE thing cannot use it, and a seat rebuilt mid-session drops
    //     the flag.
    //   * the narrow commit (commitDailyResult / commitTournamentShoe) is the opposite shape: read the
    //     career file, touch one slice, write it back.
    // This predicate is the generalisation of the first, and it gates THREE paths, because gating the
    // write alone is not enough:
    //   1. the write path        -- routed through saveProgress()
    //   2. the history path      -- addRoundRecord / addShoeRecord mutate the seat's IN-MEMORY profile,
    //                               so the NEXT ordinary save would write this session's rounds.
    //   3. the achievement path  -- the manager unlocks live and its set is stamped onto every save.
    // Every feature that uses it should carry the same test: a run leaves the saved profile
    // byte-identical (tests/test_persists_progress.cpp).
    bool persistsProgress() const { return persistsProgress_; }
    void setPersistsProgress(bool value) { persistsProgress_ = value; }

    // The ONE write path for the human seat's career progress. Every seat-save site routes through
    // here, so both gates live in one place: the seat's own persistable flag (NPCs, the Daily seat,
    // the tournament seat) AND this session predicate. B1's hazard was that the save sites were
    // enumerated by hand and a seventh appeared; a write that goes through one function cannot be
    // missed the way seven call sites can.
    void saveProgress();

    // The ONE shoe-boundary booking path: stamp the finished shoe into the seat's profile (and, at
    // the two exit sites, the unlocked-achievement set) and save. Used by persistOnExit, the pause
    // Restart / Quit-to-Menu options, the mid-shoe reshuffle and the end-of-shoe path. A session that
    // does not persist progress books nothing -- no history append, no write.
    void bookShoeProgress(bool stampUnlockedAchievements);


    // Click the count-style label ("Count (Hi-Lo)") to toggle between counting systems. Both are always
    // counted in the background; this swaps which buffer drives the active count and flips the style.
    void toggleCountingStyle();
    // begin/restart a training session from the main menu. Guards against nullptr
    // so headless construction (which skips building the trainer) never crashes.
    void startTrainerSession(int deckCount = 6, int secondsPerSession = 0);
    // begin/restart a tournament from the main menu. Guards against nullptr so headless
    // construction (which never builds the tournament) can't crash when the menu calls this; takes config or defaults.
    void startTournamentSession(const Tournament::TournamentConfig& config = {});
    // begin/restart the statistics dashboard from the main menu. Guards against nullptr so
    // headless construction (which never builds the dashboard) can't crash when the menu calls this; on first entry it seeds
    // the dashboard from the player's career stats + flattened round history.
    void startStatsSession();
    // ---- Daily Challenge --------------------------------------------------
    // Begin a Daily shoe for `dateKey` ("YYYY-MM-DD"): the FIXED rule set, a shoe seeded from the date
    // so it is the same shoe on every machine, a fixed starting bankroll, one player, and an EPHEMERAL
    // seat. Ephemeral is what makes the Daily safe: the fixed rules, the fixed chips and the run's
    // stats are all session state that must never reach the career file -- and rememberTableSettings()
    // writes gameRules_ to the profile at every save point, so a persisting Daily seat would silently
    // replace the player's custom rules with the Daily's.
    // `practice` replays a past Daily: same shoe, recorded in history, never moves the streak.
    void startDailySession(const std::string& dateKey, bool practice = false);
    bool dailyActive() const;    // a Daily shoe is running (finished or not)
    bool dailyComplete() const;  // the Daily shoe ran out; the result is booked, no new shoe will deal
    bool dailyPractice() const;
    const std::string& dailyDateKey() const;
    int dailyNet() const; // chips over Daily::kStartingBankroll, valid once complete
    // Books a finished Daily on the REAL career file. Deliberately a read-modify-write of the profile
    // on disk rather than a save of the seat: the seat is ephemeral and cannot write, and this path
    // touches the Daily fields only. `shoe` is the finished record, which carries its own mode,
    // isContinuation and rounds -- the router sends it to the Daily history, never to the career one.
    void commitDailyResult(const Daily::DailyResult& result, const ShoeRecord& shoe);

    // ---- The Daily's one-and-done door -------------------------------------
    // A scored day opens the SUMMARY of the run that was played. It never deals a shoe: one shoe per
    // day is the feature, and the previous behaviour -- routing a scored day into yesterday's shoe as
    // "practice" -- is what a player reported as "it starts playing another". The numbers on this
    // screen are read from the CAREER FILE, not from the seat: the Daily seat is ephemeral, and B23 is
    // exactly the defect of a consumer reading a value nothing syncs.
    void openDailySummary();
    // The list of past Daily runs, newest first. The row plays that day as practice; the row's Replay
    // button opens the recorded shoe in the replay.
    void openDailyHistory();
    int dailyHistorySelection() const { return dailyHistorySelection_; }
    void setDailyHistorySelection(int index) { dailyHistorySelection_ = index; }
    // The numbers the summary shows, read from the CAREER FILE (the seat is ephemeral -- B23). With no
    // session in hand (entering from the menu on a scored day) it resolves the NEWEST run, which is
    // what the player means by "the one I played". Not const: Player::getProfile() is a non-const
    // accessor (it returns by value), and making it const for this would touch every seat consumer.
    // B28: it returns a CACHE built at the screen's entry points, not a fresh read -- see
    // rebuildDailySummaryCache_() for why a per-frame read is a defect, not an implementation detail.
    Daily::SummaryData dailySummaryData();
    // The past-dailies rows, built from the career file by the pure model in DailyHistoryRows.hpp.
    // The renderer draws them, the hit-test indexes them, the keyboard selects them and the layout
    // dump prints their keys -- one list, four consumers. Returned by CONST REFERENCE into the cache
    // for the same B28 reason; a caller that acts on a row must copy the dateKey out first, because
    // booking a run rebuilds the list.
    const std::vector<dailyhistory::Row>& dailyHistoryRows();
    int dailyHistoryScroll() const { return dailyHistoryScroll_; }
    void setDailyHistoryScroll(int top) { dailyHistoryScroll_ = top < 0 ? 0 : top; }
    // The keyboard cursor on the summary screen's three rows (Copy / History / Menu).
    int dailySummarySelection() const { return dailySummarySelection_; }
    void setDailySummarySelection(int index) { dailySummarySelection_ = index; }

    // ---- Shoe codes (IDEAS.md #4) ------------------------------------------
    // Start the shoe a decoded code describes, as a GUEST session. `setup` comes from
    // shoeimport::prepare() (include/ShoeImport.hpp), which is where every decision is made and
    // headless-tested; this call only applies it. The session is the Daily's shape with the Daily's
    // bookkeeping removed: the SENDER's rules, seats, counting style and starting stack, an EPHEMERAL
    // seat (setPersistable(false) -- rememberTableSettings() stamps gameRules_ into the profile at
    // every save point, so a persisting guest seat would silently replace the player's own rules),
    // persistsProgress() false (rule 5), and a record tagged ShoeMode::Imported, which
    // PlayerProfile::addShoeRecord() routes to NOTHING. It therefore reaches no history list, feeds
    // no career stat, and can never be booked as a Daily attempt.
    void startImportedShoe(const shoeimport::Setup& setup);
    // A shoe code to load as soon as the window is up (main.cpp's --load-shoe-code seam). Set before
    // run(); consumed exactly once, AFTER the name-entry gate, because a guest shoe plays at a table
    // whose seat 0 is the named human.
    void queueStartupShoeCode(const shoeimport::Setup& setup) { startupShoeCode_ = setup; }
    bool importedActive() const { return importedActive_; }
    // The canonical code of the guest shoe in play, for the pause panel to show and copy. Empty when
    // no imported shoe is running.
    const std::string& importedCode() const { return importedCode_; }
    // The code for the shoe the player is standing in, "" when it cannot be encoded (a continuation
    // shoe, a Daily, an imported shoe). Rule 2 / rule 8.
    std::string currentShoeCode() const;

    // Name-entry screen (U7): editing state + commit/gate. m_nameBuffer_ holds the text currently being typed; append/backspace
    // mutate it with a hard max-length clamp so both headless tests and InputHandler share one source of truth, and GameRenderer
    // reads nameEntryText() to draw it. needsNameEntry() gates the automatic "enter your name before the main menu" prompt on
    // whether the profile has ever stored a name; commitPlayerName() writes that name into seat 0's display + persisted profile.
    void nameEntryAppendChar(char c);
    void nameEntryBackspace();
    const std::string& nameEntryText() const;
    bool needsNameEntry();
    void commitPlayerName(const std::string& name);

    // Shoe-code entry screen (IDEAS.md #4 milestone 2b): the same clamped-buffer pattern as the name
    // entry above, so InputHandler edits and GameRenderer draws from ONE source of truth. The clamp is
    // Constants::MAX_SHOE_CODE_INPUT, deliberately larger than the 26-character token: a pasted code
    // can arrive with spaces and newlines (a chat client wraps it), and shoecode::normalize() strips
    // whitespace before decoding -- clamping to 26 would reject a paste that is perfectly valid.
    // shoeCodeEntryStatus() carries the last rejection reason so the screen can print WHY a code was
    // refused instead of silently doing nothing.
    void shoeCodeEntryAppendChar(char c);
    void shoeCodeEntryBackspace();
    void shoeCodeEntryClear();
    const std::string& shoeCodeEntryText() const;
    void setShoeCodeEntryStatus(const std::string& status);
    const std::string& shoeCodeEntryStatus() const;
    // headless count of rounds fed to the dashboard through the real startStatsSession ->
    // feed path (mirrors the *ForTest() convention). Exposed as a plain int
    // exactly once without needing the incomplete StatsDashboard type in Game.hpp. nullptr-guarded for headless builds.
    int statsPerRoundCountForTest() const;
    float deltaTime;

    friend class GameRenderer;
    friend class InputHandler;
    friend class HandEvaluator;
    friend class RoundDealer;
    // Follow-up #8 (settlement/aftermath): AchievementFeeder drives settlement bookkeeping off game.* members.
    friend class AchievementFeeder;
    friend class SessionLifecycle;
    friend class RoundEngine;

  private:
    AppMode appMode = AppMode::MainMenu;
    // ---- B2b: the ReplayFork store (see the public contract above) ------------------
    // Plain members, NOT a unique_ptr behind `replay`: Game(true) builds no replay, and the
    // headless tests that drive this mode must reach the store. Same shape as betting_ --
    // built in BOTH ctors, no SFML dependency. In memory only: no schema change, no
    // ShoeRecord field, no JSON reader/writer.
    //
    // Keyed (shoeIndex, roundIndex, handIndex): fork::ForkMarker carries only (roundIndex,
    // handIndex), so the shoeIndex half of the triple is supplied by THIS store.
    struct ReplayForkEntry
    {
        int shoeIndex = -1;
        int roundIndex = -1;
        int handIndex = -1;
        char action = '\0';
        // Named `decision`, not `fork`: `fork` is the module's NAMESPACE (DecisionFork.hpp),
        // and a member spelled fork would shadow it in this very declaration's scope.
        std::unique_ptr<fork::DecisionFork> decision;
    };
    std::vector<ReplayForkEntry> replayForks_;
    std::size_t replayForkTicks_ = 0;
    std::string replayForkRefusal_;
    std::string replayForkStudyLabel_;
    // Resolve the branch the player chose for the ONE fork on screen. Private: InputHandler
    // is a friend of Game and is the only caller (the mode's own input path). It replaces
    // the stored fork with the one that answers the chosen action, so exactly one entry
    // changes per choosing event -- never a second fork, never the live round.
    void selectReplayForkBranch(char action);
    // The fixture/recorded-shoe list the store indexes. In the app this is filled from the
    // seat's recorded history; setRecordedShoesForTest() is the headless seam.
    std::vector<ShoeRecord> recordedShoesForForks_;
    // ---- B4c: the Simulation Lab's state (see the public contract above) -------------
    // Plain members, NOT a unique_ptr behind `replay`: Game(true) builds no replay, and the
    // headless tests that drive this mode must reach the Lab's state. Same shape as the
    // ReplayFork store above -- built in BOTH ctors, no SFML dependency.
    //
    // In memory only: results are EPHEMERAL, so there is no schema change, no `simulations`
    // array, no ShoeRecord field, no JSON reader/writer (rule 6: the schema is not widened
    // for a run that is not stored).
    simlab::Phase simulationLabPhase_ = simlab::Phase::Setup;
    std::size_t simulationLabPolls_ = 0;
    int simulationLabRow_ = 0;
    std::size_t simulationLabHands_ = 0;
    std::size_t simulationLabHandsDone_ = 0;
    int simulationLabDecks_ = 0;
    int simulationLabBankroll_ = 0;
    BetPolicyId simulationLabPolicy_ = BetPolicyId::Flat;
    unsigned long long simulationLabSeed_ = 0;
    simlab::RunSummary simulationLabSummary_;
    std::string simulationLabRefusal_;
    // D2a — the run counter of the current series. It is the ONLY thing that makes a
    // session's runs a reproducible SERIES: the seed of a run is
    // simlabSeedFor(setup) + this index, so run #3 of a setup is always the same
    // shoe. Reset ONLY by exitSimulationLabSession() and by the menu row's hands == 0
    // entry, i.e. a new session starts a new series.
    std::size_t simulationLabRunIndex_ = 0;
    // D2a — the Lab's ONE run-begin and run-complete helpers. Every entry (the menu
    // row, the setup screen's Return, the results screen's Enter) reaches them through
    // the ONE session starter, so there is exactly one mint and one summary fill.
    void beginSimulationLabRun();
    // D2c — the run-history switch (OFF by default, the operator's answer 3) and the
    // retained log. The log is loaded ONCE at Lab entry and cached here; a per-frame
    // reader of the file is a B28 defect on arrival. The flag gates the history FILE
    // only -- it is not a write predicate, and the two write predicates are never read
    // from here.
    bool keepRunHistory_ = false;
    std::vector<simlab::history::RunRecord> simulationLabHistory_;
    void recordSimulationLabRunHistory();
    // D2c — the history screen's two transitions (the operator's answer 2: a separate
    // screen reached from Results). The mode owns them, so the input path only asks.
    void openSimulationLabHistory();
    void returnSimulationLabToResults();
    void completeSimulationLabRun();
    // Text currently being typed on the NameEntry screen (U7). Appended/backspaced by InputHandler via nameEntryAppendChar/
    // nameEntryBackspace and read by GameRenderer via nameEntryText(); clamped to Constants::MAX_PLAYER_NAME_LENGTH.
    std::string m_nameBuffer_;
    // The shoe-code entry screen's buffer and its last rejection reason (see shoeCodeEntry* above).
    std::string shoeCodeEntryText_;
    std::string shoeCodeEntryStatus_;
    std::unique_ptr<Replay> replay;
    // its own AppMode state machine. Constructed in the full mode only; headless
    // tests drive the trainer directly. unique_ptr with an incomplete type is fine here (like Replay) because ~Game
    // is defined out-of-line in Game.cpp, where StrategyTrainer.hpp is included.
    std::unique_ptr<StrategyTrainer> trainer;
    // its own AppMode state machine, built in full mode only. unique_ptr with an incomplete
    // type is fine here (like Replay/StrategyTrainer) because ~Game is defined out-of-line where Tournament.hpp loads.
    std::unique_ptr<Tournament> tournament;
    // its own AppMode state machine, built in full mode only; headless tests drive the
    // dashboard directly (see test_stats_dashboard.cpp). unique_ptr with an incomplete type is fine here (like
    // Replay/StrategyTrainer) because ~Game is defined out-of-line where StatsDashboard.hpp loads.
    std::unique_ptr<StatsDashboard> statsDashboard;
    // Betting core (Feature): the money-in math (true-count derivation, Kelly/Reko optimal-bet sizing). Pure logic with
    // no SFML dependency, so Game owns it as a unique_ptr and constructs it in both ctors: like AchievementManager.
    std::unique_ptr<BettingHandler> betting_;
    GameRenderer renderer;
    InputHandler inputHandler;
    HandEvaluator evaluator;
    // Follow-up #8 (Settlement/deal()): deals the round's cards + resolves side-bet settlement, composed like the other helpers.
    RoundDealer roundDealer_;
    // Follow-up #8 (Session lifecycle): session entry points + table-settings persistence, composed like the other helpers.
    SessionLifecycle sessionLifecycle_;
    // Follow-up #8 (settlement/aftermath): feeds a settled round's human-seat outcome into the achievement engine and surfaces
    // any just-unlocked popup; composed like the other helpers.
    AchievementFeeder achievementFeeder_;
    // ---------------- SFML ----------------

    sf::RenderWindow window;

    sf::View gameView;

    sf::Texture backgroundTexture;
    std::unique_ptr<sf::Sprite> backgroundSprite;

    sf::Texture cardTexture;
    sf::Font font;

    // ---------------- UI ----------------

    HUD hud;
    HUDState hudState;

    // Sound & music. Default-constructed in every mode; buffers are only decoded by loadAssets(), which
    // the headless constructor skips
    // when assets aren't loaded, so Game event hooks can call it unconditionally from both full and headless paths.
    SoundManager sound_;

    MenuOption menuSelection = MenuOption::PlayGame;
    PauseOption pauseSelection = PauseOption::Resume;
    GameSpeed gameSpeed = GameSpeed::Normal;
    // Refresh rate in Hz for Gamer speed mode. Headless-safe default; detected from the monitor at full-mode startup and
    // injectable via setRefreshRateForTest
    float refreshRateHz = GameTiming::DEFAULT_REFRESH_HZ;
    BasicStrategy::CountingStyle countingStyle = BasicStrategy::CountingStyle::REKO;
    // the live table rules. Default-constructed values mirror the compile-time Constants
    // exactly, so headless tests that never set rules behave identically to before. Restored from the profile in
    // applySavedTableSettings() and written back via rememberTableSettings(). The in-game rules-config panel edits this
    // struct directly (see update()); `gameRulesSelectedRow` is the panel's highlighted row while editing it.
    GameRules gameRules_;
    int gameRulesSelectedRow = 0;

    // B6b (IDEAS.md #7): the player's OWN table rules, captured the moment a challenge is armed.
    // A challenge overlays a rule set on a COPY (B6a's rulesForShoe) and the seat plays under it --
    // but `gameRules_` is also what rememberTableSettings() stamps into the profile at every save
    // point, so an overlay that simply overwrote gameRules_ would leak the constraint into the
    // career's table settings on the next launch. This is the one place the base is kept, and the
    // one place it is restored (startNewShoeWith restores before it overlays, disarmChallenge
    // restores outright). GameRules is not widened; this is a Game member, not a rule field.
    GameRules challengeBaseRules_;
    bool challengeBaseRulesValid_ = false;

    // B6 rules-panel keyboard edit edge detection. rulesRightPrev_ / rulesLeftPrev_ hold the previous frame's held state so
    // applyGameRuleEdit fires only on a false->true press (one step per tap, no repeat-storm while a key is held). The m_rules*
    // members are a headless test seam: when override is off (default) update() reads real SFML hardware keys via isKeyPressed();
    // when on, it reads the injected values instead so held-key frames can be simulated without a window.
    bool rulesRightPrev_ = false;   // last frame's Right-held state (B6 edge detection)
    bool rulesLeftPrev_  = false;   // last frame's Left-held state (B6 edge detection)
    bool m_rulesKeyOverride_ = false;
    bool m_rulesRightHeld_ = false;
    bool m_rulesLeftHeld_  = false;

    // NPC action timing
    float npcActionTimer = 0.0f;
    float npcActionDelay = 1.0f;

    float dealerStartDelayTimer = 0.0f;
    bool dealerTurnStarted = false;

    // When true, the shared play path runs under tournament rules (staged 4-deck shoes, escalating stage minimum bet, the AI
    // opponents' modified basic strategy); consulted at each betting/NPC/shoe-boundary seam in Game.cpp so ordinary play is
    // byte-identical when false. The Tournament controller holds all the rule state; Game owns it as a unique_ptr like Replay.
    bool tournamentActive_ = false;

    // D5c: the tournament's speed boundary. A tournament NEVER runs on a continuous-autoplay tier
    // (AutoPlay/Hyper/Gamer -- the three GameTiming::isAutoPlaying names): the human seat would be
    // NPC-driven (src/Game.cpp:2223, src/InputHandler.cpp:1728) and the operator could not act at all.
    // So the entry point snapshots the speed the player asked for, clamps the RUN to a playable tier,
    // and says so by name; the exit route restores the request exactly. D5b's tournament-owned speed
    // is not in the tree (`grep -c tournamentSpeed include/Tournament.hpp` is 0), so the clamp lands
    // on GameSpeed::Normal -- the playable tier the shipped stage cases already play at.
    GameSpeed gameSpeedAtTournamentEntry_ = GameSpeed::Normal;
    bool tournamentSpeedSnapshot_ = false;
    std::string tournamentSpeedRefusal_;

    // Daily Challenge session state. The seat is ephemeral, so none of this can reach the career file;
    // the only durable write is commitDailyResult(), which reads and writes the Daily fields.
    bool dailyActive_ = false;
    bool dailyComplete_ = false;
    bool dailyPractice_ = false;
    std::string dailyDateKey_;
    int dailyNet_ = 0;

    // Shoe-code guest session (IDEAS.md #4). Nothing here is durable: the seat is ephemeral, the
    // session cannot persist, and the record is tagged Imported, so no guest state can reach disk.
    bool importedActive_ = false;
    std::string importedCode_;
    // The selected row on the past-dailies list (see openDailyHistory).
    int dailyHistorySelection_ = 0;
    // The first visible row of that list's window (the list is longer than the screen).
    int dailyHistoryScroll_ = 0;
    // The keyboard cursor on the summary screen's rows.
    int dailySummarySelection_ = 0;
    // ---- B28: the two Daily screens' data, CACHED ------------------------------------
    // The screens draw every frame, and the row list is read by the hover hit-test in the SAME frame,
    // so a per-frame read means TWO profile copies per frame. Measured on a full Daily history (30
    // recorded shoes x 300 rounds, a 3.55 MB profile): 4.0 ms per copy, 8.0 ms per frame, 481 ms of
    // CPU per second at 60 fps -- on a screen that shows ten short rows. Cached, the read happens once
    // per screen ENTRY (4.1 ms) and the frame costs 0.000005 ms. The renderer already treats
    // getProfile()'s by-value copy as a per-frame hazard (see the dailyStreak() comment in
    // GameRenderer.cpp); these two caches are the same rule applied to the new screens.
    //
    // The caches are built at the screens' ENTRY POINTS (openDailySummary / openDailyHistory) and
    // invalidated by the only thing that changes the data while they are up: a booked run
    // (finishDailyShoe). A screen that opens by way of those functions therefore always reads fresh
    // data, and the staleness test is the one that matters: book a run, reopen the list, see the new row.
    void rebuildDailySummaryCache();
    void rebuildDailyHistoryCache();
    Daily::SummaryData dailySummaryCache_;
    bool dailySummaryCacheValid_ = false;
    std::vector<dailyhistory::Row> dailyHistoryCache_;
    bool dailyHistoryCacheValid_ = false;
    // The --load-shoe-code seam, consumed once by run() (see queueStartupShoeCode).
    std::optional<shoeimport::Setup> startupShoeCode_;

    int playerCount = GameConfig::DEFAULT_PLAYER_COUNT;

    void setPlayerCount(int count);

    // ---------------- Blackjack ----------------

    Deck deck;

    Hand dealer;

    std::vector<Player> players;
    int activePlayerIndex = 0;

    RoundState roundState = RoundState::PlayerTurn;

    GameState gameState = GameState::Started;

    int initialBet = 0;
    int runningCount = 0;
    // how many human-seat plays in the CURRENT round deviated from basic strategy. Read at
    // settlement to feed strategy-adherence achievements, then reset each round by nextRound(). Kept per-round rather than on
    // shoe_ because Textbook Player needs a continuous career streak while Deviation Free only needs "did this round match".
    int deviationsThisRound_ = 0;

    // the human seat's pending side-bet choice, consumed once by deal() when it applies + resolves
    // every placed side bet. Mirrors how insurance is chosen then confirmed: this records intent until the round deals.
    SideBetKind sideBetIntentKind_ = SideBetKind::None;
    int sideBetIntentWager_ = 0;
    // Other counting system's running count, kept current every draw
    int backgroundRunningCount = 0;
    float trueCount = 0;

    RoundRecord currentRoundRecord;
    ShoeRecord currentShoeRecord;

    // B6b (IDEAS.md #7): the verdict of the shoe that was just BOOKED, held between the booking
    // (bookShoeProgress, the ONE path that can read a finished record) and the boundary reset
    // (resetShoeAnalytics, the ONE place a streak moves). The near-miss numbers are record-derived,
    // so they must be taken from the record before the reset erases it -- which is why this is a
    // held value rather than a read at the boundary. NotShoe means "nothing was booked here".
    ShoeVerdict pendingShoeVerdict_;
    int challengePendingId_ = -1; // the armed id the pending verdict belongs to

    // Per-hand action tracking (parallel to player.hands)
    std::vector<std::vector<std::string>> handActions;

    // ---------------- Stats Tracking ----------------

    int shoeCumulativeWinLoss = 0;    // running win/loss for current shoe
    int sessionCumulativeWinLoss = 0; // running win/loss for entire session

    PlayerStats& getStats()
    {
        return players[0].getStats();
    }

    // Basic Strategy advisor feedback shown on the Book box after each completed player action.
    AdvisorFeedback advisorFeedback = AdvisorFeedback::None;
    char advisorAction = 0; // book's advice letter for the just-completed hand (the green/red target)

    // Per global-hand-index deviation records: source of truth during a round, mirroring handActions' indexing.
    // Popped into by logStrategyDeviation
    std::vector<std::vector<DeviationRecord>> handDeviations_;

    // Everything the HUD stat boxes + left-panel graphs report for the CURRENT shoe only: std-dev accumulators,
    // the hand-to-hand and round-to-round streaks, strategy accuracy, the bet distribution and both graph series.
    // resetShoeAnalytics() zeroes the whole struct
    ShoeAnalytics shoe_;
    // U12 session view: accumulates across every shoe in this open play window, resetting only on a fresh Game. See
    // SessionAnalytics; distinct from per-shoe shoe_ and from the persisted career longHistory.
    SessionAnalytics session_;

    // Bumped every time a new shoe begins (new game, R at end of shoe, auto-play, mid-shoe reshuffle). Exposed to
    // the HUD via HUDState::currentShoeId as the per-shoe recalibration signal. Every boundary that bumps it also
    // zeroes shoe_ and re-seeds both running counts (see resetShoeAnalytics).
    int shoeGeneration = 0;

    // B6b (IDEAS.md #7, B6 hard rule 8): the notifications a just-completed thing produced. Owned by
    // Game (the thing whose HUD it feeds), ticked ONLY in RoundEngine::tick beside the other HUD
    // timers, and pushed ONLY by AchievementFeeder -- the one place that knows both evaluators.
    // The legacy HUD pair is a mirror of this queue's front (syncToastToHud), never a second source
    // of truth, so tests/test_achievements.cpp stays green untouched.
    ToastQueue toastQueue;

    // The shared non-persisting-session predicate (see persistsProgress() above). True by default:
    // ordinary play persists. Set false by a drill / sim / fork / tutorial running on this Game.
    bool persistsProgress_ = true;


  public:
    // owns the pure-logic achievement engine. Constructed as a plain value in both the
    // full and headless ctors because it has no SFML dependency and must be checkable through *ForTest() after driving a
    // real game: unlike trainer/tournament
    // via recordHandAchievements()/onNewShoe(); the unlocked set is loaded from the profile at launch and stamped back on save.
    AchievementManager achievementManager_;

    // read/write accessors so tests (headless) can drive the manager directly and inspect the unlocked set; the
    // UI reads achievementListForTest() to render the list view.
    AchievementManager& achievementsForTest() { return achievementManager_; }
    const std::vector<Achievement>& achievementListForTest() const { return achievementManager_.all(); }

    // B6b (IDEAS.md #7): the second evaluator, owned BESIDE achievementManager_ -- never merged into
    // it, so the twelve achievement definitions, their ids and their persistence stay byte-identical
    // (the acceptance rule). Pure logic like AchievementManager, so it is a value member built in
    // BOTH ctors: a headless Game must reach the streak/tag readouts, and the screen draws the
    // challenge table through challengesForTest().
    ChallengeManager challengeManager_;

    // The ONE active challenge (A9 #9: exactly one at a time, no picker screen, no multi-arm set).
    // arm() refuses an id the table does not have, refuses a def that fails Challenge::completable(),
    // and -- this round's rule -- refuses while a Daily is running, because the Daily's fixed rule
    // set is what makes its streak mean anything. The cursor is the screen's held-key navigation
    // state (driven from Game::update(), exactly like the GameRules panel's), never a menu row.
    bool armChallenge(int id);
    void disarmChallenge();
    int activeChallenge() const; // the armed id, or -1 when nothing is armed

    // The screen's row cursor + the edge-detection pair, mirroring the GameRules panel's
    // rulesRightPrev_/rulesLeftPrev_ (B6): one tap is exactly one step, no repeat-storm while held.
    int challengeScreenCursor = 0;
    bool challengeRightPrev_ = false;
    bool challengeLeftPrev_ = false;

    // Test seams for the challenge screen's wiring (the *ForTest() convention the suite already
    // uses). These reach the manager's OWN readouts -- there is no second counter anywhere, which
    // is what the streak-readout test asserts.
    ChallengeManager& challengeManagerForTest() { return challengeManager_; }
    // arm/disarm go through Game's OWN methods, never a parallel path into the manager: the Daily
    // refusal (B6 hard rule 4) and the restore of the player's own rule set on disarm are Game's
    // rules, not the manager's, and a seam that skipped them would test a different path than the
    // one the screen uses.
    bool armChallengeForTest(int id) { return armChallenge(id); }
    void disarmChallengeForTest() { disarmChallenge(); }
    int activeChallengeForTest() const { return challengeManager_.active(); }
    int challengeCurrentStreakForTest(int id) const { return challengeManager_.currentStreak(id); }
    int challengeBestStreakForTest(int id) const { return challengeManager_.bestStreak(id); }
    const std::vector<ChallengeDef>& challengesForTest() const { return Challenge::table(); }
    int challengeCursorForTest() const { return challengeScreenCursor; }
    void setChallengeCursorForTest(int row) { challengeScreenCursor = row; }
    // The live shoe record -- the tag the screen reads and the boundary stamps.
    const ShoeRecord& currentShoeRecordForTest() const { return currentShoeRecord; }

    // feed one settled round's human-seat outcome into the achievement engine (called by HandEvaluator after
    // settlement) and set a HUDState popup for any just-unlocked achievement. Resolving shoe-end achievements happens in
    // resetShoeAnalytics() via onNewShoe().
    void recordHandAchievements(const RoundRecord& round);

    // ---------------- Setup ----------------

    void startNewGame();

    // U12 session view: cycle the side-panel graph between per-shoe and per-session accumulation.
    void cycleGraphView();

    // Table settings persistence. applySavedTableSettings() seeds playerCount / gameSpeed / countingStyle
    // from the profile loaded at launch
    // rememberTableSettings() writes the current choices back into the profile; it runs at every point the
    // profile is already being saved
    void applySavedTableSettings();
    void rememberTableSettings();

    // Shoe boundaries. resetShoeAnalytics() is the ONE place a shoe boundary is handled: it bumps the recalibration
    // signal, clears the per-shoe analytics curves (so the edge readout + Edge Over Time chart return to baseline)
    // and re-seeds the running count for the new shoe. startNewShoe() layers a freshly created + shuffled shoe and
    // a new shoe record on top of it. Every path that begins a shoe (new game, R at end of shoe, auto-play, the
    // mid-shoe reshuffle) goes through these, so no boundary can silently skip the reset.
    void resetShoeAnalytics();
    void startNewShoe();
    // Shared body of startNewShoe() / startNewShoeWithSeedForTest(); an engaged `seed` shuffles deterministically.
    void startNewShoeWith(std::optional<unsigned long long> seed);

    void loadAssets();

    void nextRound();

    // Tournament-only shoe boundary: advance to the next stage (reshuffling a fresh four-deck shoe and re-opening betting at
    // the higher stage minimum) when another remains, or mark the tournament complete once the final stage has run out. Called
    // from dealerTurn() after the last hand of a stage's shoe while tournamentActive_. Private; Game.cpp owns the logic.

    // The stage seam: build the next stage's fresh shoe and re-open betting at that stage's minimum,
    // so the table is NOT parked at GameOver between stages. finishTournamentShoe() calls this at the
    // shoe end; the operator's N key re-fires the same entry point from a parked table. A no-op unless
    // a stage remains, and idempotent while a stage is live. `startNextTournamentStageWith` is the
    // shared body: an engaged seed builds the stage shoe through Deck::shuffleWithSeed (rule 3), the
    // production path keeps the OS RNG.
    void startNextTournamentStage();
    void startNextTournamentStageWith(std::optional<unsigned long long> seed);
    void finishTournamentShoe(const ShoeRecord& finishedShoe);

    // Daily-only shoe boundary: book the run (net over the fixed starting bankroll) and stop. Unlike
    // ordinary play this does NOT open a new shoe: one shoe per day is the whole feature. `finishedShoe`
    // is the record captured by the caller BEFORE currentShoeRecord is reset, because the reset erases
    // it -- it carries the mode, the continuation flag and the rounds.
    void finishDailyShoe(const ShoeRecord& finishedShoe);

    void deal();

    // ---------------- Game Loop ----------------

    void update(float deltaTime);

    // Advance the round/turn state machine one frame regardless of AppMode — update()'s Playing path minus the guard, so tests
    // can drive PlayerTurn -> DealerTurn -> Cleanup directly (no window or input) through RoundEngine::tick().
    void advanceTurnState(float deltaTime);
    void updateHUDState();

    // Per-concern HUD sync helpers; updateHUDState composes them
    // counting, sound, advisor/turn, shoe analytics) is one self-contained block. Pure refactor: every hudState field's
    // value and type are unchanged; see test_hud_layout.cpp which locks the values through hudStateForTest().
    void syncBettingAndSideBet();

    void syncPlayerBankrolls();

    void syncCounting();

    void syncSoundState();

    void syncBookAdvisor();

    void syncShoeAnalytics();

    // Shared HUD timer countdown for summary / after-hand / after-shoe timers.
    void tickTimer(float& timerField, float deltaTime);
    // B6b (IDEAS.md #7, B6 hard rule 8): the ONE mirror from the toast queue to the legacy HUD pair
    // (HUDState::pendingAchievementName + achievementToastTimer). Called from RoundEngine::tick right
    // after toastQueue.tick(), and from AchievementFeeder after a push, so the pair is always a view of
    // the queue's front -- never a second source of truth -- which is what keeps tests/test_achievements.cpp
    // green UNTOUCHED while the queue becomes the real, multi-entry, per-entry-lifetime owner.
    void syncToastToHud();
    // Advance + wrap activePlayerIndex (and evaluate Blackjack) at insurance-loop boundaries.
    void advanceToNextInsurancePlayer();

    // Removed: void draw(); - now in GameRenderer
    // ---------------- Betting ----------------

  public:
    // Place the human's current hand bet and record it for the session bet-distribution histogram. Public (with
    // activeTrueCount() below) so tests can drive a full betting round without SFML.
    void confirmBet();

    // Accept or decline insurance on the active seat's current hand. These are public (rather than private like their
    // InputHandler-facing callers assume)
    // headlessly -- most importantly the dealer-natural regression that fires after a player declines insurance against
    // a natural dealer (see test_dealer_blackjack.cpp).
    void confirmInsurance();
    void declineInsurance();

    // Kelly-based optimal bet calculation (uses kellyFraction)
    int calculateOptimalBet(float trueCount, float kellyFraction, int bankroll, int minBet, int maxBet) const;

    // The true count the betting logic should act on for the active counting system: Reko uses the raw running
    // count ("the true count is the running count"), Hi-Lo normalizes by decks remaining. Drives the human's
    // auto-bet paths (manual Left-arrow bet and AutoPlay)
    float activeTrueCount() const;

    // Label for the true-count box on the right panel, reflecting which system is displayed. Under Hi-Lo it is genuinely a
    // "True Count"; under Reko the number shown IS the running/betting count ("the true count is the running count" per the
    // roadmap), so calling that "True Count" reads as a broken negative on a fresh shoe and is labelled "Betting Count (Reko)".
    // Pure -- read from a headless Game(true) exactly like activeTrueCount(); HUD.cpp applies it via StatBox::setTitle().
    std::string trueCountStatusLabel() const;

    // Betting-phase control hints, the single source of truth for the two lines drawn in the play band during PlaceBets. One
    // consistent "<key> <action>" format so they can't drift against startupControlsBanner() or other screens (U4); each key is
    // one of the real PlaceBets bindings (Left=auto Kelly, Right=confirm). Pure -- shared with headless tests, no SFML.
    std::string bettingControlsHint() const;
    std::string sideBetControlsHint() const;

    // The Hi-Lo true count regardless of which style is on screen: `runningCount` holds the active system's count
    // and `backgroundRunningCount` the other one (see afterDraw). The edge estimate is calibrated against Hi-Lo
    // true counts, so the Edge % box and the Edge Over Time chart read from this rather than from the displayed
    // count - feeding Reko's raw (unbalanced, offset) count into that calibration would put the readout wildly
    // out of range on the first round of every shoe.
    float hiLoTrueCount() const;

    // Startup "PLAYER CONTROLS" banner (the console block printed once at game start). Single source of truth shared by
    // the production print site and headless tests: B11 corrected its Left/Right labels so they match the InputHandler.cpp
    // PlaceBets bindings (Left = auto Kelly bet via calculateOptimalBet()/setBet, Right = confirm). Pure -- no SFML or
    // mutable Game state -- so a Game(true) instance reads it directly. Not suffixed *ForTest() because Game::Game() calls
    // it in production too; mirrors how calculateOptimalBet()/activeTrueCount() are plain public helpers.
    std::string startupControlsBanner() const;

  private:
    // evaluate + bankroll every seat's side bet once all cards are known (called from deal()),
    // BEFORE any main-hand settlement via evaluateHands(). Side bets pay out / lose independently of the main hand.
    void resolveSideBets();

    // ---------------- Dealer ----------------

    // Central helper: update running count and check cut card after each draw
    void afterDraw(Card card);

    // Collect all cards currently on the table (for reshuffle fallback)
    std::vector<Card> collectTableCards() const;

    // Handle rare case where deck runs out before cut card
    void handleEmptyDeck();

    void dealCardToPlayer(Hand& hand);
    void dealCardToDealer();

    void dealerTurn();

    void offerInsurance();

    char giveBasicStrategyAdvice(Hand& playerHand, Hand& dealerHand);
    void logStrategyDeviation(char actionTaken);
    // U10c: action-validation feedback ("tried to double down but ...") surfaced via Logger::warn() for every active seat used to
    // spam the console during auto-play, since NPCs hit these dead branches too. It logs only for the human seat (activePlayerIndex
    // == 0); an NPC mis-attempt still returns false but writes nothing, keeping the log readable. Message text is unchanged.
    void logInvalidAction(const std::string& player, const std::string& reason);

    // NPC decision making
    void npcTakeTurn();

    // Compute global hand index for handActions (flat list across all players)
    size_t getGlobalHandIndexForPlayer(size_t playerIdx, size_t handIdx);

    // Accessors for the seat whose turn it is, so action methods don't re-index every time.
    Player& activePlayer() { return players[activePlayerIndex]; }
    Hand& activeHand() { return activePlayer().hands[activePlayer().currentHand]; }
};
