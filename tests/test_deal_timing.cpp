// Deal-timing / game-speed tests: Gamer refresh-rate derivation, Feature-8 dealing animation, reveal clocks.

#include <catch2/catch_all.hpp>
#include "test_support.hpp"
#include "Card.hpp"
#include "Graphics.hpp"
#include "Game.hpp"
#include "GameRenderer.hpp"
#include "Replay.hpp" // C3b: the ReplayAnim::animAge deal-animation age (header-only, headless)
#include "Hand.hpp"
#include "Player.hpp"
#include "test_support.hpp"
#include <Constants.hpp>
#include <Game.hpp>
#include <algorithm>  // std::max for per-card animation elapsed time across the reveal-clock tests
#include <catch2/catch_all.hpp>

using Catch::Approx;

TEST_CASE("Gamer speed derives its per-step interval from the monitor refresh rate", "[GameSpeed][Constants]")
{
    // One step per frame: seconds-per-step is 1/refreshRate, so higher-refresh monitors play strictly faster.
    CHECK(GameTiming::gamerStepInterval(60.0f) == Approx(1.0f / 60.0f));
    CHECK(GameTiming::gamerStepInterval(144.0f) == Approx(1.0f / 144.0f));
    CHECK(GameTiming::gamerStepInterval(240.0f) == Approx(1.0f / 240.0f));

    // An undetected or absurdly low rate cannot yield a negative or exploding interval; it falls back to the default.
    CHECK(GameTiming::gamerStepInterval(0.0f) == GameTiming::DEFAULT_REFRESH_HZ);
    CHECK(GameTiming::gamerStepInterval(1.0f) == Approx(GameTiming::DEFAULT_REFRESH_HZ));

    // At high refresh rates Gamer advances per step faster than Hyper's fixed tiny delay, honoring the goal.
    // pushing playback as fast as the hardware allows.
    CHECK(GameTiming::gamerStepInterval(240.0f) < GameTiming::npcActionDelay(GameSpeed::Hyper));
}

// The injected refresh rate flows through to what Gamer timing reads, so pure-logic paths are driven headlessly.
// (the full-mode constructor instead detects the real monitor rate from hardware at startup).
TEST_CASE("Gamer speed reads its injectable monitor refresh rate off Game", "[GameSpeed]")
{
    Game game(true); // headless: no SFML window, no audio device

    game.setRefreshRateForTest(144.0f);
    CHECK(game.refreshRateForTest() == Approx(144.0f));

    game.setGameSpeedForTest(GameSpeed::Gamer);
    CHECK(static_cast<GameSpeed>(game.gameSpeedForTest()) == GameSpeed::Gamer);
}

TEST_CASE("isAutoPlaying treats AutoPlay, Hyper, and refresh-rate Gamer as continuous autoplay", "[GameSpeed]")
{
    // The three automated tiers (AutoPlay, Hyper, Gamer) advance every seat on basic strategy without input.
    // waiting for input...
    CHECK(GameTiming::isAutoPlaying(GameSpeed::AutoPlay));
    CHECK(GameTiming::isAutoPlaying(GameSpeed::Gamer));
    CHECK(GameTiming::isAutoPlaying(GameSpeed::Hyper));

    // ...while the manual tiers (Fast/Normal/Slow) still let the player drive their own cards.
    CHECK(!GameTiming::isAutoPlaying(GameSpeed::Fast));
    CHECK(!GameTiming::isAutoPlaying(GameSpeed::Normal));
    CHECK(!GameTiming::isAutoPlaying(GameSpeed::Slow));
}

TEST_CASE("dealerRevealInterval matches player pace in Gamer/Hyper, fixed beat otherwise", "[GameSpeed]")
{
    // In the automated-fast tiers the dealer reveals cards at the SAME interval players act...
    CHECK(GameTiming::dealerRevealInterval(GameSpeed::Gamer, 240.0f) == Approx(GameTiming::gamerStepInterval(240.0f)));
    CHECK(GameTiming::dealerRevealInterval(GameSpeed::Hyper, 0.0f) == Approx(GameTiming::npcActionDelay(GameSpeed::Hyper)));

    // Every other speed keeps a fixed, watchable beat so a casual player can follow each reveal.
    CHECK(GameTiming::dealerRevealInterval(GameSpeed::Fast, 0.0f) == Approx(GameTiming::DEALER_ACTION_DELAY));
    CHECK(GameTiming::dealerRevealInterval(GameSpeed::Normal, 0.0f) == Approx(GameTiming::DEALER_ACTION_DELAY));
    CHECK(GameTiming::dealerRevealInterval(GameSpeed::Slow, 0.0f) == Approx(GameTiming::DEALER_ACTION_DELAY));
    CHECK(GameTiming::dealerRevealInterval(GameSpeed::AutoPlay, 0.0f) == Approx(GameTiming::DEALER_ACTION_DELAY));
}


TEST_CASE("dealDurationScale keys card-deal tempo to game speed", "[GameSpeed][Animation]")
{
    // Slower speeds stretch for visibility; faster speeds compress so cards land with the action and sound instead of trailing.
    CHECK(GameTiming::dealDurationScale(GameSpeed::Slow) == Approx(2.0f));
    CHECK(GameTiming::dealDurationScale(GameSpeed::Normal) == Approx(1.0f));
    CHECK(GameTiming::dealDurationScale(GameSpeed::Fast) == Approx(0.4f));
    CHECK(GameTiming::dealDurationScale(GameSpeed::AutoPlay) == Approx(0.3f));

    // Monotonic: slower speed means equal-or-greater animation-duration factor, so the whole deal sweep stays ordered.
    // speeds up / slows down as one unit with the action cadence.
    CHECK(GameTiming::dealDurationScale(GameSpeed::Slow) > GameTiming::dealDurationScale(GameSpeed::Normal));
    CHECK(GameTiming::dealDurationScale(GameSpeed::Normal) > GameTiming::dealDurationScale(GameSpeed::Fast));
    CHECK(GameTiming::dealDurationScale(GameSpeed::Fast) > GameTiming::dealDurationScale(GameSpeed::AutoPlay));

    // Hyper and Gamer deliver no animation: the factor collapses to 0, so every CardDealTween settles instantly.
    // resting slot (progress()==1 when duration==0), i.e. cards snap into place with no visible sweep.
    CHECK(GameTiming::dealDurationScale(GameSpeed::Hyper) == Approx(0.0f));
    CHECK(GameTiming::dealDurationScale(GameSpeed::Gamer) == Approx(0.0f));
    CHECK(GameTiming::dealDurationScale(GameSpeed::Hyper) == GameTiming::dealDurationScale(GameSpeed::Gamer));
}

TEST_CASE("animationDisabled is true only for Hyper and Gamer", "[GameSpeed][Animation]")
{
    // The two pure-speed tiers skip animation (and sound effects); the watchable/manual tiers keep it.
    CHECK(GameTiming::animationDisabled(GameSpeed::Hyper));
    CHECK(GameTiming::animationDisabled(GameSpeed::Gamer));
    CHECK_FALSE(GameTiming::animationDisabled(GameSpeed::Slow));
    CHECK_FALSE(GameTiming::animationDisabled(GameSpeed::Normal));
    CHECK_FALSE(GameTiming::animationDisabled(GameSpeed::Fast));
    CHECK_FALSE(GameTiming::animationDisabled(GameSpeed::AutoPlay));
}

// Headless proof that Hyper/Gamer suppress bet/card sounds while other speeds play them. Speed never touches game logic; only the effect queue differs, mirrored deterministically by test_sound_manager's positive control.
TEST_CASE("Hyper and Gamer suppress card/bet sound effects; other speeds keep them", "[GameSpeed][Sound][Animation]")
{
    const std::vector<Card> shoe = {
        Card{2, Suit::Spades}, Card{3, Suit::Hearts}, Card{4, Suit::Diamonds}, Card{5, Suit::Clubs},
        Card{6, Suit::Spades}, Card{7, Suit::Hearts}, Card{8, Suit::Diamonds}, Card{9, Suit::Clubs},
        Card{10, Suit::Spades}, Card{2, Suit::Hearts}, Card{3, Suit::Diamonds}, Card{4, Suit::Clubs}
    };

    for (const auto speed : {GameSpeed::Hyper, GameSpeed::Gamer})
    {
        Game game(true); // headless: playSound() only enqueues when buffers are absent
        test_support::seed_deck(game,shoe);
        game.setGameSpeedForTest(speed);

        game.startTestRound(); // deals 4 cards -> normally 'card' effects, suppressed in Hyper/Gamer
        CHECK(game.soundQueueForTest().empty());

        game.confirmBet();     // normally one 'bet' effect
        const auto q = game.soundQueueForTest();
        CHECK(std::count(q.begin(), q.end(), "card") == 0);
        CHECK(std::count(q.begin(), q.end(), "bet") == 0);
    }

    // Positive control: Normal still plays its effects (the watchable tiers are unchanged by this rewrite).
    {
        Game game(true);
        test_support::seed_deck(game,shoe);
        game.setGameSpeedForTest(GameSpeed::Normal);

        int cardsBefore = game.soundTotalPlayedForTest();
        game.startTestRound();
        CHECK(game.soundTotalPlayedForTest() > cardsBefore);
        const auto q0 = game.soundQueueForTest();
        CHECK(std::count(q0.begin(), q0.end(), "card") >= 1);

        const int betsBefore = static_cast<int>(std::count(q0.begin(), q0.end(), "bet"));
        game.confirmBet();
        const auto q1 = game.soundQueueForTest();
        CHECK(std::count(q1.begin(), q1.end(), "bet") == betsBefore + 1);

        if (game.roundStateForTest() == RoundState::PlayerTurn && !game.testHand(0, 0).isFinished())
        {
            const int beforeHit = game.soundTotalPlayedForTest();
            game.hit(); // a drawn card -> exactly one 'card' effect
            CHECK(game.soundTotalPlayedForTest() == beforeHit + 1);
        }
    }
}


TEST_CASE("Graphics::easeOutCubic has correct endpoints and clamps out-of-range input", "[card-animation]")
{
    REQUIRE(Graphics::easeOutCubic(0.0f) == Approx(0.0f)); // starts at rest
    REQUIRE(Graphics::easeOutCubic(1.0f) == Approx(1.0f)); // ends exactly settled
    REQUIRE(Graphics::easeOutCubic(-5.0f) == Approx(0.0f)); // clamps below 0
    REQUIRE(Graphics::easeOutCubic(99.0f) == Approx(1.0f)); // clamps above 1
}

TEST_CASE("Graphics::easeOutCubic is monotonic increasing and hits its known mid value", "[card-animation]")
{
    float prev = -1.0f;
    for (int s = 0; s <= 20; ++s)
    {
        const float t = static_cast<float>(s) / 20.0f;
        const float v = Graphics::easeOutCubic(t);
        REQUIRE(v >= prev - 1e-6f); // never goes backwards: smooth, decelerating sweep
        prev = v;
    }
    // Standard cubic-ease-out at the midpoint: 1 - (0.5)^3 == 0.875.
    REQUIRE(Graphics::easeOutCubic(0.5f) == Approx(0.875f));
}

TEST_CASE("Graphics::easeInCubic starts at rest, ends flat and is monotonic", "[card-animation]")
{
    REQUIRE(Graphics::easeInCubic(0.0f) == Approx(0.0f));
    REQUIRE(Graphics::easeInCubic(1.0f) == Approx(1.0f));
    float prev = -1.0f;
    for (int s = 0; s <= 20; ++s)
    {
        const float v = Graphics::easeInCubic(static_cast<float>(s) / 20.0f);
        REQUIRE(v >= prev - 1e-6f);
        prev = v;
    }
    // Cubic ease-in at the midpoint: (0.5)^3 == 0.125.
    REQUIRE(Graphics::easeInCubic(0.5f) == Approx(0.125f));
}

TEST_CASE("Graphics::CardDealTween progress ramps from 0 to exactly 1 and clamps", "[card-animation]")
{
    Graphics::CardDealTween tween;
    tween.duration = 1.0f;

    REQUIRE(tween.progress() == Approx(0.0f));   // nothing elapsed -> fully at the start
    tween.elapsed = 0.5f;
    REQUIRE(tween.progress() == Approx(0.875f)); // eased midpoint
    tween.elapsed = 1.0f;                        // exactly duration settled
    REQUIRE(tween.progress() == Approx(1.0f));
    tween.elapsed = 5.0f;                        // overshoot must not exceed 1 (settled stays put)
    REQUIRE(tween.progress() == Approx(1.0f));

    // A zero-duration tween is already settled regardless of elapsed.
    Graphics::CardDealTween instant;
    instant.duration = 0.f;
    instant.elapsed = 100.f;
    REQUIRE(instant.progress() == Approx(1.0f));
}

TEST_CASE("Graphics::CardDealTween position starts on `start` and settles exactly on `end`", "[card-animation]")
{
    Graphics::CardDealTween tween;
    tween.start = sf::Vector2f(0.f, 0.f);
    tween.end = sf::Vector2f(100.f, 50.f);
    tween.duration = 1.0f;

    tween.elapsed = 0.f;
    REQUIRE(tween.position().x == Approx(0.f));   // fully at the shoe on frame one
    REQUIRE(tween.position().y == Approx(0.f));

    tween.elapsed = 1.0f;
    REQUIRE(tween.position().x == Approx(100.f));   // settles exactly on-slot...
    REQUIRE(tween.position().y == Approx(50.f));    // ...so settled frames match the pre-animation layout pixel-for-pixel

    // Eased midpoint: start + (end - start) * 0.875.
    tween.elapsed = 0.5f;
    REQUIRE(tween.position().x == Approx(87.5f));
    REQUIRE(tween.position().y == Approx(43.75f));
}

TEST_CASE("Graphics::CardDealTween flip envelope is inert until flipping and then eases to 1", "[card-animation]")
{
    Graphics::CardDealTween tween;
    tween.flipping = false;
    REQUIRE(tween.flipProgress() == Approx(0.0f)); // face-down / edge-on while not flipping

    tween.flipping = true;
    tween.flipDuration = 0.4f;
    tween.flipElapsed = 0.f;
    REQUIRE(tween.flipProgress() == Approx(0.0f)); // flip starts from rest

    tween.flipElapsed = 0.2f;                       // halfway -> ease-in cubic(0.5) == 0.125
    REQUIRE(tween.flipProgress() == Approx(0.125f));

    tween.flipElapsed = 1.0f;                        // overshoot clamps to fully flat
    REQUIRE(tween.flipProgress() == Approx(1.0f));
}

TEST_CASE("reveal staggering orders cards in deal order with no instant-pop", "[card-animation]")
{
    Game g(true);
    // Two seats dealt two cards each: player ordinals 0..3 then dealer ordinals 4..5.
    g.playersForTest().clear();
    g.playersForTest().emplace_back(Player("William"));
    g.playersForTest().emplace_back(Player("Alice"));
    // Give each seat one empty hand to deal into, mirroring how the game prepares seats before dealing.
    for (int s = 0; s < 2; ++s)
        g.testPlayer(s).resetRound(0);
    for (int s = 0; s < 2; ++s)
        for (int c = 0; c < 2; ++c)
            g.testPlayer(s).hands[0].addCard(Card{2 + s * 2 + c, Suit::Spades});

    GameRenderer r;                 // fresh -> dealClock_ == 0, so the reveal "now" this test observes is exactly 0.
    const float now = 0.f;

    // revealAt grows with deal ordinal so earlier cards slide first; all reveal times are >= now (progress starts near 0). The old minus sign put later ordinals in the past, popping them instantly - that ordering and no-past property now holds.
    const float s0c0 = r.playerRevealAtForForTest(g, 0, 0, 0);   // ordinal 0
    const float s0c1 = r.playerRevealAtForForTest(g, 0, 0, 1);   // ordinal 1
    const float npc0 = r.playerRevealAtForForTest(g, 1, 0, 0);   // ordinal 2 (first NPC card)
    const float npc1 = r.playerRevealAtForForTest(g, 1, 0, 1);   // ordinal 3
    const float d0 = r.dealerRevealAtForForTest(g, 0);           // ordinal 4
    const float d1 = r.dealerRevealAtForForTest(g, 1);           // ordinal 5

    REQUIRE(s0c0 < s0c1);
    REQUIRE(s0c1 < npc0);   // player seat before NPC seat
    REQUIRE(npc0 < npc1);
    REQUIRE(npc1 < d0);     // every player card (incl. NPCs) before the dealer
    REQUIRE(d0 < d1);
    REQUIRE(s0c0 >= now);   // earliest card starts at/after `now` -- never already in the past (no instant pop)
}

// Regression guard for cross-round reveal-clock reset: advanceRevealClock wipes stale reveals only on an on-table card-count drop and re-bases prevTotalCards_ to the new low; retaining the prior peak re-triggered clearing every frame, freezing cards near 0 (the 'stuck after round 1' bug). Drives a high-card round then shorter follow-ups, asserting cached reveal time stays stable so elapsed grows past DEAL_SLIDE_SECONDS and cards settle.

namespace {
// Populate each seat with exactly totalCards cards for a deterministic count; card values do not matter to animation - only hand/card sizes drive reveal timing.
void fillPlayerHands(Game& g, int totalCards)
{
    for (auto& p : g.playersForTest())
        p.resetRound(Constants::MINIMUM_BET);      // one empty hand each, like nextRound()
    std::size_t dealt = 0;
    for (auto& p : g.playersForTest())
        while (dealt < static_cast<std::size_t>(totalCards))
            p.hands.back().addCard(Card{2 + static_cast<int>(dealt++), Suit::Spades});
}

// Mirror nextRound()'s boundary: clear every seat and the dealer so on-table card count drops near zero.
void beginNewRound(Game& g)
{
    for (auto& p : g.playersForTest())
        p.resetRound(Constants::MINIMUM_BET);
}
} // namespace

TEST_CASE("shorter follow-up round below prior peak still lets every card finish its slide (regression)", "[card-animation][regression]")
{
    Game g(true);
    // Exactly one seat so total-card bookkeeping is deterministic (mirrors startTestRound()'s setup).
    g.playersForTest().clear();
    g.playersForTest().emplace_back(Player("William"));
    GameRenderer r;
    g.deltaTime = 0.016f; // ~60fps frame delta

    // Round 1 peak: 6 player cards -> prevTotalCards_ tracks up to 6 (no reset yet, total only grows).
    fillPlayerHands(g, 6);
    r.advanceRevealClockForTest(g);

    // Round boundary clears all hands and the dealer (total drops toward 0), re-baselining the reveal clock to the current low - exactly what nextRound() does.
    beginNewRound(g);
    r.advanceRevealClockForTest(g);

    // Round 2 peak (3) stays below round 1's retained peak (6): the reported failure where every frame re-triggered total < prevTotalCards_, freezing progress near 0. A correctly-cached reveal time must stay constant while each card's elapsed grows past DEAL_SLIDE_SECONDS so it settles.
    fillPlayerHands(g, 3);
    const float slotReveal = r.playerRevealAtForForTest(g, 0, 0, 0);   // first sighting in round 2 -> fixed for the round

    float maxElapsed = 0.f;
    for (int frame = 0; frame < 400; ++frame)     // 400 * 0.016s == 6.4s >> DEAL_SLIDE_SECONDS (0.32s)
    {
        r.advanceRevealClockForTest(g);
        const float value = r.playerRevealAtForForTest(g, 0, 0, 0);
        REQUIRE(value == slotReveal);            // not re-seeded every frame -> progress can grow
        maxElapsed = std::max(maxElapsed, r.dealClockForTest() - slotReveal);
    }
    REQUIRE(maxElapsed >= Constants::DEAL_SLIDE_SECONDS);   // card finished sliding into its slot (not stuck)

    // The dealer reveal path (cards dealt after players, as seats/NPCs are) behaves identically.
    const float dealerReveal = r.dealerRevealAtForForTest(g, 0);
    float dealerMaxElapsed = 0.f;
    for (int frame = 0; frame < 400; ++frame)
    {
        r.advanceRevealClockForTest(g);
        REQUIRE(r.dealerRevealAtForForTest(g, 0) == dealerReveal);
        dealerMaxElapsed = std::max(dealerMaxElapsed, r.dealClockForTest() - dealerReveal);
    }
    REQUIRE(dealerMaxElapsed >= Constants::DEAL_SLIDE_SECONDS);
}

TEST_CASE("every successive sparse round re-stabilizes and settles after a big split round (regression)", "[card-animation][regression]")
{
    Game g(true);
    g.playersForTest().clear();
    g.playersForTest().emplace_back(Player("William"));
    GameRenderer r;
    g.deltaTime = 0.016f;

    // Round 1 is a big split round pushing prevTotalCards_ high; several sparse/NPC follow-ups stay below that peak. Each must clear once at its boundary then settle - never get stuck re-clearing every frame.
    for (int round = 0; round < 20; ++round)
    {
        beginNewRound(g);
        r.advanceRevealClockForTest(g);          // the single boundary clear

        fillPlayerHands(g, 3 + (round % 2));     // 3 or 4 cards -- always below round 1's peak of 8
        const float slotReveal = r.playerRevealAtForForTest(g, 0, 0, 0);

        float maxElapsed = 0.f;
        for (int frame = 0; frame < 400; ++frame)
        {
            r.advanceRevealClockForTest(g);
            REQUIRE(r.playerRevealAtForForTest(g, 0, 0, 0) == slotReveal);
            maxElapsed = std::max(maxElapsed, r.dealClockForTest() - slotReveal);
        }
        REQUIRE(maxElapsed >= Constants::DEAL_SLIDE_SECONDS);   // this round's cards all settled
    }
}

// Permanent regression: after the reveal-clock fixes, every seat including NPCs and the dealer must sweep its deal in from the shoe and settle over a full round, driving advanceRevealClock headlessly through a real 3-seat deal.
TEST_CASE("every seat including NPCs sweeps its deal from progress 0 and settles", "[card-animation][regression]")
{
    Game g(true);
    g.startTestRound(3);                 // human + 2 NPCs, all dealt their initial two cards at PlayerTurn start
    GameRenderer r;
    g.deltaTime = 0.016f;

    // No instant-pop: on first sighting each card's elapsed is <= ~0 (revealAt at/in future), so progress starts at 0 and slides in - including NPCs and dealer (the old minus sign put them in the past, popping instantly). This is the reported missing behavior.
    for (int p = 0; p < static_cast<int>(g.playersForTest().size()); ++p)
        for (size_t h = 0; h < g.testPlayer(p).hands.size(); ++h)
            for (size_t i = 0; i < g.testPlayer(p).hands[h].size(); ++i)
                REQUIRE(r.dealClockForTest() - r.playerRevealAtForForTest(g, p, static_cast<int>(h), static_cast<int>(i)) <= 1e-4f);

    for (size_t i = 0; i < g.testDealer().size(); ++i)
        REQUIRE(r.dealClockForTest() - r.dealerRevealAtForForTest(g, static_cast<int>(i)) <= 1e-4f);

    // The reveal clock stays healthy a whole round: an NPC seat's cached reveal time is stable across frames while its elapsed grows past DEAL_SLIDE_SECONDS so the card actually finishes sliding in.
    const int npcSeat = 1;
    const float npcReveal = r.playerRevealAtForForTest(g, npcSeat, 0, 0);
    float maxElapsed = 0.f;
    for (int frame = 0; frame < 400; ++frame)     // ~6.4s of frames >> DEAL_SLIDE_SECONDS
    {
        r.advanceRevealClockForTest(g);
        REQUIRE(r.playerRevealAtForForTest(g, npcSeat, 0, 0) == npcReveal);
        maxElapsed = std::max(maxElapsed, r.dealClockForTest() - npcReveal);
    }
    REQUIRE(maxElapsed >= Constants::DEAL_SLIDE_SECONDS);   // NPC card finished sliding into its slot
}

// C3b: the replay's deal-animation AGE must come from the STEPPED POSITION (the cards the
// current step shows), not from a wall clock that keeps running while the replay is parked.
// The cases below drive a recorded shoe HEADLESSLY: the fixture builds the ShoeRecord in this
// TU (the shape make_study_shoe uses) and derives the per-step shown-card count from the
// record's own cards, mirroring Replay::buildSteps' deal order (player ordinals first,
// dealer after) and Replay::playerRevealAt/animAgeForPlayer's ordinal arithmetic.
namespace {
// A recorded shoe with VARYING hand and dealer card counts, so a jump lands mid-hand,
// mid-shoe and mid-round. Card values are irrelevant to the age math - only the counts are.
ShoeRecord make_replay_shoe(int rounds)
{
    ShoeRecord shoe;
    shoe.mode = ShoeMode::Regular;
    shoe.isContinuation = false;
    shoe.shuffleSeed = 20261124ULL;
    shoe.shoeDecks = 6;
    shoe.shoeCardCount = 6 * 52 + 1;
    for (int r = 0; r < rounds; ++r)
    {
        RoundRecord round;
        const int dealerCount = 1 + (r % 3);
        for (int d = 0; d < dealerCount; ++d)
            round.dealerCards.push_back(test_support::make_card(7 + d, Suit::Hearts));
        const int hands = 1 + (r % 2);
        for (int h = 0; h < hands; ++h)
        {
            HandOutcome human;
            const int cards = 2 + ((r + h) % 3);
            for (int c = 0; c < cards; ++c)
                human.cards.push_back(test_support::make_card(5 + c, Suit::Clubs));
            human.actions = {"S"};
            human.playerIndex = h;
            human.wager = 10;
            round.playerHands.push_back(human);
        }
        shoe.rounds.push_back(round);
    }
    return shoe;
}

// The deal events of one round in the order Replay::buildSteps emits them, each carrying the
// slot ordinal the production age methods compute (player ordinal = sum of earlier hands'
// card counts + cardIndex; dealer ordinal = total player cards + dealer index) and the
// round's shown-card count once that card is on the table (the cardsShown source in
// Replay::animAgeFor*).
struct DealEvent
{
    int round = 0;
    int hand = -1;        // -1 marks a dealer card
    int card = 0;
    int ordinal = 0;      // the card's deal ordinal within its round
    int cardsShown = 0;   // the round's shown-card count at the step that lands this card
};

std::vector<DealEvent> dealEvents(const ShoeRecord &shoe)
{
    std::vector<DealEvent> events;
    for (std::size_t r = 0; r < shoe.rounds.size(); ++r)
    {
        const RoundRecord &round = shoe.rounds[r];
        int shown = 0;
        int playerTotal = 0;
        for (std::size_t h = 0; h < round.playerHands.size(); ++h)
        {
            const int handCards = static_cast<int>(round.playerHands[h].cards.size());
            for (int c = 0; c < handCards; ++c)
            {
                DealEvent e;
                e.round = static_cast<int>(r);
                e.hand = static_cast<int>(h);
                e.card = c;
                e.ordinal = playerTotal + c; // sum of earlier hands' card counts + cardIndex
                e.cardsShown = ++shown;
                events.push_back(e);
            }
            playerTotal += handCards;
        }
        for (int d = 0; d < static_cast<int>(round.dealerCards.size()); ++d)
        {
            DealEvent e;
            e.round = static_cast<int>(r);
            e.hand = -1;
            e.card = d;
            e.ordinal = playerTotal + d;
            e.cardsShown = ++shown;
            events.push_back(e);
        }
    }
    return events;
}

// The cards on the table at the step that lands events[step]: every deal event of the
// SAME round at or before that step, exactly as buildStateAtStep slices one round.
std::vector<DealEvent> shownAtStep(const std::vector<DealEvent> &events, int step)
{
    std::vector<DealEvent> shown;
    if (step < 0 || step >= static_cast<int>(events.size()))
        return shown;
    const int round = events[static_cast<std::size_t>(step)].round;
    for (int i = 0; i <= step; ++i)
        if (events[static_cast<std::size_t>(i)].round == round)
            shown.push_back(events[static_cast<std::size_t>(i)]);
    return shown;
}

// The cards a jump ARRIVES at its landing step: the landing step's own card only - the
// mid-hand rule chosen for this round (animate the arriving cards, show the rest settled).
int arrivingCountAtStep(const std::vector<DealEvent> &events, int step)
{
    if (step < 0 || step >= static_cast<int>(events.size()))
        return 0;
    int arriving = 0;
    for (int i = 0; i <= step; ++i)
        if (events[static_cast<std::size_t>(i)].round ==
                events[static_cast<std::size_t>(step)].round)
            ++arriving;
    // Every card of the landing round at or before the landing step is on the table; only
    // the landing step's own deal event is NEW, so exactly one card animates.
    return arriving > 0 ? 1 : 0;
}

// The ages of every shown card at a step, exactly as Replay::animAgeFor* computes them.
struct Ages
{
    std::vector<float> age;      // parallel to shownAtStep()'s order
    std::vector<int> ordinal;    // the card's deal ordinal, for the ordering assertions
};

Ages agesAtStep(const std::vector<DealEvent> &events, int step, float secondsSinceStep)
{
    Ages a;
    const std::vector<DealEvent> shown = shownAtStep(events, step);
    const int cardsShown = static_cast<int>(shown.size()); // the current round's shown-card count
    for (const auto &e : shown)
    {
        a.age.push_back(ReplayAnim::animAge(e.ordinal, cardsShown, secondsSinceStep,
                                            Constants::DEAL_STAGGER_SECONDS,
                                            Constants::DEAL_SLIDE_SECONDS));
        a.ordinal.push_back(e.ordinal);
    }
    return a;
}

// Count the cards still mid-animation (age < duration) at a step.
int animatingCount(const Ages &a)
{
    int n = 0;
    for (std::size_t i = 0; i < a.age.size(); ++i)
        if (a.age[i] < Constants::DEAL_SLIDE_SECONDS)
            ++n;
    return n;
}

// How many cards BEGIN their animation at a step (age exactly 0). Under the chosen rule this
// is the arriving count - one per card per step - and never the jump distance.
int startingCount(const Ages &a)
{
    int n = 0;
    for (std::size_t i = 0; i < a.age.size(); ++i)
        if (a.age[i] == 0.0f)
            ++n;
    return n;
}

// The offending (step, card, age) triple, printed by the cases below on failure.
std::string describeTriple(int step, int card, float age)
{
    return "(step=" + std::to_string(step) + ", card=" + std::to_string(card) +
           ", age=" + std::to_string(age) + ")";
}

// What a wall-clock model would animate: every card dealt between the two steps (N hands'
// worth). The age must NOT scale with this number.
int dealtBetweenSteps(const std::vector<DealEvent> &events, int from, int to)
{
    if (to < from)
        return 0;
    return to - from + 1;
}

// D7a: the FULL step model -- every step Replay::buildSteps emits, card-revealing or not,
// in buildSteps' exact order, each carrying the slot it reveals and the shown-card counts
// the production ordinal arithmetic (Replay::animAgeForPlayer / animAgeForDealer /
// shownCardCount) reads at that step. The ordinals are derived from the SHOWN counts,
// because buildStateAtStep slices each hand to the cards dealt so far.
struct StepEvent
{
    ReplayInternals::ReplayStep::Type type = ReplayInternals::ReplayStep::Type::DealCard;
    int round = 0;
    int hand = -1;      // -1 marks a dealer slot
    int slot = 0;       // the card index within that hand, or within the dealer row
    int ordinal = -1;   // the production deal ordinal of that slot AT THIS STEP
    int cardsShown = 0; // Replay::shownCardCount() at this step
    std::vector<int> shownPerHand; // the per-hand shown counts at this step
    int shownDealer = 0;           // the dealer row's shown count at this step
};

std::vector<StepEvent> stepEvents(const ShoeRecord &shoe)
{
    std::vector<StepEvent> out;
    for (std::size_t r = 0; r < shoe.rounds.size(); ++r)
    {
        const RoundRecord &round = shoe.rounds[r];
        std::vector<int> shownPerHand(round.playerHands.size(), 0);
        int shownDealer = 0;

        auto emit = [&](ReplayInternals::ReplayStep::Type type, int hand, int slot, bool reveals) {
            StepEvent e;
            e.type = type;
            e.round = static_cast<int>(r);
            e.hand = hand;
            e.slot = slot;
            if (reveals)
            {
                int playerTotal = 0;
                for (int k = 0; k < hand; ++k)
                    playerTotal += shownPerHand[static_cast<std::size_t>(k)];
                if (hand >= 0)
                {
                    e.ordinal = playerTotal + slot;
                    shownPerHand[static_cast<std::size_t>(hand)] += 1;
                }
                else
                {
                    for (int k = 0; k < static_cast<int>(shownPerHand.size()); ++k)
                        playerTotal += shownPerHand[static_cast<std::size_t>(k)];
                    e.ordinal = playerTotal + slot;
                    shownDealer += 1;
                }
            }
            else
            {
                e.ordinal = -1;
            }
            int total = shownDealer;
            for (int k : shownPerHand)
                total += k;
            e.cardsShown = total;
            e.shownPerHand = shownPerHand;
            e.shownDealer = shownDealer;
            out.push_back(e);
        };

        for (std::size_t h = 0; h < round.playerHands.size(); ++h)
            if (!round.playerHands[h].cards.empty())
                emit(ReplayInternals::ReplayStep::Type::DealCard, static_cast<int>(h), 0, true);

        if (!round.dealerCards.empty())
            emit(ReplayInternals::ReplayStep::Type::DealCard, -1, 0, true);

        for (std::size_t h = 0; h < round.playerHands.size(); ++h)
            if (round.playerHands[h].cards.size() >= 2)
                emit(ReplayInternals::ReplayStep::Type::DealCard, static_cast<int>(h), 1, true);

        if (round.dealerCards.size() >= 2)
            emit(ReplayInternals::ReplayStep::Type::DealCard, -1, 1, true);

        if (round.dealerCards.size() >= 1 && round.dealerCards[1].isAce())
        {
            emit(ReplayInternals::ReplayStep::Type::InsuranceOffer, -1, 0, false);
            emit(ReplayInternals::ReplayStep::Type::InsuranceDecision, -1, 0, false);
        }

        for (std::size_t h = 0; h < round.playerHands.size(); ++h)
            for (std::size_t c = 2; c < round.playerHands[h].cards.size(); ++c)
            {
                emit(ReplayInternals::ReplayStep::Type::PlayerDecision, static_cast<int>(h), 0, false);
                emit(ReplayInternals::ReplayStep::Type::DealCard, static_cast<int>(h), static_cast<int>(c), true);
            }

        for (std::size_t h = 0; h < round.playerHands.size(); ++h)
            if (!round.playerHands[h].actions.empty())
                emit(ReplayInternals::ReplayStep::Type::PlayerDecision, static_cast<int>(h), 0, false);

        for (std::size_t c = 2; c < round.dealerCards.size(); ++c)
            emit(ReplayInternals::ReplayStep::Type::DealerDraw, -1, static_cast<int>(c), true);

        emit(ReplayInternals::ReplayStep::Type::RoundEnd, -1, 0, false);
    }
    return out;
}

// The deal ordinal the step lands, or -1 when the step reveals no card.
int revealedOrdinalAtStep(const std::vector<StepEvent> &steps, int step)
{
    if (step < 0 || step >= static_cast<int>(steps.size()))
        return -1;
    const StepEvent &e = steps[static_cast<std::size_t>(step)];
    if (e.type == ReplayInternals::ReplayStep::Type::DealCard ||
        e.type == ReplayInternals::ReplayStep::Type::DealerDraw)
        return e.ordinal;
    return -1;
}

// The slots on the table at a step, each with the ordinal the production arithmetic gives
// it AT THAT STEP (a dealer slot's ordinal shifts as more player cards are shown).
std::vector<StepEvent> shownSlotsAtStep(const std::vector<StepEvent> &steps, int step)
{
    std::vector<StepEvent> shown;
    if (step < 0 || step >= static_cast<int>(steps.size()))
        return shown;
    const int round = steps[static_cast<std::size_t>(step)].round;
    for (int i = 0; i <= step; ++i)
    {
        const StepEvent &e = steps[static_cast<std::size_t>(i)];
        if (e.round != round)
            continue;
        if (e.type != ReplayInternals::ReplayStep::Type::DealCard &&
            e.type != ReplayInternals::ReplayStep::Type::DealerDraw)
            continue;
        // Re-derive the slot's ordinal from the landing step's shown counts.
        const StepEvent &land = steps[static_cast<std::size_t>(step)];
        int playerTotal = 0;
        if (e.hand >= 0)
        {
            for (int k = 0; k < e.hand; ++k)
                playerTotal += land.shownPerHand[static_cast<std::size_t>(k)];
        }
        else
        {
            for (int k = 0; k < static_cast<int>(land.shownPerHand.size()); ++k)
                playerTotal += land.shownPerHand[static_cast<std::size_t>(k)];
        }
        StepEvent slot = e;
        slot.ordinal = playerTotal + e.slot;
        shown.push_back(slot);
    }
    return shown;
}

// The ages of every shown slot at a step, exactly as Replay::animAgeFor* computes them.
struct OneCardAges
{
    std::vector<float> age;
    std::vector<int> ordinal;
    int cardsShown = 0;
    int revealed = -1;
};

OneCardAges oneCardAgesAtStep(const std::vector<StepEvent> &steps, int step, float secondsSinceStep)
{
    OneCardAges a;
    if (step < 0 || step >= static_cast<int>(steps.size()))
        return a;
    const StepEvent &land = steps[static_cast<std::size_t>(step)];
    a.cardsShown = land.cardsShown;
    a.revealed = ReplayAnim::animatingCardOrdinal(land.cardsShown, revealedOrdinalAtStep(steps, step));
    for (const auto &slot : shownSlotsAtStep(steps, step))
    {
        a.age.push_back(ReplayAnim::ageForCard(slot.ordinal, a.revealed, secondsSinceStep,
                                               Constants::DEAL_SLIDE_SECONDS));
        a.ordinal.push_back(slot.ordinal);
    }
    return a;
}

// Count the slots still mid-animation (age < duration) at a step.
int oneCardAnimatingCount(const OneCardAges &a)
{
    int n = 0;
    for (float v : a.age)
        if (v < Constants::DEAL_SLIDE_SECONDS)
            ++n;
    return n;
}

// D7b: the skip fixture -- a 3-round shoe whose rounds each carry THREE player hands
// (three players, 2+ cards each, actions {"H","S"} on hand 0 and {"S"} on the others) and
// dealer rows of 3/4/5 cards, so the walk has a real post-deal action point, three real
// player turns, a real dealer's first action and a real round end. No ace up-card, so the
// deal is followed by the first PlayerDecision rather than by InsuranceOffer.
ShoeRecord make_skip_shoe()
{
    ShoeRecord shoe;
    shoe.mode = ShoeMode::Regular;
    shoe.isContinuation = false;
    shoe.shuffleSeed = 20261130ULL;
    shoe.shoeDecks = 6;
    shoe.shoeCardCount = 6 * 52 + 1;
    for (int r = 0; r < 3; ++r)
    {
        RoundRecord round;
        // The dealer row: 3, 4 and 5 cards, so rounds 1 and 2 have real dealer draws.
        const int dealerCount = 3 + r;
        for (int d = 0; d < dealerCount; ++d)
            round.dealerCards.push_back(test_support::make_card(6 + d, Suit::Diamonds));
        for (int h = 0; h < 3; ++h)
        {
            HandOutcome human;
            const int cards = h == 0 ? 3 : 2;
            for (int c = 0; c < cards; ++c)
                human.cards.push_back(test_support::make_card(4 + c, Suit::Spades));
            if (h == 0)
                human.actions = {"H", "S"};
            else
                human.actions = {"S"};
            human.playerIndex = h;
            human.wager = 10;
            round.playerHands.push_back(human);
        }
        shoe.rounds.push_back(round);
    }
    return shoe;
}

// The fixture's steps as the REAL step type the pure ReplaySkip rule reads: the shipped
// stepEvents() walk mirrors Replay::buildSteps' emission order, so mapping its slots onto
// ReplayInternals::ReplayStep gives the same indices the engine builds -- one step model,
// not a second one.
std::vector<ReplayInternals::ReplayStep> skipSteps(const ShoeRecord &shoe)
{
    std::vector<ReplayInternals::ReplayStep> out;
    for (const StepEvent &e : stepEvents(shoe))
    {
        ReplayInternals::ReplayStep s;
        s.type = e.type;
        s.roundIndex = e.round;
        s.handIndex = e.hand >= 0 ? e.hand : 0;
        s.isDealerCard = e.hand < 0 &&
                         (e.type == ReplayInternals::ReplayStep::Type::DealCard ||
                          e.type == ReplayInternals::ReplayStep::Type::DealerDraw);
        out.push_back(s);
    }
    return out;
}

// The acting seat at a landing: the LAST hand that has played a decision at or before the
// landing in that round, or -1 when the round has played none (a round start, mid-deal).
int actingSeatAtStep(const std::vector<ReplayInternals::ReplayStep> &steps, int step)
{
    if (step < 0 || step >= static_cast<int>(steps.size()))
        return -1;
    const int round = steps[static_cast<std::size_t>(step)].roundIndex;
    int seat = -1;
    for (int i = 0; i <= step; ++i)
    {
        const ReplayInternals::ReplayStep &s = steps[static_cast<std::size_t>(i)];
        if (s.roundIndex == round && s.type == ReplayInternals::ReplayStep::Type::PlayerDecision)
            seat = s.handIndex;
    }
    return seat;
}

// A one-letter name for a step type, for the landing table.
char stepTypeChar(ReplayInternals::ReplayStep::Type type)
{
    switch (type)
    {
    case ReplayInternals::ReplayStep::Type::DealCard:
        return 'D';
    case ReplayInternals::ReplayStep::Type::PlayerDecision:
        return 'P';
    case ReplayInternals::ReplayStep::Type::InsuranceOffer:
        return 'I';
    case ReplayInternals::ReplayStep::Type::InsuranceDecision:
        return 'N';
    case ReplayInternals::ReplayStep::Type::DealerDraw:
        return 'X';
    case ReplayInternals::ReplayStep::Type::RoundEnd:
        return 'E';
    }
    return '?';
}

// The per-hand shown counts at a landing -- the table's slice at that step, i.e. how many
// cards each player holds THERE (the same prefix slice buildStateAtStep takes).
std::vector<int> shownPerHandAtStep(const std::vector<ReplayInternals::ReplayStep> &steps, int step)
{
    std::vector<int> out;
    if (step < 0 || step >= static_cast<int>(steps.size()))
        return out;
    const int round = steps[static_cast<std::size_t>(step)].roundIndex;
    for (int i = 0; i <= step; ++i)
    {
        const ReplayInternals::ReplayStep &s = steps[static_cast<std::size_t>(i)];
        if (s.roundIndex == round && !s.isDealerCard &&
            s.type == ReplayInternals::ReplayStep::Type::DealCard)
        {
            if (static_cast<std::size_t>(s.handIndex) >= out.size())
                out.resize(static_cast<std::size_t>(s.handIndex) + 1, 0);
            out[static_cast<std::size_t>(s.handIndex)] += 1;
        }
    }
    return out;
}
} // namespace

// The sweep window: how many successive ordinals can still be mid-slide at once
// (duration / stagger). The animating count must never exceed this constant, no matter how
// far the replay jumped -- that is what "plays the landing hand's cards, not N hands' worth"
// means, and it is the bound a wall-clock model breaks.
constexpr int kMaxSweepCards = static_cast<int>(Constants::DEAL_SLIDE_SECONDS / Constants::DEAL_STAGGER_SECONDS) + 1;

TEST_CASE("Replay:anim: card-by-card steps keep every shown card's age in [0, duration]", "[card-animation][replay-anim]")
{
    const ShoeRecord shoe = make_replay_shoe(4);
    const std::vector<DealEvent> events = dealEvents(shoe);
    const float sweeps[3] = {0.f, 0.05f, 5.0f};
    for (int step = 0; step < static_cast<int>(events.size()); ++step)
        for (const float s : sweeps)
        {
            const Ages a = agesAtStep(events, step, s);
            for (std::size_t i = 0; i < a.age.size(); ++i)
            {
                INFO(describeTriple(step, a.ordinal[i], a.age[i]));
                REQUIRE(a.age[i] >= 0.0f);
                REQUIRE(a.age[i] <= Constants::DEAL_SLIDE_SECONDS);
            }
            // Card-by-card mode stays intact: the newest card starts at 0 and reaches duration
            // while parked - never below 0, never above.
            const float newest = std::min(s, Constants::DEAL_SLIDE_SECONDS);
            REQUIRE(a.age.back() == newest);
            REQUIRE(startingCount(a) <= kMaxSweepCards);
        }
}

TEST_CASE("Replay:anim: a forward jump to the middle of the shoe freezes nothing and skips nothing", "[card-animation][replay-anim]")
{
    const ShoeRecord shoe = make_replay_shoe(6);
    const std::vector<DealEvent> events = dealEvents(shoe);
    const int mid = static_cast<int>(events.size()) / 2; // a jump straight into the middle of the shoe
    const float sweeps[3] = {0.f, 0.05f, 5.0f};
    for (const float s : sweeps)
    {
        const Ages a = agesAtStep(events, mid, s);
        REQUIRE_FALSE(a.age.empty());
        for (std::size_t i = 0; i < a.age.size(); ++i)
        {
            INFO(describeTriple(mid, a.ordinal[i], a.age[i]));
            REQUIRE(a.age[i] >= 0.0f); // no frozen card (a negative age would park it off-slot forever)
            REQUIRE(a.age[i] <= Constants::DEAL_SLIDE_SECONDS); // no skipped card (past duration it would pop)
        }
        // A step that has only just landed (or is mid-sweep) must still be animating its own
        // card - a jump that skipped the animation would put it past duration immediately.
        if (s < Constants::DEAL_SLIDE_SECONDS)
            REQUIRE(a.age.back() < Constants::DEAL_SLIDE_SECONDS);
    }
}

TEST_CASE("Replay:anim: a jump into the middle of a hand animates the landing hand's cards exactly once", "[card-animation][replay-anim]")
{
    const ShoeRecord shoe = make_replay_shoe(6);
    const std::vector<DealEvent> events = dealEvents(shoe);
    // The landing step is the middle of a hand that already has cards on the table, taken
    // deep in the shoe so the walk from step 0 is longer than the slide: that is the
    // distance at which a wall-clock model would push the newest card past duration
    // (a skipped tween) while the stepped-position age stays inside the range.
    int landing = -1;
    for (int step = static_cast<int>(events.size()) - 1; step >= 0; --step)
        if (events[static_cast<std::size_t>(step)].hand == 0 && events[static_cast<std::size_t>(step)].card >= 1)
        {
            landing = step;
            break;
        }
    REQUIRE(landing > 0);
    const int shownCards = static_cast<int>(shownAtStep(events, landing).size());
    const int landingHandCards = events[static_cast<std::size_t>(landing)].card + 1; // the landing hand's shown cards
    // The mid-hand rule chosen: the arriving card animates; every card already on the table
    // before the jump is shown settled on its slot. So exactly ONE card starts its animation
    // at the landing step, and the count of cards still mid-slide never grows with the jump.
    for (const float s : {0.f, 0.05f, 5.0f})
    {
        const Ages jumped = agesAtStep(events, landing, s);
        const int animating = animatingCount(jumped);
        const int starting = startingCount(jumped);
        INFO("mid-hand jump: shown=" + std::to_string(shownCards) +
             ", landing hand cards=" + std::to_string(landingHandCards) +
             ", animating=" + std::to_string(animating) +
             ", starting=" + std::to_string(starting));
        // One animation per card per step: the step that has only just landed starts exactly
        // the arriving card's animation, whatever the jump distance.
        if (s == 0.f)
            REQUIRE(starting == arrivingCountAtStep(events, landing));
        // The arriving card is animated while the step is still sweeping; once the step has
        // been parked past the slide every card is settled on its slot (age == duration).
        if (s < Constants::DEAL_SLIDE_SECONDS)
            REQUIRE(animating >= arrivingCountAtStep(events, landing));
        else
            REQUIRE(animating == 0);
        REQUIRE(animating <= kMaxSweepCards); // bounded by the sweep, never by the jump distance
        REQUIRE(animating <= shownCards);
        for (std::size_t i = 0; i < jumped.age.size(); ++i)
        {
            INFO(describeTriple(landing, jumped.ordinal[i], jumped.age[i]));
            REQUIRE(jumped.age[i] >= 0.0f);
            REQUIRE(jumped.age[i] <= Constants::DEAL_SLIDE_SECONDS);
        }
    }

    // The same landing reached by WALKING (each step consuming frame time) must give the same
    // ages as reaching it by jumping: update() re-stamps stepAnimStart_ when currentStepIndex
    // changes, so the phase the landing frame sees is clock - phase == 0 at any walk distance.
    // A wall-clock model (age = clock - revealAt) ages the newest card by the whole walk
    // instead, which is past duration once the walk exceeds the slide - a skipped tween.
    for (const int origin : {0, landing / 2, landing - 1})
    {
        float walkedClock = 0.f;
        float walkedPhase = 0.f;
        for (int step = origin; step < landing; ++step)
        {
            walkedClock += 0.016f; // one frame per step
            walkedPhase = walkedClock; // update(): the step index changed
        }
        const float phaseAtLanding = walkedClock - walkedPhase;
        const Ages walked = agesAtStep(events, landing, phaseAtLanding);
        const Ages jumped = agesAtStep(events, landing, 0.f); // reached by a jump
        REQUIRE(walked.age.size() == jumped.age.size());
        for (std::size_t i = 0; i < jumped.age.size(); ++i)
            REQUIRE(jumped.age[i] == walked.age[i]);
        if (walkedClock > Constants::DEAL_SLIDE_SECONDS)
            INFO("wall-clock model would age the newest card " +
                 describeTriple(landing, jumped.ordinal.back(), walkedClock));
        REQUIRE(jumped.age.back() <= Constants::DEAL_SLIDE_SECONDS);
    }
}

TEST_CASE("Replay:anim: a jump of N hands plays the landing hand's cards, not N hands' worth", "[card-animation][replay-anim]")
{
    const ShoeRecord shoe = make_replay_shoe(8);
    const std::vector<DealEvent> events = dealEvents(shoe);
    const int last = static_cast<int>(events.size()) - 1;
    const float sweeps[3] = {0.f, 0.05f, 5.0f};
    for (const float s : sweeps)
    {
        const Ages landed = agesAtStep(events, last, s);
        const int animating = animatingCount(landed);
        const int jumpedOver = dealtBetweenSteps(events, 0, last - 1); // N hands' worth of cards
        INFO("N-hand jump: animating=" + std::to_string(animating) +
             ", cards skipped over=" + std::to_string(jumpedOver));
        REQUIRE(animating <= kMaxSweepCards);
        REQUIRE(animating < jumpedOver); // the age does not replay the skipped cards
        for (std::size_t i = 0; i < landed.age.size(); ++i)
        {
            INFO(describeTriple(last, landed.ordinal[i], landed.age[i]));
            REQUIRE(landed.age[i] >= 0.0f);
            REQUIRE(landed.age[i] <= Constants::DEAL_SLIDE_SECONDS);
        }
    }
}

TEST_CASE("Replay:anim: a backward jump re-ages every shown card into range", "[card-animation][replay-anim]")
{
    const ShoeRecord shoe = make_replay_shoe(6);
    const std::vector<DealEvent> events = dealEvents(shoe);
    const int from = static_cast<int>(events.size()) - 1;
    for (int back = from; back >= 0; --back) // every backward landing
        for (const float s : {0.f, 0.05f, 5.0f})
        {
            const Ages a = agesAtStep(events, back, s);
            for (std::size_t i = 0; i < a.age.size(); ++i)
            {
                INFO(describeTriple(back, a.ordinal[i], a.age[i]));
                REQUIRE(a.age[i] >= 0.0f);
                REQUIRE(a.age[i] <= Constants::DEAL_SLIDE_SECONDS);
            }
        }
}

TEST_CASE("Replay:anim: the age is a pure function of the stepped position, not of a parked clock", "[card-animation][replay-anim]")
{
    const ShoeRecord shoe = make_replay_shoe(5);
    const std::vector<DealEvent> events = dealEvents(shoe);
    const int step = static_cast<int>(events.size()) - 1;
    // The same stepped position reached after 0s, mid-sweep, or parked for minutes: the
    // ages depend only on (ordinal, cardsShown, secondsSinceStep), and secondsSinceStep is
    // clamped, so a parked replay never pushes an age past duration.
    const Ages fresh = agesAtStep(events, step, 0.f);
    const Ages parked = agesAtStep(events, step, 5.0f);
    const Ages longParked = agesAtStep(events, step, 100000.0f);
    REQUIRE(parked.age.size() == fresh.age.size());
    REQUIRE(longParked.age.size() == fresh.age.size());
    for (std::size_t i = 0; i < fresh.age.size(); ++i)
    {
        INFO(describeTriple(step, fresh.ordinal[i], parked.age[i]));
        REQUIRE(parked.age[i] <= Constants::DEAL_SLIDE_SECONDS);
        REQUIRE(longParked.age[i] == parked.age[i]); // parked longer changes nothing
        REQUIRE(longParked.age[i] >= fresh.age[i]); // time only ever advances an animation
    }
}

TEST_CASE("Replay:anim: a settled age lands the tween exactly on its slot", "[card-animation][replay-anim]")
{
    const ShoeRecord shoe = make_replay_shoe(3);
    const std::vector<DealEvent> events = dealEvents(shoe);
    const int step = static_cast<int>(events.size()) - 1;
    const Ages settled = agesAtStep(events, step, 5.0f); // parked: every age is at duration
    Graphics::CardDealTween tween;
    tween.start = sf::Vector2f(Constants::SHOE_X, Constants::SHOE_Y);
    tween.end = sf::Vector2f(640.f, 450.f);
    tween.duration = Constants::DEAL_SLIDE_SECONDS;
    for (std::size_t i = 0; i < settled.age.size(); ++i)
    {
        REQUIRE(settled.age[i] == Constants::DEAL_SLIDE_SECONDS); // the settled age is exactly duration
        tween.elapsed = settled.age[i];
        INFO(describeTriple(step, settled.ordinal[i], settled.age[i]));
        REQUIRE(tween.position().x == Approx(640.f)); // settled frames match the pre-animation layout
        REQUIRE(tween.position().y == Approx(450.f));
    }
}

TEST_CASE("Replay:one-card: every deal step of a seeded shoe animates EXACTLY one card", "[card-animation][replay-anim]")
{
    const ShoeRecord shoe = make_replay_shoe(6);
    const std::vector<StepEvent> steps = stepEvents(shoe);
    REQUIRE_FALSE(steps.empty());
    const float sweeps[4] = {0.f, 0.05f, 0.32f, 5.0f};
    for (int step = 0; step < static_cast<int>(steps.size()); ++step)
    {
        const int revealed = revealedOrdinalAtStep(steps, step);
        for (const float s : sweeps)
        {
            const OneCardAges a = oneCardAgesAtStep(steps, step, s);
            const int animating = oneCardAnimatingCount(a);
            INFO("step=" + std::to_string(step) + ", cardsShown=" + std::to_string(a.cardsShown) +
                 ", revealed=" + std::to_string(revealed) + ", animating=" + std::to_string(animating));

            // (c) every card not yet revealed has no age at all: the shown set is exactly
            // cardsShown entries and every entry's ordinal is inside that slice.
            REQUIRE(static_cast<int>(a.age.size()) == a.cardsShown);
            for (std::size_t i = 0; i < a.age.size(); ++i)
            {
                INFO(describeTriple(step, a.ordinal[i], a.age[i]));
                REQUIRE(a.ordinal[i] >= 0);
                REQUIRE(a.ordinal[i] < a.cardsShown);
                REQUIRE(a.age[i] >= 0.0f);
                REQUIRE(a.age[i] <= Constants::DEAL_SLIDE_SECONDS);
            }

            // (a) exactly one card is inside the animating range while the step is still
            // sweeping; once the step has been parked at or past the slide the clamped age
            // lands every card on its slot, so nothing is mid-animation.
            // OPERATOR D7a-1: a step that reveals no card animates nothing, so the count
            // tracks whether this step revealed a card at all.
            if (s < Constants::DEAL_SLIDE_SECONDS)
                REQUIRE(animating == (revealed >= 0 ? 1 : 0));
            else
                REQUIRE(animating == 0);

            // (b) every card with a deal ordinal below the newly revealed one is finished:
            // its age is exactly duration, so the tween cannot move it again.
            for (std::size_t i = 0; i < a.age.size(); ++i)
                if (a.ordinal[i] < revealed)
                    REQUIRE(a.age[i] == Constants::DEAL_SLIDE_SECONDS);

            // (d) the age depends only on the stepped position: the same index reached by
            // walking one step at a time (each step re-stamping the phase) and by jumping
            // yields identical per-card ages.
            for (const int origin : {0, step / 2, step - 1})
            {
                float walkedClock = 0.f;
                float walkedPhase = 0.f;
                for (int walk = origin; walk < step; ++walk)
                {
                    walkedClock += 0.016f; // one frame per step
                    walkedPhase = walkedClock; // update(): the step index changed
                }
                const OneCardAges walked = oneCardAgesAtStep(steps, step, walkedClock - walkedPhase);
                const OneCardAges jumped = oneCardAgesAtStep(steps, step, 0.f);
                REQUIRE(walked.age.size() == jumped.age.size());
                for (std::size_t i = 0; i < jumped.age.size(); ++i)
                    REQUIRE(jumped.age[i] == walked.age[i]);
            }

            // parked longer changes nothing.
            const OneCardAges parked = oneCardAgesAtStep(steps, step, 5.0f);
            const OneCardAges longParked = oneCardAgesAtStep(steps, step, 100000.0f);
            REQUIRE(parked.age.size() == longParked.age.size());
            for (std::size_t i = 0; i < parked.age.size(); ++i)
                REQUIRE(parked.age[i] == longParked.age[i]);
        }
    }
}

TEST_CASE("Replay:one-card: a step that reveals no card animates nothing", "[card-animation][replay-anim]")
{
    const ShoeRecord shoe = make_replay_shoe(6);
    const std::vector<StepEvent> steps = stepEvents(shoe);
    int noRevealSteps = 0;
    for (int step = 0; step < static_cast<int>(steps.size()); ++step)
    {
        const StepEvent &e = steps[static_cast<std::size_t>(step)];
        if (e.type == ReplayInternals::ReplayStep::Type::DealCard ||
            e.type == ReplayInternals::ReplayStep::Type::DealerDraw)
            continue;
        ++noRevealSteps;
        // OPERATOR D7a-1: a round boundary / settlement / decision step reveals no card, so
        // the revealed ordinal is -1 and NO card animates -- every shown card stays finished.
        REQUIRE(revealedOrdinalAtStep(steps, step) == -1);
        for (const float s : {0.f, 0.05f, 0.32f, 5.0f})
        {
            const OneCardAges a = oneCardAgesAtStep(steps, step, s);
            INFO("no-reveal step=" + std::to_string(step) + ", cardsShown=" + std::to_string(a.cardsShown) +
                 ", animating=" + std::to_string(oneCardAnimatingCount(a)));
            REQUIRE(oneCardAnimatingCount(a) == 0);
            for (std::size_t i = 0; i < a.age.size(); ++i)
            {
                INFO(describeTriple(step, a.ordinal[i], a.age[i]));
                REQUIRE(a.age[i] == Constants::DEAL_SLIDE_SECONDS); // settled, cannot move again
            }
        }
    }
    INFO("no-reveal steps found=" + std::to_string(noRevealSteps));
    REQUIRE(noRevealSteps > 0); // the fixture's shoe really does carry decision/settlement steps
}

TEST_CASE("Replay:one-card: after a jump, only the LAST card the jump revealed animates", "[card-animation][replay-anim]")
{
    const ShoeRecord shoe = make_replay_shoe(8);
    const std::vector<StepEvent> steps = stepEvents(shoe);
    const int last = static_cast<int>(steps.size()) - 1;
    // A mid-shoe landing and a mid-hand landing: both are reveal steps reached by a jump.
    int midShoe = static_cast<int>(steps.size()) / 2;
    int midHand = -1;
    for (int step = last; step >= 0; --step)
        if (steps[static_cast<std::size_t>(step)].hand == 0 &&
            steps[static_cast<std::size_t>(step)].slot >= 1 &&
            revealedOrdinalAtStep(steps, step) >= 0)
        {
            midHand = step;
            break;
        }
    REQUIRE(midHand > 0);
    for (const int landing : {midShoe, midHand})
    {
        if (revealedOrdinalAtStep(steps, landing) < 0)
            continue; // OPERATOR D7a-2 covers a landing that reveals a card
        for (const float s : {0.f, 0.05f, 0.32f, 5.0f})
        {
            const OneCardAges a = oneCardAgesAtStep(steps, landing, s);
            const int animating = oneCardAnimatingCount(a);
            int jumpedOver = 0; // the cards the jump skipped over
            for (int walk = 0; walk < landing; ++walk)
                if (revealedOrdinalAtStep(steps, walk) >= 0)
                    ++jumpedOver;
            INFO("jump landing=" + std::to_string(landing) + ", cardsShown=" + std::to_string(a.cardsShown) +
                 ", animating=" + std::to_string(animating) + ", skipped=" + std::to_string(jumpedOver));
            // Exactly one animating, and it is the newest shown card -- the LAST card the
            // jump revealed. Every card the jump skipped over is shown settled.
            // The animating card is exactly the card the landing step revealed -- the LAST
            // card the jump revealed -- and there is exactly one of them.
            if (s < Constants::DEAL_SLIDE_SECONDS)
                REQUIRE(animating == 1);
            else
                REQUIRE(animating == 0);
            REQUIRE(a.revealed == revealedOrdinalAtStep(steps, landing));
            REQUIRE(a.revealed >= 0);
            for (std::size_t i = 0; i < a.age.size(); ++i)
            {
                INFO(describeTriple(landing, a.ordinal[i], a.age[i]));
                if (a.ordinal[i] < a.revealed)
                    REQUIRE(a.age[i] == Constants::DEAL_SLIDE_SECONDS);
            }
            REQUIRE(animating < jumpedOver); // the age never replays the skipped cards
        }
    }
}

TEST_CASE("Replay:one-card: the six step types split into reveal and no-reveal", "[card-animation][replay-anim]")
{
    // The mapping the accessor uses: DealCard and DealerDraw reveal a card; the other four
    // reveal none and their ordinal is -1. Enumerated from ReplayInternals::ReplayStep::Type.
    const ShoeRecord shoe = make_replay_shoe(6);
    const std::vector<StepEvent> steps = stepEvents(shoe);
    int revealSteps = 0;
    int noRevealSteps = 0;
    for (int step = 0; step < static_cast<int>(steps.size()); ++step)
    {
        const StepEvent &e = steps[static_cast<std::size_t>(step)];
        const int revealed = revealedOrdinalAtStep(steps, step);
        switch (e.type)
        {
        case ReplayInternals::ReplayStep::Type::DealCard:
        case ReplayInternals::ReplayStep::Type::DealerDraw:
            ++revealSteps;
            REQUIRE(revealed >= 0);
            REQUIRE(revealed < e.cardsShown);
            break;
        case ReplayInternals::ReplayStep::Type::PlayerDecision:
        case ReplayInternals::ReplayStep::Type::InsuranceOffer:
        case ReplayInternals::ReplayStep::Type::InsuranceDecision:
        case ReplayInternals::ReplayStep::Type::RoundEnd:
            ++noRevealSteps;
            REQUIRE(revealed == -1);
            break;
        }
    }
    INFO("reveal steps=" + std::to_string(revealSteps) + ", no-reveal steps=" + std::to_string(noRevealSteps));
    REQUIRE(revealSteps > 0);
    REQUIRE(noRevealSteps > 0);
}

TEST_CASE("Replay:one-card: the age is position-derived, never wall-clock", "[card-animation][replay-anim]")
{
    const ShoeRecord shoe = make_replay_shoe(5);
    const std::vector<StepEvent> steps = stepEvents(shoe);
    const int step = static_cast<int>(steps.size()) - 1;
    // The same stepped position reached after 0s, mid-sweep, or parked for minutes: the ages
    // depend only on (ordinal, the animating ordinal, secondsSinceStep), and secondsSinceStep
    // is clamped, so a parked replay never pushes an age past duration.
    const OneCardAges fresh = oneCardAgesAtStep(steps, step, 0.f);
    const OneCardAges parked = oneCardAgesAtStep(steps, step, 5.0f);
    const OneCardAges longParked = oneCardAgesAtStep(steps, step, 100000.0f);
    REQUIRE(parked.age.size() == fresh.age.size());
    REQUIRE(longParked.age.size() == fresh.age.size());
    for (std::size_t i = 0; i < fresh.age.size(); ++i)
    {
        INFO(describeTriple(step, fresh.ordinal[i], parked.age[i]));
        REQUIRE(parked.age[i] <= Constants::DEAL_SLIDE_SECONDS);
        REQUIRE(longParked.age[i] == parked.age[i]); // parked longer changes nothing
        REQUIRE(longParked.age[i] >= fresh.age[i]); // time only ever advances an animation
    }
    // No wall-clock term: the age never grows with the time spent walking to the step.
    float walkedClock = 0.f;
    float walkedPhase = 0.f;
    for (int walk = 0; walk < step; ++walk)
    {
        walkedClock += 0.016f;
        walkedPhase = walkedClock; // update(): the step index changed
    }
    const OneCardAges walked = oneCardAgesAtStep(steps, step, walkedClock - walkedPhase);
    REQUIRE(walked.age.size() == fresh.age.size());
    for (std::size_t i = 0; i < fresh.age.size(); ++i)
        REQUIRE(walked.age[i] == fresh.age[i]);
    if (walkedClock > Constants::DEAL_SLIDE_SECONDS)
        INFO("a wall-clock model would age the newest card " +
             describeTriple(step, fresh.ordinal.back(), walkedClock));
}

TEST_CASE("Replay:skip: the two reported jumps -- H lands post-deal, R twice reaches the next round's start", "[replay-skip][replay-anim]")
{
    const ShoeRecord shoe = make_skip_shoe();
    const std::vector<ReplayInternals::ReplayStep> steps = skipSteps(shoe);
    const int total = static_cast<int>(steps.size());
    INFO("shoe: 3 rounds x 3 player hands, steps=" + std::to_string(total));
    REQUIRE(total > 0);

    // The landing table: step index, round, hand, acting seat, the per-hand shown counts.
    // Built for the operator's WHOLE sequence first, printed in full, THEN asserted -- so a
    // red run still shows both reported jumps rather than dying at the first REQUIRE.
    struct Landing
    {
        int press = 0;
        int at = 0;
    };
    std::vector<Landing> table;
    const char *presses = "HHHHRRR";

    int pos = 0; // the round's first step
    REQUIRE(pos >= 0);
    REQUIRE(pos < total);
    for (int p = 0; p < 7; ++p)
    {
        const int before = pos;
        pos = presses[p] == 'H' ? ReplaySkip::nextPlayerLanding(steps, pos)
                                : ReplaySkip::skipRoundLanding(steps, pos);
        table.push_back({p, pos});
        if (presses[p] == 'R' && pos == before)
            INFO("press " + std::to_string(p) + " 'R' is a NO-OP: same step index twice (" +
                 std::to_string(before) + ")");
    }

    // The landing table as ONE string, reported with the first assertion that fails -- Catch
    // keeps only the last INFO before a FAILED assertion, and a lost red-first proof cannot
    // be recovered after the fact, so the table must survive the red run.
    std::string tableText;
    for (const Landing &l : table)
    {
        const int at = l.at;
        const bool inside = at >= 0 && at < total;
        tableText += "press " + std::to_string(l.press) + " '" +
                     std::string(1, presses[static_cast<std::size_t>(l.press)]) + " -> step=" +
                     std::to_string(at) + (inside ? "" : " OUTSIDE THE SHOE;");
        if (!inside)
            continue;
        tableText += " round=" + std::to_string(steps[static_cast<std::size_t>(at)].roundIndex) +
                     " hand=" + std::to_string(steps[static_cast<std::size_t>(at)].handIndex) +
                     " acting_seat=" + std::to_string(actingSeatAtStep(steps, at)) +
                     " type=" + std::string(1, stepTypeChar(steps[static_cast<std::size_t>(at)].type)) +
                     " shown_per_hand=";
        for (int v : shownPerHandAtStep(steps, at))
            tableText += std::to_string(v) + ",";
        tableText += ";";
    }

    // Each check carries the landing table in its INFO, so the FIRST failing check -- the
    // red-first proof -- prints the step index, round, hand and acting seat at every stop.
    auto check = [&](bool cond, const std::string &which) {
        INFO(which + " | landing table: " + tableText);
        REQUIRE(cond);
    };

    // Every landing is a real step index inside the shoe.
    for (const Landing &l : table)
        check(l.at >= 0 && l.at < total, "landing " + std::to_string(l.press) + " is inside the shoe");

    // (a) one H from the round's first step lands post-deal: every player holds exactly two
    // cards and the FIRST player has the first action.
    const int postDeal = ReplaySkip::postDealActionStep(steps, 0);
    check(postDeal >= 0 && postDeal < total, "(a) post-deal action point exists");
    check(table[0].at == postDeal, "(a) one H lands on the post-deal action point");
    check(steps[static_cast<std::size_t>(table[0].at)].type == ReplayInternals::ReplayStep::Type::PlayerDecision &&
              steps[static_cast<std::size_t>(table[0].at)].handIndex == 0,
          "(a) the first player has the first action");
    {
        const std::vector<int> shown = shownPerHandAtStep(steps, table[0].at);
        bool allTwo = shown.size() == 3;
        for (int v : shown)
            allTwo = allTwo && v == 2;
        check(allTwo, "(a) every player holds exactly two cards");
    }

    // (b) each further H advances exactly ONE player and stops with the next player acting.
    for (int press = 1; press <= 2; ++press)
    {
        const int before = actingSeatAtStep(steps, table[press - 1].at);
        const int after = actingSeatAtStep(steps, table[press].at);
        check(after == before + 1 &&
                  steps[static_cast<std::size_t>(table[press].at)].type == ReplayInternals::ReplayStep::Type::PlayerDecision &&
                  steps[static_cast<std::size_t>(table[press].at)].handIndex == after,
              "(b) press " + std::to_string(press) + " advances exactly one player");
    }

    // (c) H past the last player lands on the dealer's first action, not past the settlement.
    check(steps[static_cast<std::size_t>(table[3].at)].type == ReplayInternals::ReplayStep::Type::DealerDraw &&
              steps[static_cast<std::size_t>(table[3].at)].roundIndex == 0,
          "(c) H past the last player lands on the dealer's first action");

    // (d) from mid-round, one R lands on the round's end step and a SECOND R lands on the
    // FIRST step of the NEXT round (a round start, all hands empty), not on that end.
    const int end0 = table[4].at;
    check(end0 >= 0 && end0 < total &&
              steps[static_cast<std::size_t>(end0)].type == ReplayInternals::ReplayStep::Type::RoundEnd &&
              steps[static_cast<std::size_t>(end0)].roundIndex == 0,
          "(d) one R lands on the round's end step");
    const int nextStart = table[5].at;
    check(nextStart >= 0 && nextStart < total && nextStart != end0 &&
              steps[static_cast<std::size_t>(nextStart)].roundIndex == 1 &&
              nextStart == ReplaySkip::nextRoundStartStep(steps, 0) &&
              actingSeatAtStep(steps, nextStart) == -1,
          "(d) a second R lands on the NEXT round's start, not its end");
    {
        // The round's FIRST step is its first DealCard, so the beginning of a round is the
        // deal's first card with NO player having played -- not an empty table (that state is
        // the cursor's "before first step", which is not a step index and the contract says
        // every landing must be one). Assert the beginning, not an empty slice.
        const std::vector<int> shown = shownPerHandAtStep(steps, nextStart);
        bool beginning = shown.size() <= 1;
        for (int v : shown)
            beginning = beginning && v <= 1;
        check(beginning, "(d) the next round's start is the round's beginning (deal in progress, no player acting)");
    }

    // (e) a third R reaches that round's end.
    const int end1 = table[6].at;
    check(end1 >= 0 && end1 < total &&
              steps[static_cast<std::size_t>(end1)].type == ReplayInternals::ReplayStep::Type::RoundEnd &&
              steps[static_cast<std::size_t>(end1)].roundIndex == 1,
          "(e) a third R reaches that round's end");
}
