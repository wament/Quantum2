#include "SessionLifecycle.hpp"

#include <algorithm>
#include <chrono>  // dailyNowEpochSeconds(): the Daily's only clock read
#include "Game.hpp"            // complete Game type: all moved methods read/write its members (friend).
#include "Logger.hpp"          // Logger::info used by startNewGame() and applySavedTableSettings().
#include "StatsDashboard.hpp"   // make_unique<StatsDashboard>() + feed(): forward-declared in Game.hpp, complete here.
#include "StrategyTrainer.hpp"  // make_unique<StrategyTrainer>() + startSession(): incomplete type in Game.hpp, complete here.
#include "Tournament.hpp"       // make_unique<Tournament>() + start(config): incomplete type in Game.hpp, complete here.

SessionLifecycle::SessionLifecycle(Game& game) : game(game) {}

// begin/restart a training session. Delegates the exact nullptr-guarded build from before the
// split; all trainer state stays in Game's `trainer` member
void SessionLifecycle::startTrainerSession(int deckCount, int secondsPerSession)
{
    if (!game.trainer)
        game.trainer = std::make_unique<StrategyTrainer>();
    game.trainer->startSession(deckCount, secondsPerSession);
}

// begin/restart a tournament. Builds the table like an ordinary game (human first, then NPC opponents up to playerCount), but
// gives every seat equal starting chips so the run is decided purely by who ends with the most across the stages. It then runs
// under tournament rules: each stage is its own four-deck shoe, the minimum bet escalates per stage, and the AI opponents play
// the modified strategy -- all handled in Game's shared play path via tournamentActive_. Guards against nullptr so headless
// construction can't crash when the menu calls this.
void SessionLifecycle::startTournamentSession(const Tournament::TournamentConfig& config)
{
    // Clears the other session kinds (including the Daily) before this one claims the table. B25:
    // tournamentActive_ used to be set here and cleared nowhere, so a later ordinary game inherited it.
    beginExclusiveSession();

    if (!game.tournament)
        game.tournament = std::make_unique<Tournament>();
    game.tournament->start(config);

    // Build the seats exactly like startNewGame: the human at index 0, then up to playerCount - 1 NPC opponents. Every seat
    // starts with equal chips so a tournament is decided purely by who finishes richest -- not by how many chips you were dealt.
    game.players.clear();
    // Load the REAL career profile into seat 0 (loading constructor), then override only the in-memory chips. This preserves the
    // player's progress while a tournament is a competition, not career play -- contrast startNewGame(), which also loads the real
    // profile rather than fabricating an ephemeral one. markPersistable(false) stops every saveProfile() during the run from writing
    // these throwaway chips/stats over the on-disk career file (the B1 bug).
    game.players.push_back(Player(Constants::DEFAULT_PLAYER_NAME));
    game.players[0].setPersistable(false);
    game.players[0].setBankroll(config.startingChips);

    const int opponentCount = std::max(0, game.playerCount - 1);
    for (int i = 0; i < opponentCount && i < GameConfig::NPC_COUNT; ++i)
    {
        const auto& cfg = GameConfig::NPC_CONFIGS[i];
        game.players.push_back(Player(cfg.name, config.startingChips));
        game.players.back().setBettingStrategy(static_cast<BettingStrategy>(cfg.strategy), cfg.baseBet);
    }
    // At least one opponent so there is someone to beat.
    if (game.players.size() < 2)
    {
        game.players.push_back(Player(GameConfig::NPC_CONFIGS[0].name, config.startingChips));
        game.players.back().setBettingStrategy(BettingStrategy::Flat, 10);
    }

    // A tournament's stages are self-contained four-deck shoes regardless of the table's normal deck count. Mirror startNewGame:
    // a fresh + shuffled shoe, per-shoe analytics reset (bankrolls persist), and enter at PlaceBets so the human places a bet to deal.
    game.deck.create(game.tournament->decksPerShoe());
    game.deck.shuffle();
    game.currentShoeRecord.shoeDecks = game.deck.shoeDecks();
    game.currentShoeRecord.shuffleSeed = game.deck.shuffleSeed();
    game.currentShoeRecord.shoeCardCount = static_cast<int>(game.deck.size());
    game.currentShoeRecord.rounds.clear();
    game.currentShoeRecord.mode = ShoeMode::Tournament;

    game.resetShoeAnalytics();
    game.sessionCumulativeWinLoss = 0;
    game.handActions.clear();
    game.handActions.resize(game.players.size());
    game.handDeviations_.clear();
    game.handDeviations_.resize(game.players.size());
    game.advisorFeedback = AdvisorFeedback::None;
    game.advisorAction = 0;
    game.dealer.clear();
    for (auto& p : game.players)
        p.resetRound(config.minBetStage1);
    game.initialBet = config.minBetStage1;
    game.gameState = GameState::Started;
    game.roundState = RoundState::PlaceBets;
    game.activePlayerIndex = 0;

    game.tournamentActive_ = true;

    Logger::info() << "Tournament started: " << game.tournament->stages() << " stages, "
                   << game.tournament->decksPerShoe() << "-deck shoes, stage min bet " << config.minBetStage1 << ".";
    game.appMode = AppMode::Tournament;
}

// begin/restart the dashboard from the main menu. Delegates verbatim: flattening completed-shoe
// history plus any current-shoe rounds into one round-history list and feeding it with the player's career stats, double-feeding
// guards intact. All state (statsDashboard, players[], currentShoeRecord) stays in Game; behavior is unchanged.
void SessionLifecycle::startStatsSession()
{
    if (!game.statsDashboard)
        game.statsDashboard = std::make_unique<StatsDashboard>();

    // Flatten completed-shoe history from the profile plus any rounds played in the current (in-progress) shoe, into one
    // round-history list: exactly what the dashboard feeds on. Reading through getProfile().getLongHistory() keeps this
    // additive to existing persistence; nothing is rewritten here. getProfile() returns a copy by value
    // copy for the whole function: binding const& longHistory to it (rather than to getProfile()'s temporary) keeps the
    // history reference valid and avoids a stack-use-after-scope once startStatsSession runs against a populated history.
    PlayerProfile profile = game.players[0].getProfile();

    std::vector<RoundRecord> rounds;
    const auto& longHistory = profile.getLongHistory();
    for (const auto& shoe : longHistory)
        for (const auto& round : shoe.rounds)
            rounds.push_back(round);
    // A round settles into BOTH profile.currentHistory (addRoundRecord) and game.currentShoeRecord.rounds. On a later
    // QuitToMenu/Restart, addShoeRecord() moves currentHistory -> longHistory but leaves the live mirror in
    // currentShoeRecord.rounds in place
    // (once from longHistory, once from the stale current record). Skip any current-record round whose content already
    // appears in history: dealerCards + playerHands fully fingerprint a round's consumed outcome
    // exactly once regardless of how many times it was stored. RoundRecord has no operator==
    auto cardsMatch = [](const Card& a, const Card& b) { return a.value == b.value && a.suit == b.suit; };
    auto roundOverlap = [&](const RoundRecord& candidate) -> bool
    {
        for (const auto& existing : rounds)
        {
            if (existing.dealerCards.size() != candidate.dealerCards.size())
                continue;
            bool dealerMatch = true;
            for (int i = 0; i < static_cast<int>(existing.dealerCards.size()); ++i)
            {
                if (!cardsMatch(existing.dealerCards[i], candidate.dealerCards[i]))
                {
                    dealerMatch = false;
                    break;
                }
            }
            if (!dealerMatch)
                continue;

            if (existing.playerHands.size() != candidate.playerHands.size())
                continue;
            bool handsMatch = true;
            for (int i = 0; i < static_cast<int>(existing.playerHands.size()); ++i)
            {
                const HandOutcome& e = existing.playerHands[i];
                const HandOutcome& c = candidate.playerHands[i];
                if (e.wager != c.wager || e.payout != c.payout || e.won != c.won ||
                    e.surrendered != c.surrendered || e.insuranceBet != c.insuranceBet ||
                    e.insuranceTaken != c.insuranceTaken || e.playerIndex != c.playerIndex ||
                    e.playerName != c.playerName || e.sideBetKind != c.sideBetKind ||
                    e.sideBetWager != c.sideBetWager || e.sideBetPayout != c.sideBetPayout)
                {
                    handsMatch = false;
                    break;
                }
                if (e.cards.size() != c.cards.size())
                {
                    handsMatch = false;
                    break;
                }
                for (int k = 0; k < static_cast<int>(e.cards.size()); ++k)
                {
                    if (!cardsMatch(e.cards[k], c.cards[k]))
                    {
                        handsMatch = false;
                        break;
                    }
                }
                if (!handsMatch)
                    break;
            }
            if (handsMatch)
                return true;
        }
        return false;
    };
    for (const auto& round : game.currentShoeRecord.rounds)
        if (!roundOverlap(round))
            rounds.push_back(round);

    game.statsDashboard->feed(game.players[0].getStats(), rounds);

    // The Progress tab reads SHOE records, and it has to say WHICH MODE's records it reads: career
    // longHistory is Regular-only, so Daily and tournament shoes live in their own capped vectors
    // (MS1). Feeding all three and letting the tab name the one it drew is the whole point -- a chart
    // that reads getLongHistory() alone silently omits Daily and tournament play.
    StatsDashboard::ProgressData progress;
    progress.career = profile.getLongHistory();
    progress.daily = profile.getDailyShoes();
    progress.tournament = profile.getTournamentShoes();
    // The live curves are the within-window (U12) axis, kept in their own fields so they can never be
    // offered as a sibling of the source switch.
    progress.shoeBankroll.assign(game.shoe_.bankrollSeries.begin(), game.shoe_.bankrollSeries.end());
    progress.sessionBankroll.assign(game.session_.bankrollSeries.begin(), game.session_.bankrollSeries.end());
    game.statsDashboard->setProgressData(progress);

    // The Leaks tab's data. Read ONCE at entry, never per frame: Player::getProfile() returns by
    // value, so a per-frame consumer would copy the whole history every frame.
    //
    // The career ledger is REBUILT from the recorded shoes rather than read off the profile:
    // DeviationRecord is not serialized (src/PlayerProfile.cpp:206 keeps the strategy-deviation
    // trackers on the in-memory profile), and PlayerStats::recentDeviations is capped at ten
    // (src/Game.cpp:1351-1353) and cleared at the shoe boundary (src/HandEvaluator.cpp:194) --
    // either would price the last ten decisions of the last shoe and call that a career. The reader
    // skips non-Regular shoes and continuation shoes, and the panel says so on screen (rule 4).
    game.statsDashboard->setLeakShoes(longHistory, game.getGameRulesForTest());
}

// begin/restart a whole session. Delegates verbatim: fresh seats + shuffled shoe, per-shoe readouts reset to zero (the
// bankroll is the one value that persists), counting/strategies cleared, and enter Playing. All state stays in Game.
// Clears every session-kind flag. Each entry point that builds a table calls this first, then sets the
// one kind it owns. Without it, a session's flags outlive the session: the next ordinary game inherits
// them and plays under the previous mode's rules. See the header note (B25).
void SessionLifecycle::beginExclusiveSession()
{
    game.tournamentActive_ = false;
    game.dailyActive_ = false;
    game.dailyComplete_ = false;
    game.dailyPractice_ = false;
    game.dailyDateKey_.clear();
    game.dailyNet_ = 0;
    game.importedActive_ = false;
    game.importedCode_.clear();
    // B6b (IDEAS.md #7, B25's rule): an armed challenge is a SESSION-SCOPED preference -- a
    // constraint the seat plays under, chosen for this session's shoes. A preference set on one
    // entry must be cleared on EVERY other entry, and this is the single place that does it: without
    // this line an armed constraint leaks into the Daily (whose fixed rule set is what makes its
    // streak mean anything), into the Tournament, into the trainer and into an imported shoe.
    // Deliberately NOT cleared at a shoe boundary -- the constraint stays armed across shoes inside
    // one open play window, which is what a streak of met shoes is.
    game.disarmChallenge();
    // A guest session's non-persisting flag is a SESSION KIND, and it dies with the session. Every
    // entry point that builds a table calls this first, so an ordinary game started after an imported
    // one cannot inherit persistsProgress() == false and silently stop saving the player's career --
    // the B25 failure shape exactly, one field over. The Daily's seat is ephemeral for the same
    // reason; this flag is the generalisation of it (rule 5).
    game.persistsProgress_ = true;
    // A5 Seam 2 (the "State field reset graphView" case): HUDState::graphView is the same shape as every
    // other session-scoped preference -- written by Game::cycleGraphView() and cleared by nothing -- so a
    // second session inherited the first one's session-wide charts. This is the B25 shape, one field over:
    // a preference set on entry must be cleared on EVERY other entry, and beginExclusiveSession() is the
    // single place that does it. The HUD mirrors the same preference per pane (three independent flags),
    // so resetting one without the other is half a fix -- both go back to per-shoe here.
    // Deliberately NOT reset in Game::resetShoeAnalytics(): the documented contract is that the view
    // persists across shoes inside one open play window.
    game.hudState.graphView = HUDState::GraphViewMode::Shoe;
    game.hud.setAllGraphScope(false);
}

void SessionLifecycle::startNewGame()
{
    Logger::info("Starting new game");

    // Remember what was just chosen before the profile is re-read below
    game.rememberTableSettings();

    // An ordinary game owns no session kind, so clearing is the whole job. This is the line that was
    // missing for tournaments (B25).
    beginExclusiveSession();

    game.players.clear();

    // Human player - always first. The name is a placeholder: Player's loading constructor adopts the persisted
    // profile name, and the name-entry screen collects it on first startup.
    game.players.push_back(Player(Constants::DEFAULT_PLAYER_NAME));

    for (int i = 0; i < GameConfig::NPC_COUNT && i + 1 < game.playerCount; i++)
    {
        const auto& cfg = GameConfig::NPC_CONFIGS[i];
        // Fresh in-memory NPC: no disk read, no JSON parse, no persistence. The human player above loads the real profile.
        game.players.push_back(Player(cfg.name, cfg.bankroll));
        game.players[i + 1].setBettingStrategy(static_cast<BettingStrategy>(cfg.strategy), cfg.baseBet);
        Logger::info() << game.players[i + 1].getName() << " starts with $" << cfg.bankroll
                       << " using " << cfg.strategy << " strategy";
    }

    auto profile = game.players[0].getProfile();

    game.deck.create(game.gameRules_.numDecks);
    game.deck.shuffle();
    game.currentShoeRecord.shoeDecks = game.deck.shoeDecks();
    game.currentShoeRecord.shuffleSeed = game.deck.shuffleSeed();
    game.currentShoeRecord.shoeCardCount = static_cast<int>(game.deck.size());
    game.currentShoeRecord.rounds.clear();
    game.currentShoeRecord.mode = ShoeMode::Regular;   // ordinary play: the only mode that feeds career stats

    // A brand-new shoe: every per-shoe readout starts from zero
    // reflect only this shoe. (The bankroll itself is deliberately kept: it is the one value that persists.)
    game.resetShoeAnalytics();
    game.sessionCumulativeWinLoss = 0;
    game.handActions.clear();
    game.handActions.resize(1);
    game.handDeviations_.clear();
    game.handDeviations_.resize(1);
    game.advisorFeedback = AdvisorFeedback::None;
    game.advisorAction = 0;
    game.dealer.clear();
    game.players[0].resetRound(0);
    game.nextRound();

    game.appMode = AppMode::Playing;
}

// Feature: restore saved table settings (player count / speed / counting style + custom rules) from the human seat's profile onto
// live state. The profile's fields already carry defaults for legacy files
// changed a rule and it was persisted additively. Delegates verbatim; only reads/writes Game state.
void SessionLifecycle::applySavedTableSettings()
{
    if (game.players.empty())
        return;

    const PlayerProfile profile = game.players[0].getProfile();

    // setPlayerCount clamps to [1,6]
    game.setPlayerCount(profile.preferredPlayerCount);

    // An int read off disk can be anything
    switch (static_cast<GameSpeed>(profile.preferredSpeed))
    {
    case GameSpeed::Fast:
    case GameSpeed::Normal:
    case GameSpeed::Slow:
    case GameSpeed::AutoPlay:
    case GameSpeed::Hyper:
    case GameSpeed::Gamer:
        game.gameSpeed = static_cast<GameSpeed>(profile.preferredSpeed);
        break;
    default:
        game.gameSpeed = GameSpeed::Normal;
        break;
    }

    switch (static_cast<BasicStrategy::CountingStyle>(profile.preferredCountingStyle))
    {
    case BasicStrategy::CountingStyle::HI_LO:
    case BasicStrategy::CountingStyle::REKO:
        game.countingStyle = static_cast<BasicStrategy::CountingStyle>(profile.preferredCountingStyle);
        break;
    default:
        game.countingStyle = BasicStrategy::CountingStyle::REKO;
        break;
    }

    // restore the saved table rules. The profile's GameRules already carries defaults for
    // legacy files, so this is a clean no-op unless the player
    game.gameRules_ = profile.gameRules;

    Logger::info() << "Restored table settings: " << game.playerCount << " players, "
                   << BasicStrategy::countingStyleName(game.countingStyle) << " counting.";
}

// Feature: stamp the current table choices (player count / speed / counting style + sound prefs + custom rules) back into the human
// seat's profile so they survive the session. Called at every existing save point, so no extra I/O. Written as SFML-unit ints to
// mirror preferredSpeed; additive schema unchanged for profiles saved before custom rules. Delegates verbatim.
void SessionLifecycle::rememberTableSettings()
{
    if (game.players.empty())
        return;

    PlayerProfile profile = game.players[0].getProfile();
    profile.preferredPlayerCount = game.playerCount;
    profile.preferredSpeed = static_cast<int>(game.gameSpeed);
    profile.preferredCountingStyle = static_cast<int>(game.countingStyle);
    // persist sound + music prefs alongside the other table settings (called at every existing save point,
    // so no extra I/O). Written as SFML-unit ints to mirror preferredSpeed.
    profile.preferredSoundVolume = static_cast<int>(game.sound_.settings().soundVolume);
    profile.preferredMusicVolume = static_cast<int>(game.sound_.settings().musicVolume);
    profile.preferredMuted = game.sound_.isMuted();
    // stamp the live table rules onto the profile so they survive the session, written on
    // every existing save point (no extra I/O). Additive schema: unchanged for profiles saved before custom rules.
    profile.gameRules = game.gameRules_;
    game.players[0].updateProfile(profile);
    game.saveProgress();
}

// =============================================================================
// Daily Challenge
// =============================================================================

// Static "now" in epoch seconds. Kept out of the streak logic (PlayerProfile takes the epoch as a
// parameter) so the state machine stays testable with fabricated dates; this is the only place the
// Daily reads a clock.
static long long dailyNowEpochSeconds()
{
    return static_cast<long long>(
        std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count());
}

void SessionLifecycle::startDailySession(const std::string& dateKey, bool practice)
{
    const unsigned long long seed = Daily::seedForDateKey(dateKey);

    beginExclusiveSession();

    game.dailyActive_ = true;
    game.dailyComplete_ = false;
    game.dailyPractice_ = practice;
    game.dailyDateKey_ = dateKey;
    game.dailyNet_ = 0;

    // The fixed rule set, applied to LIVE session rules. Comparison is meaningless if two players run
    // different rules, so the player's custom rules are ignored here. Safe to overwrite gameRules_
    // because the seat below is ephemeral: rememberTableSettings() stamps gameRules_ into the profile
    // at every save point, and that in-memory profile is discarded with the seat, never written.
    game.gameRules_ = Daily::dailyRules();

    game.players.clear();
    // One seat: the Daily is a solo race against the shoe, not a table. The name is a placeholder --
    // Player's loading constructor adopts the persisted profile name, exactly as in startNewGame.
    game.players.push_back(Player(Constants::DEFAULT_PLAYER_NAME));
    game.players[0].setPersistable(false);
    game.players[0].setBankroll(Daily::kStartingBankroll);

    // A shoe seeded from the date. Portable across standard libraries because Deck's shuffle is
    // program-defined (see CONTEXT.md "Shuffle determinism") -- which is the entire premise of a Daily.
    game.deck.create(game.gameRules_.numDecks);
    game.deck.shuffleWithSeed(seed);
    game.currentShoeRecord.shoeDecks = game.deck.shoeDecks();
    game.currentShoeRecord.shuffleSeed = game.deck.shuffleSeed();
    game.currentShoeRecord.shoeCardCount = static_cast<int>(game.deck.size());
    game.currentShoeRecord.rounds.clear();
    game.currentShoeRecord.mode = ShoeMode::DailyChallenge;
    // The date this shoe belongs to, so the recorded shoe pairs with the run's RESULT by date. The two
    // lists (dailyHistory, dailyShoes) are capped independently, so index correspondence is not a
    // pairing that survives a dropped entry.
    game.currentShoeRecord.dateKey = dateKey;

    game.resetShoeAnalytics();
    game.sessionCumulativeWinLoss = 0;
    game.handActions.clear();
    game.handActions.resize(1);
    game.handDeviations_.clear();
    game.handDeviations_.resize(1);
    game.advisorFeedback = AdvisorFeedback::None;
    game.advisorAction = 0;
    game.dealer.clear();
    game.players[0].resetRound(0);
    game.nextRound();

    // Mark the shoe STARTED on the career profile. The one-attempt gate keys on the day the shoe
    // began, not the day it ends, so a player who crosses midnight mid-shoe finishes the shoe they
    // started instead of being handed a new one; and a quit mid-shoe resumes the same seed.
    const std::string path = Player::savePath();
    PlayerProfile career = PlayerProfile::load(path);
    career.beginDailyShoe(dateKey, dailyNowEpochSeconds(), seed);
    career.save(path);

    game.appMode = AppMode::Playing;

    Logger::info() << "Daily Challenge " << dateKey << (practice ? " (practice)" : "") << ": "
                   << game.gameRules_.numDecks << "-deck shoe, seed " << seed << ", "
                   << Daily::kStartingBankroll << " chips.";
}

// =============================================================================
// Shoe codes (IDEAS.md #4 milestone 2b)
// =============================================================================

// The Daily's shape with the Daily's bookkeeping removed. Every decision -- what a code may describe,
// what a guest session may carry, what it may never touch -- is made in shoeimport::prepare() and
// headless-tested there; this function only APPLIES the result. Compare startDailySession(): the
// Daily overwrites gameRules_ with the fixed rule set and stamps the shoe STARTED on the career file
// so the one-attempt gate can book the run. An import does the first (the sender's rules, not the
// importer's -- comparison is meaningless otherwise) and must never do the second: a guest shoe is not
// an attempt at anything, and it has no commit path at all.
void SessionLifecycle::startImportedSession(const shoeimport::Setup& setup)
{
    Logger::info() << "Loading shoe code: " << setup.decks << "-deck shoe, seed " << setup.seed
                   << ", " << setup.players << " seats, " << setup.startingBankroll << " chips.";

    // Clears every session-kind flag and restores persistsProgress_ (B25 + rule 5), then this session
    // sets the two it owns.
    beginExclusiveSession();
    game.importedActive_ = true;
    game.importedCode_ = setup.code;

    // Rule 5: a guest session cannot write. Gates the write path, the in-memory history path and the
    // achievement path -- gating the write alone is not enough (see Game::persistsProgress()'s note).
    game.setPersistsProgress(setup.persistsProgress);

    // The SENDER's rule set, applied to live session rules. Safe to overwrite gameRules_ because the
    // seat below is ephemeral: rememberTableSettings() stamps gameRules_ into the profile at every
    // save point, and that in-memory profile is discarded with the seat, never written.
    game.gameRules_ = setup.rules;
    game.setPlayerCount(setup.players);
    game.countingStyle = static_cast<BasicStrategy::CountingStyle>(setup.countingStyle);

    game.players.clear();
    // One seat for the human; the sender's seat count fills the rest with the ordinary NPC roster, so
    // a 4-seat code plays at a 4-seat table. The name is a placeholder -- Player's loading constructor
    // adopts the persisted profile name, exactly as in startNewGame -- and setPersistable(false) is
    // what keeps all of it off disk.
    game.players.push_back(Player(Constants::DEFAULT_PLAYER_NAME));
    game.players[0].setPersistable(false);
    game.players[0].setBankroll(setup.startingBankroll);
    for (int i = 0; i < GameConfig::NPC_COUNT && i + 1 < game.playerCount; ++i)
    {
        const auto& cfg = GameConfig::NPC_CONFIGS[i];
        game.players.push_back(Player(cfg.name, cfg.bankroll));
        game.players[i + 1].setBettingStrategy(static_cast<BettingStrategy>(cfg.strategy), cfg.baseBet);
    }

    // The shoe, rebuilt from the code's decks + seed. Deck's shuffle is program-defined (CONTEXT.md
    // "Shuffle determinism"), which is the entire premise of a code: same seed, same shoe, every
    // machine. The record is stamped with the shoe's ORIGINAL card count, which is what a code
    // describes -- a friend plays the same order from the start, not from the sender's third hand.
    game.deck.create(setup.decks);
    game.deck.shuffleWithSeed(setup.seed);
    game.currentShoeRecord = {};
    game.currentShoeRecord.shoeDecks = game.deck.shoeDecks();
    game.currentShoeRecord.shuffleSeed = game.deck.shuffleSeed();
    game.currentShoeRecord.shoeCardCount = static_cast<int>(game.deck.size());
    game.currentShoeRecord.rounds.clear();
    // The guest tag: PlayerProfile::addShoeRecord() routes ShoeMode::Imported to NOTHING, so this
    // record can reach no history list and feed no stat -- including the Daily's, which is what makes
    // an imported shoe structurally un-bookable as a Daily attempt.
    game.currentShoeRecord.mode = setup.recordMode;

    game.resetShoeAnalytics();
    game.sessionCumulativeWinLoss = 0;
    game.handActions.clear();
    game.handActions.resize(1);
    game.handDeviations_.clear();
    game.handDeviations_.resize(1);
    game.advisorFeedback = AdvisorFeedback::None;
    game.advisorAction = 0;
    game.dealer.clear();
    game.players[0].resetRound(0);
    game.nextRound();

    game.appMode = AppMode::Playing;
}

void SessionLifecycle::commitDailyResult(const Daily::DailyResult& result, const ShoeRecord& shoe)
{
    // Read-modify-write of the career file. Deliberately NOT a seat save: the Daily seat is ephemeral
    // and cannot write, and this path touches the Daily fields only -- career bankroll, stats, history
    // and achievements on disk are left exactly as they were.
    const std::string path = Player::savePath();
    PlayerProfile career = PlayerProfile::load(path);
    career.commitDailyResult(result, dailyNowEpochSeconds());
    // The record carries mode == DailyChallenge, so addShoeRecord() routes it to the Daily history and
    // it can never reach longHistory, which is what career stats are derived from.
    career.addShoeRecord(shoe);
    career.save(path);

    const ModeStats& stats = career.dailyModeStats();
    Logger::info() << "Daily " << result.dateKey << (result.practice ? " (practice)" : "") << " booked: net "
                   << result.net << ", streak " << career.dailyStreak << ", best " << career.dailyBest
                   << "; shoes " << stats.shoesPlayed << ", best bankroll " << stats.bestBankroll
                   << ", most hands won " << stats.mostHandsWon << ".";
}

void SessionLifecycle::commitTournamentShoe(const ShoeRecord& shoe, int finishedStage, bool completed)
{
    const std::string path = Player::savePath();
    PlayerProfile career = PlayerProfile::load(path);
    career.addShoeRecord(shoe);   // mode == Tournament -> tournament history, never career stats
    career.tournamentStats.bestFinish = std::max(career.tournamentStats.bestFinish, finishedStage);
    if (completed)
        career.tournamentsCompleted += 1;
    career.save(path);

    const ModeStats& stats = career.tournamentModeStats();
    Logger::info() << "Tournament stage " << finishedStage << " shoe recorded"
                   << (completed ? " (run complete)" : "") << ": shoes " << stats.shoesPlayed
                   << ", best bankroll " << stats.bestBankroll << ", most hands won " << stats.mostHandsWon
                   << ", best finish " << stats.bestFinish << ", runs completed "
                   << career.tournamentsCompleted << ".";
}

