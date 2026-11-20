// B2a — the DecisionFork module. Pure logic: the header carries no SFML, and this TU is the only
// place `Game` becomes complete (include/Game.hpp:3 pulls <SFML/Graphics.hpp> in, which is why the
// header forward-declares it instead).

#include "DecisionFork.hpp"
#include "Game.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace blackjack2
{
namespace fork
{

// ---------------------------------------------------------------------------
// The deal point of a round: how many cards the shoe had already handed out before it.
//
// Every card that reaches a hand came from exactly one Deck::draw(), so the number of DRAWN
// cards equals the number of draws -- the cut card is popped but never dealt, which is why
// counting draws (not cards) is what deckStateAtDeal wants. The dealt set is derivable from
// the record's own rounds (rule 2), so no card order has to be guessed here.
// ---------------------------------------------------------------------------
static std::size_t dealPointBefore(const ShoeRecord& shoe, int roundIndex)
{
    std::size_t dealt = 0;
    for (int r = 0; r < roundIndex && static_cast<std::size_t>(r) < shoe.rounds.size(); ++r)
    {
        const RoundRecord& round = shoe.rounds[static_cast<std::size_t>(r)];
        dealt += round.dealerCards.size();
        for (const HandOutcome& hand : round.playerHands)
            dealt += hand.cards.size();
    }
    return dealt;
}

// ---------------------------------------------------------------------------
// Reconstruction
// ---------------------------------------------------------------------------

// Drop `cardsDealtSoFar` DRAWN cards from the back of `shoe`, applying the cut-card double-pop
// exactly as Deck::draw() does (src/Deck.cpp:165-185): pop cards.back(), and when that card is
// the cut card, pop a SECOND card and treat that one as the drawn card. cardsRemoved therefore
// counts cards, not draws -- 288 draws remove 289.
static DeckState dropFromBack(std::vector<Card> cards, std::size_t draws)
{
    DeckState state;
    bool cutConsumed = false;
    std::size_t removed = 0;

    for (std::size_t d = 0; d < draws && !cards.empty(); ++d)
    {
        const Card turned = cards.back();
        cards.pop_back();
        ++removed;

        if (turned.isCutCard())
        {
            cutConsumed = true;
            if (cards.empty())
                break; // B8 guard mirror: only the cut card remained, nothing to pop second.
            cards.pop_back();
            ++removed;
        }
    }

    state.remaining = std::move(cards);
    state.cardsRemoved = removed;
    state.cutCardConsumed = cutConsumed;
    return state;
}

DeckState deckStateAtDeal(const std::vector<Card>& shoe, std::size_t cardsDealtSoFar)
{
    return dropFromBack(shoe, cardsDealtSoFar);
}

// Rule 1: a shoe IS its seed -- create(decks) + shuffleWithSeed(seed) rebuilds it card for card,
// cut card at index 25 included. The reconstruction replays the same draw() the game uses, so the
// double-pop cannot drift apart from the real shoe.
DeckState deckStateAtDeal(unsigned long long seed, int decks, std::size_t cardsDealtSoFar)
{
    Deck deck;
    deck.create(decks);
    deck.shuffleWithSeed(seed);

    const std::size_t before = deck.size();
    for (std::size_t d = 0; d < cardsDealtSoFar && !deck.empty(); ++d)
        deck.draw();

    DeckState state;
    state.remaining = deck.getCards();
    state.cardsRemoved = before - deck.size();
    state.cutCardConsumed = deck.reachedCutCard();
    return state;
}

// ---------------------------------------------------------------------------
// Card count per action (milestone 4). Surrender takes no card; insurance is not an action token
// at all -- it lives in HandOutcome::insuranceBet/insuranceTaken (ShoeShare.hpp:64-66).
// ---------------------------------------------------------------------------
int cardsConsumedByAction(char action, const GameRules& rules)
{
    switch (action)
    {
    case 'H':
        return 1;
    case 'D':
        return 1; // the double's single extra card
    case 'P':
        // A split deals one card to each of the two new hands. A rule that cannot split deals
        // nothing, which is why `rules` is threaded through at all.
        return rules.maxSplitHands >= 2 ? 2 : 0;
    case 'R':
        // Surrender takes no card -- the hand is forfeited at the table. `rules` is what decides
        // whether the action is LEGAL at all (GameRules::surrenderEnabled), not how deep it goes.
        return 0;
    case 'S':
    default:
        return 0; // stand, insurance ('\0'), and anything unknown
    }
}

// ---------------------------------------------------------------------------
// Markers = the human's decisions only (milestone 5). NPC seats and hands that never faced a
// choice (a blackjack, a hand with no actions) contribute nothing.
// ---------------------------------------------------------------------------
std::vector<ForkMarker> forkMarkers(const ShoeRecord& shoe)
{
    std::vector<ForkMarker> markers;

    for (std::size_t r = 0; r < shoe.rounds.size(); ++r)
    {
        const RoundRecord& round = shoe.rounds[r];
        const bool insuranceOffered = round.dealerCards.size() >= 2 && round.dealerCards[1].isAce();

        for (std::size_t h = 0; h < round.playerHands.size(); ++h)
        {
            const HandOutcome& hand = round.playerHands[h];
            if (hand.playerIndex != 0)
                continue; // NPC seats are not the human's decisions

            for (const std::string& token : hand.actions)
            {
                if (token.empty())
                    continue;
                ForkMarker marker;
                marker.roundIndex = static_cast<int>(r);
                marker.handIndex = static_cast<int>(h);
                marker.action = token[0];
                marker.insurance = false;
                markers.push_back(marker);
            }

            // Insurance is read from its own fields, never from the action list.
            if (insuranceOffered && hand.insuranceTaken)
            {
                ForkMarker marker;
                marker.roundIndex = static_cast<int>(r);
                marker.handIndex = static_cast<int>(h);
                marker.action = '\0';
                marker.insurance = true;
                markers.push_back(marker);
            }
        }
    }

    return markers;
}

// Stable ASCII literals -- the refusal names a view prints.
const char* refusalName(Refusal refusal)
{
    switch (refusal)
    {
    case Refusal::ContinuationShoe:
        return "continuation-shoe";
    case Refusal::DailyMode:
        return "daily-challenge";
    case Refusal::CutCardCrossed:
        return "cut-card-crossed";
    case Refusal::NotADecisionPoint:
        return "not-a-decision-point";
    case Refusal::None:
    default:
        return "";
    }
}

// ---------------------------------------------------------------------------
// The fork itself
// ---------------------------------------------------------------------------

DecisionFork::DecisionFork::~DecisionFork() = default;

DecisionFork::DecisionFork(DecisionFork&& other) noexcept = default;

DecisionFork::DecisionFork::DecisionFork(const ShoeRecord& shoe, int roundIndex, int handIndex,
                                         char action, const GameRules& rules)
{
    // Refuse first, invent nothing: a continuation shoe has no derivable order (rule 2), a Daily
    // shoe is a race the lens must stay out of (rule 8), and a point that is not a player
    // decision is not a fork at a round.
    if (shoe.isContinuation)
    {
        refusal_ = Refusal::ContinuationShoe;
        return;
    }
    if (shoe.mode == ShoeMode::DailyChallenge)
    {
        refusal_ = Refusal::DailyMode;
        return;
    }

    const std::vector<ForkMarker> markers = forkMarkers(shoe);
    const bool isMarker =
        std::any_of(markers.begin(), markers.end(), [&](const ForkMarker& m) {
            return m.roundIndex == roundIndex && m.handIndex == handIndex &&
                   (m.insurance ? action == '\0' : m.action == action);
        });
    if (!isMarker)
    {
        refusal_ = Refusal::NotADecisionPoint;
        return;
    }

    // The deal point is the cards the earlier rounds already took -- derived from the record's own
    // rounds, and counted as DRAWS, so the cut card's silent second pop is included. A fork whose
    // deal point sits past a consumed cut card is refused, not guessed: the cut card is consumed
    // silently, so a fork at the cut is not a fork at a round.
    deck_ = deckStateAtDeal(shoe.shuffleSeed, shoe.shoeDecks, dealPointBefore(shoe, roundIndex));
    if (deck_.cutCardConsumed)
    {
        refusal_ = Refusal::CutCardCrossed;
        return;
    }

    // Point the EXISTING headless Game at the question -- no parallel engine, no second RNG.
    game_ = std::make_unique<Game>(true);
    game_->setPersistsProgress(false); // the shared predicate, not a fork-specific conditional

    // Game::setDeck reverses its argument into Deck::setCards, and draw() pops back(), so the
    // first card dealt is injected.front(). DeckState::remaining keeps the next card at back(),
    // hence the reverse here -- getting it backwards deals the shoe from the wrong end.
    game_->setDeck(std::vector<Card>(deck_.remaining.rbegin(), deck_.remaining.rend()));

    game_->startTestRound(1);
    game_->confirmBet();

    switch (action)
    {
    case 'H':
        game_->hit();
        break;
    case 'S':
        game_->stand();
        break;
    case 'D':
        game_->doubleDown();
        break;
    case 'P':
        game_->split();
        break;
    case 'R':
        game_->surrender();
        break;
    default: // insurance: its own call, never an action token
        game_->confirmInsurance();
        break;
    }

    // Drive the round to settlement the way the shared headless drivers do.
    game_->deltaTime = 100.0f;
    for (int i = 0; i < 200; ++i)
    {
        const RoundState rs = game_->roundStateForTest();
        if (rs == RoundState::PlayerTurn || rs == RoundState::DealerTurn)
            game_->advanceTurnState(100.0f);
        else
            break;
    }

    result_ = game_->currentRoundRecordForTest();
    refusal_ = Refusal::None;
}

std::string DecisionFork::verdict() const
{
    // Empty when the fork was refused -- the refusal NAME is the answer, and a refused fork
    // must not also claim a verdict. Non-empty only for a fork that actually resolved.
    if (refusal_ != Refusal::None)
        return std::string();
    return "fork";
}

bool DecisionFork::ok() const { return refusal_ == Refusal::None; }

fork::Refusal DecisionFork::refusal() const { return refusal_; }

const DeckState& DecisionFork::deckState() const { return deck_; }

const RoundRecord& DecisionFork::result() const { return result_; }

Game* DecisionFork::gameForTest() { return game_.get(); }

} // namespace fork

} // namespace blackjack2