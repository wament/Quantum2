#include "Game.hpp"
#include "BasicStrategy.hpp"
#include "RoundEngine.hpp"
#include "SideBet.hpp"

#include "DealerPolicy.hpp"

#include <sstream>
#include <stdexcept>
#include <filesystem>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "FontManager.hpp"
#include "Logger.hpp"
#include "Replay.hpp"
#include "StrategyTrainer.hpp"
#include "Tournament.hpp"
// included fully here so Game's out-of-line destructor destroys the unique_ptr with a
// complete type, and startStatsSession() can seed the dashboard from the player's history + career stats. Pure-logic + no
// new include cycle (pulls only GameRecord/SFML, already in this chain).
#include "StatsDashboard.hpp"
// Betting core is pure-logic; included fully here
// complete type, and both ctors can construct it. No new include cycle (pulls only Deck/BasicStrategy, already in chain).
#include "BettingHandler.hpp"

// Defined here (Replay.hpp is included in this translation unit)
// destruction runs with a complete Replay type regardless of who destroys the Game.
Game::~Game() {}

// --- Refresh-rate ("Gamer") detection ---------------------------------------------------------------
// This SFML build's sf::VideoMode exposes no public refresh-rate reader
// the OS at startup (Linux/XRandr). Best-effort: falls back to GameTiming::DEFAULT_REFRESH_HZ when there's no display or
// XRandr isn't available. The value is injected into Game
#if defined(__linux__) && !defined(__ANDROID__)
namespace
{
    // Parse the refresh rate (Hz) from a single XRandr output line, taking the last floating-point number on it as the
    // rate (modern xrandr appends it to the current-mode token, e.g. "1920x1080_144.00" or "@144").
    float refreshHzFromCurrentLine(const std::string& line)
    {
        float last = 0.0f;
        bool inNumber = false;
        size_t start = 0;
        for (size_t i = 0; i <= line.size(); ++i)
        {
            char c = static_cast<char>((i < line.size()) ? line[i] : ' ');
            const bool digitOrDot = (c == '.') || (c >= '0' && c <= '9');
            if (digitOrDot)
            {
                if (!inNumber)
                {
                    inNumber = true;
                    start = i;
                }
            }
            else if (inNumber)
            {
                inNumber = false;
                last = std::strtof(line.c_str() + start, nullptr);
            }
        }
        return last;
    }

    float detectMonitorRefreshHz()
    {
        FILE* pipe = popen("xrandr --query 2>/dev/null", "r");
        if (!pipe)
            return GameTiming::DEFAULT_REFRESH_HZ;

        std::string output;
        char buffer[512];
        size_t read = 0;
        while ((read = fread(buffer, 1, sizeof(buffer) - 1, pipe)) > 0)
        {
            buffer[read] = '\0';
            output += buffer;
        }
        pclose(pipe);

        // The active output's mode line is marked with 'current'; its refresh rate is the last float on that line.
        std::istringstream stream(output);
        std::string line;
        while (std::getline(stream, line))
        {
            if (line.find("current") != std::string::npos)
                return refreshHzFromCurrentLine(line);
        }
        return GameTiming::DEFAULT_REFRESH_HZ;
    }
}
#else
static float detectMonitorRefreshHz() { return GameTiming::DEFAULT_REFRESH_HZ; }
#endif

Game::Game()
    : window(
          sf::VideoMode({Constants::WINDOW_WIDTH, Constants::WINDOW_HEIGHT}), Constants::WINDOW_TITLE),
      gameView(
          sf::FloatRect(
              {0.f, 0.f},
              {static_cast<float>(Constants::WINDOW_WIDTH),
               static_cast<float>(Constants::WINDOW_HEIGHT)})),
      inputHandler(*this),
      evaluator(*this),
      roundDealer_(*this),
      sessionLifecycle_(*this),
      achievementFeeder_(*this)
{
    window.setView(gameView);
    players.push_back(Player(Constants::DEFAULT_PLAYER_NAME));
    // Open the main menu on the settings this player actually uses instead of the compile-time defaults.
    applySavedTableSettings();
    npcActionTimer = 0.0f;
    npcActionDelay = 1.0f;
    // Gamer mode reads the monitor's refresh rate from hardware here (headless tests inject it via setRefreshRateForTest).
    refreshRateHz = detectMonitorRefreshHz();
    loadAssets();

    // wire up sound + music and restore the player's saved volumes/mute from the profile. Buffers are only
    // decoded here (full mode); the headless constructor skips loadAssets()
    sound_.registerAssetPaths(Constants::Sound::SOUND_DIR, Constants::Sound::MUSIC_DIR);
    sound_.loadAssets();
    {
        const PlayerProfile sprof = players[0].getProfile();
        SoundManager::Settings ss;
        ss.soundVolume = static_cast<float>(sprof.preferredSoundVolume);
        ss.musicVolume = static_cast<float>(sprof.preferredMusicVolume);
        ss.muted = sprof.preferredMuted;
        sound_.setSettings(ss);
    }

    replay = std::make_unique<Replay>(window, cardTexture, FontManager::get());
    // the mode's state machine. Built in full mode only; headless tests drive it directly.
    trainer = std::make_unique<StrategyTrainer>();
    // its own AppMode state machine, built in full mode only; headless tests drive
    // Tournament directly (see test_tournament_mode.cpp)
    tournament = std::make_unique<Tournament>();
    // its own AppMode state machine, built in full mode only; headless tests drive it
    // directly (see test_stats_dashboard.cpp). Data is seeded on entry via startStatsSession().
    statsDashboard = std::make_unique<StatsDashboard>();
    // Betting core (Feature): pure-logic money-in math; built in both ctors like AchievementManager
    // can drive betting decisions through Game's delegators. No SFML dependency.
    betting_ = std::make_unique<BettingHandler>();
    auto profile = players[0].getProfile();
    // All three recorded histories, not just career: Daily and tournament shoes live in their own
    // vectors, so a browser that reads longHistory alone can never show them.
    replay->loadHistory(profile.getLongHistory(), profile.getDailyShoes(), profile.getTournamentShoes());
    // B2b: the ReplayFork store's shoe list is the SAME recorded history the Replay browses --
    // one read per entry, not one per frame (the B28 reasoning). The store itself is plain
    // members built in BOTH ctors (see the headless ctor below), because Game(true) builds no
    // replay and the headless tests must still reach the fork state.
    recordedShoesForForks_ = profile.getLongHistory();
    replayForkStudyLabel_ = "STUDY - reveals the dealer's hole card";
    replay->setStartingBankroll(players[0].getBankroll());
    // restore previously-unlocked achievements from the profile (additive: empty for new/legacy profiles).
    achievementManager_.loadUnlockedFrom(profile.unlockedAchievementIds);
    // B6b (IDEAS.md #7): the second evaluator loads from the SAME profile read, beside the
    // achievement manager and never through it. Additive like the achievements: a profile saved
    // before the challenge module existed loads with nothing met and no streak (rule 6).
    challengeManager_.loadMetIds(profile.challengesMetIds);
    challengeManager_.loadProgressFrom(profile.challengeProgress);
    Logger::info(startupControlsBanner());

}

// B11 -- startup "PLAYER CONTROLS" banner. Single source of truth shared by the production print site
// (Game::Game) and headless tests: B11 corrected its Left/Right labels so they match the InputHandler.cpp
// PlaceBets bindings (Left = auto Kelly bet, Right = confirm). Pure -- no SFML or mutable Game state -- so a
// Game(true) instance reads it directly. Not suffixed *ForTest() because Game::Game() calls it in production
// too; mirrors how calculateOptimalBet()/activeTrueCount() are plain public helpers.
std::string Game::startupControlsBanner() const
{
    static const std::string banner = R"(
=========================================================
                    ♠ BLACKJACK ♣
                     PLAYER CONTROLS
=========================================================

BETTING PHASE
-------------
  ↑  Up Arrow      Increase Bet
  ↓  Down Arrow    Decrease Bet
  <-  Left Arrow   Auto Kelly Bet
  ->            Confirm Bet

PLAYER TURN
-----------
  H                Hit
  S                Stand
  D                Double Down
      P                Split
      Y                Surrender

ROUND / GAME
------------
  R                Next Round (after round ends)
  R                Restart Game (when Game Over)

Close the window at any time to quit.

=========================================================
)";
    return banner;
}

std::string Game::trueCountStatusLabel() const
{
    // Under Hi-Lo the box shows a real true count (running count normalized by decks remaining); under Reko it shows the
    // running count, which is the betting count ("the true count is the running count" per the roadmap), so calling that "True
    // Count" reads as a broken negative on a fresh shoe. Label accordingly. Pure -- mirror of activeTrueCount(); HUD.cpp applies
    // it to the true-count box title via StatBox::setTitle().
    return (countingStyle == BasicStrategy::CountingStyle::REKO) ? std::string("Betting Count (Reko)") : std::string("True Count");
}

std::string Game::bettingControlsHint() const
{
    // Betting-phase control hint, the single source of truth for the line drawn in the play band during PlaceBets. One
    // consistent "<key> <action>" format (no "Left: optimal" vagueness) so it can't drift against startupControlsBanner(); every
    // key is a real PlaceBets binding (InputHandler.cpp). Pure -- shared with headless tests, no SFML or mutable state.
    // Betting-phase control hint, the single source of truth for the line drawn in the play band during PlaceBets. One
    // consistent "<key> <action>" format (no "Left: optimal" vagueness) so it can't drift against startupControlsBanner(); every
    // key is a real PlaceBets binding (InputHandler.cpp). Pure -- shared with headless tests, no SFML or mutable state.
    // ASCII-only, deliberately: this string goes straight into sf::Text, and (a) sf::String decodes std::string as ANSI
    // through std::locale, so a UTF-8 arrow decodes to three code points, and (b) the shipped UI font has no U+2191/U+2193
    // glyph at all (verified with fontTools against assets/fonts/noto/NotoSans-Regular.ttf). The arrows this replaces
    // rendered as tofu boxes on screen. Locked by the ASCII test in tests/test_presentation_layout.cpp.
    return "Up Increase Bet   Down Decrease Bet   Left Auto Kelly   Right Confirm";
}

std::string Game::sideBetControlsHint() const
{
    // Side-bet control hint, shown only when the human seat can place bets interactively (Game::canPlaceBets). Same single source
    // of truth + format as bettingControlsHint(); Z cycles the kind, X/V adjust the wager (InputHandler.cpp PlaceBets bindings).
    return "Z Switch Side-Bet Type   X Raise Wager   V Lower Wager";
}

void Game::run()
{
    sf::Clock clock;

    // U7 — if no name has ever been persisted, prompt for it before ever showing the main menu. One-time startup gate: a
    // committed name makes needsNameEntry()==false and we fall straight through to MainMenu. Real mode only; headless tests
    // set the AppMode directly.
    if (needsNameEntry())
        appMode = AppMode::NameEntry;
    else if (startupShoeCode_)
    {
        // The --load-shoe-code seam: start the guest shoe straight away. Consumed exactly once, so a
        // shoe is never re-loaded on a later frame, and it lands AFTER the name gate because the guest
        // table's seat 0 adopts the persisted name.
        const shoeimport::Setup setup = *startupShoeCode_;
        startupShoeCode_.reset();
        startImportedShoe(setup);
    }

    while (window.isOpen())
    {
        deltaTime = clock.restart().asSeconds();
        inputHandler.processEvents();
        update(deltaTime);
        renderer.draw(*this);
    }
}

// B7 — persist-on-exit choke point. Stamps shoe-record bookkeeping into career stats, the current table settings and the
// unlocked-achievement ids onto the profile exactly once, then saves. Deliberately identical to what the pause-menu
// Quit-to-Menu path did before B7; centralising it here means no exit route (Escape from trainer/tournament/rules/etc.,
// replay history) can silently drop a session's bankroll / record / settings -- the defect observed was that window-close
// saved while an Escape quit did not. Pure Game state, so headless-testable: no SFML window is required. Guards against an
// empty seat vector (no game started yet), which QuitToMenu/Event::Closed assumed away and persistOnExit cannot assume.
void Game::persistOnExit()
{
    if (players.empty())
        return;

    // Stamp the current table settings first: this is the last save on the way out -- the player count / speed / counting
    // style survive to the next launch.
    rememberTableSettings();

    // The shoe record + unlocked-achievement stamp + write, all in the one boundary choke point.
    bookShoeProgress(true);
}

// The ONE write path for the human seat's career progress. Both gates live here, so no save site can
// miss one: the seat's own persistable flag (NPCs, the Daily seat, the tournament seat -- B1) and the
// session-level predicate (drills, the sim, a fork, the tutorial -- §B.3). A session that opts out
// leaves the file untouched, byte for byte.
void Game::saveProgress()
{
    if (!persistsProgress_ || players.empty())
        return;
    players[0].saveProfile();
}

// The ONE shoe-boundary booking path. Every boundary (exit, pause Restart / Quit-to-Menu, the mid-shoe
// reshuffle, the end of a shoe) appends the finished shoe and writes through here, so the history path
// is gated in one place too -- gating only the write would leave the rounds in the seat's in-memory
// profile for the NEXT ordinary save to write.
void Game::bookShoeProgress(bool stampUnlockedAchievements)
{
    if (!persistsProgress_ || players.empty())
        return;

    PlayerProfile profile = players[0].getProfile();
    profile.addShoeRecord(currentShoeRecord);

    // B6b (IDEAS.md #7, B6 hard rules 6/7): resolve the booked shoe against the armed challenge HERE
    // -- the ONE booking path is the only place that can still read the finished record -- and hold
    // the verdict until the boundary reset surfaces it. The streak itself moves inside onShoeBooked,
    // which is the single place allowed to move it; a continuation returns NotShoe and moves nothing.
    challengePendingId_ = challengeManager_.active();
    pendingShoeVerdict_ = challengeManager_.onShoeBooked(currentShoeRecord);

    // stamp the current unlocked-achievement ids onto the profile too
    if (stampUnlockedAchievements)
        achievementManager_.persistUnlockedTo(profile.unlockedAchievementIds);

    // B6b (IDEAS.md #7): the challenge's durable state rides the SAME one booking path -- the met
    // set and the current/best streak are stamped here so a streak survives a save/reload mid-run
    // (the profile is the only thing that does). No schema change: B6a already serializes both
    // fields (rule 6, additive). Gated by the same predicate as everything else above, so a drill,
    // a sim, a fork or a tutorial writes nothing at all.
    challengeManager_.persistProgressTo(profile.challengeProgress);
    // The met set is read through the manager's own `met(id)` over the table's ids -- the ids are
    // append-only and stable (ChallengeDef::id), so a player's met set cannot be renumbered.
    profile.challengesMetIds.clear();
    for (const auto& def : Challenge::table())
        if (challengeManager_.met(def.id))
            profile.challengesMetIds.push_back(def.id);

    players[0].updateProfile(profile);
    players[0].saveProfile();
}

// /4/9 + table-settings persistence: the session entry points and profile-driven table settings moved into the
// composed SessionLifecycle helper (Follow-up #8). Game keeps one thin delegator per method below; all mutable state stays in
// Game, so every entry point behaves byte-for-byte identically to before the split. Test accessors are retained unchanged.
float Game::trainerElapsedSecondsForTest() const { return trainer->elapsedSecondsForTest(); }

int Game::statsPerRoundCountForTest() const
{
    // nullptr-guarded: headless construction never builds the dashboard
    return statsDashboard ? static_cast<int>(statsDashboard->computed().perRoundProfit.size()) : 0;
}

void Game::startTrainerSession(int deckCount, int secondsPerSession)
{
    sessionLifecycle_.startTrainerSession(deckCount, secondsPerSession);
}

// D5c: the name of a game speed, for the refusal line the screen, the layout dump and the tests
// share. File-local on the same grounds as every other screen-local helper: the enum has no
// operator<<, and this is the ONLY naming site -- the banner, the dump and the tests read the
// armed line through tournamentSpeedRefusalLineForTest(), they never rebuild it. ASCII only (U13).
static const char* speedName(GameSpeed speed)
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

void Game::startTournamentSession(const Tournament::TournamentConfig& config)
{
    // D5c: the speed boundary is an ENTRY property. Snapshot the player's request before the
    // session is built, so the exit route can restore it exactly; then refuse the three
    // continuous-autoplay tiers by clamping the RUN to a playable tier and arming the line the
    // banner shows. D5b's tournament-owned speed is not in the tree, so the clamp is
    // GameSpeed::Normal -- the playable tier the shipped stage cases already play at.
    gameSpeedAtTournamentEntry_ = gameSpeed;
    tournamentSpeedSnapshot_ = true;
    sessionLifecycle_.startTournamentSession(config);
    // The refusal is evaluated once the session is LIVE: the named predicate declared beside
    // canAdvanceTournamentStage() is scoped to a live tournament, and SessionLifecycle sets
    // tournamentActive_ as the last thing its own startTournamentSession does (src/SessionLifecycle.cpp:88).
    // The session's build never reads gameSpeed, so clamping here is still an entry property:
    // no round has been dealt at the refused tier.
    if (!tournamentAllowsAutoPlay(gameSpeed))
    {
        const GameSpeed refused = gameSpeed;
        gameSpeed = GameSpeed::Normal;
        tournamentSpeedRefusal_ = std::string(speedName(refused)) + " is refused in a tournament - speed is Normal";
    }
}

void Game::startStatsSession()
{
    sessionLifecycle_.startStatsSession();
}

// ---- Daily Challenge -------------------------------------------------------
void Game::startDailySession(const std::string& dateKey, bool practice)
{
    sessionLifecycle_.startDailySession(dateKey, practice);
}

void Game::commitDailyResult(const Daily::DailyResult& result, const ShoeRecord& shoe)
{
    sessionLifecycle_.commitDailyResult(result, shoe);
}

bool Game::dailyActive() const { return dailyActive_; }
bool Game::dailyComplete() const { return dailyComplete_; }
bool Game::dailyPractice() const { return dailyPractice_; }
const std::string& Game::dailyDateKey() const { return dailyDateKey_; }
int Game::dailyNet() const { return dailyNet_; }

// The Daily shoe boundary: book the run and STOP. Ordinary play opens a new shoe at this point; the
// Daily must not, because one shoe per day is the feature. The result and the shoe record are written
// to the career file by commitDailyResult, which is the Daily's only durable write; the router sends
// the record to the Daily history, so it never touches career stats.
void Game::finishDailyShoe(const ShoeRecord& finishedShoe)
{
    dailyNet_ = players.empty() ? 0 : players[0].getBankroll() - Daily::kStartingBankroll;

    Daily::DailyResult result;
    result.dateKey = dailyDateKey_;
    result.net = dailyNet_;
    result.isContinuation = finishedShoe.isContinuation;
    result.practice = dailyPractice_;

    commitDailyResult(result, finishedShoe);

    // Sync the seat from the career file. The seat's in-memory profile was loaded BEFORE this booking,
    // and the main-menu row reads the streak off the seat -- without this the menu shows the streak
    // from before the run, which is exactly B23's shape (a consumer reading a value nothing syncs).
    // Replacing the whole profile is right here, not merely tolerable: the seat is ephemeral, and the
    // stats/history it accumulated during the Daily are precisely what must be discarded.
    if (!players.empty())
        players[0].updateProfile(PlayerProfile::load(Player::savePath()));

    dailyComplete_ = true;
    // One shoe per day, and the run ends ON THE SUMMARY. The player who finishes the shoe sees what
    // they did, with the copy button, rather than sitting on the felt with a banner and no door.
    // The booking is the ONLY thing that changes this screen's data while it is up, so it is also the
    // point where the caches are rebuilt (B28) -- the summary shows the run just booked, and the
    // past-dailies list gains its row.
    rebuildDailySummaryCache();
    dailyHistoryCacheValid_ = false;
    appMode = AppMode::DailySummary;
    Logger::info() << "Daily " << dailyDateKey_ << " complete: net " << dailyNet_
                   << (finishedShoe.isContinuation ? " (continued shoe)" : "") << ". No further shoe.";
}

void Game::openDailySummary()
{
    Logger::info() << "Opening the Daily summary" << (dailyDateKey_.empty() ? "" : " for " + dailyDateKey_) << ".";
    rebuildDailySummaryCache();
    appMode = AppMode::DailySummary;
}

void Game::openDailyHistory()
{
    Logger::info() << "Opening the list of past Daily challenges.";
    dailyHistorySelection_ = 0;
    dailyHistoryScroll_ = 0;
    rebuildDailyHistoryCache();
    appMode = AppMode::DailyHistory;
}

// ---------------------------------------------------------------------------
// B2b — AppMode::ReplayFork: the Decision Fork study lens (IDEAS.md #1).
//
// The mode owns its state machine, its tick path and its input path; it owns NO persistence
// logic. The gate is the shared persistsProgress() predicate, and the fork's own Game is
// built with setPersistsProgress(false) by DecisionFork (B2a) -- so the byte-identical test
// (tests/test_replay_fork_mode.cpp) is the proof, not an `if` here.
//
// The store is plain members on Game, NOT a member behind `replay`: Game(true) builds no
// replay, and the headless tests that drive this mode must reach the fork state.
// ---------------------------------------------------------------------------

// The headless seam: the shoe list the store indexes. In the app this is the seat's recorded
// history (read once in the full ctor, exactly like Replay's loadHistory); a test injects its
// fixture shoes here so the fork's (shoeIndex, roundIndex, handIndex) key is fully specified.
void Game::setRecordedShoesForTest(const std::vector<ShoeRecord>& shoes)
{
    recordedShoesForForks_ = shoes;
}

// Enter the mode at one decision point. Refuse FIRST and return WITHOUT touching appMode --
// a refused fork must not half-enter (the cap test asserts the mode is unchanged). The order
// is the order the rules are stated: rule 8 (the Daily is a solved puzzle to anyone who knows
// the seed), rule 2 (a seed describes a FRESH shoe only), then the decision-point check, then
// the cap. The cap REFUSES rather than evicts: eviction would silently delete a fork the
// player is staring at, and a store that drops entries makes the cap unprovable.
void Game::enterReplayFork(int shoeIndex, int roundIndex, int handIndex, char action)
{
    replayForkRefusal_.clear();

    if (shoeIndex < 0 || static_cast<std::size_t>(shoeIndex) >= recordedShoesForForks_.size())
    {
        replayForkRefusal_ = "no-such-shoe";
        return;
    }
    const ShoeRecord& shoe = recordedShoesForForks_[static_cast<std::size_t>(shoeIndex)];

    if (shoe.mode == ShoeMode::DailyChallenge)
    {
        replayForkRefusal_ = fork::refusalName(fork::Refusal::DailyMode);
        return;
    }
    if (shoe.isContinuation)
    {
        replayForkRefusal_ = fork::refusalName(fork::Refusal::ContinuationShoe);
        return;
    }

    // A fork point is a decision the HUMAN actually faced. forkMarkers() is the module's own
    // list, so the mode and the module cannot disagree about what a decision point is.
    const std::vector<fork::ForkMarker> markers = fork::forkMarkers(shoe);
    const bool isMarker =
        std::any_of(markers.begin(), markers.end(), [&](const fork::ForkMarker& m) {
            return m.roundIndex == roundIndex && m.handIndex == handIndex &&
                   (m.insurance ? action == '\0' : m.action == action);
        });
    if (!isMarker)
    {
        replayForkRefusal_ = fork::refusalName(fork::Refusal::NotADecisionPoint);
        return;
    }

    // The cap is per shoe and named: the 9th concurrent fork on one shoe is refused, never
    // evicted, and the mode is left exactly as it was.
    if (replayForkCountForTest(shoeIndex) >= kMaxForksPerShoe)
    {
        replayForkRefusal_ = kForkCapRefusal;
        return;
    }

    // Only now build the fork. If the module still refuses (a cut card crossed), record that
    // name and do not enter the mode -- the refusal is the answer, and no entry is stored.
    auto decision = std::make_unique<fork::DecisionFork>(
        fork::DecisionFork(shoe, roundIndex, handIndex, action, gameRules_));
    if (!decision->ok())
    {
        replayForkRefusal_ = fork::refusalName(decision->refusal());
        return;
    }

    replayForks_.push_back(ReplayForkEntry{shoeIndex, roundIndex, handIndex, action, std::move(decision)});
    replayForkTicks_ = 0;
    appMode = AppMode::ReplayFork;
}

// Leave the mode. Back to ReplayPlaying -- never the main menu, and never returnToMainMenu
// (that path persists). exitReplayFork() writes nothing.
void Game::exitReplayFork()
{
    replayForks_.clear();
    replayForkTicks_ = 0;
    replayForkRefusal_.clear();
    appMode = AppMode::ReplayPlaying;
}

// Resolve the branch the player chose for the ONE fork on screen. Called only from the
// mode's own input path (InputHandler is a friend of Game), so one choosing event
// resolves exactly one branch: the entry is replaced, never added to, and the live
// round is never touched. A choice that the module refuses leaves the stored fork
// unchanged and records the refusal name -- the strip still shows a real comparison.
void Game::selectReplayForkBranch(char action)
{
    if (appMode != AppMode::ReplayFork || replayForks_.empty())
        return;

    ReplayForkEntry& entry = replayForks_.back();
    if (entry.action == action)
        return; // the branch already chosen: one event, one resolution, no second fork

    const ShoeRecord& shoe = recordedShoesForForks_[static_cast<std::size_t>(entry.shoeIndex)];
    auto decision = std::make_unique<fork::DecisionFork>(
        fork::DecisionFork(shoe, entry.roundIndex, entry.handIndex, action, gameRules_));
    if (!decision->ok())
    {
        replayForkRefusal_ = fork::refusalName(decision->refusal());
        return;
    }

    entry.action = action;
    entry.decision = std::move(decision);
    replayForkRefusal_.clear();
}

// The mode's own readouts. replayForkTicksForTest() is what makes the routing test
// non-vacuous: an empty case body leaves it at zero.
const char* Game::replayForkRefusalForTest() const
{
    return replayForkRefusal_.c_str();
}

bool Game::replayForkActiveForTest() const
{
    return appMode == AppMode::ReplayFork && !replayForks_.empty();
}

std::size_t Game::replayForkCountForTest(int shoeIndex) const
{
    if (shoeIndex < 0)
        return 0;
    std::size_t count = 0;
    for (const ReplayForkEntry& entry : replayForks_)
        if (entry.shoeIndex == shoeIndex)
            ++count;
    return count;
}

std::size_t Game::replayForkTicksForTest() const
{
    return replayForkTicks_;
}

const std::string& Game::replayForkStudyLabelForTest() const
{
    return replayForkStudyLabel_;
}

// ---------------------------------------------------------------------------
// B4c — AppMode::Simulation: the Simulation Lab (IDEAS.md #2, the strategic bet).
//
// A9 #5 is answered MODE, not dashboard panel: a thing with its own state machine owns a
// mode, and the Lab has one (setup, run, progress, results). So the mode owns its state
// machine, its tick path and its input path; it owns NO persistence logic. The gate is the
// shared persistsProgress() predicate (rule 5), set false BEFORE anything runs — the
// autosave cadence (AUTO_SAVE_EVERY_HANDS = 5) is not a substitute, and a per-path
// conditional is the wrong shape. The byte-identical test is the proof, not an `if` here.
//
// B4b is NOT in this tree (no Simulator.hpp / SimResult), so the run is filled by
// simlab::demoSummary — pure, deterministic, seeded through Deck::create +
// Deck::shuffleWithSeed (rule 3: no second RNG, no parallel engine, no new game engine) —
// and the results header says DEMO on screen. The one seam left for B4b is
// simlab::fromResult; nothing else in the surface moves.
//
// The state is plain members on Game, NOT a unique_ptr behind `replay`: Game(true) builds
// no replay, and the headless tests that drive this mode must reach the Lab's state.
// Results are EPHEMERAL — no schema change, no `simulations` array (rule 6).
// ---------------------------------------------------------------------------

// The seed a setup implies. One function, so the menu row's entry and the setup screen's
// Return derive the SAME seed from the SAME configuration (rule 1/3: a shoe is its seed,
// and a seed means the same shoe on every machine). No OS RNG: the Lab's run is
// reproducible, which is the whole point of printing the seed with the result.
static unsigned long long simlabSeedFor(std::size_t hands, int decks, int bankroll,
                                        BetPolicyId policy)
{
    return 0xB4C00000ULL ^
           (static_cast<unsigned long long>(hands) * 1000003ULL +
            static_cast<unsigned long long>(decks) * 8191ULL +
            static_cast<unsigned long long>(bankroll) +
            static_cast<unsigned long long>(static_cast<int>(policy)));
}

// D2a — the ONE mint. simlabSeedFor above stays the ONE BASE (it is unchanged: a
// setup still implies one base seed), and this is the only thing that turns a base
// into the seed of a particular run: base + the run's index in the series. Index 0
// is the first run of a series, so the first run of a session keeps the base seed
// exactly as it was before. A counter, not a draw (DECISIONS_07.md D2a-2 = a+c):
// run #3 of a setup is always the same shoe, so a series can be replayed and
// averaged — which is the difference between an experiment and a slot machine.
// Still no OS RNG and no second generator: the value feeds Deck::shuffleWithSeed.
static unsigned long long simlabNextSeedFor(unsigned long long baseSeed, std::size_t runIndex)
{
    return baseSeed + runIndex;
}

// D2a — the ONE run-begin helper. Every entry (the menu row, the setup screen's
// Return, the results screen's Enter) goes through the ONE session starter, which
// calls this: it mints the seed of the NEXT run of the series and then advances
// the counter, so the counter names the run that has just been minted. It also
// resets the run's own work — the same three fields every previous starter reset.
void Game::beginSimulationLabRun()
{
    const unsigned long long baseSeed =
        simlabSeedFor(simulationLabHands_, simulationLabDecks_, simulationLabBankroll_,
                      simulationLabPolicy_);
    simulationLabSeed_ = simlabNextSeedFor(baseSeed, simulationLabRunIndex_);
    ++simulationLabRunIndex_;
    simulationLabHandsDone_ = 0;
    simulationLabPolls_ = 0;
    simulationLabSummary_ = simlab::RunSummary{};
}

// D2a — the ONE run-complete helper. It fills the summary from the run's own data
// AND stamps the run number OF THE RESULT SHOWN (runIndex_ has already advanced
// past the run that just finished, so the result is the one before it). The seed
// line and the seed row print that index, so the screen never shows the next run.
void Game::completeSimulationLabRun()
{
    simulationLabSummary_ = simlab::demoSummary(
        simulationLabSeed_, simulationLabHands_, simulationLabPolicy_,
        simulationLabBankroll_, simulationLabDecks_);
    simulationLabSummary_.runIndex = simulationLabRunIndex_ - 1u;
    recordSimulationLabRunHistory();
}

// D2c — the ONE append site. The record is built from the summary the run already
// produced, so there is no second run and no second engine. The flag gates the
// history FILE only: the Lab's write gate stays false in both states, so this is
// never a write predicate and never a write inside the career profile.
void Game::recordSimulationLabRunHistory()
{
    if (!keepRunHistory_)
        return;

    simlab::history::RunRecord record;
    record.seed = simulationLabSummary_.seed;
    record.runIndex = simulationLabSummary_.runIndex;
    record.decks = simulationLabSummary_.decks;
    record.policy = betPolicyName(simulationLabSummary_.policy);
    record.hands = simulationLabSummary_.hands;
    record.shoes = simulationLabSummary_.shoes;
    record.bankroll = simulationLabSummary_.bankroll;
    record.net = simulationLabSummary_.net;
    record.peak = simulationLabSummary_.peak;
    record.maxDrawdown = simulationLabSummary_.maxDrawdown;
    record.ruinCount = simulationLabSummary_.ruinCount;
    record.realisedEdge = simulationLabSummary_.realisedEdge;
    record.riskOfRuin = simulationLabSummary_.riskOfRuin;
    record.demo = simulationLabSummary_.demo;

    simulationLabHistory_ =
        simlab::history::appendCapped(simulationLabHistory_, record, simlab::history::kHistoryCap);
    simlab::history::save(Player::labHistoryPath(), simulationLabHistory_);
}

// Enter the mode. Refuse FIRST and return WITHOUT touching appMode or the gate: a Daily is
// a solved puzzle to anyone who knows its seed (rule 8), so a Lab run beside one would
// answer a question the player is not free to ask. The refusal is recorded BY NAME so the
// screen can print why nothing happened.
void Game::startSimulationLabSession(std::size_t hands, int decks, BetPolicyId policy,
                                     int bankroll)
{
    simulationLabRefusal_.clear();

    if (dailyActive())
    {
        simulationLabRefusal_ = "daily-active";
        return;
    }
    // The session-kind rule (B25): every entry point clears the flags the others set, then
    // sets the one kind it owns. Then the gate: setPersistsProgress(false) BEFORE anything
    // runs, so the write path, the history path and the achievement path are all off for the
    // whole session.
    //
    // hands == 0 is the MENU row's entry: the mode opens its SETUP screen and the player
    // configures it. hands > 0 is a configured run (the setup screen's Return, or a test):
    // the mode opens Running. Both enter the mode and both set the gate.
    sessionLifecycle_.beginExclusiveSession();
    setPersistsProgress(false);

    // D2c — the retained log is read ONCE here, at Lab entry, and cached. A per-frame
    // reader of the file is a B28 defect on arrival; the screen reads this cache. The
    // read is not a write: the gate above stays false and stays the only predicate
    // that allows one.
    simulationLabHistory_ = simlab::history::load(Player::labHistoryPath());

    // The setup. The seed is DERIVED from the setup, so the same configuration reproduces
    // the same run (rule 1/3: a shoe is its seed, and a seed means the same shoe on every
    // machine) — and it is printed WITH the result so a run can be re-run or argued about.
    simulationLabHands_ = hands;
    simulationLabDecks_ = decks > 0 ? decks : Constants::NUM_DECKS;
    simulationLabBankroll_ = bankroll > 0 ? bankroll : GameConfig::STARTING_BANKROLL;
    simulationLabPolicy_ = policy;
    simulationLabRow_ = 0;
    // D2a — the seed of a run is the setup's base seed PLUS the run's index in the
    // series, and the ONE run-begin helper does that. hands > 0 is a configured run
    // (the setup screen's Return, the results screen's Enter, or a test): it begins
    // the next run of the series. hands == 0 is the MENU row's entry: it opens the
    // SETUP screen and starts a NEW series, so the counter is reset here — the only
    // other reset is exitSimulationLabSession(), leaving the mode.
    if (hands > 0)
    {
        beginSimulationLabRun();
    }
    else
    {
        simulationLabRunIndex_ = 0;
        simulationLabHandsDone_ = 0;
        simulationLabPolls_ = 0;
        simulationLabSummary_ = simlab::RunSummary{};
    }
    simulationLabPhase_ = hands > 0 ? simlab::Phase::Running : simlab::Phase::Setup;
    appMode = AppMode::Simulation;

    Logger::info() << "Entering the Simulation Lab: " << hands << " hands, "
                   << simulationLabDecks_ << " decks, policy "
                   << betPolicyName(simulationLabPolicy_) << ".";
}

// The setup screen's Return: turn the configured setup into a run. Refuses by name if
// nothing was configured — a run that runs nothing answers nothing.
void Game::confirmSimulationLabSetup()
{
    if (simulationLabPhase_ != simlab::Phase::Setup)
        return;   // already running, or already showing results: nothing to confirm
    if (simulationLabHands_ == 0)
    {
        simulationLabRefusal_ = "no-hands";
        return;
    }
    beginSimulationLabRun();
    simulationLabPhase_ = simlab::Phase::Running;
    Logger::info() << "Starting the Simulation Lab run: " << simulationLabHands_
                   << " hands, policy " << betPolicyName(simulationLabPolicy_) << ".";
}

// The progress poll, called from update()'s AppMode::Simulation case. It advances ONLY the
// Lab's own progress: the run is stepped forward in bounded chunks so the app stays
// responsive while the screen shows a moving progress bar, and it never touches the live
// round. The poll counter is the mode's own clock — an empty case body leaves it at zero,
// which is what makes the routing test non-vacuous.
void Game::advanceSimulationLab(float deltaTime)
{
    static_cast<void>(deltaTime); // the run is work-driven, not time-driven: a run of N
                                  // hands is N hands at any frame rate, so the progress bar
                                  // measures work, not wall clock.
    ++simulationLabPolls_;

    if (simulationLabPhase_ != simlab::Phase::Running)
        return;

    // A bounded chunk per poll: the app stays responsive because each frame does a fixed
    // amount of work. (The PARALLEL version — one run per thread — is deliberately not
    // built here; that is the next milestone, not this screen.)
    const std::size_t chunk = std::max<std::size_t>(1u, simulationLabHands_ / 60u);
    simulationLabHandsDone_ = std::min(simulationLabHands_, simulationLabHandsDone_ + chunk);

    if (simulationLabHandsDone_ >= simulationLabHands_)
    {
        // The run is complete: fill the summary from the run's own data and move to Results.
        completeSimulationLabRun();
        simulationLabPhase_ = simlab::Phase::Results;
    }
}

// Complete the run on demand — the headless seam. The app reaches Results through
// advanceSimulationLab(); a test that wants the numbers without driving the poll calls this.
// It writes nothing: the gate is already false, and results are ephemeral.
void Game::finishSimulationLabSession()
{
    if (simulationLabRefusal_ == "daily-active" || simulationLabHands_ == 0)
        return;
    completeSimulationLabRun();
    simulationLabHandsDone_ = simulationLabHands_;
    simulationLabPhase_ = simlab::Phase::Results;
}

// Leave the mode: back to the main menu, clearing the Lab's state. It writes nothing —
// results are EPHEMERAL, so there is no `simulations` array and no profile field to
// update. Restoring the gate is the whole point of the reversible-gate test: the NEXT
// ordinary session must write again.
void Game::exitSimulationLabSession()
{
    simulationLabPhase_ = simlab::Phase::Setup;
    simulationLabHands_ = 0;
    simulationLabHandsDone_ = 0;
    simulationLabDecks_ = 0;
    simulationLabBankroll_ = 0;
    simulationLabPolicy_ = BetPolicyId::Flat;
    simulationLabSeed_ = 0;
    simulationLabSummary_ = simlab::RunSummary{};
    simulationLabPolls_ = 0;
    simulationLabRunIndex_ = 0;
    simulationLabRefusal_.clear();
    // D2c — leaving the Lab drops the cached log; the NEXT entry reads the file once.
    // It writes nothing: the run's summary was already appended at the ONE run-complete
    // helper, and results stay ephemeral in the profile.
    simulationLabHistory_.clear();
    setPersistsProgress(true);
    appMode = AppMode::MainMenu;
}

// D2c — the history screen's two transitions. The mode owns them (the mode owns its
// state machine), so InputHandler only asks for one. Neither writes: the log was
// already appended at the ONE run-complete helper, and the gate stays false.
void Game::openSimulationLabHistory()
{
    if (simulationLabPhase_ != simlab::Phase::Results)
        return;
    simulationLabPhase_ = simlab::Phase::History;
}

void Game::returnSimulationLabToResults()
{
    if (simulationLabPhase_ != simlab::Phase::History)
        return;
    simulationLabPhase_ = simlab::Phase::Results;
}

// The mode's own readouts (the *ForTest() convention). simulationLabPollsForTest() is what
// makes the routing test non-vacuous: an empty case body leaves it at zero.
simlab::Phase Game::simulationLabPhaseForTest() const
{
    return simulationLabPhase_;
}

const char* Game::simulationLabRefusalForTest() const
{
    return simulationLabRefusal_.c_str();
}

std::size_t Game::simulationLabPollsForTest() const
{
    return simulationLabPolls_;
}

// The setup-row selection: shared by keyboard and click so both agree, exactly like
// menuSelection does for the main menu.
int Game::simulationLabRowForTest() const
{
    return simulationLabRow_;
}

void Game::setSimulationLabRowForTest(int row)
{
    const int n = static_cast<int>(simlab::setupRows().size());
    if (row < 0 || row >= n)
        return;
    simulationLabRow_ = row;
}

// The setup values the player edits. Guarded to the Setup phase: a run in flight has its
// configuration, and editing it mid-run would change the question the run answers.
void Game::setSimulationLabHandsForTest(std::size_t hands)
{
    if (simulationLabPhase_ != simlab::Phase::Setup)
        return;
    simulationLabHands_ = hands;
}

void Game::setSimulationLabPolicyForTest(BetPolicyId policy)
{
    if (simulationLabPhase_ != simlab::Phase::Setup)
        return;
    simulationLabPolicy_ = policy;
}

void Game::setSimulationLabBankrollForTest(int bankroll)
{
    if (simulationLabPhase_ != simlab::Phase::Setup)
        return;
    simulationLabBankroll_ = bankroll > 0 ? bankroll : GameConfig::STARTING_BANKROLL;
}

std::size_t Game::simulationLabHandsForTest() const
{
    return simulationLabHands_;
}

int Game::simulationLabDecksForTest() const
{
    return simulationLabDecks_;
}

int Game::simulationLabBankrollForTest() const
{
    return simulationLabBankroll_;
}

BetPolicyId Game::simulationLabPolicyForTest() const
{
    return simulationLabPolicy_;
}

const simlab::RunSummary& Game::simulationLabSummaryForTest() const
{
    return simulationLabSummary_;
}

// D2a — the run-index readout, appended at the END of the Lab's *ForTest() block
// (the *ForTest() convention). It is what lets a headless test name WHICH run of a
// series a result belongs to, and what makes the series reproducible across a
// session reset: the counter, not a draw.
std::size_t Game::simulationLabRunIndexForTest() const
{
    return simulationLabRunIndex_;
}

// D2c — the history switch and the retained log (appended at the END of the Lab's
// *ForTest() block, after D2a's run index). The flag is the ONE flag the operator
// asked for; it gates the history file and nothing else, so neither write predicate
// is read, flipped or mirrored through here.
bool Game::keepRunHistory() const
{
    return keepRunHistory_;
}

void Game::setKeepRunHistoryForTest(bool value)
{
    keepRunHistory_ = value;
}

std::size_t Game::simulationLabHistoryCountForTest() const
{
    return simulationLabHistory_.size();
}

simlab::history::HistoryAggregate Game::simulationLabHistoryAggregateForTest() const
{
    return simlab::history::aggregateOf(simulationLabHistory_);
}

const std::vector<simlab::history::RunRecord>& Game::simulationLabHistoryForTest() const
{
    return simulationLabHistory_;
}

// B28: the profile read happens HERE, once per entry, not once per frame. The seat's profile is a
// by-value copy of a structure that carries up to Constants::Daily::MAX_HISTORY_SHOES shoes with their
// full round records -- measured at 4.0 ms per copy on a full Daily history (the hidden [.bench] test
// below reproduces it), and the screens asked for it twice a frame: the draw, and the hover hit-test
// sizing its bands.
void Game::rebuildDailySummaryCache()
{
    if (players.empty())
    {
        dailySummaryCache_ = Daily::summaryFor({}, 0, 0, dailyDateKey_, 0, 0);
        dailySummaryCacheValid_ = true;
        return;
    }

    // The profile on the seat is a by-value copy; after finishDailyShoe() it is the SYNCED one (the
    // booking re-loads it), and from the menu it is the persisted one. Either way the career file is
    // the source, which is the point: the Daily seat is ephemeral.
    const PlayerProfile profile = players[0].getProfile();

    std::string key = dailyDateKey_;
    if (key.empty() && !profile.dailyHistory.empty())
        key = profile.dailyHistory.front().dateKey; // entering from the menu: the newest run

    // Pair the run with its recorded shoe BY DATE. dailyHistory and dailyShoes are capped
    // independently, so index correspondence is not a pairing that survives a dropped entry.
    int hands = 0;
    int decks = 0;
    for (const ShoeRecord& shoe : profile.getDailyShoes())
    {
        if (shoe.dateKey == key)
        {
            hands = static_cast<int>(shoe.rounds.size());
            decks = shoe.shoeDecks;
            break;
        }
    }

    dailySummaryCache_ =
        Daily::summaryFor(profile.dailyHistory, profile.dailyStreak, profile.dailyBest, key, hands, decks);
    dailySummaryCacheValid_ = true;
}

void Game::rebuildDailyHistoryCache()
{
    if (players.empty())
    {
        dailyHistoryCache_.clear();
    }
    else
    {
        const PlayerProfile profile = players[0].getProfile();
        dailyHistoryCache_ = dailyhistory::rowsFor(profile.dailyHistory, profile.getDailyShoes());
    }
    dailyHistoryCacheValid_ = true;
}

Daily::SummaryData Game::dailySummaryData()
{
    if (!dailySummaryCacheValid_)
        rebuildDailySummaryCache();
    return dailySummaryCache_;
}

const std::vector<dailyhistory::Row>& Game::dailyHistoryRows()
{
    if (!dailyHistoryCacheValid_)
        rebuildDailyHistoryCache();
    return dailyHistoryCache_;
}

void Game::startNewGame()
{
    sessionLifecycle_.startNewGame();
    // B25's shape: a flag set on entry must be cleared by every other entry. A new game
    // must not leave a fork pointing at a shoe that no longer exists.
    replayForks_.clear();
    replayForkTicks_ = 0;
    replayForkRefusal_.clear();
}

void Game::startImportedShoe(const shoeimport::Setup& setup)
{
    sessionLifecycle_.startImportedSession(setup);
}

// The code for the shoe the player is standing in; "" when it cannot be encoded (a continuation shoe
// -- rule 2 --, a Daily -- rule 8 --, or a guest shoe, which is not a source).
std::string Game::currentShoeCode() const
{
    // The shoe's ORIGINAL card count comes from the record, not from deck.size(), which shrinks as
    // cards are dealt: a code describes the SHOE, not the state.
    // The starting stack is the app's standard one, deliberately NOT the seat's career bankroll --
    // the code is the shoe and the rules, the sender's money never leaves the machine, and the token
    // stays stable for a given shoe instead of changing every hand.
    return shoeimport::codeFor(deck, currentShoeRecord.shoeCardCount, currentShoeRecord.mode, gameRules_,
                               playerCount, static_cast<int>(countingStyle), GameConfig::STARTING_BANKROLL,
                               currentShoeRecord.isContinuation);
}

void Game::shoeCodeEntryAppendChar(char c)
{
    // Hard clamp, same shape as nameEntryAppendChar: the buffer can never exceed
    // Constants::MAX_SHOE_CODE_INPUT. The clamp is above the 26-character token on purpose, so a
    // pasted code that arrives with spaces and newlines still decodes (shoecode::normalize strips them).
    if (shoeCodeEntryText_.size() < Constants::MAX_SHOE_CODE_INPUT)
        shoeCodeEntryText_.push_back(c);
}

void Game::shoeCodeEntryBackspace()
{
    if (!shoeCodeEntryText_.empty())
        shoeCodeEntryText_.pop_back();
}

void Game::shoeCodeEntryClear()
{
    shoeCodeEntryText_.clear();
    shoeCodeEntryStatus_.clear();
}

const std::string& Game::shoeCodeEntryText() const
{
    return shoeCodeEntryText_;
}

void Game::setShoeCodeEntryStatus(const std::string& status)
{
    shoeCodeEntryStatus_ = status;
}

const std::string& Game::shoeCodeEntryStatus() const
{
    return shoeCodeEntryStatus_;
}

void Game::nameEntryAppendChar(char c)
{
    // Hard clamp: ignore characters past the max so m_nameBuffer_ can never exceed Constants::MAX_PLAYER_NAME_LENGTH.
    if (m_nameBuffer_.size() < Constants::MAX_PLAYER_NAME_LENGTH)
        m_nameBuffer_.push_back(c);
}

void Game::nameEntryBackspace()
{
    if (!m_nameBuffer_.empty())
        m_nameBuffer_.pop_back();
}

const std::string& Game::nameEntryText() const
{
    return m_nameBuffer_;
}

bool Game::needsNameEntry()
{
    // A name has never been persisted (fresh/legacy profile) -> prompt before the main menu. Guard against an empty seat
    // vector so a bare headless Game can't crash; real startup always has at least seat 0.
    return !players.empty() && players[0].getProfile().getName().empty();
}

void Game::commitPlayerName(const std::string& name)
{
    if (players.empty())
        return;
    // Update the live display and the persisted profile, then write to disk so it round-trips across sessions. The human
    // seat persists by default, so this is a real save; an ephemeral seat would no-op via saveProfile(). Fixes U7: nothing
    // previously ever set profile.name.
    players[0].setName(name);
    PlayerProfile profile = players[0].getProfile();
    profile.setName(name);
    players[0].updateProfile(profile);
    saveProgress();
}

void Game::applySavedTableSettings()
{
    sessionLifecycle_.applySavedTableSettings();
}

void Game::rememberTableSettings()
{
    sessionLifecycle_.rememberTableSettings();
}

// U12 session view: switch the side-panel charts between per-shoe and per-session accumulation. The choice persists for
// the whole play window until cycled again; neither view is persisted to the profile.
void Game::cycleGraphView()
{
    hudState.graphView = (hudState.graphView == HUDState::GraphViewMode::Session)
        ? HUDState::GraphViewMode::Shoe
        : HUDState::GraphViewMode::Session;
    // U12 part 1: the global 'G' view switch also applies this whole-window scope to every side-panel graph at once. The
    // graphs are still individually refinable with a click, and pressing 'G' again re-applies the window's view.
    hud.setAllGraphScope(hudState.graphView == HUDState::GraphViewMode::Session);
}

void Game::resetShoeAnalytics()
{
    // The single shoe-boundary reset. Bumping shoeGeneration is the HUD's recalibration signal (HUDState::
    // currentShoeId); zeroing shoe_ is what actually puts the readouts back at baseline: the two graph series, the
    // std-dev accumulators, the hand-to-hand and round-to-round streaks, the strategy counts and the bet
    // distribution all restart here. That is the whole point of the per-shoe struct: every stat box except
    // Bankroll reports THIS shoe, so nothing drifts upward across shoes or leaks in from previous sessions.
    shoeGeneration++;
    shoe_ = ShoeAnalytics{};

    // Re-seed BOTH counting systems, not just the active one. `backgroundRunningCount` is what the other style
    // swaps in when the player clicks the Count box
    // True Count boxes jump to stale numbers the first time the style was toggled after a reshuffle.
    // Reko is unbalanced and compensated by starting the count at its per-deck offset (per the roadmap table);
    // Hi-Lo starts flat. rekoStartingOffset maps the active deck count to -1/-5/-12/-20/-27 for 1/2/4/6/8 decks.
    const int rekoSeed = BasicStrategy::rekoStartingOffset(gameRules_.numDecks);
    const bool rekoActive = (countingStyle == BasicStrategy::CountingStyle::REKO);
    runningCount = rekoActive ? rekoSeed : 0;
    backgroundRunningCount = rekoActive ? 0 : rekoSeed;
    trueCount = 0.f;

    shoeCumulativeWinLoss = 0;
    gameState = GameState::Started;

    // a new shoe begins: resolve the finished shoe's end-of-shoe achievements (Deviation Free / Comeback King /
    // Perfect Shoe / Kelly Master) via onNewShoe(). Gated with the rest of the achievement path (§B.3): a
    // non-persisting session resolves no shoe-end unlock.
    if (persistsProgress_)
        achievementFeeder_.surfaceNewlyUnlocked(achievementManager_.onNewShoe());

    // B6b (IDEAS.md #7, B6 hard rules 6/7): the challenge's streak moves in this ONE place, beside
    // the achievement boundary it shares. `pendingShoeVerdict_` is the verdict of the shoe that was
    // just BOOKED (bookShoeProgress is the ONE booking path, and it is the only place that can read
    // a finished record -- by the time this reset runs, callers have already replaced currentShoeRecord
    // with the fresh shoe). Surfacing it here is what keeps the near-miss numbers honest: they come
    // from the record, so they survive the resetPerShoe() that onShoeBooked() itself performs.
    // A continuation and an unarmed manager both come back NotShoe, so a tournament stage / a
    // mid-shoe reshuffle moves nothing -- the rule is not re-implemented here. A boundary that
    // booked nothing moves nothing either: the streak only moves when a shoe is booked (B6 hard
    // rule 7), and ChallengeManager::onShoeBooked owns the attempt reset that follows a booking.
    if (pendingShoeVerdict_.outcome != ShoeVerdict::Outcome::NotShoe)
    {
        const ChallengeDef* def = Challenge::find(challengePendingId_);
        if (def != nullptr)
            achievementFeeder_.surfaceShoeVerdict(pendingShoeVerdict_, *def);
        pendingShoeVerdict_ = ShoeVerdict{};
        challengePendingId_ = -1;
    }
}

void Game::startNewShoe()
{
    startNewShoeWith(std::nullopt);
}

// Shared body of startNewShoe() and startNewShoeWithSeedForTest(); the seed is the only thing that differs between
// them, so the production path (OS seed) and the deterministic test path cannot drift apart.
void Game::startNewShoeWith(std::optional<unsigned long long> seed)
{
    // A fresh, full shoe plus the shared analytics reset. Used by the R key at end of shoe and by auto-play's
    // auto-advance; the mid-shoe reshuffle (handleEmptyDeck) reuses resetShoeAnalytics() but keeps its partially
    // dealt cards, and startNewGame() resets a whole session rather than just a shoe.
    // B6b (IDEAS.md #7, B6 hard rule 5): the constraint reaches the TABLE, not just the record.
    // A challenge overlays a rule set on a COPY (B6a's rulesForShoe) and the seat plays under it.
    // `gameRules_` is also what rememberTableSettings() stamps into the profile at every save point,
    // so the overlay is applied to a live copy here and the player's OWN set is restored from the
    // capture taken at arm() -- the constraint never reaches the career's table settings, and the
    // deck is built from the OVERLAID rules, which is what makes a two-deck challenge deal two
    // decks. GameRules is not widened; the base lives on Game, not on a new rule field.
    if (challengeManager_.active() >= 0)
    {
        if (challengeBaseRulesValid_)
            gameRules_ = challengeBaseRules_; // rebuild the base, then overlay it -- never compound
        gameRules_ = challengeManager_.rulesForShoe(gameRules_);
    }

    deck.create(gameRules_.numDecks);
    if (seed)
        deck.shuffleWithSeed(*seed);
    else
        deck.shuffle();
    currentShoeRecord = {};
    currentShoeRecord.shoeDecks = deck.shoeDecks();
    currentShoeRecord.shuffleSeed = deck.shuffleSeed();
    currentShoeRecord.shoeCardCount = static_cast<int>(deck.size());
    // Stamped explicitly rather than left to the struct default: this is the shared shoe boundary for
    // ordinary play, and PlayerProfile::addShoeRecord() routes the record on this value into the
    // career history. A default that silently does the routing is a default that will one day mis-route.
    currentShoeRecord.mode = ShoeMode::Regular;

    // B6b (IDEAS.md #7, B6 hard rule 5): the shoe played under a constraint is TAGGED in its record.
    // The tag is what keeps the charts honest -- the shoe still feeds the career aggregates (A9 #8:
    // hiding it would make the career history a lie about what was played) but its result is not
    // comparable to ordinary play, so every surface that mixes them has to say so (the Progress tab
    // labels it; the Daily's streak never sees it, because a challenge never runs inside the Daily).
    currentShoeRecord.underConstraint = challengeManager_.active() >= 0;
    currentShoeRecord.constraintId = currentShoeRecord.underConstraint ? challengeManager_.active() : -1;

    resetShoeAnalytics();
}

// thin delegator over the composed AchievementFeeder helper
// (Follow-up #8 settlement/aftermath stage). Aggregates the human seat outcome into one HandEvent and feeds
// the achievement engine; all mutable state stays in Game.
void Game::recordHandAchievements(const RoundRecord& round)
{
    // §B.3 gate: a non-persisting session must not earn career achievements. The unlocked set is
    // stamped onto the profile at every write site, so an unlock here reaches disk even if this round
    // never appends a record. Gating the feed (not just the stamp) also keeps the manager's own
    // per-shoe counters clean, so the shoe-end resolve at the next boundary sees nothing from the drill.
    if (!persistsProgress_)
        return;
    achievementFeeder_.recordHandAchievements(round);
}

// B6b (IDEAS.md #7): the base rules are captured BEFORE the manager's state changes, so an arm
// that the manager refuses leaves no half-applied overlay behind.
bool Game::armChallenge(int id)
{
    if (dailyActive_)
        return false;
    if (!challengeManager_.arm(id))
        return false;
    challengeBaseRules_ = gameRules_;
    challengeBaseRulesValid_ = true;
    challengeScreenCursor = id; // the screen's cursor follows what was just armed
    return true;
}

void Game::disarmChallenge()
{
    challengeManager_.disarm();
    // Leaving a constrained shoe returns the table to the player's own rules -- the tag's other
    // half. Only a valid capture restores: an arm the manager refused never made one.
    if (challengeBaseRulesValid_)
    {
        gameRules_ = challengeBaseRules_;
        challengeBaseRulesValid_ = false;
    }
}

int Game::activeChallenge() const
{
    return challengeManager_.active();
}

void Game::setPlayerCount(int count)
{
    playerCount = std::max(1, std::min(6, count));
    Logger::debug() << "Player count set to " << playerCount;
}

void Game::loadAssets()
{
    Logger::debug("Current working directory: " + std::filesystem::current_path().string());

    if (!FontManager::load("assets/fonts/noto/NotoSans-Regular.ttf",
                           "assets/fonts/roboto/RobotoFlex-VariableFont.ttf"))
    {
        Logger::error("Failed to load font!");
        return;
    }

    hud.initialize(FontManager::get());

    if (!backgroundTexture.loadFromFile(
            "assets/images/felt.png"))
    {
        throw std::runtime_error(
            "Failed to load felt texture");
    }

    backgroundSprite = std::make_unique<sf::Sprite>(backgroundTexture);

    sf::Vector2u textureSize = backgroundTexture.getSize();
    sf::Vector2u windowSize = window.getSize();
    backgroundSprite->setScale(
        sf::Vector2f(
            static_cast<float>(windowSize.x) / textureSize.x,
            static_cast<float>(windowSize.y) / textureSize.y));

    if (!cardTexture.loadFromFile(
            "assets/images/cardsLarge_tilemap_packed.png"))
    {
        throw std::runtime_error(
            "Failed to load card texture");
    }
}

void Game::nextRound()
{
    Logger::info("New round");
    for (auto& p : players)
    {
        p.resetRound(initialBet);
    }
    dealer.clear();
    currentRoundRecord = {};
    handActions.clear();
    handActions.resize(players.size()); // one entry per player initially
    handDeviations_.clear();
    handDeviations_.resize(players.size());
    advisorFeedback = AdvisorFeedback::None;
    advisorAction = 0;
    roundState = RoundState::PlaceBets;
    activePlayerIndex = 0;
    // a fresh round starts with no deviations yet recorded for it.
    deviationsThisRound_ = 0;
}
// Events
void Game::setRulesKeyHeldForTest(bool left, bool right)
{
    m_rulesLeftHeld_ = left;
    m_rulesRightHeld_ = right;
    m_rulesKeyOverride_ = true;
}

void Game::resetRulesKeyOverrideForTest()
{
    m_rulesKeyOverride_ = false;
}

void Game::update(float deltaTime)
{
    // Each AppMode routes through its own case here instead of a wall of `if (appMode == ...)` guards (adding a mode is one new
    // case, not a new guard); non-Playing modes return before RoundEngine and Playing advances it. Enum-driven dispatch.
    switch (appMode)
    {
    case AppMode::MainMenu:
        return;
    case AppMode::NameEntry:
        return;   // static screen: no per-frame state advance. InputHandler edits m_nameBuffer_, GameRenderer draws it.
    case AppMode::ReplayPlaying:
    case AppMode::ReplayHistory:
        replay->update(deltaTime);
        return;
    // B2b: the fork study mode advances ONLY its own state and returns -- it must never
    // dereference `replay` (null under Game(true)) and must never reach RoundEngine, so
    // the live round cannot tick while a fork is on screen. The tick counter is the
    // mode's own clock; tests/test_replay_fork_mode.cpp reads it to prove the case body
    // is not empty.
    case AppMode::ReplayFork:
        ++replayForkTicks_;
        return;
    // B4c: the Simulation Lab advances ONLY its own progress and returns -- it must never
    // dereference `replay` (null under Game(true)) and must never reach RoundEngine, so
    // the live round cannot tick while a run is on screen. The poll counter is the
    // mode's own clock; tests/test_sim_lab_surface.cpp reads it to prove the case body
    // is not empty.
    case AppMode::Simulation:
        advanceSimulationLab(deltaTime);
        return;
    // / 9 / 4 advance their own state machine, then hand off to rendering (GameRenderer.draw).
    case AppMode::StrategyTrainer:
        trainer->update(deltaTime);
        return;
    case AppMode::StatsDashboard:
        statsDashboard->update(deltaTime);
        return;
    // rules-config panel: arrow keys move the highlight, Left/Right edits the selected rule via applyGameRuleEdit.
    case AppMode::GameRules:
    {
        const int rowCount = static_cast<int>(gameRuleRows().size());
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up))
        {
            if (gameRulesSelectedRow > 0) --gameRulesSelectedRow;
        }
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down))
        {
            if (gameRulesSelectedRow < rowCount - 1) ++gameRulesSelectedRow;
        }
        const bool rightHeld = m_rulesKeyOverride_ ? m_rulesRightHeld_ : sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right);
        const bool leftHeld = m_rulesKeyOverride_ ? m_rulesLeftHeld_ : sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left);
        // B6: edge-triggered so one tap is exactly one step -- applyGameRuleEdit fires only on a false->true press, never once
        // per frame while the key is held (the pre-fix `if (rightHeld || leftHeld)` re-edited every frame at uncapped fps).
        if (rightHeld && !rulesRightPrev_)
        {
            if (gameRulesSelectedRow >= 0 && gameRulesSelectedRow < rowCount)
                applyGameRuleEdit(gameRules_, gameRuleRows()[gameRulesSelectedRow].id, true);
        }
        if (leftHeld && !rulesLeftPrev_)
        {
            if (gameRulesSelectedRow >= 0 && gameRulesSelectedRow < rowCount)
                applyGameRuleEdit(gameRules_, gameRuleRows()[gameRulesSelectedRow].id, false);
        }
        rulesRightPrev_ = rightHeld;
        rulesLeftPrev_ = leftHeld;
        break;   // falls through to the Playing guard below (never reaches RoundEngine).
    }
    case AppMode::Playing:
    case AppMode::Tournament:
        break;   // both advance the turn/round state machine via RoundEngine (tournament reuses ordinary play end-to-end).
    }

    // Non-Playing modes return before RoundEngine here. Tournament is treated like Playing above so it plays exactly an
    // ordinary shoe under tournament rules; Paused / Achievements are driven elsewhere and only hold AppMode parity.
    if (appMode != AppMode::Playing && appMode != AppMode::Tournament)
        return;

    // Delegate the turn/round state machine to RoundEngine.
    RoundEngine engine;
    engine.tick(deltaTime, *this);
}

void Game::advanceTurnState(float deltaTime)
{
    // Advance one frame of the round/turn state machine without any AppMode guard, so tests drive PlayerTurn -> DealerTurn ->
    // Cleanup directly (no window or input). Instantiates RoundEngine locally exactly like update() under Playing — no game data
    // member is needed (keeps Game.hpp's shape unchanged); reveal pacing reads deltaTime per dealer turn.
    RoundEngine engine;
    engine.tick(deltaTime, *this);
}

// Shared HUD timer countdown used by update().
void Game::tickTimer(float& timerField, float deltaTime)
{
    if (timerField > 0.0f)
    {
        timerField -= deltaTime;
        if (timerField < 0.0f)
            timerField = 0.0f;
    }
}

// B6b (IDEAS.md #7, B6 hard rule 8): the ONE mirror from the toast queue to the legacy HUD pair.
// HUDState::pendingAchievementName + achievementToastTimer are the pre-fix single slot, and
// tests/test_achievements.cpp asserts that pair UNTOUCHED -- the compatibility contract, not a
// suggestion. The queue is the source of truth and those two fields are a view of its front: the
// visible text plus whatever is left of the front's lifetime. Clearing both when the queue is empty
// is what keeps a never-cleared banner impossible (the B2 contract).
//
void Game::syncToastToHud()
{
    const ToastQueueEntry* visible = toastQueue.front();
    if (visible == nullptr)
    {
        hudState.pendingAchievementName.clear();
        hudState.achievementToastTimer = 0.0f;
        return;
    }
    hudState.pendingAchievementName = visible->text;
    hudState.achievementToastTimer = visible->remainingSeconds;
}

void Game::updateHUDState()
{
    // Each readout is one self-contained concern; composition reads as an index of concerns
    // target any single concern (test_hud_layout.cpp locks the values through hudStateForTest()). No field changes.
    syncBettingAndSideBet();
    syncPlayerBankrolls();
    syncCounting();
    syncSoundState();
    syncBookAdvisor();
    syncShoeAnalytics();
}

// Betting + side bet: single data source for the HUD + betting-area renderer. Reads the live human hand;
// defaults stay "no side bet" when there is no seat or hand yet.
void Game::syncBettingAndSideBet()
{
    hudState.bankroll = players[0].getBankroll();

    hudState.currentBet = players[0].hands[0].getBet();

    if (!players.empty() && !players[0].hands.empty())
    {
        hudState.sideBetKind = players[0].hands[0].getSideBetKind();
        hudState.sideBetWager = players[0].hands[0].getSideBetWager();
        hudState.sideBetPayout = players[0].hands[0].getSideBetPayout();
        hudState.hasSideBet = (hudState.sideBetKind != SideBetKind::None);
    }
    else
    {
        hudState.sideBetKind = SideBetKind::None;
        hudState.sideBetWager = 0;
        hudState.sideBetPayout = 0;
        hudState.hasSideBet = false;
    }
}

// All player bankrolls, refreshed each frame so the readout follows betting changes.
void Game::syncPlayerBankrolls()
{
    // Populate all player bankrolls
    hudState.playerBankrolls.clear();
    for (auto& p : players)
    {
        hudState.playerBankrolls.push_back(p.getBankroll());
    }
}

// Counting readouts: running count, the active style's name, and its true count. Hi-Lo normalizes by decks remaining;
// Reko is unbalanced so "the true count is the running count" (per the roadmap), highlighted in yellow when active.
// Both counts stay tracked in the background for instant swap. Cards remaining comes off the live shoe.
void Game::syncCounting()
{
    hudState.runningCount = runningCount;
    hudState.countingStyleName = BasicStrategy::countingStyleName(countingStyle);

    if (countingStyle == BasicStrategy::CountingStyle::REKO)
        hudState.trueCount = static_cast<float>(runningCount);
    else
        hudState.trueCount = BasicStrategy::computeTrueCount(runningCount, static_cast<int>(deck.size()));
    hudState.trueCountHighlighted = (countingStyle == BasicStrategy::CountingStyle::REKO);
    // Keep the true-count box title in sync so it reflects the active system live (U5): Hi-Lo -> "True Count", Reko -> "Betting Count (Reko)".
    hudState.countingBoxLabel = trueCountStatusLabel();

    hudState.cardsRemaining = static_cast<int>(deck.size());
}

// surface the current sound + music state
void Game::syncSoundState()
{
    hudState.soundVolume = sound_.settings().soundVolume;
    hudState.musicVolume = sound_.settings().musicVolume;
    hudState.soundMuted = sound_.isMuted();
}

// Advisor + turn awareness: the dealer-turn flag (so the book can hide its action) plus the Book box feedback. The Book
// has three states: a green/red letter while a verdict is pending after a completed action; the live move only during
// the player's turn when an active hand exists; otherwise nothing. advisorFeedback carries the raw verdict.
void Game::syncBookAdvisor()
{
    // Turn awareness so the book advisor can hide its action during the dealer's turn.
    hudState.isDealerTurn = (roundState == RoundState::DealerTurn);

    if (advisorFeedback != AdvisorFeedback::None)
    {
        hudState.basicStrategyHint = std::string(1, advisorAction);
    }
    else if (!hudState.isDealerTurn && roundState == RoundState::PlayerTurn &&
             !players.empty() &&
             activePlayerIndex < static_cast<int>(players.size()) &&
             !players[static_cast<size_t>(activePlayerIndex)].hands.empty())
    {
        hudState.basicStrategyHint = std::string(1, giveBasicStrategyAdvice(activeHand(), dealer));
    }
    else
    {
        hudState.basicStrategyHint.clear();
    }
    hudState.advisorFeedback = advisorFeedback;
}

// Advanced Analytics: every readout comes from this shoe's trackers (shoe_)
// at each boundary: so Std Dev, Long Win, Long Loss, Edge %, Streak and Strategy % all restart with the shoe while the
// Bankroll box keeps running. Variance = E[x^2] - (E[x])^2 over per-hand net profits; std dev is its non-negative root.
void Game::syncShoeAnalytics()
{
    hudState.shoeAnalytics = &shoe_;
    hudState.longestWinningStreak = shoe_.longestWinningStreak;
    hudState.longestLosingStreak = shoe_.longestLosingStreak;
    if (shoe_.handProfitCount > 0)
    {
        double n = static_cast<double>(shoe_.handProfitCount);
        double mean = static_cast<double>(shoe_.handProfitSum) / n;
        double variance = static_cast<double>(shoe_.handProfitSumSq) / n - mean * mean;
        hudState.analyticsStdDev = (variance > 0.0) ? std::sqrt(variance) : 0.0;
    }
    else
    {
        hudState.analyticsStdDev = 0.0;
    }

    // Bottom-bar Streak box: the human's round-to-round streak, restarted with the shoe.
    hudState.streak = shoe_.roundStreak;
    hudState.streakIsWin = shoe_.roundStreakIsWin;

    // Feed the bankroll curve and edge-tracking series to the HUD charts. Both hold the CURRENT shoe only: and
    // the curve is the human seat's net profit alone, never the table's
    // moment a new shoe begins.
    hudState.bankrollSeries = shoe_.bankrollSeries;
    hudState.edgeSeries = shoe_.edgeSeries;
    // The Edge % box is the live figure: the same estimate the chart samples once per settled round, read from
    // the Hi-Lo count as it stands this instant. On a fresh shoe that is the baseline (about -0.50% for basic
    // strategy), not 0 - a new shoe is not an edge of nothing, it is the house's usual half percent.
    hudState.edgePercent = BasicStrategy::estimateEdgePercent(hiLoTrueCount());

    hudState.currentShoe = &currentShoeRecord;
    hudState.currentShoeId = shoeGeneration;
    // U12 session view: expose the live-session accumulator so HUD can render per-shoe or per-session. The active view
    // (hudState.graphView) persists across shoes for the whole play window until the user cycles it.
    hudState.sessionAnalytics = &session_;
}

// Test support: headless construction + deterministic deck injection.

Game::Game(bool headless)
    : window(),
      gameView(),
      inputHandler(*this),
      evaluator(*this),
      roundDealer_(*this),
      sessionLifecycle_(*this),
      achievementFeeder_(*this)
{
    // Headless mode (unit tests): no SFML window, no asset loading, no replay, no HUD. Only the pure
    // round/state machine is initialized
    if (!headless)
        return;

    npcActionTimer = 0.0f;
    npcActionDelay = 1.0f;
    runningCount = 0;
    backgroundRunningCount = 0;
    trueCount = 0.f;
    gameState = GameState::Started;
    roundState = RoundState::PlayerTurn;
    activePlayerIndex = 0;
    initialBet = 0;
    shoeCumulativeWinLoss = 0;
    sessionCumulativeWinLoss = 0;
    // Betting core (Feature): pure-logic money-in math, built in both ctors like AchievementManager (no SFML dependency)
    // so headless tests can drive betting decisions through Game's delegators.
    betting_ = std::make_unique<BettingHandler>();
    // B2b: the ReplayFork store is plain members (see include/Game.hpp), so nothing is built here
    // except the study label -- the label is pure text with no SFML dependency, and a headless
    // test asserts isSfmlSafeAscii on it, so it must be set in BOTH ctors, not only the full one.
    // The store's shoe list stays empty here: headless construction has no seat profile to read,
    // and setRecordedShoesForTest() is the seam that injects the shoes a test forks.
    replayForkStudyLabel_ = "STUDY - reveals the dealer's hole card";
}

// Replace the shoe with an exact card order
// natural DEAL order (first drawn first); Deck::draw() pops from the back
void Game::setDeck(const std::vector<Card>& cards)
{
    deck.setCards(std::vector<Card>(cards.rbegin(), cards.rend()));
}

const Hand& Game::testHand(size_t playerIndex, size_t handIndex) const
{
    return players[playerIndex].hands[handIndex];
}

// Set up a single in-memory player with a minimum bet and begin the round (deals the initial two cards
// plus the dealer up-card from the injected shoe). Leaves roundState at PlayerTurn when the dealer's
// up-card is not an ace, so split/hit/stand can be exercised end-to-end without SFML or disk profiles.
void Game::startTestRound()
{
    startTestRound(1);
}

// Same round setup, but seats up `seats - 1` extra in-memory NPC seats behind the human
// prove the readouts follow the human seat alone. Bets are still placed by confirmBet(), exactly as a human would.
void Game::startTestRound(int seats)
{
    // In-memory seats (NPC constructor: no disk read/write), so tests stay hermetic.
    players.clear();
    players.emplace_back(Constants::DEFAULT_PLAYER_NAME, GameConfig::STARTING_BANKROLL);

    for (int i = 0; i + 1 < seats; ++i)
    {
        const auto& cfg = GameConfig::NPC_CONFIGS[i];
        players.push_back(Player(cfg.name, cfg.bankroll));
        players[i + 1].setBettingStrategy(static_cast<BettingStrategy>(cfg.strategy), cfg.baseBet);
    }

    npcActionTimer = 0.0f;
    npcActionDelay = 1.0f;

    dealer.clear();
    runningCount = 0;
    backgroundRunningCount = 0;
    trueCount = 0.f;
    gameState = GameState::Started;
    roundState = RoundState::PlaceBets;
    activePlayerIndex = 0;
    initialBet = Constants::MINIMUM_BET;

    handActions.clear();
    handActions.resize(players.size());
    // handDeviations_ mirrors handActions' per-hand indexing (nextRound()/startNewGame() size both together);
    // sizing it here keeps a test-driven round from reading past the end in evaluateHands.
    handDeviations_.clear();
    handDeviations_.resize(players.size());

    for (auto& p : players)
        p.resetRound(Constants::MINIMUM_BET); // one hand each, minimum bet (>0) so every seat gets dealt
    deal();                                   // initial two cards + dealer up card from the injected shoe
}

// Player actions

void Game::hit()
{
    auto& p = activePlayer();
    Hand& hand = activeHand();

    if (hand.isFinished())
        return;

    // Split aces receive exactly one extra card and then stand: they may not be hit again.
    if (hand.isSplitAce() && !hand.splitAceNeedsMoreCards())
    {
        Logger::info() << p.getName() << " stands on " << hand.getValue() << " after splitting aces.";
        hand.setFinished(true);
        handActions[getGlobalHandIndexForPlayer(activePlayerIndex, p.currentHand)].push_back("S");
        hudState.basicStrategyHint.clear();
        return;
    }

    logStrategyDeviation('H');
    dealCardToPlayer(hand);

    Logger::info() << p.getName() << " hits. Has " << hand.getValue();

    if (hand.isBust())
    {
        Logger::info() << p.getName() << " busts!";
        hand.setFinished(true);
    }
    else if (hand.getValue() == 21)
    {
        Logger::info() << p.getName() << " has 21!";
        hand.setFinished(true);
    }

    handActions[getGlobalHandIndexForPlayer(activePlayerIndex, p.currentHand)].push_back("H");
    hudState.basicStrategyHint.clear();
}

void Game::stand()
{
    auto& p = activePlayer();
    Hand& hand = activeHand();
    Logger::info() << p.getName() << " stands on " << hand.getValue() << ".";
    logStrategyDeviation('S');
    hand.setFinished(true);

    handActions[getGlobalHandIndexForPlayer(activePlayerIndex, p.currentHand)].push_back("S");
    hudState.basicStrategyHint.clear();
}

bool Game::doubleDown()
{
    auto& p = activePlayer();
    Hand& hand = activeHand();
    int initialBet = hand.getBet();

    if (hand.isFinished())
    {
        logInvalidAction(p.getName(), "double down but hand is finished");
        return false;
    }

    // A split ace receives exactly one card and then stands
    // double-down consistent with the forced-stand behavior of hit()/stand() on split aces.
    if (hand.isSplitAce())
    {
        logInvalidAction(p.getName(), "double down but cannot double a split ace");
        return false;
    }

    // double-after-split. A hand produced by splitting may not be doubled when the rule
    // disallows it. Default rules keep DAS on
    if (hand.isSplit() && !gameRules_.doublesAfterSplitAllowed)
    {
        logInvalidAction(p.getName(), "double down but double-after-split is off");
        return false;
    }

    if (!hand.canDouble())
    {
        logInvalidAction(p.getName(), "double down but hand cannot double (not 2 cards)");
        return false;
    }

    logStrategyDeviation('D');
    hand.setDoubledDown(true);
    if (!p.placeBet(initialBet))
    {
        logInvalidAction(p.getName(), "double down but cannot afford the bet");
        return false;
    }

    hand.setBet(initialBet * 2);
    dealCardToPlayer(hand);

    // Attribute to the seat that actually doubled (an NPC doubling must not land in the human's record).
    PlayerStats& stats = p.getStats();
    stats.doubles++;
    stats.betsPlaced++;
    stats.betSum += initialBet;

    Logger::info() << p.getName() << " doubles " << initialBet << " to " << hand.getBet() << " on a " << hand.getValue() << ".";

    hand.setFinished(true);

    handActions[getGlobalHandIndexForPlayer(activePlayerIndex, p.currentHand)].push_back("D");
    hudState.basicStrategyHint.clear();
    return true;
}

bool Game::split()
{
    auto& p = activePlayer();
    int handIndex = p.currentHand;

    if (p.hands[handIndex].isFinished())
    {
        logInvalidAction(p.getName(), "split but hand is finished");
        return false;
    }

    if (gameRules_.maxSplitHands > 0 && p.hands.size() >= gameRules_.maxSplitHands)
    {
        logInvalidAction(p.getName(), "split but has reached max split hands (" + std::to_string(gameRules_.maxSplitHands) + ").");
        return false;
    }

    if (!p.hands[handIndex].canSplit())
    {
        logInvalidAction(p.getName(), "split but hand cannot split (not a pair or already hit)");
        return false;
    }

    // gameRules_.resplitTensAllowed gates re-splitting ten-value pairs only: an ordinary initial split of tens is always
    // permitted. A hand that was itself produced by splitting a previous one (isSplit()) is being re-split here;
    // an untouched deal hand has isSplit() == false and splits freely regardless of the flag.
    if (p.hands[handIndex].isSplit() &&
        p.hands[handIndex].getCard(0).getBlackjackValue() == 10 && !gameRules_.resplitTensAllowed)
    {
        logInvalidAction(p.getName(), "re-split tens but resplit-ten is off");
        return false;
    }

    logStrategyDeviation('P');
    Hand newHand;
    Card splitCard = p.hands[handIndex].takeLastCard();
    // Value of the card left in the first hand (the remaining ace for a pair of aces -> 11). Computed once
    // so both hands are flagged identically.
    const int splitValue = p.hands[handIndex].getCard(0).getBlackjackValue();
    Logger::info() << p.getName() << " splits " << splitCard.getBlackjackValueToString() << "s.";
    newHand.addCard(splitCard);
    newHand.setBet(p.hands[handIndex].getBet());
    // Flag BEFORE pushing: push_back copies newHand into the vector
    // afterwards would leave the stored hand unflagged. That exact ordering bug meant the second split
    // hand never became a split-ace
    newHand.setSplit(true, splitValue);

    handActions[getGlobalHandIndexForPlayer(activePlayerIndex, p.currentHand)].push_back("P");
    hudState.basicStrategyHint.clear();

    // Each split hand is left with exactly one card here. RoundEngine then deals the single permitted
    // card to every split hand uniformly (auto-finish / re-split for aces; first card then act otherwise).
    // Pre-dealing into only this hand broke that symmetry: the first split-ace hand ended up size 2 but
    // unfinished, so it was left for the player to hit and even double down.
    p.hands.push_back(newHand);
    handActions.push_back({}); // new action vector for the split hand
    handDeviations_.push_back({}); // parallel per-hand index; deviations on this new slot start empty
    p.hands[handIndex].setSplit(true, splitValue);

    // Attribute to the seat that actually split (an NPC splitting must not land in the human's record).
    PlayerStats& stats = p.getStats();
    stats.splits++;
    stats.betsPlaced++;
    stats.betSum += p.hands[handIndex].getBet(); // new hand inherits bet amount
    return true;
}

bool Game::surrender()
{
    auto& p = activePlayer();
    Hand& hand = activeHand();

    // Cannot surrender a finished hand
    if (hand.isFinished())
    {
        logInvalidAction(p.getName(), "surrender but hand is finished");
        return false;
    }

    // Only allowed on the first two cards
    if (!hand.canDouble())
    {
        logInvalidAction(p.getName(), "surrender but hand cannot surrender (already hit or not 2 cards)");
        return false;
    }

    // surrender is governed by the active surrender type. None disables it entirely; Early
    // offers it only when the dealer's up-card is an Ace or ten-value card (the classic early-surrender scenario);
    // Late / Hit-or-Stand keep the historical "first two cards" behaviour. Reads the live rule
    if (!gameRules_.surrenderEnabled())
    {
        logInvalidAction(p.getName(), "surrender but surrender is off");
        return false;
    }
    int dealerUpValue = dealer.getDealerUpCard().getBlackjackValue();
    bool dealerUpIsAceOrTen = (dealerUpValue == 1 || dealerUpValue >= 10);
    if (gameRules_.surrenderType == SurrenderType::Early && !dealerUpIsAceOrTen)
    {
        logInvalidAction(p.getName(), "surrender but early surrender is only offered vs an Ace or ten");
        return false;
    }

    logStrategyDeviation('R');
    Logger::info() << p.getName() << " surrenders. Loses half their bet.";

    hand.setSurrendered(true);
    hand.setFinished(true);

    handActions[getGlobalHandIndexForPlayer(activePlayerIndex, p.currentHand)].push_back("R");
    hudState.basicStrategyHint.clear();
    return true;
}

void Game::logInvalidAction(const std::string& player, const std::string& reason)
{
    // U10c: action-validation feedback ("tried to double down but ...") used to warn for every active seat. During auto-play the
    // AI re-hits these dead branches constantly, spamming the console. Log only for the human seat (activePlayerIndex == 0); an
    // NPC mis-attempt still returns false and never writes, so the log stays readable. The emitted text is byte-identical to before.
    if (activePlayerIndex == 0)
        Logger::warn() << player << " tried to " << reason;
}

void Game::logStrategyDeviation(char actionTaken)
{
    auto& p = players[activePlayerIndex];
    Hand& hand = p.hands[p.currentHand];
    int playerValue = hand.getValue();
    int dealerUpValue = dealer.getDealerUpCard().getBlackjackValue();
    bool hasAce = hand.isSoft();
    bool isPair = hand.size() == 2 &&
                  hand.getCard(0).getBlackjackValue() ==
                      hand.getCard(1).getBlackjackValue();
    int pairValue = isPair ? hand.getCard(0).getBlackjackValue() : 0;

    char correct = BasicStrategy::getRecommendedAction(playerValue, dealerUpValue, hasAce, isPair, pairValue);

    // Career counts go on the seat that took the action; the Strategy box counts only the human's plays, and only
    // for this shoe (shoe_ is zeroed at every boundary). NPC play used to be tallied into the human's accuracy.
    PlayerStats& stats = p.getStats();
    stats.strategyTotal++;
    // count this round's human-seat deviations
    if (activePlayerIndex == 0 && actionTaken != correct)
        deviationsThisRound_++;
    if (activePlayerIndex == 0)
        shoe_.strategyTotal++;

    // Set the verdict shown on the Book box after the action completes: green when it matched the book, red when
    // the player deviated. advisorAction holds the book's letter
    advisorFeedback = (actionTaken == correct) ? AdvisorFeedback::Correct : AdvisorFeedback::Deviated;
    advisorAction = correct;

    if (actionTaken == correct)
    {
        stats.strategyHits++;
        if (activePlayerIndex == 0)
            shoe_.strategyHits++;
    }
    else
    {
        stats.strategyDeviations++;
        if (activePlayerIndex == 0)
            shoe_.strategyDeviations++;
        Logger::info() << "Strategy deviation: took " << actionTaken << " but book says " << correct << ".";
        DeviationRecord record;
        record.playerValue = playerValue;
        record.dealerUpValue = dealerUpValue;
        record.wasSoft = hasAce;
        record.wasPair = isPair;
        record.pairValue = pairValue;
        record.actionTaken = actionTaken;
        record.correctAction = correct;
        record.bet = hand.getBet();
        record.won = false; // stamped at evaluation time (see HandEvaluator::evaluateHands)

        // D3d: the SIGNAL the leak ledger needs, filled from the hand that produced this record rather
        // than re-derived downstream. isSplit() is "this play was made on a hand produced by a split" --
        // the split play's own record is not flagged, because logStrategyDeviation('P') at :1902 runs
        // before setSplit(true, ...) at :1914/:1926, and that record carries wasPair/pairValue instead.
        // The second flag names the three causes, each at its own site: the split-ace forced stand (hit
        // refused at :1768-1775, double refused at :1823-1828), the engine's auto-finish at 21 (:1785-1788
        // and RoundEngine.cpp:143), and a finished bust hand.
        record.isSplit = hand.isSplit();
        record.forcedAction = (hand.isSplitAce() && !hand.splitAceNeedsMoreCards()) || playerValue == 21 || hand.isBust();

        // Store per global-hand index so evaluation can attribute the deviation to its hand and stamp won. This
        // mirrors handActions' indexing exactly (see split() / nextRound()).
        size_t gidx = getGlobalHandIndexForPlayer(activePlayerIndex, p.currentHand);
        while (handDeviations_.size() <= gidx)
            handDeviations_.emplace_back();
        handDeviations_[gidx].push_back(record);

        stats.recentDeviations.push_back(record);
        if (stats.recentDeviations.size() > 10)
            stats.recentDeviations.erase(stats.recentDeviations.begin());
    }
}

char Game::giveBasicStrategyAdvice(Hand& playerHand, Hand& dealerHand)
{
    int playerValue = playerHand.getValue();
    int dealerUpValue = dealerHand.getDealerUpCard().getBlackjackValue();
    bool hasAce = playerHand.isSoft();
    bool isPair = playerHand.size() == 2 &&
                  playerHand.getCard(0).getBlackjackValue() ==
                      playerHand.getCard(1).getBlackjackValue();
    int pairValue = isPair ? playerHand.getCard(0).getBlackjackValue() : 0;

    return BasicStrategy::getRecommendedAction(gameRules_, playerValue, dealerUpValue, hasAce, isPair, pairValue);
}

size_t Game::getGlobalHandIndexForPlayer(size_t playerIdx, size_t handIdx)
{
    size_t globalIndex = 0;
    for (size_t i = 0; i < playerIdx; i++)
    {
        globalIndex += players[i].hands.size();
    }
    globalIndex += handIdx;
    return globalIndex;
}

float Game::activeTrueCount() const
{
    // Delegates to the composed BettingHandler; shared game state (counting style + running count + shoe depth) is
    // passed in so each system's pattern still sees its own true count. See BettingHandler::activeTrueCount.
    return betting_->activeTrueCount(deck, runningCount, countingStyle);
}

float Game::hiLoTrueCount() const
{
    // Delegates to BettingHandler: Hi-Lo calibration uses the Hi-Lo buffer when active, else the background Reko buffer.
    return betting_->hiLoTrueCount(deck, runningCount, backgroundRunningCount, countingStyle);
}

int Game::calculateOptimalBet(float trueCount, float kellyFraction, int bankroll, int minBet, int maxBet) const
{
    // Delegates to BettingHandler: Reko steps by table-minimum units; Hi-Lo uses the Kelly criterion (one unit = min).
    return betting_->calculateOptimalBet(trueCount, kellyFraction, bankroll, minBet, maxBet, countingStyle);
}

int Game::activeMinBet() const
{
    // A tournament escalates the minimum every stage; ordinary play keeps the table MINIMUM_BET. Centralised so betting,
    // auto-play and the UI all honour the same floor without repeating it.
    if (tournamentActive_ && tournament)
        return tournament->minBetForStage(tournament->currentStage());
    return Constants::MINIMUM_BET;
}

void Game::confirmBet()
{
    int currentBet = players[0].hands[0].getBet();
    int floorBet = activeMinBet();
    if (currentBet < floorBet || currentBet > Constants::MAXIMUM_BET)
        return;

    // Escrow the main bet at commit: reject a hand bet that exceeds the *available* balance (bankroll minus any side bet already
    // committed this round). The stake is still settled later through winBet/loseBet, exactly as before -- here we only record what
    // is on the table so getAvailableBankroll() reads one predicate for every clamp and hint (B5).
    if (currentBet > players[0].getAvailableBankroll())
    {
        Logger::warn() << "Not enough bankroll. Available: " << players[0].getAvailableBankroll() << ".";
        return;
    }

    initialBet = currentBet;

    // Record the total active-hand stakes as committed this round (covers split hands, each of which carries a stake).
    int totalMain = 0;
    for (const auto& h : players[0].hands)
        totalMain += h.getBet();
    players[0].commitMainBet(totalMain);

    // a placed bet triggers the "bet" effect. Safe in headless mode (just enqueues when buffers are absent).
    // Hyper/Gamer deliver no sound effects at all (GameTiming::animationDisabled)
    // instant-play pace; every other speed keeps the event.
    if (!GameTiming::animationDisabled(gameSpeed))
        sound_.playSound(Constants::Sound::EVENT_BET);

    // Track bet stats
    PlayerStats& stats = getStats();
    stats.betsPlaced++;
    stats.betSum += currentBet;
    // record this hand's wager into the bet-distribution histogram. The career copy lives in
    // the saved profile; shoe_ is what the Bets Placed chart reads and is zeroed at every shoe boundary
    // histogram shows this shoe's wagering spread rather than everything ever bet.
    stats.betDistribution[currentBet]++;
    shoe_.betDistribution[currentBet]++;
    // U12 session view: also record this wager into the live-session distribution so the per-session Bets Placed chart
    // spans every shoe in this play window (unlike shoe_, which resets at each shoe boundary).
    session_.betDistribution[currentBet]++;

    Logger::info() << players[0].getName() << " bets " << players[0].hands[players[0].currentHand].getBet() << ". Remaining bankroll: " << players[0].getBankroll() << ". Running count: " << runningCount << ".";

    // NPCs bet according to their strategy
    for (size_t i = 1; i < players.size(); i++)
    {
        // Skip NPCs who can't afford this stage's minimum bet (which rises each tournament stage)
        if (players[i].getBankroll() < activeMinBet())
        {
            Logger::info() << players[i].getName() << " is out of chips and sits out this round.";
            players[i].hands[0].setBet(0);
            continue;
        }

        int npcBet = players[i].determineRoundBet(BasicStrategy::computeTrueCount(runningCount, static_cast<int>(deck.size())));

        // Apply table limits, then cap at bankroll. The floor is the stage minimum (escalating in a tournament); ordinary
        // play uses the same helper and keeps it at the table MINIMUM_BET.
        npcBet = std::max(npcBet, activeMinBet());
        npcBet = std::min(npcBet, Constants::MAXIMUM_BET);
        npcBet = std::min(npcBet, players[i].getBankroll());

        if (players[i].placeBet(npcBet))
        {
            players[i].hands[0].setBet(npcBet);
            Logger::info() << players[i].getName() << " bets " << npcBet << ".";
        }
        else
        {
            // Shouldn't happen after the checks above, but be safe
            Logger::warn() << players[i].getName() << " cannot place bet of " << npcBet << ".";
            players[i].hands[0].setBet(0);
        }
    }

    deal();
}

// Advance + wrap active player index at insurance-loop boundaries.
void Game::advanceToNextInsurancePlayer()
{
    ++activePlayerIndex;
    if (activePlayerIndex >= players.size())
    {
        activePlayerIndex = 0;
        evaluator.evaluateBlackjack();
    }
}

// Insurance
void Game::offerInsurance()
{
    auto& p = activePlayer();
    int bet = p.hands[p.currentHand].getBet();

    // Skip players who didn't bet
    if (bet == 0)
    {
        advanceToNextInsurancePlayer();
        return;
    }

    // Auto-decide for NPCs and auto-play human
    if (activePlayerIndex > 0 || GameTiming::isAutoPlaying(gameSpeed))
    {
        float tc = BasicStrategy::computeTrueCount(runningCount, static_cast<int>(deck.size()));
        int maxIns = bet / 2;

        if (p.shouldTakeInsurance(bet, tc, countingStyle))
            p.takeInsurance(maxIns);
        else
            Logger::info() << p.getName() << " declines insurance (TC=" << tc << ")";

        advanceToNextInsurancePlayer();
    }
    // else: human player in manual mode - wait for input (handled in InputHandler)
}

void Game::confirmInsurance()
{
    auto& p = players[activePlayerIndex];
    int insBet = p.hands[p.currentHand].getInsuranceBet();
    if (insBet > 0)
    {
        p.placeBet(insBet);
        Logger::info() << p.getName() << " places insurance bet of " << insBet << ".";
    }

    advanceToNextInsurancePlayer();
}

void Game::declineInsurance()
{
    auto& p = players[activePlayerIndex];
    p.hands[p.currentHand].setInsuranceBet(0);
    Logger::info() << p.getName() << " declines insurance.";

    advanceToNextInsurancePlayer();
}

// place an optional side bet on the human seat's main hand before the deal. The payout is resolved
// inside deal() (see resolveSideBets): BEFORE any main-hand settlement
// human seat's bankroll; a zero wager opts out regardless of kind. When no player exists yet (tests set this before
// startTestRound builds the seats), it just stores the intent
void Game::placeSideBet(SideBetKind kind, int wager)
{
    if (wager < 0)
        return;
    // Affordability uses the *available* balance so a main bet already committed this round is not double-counted against the same
    // bankroll -- that is what previously let a $1000 main + $1000 side both clear and settle to a negative bankroll (B5).
    if (!players.empty() && players[0].getAvailableBankroll() < wager)
    {
        Logger::warn() << "Cannot place side bet of " << wager << "; available bankroll is " << players[0].getAvailableBankroll() << ".";
        return;
    }
    // A side bet is defined by its KIND, not just its amount. Selecting a non-None kind at $0 keeps that kind
    // selection shows up while betting and can be funded later (the "cycle before adding" path); only an explicit None
    // kind opts out. When a positive wager is placed with no kind chosen yet, default to the first side bet
    // X/V makes the selection appear on screen immediately instead of staying invisible at kind=None. A $0 amount never
    // becomes a real bet -- deal() only applies an intent when its wager is > 0 and the kind is not None.
    if (kind == SideBetKind::None && wager > 0)
        kind = SideBetKind::PerfectPairs;
    sideBetIntentKind_ = kind;
    sideBetIntentWager_ = wager;
    if (!players.empty())
        players[0].commitSideBet(wager);   // committed this round (a 0 amount opts the side bet out); available() excludes it
    // Reflect on the live main hand when it exists
    if (!players.empty() && !players[0].hands.empty())
        players[0].hands[0].setSideBet(kind, wager);

    // placing a bet triggers the "bet" effect. Safe in headless mode (just enqueues when buffers are absent).
    // Hyper/Gamer deliver no sound effects at all (GameTiming::animationDisabled)
    if (!GameTiming::animationDisabled(gameSpeed))
        sound_.playSound(Constants::Sound::EVENT_BET);
}

// whether the human seat can currently place bets interactively. The round must be in PlaceBets,
// the active seat must be the human (index 0), and betting must not be auto-advanced (AutoPlay/Hyper/Gamer). Mirrors the
// input gate in InputHandler so rendering hints share one predicate instead of duplicating it; safe to call from any state
// (returns false outside PlaceBets). Used by GameRenderer to decide whether to draw the side-bet control line.
bool Game::canPlaceBets() const
{
    return roundState == RoundState::PlaceBets && activePlayerIndex == 0 && !GameTiming::isAutoPlaying(gameSpeed);
}

// Whether a stage boundary is reachable right now: a live, incomplete tournament whose TABLE is parked at the shoe
// end. The shoe end sets GameOver before it calls the seam (the LastHand branch), and resetShoeAnalytics() restores
// Started, so the same predicate answers the shoe end, the operator's key and the autoplay path -- a stage can never
// be advanced from a live table and the seam stays idempotent. Safe to call from any state.
bool Game::canAdvanceTournamentStage() const
{
    if (!tournamentActive_ || !tournament || tournament->isComplete())
        return false;
    return gameState == GameState::GameOver;
}

// Whether a game speed is allowed while a tournament is running. The three continuous-autoplay
// tiers GameTiming::isAutoPlaying names drive the human seat from the machine -- the operator
// cannot act at all -- so inside a live tournament they are refused and the run clamps to a
// playable tier. Outside a tournament every speed is allowed: the main game keeps all three.
// The same named predicate the entry clamp, the main-menu lever and the tests consult, so none
// of them can drift from another (rule 7). Safe to call from any state.
bool Game::tournamentAllowsAutoPlay(GameSpeed speed) const
{
    if (tournamentActive_ && GameTiming::isAutoPlaying(speed))
        return false;
    return true;
}

// D5c: the exit half of the speed boundary. A tournament never runs on a refused tier, so the
// player's own request has to come back exactly as it was -- the profile, the main menu and the
// next session all read gameSpeed, and leaving the clamped tier there would silently change the
// player's setting. Gated on the entry snapshot, so an exit that never entered a tournament is
// byte-identical; tournamentActive_ is cleared by SessionLifecycle::beginExclusiveSession() on
// every other entry (B25), so a stale snapshot can never fire outside a tournament.
void Game::restoreSpeedAfterTournament()
{
    if (!tournamentActive_ || !tournamentSpeedSnapshot_)
        return;
    gameSpeed = gameSpeedAtTournamentEntry_;
    tournamentSpeedRefusal_.clear();
    tournamentSpeedSnapshot_ = false;
}

// D5b: the tournament's OWN tempo, from the HUD side. Four accessors, every one
// nullptr-guarded AND tournament-gated, so ordinary play never reaches any of it and
// `gameSpeed` is not read or written by a single one -- the main game's six-value
// lever and the run's pace are separate values by construction. The step goes through
// valuecontrol::stepUp/stepDown on the authored Spec, so the grid, the clamp and the
// on-screen control cannot drift from this seam (no hand-rolled bounds compare).
int Game::tournamentTempoForTest() const
{
    if (!tournamentActive_ || !tournament)
        return -1;
    return tournament->tournamentSpeed();
}

void Game::setTournamentTempoForTest(int index)
{
    if (!tournamentActive_ || !tournament)
        return;
    tournament->setTournamentSpeed(index);
}

// One step of the run's pace, in the direction the caller names. The authored Spec
// owns the range, the step and the clamp; the run's value is an index into the
// tournament's own table, so the stepped grid value is what is stored.
void Game::stepTournamentTempo(int direction)
{
    if (!tournamentActive_ || !tournament)
        return;
    const valuecontrol::Spec* tempo = tournamentTempoSpec();
    if (!tempo)
        return;
    double value = static_cast<double>(tournament->tournamentSpeed());
    if (direction > 0)
        value = valuecontrol::stepUp(*tempo, value).value;
    else if (direction < 0)
        value = valuecontrol::stepDown(*tempo, value).value;
    tournament->setTournamentSpeed(static_cast<int>(value));
}

// The authored row, looked up BY NAME in the one authored table (rule 7): the label,
// the key, the rect and the value string all come from it, so the screen, the key,
// the click and the dump index the same control.
const valuecontrol::Spec* Game::tournamentTempoSpec() const
{
    for (const valuecontrol::Spec& s : valuecontrol::authoredControls())
        if (s.name == "tournament_tempo")
            return &s;
    return nullptr;
}

SideBetKind Game::activeSideBetKind() const
{
    // Live main-hand kind when a hand exists; otherwise the pending intent set by placeSideBet()/Z-cycling during PlaceBets so a
    // selection shows its paytable before the deal. Thin accessor mirroring canPlaceBets(); pure for headless tests (U9).
    if (!players.empty() && !players[0].hands.empty())
        return players[0].hands[players[0].currentHand].getSideBetKind();
    return sideBetIntentKind_;
}

// delegate to RoundDealer (Follow-up #8): evaluates + bankrolls every seat's side bet once all cards
// are known, BEFORE main-hand settlement. The logic moved out of the god class; this stays a thin delegating entry point.
void Game::resolveSideBets()
{
    roundDealer_.resolveSideBets();
}

// Deck / Deal: delegate card dealing + side-bet application/resolution to RoundDealer (Follow-up #8). Thin delegator over the
// extracted logic; game.dealCardToPlayer/dealCardToDealer and evaluator.evaluateBlackjack() are reached through it.
void Game::deal()
{
    roundDealer_.deal();
}

void Game::npcTakeTurn()
{
    auto& p = activePlayer();
    Hand& hand = activeHand();

    if (hand.isFinished())
        return;

    Logger::debug(p.getName() + " is thinking...");
    // Under tournament rules the AI opponents play a deliberately more aggressive strategy (split tens, double any hard eight)
    // to grow their bankroll in the short window; ordinary play keeps ordinary basic strategy unchanged.
    char action = tournamentActive_ ? tournament->aiAdvice(hand, dealer.getDealerUpCard()) : giveBasicStrategyAdvice(hand, dealer);

    // If strategy says split but we've reached max split hands,
    // fall back to hard hand strategy
    if (action == 'P' && p.hands.size() >= Constants::MAX_SPLIT_HANDS)
    {
        int playerValue = hand.getValue();
        int dealerUpValue = dealer.getDealerUpCard().getBlackjackValue();
        bool hasAce = hand.isSoft();
        action = BasicStrategy::getRecommendedAction(playerValue, dealerUpValue, hasAce, false, 0);
    }

    switch (action)
    {
    case 'H':
        hit();
        break;
    case 'S':
        stand();
        break;
    case 'D':
        if (!doubleDown())
            hit(); // Can't double, hit instead
        break;
    case 'P':
        if (!split())
            hit(); // Can't split, hit instead
        break;
    case 'R':
        if (!surrender())
            hit();
        break;
    default:
        stand();
        break;
    }
}
// Tournament shoe boundary (called from dealerTurn() after the last hand of a stage's shoe). Advances to the next stage by
// reshuffling a fresh four-deck shoe and re-opening betting at the higher stage minimum, or marks the tournament complete once
// the final stage has run out. Bankrolls carry across stages so the run is decided purely by who ends with the most chips.
void Game::finishTournamentShoe(const ShoeRecord& finishedShoe)
{
    // Surface the live leaderboard ordering (by bankroll) so the HUD can rank seats and name this stage's leader.
    std::vector<std::string> names;
    std::vector<int> chips;
    names.reserve(players.size());
    chips.reserve(players.size());
    for (const auto& p : players)
    {
        names.push_back(p.getName());
        chips.push_back(p.getBankroll());
    }

    const int finishedStage = tournament ? tournament->currentStage() : 0;
    bool anotherStage = tournament->advanceStage();
    const int stage = tournament->currentStage();

    // Record this stage's shoe on the career file. The tournament seat is ephemeral, so this narrow
    // commit is the only durable write the run makes, and the router puts the record in the tournament
    // history -- career stats are derived from longHistory and stay untouched by a tournament.
    sessionLifecycle_.commitTournamentShoe(finishedShoe, finishedStage, /*completed=*/!anotherStage);

    if (!anotherStage)
    {
        // Final stage has finished: the tournament is over. GameOver stays set (assigned by dealerTurn's LastHand branch) so no
        // further hands are dealt; GameRenderer draws the leaderboard + winner and Escape returns to the menu.
        const auto order = tournament->rankOrder(names, chips);
        Logger::info() << "Tournament complete after " << tournament->shoesPlayed() << " stage(s). Winner: "
                       << names[order.front()] << " with " << chips[order.front()] << " chips.";
        return;
    }

    // A stage that remains is started here -- the named entry point the operator's
    // key re-fires from a parked table (see InputHandler). The log line names the
    // stage the machine just moved to.
    Logger::info() << "Tournament -> Stage " << stage << " of " << tournament->stages()
                   << " (min bet " << activeMinBet() << "). Fresh " << tournament->decksPerShoe() << "-deck shoe.";
    startNextTournamentStage();
}

// The stage seam, as a named entry point. The shoe end calls it; the operator's key
// re-fires the SAME call from a parked table, so a stage can never silently die and
// the operator always has a visible way to start the next one. Idempotent: while a
// stage is live it deals no second shoe, and once the run is complete it does nothing.
void Game::startNextTournamentStage()
{
    startNextTournamentStageWith(std::nullopt);
}

// Shared body: an engaged `seed` builds the stage shoe through Deck::shuffleWithSeed
// (rule 3, one RNG) so a test pins the order; production passes nothing and keeps the
// OS RNG. The record's seed is what makes a stage shoe replayable (rule 1).
void Game::startNextTournamentStageWith(std::optional<unsigned long long> seed)
{
    // One named predicate for every caller (the shoe end, the operator's key, the autoplay
    // path): a stage may only be dealt when the run is live AND the table is parked at the
    // shoe end. Same behaviour as the two inline guards this replaces -- the boundary sets
    // GameOver before calling the seam, and resetShoeAnalytics() restores Started, so the
    // seam stays idempotent while a stage is live.
    if (!canAdvanceTournamentStage())
        return;

    deck.create(tournament->decksPerShoe());
    if (seed)
        deck.shuffleWithSeed(*seed);
    else
        deck.shuffle();

    currentShoeRecord = {};
    currentShoeRecord.shoeDecks = deck.shoeDecks();
    currentShoeRecord.shuffleSeed = deck.shuffleSeed();
    currentShoeRecord.shoeCardCount = static_cast<int>(deck.size());
    // Stamped explicitly, never left to the default: this is what routes a stage shoe
    // to the tournament history rather than the career (PlayerProfile::addShoeRecord).
    currentShoeRecord.mode = ShoeMode::Tournament;

    // The one shoe-boundary reset: analytics back to baseline, and GameState::Started
    // restored -- that un-parking is the whole point, the table must not sit at GameOver.
    resetShoeAnalytics();

    // Re-open betting AT the new stage minimum -- the same round-opening path R takes
    // between rounds, so the next hand is legal at once.
    initialBet = activeMinBet();
    nextRound();
}

// The banner's drawn strings, in draw order, from ONE pure accessor: the screen,
// the --print-layout dump and the tests all read this, so none of them can drift
// from another (rule 7). ASCII only (U13). Empty when no live stage is on screen,
// which is exactly when GameRenderer draws the leaderboard instead.
std::vector<std::string> Game::tournamentScreenLines() const
{
    if (!tournamentActive_ || !tournament || tournament->isComplete())
        return {};

    std::vector<std::string> lines;
    lines.push_back("TOURNAMENT");
    lines.push_back("Stage " + std::to_string(tournament->currentStage()) + " of " +
                    std::to_string(tournament->stages()) +
                    "   |   Stage min bet: " + std::to_string(activeMinBet()));
    // The control the operator asked for: the key that starts the next stage.
    lines.push_back("N: start the next stage");
    // D5c: the refusal, as a FOURTH line only when one is armed -- three lines otherwise, so
    // the shipped banner cases stay byte-identical. The string is built once, at the boundary
    // that refused (entry or the lever), and is read here rather than rebuilt: the screen, the
    // layout dump and the tests all see the same line (rule 7). ASCII only (U13).
    if (!tournamentSpeedRefusal_.empty())
        lines.push_back(tournamentSpeedRefusal_);
    return lines;
}

void Game::afterDraw(Card card)
{
    // Advance BOTH counting systems every draw
    // lost or recomputed when the user switches. `runningCount` stays mapped to the active style;
    // `backgroundRunningCount` tracks the other one. See toggleCountingStyle().
    runningCount = BasicStrategy::updateCount(runningCount, card.getBlackjackValue(), countingStyle);

    const BasicStrategy::CountingStyle other = (countingStyle == BasicStrategy::CountingStyle::REKO)
                                                   ? BasicStrategy::CountingStyle::HI_LO
                                                   : BasicStrategy::CountingStyle::REKO;
    backgroundRunningCount = BasicStrategy::updateCount(backgroundRunningCount, card.getBlackjackValue(), other);

    if (deck.reachedCutCard())
    {
        Logger::info("Cut card reached. Last hand of shoe.");
        gameState = GameState::LastHand;
    }
}

// Toggle which counting system is shown. Both systems are always counted in the background (see afterDraw);
// this swaps which buffer feeds the active count
// style that drives display, deviations and betting.
void Game::toggleCountingStyle()
{
    const int tmp = runningCount;
    runningCount = backgroundRunningCount;
    backgroundRunningCount = tmp;

    countingStyle = (countingStyle == BasicStrategy::CountingStyle::REKO)
                        ? BasicStrategy::CountingStyle::HI_LO
                        : BasicStrategy::CountingStyle::REKO;
}

// Collect all cards currently on the table (dealer + all player hands)
std::vector<Card> Game::collectTableCards() const
{
    std::vector<Card> tableCards;

    // Dealer's cards
    for (size_t i = 0; i < dealer.size(); i++)
    {
        tableCards.push_back(dealer.getCard(i));
    }

    // All player hands
    for (const auto& p : players)
    {
        for (const auto& hand : p.hands)
        {
            for (size_t i = 0; i < hand.size(); i++)
            {
                tableCards.push_back(hand.getCard(i));
            }
        }
    }

    return tableCards;
}
// Handle the rare case where the deck runs out before the cut card
void Game::handleEmptyDeck()
{
    Logger::warn() << "Deck empty before cut card - reshuffling remaining cards.";

    // Collect all cards currently on the table (these are dealt from the new shoe)
    std::vector<Card> tableCards = collectTableCards();

    // Save the current (incomplete) shoe record to the profile before reshuffling
    currentShoeRecord.completed = false;
    currentShoeRecord.bankrollAtShoeEnd = players[0].getBankroll();
    bookShoeProgress(false);

    // Rebuild the shoe (full NUM_DECKS set minus what's been dealt) and continue dealing from it.
    deck.reshuffleWithRemaining(tableCards);

    // The continuation belongs to the SAME session as the shoe it continues, so its mode has to be
    // carried across the reset -- a Daily that runs out mid-shoe must keep recording into the Daily's
    // history, not the career one. Captured before the reset because the reset erases it.
    const ShoeMode continuingMode = currentShoeRecord.mode;

    // Start fresh shoe record, marked as continuation
    currentShoeRecord = {};
    currentShoeRecord.shoeDecks = deck.shoeDecks();
    currentShoeRecord.shuffleSeed = deck.shuffleSeed();
    currentShoeRecord.shoeCardCount = static_cast<int>(deck.size());
    currentShoeRecord.isContinuation = true;
    currentShoeRecord.mode = continuingMode;

    // A reshuffled continuation is a new shoe: same reset the other boundaries use
    // flat baseline instead of accumulating drift across the reshuffle.
    resetShoeAnalytics();

    Logger::info() << "New shoe created with " << deck.size() << " cards.";
}

void Game::dealCardToPlayer(Hand& hand)
{
    if (deck.empty())
        handleEmptyDeck();

    Card card = deck.draw();
    afterDraw(card);
    hand.addCard(card);

    // each dealt card triggers the "card" effect. Called for every draw in both full and headless modes;
    // headless-safe because playSound() only enqueues when buffers aren't decoded yet. Hyper/Gamer deliver no sound effects
    // (GameTiming::animationDisabled)
    if (!GameTiming::animationDisabled(gameSpeed))
        sound_.playSound(Constants::Sound::EVENT_CARD);
}

void Game::dealCardToDealer()
{
    if (deck.empty())
        handleEmptyDeck();

    Card card = deck.draw();
    afterDraw(card);
    dealer.addCard(card);

    // each dealt card triggers the "card" effect (see dealCardToPlayer above for rationale). Hyper/Gamer deliver
    // no sound effects (GameTiming::animationDisabled)
    if (!GameTiming::animationDisabled(gameSpeed))
        sound_.playSound(Constants::Sound::EVENT_CARD);
}

// Dealer
void Game::dealerTurn()
{
    bool anyUnresolved = false;
    for (auto& p : players)
    {
        for (const Hand& hand : p.hands)
        {
            if (hand.isBust())
                continue;
            if (hand.isBlackjack() && !hand.isSplit())
                continue;
            anyUnresolved = true;
        }
    }

    bool doNotDraw = !anyUnresolved;

    // Should the dealer draw another card right now? The table rule owns the answer: the dealer hits
    // only below 17, plus the one exceptional soft 17 when the table is set to hit it. That is the
    // whole rule -- a HARD 17 or above always stands, and so does a soft 18/19/20/21, because the
    // exception names soft SEVENTEEN and no other soft total. Hand::isSoft() reports any total that
    // still counts an ace as eleven, which is why the old shape read a soft 20 or a two-card natural
    // as if it were the soft-17 exception; the natural needs its own guard, since the H17 setting
    // would otherwise draw extra cards onto a finished 21 (the insurance-decline bug: a dealer holding
    // a natural drew to bust). !doNotDraw still keeps the hole card hidden once every player hand
    // has already resolved.
    // The leading `::` is required, not decoration: this member function already owns a member
    // named `dealer` (the hand), which would otherwise hide the namespace of the same name.
    bool shouldHit = ::dealer::shouldHit(dealer.getValue(), dealer.isSoft(), gameRules_.dealerStandsOnSoft17);
    shouldHit = shouldHit && !doNotDraw && !dealer.isBlackjack();

    if (!dealerTurnStarted)
    {
        // Turn just began: arm the anticipation beat before the first card, paced for the current speed
        // auto-play (Gamer/Hyper) reveals cards at the same rate players act instead of waiting on a fixed 0.5s beat.
        dealerTurnStarted = true;
        dealerStartDelayTimer = GameTiming::dealerRevealInterval(gameSpeed, refreshRateHz);
        return;
    }
    if (shouldHit)
    {
        dealerStartDelayTimer -= deltaTime;
        if (dealerStartDelayTimer > 0.0f)
        {
            return; // wait before revealing this card
        }

        Logger::debug() << "Dealer has " << dealer.getValue();

        dealCardToDealer();

        // Arm the beat before the next card
        // so a fast auto-play keeps every reveal as quick as the last - not stuck on the fixed 0.5s beat.
        dealerStartDelayTimer = GameTiming::dealerRevealInterval(gameSpeed, refreshRateHz);
        return;
    }

    // Dealer stands: no more cards will be drawn. Reveal is complete: settle the round now and reset the
    // pacing flags for the next round.
    dealerTurnStarted = false;
    dealerStartDelayTimer = 0.0f;

    if (dealer.isBust())
    {
        Logger::info() << "Dealer busted with " << dealer.getValue() << ". Too many!";
    }
    else
    {
        switch (dealer.getValue())
        {
        case 17:
            Logger::info() << "Dealer stands on the edge of " << dealer.getValue() << ".";
            break;
        case 18:
            Logger::info() << "Dealer stands on " << dealer.getValue() << ".";
            break;
        case 19:
            Logger::info() << "Dealer stands on " << dealer.getValue() << ". It's bigger than average.";
            break;
        case 20:
            Logger::info() << "Dealer stands on " << dealer.getValue() << ". Dealer always has 20.";
            break;
        case 21:
            Logger::info() << "Dealer stands on " << dealer.getValue() << ". That's the name of the game folks.";
            break;
        default:
            Logger::info() << "Dealer stands on " << dealer.getValue() << ".";
            break;
        }
    }

    evaluator.evaluateHands();

    if (gameState ==
        GameState::LastHand)
    {
        gameState =
            GameState::GameOver;

        // End of shoe stats
        getStats().shoesFinished++;
        shoeCumulativeWinLoss = 0; // reset for next shoe

        currentShoeRecord.bankrollAtShoeEnd = players[0].getBankroll();
        bookShoeProgress(false);

        // Captured BEFORE the reset below erases it: the record carries the mode, the continuation flag
        // and the rounds, and both the Daily and the tournament boundary need all three.
        const ShoeRecord finishedShoe = currentShoeRecord;

        currentShoeRecord = {};

        if (dailyActive_)
        {
            // One shoe per day: book the run and stop. No new shoe and no auto-play continuation --
            // that is the whole feature, and it is why this branch precedes the ordinary-play path.
            finishDailyShoe(finishedShoe);
        }
        else if (tournamentActive_)
        {
            // A tournament stage's shoe has finished: advance to the next stage (fresh 4-deck shoe, higher minimum bet) or,
            // once the final stage has run out, mark the tournament complete so the leaderboard + winner are shown instead.
            finishTournamentShoe(finishedShoe);
        }
        else
        {
            Logger::info() << "Shoe completed. Final shoe profit: " << shoeCumulativeWinLoss << ".";

            if (GameTiming::isAutoPlaying(gameSpeed))
            {
                Logger::info() << "Auto-play: Starting a new shoe.";
                hudState.afterShoeTimer = GameTiming::afterShoeWait(gameSpeed);
            }
            else
            {
                Logger::info() << "New shoe required. Press R.";
            }
        }
    }
}