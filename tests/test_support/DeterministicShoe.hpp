// B3 — the determinism harness: one front door for "this test needs a known shoe".
//
// Header-only + inline, namespace test_support, no SFML type, no <unistd.h> — the same platform
// discipline as tests/test_support.hpp, because this header is included by ~6 test TUs and the
// release workflow compiles every target on MSVC.
//
// ---------------------------------------------------------------------------
// The rule this harness enforces (ideas/_rules.md rule 1 + rule 3, and B18/B20):
//
//   * A shoe is its SEED. A test that needs a known shoe pins one through
//     Deck::shuffleWithSeed — reached here through Game::startNewShoeWithSeedForTest or
//     StrategyTrainer::startSessionWithSeedForTest. There is no second RNG engine anywhere in
//     this header: no std::shuffle, no std::random_device, no parallel engine.
//   * A test that CROSSES a shoe boundary must RE-SEED the deck afterwards. The harness
//     DETECTS the crossing; it does not paper over it.
//
// The open decision this round had to answer, answered here before the code:
// **what does the harness do when a test crosses a shoe boundary and does not re-seed?**
// It FAILS LOUDLY, BY NAME: check() throws test_support::determinism::BoundaryViolation whose
// message names the harness, the rule (B18/B20) and the number of unreseeded crossings, so
// Catch2 reports the failure against the test case's own name. A SILENT RE-SEED IS FORBIDDEN —
// it would hide exactly the defect class this round retires (B18's three unseeded tests, B20's
// #175 flake under -j8, the fixed floor(rounds/5) autosave assertion that was wrong because a
// split round settles two hands). No path in this header re-seeds on its own.
//
// Boundary detection needs NO production change and touches no private Game state:
// Game::shoeGenerationForTest() (include/Game.hpp:176) is bumped exactly once per boundary,
// inside Game::resetShoeAnalytics() (src/Game.cpp:765). The harness snapshots it at every pin
// and compares the live value at every later call and in the destructor; each increment is one
// crossing. Game::setDeck does NOT bump it, so pinControlled() clears the debt itself.
//
// ---------------------------------------------------------------------------
// API kept stable and documented for the two rounds that want this seam next:
//   * B4 (the Simulation Lab) wants a pinned shoe it can replay — use PinnedShoe / pinTrainer.
//   * A2 (#4b, two-replay comparison) wants ShoeFingerprint: two runs of the same seed must
//     compare equal on the digest, not on a card dump.
//   * B2 (fork reconstruction) wants pin() + shoe() to rebuild a recorded shoe's order.
// ---------------------------------------------------------------------------

#pragma once

#include <cstddef>
#include <cstdint>
#include <exception>
#include <string>
#include <vector>

#include "Card.hpp"
#include "Game.hpp"
#include "StrategyTrainer.hpp"

namespace test_support {
namespace determinism {

    // ---- The named seeds. The suite pins NAMED seeds, never a private literal per file. ----
    // kShoeSeed is the frozen golden 0xC0FFEE six-deck shoe locked by tests/test_deck.cpp:299
    // (first eight cards {12,7,13,3,1,7,4,6}, suits {3,1,1,3,0,1,0,2}, cut card at index 25,
    // 313 cards). The harness's pin must match it — that is the anti-parallel-engine proof.
    inline constexpr unsigned long long kShoeSeed = 0xC0FFEEULL;
    inline constexpr unsigned long long kSweepSeeds[] = {1ULL, 7ULL, 42ULL, 1234ULL, 99991ULL};

    // ---------------------------------------------------------------------------
    // A pure, order-sensitive digest of a shoe. Two shoes with the same digest are the same
    // deal — order included, so a re-ordered shoe is a different shoe. This is the oracle for
    // "deterministic across runs and across -j8": each ctest case is its own process, so a
    // digest frozen as a constant in one test IS the cross-process comparison.
    // ---------------------------------------------------------------------------
    struct ShoeFingerprint
    {
        std::size_t cards{};
        unsigned long long digest{};
    };

    inline bool operator==(const ShoeFingerprint& a, const ShoeFingerprint& b)
    {
        return a.cards == b.cards && a.digest == b.digest;
    }

    // FNV-1a over (value, suit) in shoe order. Pure arithmetic on the card data — no RNG, no
    // clock, no address, no process state — so it cannot disagree with itself between processes.
    inline ShoeFingerprint fingerprint(const std::vector<Card>& shoe)
    {
        ShoeFingerprint fp;
        fp.cards = shoe.size();
        fp.digest = 146959812556537861ULL; // FNV-1a 64-bit offset basis
        const unsigned long long prime = 1099511628211ULL;
        for (const Card& c : shoe)
        {
            const unsigned long long value = static_cast<unsigned long long>(c.value);
            const unsigned long long suit = static_cast<unsigned long long>(static_cast<int>(c.suit));
            fp.digest = (fp.digest ^ value) * prime;
            fp.digest = (fp.digest ^ suit) * prime;
        }
        return fp;
    }

    // ---------------------------------------------------------------------------
    // The exception. Names the harness, the rule and the count, so a red test says what is
    // wrong without a log hunt.
    // ---------------------------------------------------------------------------
    // Derived from std::exception so Catch2's "due to unexpected exception with message:" line
    // prints the message itself — the failure is then attributable by name, not "Unknown
    // exception". It is still thrown and caught as test_support::determinism::BoundaryViolation.
    struct BoundaryViolation : std::exception
    {
        // Explicit message constructor: the throw sites build the message as a std::string, and
        // an aggregate with a base class would try to initialise the std::exception BASE from it
        // ("no known conversion from std::string to std::exception"), which is what the compiler
        // said at the throw site. A user-declared constructor makes the message a member.
        explicit BoundaryViolation(std::string msg)
            : message(std::move(msg))
        {
        }

        std::string message;
        const char* what() const noexcept override { return message.c_str(); }
    };

    // ---------------------------------------------------------------------------
    // PinnedShoe — a Game& plus the debt of "a boundary was crossed and nothing re-pinned".
    // Reference-based because Game is non-movable, exactly like test_support::seed_deck.
    // ---------------------------------------------------------------------------
    class PinnedShoe
    {
      public:
        // Pin a REAL shuffled shoe through Game::startNewShoeWithSeedForTest — i.e. through
        // Deck::shuffleWithSeed. This is the generalised trainer variant: the same shared body
        // Game::startNewShoeWith() that production reaches, with the seed engaged.
        explicit PinnedShoe(Game& game, unsigned long long seed = kShoeSeed)
            : game_(game)
        {
            game_.startNewShoeWithSeedForTest(seed);
            lastSeed_ = seed;
            generation_ = game_.shoeGenerationForTest();
            controlled_ = false;
        }

        // Pin a CONTROLLED deck (the B20 remedy): where a test asserts EXACT round counts, a
        // seeded real shuffle is not enough — it makes the order reproducible but the count
        // still depends on what the shoe deals (a natural parks a round in OfferInsurance).
        // An all-8s deck means no naturals, so no insurance prompt and no auto-settle can
        // change how many rounds settle. Game::setDeck does not bump shoeGeneration, so this
        // pin clears the crossing debt itself.
        explicit PinnedShoe(Game& game, const std::vector<Card>& controlledDeck)
            : game_(game)
        {
            game_.setDeck(controlledDeck);
            generation_ = game_.shoeGenerationForTest();
            controlled_ = true;
        }

        // Re-pin mid-test: a real shuffled shoe from `seed`.
        void pin(unsigned long long seed = kShoeSeed)
        {
            game_.startNewShoeWithSeedForTest(seed);
            lastSeed_ = seed;
            controlled_ = false;
            debt_ = 0;
            generation_ = game_.shoeGenerationForTest();
        }

        // Re-pin mid-test with an exact card order (exact-count assertions).
        void pinControlled(const std::vector<Card>& controlledDeck)
        {
            game_.setDeck(controlledDeck);
            controlled_ = true;
            debt_ = 0;
            generation_ = game_.shoeGenerationForTest();
        }

        // Fold in every boundary the game took since the last pin. Each generation bump is one
        // crossing; nothing here re-seeds.
        void sync()
        {
            const int live = game_.shoeGenerationForTest();
            if (live > generation_)
            {
                debt_ += static_cast<unsigned>(live - generation_);
                generation_ = live;
            }
        }

        // Boundaries crossed since the last pin that were NOT followed by a re-pin.
        unsigned unreseededCrossings()
        {
            sync();
            return debt_;
        }

        bool reseeded() const { return debt_ == 0; }

        // The current shoe's order, digested. Reading it is what makes a test's "the shoe is
        // this shoe" claim checkable.
        ShoeFingerprint shoe()
        {
            sync();
            return fingerprint(game_.deckCardsForTest());
        }

        // The seed this harness last pinned (0 for a controlled deck). Lets a caller ask which
        // shoe it is standing on without re-deriving it.
        unsigned long long pinnedSeed() const { return lastSeed_; }

        // True when the last pin was an exact card order rather than a seeded shuffle — i.e.
        // whether this test stands on a CONTROLLED deck (the B20 shape: exact round counts).
        bool pinIsControlled() const { return controlled_; }

        // Throw BoundaryViolation when a boundary went unreseeded. The message names the
        // harness, the rule and the count.
        void check()
        {
            sync();
            if (debt_ == 0)
                return;
            throw BoundaryViolation{
                std::string("test_support::determinism::PinnedShoe: ") +
                std::to_string(debt_) +
                " shoe boundary crossing(s) with no re-pin. B18/B20 rule: a test that crosses "
                "a shoe boundary must re-seed the deck afterwards (pin() for a real shuffled "
                "shoe, pinControlled() for exact-count assertions). The harness never re-seeds "
                "silently."};
        }

        // The destructor calls check() and NEVER re-seeds.
        //
        // Measured before writing this (g++ -std=c++20, /tmp/z.cpp): a throwing destructor is
        // only catchable when it is declared noexcept(false) — C++20 makes destructors
        // implicitly noexcept and the throw would call std::terminate. And a destructor that
        // throws WHILE another exception is unwinding always terminates (measured: /tmp/z2
        // aborted with "terminate called after throwing an instance of 'E'"), which is exactly
        // the shape of a failing Catch2 REQUIRE inside a scope holding a PinnedShoe. So the
        // destructor reports the debt only when nothing is already unwinding; a test that has
        // already failed stays failed, and a test that has not is caught by name.
        ~PinnedShoe() noexcept(false)
        {
            if (std::uncaught_exceptions() > 0)
                return; // a failure is already in flight; do not turn it into std::terminate
            check();
        }

      private:
        Game& game_;
        int generation_{};
        unsigned debt_{};
        unsigned long long lastSeed_{};
        bool controlled_{};
    };

    // ---------------------------------------------------------------------------
    // The trainer's own sweep goes through the same front door: StrategyTrainer's
    // startSessionWithSeedForTest is the same shape (deck.create(deckCount) then
    // shuffleWithSeed(*seed)) as Game::startNewShoeWith, so a pinned trainer session and a
    // pinned game shoe are the same kind of object.
    // ---------------------------------------------------------------------------
    inline void pinTrainer(StrategyTrainer& trainer, int deckCount, int seconds, unsigned long long seed = kShoeSeed)
    {
        trainer.startSessionWithSeedForTest(deckCount, seconds, seed);
    }

} // namespace determinism
} // namespace test_support