/*
 * E0a -- the dealer's stand decision as a RULE, not a ladder (critiques.md:14).
 *
 * The operator watched two things: a dealer showing 9 with an Ace under it (a soft 20) took
 * a hit, and a dealer showing 2 with a hidden 8 that drew an Ace (a soft 21) kept drawing
 * until it busts itself at 24. Both come from ONE place in the old code: the ladder in
 * Game::dealerTurn() applied the soft-SEVENTEEN rule to every soft total >= 17, while
 * Hand::isSoft() reports ANY total still holding an ace at eleven -- soft 18, 19, 20 and
 * 21 included.
 *
 * Every case here is a stand decision the rule owns. The pure-predicate cases state the
 * answer for a total outright; the Game-driven cases prove the engine reaches that answer
 * through the round-state machine, headless, on a seeded shoe, with the deal order the
 * helper documents (player, dealer-up, player, dealer-hole, then the draws). A soft total
 * ABOVE 17 is asserted to be unable to draw under EITHER setting, and every HARD answer
 * is asserted identical to what the old ladder did.
 */
#include <catch2/catch_all.hpp>

#include "test_support.hpp"
#include "DealerPolicy.hpp"

#include <vector>
#include <Card.hpp>
#include <Game.hpp>
#include <GameRules.hpp>

namespace
{
    using test_support::make_card;

    // The two settings the one rule flag expresses. Nothing else about the table is touched
    // -- this item is the stand rule alone, not a rules-feature change.
    GameRules withHitOnSoft17() // the app default: the dealer hits a soft 17
    {
        return GameRules{};
    }

    GameRules withStandOnSoft17() // the flipped rule: the dealer stands on all 17s
    {
        GameRules rules;
        rules.dealerStandsOnSoft17 = true;
        return rules;
    }

    // A soft 20 in the operator's own shape: a nine face-up with the Ace in the hole. The
    // two ten-value cards after it are in the shoe but are drawn ONLY if the dealer decides
    // to hit its soft 20 -- exactly what this item refuses. The player's 10 + 5 stands, so
    // the hand is unresolved and nothing but the dealer's own rule can stop it playing.
    const std::vector<Card> softTwentyLayout{make_card(10, Suit::Spades),  // player card 0
                                            make_card(9, Suit::Hearts),     // dealer up-card
                                            make_card(5, Suit::Clubs),      // player card 1
                                            make_card(1, Suit::Diamonds),   // dealer hole: Ace -> soft 20
                                            make_card(10, Suit::Hearts),    // filler: drawn only if it hits
                                            make_card(10, Suit::Spades)};

    // The operator's 2-8-Ace: a dealer showing 2 with a hidden 8 reaches TEN, draws the Ace
    // for a soft 21, and must stop there. The 3 and 10 fillers are the cards the old ladder
    // ate on its way to 24; the case demands the dealer ends on 21 with three cards.
    const std::vector<Card> softTwentyFrom28Ace{make_card(10, Suit::Spades), // player card 0
                                                make_card(2, Suit::Hearts),   // dealer up-card
                                                make_card(5, Suit::Clubs),    // player card 1
                                                make_card(8, Suit::Diamonds), // dealer hole: 2 + 8 = 10
                                                make_card(1, Suit::Hearts),   // the draw: Ace -> soft 21
                                                make_card(3, Suit::Clubs),    // filler: only if a soft 21 hits
                                                make_card(10, Suit::Spades)}; // the card that used to bust it to 24

    // Same pacing the settlement tests use: a large delta elapses the dealer-turn reveal
    // timers every frame, so the dealer draws/stands and the round settles in finite time.
    void driveToCleanup(Game& game)
    {
        game.deltaTime = 100.0f;
        for (int i = 0; i < 60 && game.roundStateForTest() != RoundState::Cleanup; ++i)
            game.advanceTurnState(100.0f);
    }
}

// ---------------------------------------------------------------------------
// The predicate: the answer for a total, with no engine and no window.
// ---------------------------------------------------------------------------

TEST_CASE("Dealer:soft: soft 18/19/20/21 stand under BOTH rule settings", "[DealerSoft]")
{
    // (a) A soft total ABOVE 17 has no case at all under S17 -- it cannot draw under either
    // setting, so the answer is false on both sides of the flag.
    for (const bool standsOnSoft17 : {false, true})
        for (const int softTotal : {18, 19, 20, 21})
            CHECK_FALSE(dealer::shouldHit(softTotal, true, standsOnSoft17));
}

TEST_CASE("Dealer:soft: soft 17 is the only soft total that hits, and only under H17", "[DealerSoft]")
{
    // (b) The one exceptional total: it draws when the rule says hit, stands when it says
    // stand. This is what keeps the fix from becoming a blanket "always stand".
    CHECK(dealer::shouldHit(17, true, false));
    CHECK_FALSE(dealer::shouldHit(17, true, true));
}

TEST_CASE("Dealer:soft: soft 20 stands under H17 (operator's 9 + Ace)", "[DealerSoft]")
{
    // The named first-red case: the default setting used to treat a soft 20 as a soft 17.
    CHECK_FALSE(dealer::shouldHit(20, true, false));
    CHECK_FALSE(dealer::shouldHit(20, true, true));
}

TEST_CASE("Dealer:soft: every hard total's answer is unchanged by the rule", "[DealerSoft]")
{
    // (c) Below 17 the dealer always draws; at 17 and above it never does, whichever way the
    // flag is set, and a bust is never asked to decide. Every one of these matches the old
    // ladder exactly -- only the soft side changes.
    for (const bool standsOnSoft17 : {false, true})
    {
        CHECK(dealer::shouldHit(12, false, standsOnSoft17));
        CHECK(dealer::shouldHit(16, false, standsOnSoft17));
        for (const int hardTotal : {17, 18, 19, 20, 21, 22})
            CHECK_FALSE(dealer::shouldHit(hardTotal, false, standsOnSoft17));
    }
}

// ---------------------------------------------------------------------------
// The engine reaching the same answer through the round-state machine.
// ---------------------------------------------------------------------------

TEST_CASE("Dealer:soft: a soft 20 stands and draws nothing under the default H17 rules", "[DealerSoft][Game]")
{
    // (d) Default rules. Today's ladder fails this: it hits the soft 20 and eats a filler,
    // which is why the group is red before the fix lands.
    test_support::IsolatedHome guard{"dealer_soft_20"};
    Game game(true); // headless: no window, no assets, no audio

    test_support::start_round(game, softTwentyLayout);
    game.stand(); // the player's 15 stands: the hand is unresolved, so the dealer must play

    driveToCleanup(game);

    CHECK(game.testDealer().size() == 2);      // drew neither filler
    CHECK(game.testDealer().getValue() == 20); // still the soft 20 it was dealt
    CHECK(game.testDealer().isSoft());         // the Ace is still at eleven -- Hand is right
}

TEST_CASE("Dealer:soft: the operator's 2-8-Ace dealer ends on 21, never reaching 24", "[DealerSoft][Game]")
{
    // (e) The hand the operator described, transcribed card for card.
    test_support::IsolatedHome guard{"dealer_soft_21"};
    Game game(true);

    test_support::start_round(game, softTwentyFrom28Ace);
    game.stand();

    driveToCleanup(game);

    CHECK(game.testDealer().getValue() == 21); // the total the dealer ended on
    CHECK_FALSE(game.testDealer().isBust());   // never walked to 24
    CHECK(game.testDealer().size() == 3);      // 2, 8, Ace -- drew its soft 21 and stopped
    CHECK(game.testDealer().isSoft());
}

TEST_CASE("Dealer:soft: the same soft-20 layout stands under S17 too", "[DealerSoft][Game]")
{
    // (f) The flipped rule on the identical layout: the answer is the same, because a soft
    // total above 17 is outside the rule's reach either way.
    test_support::IsolatedHome guard{"dealer_soft_20_s17"};
    Game game(true);
    game.setGameRulesForTest(withStandOnSoft17());

    test_support::start_round(game, softTwentyLayout);
    game.stand();

    driveToCleanup(game);

    CHECK(game.testDealer().size() == 2);
    CHECK(game.testDealer().getValue() == 20);
}

TEST_CASE("Dealer:soft: soft 17 still draws one card under H17 and stands once hard", "[DealerSoft][Game]")
{
    // Non-vacuity, from the engine's side: the fix must not turn the dealer into an
    // always-standing hand. A soft 17 under the default setting still takes its card and
    // stands only when the total becomes hard.
    test_support::IsolatedHome guard{"dealer_soft_17_hit"};
    Game game(true);

    test_support::start_round(game, {make_card(10, Suit::Spades),  // player 18, stands
                                     make_card(6, Suit::Hearts),    // dealer up-card
                                     make_card(8, Suit::Clubs),     // player card 1
                                     make_card(1, Suit::Diamonds),  // dealer hole: Ace -> soft 17
                                     make_card(10, Suit::Hearts),   // the required draw -> hard 17
                                     make_card(2, Suit::Clubs)});   // only if it then over-hits
    game.stand();

    driveToCleanup(game);

    CHECK(game.testDealer().size() > 2);       // drew the card off the soft 17
    CHECK(game.testDealer().getValue() == 17); // and stood once the total was hard
    CHECK_FALSE(game.testDealer().isSoft());
}

TEST_CASE("Dealer:soft: soft 17 keeps its two cards once the rule stands on 17", "[DealerSoft][Game]")
{
    test_support::IsolatedHome guard{"dealer_soft_17_stand"};
    Game game(true);
    game.setGameRulesForTest(withStandOnSoft17());

    test_support::start_round(game, {make_card(10, Suit::Spades),
                                     make_card(6, Suit::Hearts),
                                     make_card(8, Suit::Clubs),
                                     make_card(1, Suit::Diamonds)});
    game.stand();

    driveToCleanup(game);

    CHECK(game.testDealer().size() == 2);
    CHECK(game.testDealer().getValue() == 17);
    CHECK(game.testDealer().isSoft());
}