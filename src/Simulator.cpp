// B4b — the Simulator module: the run body behind include/Simulator.hpp (IDEAS.md #2).
//
// There is no second RNG engine and no parallel game engine here (rule 3): every shuffle goes through
// Deck::shuffleWithSeed, reached through Game::startNewShoeWithSeedForTest, and the only randomness in
// this file is the arithmetic that derives a shoe's seed from the run's seed. There is no second
// betting seam either (rule 7): every wager is priced by the BetPolicy seam B4a shipped and handed to
// Hand::setBet exactly the way src/RoundEngine.cpp:52-57 and src/InputHandler.cpp:1428 do.
//
// The whole run is gated by ONE predicate (rule 5): Game::setPersistsProgress(false), applied to every
// headless Game BEFORE anything runs, which turns the write path, the history path and the achievement
// path off together. Nothing here sets a tighter autosave cadence and nothing here calls
// Player::setPersistable — that flag is a sibling, not a substitute. The test that ships with the gate
// is tests/test_simulator.cpp: a run leaves the saved profile byte-identical.
//
// Results are ephemeral (rule 6): no schema change, no profile field, no "simulations" array.

#include "Simulator.hpp"

#include "BasicStrategy.hpp"
#include "BetPolicy.hpp"
#include "Constants.hpp"
#include "Game.hpp"
#include "GameRules.hpp"
#include "Logger.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <map>
#include <memory>
#include <thread>
#include <vector>

namespace sim
{

// ---------------------------------------------------------------------------
// The policy the run prices bets with. Built once per run and reused for every hand: the seam is pure
// (same arguments, same answer), so one instance is all the run needs. policyArgument selects the
// constructor argument the id names — Flat's stake, Kelly's fraction (as a percent so the config stays
// integral), RekoRamp's unit. 0 means the shipped default, which is what the Lab's header prints.
// ---------------------------------------------------------------------------
static std::unique_ptr<BetPolicy> makePolicy(const SimConfig& config)
{
    switch (config.policy)
    {
    case BetPolicyId::Kelly:
    {
        const float fraction = config.policyArgument > 0
                                  ? static_cast<float>(config.policyArgument) / 100.0f
                                  : GameConfig::KELLY_FRACTION;
        return std::make_unique<Kelly>(fraction);
    }
    case BetPolicyId::RekoRamp:
        return std::make_unique<RekoRamp>(config.policyArgument);
    case BetPolicyId::BasicStrategyNoCount:
        return std::make_unique<BasicStrategyNoCount>();
    case BetPolicyId::Flat:
        break;
    }
    return std::make_unique<Flat>(config.policyArgument);
}

// The seed a shoe is dealt from: the run's seed with the shoe's index folded in. One expression, so a
// run is reproducible from its own seed alone — the simlabSeedFor shape at src/Game.cpp:612, reduced to
// the one axis a sequential run has (the shoe index).
static unsigned long long shoeSeedFor(unsigned long long baseSeed, std::size_t shoeIndex)
{
    return baseSeed ^ (static_cast<unsigned long long>(shoeIndex) * kShoeSeedStride);
}

// ---------------------------------------------------------------------------
// One hand, driven the way the shared headless drivers do (src/DecisionFork.cpp:230-295,
// tests/test_persists_progress.cpp:62): begin the round, price the wager through the seam, hand it to
// the seat, confirm it, stand, then drive the round machine to settlement.
//
// Returns false when the seat can no longer post the table floor — the run's ruin condition. A shoe
// end is NOT reported here: Deck::draw() guards both empty cases (src/Deck.cpp:165-185), so a long
// soak ends the shoe instead of crashing, and the caller detects the boundary from the shoe's card
// count / the generation counter and continues with the next derived seed.
// ---------------------------------------------------------------------------
// What one driven hand did. Three outcomes, and they are NOT two: a seat that cannot post
// (ruin) and a round that will not settle (stuck) need different words in the result, because
// the caller books money for one, counts a ruin for the other, and books NOTHING for the third.
enum class HandResult { Settled, Ruin, Stuck };

// The seat's whole board, counted from the hands themselves. The driver needs progress measured
// across EVERY hand a seat holds, because Player::currentHand never advances and a split appends
// to the vector -- so a per-hand pointer captured before an action can be the wrong thing to
// read after it. These two re-read the vector, which is what makes the no-progress guard sound.
std::size_t seatCardCount(const Player& seat)
{
    std::size_t n = 0;
    for (const Hand& h : seat.hands)
        n += h.size();
    return n;
}

int seatUnfinished(const Player& seat)
{
    int n = 0;
    for (const Hand& h : seat.hands)
        if (!h.isFinished())
            ++n;
    return n;
}

static HandResult playOneHand(Game& game, const GameRules& rules, const BetPolicy& policy,
                              long long& wagerOut, long long& actionOut)
{
    Player& seat = game.testPlayer(0);
    const long long bankrollStart = seat.getBankroll();
    long long maxAction = 0;
    bool sawBJ = false, splitSeen = false, doubleSeen = false;

    if (seat.getBankroll() < Constants::MINIMUM_BET)
        return HandResult::Ruin; // below the table floor: the seat cannot post, so this game is ruined

    // Price the wager with the injected policy, exactly the seam's consumer form: the live true count,
    // the seat's own bankroll as both the sizing input and the third clamp, and the table's limits.
    const int wager = policy.betFor(game.activeTrueCount(), seat.getAvailableBankroll(),
                                   Constants::MINIMUM_BET, Constants::MAXIMUM_BET);

    // The three boundaries, in the order the seam documents them (BetPolicy.hpp:59): the clamp floors
    // to MINIMUM_BET, caps to MAXIMUM_BET and caps to the bankroll last. Game::confirmBet re-checks
    // the felt floor and the escrow, so a wager that reaches the seat is inside all three.
    // The three boundaries, in the order the seam documents them (BetPolicy.hpp:59): the clamp floors
    // to MINIMUM_BET, caps to MAXIMUM_BET and caps to the bankroll last. Game::confirmBet re-checks
    // the felt floor and the escrow, so a wager that reaches the seat is inside all three — and a
    // wager that does NOT reach it is a seat that cannot post, which is the ruin condition.
    game.nextRoundForTest();
    seat.hands[0].setBet(wager);
    game.confirmBet();

    if (seat.hands[0].getBet() != wager)
        return HandResult::Ruin; // the table refused the bet: the seat cannot post, so this game is ruined

    wagerOut = wager;

    // A real shuffled shoe offers insurance whenever the dealer's up-card is an ace, and the insurance
    // loop is a state of its own (RoundState::OfferInsurance) that the round machine will not leave
    // without an answer. The sim declines every time: insurance is a side wager of its own, and pricing
    // it is a later round's question, not one this run answers with the main-hand policy.
    for (int i = 0; i < 8 && game.roundStateForTest() == RoundState::OfferInsurance; ++i)
        game.declineInsurance();

    // Play the hand with the app's OWN chart -- BasicStrategy, the module the Practice Tool and
    // the trainer use -- not a standing stub. Always standing measures a ~-12% edge (measured
    // 2026-11-22: -12.37% over a seeded 20,000-hand flat run), while the convergence case
    // measures the GAME's house edge, Constants::BASE_PLAYER_EDGE_PERCENT, which the header
    // documents as "about -0.5% for basic strategy". A stub that never hits makes that test
    // assert the stub, not the game. Rule 21: the app's seam, no second engine, no second
    // decision table.
    // 512, not 64: a seat that splits twice holds three hands, and every one of them is played
    // card by card inside this loop. A guard that expires mid-turn leaves a hand unfinished,
    // waiting on input that will never come.
    int guard = 0;
    for (; guard < 512; ++guard)
    {
        const std::size_t cardsBefore = seatCardCount(seat);
        const int unfinishedBefore = seatUnfinished(seat);
        const RoundState rs = game.roundStateForTest();
        // The total at risk on the table, as a running MAX. A double raises `hand.getBet()` to
        // 2x and a split appends a seat carrying its own bet, both mid-hand, and nothing lowers
        // the total before settlement — so the peak is the true action for the hand. `wagered`
        // is the sum of these, which is the edge's denominator: counting only the initial stake
        // flatters the edge by the whole double/split volume.
        {
            long long act = 0;
            for (const Hand& h : seat.hands) act += h.getBet();
            if (act > maxAction) maxAction = act;
            if (seat.hands.size() > 1) splitSeen = true;
            for (const Hand& h : seat.hands)
                if (h.isBlackjack()) sawBJ = true;
        }
        bool acted = false;

        if (rs == RoundState::OfferInsurance)
        {
            game.declineInsurance();
        }
        else if (rs != RoundState::PlayerTurn)
        {
            break; // the seat's turn is over: bust, stood, doubled, surrendered, or the dealer's
        }
        else if (seat.currentHand >= 0 &&
                 static_cast<std::size_t>(seat.currentHand) < seat.hands.size() &&
                 !seat.hands[seat.currentHand].isFinished())
        {
            // The hand to ask the chart about is the ENGINE's active hand: Game::hit()/stand()
            // act on activeHand(), which is players[activePlayerIndex].hands[currentHand], and
            // RoundEngine owns that index -- it skips finished hands (src/RoundEngine.cpp:105)
            // and deals/auto-finishes a split hand (RoundEngine.cpp:127-145). Asking the chart
            // about any other hand computes a decision for one hand and applies it to another.
            Hand& seatHand = seat.hands[seat.currentHand];
            const Hand& dealerHand = game.testDealer();
            const bool isPair = seatHand.size() == 2 &&
                                seatHand.getCard(0).getBlackjackValue() ==
                                    seatHand.getCard(1).getBlackjackValue();
            const char action = BasicStrategy::getRecommendedAction(
                rules, seatHand.getValue(), dealerHand.getDealerUpCard().getBlackjackValue(),
                seatHand.isSoft(), isPair,
                isPair ? seatHand.getCard(0).getBlackjackValue() : 0);

            // A chart action is only worth asking for when the table can honour it: a double is
            // a two-card hand with the stake to cover it, a split needs the pair AND the
            // bankroll for the second seat, a surrender is a two-card hand. All three report
            // false when they cannot run, and the fall-back is the chart's own next preference
            // -- hit -- never a silent stand, which is what would rebuild the -12% stub.
            acted = true;
            if (action == 'D' && seatHand.size() == 2 && game.doubleDown())
                continue;
            if (action == 'P' && isPair && game.split())
                continue; // split appends to seat.hands: re-derive the active hand next round
            if (action == 'R' && seatHand.size() == 2 && game.surrender())
                continue;
            if (action == 'S')
                game.stand();
            else
                game.hit(); // 'H', and the fall-back for a D/P/R the table refused
        }
        else
        {
            // The engine is sitting on a CLOSED hand -- a stood hand 0 with a split hand 1
            // behind it, a bust, an auto-finished split ace. RoundEngine advances currentHand
            // inside its own tick, so the driver TICKS here rather than breaking: breaking
            // leaves hand 1 unfinished and waiting for input that never comes, which is what
            // stopped every seeded run at hand 13 (measured: 2 hands, 1 unfinished, stuck on
            // roundState PlayerTurn).
            game.advanceTurnState(100.0f);
        }

        // NO-PROGRESS GUARD. Progress is CARDS and UNFINISHED-HANDS together, because a stand
        // adds no card -- it only sets isFinished -- so counting cards alone calls every stand
        // "no progress" (measured 2026-11-22: the driver force-stood a hand that had just been
        // stood, then broke, leaving hand 1 of a split seat unfinished and the round stuck on
        // PlayerTurn). A split hand takes exactly one card and refuses a hit; a seat with no
        // bankroll refuses a double. When an action moves neither number, stand is the only
        // action that CLOSES a hand -- and when even that moves neither, nothing available
        // here can advance the round, so stop rather than spin into the guard.
        if (acted && seatCardCount(seat) == cardsBefore &&
            seatUnfinished(seat) == unfinishedBefore)
        {
            game.stand();
            if (seatCardCount(seat) == cardsBefore &&
                seatUnfinished(seat) == unfinishedBefore)
                break;
        }
        else if (!acted && rs == RoundState::PlayerTurn &&
                 game.roundStateForTest() == RoundState::PlayerTurn &&
                 seatCardCount(seat) == cardsBefore &&
                 seatUnfinished(seat) == unfinishedBefore)
        {
            break; // the tick moved nothing and there is no hand to act on: do not spin
        }
    }

    // Drive the round to settlement. A large delta advances the dealer-turn reveal-pacing timers every
    // frame (they elapse on Game::deltaTime, a member, NOT the tick argument), so the dealer draws or
    // stands and evaluateHands() completes in finite time. Bounded so a stuck state cannot spin forever.
    // The bound is 2,000, NOT the 200 this module shipped with: a chart-driven round can split into
    // four hands, and every split hand is dealt, played and settled inside this loop. A bound that
    // expires mid-DealerTurn leaves the round UNSETTLED, and the caller books the seat's bankroll
    // from a round that has not paid out -- which is what made two identical seeded runs disagree
    // from the third sample on (measured 2026-11-22: net 430 vs 575 over the same seed).
    game.deltaTime = 100.0f;
    for (int i = 0; i < 2000; ++i)
    {
        const RoundState rs = game.roundStateForTest();
        if (rs == RoundState::OfferInsurance)
        {
            game.declineInsurance();
            continue;
        }
        if (rs == RoundState::PlayerTurn || rs == RoundState::DealerTurn)
        {
            game.advanceTurnState(100.0f);
            continue;
        }
        // The hand's TOTAL action: the initial stake plus every double and every split seat
        // that reached the table. `hand.getBet()` is raised to 2x by doubleDown() and each
        // split hand carries its own bet, so summing the seat's bets is the true amount at
        // risk. A running MAX over the play loop, because a double/split raises the total
        // mid-hand and nothing lowers it before settlement.
        actionOut = maxAction;
        return HandResult::Settled; // the round LEFT the turn states: it settled, and the bankroll is real
    }
    // The bound expired with the round still in a turn state. That is not a settled hand, and
    // booking it is how a seeded run becomes unreproducible: the caller stops the run and says
    // so, instead of adding a mid-round number to the aggregate.
    Logger::warn() << "Simulator: round would not settle -- roundState="
                      << static_cast<int>(game.roundStateForTest())
                      << " gameState=" << static_cast<int>(game.gameStateForTest())
                      << " activePlayer=" << game.activePlayerIndexForTest()
                      << " players=" << game.playersForTest().size()
                      << " currentHand=" << seat.currentHand
                      << " seatHands=" << seat.hands.size()
                      << " unfinished=" << seatUnfinished(seat)
                      << " guardExhausted=" << (guard >= 512);
    return HandResult::Stuck;
}

// The percentiles of the final bankroll across the run's shoes, over the fixed set. Linear
// interpolation between neighbours, so a run of one shoe still answers every percentile.
// The set arrives BY VALUE: the function sorts it, and sorting a const reference is a compile
// error -- the copy is the sort buffer, and the caller's own vector stays ordered as dealt.
static std::vector<double> percentileFan(std::vector<long long> values)
{
    std::vector<double> out;
    if (values.empty())
        return out;

    std::sort(values.begin(), values.end());
    for (const int pct : kPercentilePercentages)
    {
        const double position =
            static_cast<double>(values.size() - 1) * static_cast<double>(pct) / 100.0;
        const std::size_t lower = static_cast<std::size_t>(position);
        const std::size_t upper = std::min(lower + 1, values.size() - 1);
        const double weight = position - static_cast<double>(lower);
        out.push_back(static_cast<double>(values[lower]) * (1.0 - weight) +
                      static_cast<double>(values[upper]) * weight);
    }
    return out;
}

// ---------------------------------------------------------------------------
// Prepare the run. The result carries its own identity (rule 1/3: a run is its seed, and the seed is
// printed WITH the result), so a SimResult can be argued about or re-run without its config.
// ---------------------------------------------------------------------------
void Simulator::beginRun(const SimConfig& config)
{
    config_ = std::make_unique<SimConfig>(config);
    policy_ = makePolicy(config);

    result_ = SimResult{};
    result_.seed = config.seed;
    result_.decks = config.decks;
    result_.startingBankroll = config.startingBankroll;
    result_.policy = config.policy;
    result_.policyArgument = config.policyArgument;
    result_.sampleStride = config.sampleStride;
    result_.chunkHands = config.chunkHands;
    result_.handsPerHour = config.handsPerHour;
    result_.stop = StopReason::Exhausted;
    result_.peak = config.startingBankroll;
    result_.finalBankroll = config.startingBankroll;

    shoeEndBankrolls_.clear();
    handsSinceSample_ = 0;
    shoeIndex_ = 0;
    // settledNet_ is the closed part of the run's bankroll and is read on EVERY hand, so a run
    // that inherits the previous run's total reports a net the seed never produced. It was the
    // one member this reset missed.
    settledNet_ = 0;
    finished_ = false;
    games_.clear();
}

// ---------------------------------------------------------------------------
// The run body. One worker thread, N headless Games SEQUENTIALLY: the vector holds the live engine
// only, and a finished shoe's engine is retired at the shoe boundary rather than moved — Game is
// non-movable, which is why the container is a vector of owning pointers at all (the DecisionFork
// shape this module copies). `chunkLimit` is how many hands this call may settle; the synchronous
// runAll() asks for the whole cap, the chunked start()/step() path asks for kChunkHands at a time
// so the screen can poll between calls.
// ---------------------------------------------------------------------------
void Simulator::runChunk(std::size_t chunkLimit)
{
    const SimConfig& config = *config_;
    SimResult& out = result_;
    long long settledNet = 0;
    // Hands settled by THIS call. `chunkLimit` is the cap the caller asked for; the loop returns
    // at the boundary so the screen can poll progress between calls. std::size_t to match
    // chunkLimit -- a signed counter there is a sign-compare on every hand.
    std::size_t settled = 0;

    while (true)
    {
        // --- Start the next shoe: a fresh headless engine behind the one gate. ---
        // A fresh Game is a fresh session, which is what the per-shoe analytics already assume:
        // resetShoeAnalytics() zeroes the series at every boundary, and nothing here reaches into
        // Game's Lab members.
        games_.clear();
        games_.push_back(std::make_unique<Game>(true));
        Game& game = *games_.front();
        game.setPersistsProgress(false); // the whole gate, set before anything runs

        GameRules rules;
        rules.numDecks = config.decks;
        game.setGameRulesForTest(rules);

        const unsigned long long seed = shoeSeedFor(config.seed, shoeIndex_);
        game.startNewShoeWithSeedForTest(seed);
        game.startTestRound(1); // seats the human through the in-memory NPC constructor: no disk
        game.testPlayer(0).setBankroll(static_cast<int>(config.startingBankroll));
        ++out.games;

        // The boundary the engine took, read from its own signals.
        const int generationAtStart = game.shoeGenerationForTest();

        // --- Deal the shoe until it ends or a stop condition fires. ---
        while (true)
        {
            if (config.hands != 0 && out.hands >= config.hands)
            {
                out.stop = StopReason::Hands;
                finished_ = true;
                return;
            }
            if (config.shoes != 0 && out.shoes >= config.shoes)
            {
                out.stop = StopReason::Shoes;
                finished_ = true;
                return;
            }
            if (settled >= chunkLimit)
                return; // the chunk boundary: the caller may poll progress now

            // PRE-HAND boundary check. The cut card sits 25 cards from the end, and the app's
            // rule is that a shoe ENDS at the cut card. The check that shipped runs only AFTER
            // a hand, so the driver kept dealing into a shoe with two cards left: the deck
            // emptied, Deck::handleEmptyDeck() reshuffled the unseen cards reseeded from the
            // operating-system RNG (src/Deck.cpp:139), and the run stopped being reproducible
            // (measured 2026-11-22: 70 OS reseeds inside one 2,000-hand run; the trace reads
            // deck=2 at hand 108, then deck=309 with the shoe generation bumped mid-shoe).
            // GameState::LastHand cannot serve here -- it is set during the deal and cleared at
            // the round reset, so the next hand always starts with it clear -- so the reserve is
            // read off the deck, the same number the deck wrote. A shoe ends at a round: the
            // hand that reached the cut card still finishes; the next one is not dealt.
            if (game.gameStateForTest() == GameState::LastHand ||
                game.shoeGenerationForTest() != generationAtStart ||
                game.deckSizeForTest() <= sim::kShoeEndReserveCards)
                break;

            long long wager = 0;
            long long action = 0;
            const HandResult played = playOneHand(game, rules, *policy_, wager, action);
            if (played == HandResult::Ruin)
            {
                // Ruin: the seat fell below the table floor. That is a stop condition, and the
                // game stops — the run does not try to play on with a bankrupt seat.
                out.stop = StopReason::Ruin;
                ++out.ruinCount;
                finished_ = true;
                return;
            }
            if (played == HandResult::Stuck)
            {
                // The round would not settle. Its bankroll is not a number that can be booked,
                // so NOTHING is added to the aggregate and the run stops with the reason named.
                // Silently booking it is what made two identical seeded runs disagree.
                out.stop = StopReason::Stuck;
                finished_ = true;
                return;
            }
            if (wager > 0)
            {
                // The DENOMINATOR of the edge is the money actually at risk, which is the
                // initial stake PLUS every double and every split seat that reached the
                // table. It used to add `wager` alone, so a run that doubled 9.6% of hands
                // and split 2.7% of them billed only 1.00 unit of an 1.137-unit hand: the
                // edge came out 13.7% too large. Measured 2026-11-23 over 20,000 seeded
                // hands of Flat(10): wagered 200,000 against a true action of 227,430,
                // which turned a +2.16% edge into +2.46%.
                out.wagered += (action > 0 ? action : wager);
                out.betDistribution[wager] += 1;
            }

            // The money. Each headless engine is one shoe, so the seat's bankroll is that shoe's;
            // the run's own bankroll is the SUM of the shoe results — the same running total the
            // peak/maxDrawdown pair is built from, so the aggregate and the drawdown cannot
            // disagree. settledNet is the closed part of that sum; the shoe in progress is added
            // to it on every hand, which is what makes the convergence series continuous across
            // a shoe boundary. A shoe's end is a stop condition of the shoe, not of the run.
            ++out.hands;
            ++settled;
            const long long seatBankroll = game.testPlayer(0).getBankroll();
            const long long openShoeNet =
                seatBankroll - static_cast<long long>(config.startingBankroll);
            const long long runBankroll =
                static_cast<long long>(config.startingBankroll) + settledNet_ + openShoeNet;
            out.net = runBankroll - static_cast<long long>(config.startingBankroll);
            out.finalBankroll = runBankroll;
            out.peak = std::max(out.peak, runBankroll);
            out.maxDrawdown = std::max(out.maxDrawdown, out.peak - runBankroll);

            // The convergence series, sampled every k hands (config.sampleStride).
            if (config.sampleStride != 0)
            {
                ++handsSinceSample_;
                if (handsSinceSample_ >= config.sampleStride)
                {
                    handsSinceSample_ = 0;
                    out.convergence.push_back(static_cast<double>(out.net));
                }
            }

            // A shoe end is a stop condition of the SHOE, not an error, and it is read from the
            // engine's OWN signals: Game::afterDraw sets GameState::LastHand the moment the cut
            // card is drawn ("Cut card reached. Last hand of shoe."), and resetShoeAnalytics()
            // bumps the generation counter at a boundary. Stopping here is what keeps the run
            // inside the seeded seam: dealing on past the cut card would fall through to
            // Deck::handleEmptyDeck -> reshuffleWithRemaining, whose continuation shoe is reseeded
            // from the OS (src/Deck.cpp:139) and would make the run unreproducible (rule 3).
            // The round that reached the cut card is allowed to finish — a shoe ends at a round.
            if (game.gameStateForTest() == GameState::LastHand ||
                game.shoeGenerationForTest() != generationAtStart)
                break;
        }

        // --- The shoe ran to its end: book it, then continue with the next derived seed. ---
        // The percentiles are taken over the FINAL bankroll of each shoe — the seat's own number,
        // which is what a "risk of ruin over N shoes" question asks.
        shoeEndBankrolls_.push_back(game.testPlayer(0).getBankroll());
        settledNet_ += game.testPlayer(0).getBankroll() -
                       static_cast<long long>(config.startingBankroll);
        ++out.shoes;
        ++shoeIndex_;
    }
}

// The derived headline numbers. The edge is per hand STAKED, not per hand dealt: the denominator is
// every wager the run actually placed, which is what makes a spread comparable to a flat stake.
// The real-time equivalent is hands at a STATED table rate (handsPerHour), never the sim's own
// wall clock — a sim that never pauses plays faster than a human, and the row says "estimated".
void Simulator::finishRun()
{
    const SimConfig& config = *config_;
    result_.realisedEdge = result_.wagered > 0
                             ? 100.0 * static_cast<double>(result_.net) /
                                   static_cast<double>(result_.wagered)
                             : 0.0;
    result_.riskOfRuin = result_.shoes > 0
                          ? 100.0 * static_cast<double>(result_.ruinCount) /
                                static_cast<double>(result_.shoes)
                          : 0.0;
    result_.percentiles = percentileFan(shoeEndBankrolls_);
    result_.realTimeEstimateSeconds =
        config.handsPerHour > 0
            ? 3600.0 * static_cast<double>(result_.hands) /
                  static_cast<double>(config.handsPerHour)
            : 0.0;
}

// The seed is printed WITH the result (rule 1/3: a run is its seed, and a result can only be
// argued about if it says which run produced it). ASCII only (U13) — the same line the Lab's
// surface renders, and this one may reach a text type through a later round.
void Simulator::printResult() const
{
    Logger::info() << "Simulator seed " << result_.seed << ", hands " << result_.hands
                   << ", shoes " << result_.shoes << ", realised edge " << result_.realisedEdge
                   << " percent, estimated real time " << result_.realTimeEstimateSeconds
                   << " seconds at " << result_.handsPerHour << " hands per hour.";
}

// ---------------------------------------------------------------------------
// Construction / destruction. The destructor is out-of-line because Game is only forward-declared
// in the header: a defaulted header destructor would need the complete type and would not compile.
// ---------------------------------------------------------------------------
Simulator::Simulator() = default;
Simulator::~Simulator() = default;

// The synchronous run: what the tests use, so no timing flake enters the suite.
SimResult Simulator::runAll(const SimConfig& config)
{
    beginRun(config);
    const std::size_t cap =
        config.hands != 0 ? config.hands : std::numeric_limits<std::size_t>::max();
    while (!finished_)
    {
        const std::size_t before = result_.hands;
        runChunk(cap);
        if (!finished_ && result_.hands == before)
            break; // no cap was configured and no shoe ended: the run cannot advance
    }
    finishRun();
    printResult();
    return result_;
}

// The chunked run for the screen: the worker thread runs the SAME chunk loop; step() lets the
// caller advance one chunk on the current thread instead (the tests use that path), and
// pollProgress() reads the live counters while the thread works.
void Simulator::start(const SimConfig& config)
{
    beginRun(config);
    const std::size_t chunk = config_->chunkHands;
    worker_ = std::make_unique<std::thread>([this, chunk] {
        while (!finished_)
        {
            const std::size_t before = result_.hands;
            runChunk(chunk);
            if (!finished_ && result_.hands == before)
                break;
        }
        finishRun();
        printResult();
    });
}

bool Simulator::step()
{
    if (!config_)
        return false;
    runChunk(config_->chunkHands);
    return !finished_;
}

SimResult Simulator::pollProgress()
{
    SimResult snapshot = result_;
    snapshot.convergence.clear(); // the series belongs to the worker while it runs
    snapshot.percentiles.clear();
    return snapshot;
}

SimResult Simulator::join()
{
    if (worker_)
    {
        worker_->join();
        worker_.reset();
    }
    return result_;
}

std::size_t Simulator::liveGamesForTest() const
{
    return games_.size();
}

} // namespace sim
