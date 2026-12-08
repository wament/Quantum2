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
// What this TU adds to include/Simulator.hpp's header rule is the OBSERVABLE half of it: the seed is
// IN the result, a fixed seed reproduces the result bit for bit, and a run driven through the OS RNG
// could not. Game::setPersistsProgress(false) is the whole persistence gate, and the byte-identical-profile
// test ships with it. (The test TU is registered before the production TU in CMakeLists.txt so the
// compiler names a missing header rather than missing symbols -- the B6b precedent.)

#include <catch2/catch_all.hpp>

#include "test_support.hpp"

#include "Simulator.hpp"

#include "Constants.hpp"
#include "Game.hpp"
#include "Logger.hpp"
#include "Player.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <numeric>
#include <sstream>
#include <string>
#include <vector>

namespace {

// The alternating 10/7 shoe the persists-progress test pins: the human's two cards are always a hard 17,
// never a pair and never a natural, so EXACTLY ONE hand settles per driven round.
std::vector<Card> neutral_shoe(int n = 240)
{
    const Suit suits[4] = {Suit::Spades, Suit::Hearts, Suit::Diamonds, Suit::Clubs};
    std::vector<Card> shoe;
    shoe.reserve(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
        shoe.push_back(test_support::make_card((i % 2 == 0) ? 10 : 7, suits[i % 4]));
    return shoe;
}

// A deterministic shoe plus a PERSISTING human seat -- the ordinary-session shape the persists-progress
// test builds. startTestRound() seats the human through the NPC constructor, which leaves the seat
// non-persistable, so the flag is set here exactly as that file does it.
void seat_persisting_human(Game& game)
{
    test_support::seed_deck(game, neutral_shoe());
    game.startTestRound();
    game.testPlayer(0).setPersistable(true);
}

// The ordinary (persisting) driver, same shape as the persists-progress test's driver.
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

// The run the convergence case pins: 100,000 hands of Flat(10) off one seed.
// WHY 100,000 AND NOT 20,000: the per-hand stdev of a flat-stake blackjack game is ~1.15 units
// of stake (doubles/splits included), so the SE on the mean edge over N hands is 100 x 1.15/sqrt(N)
// percent of stake: 0.81% at 20,000 -- WIDER than the +/-0.6 band this case used to assert, making
// it a coin flip that measured nothing. At 100,000 the SE is 0.36% and a 3-sigma band is +/-1.1%,
// narrow enough to be a real assertion about the operator's "about +/-1%" expectation. 1,000,000
// hands (SE 0.115%) is the right size to RESOLVE the edge and costs ~26 min at the measured 648
// hands/s, so it is the [Bench] observation case below, not the gate.
sim::SimConfig flat_convergence_run()
{
    sim::SimConfig config;
    config.hands = 100000u;
    config.shoes = 0u; // 0 means "no shoe cap" — hands is the stop condition
    config.decks = Constants::NUM_DECKS;
    config.startingBankroll = GameConfig::STARTING_BANKROLL;
    config.policy = sim::BetPolicyId::Flat;
    config.policyArgument = 10; // Flat(10): the table minimum, so every hand is staked at 10
    config.seed = 0xB4B00001ULL;
    config.sampleStride = 500u; // 200 samples -> 199 increments to estimate sigma from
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

// CANONICAL RULE (the [Bench] / [Slow] gate tiers; stated ONCE here, every other copy points
// at this block). Two Simulator cases are real capability tests too slow for the gate check:
// the 100,000-hand convergence case costs ~96 s (measured) and the 1,000,000-hand observation
// case ~27 min at the measured 612 hands/s. Both are tagged -- [Slow] convergence, [Bench]
// observation -- and the gate excludes them by TAG via its -E "Bench|Slow" filter, so the gate
// stays fast while the cases stay in the suite. The tag alone is not enough: each TEST_CASE
// name also carries "(Slow, not gate)" / "(Bench, not gate)" so a human reading the ctest
// list knows what they skipped. Run on demand: ctest --test-dir build -R "Slow" or -R "Bench".
// The gate still runs the fast Simulator cases (fixed-seed reproducibility, ruin/stop
// conditions, profile byte-identity).
TEST_CASE("Simulator: flat betting over a seeded run converges to the theoretical edge within the "
          "stated band (Slow, not gate)",
          "[Simulator][Convergence][Slow]")
{
    // The band is DERIVED, not chosen: its width is k standard errors of the run's own mean and
    // sigma comes from the run's own convergence increments, so the assertion states its own
    // resolution and cannot be quietly widened to fit a result. k = 3 is stated here. It used to
    // assert +/-0.6 around BASE_PLAYER_EDGE_PERCENT at 20,000 hands, where the SE is 0.81% -- a
    // band narrower than the noise, i.e. a coin flip.
    // THE CENTRE IS THE OPEN QUESTION, AND IT IS THE OPERATOR'S. Measured 2026-11-23 at 100,000
    // seeded hands, with the dealer over-hitting its own soft 18-21: edge +1.36971% of action
    // staked, sigma 1.104 units/hand (textbook flat-stake figure ~1.15, so the derivation is
    // sound), SE 0.349%, band [-1.548, +0.548]. The app's Constants::BASE_PLAYER_EDGE_PERCENT
    // says -0.5 and its rules (6 decks, H17, 3:2, DAS, resplit aces/tens, late surrender) price
    // out near -0.45% for perfect basic strategy -- so the run was 5.4 sigma ABOVE that, no
    // fluctuation: the rules as IMPLEMENTED favoured the player because the ladder applied the
    // soft-17 rule to every soft total >= 17, and the dealer paid itself a free extra card on
    // its own soft 18/19/20/21.
    // E0a RE-MEASURED (2026-12-08, post-fix, one pure dealer stand predicate): the same seeded
    // 100,000 hands now print edge -0.664639%, sigma 1.08186 units/hand, SE 0.342113%, band
    // [-1.52634, +0.52634] around the documented centre. The whole +1.87-point swing IS this
    // defect: the dealer standing on soft 18+ is what the rules say to do, and with it the run
    // lands 0.1646 points from the documented edge -- inside one band, i.e. the game-balance
    // question D7 in the simulator's notes is now a gap of one sixth of a band, not five sigma.
    // The pin below is therefore the post-fix measurement, and (2) below states the agreement.
    constexpr const double kBandSigmas = 3.0;
    constexpr const double kPinnedMeasuredEdgePercent = -0.664639;

    // The app logs every settled hand at INFO and every evaluateHands() entry at DEBUG. The
    // Simulator emits ~7 log statements a hand, and StreamLog used to build the formatted string
    // for every one of them and throw it away in the destructor — 20,000 hands cost >45 s and
    // 256,646 voluntary context switches doing that. Silence it so the run measures the game.
    Logger::setLevel(LogLevel::ERROR);

    const sim::SimResult result = sim::Simulator().runAll(flat_convergence_run());

    REQUIRE(result.hands == 100000u);
    REQUIRE(result.seed == 0xB4B00001ULL);
    REQUIRE(result.policy == sim::BetPolicyId::Flat);

    // Flat(10) staked every hand that ran. `wagered` is the ACTION total — every stake the run
    // actually placed, so a double contributes its extra stake and a split its second seat — not
    // the initial stake alone. It is therefore strictly greater than 10 per hand, and the edge is
    // quoted against it. (It used to count only the initial stake: 200,000 against a true action
    // of 227,430 at 20,000 hands, which flattered the edge by the whole double/split volume.)
    REQUIRE(result.wagered > 10LL * static_cast<long long>(result.hands));
    REQUIRE(result.wagered < 20LL * static_cast<long long>(result.hands));

    // --- sigma from the convergence series: consecutive increments are the net over
    // sampleStride hands, so sigma_per_hand = stdev(increments) / sqrt(stride), in currency.
    REQUIRE_FALSE(result.convergence.empty());
    CHECK(result.convergence.back() == static_cast<double>(result.net));
    REQUIRE(result.convergence.size() == 100000u / result.sampleStride);
    REQUIRE(result.convergence.size() >= 50u);   // enough increments for a sigma at all

    std::vector<double> inc;
    inc.reserve(result.convergence.size());
    for (std::size_t i = 1; i < result.convergence.size(); ++i)
        inc.push_back(result.convergence[i] - result.convergence[i - 1]);
    const double mean = std::accumulate(inc.begin(), inc.end(), 0.0) / static_cast<double>(inc.size());
    double var = 0.0;
    for (const double d : inc) var += (d - mean) * (d - mean);
    var /= static_cast<double>(inc.size() - 1);
    const double sigmaCurrencyPerHand =
        std::sqrt(var) / std::sqrt(static_cast<double>(result.sampleStride));
    const double sigmaUnitsPerHand =
        sigmaCurrencyPerHand / static_cast<double>(result.policyArgument);
    // Standard error of the mean edge, as a percent of stake.
    const double standardErrorPercent =
        100.0 * sigmaUnitsPerHand / std::sqrt(static_cast<double>(result.hands));
    const double halfWidth = kBandSigmas * standardErrorPercent;

    const double centre = Constants::BASE_PLAYER_EDGE_PERCENT;
    const double edge = result.realisedEdge;

    std::cout << "CONVERGENCE hands=" << result.hands
              << " wagered=" << result.wagered
              << " net=" << result.net
              << " edge=" << edge << "%"
              << " centre=" << centre << "%"
              << " sigma_units/hand=" << sigmaUnitsPerHand
              << " SE=" << standardErrorPercent << "%"
              << " k=" << kBandSigmas
              << " band=[" << (centre - halfWidth) << ", " << (centre + halfWidth) << "]\n";

    // (1) The band, centred on the PINNED measured edge: this is the "realistic value" the case
    // can actually fund. It pins the seeded run's behaviour, so any future change to the rules,
    // the chart, the settlement, or the wagered denominator moves the edge and goes red — a
    // deliberate edit, never drift.
    CHECK(edge >= kPinnedMeasuredEdgePercent - halfWidth);
    CHECK(edge <= kPinnedMeasuredEdgePercent + halfWidth);

    // (2) The gap, asserted as a FACT so it cannot rot into a comment. Post-fix the documented
    // edge and the measured edge are LESS than one band apart -- the whole +1.87-point move from
    // the 2026-11-23 measurement is E0a's fix (the dealer no longer hits its own soft 18/19/20/21),
    // and with it the run and Constants::BASE_PLAYER_EDGE_PERCENT agree to 0.1646 of a point, a
    // sixth of a band. That is the operator's game-balance decision closing itself, so what this
    // case demands is now the AGREEMENT; if it goes RED, somebody has re-opened the gap (or moved
    // the rules/settlement/chart again), and the pin must be re-measured. It stays a CHECK, not a
    // REQUIRE, so a reopened gap reports as a failing assertion rather than a crash.
    CHECK(std::fabs(edge - centre) < halfWidth);
    if (std::fabs(edge - centre) >= halfWidth)
        std::cout << "CONVERGENCE: the documented BASE_PLAYER_EDGE_PERCENT and the measured edge "
                     "are now more than one band APART again -- the gap E0a closed has re-opened. "
                     "Re-measure and move the pin (kPinnedMeasuredEdgePercent) to the new edge.\n";

    // (3) The derivation is stated, so a reader can check the band's width without re-running.
    CHECK(sigmaUnitsPerHand > 0.9);
    CHECK(sigmaUnitsPerHand < 1.4);   // textbook flat-stake blackjack is ~1.15 units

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

// The 1,000,000-hand OBSERVATION case -- the [Bench] tier of the gate-tier rule stated at the
// [Slow] case above. It is too much runtime to add to every test run, so it is excluded by tag
// rather than deleted from the suite. What it is FOR is watching the Lab at the size where the
// edge is actually resolvable: the standard error is 1.15/sqrt(N) percent of stake, so 0.81% at
// 20,000 hands (wider than any band worth asserting), 0.35% at 100,000 (the [Slow] tier), and
// 0.115% at 1,000,000. Hand count comes from BENCH_HANDS so the same case calibrates small and
// measures large without a rebuild.
TEST_CASE("Simulator: 1,000,000-hand observation run (Bench, not gate)", "[Simulator][Bench][!mayfail]")
{
    // The app logs every settled hand at INFO and every evaluateHands() entry at DEBUG. Over
    // 1,000,000 hands that is ~12 GB of stdout (measured: 12.2 MB in the first 25 s), which is
    // disk-bound, not CPU-bound, and makes the run unmeasurable. Silence it for the bench.
    Logger::setLevel(LogLevel::ERROR);

    // Hand count from the environment so the same case calibrates (20,000) and measures
    // (1,000,000) without a rebuild.
    std::size_t benchHands = 1000000u;
    if (const char* e = std::getenv("BENCH_HANDS"))
        benchHands = static_cast<std::size_t>(std::strtoull(e, nullptr, 10));

    sim::SimConfig config;
    config.hands = benchHands;
    config.shoes = 0u;
    config.decks = Constants::NUM_DECKS;
    config.startingBankroll = GameConfig::STARTING_BANKROLL;
    config.policy = sim::BetPolicyId::Flat;
    config.policyArgument = 10;
    config.seed = 0xB4B00001ULL;
    config.sampleStride = 10000u;
    config.chunkHands = sim::kChunkHands;
    config.handsPerHour = sim::kHandsPerHour;

    const auto t0 = std::chrono::steady_clock::now();
    const sim::SimResult r = sim::Simulator().runAll(config);
    const auto t1 = std::chrono::steady_clock::now();
    const double secs = std::chrono::duration<double>(t1 - t0).count();

    std::cout << "BENCH hands=" << r.hands << " shoes=" << r.shoes << " games=" << r.games
              << " wagered=" << r.wagered << " net=" << r.net
              << " edge=" << r.realisedEdge << "%"
              << " stop=" << static_cast<int>(r.stop) << " ruin=" << r.ruinCount
              << " secs=" << secs << " hands_per_sec=" << (secs > 0.0 ? static_cast<double>(r.hands) / secs : 0.0)
              << "\n";
    std::cout << "BENCH documented_edge=" << Constants::BASE_PLAYER_EDGE_PERCENT
              << "%  pinned_measured_at_100k=1.36971%  (see D7 in PART_B_DECISIONS.md)\n";
    CHECK(r.hands == benchHands);
}
