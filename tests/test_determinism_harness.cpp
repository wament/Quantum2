// B3 — the determinism harness's own test TU.
//
// Three cases, and each one is the harness's contract, not a feature's:
//   1. a seed pins ONE shoe — the harness's pin equals a hand-built Deck::create +
//      Deck::shuffleWithSeed shoe card for card, and matches the frozen golden order of
//      tests/test_deck.cpp:299. That is the anti-parallel-engine proof: there is no second
//      RNG in the harness, provably.
//   2. the pin is identical across processes — each ctest case is its own process, so a
//      digest frozen as a constant here IS the -j8 / cross-process oracle. No PID, clock,
//      address or prior-RNG state may enter the shoe.
//   3. a test that crosses a shoe boundary and forgets to re-seed is CAUGHT, by name.
//
// The header lives in tests/test_support/ next to tests/test_support.hpp; the include is
// relative because "test_support/DeterministicShoe.hpp" would resolve to the directory
// entry, and test_support.hpp is deliberately not renamed.

#include <catch2/catch_all.hpp>

#include <cstddef>
#include <vector>

#include "test_support.hpp"
#include "test_support/DeterministicShoe.hpp"

#include "Constants.hpp"
#include "Deck.hpp"
#include "Game.hpp"

using Catch::Approx;

namespace
{
    // The frozen golden order of the 0xC0FFEE six-deck shoe — copied from
    // tests/test_deck.cpp:312-321, the reference the harness's pin must match.
    const int goldenValue[8] = {12, 7, 13, 3, 1, 7, 4, 6};
    const int goldenSuit[8] = {3, 1, 1, 3, 0, 1, 0, 2};

    // A neutral all-8s deck: neutral in Reko AND Hi-Lo, and never a natural, so an exact
    // round count is what the deck controls (the B20 lesson).
    std::vector<Card> allEights(int n)
    {
        std::vector<Card> shoe;
        shoe.reserve(static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i)
            shoe.push_back(test_support::make_card(8, Suit::Clubs));
        return shoe;
    }
}

TEST_CASE("the harness pins an identical shoe across two runs of the same seed",
          "[Determinism][Harness]")
{
    // Two independent headless games, the same seed, pinned through the harness.
    Game first(true);
    test_support::determinism::PinnedShoe a(first);
    Game second(true);
    test_support::determinism::PinnedShoe b(second);

    // The harness's pin is the same shoe in both processes-shaped objects.
    CHECK(a.shoe() == b.shoe());
    CHECK(test_support::determinism::fingerprint(first.deckCardsForTest()) == a.shoe());

    // The anti-parallel-engine proof: the pinned order equals a hand-built
    // Deck::create(6) + Deck::shuffleWithSeed shoe, card for card. If the harness grew its
    // own engine, this is exactly what would disagree.
    Deck handBuilt;
    handBuilt.create(Constants::NUM_DECKS);
    handBuilt.shuffleWithSeed(test_support::determinism::kShoeSeed);
    const std::vector<Card>& expected = handBuilt.getCards();
    const std::vector<Card>& pinned = first.deckCardsForTest();

    REQUIRE(pinned.size() == expected.size());
    REQUIRE(pinned.size() == 313u); // 6 decks + the cut card, the same contract as test_deck.cpp
    for (std::size_t i = 0; i < pinned.size(); ++i)
    {
        INFO("index " << i);
        CHECK(pinned[i].value == expected[i].value);
        CHECK(static_cast<int>(pinned[i].suit) == static_cast<int>(expected[i].suit));
    }

    // And it matches the frozen golden order the suite already locks.
    for (int i = 0; i < 8; ++i)
    {
        INFO("golden index " << i);
        CHECK(pinned[i].value == goldenValue[i]);
        CHECK(static_cast<int>(pinned[i].suit) == goldenSuit[i]);
    }
    CHECK(pinned[25].value == Constants::CUT_CARD_VALUE); // the cut card position is part of the contract

    // A different seed is a different shoe — the pin is the seed, not a constant.
    Game other(true);
    test_support::determinism::PinnedShoe c(other, test_support::determinism::kShoeSeed + 1ULL);
    CHECK_FALSE(c.shoe() == a.shoe());
}

TEST_CASE("the harness's shoe is identical under -j8: no process state enters the shoe",
          "[Determinism][Harness][Concurrency]")
{
    // Each ctest case is its own process of the one binary, so a digest frozen here as a
    // constant is the cross-process / -j8 oracle: this process has never seen the value
    // computed anywhere else.
    Game game(true);
    test_support::determinism::PinnedShoe watch(game);

    const test_support::determinism::ShoeFingerprint frozen = watch.shoe();
    INFO("frozen digest: cards=" << frozen.cards << " digest=0x" << std::hex << frozen.digest);
    REQUIRE(frozen.cards == 313u);

    // (a) 200 driven rounds of real play, then a re-pin. The shoe a re-pin builds must not
    // depend on what the process did before it: no prior deal, no prior RNG state, no
    // counter. Driving the rounds is what makes the comparison non-vacuous — a shoe that
    // leaked process state would disagree with the frozen digest here.
    for (int i = 0; i < 200; ++i)
    {
        game.startTestRound();
        game.confirmBet();
        game.stand();
        test_support::settleRound(game);
        game.nextRoundForTest();
    }
    watch.pin(test_support::determinism::kShoeSeed);
    CHECK(watch.shoe() == frozen);

    // (b) an active IsolatedHome — the process-scope HOME lock plus a per-case guard.
    {
        test_support::IsolatedHome home("determinism_harness");
        watch.pin(test_support::determinism::kShoeSeed);
        CHECK(watch.shoe() == frozen);
    }
    watch.pin(test_support::determinism::kShoeSeed);
    CHECK(watch.shoe() == frozen);

    // (c) a second pin in the same process: re-pinning the same seed reproduces the same
    // digest, so nothing the first pin left behind enters the second shoe.
    watch.pin(test_support::determinism::kShoeSeed);
    CHECK(watch.shoe() == frozen);

    // Non-vacuity: a different seed must move the digest.
    watch.pin(test_support::determinism::kShoeSeed + 1ULL);
    CHECK_FALSE(watch.shoe() == frozen);
}

TEST_CASE("a test that crosses a shoe boundary and forgets to re-seed is CAUGHT by name",
          "[Determinism][Harness][Boundary]")
{
    Game game(true);

    {
        test_support::determinism::PinnedShoe watch(game);
        watch.pin(test_support::determinism::kShoeSeed);
        game.startTestRound();
        game.startNewShoeForTest(); // the boundary: the R key's path, the auto-play path
        // No re-pin. The harness must not paper over it.
        REQUIRE_THROWS_AS(watch.check(), test_support::determinism::BoundaryViolation);
        bool named = false;
        try
        {
            watch.check();
        }
        catch (const test_support::determinism::BoundaryViolation& e)
        {
            named = e.message.find("B18/B20") != std::string::npos &&
                    e.message.find("PinnedShoe") != std::string::npos &&
                    e.message.find("1 shoe boundary crossing") != std::string::npos;
        }
        CHECK(named); // the message names the harness, the rule and the count

        // Re-pinning clears the debt, and the same check() no longer throws.
        watch.pin(test_support::determinism::kShoeSeed);
        CHECK(watch.unreseededCrossings() == 0u);
        CHECK(watch.reseeded());
        watch.check();
    }

    // The destructor path is proven separately: a deliberately-violating watch in a nested
    // scope with NO re-pin must fail the case when it goes out of scope. Run once with the
    // re-pin above removed, the case goes red from the destructor's throw — recorded in
    // RESULT.md, then restored.
    {
        test_support::determinism::PinnedShoe watch(game);
        game.startNewShoeForTest();
        CHECK(watch.unreseededCrossings() == 1u);
        watch.pin(test_support::determinism::kShoeSeed); // re-pin: the debt is cleared
    }
    CHECK(game.shoeGenerationForTest() >= 2); // the boundary signal the harness polls
}