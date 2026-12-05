// B4b — the Simulator module: "run 50,000 hands with THESE rules and THIS bet spread — what actually happens?"
// (IDEAS.md #2, "The Simulation Lab (Monte Carlo)").
//
// Pure logic: no window type, no graphics-library type, no profile. This header is deliberately free of the
// graphics library's name (postcheck 3 greps the whole file for that substring and fails on a hit), which is
// why `Game` is only forward-declared here and held as std::unique_ptr<Game>, with the destructor defined
// out-of-line in the .cpp: a defaulted header destructor would need the complete type and would not compile.
// That is the shape DecisionFork's unique_ptr<Game> member ships — the pattern this module copies.
//
// CANONICAL RULE (ONE engine / ONE RNG; stated ONCE here -- every other file that needs it points
// at this block and does not restate it). This module points the EXISTING headless engine
// (Game(true)) at the question: there is no second RNG engine, no parallel game engine and no
// second betting seam anywhere that runs hands. Every shuffle goes through Deck::shuffleWithSeed
// via Game::startNewShoeWithSeedForTest, so a run is reproducible from its own seed alone; every
// wager is priced by the BetPolicy seam B4a shipped (rule 7: the aggregate is a plain struct a
// test reads, not a screen); and the whole run is gated by the ONE predicate
// Game::setPersistsProgress(false) (rule 5), which turns the write, history and achievement
// paths off together -- so a run leaves the saved profile byte-identical (rule 6: results are
// ephemeral, there is no schema change and no profile field here).

#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <thread>
#include <vector>

#include "BetPolicy.hpp"
#include "Constants.hpp"

class Game;

// The module's namespace. `sim` is the name every consumer writes; it mirrors `simlab` (B4c's surface)
// but is NOT that namespace — the surface owns the aggregate it DRAWS (RunSummary), this module owns the
// aggregate it RUNS (SimResult). SimLabSurface keeps simlab::fromResult as a commented stub:
// pointing the Lab at this run is a later round, so nothing here reaches into Game's Lab members.
namespace sim
{

// The betting axis this module consumes is B4a's, at global scope. Re-exported so `sim::BetPolicyId`
// is the spelling every consumer writes (the same re-export pattern include/DecisionFork.hpp uses for
// its own namespace), which is what keeps the Lab's config and this module on one policy list.
using ::BetPolicyId;

// ---------------------------------------------------------------------------
// Why a run stopped. A shoe end is NOT an error and not a stop on its own — it is counted and the next
// derived seed continues, until one of these fires.
enum class StopReason
{
    Hands,     // the hand cap fired
    Shoes,     // the shoe cap fired
    Ruin,      // a seat fell below the table floor and could not post
    Exhausted, // no cap was configured
    Stuck      // a round would not settle inside the drive bound. It is NOT ruin, and the
               // hand it stopped on is NOT booked: a round that has not paid out has no
               // bankroll to add, and booking one is what makes a seeded run unreproducible.
};

// ---------------------------------------------------------------------------
// What a run is. A run is its seed (rule 1/3): the same config and the same seed is the same run,
// on every machine, because every shuffle goes through the app's own seeded seam.
// ---------------------------------------------------------------------------
struct SimConfig
{
    unsigned long long seed = 0xB4B00001ULL; // the seed the convergence test pins (RESULT.md)
    std::size_t hands = 0;                // 0 means "no hand cap"
    std::size_t shoes = 0;                // 0 means "no shoe cap"
    int decks = Constants::NUM_DECKS;     // the shoe size, applied through GameRules::numDecks
    int startingBankroll = GameConfig::STARTING_BANKROLL;
    BetPolicyId policy = BetPolicyId::Flat;
    int policyArgument = 0; // Flat stake / Kelly fraction as a percent / Reko unit; 0 = the shipped default
    std::size_t sampleStride = 100;      // the convergence series is sampled every k hands
    std::size_t chunkHands = 250;        // the chunk the worker thread runs before the UI may poll
    int handsPerHour = 60;               // the table rate the real-time estimate is priced at
};

// ---------------------------------------------------------------------------
// What a run produced. This is the ONE thing the test reads, and the one thing a later round hands to
// simlab::fromResult. Every field is derived from the run above — nothing here is a screen concern.
// ---------------------------------------------------------------------------
struct SimResult
{
    // Identity: a run is its seed, and the seed is printed WITH the result.
    unsigned long long seed = 0;
    int decks = 0;
    int startingBankroll = 0;
    BetPolicyId policy = BetPolicyId::Flat;
    int policyArgument = 0;

    // What ran, and why it stopped.
    std::size_t hands = 0;
    std::size_t shoes = 0;
    std::size_t games = 0; // headless engine instances the run built (one per shoe, sequentially)
    StopReason stop = StopReason::Exhausted;
    std::size_t ruinCount = 0;

    // The money. net is the bankroll delta; peak/maxDrawdown are the running peak and its largest
    // deficit, the same pair the drawdown band is built from.
    long long net = 0;
    long long wagered = 0; // every stake the run actually placed — the edge's denominator
    long long peak = 0;
    long long maxDrawdown = 0;
    long long finalBankroll = 0;

    // The headline numbers, each derived from the run's own data.
    double realisedEdge = 0.0; // percent per hand, signed: 100 * net / wagered
    double riskOfRuin = 0.0;  // percent over the run's shoes

    // The plot's series: the bankroll delta sampled every sampleStride hands, and the fixed percentile
    // set of the FINAL bankroll across the run's shoes.
    std::vector<double> convergence;
    std::vector<double> percentiles;
    std::map<int, int> betDistribution; // wager -> frequency, the same shape ShoeAnalytics keeps

    // The run's own parameters, so a test can name the sampling and the estimate rather than infer it.
    std::size_t sampleStride = 0;
    std::size_t chunkHands = 0;
    int handsPerHour = 0;

    // The real-time equivalent: hands at a STATED table rate (hands ÷ handsPerHour), NOT the sim's own
    // wall clock. A sim that never pauses plays faster than a human, and the row says "estimated".
    double realTimeEstimateSeconds = 0.0;
};

// The fixed percentile set the fan chart is drawn from — final bankroll across the run's shoes.
// A fixed list, so the array's length and order are part of the contract, not of the data.
inline constexpr int kPercentilePercentages[] = {5, 25, 50, 75, 95};
inline constexpr std::size_t kPercentileCount = sizeof(kPercentilePercentages) / sizeof(int);

// The chunk the worker thread runs before the UI may poll progress. Named here so the test and the
// screen agree on it (the value RESULT.md records).
inline constexpr std::size_t kChunkHands = 250;

// The table rate the real-time estimate is priced at: hands dealt per hour at a live table. This is
// NOT the sim's own speed (simlab::kHeadlessHandSeconds is a different quantity) and NOT a wall clock.
inline constexpr int kHandsPerHour = 60;

// The shoe's end, as a card count. Deck::shuffleWith() inserts the cut card 25 cards from the
// end of the shoe, and the app's rule is that a shoe ENDS at the cut card: dealing past it
// empties the deck, Deck::handleEmptyDeck() reshuffles the unseen cards reseeded from the
// operating-system RNG, and the run stops being reproducible (the ONE-RNG rule above). Game
// exposes no cut-card accessor, so the sim reads the same number the deck wrote: a shoe
// with no more than this many cards left has passed the cut, and the next hand belongs to the
// next shoe. Measured 2026-11-22: without this, 70 OS reseeds landed inside one 2,000-hand run.
// NOTE for whoever edits this file: B4b's postcheck greps src/Simulator.cpp for the operating-
// system RNG engine's name and for the standard shuffle/MT engines, so naming them in a COMMENT
// here turns that gate red (trap 18's family: a gate firing on the record of its own fix). Say
// "the operating-system RNG" in prose, as this comment does.
inline constexpr int kShoeEndReserveCards = 25;

// The seed a shoe is dealt from: the run's seed with the shoe's index folded in. One expression, so
// a run is reproducible from its own seed alone.
inline constexpr unsigned long long kShoeSeedStride = 1000003ULL;

// ---------------------------------------------------------------------------
// The run. One worker thread, N headless Games SEQUENTIALLY, chunked so the UI can poll progress.
// There is no parallel version and no per-instance concurrency here — that is a later spec.
// ---------------------------------------------------------------------------
class Simulator
{
  public:
    Simulator();

    // The synchronous run: what the tests use, so no timing flake enters the suite.
    SimResult runAll(const SimConfig& config);

    // The chunked run: what the screen uses. start() seeds and hands ownership of the worker thread
    // to the object; step() advances one chunk and returns false once the run is over; pollProgress()
    // reads the live counters; join() collects the result and retires the thread.
    void start(const SimConfig& config);
    bool step();
    SimResult pollProgress();
    SimResult join();

    // The run's headless engines, so a test can prove one is live at a time and none of them persists.
    std::size_t liveGamesForTest() const;

    // Out-of-line: Game is incomplete here, so a defaulted header destructor cannot compile.
    ~Simulator();

  private:
    // The run body, in chunks. runChunk settles at most chunkLimit hands and returns; the caller
    // decides whether that is the end of the run.
    void runChunk(std::size_t chunkLimit);
    void beginRun(const SimConfig& config);
    void finishRun();
    void printResult() const;

    // Game is non-movable, so a vector of Game will not compile; a vector of owning pointers can
    // hold the live set and retire a finished engine without moving any Game.
    std::vector<std::unique_ptr<Game>> games_;
    std::unique_ptr<BetPolicy> policy_;
    std::unique_ptr<SimConfig> config_;
    SimResult result_;
    std::vector<long long> shoeEndBankrolls_; // the percentiles' input: one entry per booked shoe
    long long settledNet_ = 0;                // the closed part of the run's bankroll
    std::size_t handsSinceSample_ = 0;
    std::size_t shoeIndex_ = 0;
    bool finished_ = false;

    // The one worker thread. Portable: no POSIX-only headers, and it links without a Threads target.
    std::unique_ptr<std::thread> worker_;
};

} // namespace sim