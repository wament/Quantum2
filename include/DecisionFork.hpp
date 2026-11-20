// B2a — the DecisionFork module: "what would have happened if I'd chosen differently?"
//
// Pure logic: no window type, no graphics-library type, no profile. A fork is a study lens,
// never authoritative -- it touches no PlayerStats, no longHistory, no achievements, no bankroll.
// This header is deliberately free of the graphics library's name (postcheck 4 greps it for that
// substring and fails on a hit), which is why `Game` is only forward-declared here and held as
// std::unique_ptr<Game>, with the destructor defined out-of-line in the .cpp: a defaulted header
// destructor would need the complete type and would not compile.

#pragma once

#include <vector>
#include <cstddef>
#include <string>
#include <memory>

#include "Card.hpp"
#include "Deck.hpp"
#include "GameRecord.hpp"
#include "GameRules.hpp"

class Game;
// The module's namespace. `fork` is the name every consumer writes (B2b calls fork::deckStateAtDeal,
// fork::forkMarkers, fork::refusalName), but a namespace named `fork` at global scope collides with
// the POSIX fork() that <unistd.h> declares -- test_support.hpp pulls it in, and GCC rejects a
// namespace and a function of the same name in one scope. So the real namespace is nested one
// level in and re-exported by the using-directive at the bottom, which keeps `fork::` spelling
// working everywhere.
namespace blackjack2
{
namespace fork
{

// ---------------------------------------------------------------------------
// The reconstructed shoe at a deal point.
//
// `remaining` is in DECK INTERNAL ORDER: index 0 is the deepest card and back() is the next
// card Deck::draw() returns -- because draw() pops cards.back() (src/Deck.cpp:170). Callers
// that hand this to Game::setDeck must reverse it (setDeck reverses its argument into
// Deck::setCards), so the first card dealt is injected.front().
//
// `cardsRemoved` counts cards REMOVED, not draws: when draw() turns the cut card it pops a
// second card and returns that one (Deck.cpp:173-182), so 288 draws remove 289 cards. That
// off-by-one is the bug that bites hardest -- nothing looks wrong on screen.
// ---------------------------------------------------------------------------
struct DeckState
{
    std::vector<Card> remaining;
    std::size_t cardsRemoved = 0;
    bool cutCardConsumed = false;
};

// Rebuild a shoe from its own record (rule 1: a shoe IS its seed) and drop the first
// `cardsDealtSoFar` DRAWN cards from the back, applying the cut-card double-pop.
DeckState deckStateAtDeal(unsigned long long seed, int decks, std::size_t cardsDealtSoFar);

// The same drop applied to a shoe whose order is already known. Never drops from the front.
DeckState deckStateAtDeal(const std::vector<Card>& shoe, std::size_t cardsDealtSoFar);

// How many cards a chosen action takes from the shoe: 'H' 1, 'D' 1 (the double's single
// draw), 'S' 0, 'P' 2 (one to each of the two new hands), 'R' 0, and 0 for the insurance
// marker -- insurance is its own HandOutcome field, never an action token (ShoeShare.hpp:64).
int cardsConsumedByAction(char action, const GameRules& rules);

// ---------------------------------------------------------------------------
// A fork marker: one per decision the HUMAN actually faced. Keyed (roundIndex, handIndex).
// `insurance` marks the insurance offer, whose `action` is then '\0'.
// ---------------------------------------------------------------------------
struct ForkMarker
{
    int roundIndex = -1;
    int handIndex = -1;
    char action = '\0';
    bool insurance = false;
};

std::vector<ForkMarker> forkMarkers(const ShoeRecord& shoe);

// ---------------------------------------------------------------------------
// Why a fork was refused, named. A refusal never invents a RoundRecord.
// The continuation name is exactly "continuation-shoe" (rule 2: a seed describes a FRESH
// shoe only; past a mid-shoe reshuffle the order is not derivable).
// ---------------------------------------------------------------------------
enum class Refusal
{
    None,
    ContinuationShoe,
    DailyMode,
    CutCardCrossed,
    NotADecisionPoint
};

const char* refusalName(Refusal);

// ---------------------------------------------------------------------------
// One fork: the single decision at (roundIndex, handIndex) replaced by `action`, resolved
// on a throwaway headless Game. Fork depth is ONE decision, not a walk -- the rest of the
// shoe drifts and is v2.
// ---------------------------------------------------------------------------
class DecisionFork
{
  public:
    DecisionFork(const ShoeRecord& shoe, int roundIndex, int handIndex, char action, const GameRules& rules);

    // Out-of-line: Game is incomplete here, so a defaulted header destructor cannot compile.
    ~DecisionFork();

    DecisionFork(DecisionFork&& other) noexcept;
    DecisionFork(const DecisionFork&) = delete;

    bool ok() const;
    Refusal refusal() const;
    const DeckState& deckState() const;
    const RoundRecord& result() const;
    std::string verdict() const;

    // The fork's own headless Game, so a test can prove it never wrote to a profile.
    Game* gameForTest();

  private:
    std::unique_ptr<Game> game_;
    DeckState deck_;
    RoundRecord result_;
    Refusal refusal_ = Refusal::None;
};

} // namespace fork

} // namespace blackjack2

// Re-export so `fork::` names resolve from any TU that includes this header -- this is the
// spelling every consumer (B2b, the tests) writes.
using namespace blackjack2;