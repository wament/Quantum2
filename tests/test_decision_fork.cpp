// B2a — the DecisionFork module's headless test surface. Every reconstruction assertion is checked
// against the SUPPLIED fixture (tests/fixtures/fork_shoe_seed42.txt), never against an order this
// test derived by running the game: the fixture IS the target (rule 1, "a shoe is its seed").

#include <catch2/catch_all.hpp>

#include "test_support.hpp"

#include "DecisionFork.hpp"
#include "GameRecord.hpp"
#include "Game.hpp"
#include "GameRules.hpp"
#include "ShoeShare.hpp"
#include "Constants.hpp"
#include "PresentationLayout.hpp"

#include <cstddef>
#include <cstdio>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace
{


using test_support::make_card;

// ---------------------------------------------------------------------------
// The fixture reader. Structure (fixed by the file, not by this test):
//   seed 42 / decks 6 / shoe_size 313 / shoe block / end
//   dealt 288 / drawn block / end / remaining_size 24 / remaining block / end
// ---------------------------------------------------------------------------

struct Fixture
{
    unsigned long long seed = 0;
    int decks = 0;
    std::vector<Card> shoe;
    std::vector<Card> drawn;
    std::vector<Card> remaining;
    std::size_t dealt = 0;
};

Card parse_card(const std::string& text)
{
    Card c;
    int suit = 0;
    if (std::sscanf(text.c_str(), "%d,%d", &c.value, &suit) != 2)
        throw std::runtime_error("fixture: malformed card line: " + text);
    if (suit < 0 || suit > 3)
        throw std::runtime_error("fixture: suit out of range: " + text);
    c.suit = static_cast<Suit>(suit);
    return c;
}

// The fixture lives next to THIS file, so it is addressed through __FILE__ — the test binary runs
// from build/, where a bare repo-relative path would not resolve (see test_profile_settings.cpp).
fs::path fixture_path()
{
    return fs::path(__FILE__).parent_path() / "fixtures" / "fork_shoe_seed42.txt";
}

Fixture read_fixture()
{
    std::ifstream in(fixture_path());
    if (!in)
        throw std::runtime_error("fixture: cannot open " + fixture_path().string());

    Fixture f;
    std::string line;
    enum class Block { None, Shoe, Drawn, Remaining } block = Block::None;

    while (std::getline(in, line))
    {
        if (line.empty() || line[0] == '#')
            continue;
        if (line == "shoe")
        {
            block = Block::Shoe;
            continue;
        }
        if (line == "drawn")
        {
            block = Block::Drawn;
            continue;
        }
        if (line == "remaining")
        {
            block = Block::Remaining;
            continue;
        }
        if (line == "end")
        {
            block = Block::None;
            continue;
        }
        if (line.rfind("seed ", 0) == 0)
        {
            f.seed = std::stoull(line.substr(5));
            continue;
        }
        if (line.rfind("decks ", 0) == 0)
        {
            f.decks = std::stoi(line.substr(6));
            continue;
        }
        if (line.rfind("shoe_size ", 0) == 0)
            continue;
        if (line.rfind("dealt ", 0) == 0)
        {
            f.dealt = std::stoull(line.substr(6));
            continue;
        }
        if (line.rfind("remaining_size ", 0) == 0)
            continue;

        const Card c = parse_card(line);
        if (block == Block::Shoe)
            f.shoe.push_back(c);
        else if (block == Block::Drawn)
            f.drawn.push_back(c);
        else if (block == Block::Remaining)
            f.remaining.push_back(c);
    }

    return f;
}

std::string cardKey(const Card& c)
{
    return std::to_string(c.value) + "," + std::to_string(static_cast<int>(c.suit));
}

std::string deckStateKey(const std::vector<Card>& cards)
{
    std::string out;
    for (const Card& c : cards)
    {
        out += cardKey(c);
        out += ';';
    }
    return out;
}

// A marker's identity as text: "round:hand:action[:I]". The insurance marker carries no action
// token -- insurance lives in its own HandOutcome fields, never in the action list.
std::string markerKey(const fork::ForkMarker& m)
{
    std::string out = std::to_string(m.roundIndex) + ":" + std::to_string(m.handIndex) + ":";
    out += (m.action == '\0' ? std::string(1, '-') : std::string(1, m.action));
    if (m.insurance)
        out += ":I";
    return out;
}

// ---------------------------------------------------------------------------
// The headless drivers the profile case needs — the same shape test_persists_progress.cpp uses.
// ---------------------------------------------------------------------------

std::vector<Card> neutral_shoe()
{
    std::vector<Card> cards;
    for (int i = 0; i < 60; ++i)
        cards.push_back(test_support::make_card(5, Suit::Clubs));
    return cards;
}

void seat_persisting_human(Game& game)
{
    test_support::seed_deck(game, neutral_shoe());
    game.startTestRound();
    game.testPlayer(0).setPersistable(true);
}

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

std::string read_whole_file(const fs::path& p)
{
    std::ifstream in(p, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// ---------------------------------------------------------------------------
// A hand-built ShoeRecord for the marker / refusal cases. Data only — no game is run to produce
// it, and no fixture order is involved: these cases are about the marker SET, not the card order.
// ---------------------------------------------------------------------------

RoundRecord makeRound(std::vector<HandOutcome> hands, std::vector<Card> dealerCards)
{
    RoundRecord round;
    round.playerHands = std::move(hands);
    round.dealerCards = std::move(dealerCards);
    return round;
}

HandOutcome makeHand(std::vector<std::string> actions, int playerIndex, bool insuranceTaken = false,
                     int insuranceBet = 0, bool surrendered = false)
{
    HandOutcome hand;
    hand.actions = std::move(actions);
    hand.playerIndex = playerIndex;
    hand.insuranceTaken = insuranceTaken;
    hand.insuranceBet = insuranceBet;
    hand.surrendered = surrendered;
    hand.wager = 10;
    return hand;
}

ShoeRecord makeShoe(std::vector<RoundRecord> rounds)
{
    ShoeRecord shoe;
    shoe.rounds = std::move(rounds);
    shoe.shuffleSeed = 42ULL;
    shoe.shoeDecks = 6;
    shoe.shoeCardCount = 313;
    return shoe;
}

} // namespace

// ---------------------------------------------------------------------------
TEST_CASE("deckStateAtDeal(seed=42, decks=6, dealt=288) reproduces the fixture's remaining section exactly",
          "[DecisionFork][Reconstruct]")
{
    const Fixture fixture = read_fixture();
    REQUIRE(fixture.seed == 42ULL);
    REQUIRE(fixture.decks == 6);
    REQUIRE(fixture.shoe.size() == 313u);
    REQUIRE(fixture.drawn.size() == 288u);
    REQUIRE(fixture.remaining.size() == 24u);

    const fork::DeckState state = fork::deckStateAtDeal(fixture.seed, fixture.decks, fixture.dealt);

    REQUIRE(state.cardsRemoved == 289u);
    REQUIRE(state.remaining.size() == fixture.remaining.size());
    REQUIRE(deckStateKey(state.remaining) == deckStateKey(fixture.remaining));

    // The remaining section is shoe indices 0-23, in order — the deepest cards of the shoe.
    for (std::size_t i = 0; i < fixture.remaining.size(); ++i)
        REQUIRE(cardKey(state.remaining[i]) == cardKey(fixture.shoe[i]));
}

// ---------------------------------------------------------------------------
TEST_CASE("cutCardDoublePop: 288 draws remove 289 cards and the 288th drawn card is 4,1, not the cut card 14,0",
          "[DecisionFork][CutCard]")
{
    const Fixture fixture = read_fixture();

    const fork::DeckState state = fork::deckStateAtDeal(fixture.seed, fixture.decks, fixture.dealt);

    // The double-pop: Deck::draw() pops cards.back(), and when that card isCutCard() it pops a SECOND
    // card and returns that one. So 288 draws remove 289 cards, not 288.
    REQUIRE(state.cardsRemoved == 289u);
    REQUIRE(state.cardsRemoved != fixture.dealt);
    REQUIRE(state.cutCardConsumed);

    // The fixture's 288th drawn entry (index 287) is 4,1 — shoe index 24, the card immediately
    // before the cut card at shoe index 25 — and never the cut card itself.
    const Card& lastDrawn = fixture.drawn[fixture.drawn.size() - 1];
    REQUIRE(cardKey(lastDrawn) == "4,1");
    REQUIRE(cardKey(fixture.shoe[24]) == "4,1");
    REQUIRE(cardKey(fixture.shoe[25]) == "14,0");
    REQUIRE_FALSE(lastDrawn.isCutCard());

    // The cut card appears in NO drawn line.
    for (const Card& c : fixture.drawn)
        REQUIRE_FALSE(c.isCutCard());

    // The reconstruction agrees with the fixture on where the cut card was consumed: dropping 289
    // cards from the back of the supplied shoe leaves exactly the fixture's 24-card remaining block.
    const fork::DeckState fromShoe = fork::deckStateAtDeal(fixture.shoe, fixture.dealt);
    REQUIRE(fromShoe.cardsRemoved == 289u);
    REQUIRE(fromShoe.cutCardConsumed);
    REQUIRE(deckStateKey(fromShoe.remaining) == deckStateKey(fixture.remaining));
}

// ---------------------------------------------------------------------------
TEST_CASE("the fork-marker set equals the set of rounds where the human had a choice",
          "[DecisionFork][Markers]")
{
    // A human hand with a real choice, a human blackjack hand (no choice), an NPC seat with actions,
    // a surrendered human hand, and a round whose up-card is an ace with insurance taken.
    ShoeRecord shoe = makeShoe({
        makeRound({makeHand({"H", "S"}, 0), makeHand({}, 0)}, {make_card(10, Suit::Hearts), make_card(9, Suit::Spades)}),
        makeRound({makeHand({"R"}, 0, false, 0, true)}, {make_card(7, Suit::Hearts), make_card(8, Suit::Spades)}),
        makeRound({makeHand({"H"}, 1)}, {make_card(6, Suit::Hearts), make_card(10, Suit::Clubs)}),
        makeRound({makeHand({}, 0, true, 5)}, {make_card(10, Suit::Hearts), make_card(1, Suit::Spades)}),
    });

    const std::vector<fork::ForkMarker> markers = fork::forkMarkers(shoe);

    // Expected: round 0 -> two action tokens (H, S); round 1 -> the surrender token; round 2 -> NPC,
    // skipped; round 3 -> the insurance marker only. Nothing else.
    const std::size_t expectedCount = 4u;
    REQUIRE(markers.size() == expectedCount);

    std::vector<std::string> got;
    for (const fork::ForkMarker& m : markers)
        got.push_back(markerKey(m));
    std::sort(got.begin(), got.end());

    // Exactly the human-choice set: round 0 hand 0's two action tokens, round 1's surrender, and
    // round 3's insurance marker. The blackjack hand (round 0 hand 1, no actions) and the NPC seat
    // (round 2, playerIndex 1) contribute nothing.
    const std::vector<std::string> want = {"0:0:H", "0:0:S", "1:0:R", "3:0:-:I"};
    REQUIRE(got.size() == want.size());
    for (std::size_t i = 0; i < want.size(); ++i)
        REQUIRE(got[i] == want[i]);

    // Every action token the module emits is in the charset Game.cpp actually pushes.
    for (const fork::ForkMarker& m : markers)
        CHECK((m.insurance || shoeshare::isActionChar(m.action)));
}

// ---------------------------------------------------------------------------
TEST_CASE("surrender and insurance change the card count: modelled explicitly",
          "[DecisionFork][CardCount]")
{
    GameRules rules;
    rules.surrenderType = SurrenderType::Late;
    REQUIRE(rules.surrenderEnabled());

    // One card per hit, one for a double's single draw, two for a split (one to each new hand),
    // none for standing, none for surrender, none for insurance.
    REQUIRE(fork::cardsConsumedByAction('H', rules) == 1);
    REQUIRE(fork::cardsConsumedByAction('D', rules) == 1);
    REQUIRE(fork::cardsConsumedByAction('S', rules) == 0);
    REQUIRE(fork::cardsConsumedByAction('P', rules) == 2);
    REQUIRE(fork::cardsConsumedByAction('R', rules) == 0);
    REQUIRE(fork::cardsConsumedByAction('\0', rules) == 0); // insurance is NOT an action token

    // A surrender fork sits exactly one card shallower than a hit fork at the same deal point.
    const Fixture fixture = read_fixture();
    const std::size_t dealPoint = 100u;
    const fork::DeckState hitFork =
        fork::deckStateAtDeal(fixture.shoe, dealPoint + static_cast<std::size_t>(fork::cardsConsumedByAction('H', rules)));
    const fork::DeckState surrenderFork =
        fork::deckStateAtDeal(fixture.shoe, dealPoint + static_cast<std::size_t>(fork::cardsConsumedByAction('R', rules)));
    REQUIRE(surrenderFork.remaining.size() == hitFork.remaining.size() + 1u);
    REQUIRE(surrenderFork.cardsRemoved + 1u == hitFork.cardsRemoved);

    // Insurance never moves the shoe: it is read from its own fields, never from the action list.
    ShoeRecord shoe = makeShoe({
        makeRound({makeHand({}, 0, true, 5)}, {make_card(10, Suit::Hearts), make_card(1, Suit::Spades)}),
    });
    const std::vector<fork::ForkMarker> markers = fork::forkMarkers(shoe);
    REQUIRE(markers.size() == 1u);
    REQUIRE(markers[0].insurance);
    REQUIRE(fork::cardsConsumedByAction(markers[0].action, rules) == 0);
}

// ---------------------------------------------------------------------------
TEST_CASE("forking past a reshuffle refuses by name: isContinuation is a reconstruction boundary",
          "[DecisionFork][Continuation]")
{
    GameRules rules;

    ShoeRecord continuation = makeShoe({
        makeRound({makeHand({"H", "S"}, 0)}, {make_card(10, Suit::Hearts), make_card(9, Suit::Spades)}),
    });
    continuation.isContinuation = true;

    {
        fork::DecisionFork study(continuation, 0, 0, 'H', rules);
        CHECK_FALSE(study.ok());
        REQUIRE(study.refusal() == fork::Refusal::ContinuationShoe);
        REQUIRE(std::string(fork::refusalName(study.refusal())) == "continuation-shoe");
        // Nothing was invented: no RoundRecord exists behind the refusal.
        REQUIRE(study.result().playerHands.empty());
        REQUIRE(study.result().dealerCards.empty());
        REQUIRE(study.verdict().empty());
        CHECK(PresentationLayout::isSfmlSafeAscii(fork::refusalName(study.refusal())));
    }

    ShoeRecord daily = makeShoe({
        makeRound({makeHand({"H", "S"}, 0)}, {make_card(10, Suit::Hearts), make_card(9, Suit::Spades)}),
    });
    daily.mode = ShoeMode::DailyChallenge;
    daily.dateKey = "2026-11-20";

    {
        fork::DecisionFork study(daily, 0, 0, 'H', rules);
        CHECK_FALSE(study.ok());
        REQUIRE(study.refusal() == fork::Refusal::DailyMode);
        CHECK(PresentationLayout::isSfmlSafeAscii(fork::refusalName(study.refusal())));
    }

    // A fork at a point that is not a player decision refuses by name too — nothing is invented.
    ShoeRecord plain = makeShoe({
        makeRound({makeHand({}, 0)}, {make_card(10, Suit::Hearts), make_card(9, Suit::Spades)}),
    });
    {
        fork::DecisionFork study(plain, 0, 0, 'H', rules);
        CHECK_FALSE(study.ok());
        REQUIRE(study.refusal() == fork::Refusal::NotADecisionPoint);
        CHECK(PresentationLayout::isSfmlSafeAscii(fork::refusalName(study.refusal())));
    }
}

// ---------------------------------------------------------------------------
TEST_CASE("a fork leaves the saved profile byte-identical", "[DecisionFork][Persist]")
{
    test_support::IsolatedHome home("fork_bytes");
    const fs::path profilePath = home.profilePath();

    Game game(true);
    seat_persisting_human(game);

    // Phase 1 — ordinary play, so a real career file exists with rounds in it.
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    REQUIRE(game.testPlayer(0).saveWriteCount >= 1);
    REQUIRE(std::filesystem::exists(profilePath));
    const std::string before = read_whole_file(profilePath);
    REQUIRE_FALSE(before.empty());
    const int writesBefore = game.testPlayer(0).saveWriteCount;

    // Phase 2 — the fork. It owns its own headless Game and turns OFF the shared predicate, so
    // none of the three gated paths (write, history, achievement) can reach the career file.
    GameRules rules;
    ShoeRecord shoe = makeShoe({
        makeRound({makeHand({"H", "S"}, 0)}, {make_card(10, Suit::Hearts), make_card(9, Suit::Spades)}),
    });
    {
        fork::DecisionFork study(shoe, 0, 0, 'H', rules);
        REQUIRE(study.ok());
        REQUIRE(study.gameForTest() != nullptr);
        CHECK_FALSE(study.gameForTest()->persistsProgress());
        CHECK(study.gameForTest()->testPlayer(0).saveWriteCount == 0);
    }

    CHECK(game.testPlayer(0).saveWriteCount == writesBefore);
    CHECK(read_whole_file(profilePath) == before);

    // Phase 3 — the gate is reversible, so the byte-identical assertion above is not satisfiable
    // by a game that simply never writes at all.
    game.setPersistsProgress(true);
    CHECK(game.persistsProgress());
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    CHECK(game.testPlayer(0).saveWriteCount > writesBefore);
    CHECK(read_whole_file(profilePath) != before);
}