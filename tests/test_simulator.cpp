//
// B4b — the Simulator module: N headless Games behind the BetPolicy seam, seeded, chunked, byte-identical profile
// (IDEAS.md #2, "The Simulation Lab (Monte Carlo)").
//
// The four cases the idea's Headless test surface asks for, verbatim:
//   * a fixed seed reproduces a SimResult bit for bit;
//   * flat betting over a large seeded run converges to the theoretical edge within a STATED band;
//   * ruin, the three stop conditions and the three policy boundaries;
//   * a simulated run leaves the saved profile byte-identical, with the non-vacuity phases either side.
//
// Rule 3: every shuffle goes through Deck::shuffleWithSeed via Game::startNewShoeWithSeedForTest — this TU
// asserts the seed is IN the result and that a fixed seed reproduces it, which a second RNG could not.
// Rule 5: Game::setPersistsProgress(false) is the whole gate, and the byte-identical test ships with it.
//
// This is the RED-FIRST round: the module does not exist yet, so the first build fails on
// "Simulator.hpp: No such file or directory" (the B6b precedent — the test TU is registered BEFORE
// the production TU in CMakeLists.txt so the compiler names the missing header, not the missing symbols).

#include <catch2/catch_all.hpp>

#include "test_support.hpp"

#include "Simulator.hpp"

#include "Constants.hpp"
#include "Game.hpp"
#include "Player.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {

// The alternating 10/7 shoe tests/test_persists_progress.cpp:45 pins: the human's two cards are always a
// hard 17, never a pair and never a natural, so EXACTLY ONE hand settles per driven round.
std::vector<Card> neutral_shoe(int n = 240)
{
    const Suit suits[4] = {Suit::Spades, Suit::Hearts, Suit::Diamonds, Suit::Clubs};
    std::vector<Card> shoe;
    shoe.reserve(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
        shoe.push_back(test_support::make_card((i % 2 == 0) ? 10 : 7, suits[i % 4]));
    return shoe;
}

// A deterministic shoe plus a PERSISTING human seat — the ordinary-session shape from
// tests/test_persists_progress.cpp:76. startTestRound() seats the human through the NPC constructor,
// which leaves the seat non-persistable, so the flag is set here exactly like that file does it.
void seat_persisting_human(Game& game)
{
    test_support::seed_deck(game, neutral_shoe());
    game.startTestRound();
    game.testPlayer(0).setPersistable(true);
}

// The ordinary (persisting) driver, same shape as tests/test_persists_progress.cpp:62.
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

// Every field of a SimResult, in declaration order, as text. "bit for bit" is asserted on the
// rendering AND on the vectors element-by-element, so a field that is neither printed nor compared
// cannot drift silently.
std::string sim_result_dump(const sim::SimResult& result)
{
    std::ostringstream out;
    out << "seed=" << result.seed << "\n"
        << "policy=" << static_cast<int>(result.policy) << "\n"
        << "policyArgument=" << result.policyArgument << "\n"
        << "decks=" << result.decks << "\n"
        << "startingBankroll=" << result.startingBankroll << "\n"
        << "hands=" << result.hands << "\n"
        << "shoes=" << result.shoes << "\n"
        << "games=" << result.games << "\n"
        << "stop=" << static_cast<int>(result.stop) << "\n"
        << "ruin=" << result.ruinCount << "\n"
        << "net=" << result.net << "\n"
        << "wagered=" << result.wagered << "\n"
        << "realisedEdge=" << result.realisedEdge << "\n"
        << "peak=" << result.peak << "\n"
        << "maxDrawdown=" << result.maxDrawdown << "\n"
        << "finalBankroll=" << result.finalBankroll << "\n"
        << "riskOfRuin=" << result.riskOfRuin << "\n"
        << "sampleStride=" << result.sampleStride << "\n"
        << "chunkHands=" << result.chunkHands << "\n"
        << "handsPerHour=" << result.handsPerHour << "\n"
        << "realTimeEstimateSeconds=" << result.realTimeEstimateSeconds << "\n"
        << "convergence=";
    for (const double v : result.convergence)
        out << v << ",";
    out << "\npercentiles=";
    for (const double v : result.percentiles)
        out << v << ",";
    return out.str();
}

// The two runs are the same run iff every scalar matches and every sampled point matches.
bool identical_results(const sim::SimResult& a, const sim::SimResult& b)
{
    if (a.seed != b.seed || a.policy != b.policy || a.policyArgument != b.policyArgument ||
        a.decks != b.decks || a.startingBankroll != b.startingBankroll || a.hands != b.hands ||
        a.shoes != b.shoes || a.games != b.games || a.stop != b.stop || a.ruinCount != b.ruinCount ||
        a.net != b.net || a.wagered != b.wagered || a.peak != b.peak ||
        a.maxDrawdown != b.maxDrawdown || a.finalBankroll != b.finalBankroll ||
        a.riskOfRuin != b.riskOfRuin || a.sampleStride != b.sampleStride ||
        a.chunkHands != b.chunkHands || a.handsPerHour != b.handsPerHour ||
        a.realTimeEstimateSeconds != b.realTimeEstimateSeconds)
        return false;
    if (a.convergence != b.convergence || a.percentiles != b.percentiles)
        return false;
    return true;
}

// The run the convergence case pins: 20,000 hands of Flat(10) off one seed.
sim::SimConfig flat_convergence_run()
{
    sim::SimConfig config;
    config.hands = 20000u;
    config.shoes = 0u; // 0 means "no shoe cap" — hands is the stop condition
    config.decks = Constants::NUM_DECKS;
    config.startingBankroll = GameConfig::STARTING_BANKROLL;
    config.policy = sim::BetPolicyId::Flat;
    config.policyArgument = 10; // Flat(10): the table minimum, so every hand is staked at 10
    config.seed = 0xB4B00001ULL;
    config.sampleStride = 250u;
    config.chunkHands = sim::kChunkHands;
    config.handsPerHour = sim::kHandsPerHour;
    return config;
}

} // namespace

TEST_CASE("Simulator: a fixed seed reproduces the SimResult bit for bit", "[Simulator]")
{
    sim::SimConfig config;
    config.hands = 2000u;
    config.shoes = 0u;
    config.decks = Constants::NUM_DECKS;
    config.startingBankroll = GameConfig::STARTING_BANKROLL;
    config.policy = sim::BetPolicyId::Flat;
    config.policyArgument = 10;
    config.seed = 0xB4B00001ULL;
    config.sampleStride = 100u;
    config.chunkHands = sim::kChunkHands;
    config.handsPerHour = sim::kHandsPerHour;

    const sim::SimResult first = sim::Simulator().runAll(config);
    const sim::SimResult second = sim::Simulator().runAll(config);

    // The seed is IN the result (rule 1/3: a run is its seed) and it is the seed asked for.
    REQUIRE(first.seed == 0xB4B00001ULL);
    REQUIRE(second.seed == first.seed);

    // The run actually ran: hands, shoes and the sampled series are all non-empty.
    REQUIRE(first.hands == 2000u);
    REQUIRE(first.shoes >= 3u); // ~313 cards a 6-deck shoe, ~18 hands a shoe -> several shoes in 2000 hands
    REQUIRE(first.shoes == second.shoes);
    REQUIRE_FALSE(first.convergence.empty());
    REQUIRE(first.convergence.size() == second.convergence.size());
    REQUIRE(first.convergence.front() == second.convergence.front());
    REQUIRE(first.convergence.back() == second.convergence.back());
    REQUIRE_FALSE(first.percentiles.empty());
    REQUIRE(first.percentiles.size() == sim::kPercentileCount);
    REQUIRE(first.percentiles == second.percentiles);

    // Element-by-element, not just the endpoints.
    for (std::size_t i = 0; i < first.convergence.size(); ++i)
        CHECK(first.convergence[i] == second.convergence[i]);

    // Every scalar field, bit for bit.
    CHECK(first.net == second.net);
    CHECK(first.wagered == second.wagered);
    CHECK(first.peak == second.peak);
    CHECK(first.maxDrawdown == second.maxDrawdown);
    CHECK(first.finalBankroll == second.finalBankroll);
    CHECK(first.realisedEdge == second.realisedEdge);
    CHECK(first.riskOfRuin == second.riskOfRuin);
    CHECK(first.realTimeEstimateSeconds == second.realTimeEstimateSeconds);
    CHECK(first.stop == second.stop);
    CHECK(first.games == second.games);
    CHECK(sim_result_dump(first) == sim_result_dump(second));
}

TEST_CASE("Simulator: flat betting over a seeded run converges to the theoretical edge within the "
          "stated band",
          "[Simulator][Convergence]")
{
    // The band is STATED here, not discovered afterwards: +/- 0.6 percentage points around
    // Constants::BASE_PLAYER_EDGE_PERCENT. The seed pins the run, so this is a deterministic
    // assertion, not a flaky statistical one.
    constexpr const double kBandHalfWidthPercent = 0.6;

    const sim::SimResult result = sim::Simulator().runAll(flat_convergence_run());

    REQUIRE(result.hands == 20000u);
    REQUIRE(result.seed == 0xB4B00001ULL);
    REQUIRE(result.policy == sim::BetPolicyId::Flat);

    // Flat(10) staked every hand that ran, so the denominator is exactly 10 per hand.
    REQUIRE(result.wagered == 200000LL);

    const double centre = Constants::BASE_PLAYER_EDGE_PERCENT;
    CHECK(result.realisedEdge >= centre - kBandHalfWidthPercent);
    CHECK(result.realisedEdge <= centre + kBandHalfWidthPercent);

    // The convergence series is the same measurement, sampled: its last point is the run's net.
    REQUIRE_FALSE(result.convergence.empty());
    CHECK(result.convergence.back() == static_cast<double>(result.net));
    REQUIRE(result.convergence.size() == 20000u / result.sampleStride);

    // The band the plot shades is the running peak of that series — the same base the surface uses.
    CHECK(result.maxDrawdown >= 0LL);
    CHECK(result.peak >= result.startingBankroll);
}

TEST_CASE("Simulator: ruin, stop conditions and the three policy boundaries", "[Simulator][Stop]")
{
    // --- Ruin: a bankroll below the table floor books a ruin and ends that game. ---
    sim::SimConfig ruined;
    ruined.hands = 0u; // 0 means "no hand cap"
    ruined.shoes = 0u;
    ruined.decks = Constants::NUM_DECKS;
    ruined.startingBankroll = 5; // below Constants::MINIMUM_BET: the seat cannot even post
    ruined.policy = sim::BetPolicyId::Flat;
    ruined.policyArgument = 10;
    ruined.seed = 0xB4B00002ULL;
    ruined.sampleStride = 100u;
    ruined.chunkHands = sim::kChunkHands;
    ruined.handsPerHour = sim::kHandsPerHour;

    const sim::SimResult broke = sim::Simulator().runAll(ruined);
    CHECK(broke.ruinCount == 1u);
    CHECK(broke.stop == sim::StopReason::Ruin);
    CHECK(broke.hands == 0u); // the game stops before a single hand is settled
    CHECK(broke.finalBankroll == 5);

    // --- Hands terminates the run. ---
    sim::SimConfig handCapped = flat_convergence_run();
    handCapped.hands = 400u;
    handCapped.shoes = 0u;
    const sim::SimResult byHands = sim::Simulator().runAll(handCapped);
    CHECK(byHands.hands == 400u);
    CHECK(byHands.stop == sim::StopReason::Hands);

    // --- Shoes terminates the run. ---
    sim::SimConfig shoeCapped = flat_convergence_run();
    shoeCapped.hands = 0u;
    shoeCapped.shoes = 2u;
    const sim::SimResult byShoes = sim::Simulator().runAll(shoeCapped);
    CHECK(byShoes.shoes == 2u);
    CHECK(byShoes.stop == sim::StopReason::Shoes);
    // A shoe end is a stop condition, not an error: the second shoe ran to its cut card.
    CHECK(byShoes.hands > 0u);

    // --- Ruin terminates the run inside a longer run. ---
    sim::SimConfig ruinMid = flat_convergence_run();
    ruinMid.hands = 0u;
    ruinMid.shoes = 0u;
    ruinMid.startingBankroll = 20; // two minimum bets: ruin is reachable inside a shoe
    const sim::SimResult byRuin = sim::Simulator().runAll(ruinMid);
    CHECK(byRuin.ruinCount == 1u);
    CHECK(byRuin.stop == sim::StopReason::Ruin);
    CHECK(byRuin.finalBankroll < Constants::MINIMUM_BET);

    // --- The three policy boundaries, asserted by name on a Kelly run. ---
    sim::SimConfig bounded = flat_convergence_run();
    bounded.hands = 600u;
    bounded.policy = sim::BetPolicyId::Kelly;
    bounded.policyArgument = 0; // 0 -> GameConfig::KELLY_FRACTION, the live default
    bounded.startingBankroll = 10000;
    const sim::SimResult bets = sim::Simulator().runAll(bounded);

    // Never below MINIMUM_BET unless the bankroll bounds it, never above MAXIMUM_BET, never above
    // bankroll. The run's own per-hand stake is wagered/hands; the peak is the largest stake the
    // run could have been asked for, and the final bankroll is the smallest.
    CHECK(bets.hands == 600u);
    CHECK(bets.wagered >= static_cast<long long>(bets.hands) * Constants::MINIMUM_BET);
    CHECK(bets.wagered <= static_cast<long long>(bets.hands) * Constants::MAXIMUM_BET);
    CHECK(bets.finalBankroll >= 0);
    CHECK(bets.peak >= bets.startingBankroll);
    // A stake above the bankroll is impossible: the run's total staked can never exceed what the
    // seat could have staked while it held at least the table floor.
    CHECK(bets.wagered <= static_cast<long long>(bets.hands) *
                            std::max(Constants::MAXIMUM_BET, GameConfig::STARTING_BANKROLL));
}

TEST_CASE("Simulator: a run leaves the saved profile byte-identical", "[Simulator][Persists]")
{
    test_support::IsolatedHome home("sim_bytes");
    const std::filesystem::path profilePath = home.profilePath();

    Game game(true);
    seat_persisting_human(game);

    // Phase 1 - ordinary play, so a real career file exists with rounds in it.
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    REQUIRE(game.testPlayer(0).saveWriteCount >= 1);
    REQUIRE(std::filesystem::exists(profilePath));
    const std::string before = read_whole_file(profilePath);
    REQUIRE_FALSE(before.empty());
    const int writesBefore = game.testPlayer(0).saveWriteCount;

    // Phase 2 - the sim run. It owns its own headless Games; the one gate is
    // setPersistsProgress(false), applied before anything runs, so the write, history and
    // achievement paths are off together.
    sim::SimConfig config = flat_convergence_run();
    config.hands = 300u;
    const sim::SimResult ran = sim::Simulator().runAll(config);
    REQUIRE(ran.hands == 300u);
    REQUIRE(ran.shoes >= 1u);

    CHECK(read_whole_file(profilePath) == before);
    CHECK(game.testPlayer(0).saveWriteCount == writesBefore);

    // Phase 3 - the gate is reversible: the next ordinary session writes again. Without this the
    // byte-identical assertion above is satisfiable by a game that simply never writes at all.
    game.setPersistsProgress(true);
    CHECK(game.persistsProgress());
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    CHECK(game.testPlayer(0).saveWriteCount > writesBefore);
    CHECK(read_whole_file(profilePath) != before);
}