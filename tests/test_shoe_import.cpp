// Locks the IMPORT side of shoe codes (include/ShoeImport.hpp) -- IDEAS.md #4, milestone 2.
//
// WHY THIS EXISTS SEPARATELY FROM THE CODEC. Decoding a code proves the bytes are well formed;
// importing one decides what happens on THIS machine. Two invariants carry the whole safety story:
//
//   1. An imported shoe is a GUEST shoe. It never touches the player's saved profile. That is
//      structural, not a convention: ShoeMode::Imported gets its own case in
//      PlayerProfile::addShoeRecord(), so "it cannot reach career history" is a switch case, and the
//      byte-identical test below is the proof. (Rule 5; B24/B26 are what a bad write does.)
//   2. The import rebuilds the SENDER's game: the same shoe card for card, under the sender's rules,
//      seat count, counting style and starting bankroll -- and it refuses anything the codec cannot
//      describe exactly (a continuation shoe, a Daily, an Imported shoe being re-imported).
//
// Written first: it did not compile until ShoeImport.hpp existed and ShoeMode::Imported was added.

#include <catch2/catch_all.hpp>

#include <filesystem>
#include <fstream>
#include <string>

#include "ShoeImport.hpp"
#include "ShoeCode.hpp"
#include "Card.hpp"
#include "Constants.hpp"
#include "Deck.hpp"
#include "Game.hpp"
#include "GameRecord.hpp"
#include "Player.hpp"
#include "PlayerProfile.hpp"
#include "test_support.hpp"
#include "test_support/DeterministicShoe.hpp"

#include <vector>

using shoecode::ShoeCode;
using shoeimport::ImportResult;

namespace {

ShoeCode sample(ShoeMode mode = ShoeMode::Regular, int decks = 6,
                unsigned long long seed = 0x2468ACE0BDF13579ULL)
{
    ShoeCode c;
    c.mode = mode;
    c.decks = decks;
    c.seed = seed;
    c.shoeCardCount = decks * 52 + 1;
    c.rules = GameRules{};
    c.rules.dealerStandsOnSoft17 = true;
    c.rules.surrenderType = SurrenderType::Early;
    c.rules.maxSplitHands = 3;
    c.players = 3;
    c.countingStyle = 0; // HI_LO
    c.startingBankroll = 25000;
    return c;
}

std::string read_whole_file(const std::filesystem::path& p)
{
    std::ifstream in(p, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

} // namespace

TEST_CASE("ShoeImport: a code maps to a complete session setup, every field carried", "[ShoeImport]")
{
    const std::string code = shoecode::encode(sample());
    const ImportResult r = shoeimport::prepare(code);
    REQUIRE(r.ok);
    INFO(r.error);

    CHECK(r.setup.decks == 6);
    CHECK(r.setup.seed == 0x2468ACE0BDF13579ULL);
    CHECK(r.setup.shoeCardCount == 6 * 52 + 1);
    CHECK(r.setup.rules.dealerStandsOnSoft17 == true);
    CHECK(r.setup.rules.surrenderType == SurrenderType::Early);
    CHECK(r.setup.rules.maxSplitHands == 3);
    CHECK(r.setup.players == 3);
    CHECK(r.setup.countingStyle == 0);
    CHECK(r.setup.startingBankroll == 25000);
    // The two invariants, as data: the record is tagged Imported and the session cannot persist.
    CHECK(r.setup.recordMode == ShoeMode::Imported);
    CHECK_FALSE(r.setup.persistsProgress);
    // The setup carries the canonical code, so the screen can show what was loaded.
    CHECK(r.setup.code == code);
}

TEST_CASE("ShoeImport: the imported shoe is the sender's shoe, card for card, under the sender's rules",
          "[ShoeImport][Golden]")
{
    const ImportResult r = shoeimport::prepare(shoecode::encode(sample()));
    REQUIRE(r.ok);

    const ShoeCode senderCode = sample();
    Deck sender;
    sender.create(senderCode.decks);
    sender.shuffleWithSeed(senderCode.seed);
    Deck imported;
    imported.create(r.setup.decks);
    imported.shuffleWithSeed(r.setup.seed);

    REQUIRE(imported.size() == sender.size());
    for (std::size_t i = 0; i < sender.size(); ++i)
    {
        INFO(i);
        CHECK(imported.getCard(i).value == sender.getCard(i).value);
        CHECK(imported.getCard(i).suit == sender.getCard(i).suit);
    }
    // The rules travel with the shoe: an S17 shoe imports as an S17 shoe, and the seat count and
    // starting stack are the sender's, not the importer's.
    CHECK(r.setup.rules.dealerStandsOnSoft17);
    CHECK(r.setup.players == 3);
    CHECK(r.setup.startingBankroll == 25000);
}

TEST_CASE("ShoeImport: prepare refuses every code it cannot reproduce exactly", "[ShoeImport][guard]")
{
    // A corrupted code: the codec's rejection reason is passed through so the entry screen can print it.
    const std::string code = shoecode::encode(sample());
    std::string corrupted = code;
    corrupted[3] = (corrupted[3] == 'A') ? 'B' : 'A';
    const ImportResult bad = shoeimport::prepare(corrupted);
    CHECK_FALSE(bad.ok);
    CHECK_FALSE(bad.error.empty());

    // Empty and whitespace-only input are rejections with a reason, not a silent default setup.
    CHECK_FALSE(shoeimport::prepare("").ok);
    CHECK_FALSE(shoeimport::prepare("   \n\t ").ok);

    // A continuation shoe never encodes, so it can never import.
    ShoeCode cont = sample();
    cont.isContinuation = true;
    CHECK(shoecode::encode(cont).empty());

    // A Daily code cannot be produced; a crafted one must not import (rule 8: the date IS the seed).
    ShoeCode daily = sample(ShoeMode::DailyChallenge);
    CHECK(shoecode::encode(daily).empty());
    CHECK_FALSE(shoecode::validate(daily).empty());

    // An Imported shoe is a guest, not a source: a code describing one is rejected, so a chain of
    // re-imports cannot launder a shoe's provenance.
    ShoeCode guest = sample();
    guest.mode = ShoeMode::Imported;
    CHECK(shoecode::encode(guest).empty());
    CHECK_FALSE(shoecode::validate(guest).empty());
}

TEST_CASE("ShoeImport: an imported shoe record reaches NO history list and leaves the saved profile byte-identical",
          "[ShoeImport][rule5][Golden]")
{
    test_support::IsolatedHome home("shoe_import_profile");
    const std::filesystem::path profilePath = home.profilePath();

    PlayerProfile base;
    ShoeRecord career;
    career.mode = ShoeMode::Regular;
    career.rounds.push_back(RoundRecord{});
    career.shuffleSeed = 1;
    career.shoeDecks = 6;
    career.shoeCardCount = 313;
    ShoeRecord daily = career;
    daily.mode = ShoeMode::DailyChallenge;
    ShoeRecord tourney = career;
    tourney.mode = ShoeMode::Tournament;
    base.addShoeRecord(career);
    base.addShoeRecord(daily);
    base.addShoeRecord(tourney);
    base.save(profilePath);
    REQUIRE(std::filesystem::exists(profilePath));
    const std::string before = read_whole_file(profilePath);
    REQUIRE_FALSE(before.empty());
    const int careerBefore = static_cast<int>(base.getLongHistory().size());
    const int dailyBefore = static_cast<int>(base.dailyShoes.size());
    const int tourneyBefore = static_cast<int>(base.tournamentShoes.size());
    const int multiBefore = static_cast<int>(base.multiplayerShoes.size());
    REQUIRE(careerBefore >= 1);

    // The guest shoe: the same shape, tagged Imported.
    ShoeRecord guest = career;
    guest.mode = ShoeMode::Imported;
    base.addShoeRecord(guest);

    CHECK(static_cast<int>(base.getLongHistory().size()) == careerBefore);
    CHECK(static_cast<int>(base.dailyShoes.size()) == dailyBefore);
    CHECK(static_cast<int>(base.tournamentShoes.size()) == tourneyBefore);
    CHECK(static_cast<int>(base.multiplayerShoes.size()) == multiBefore);

    base.save(profilePath);
    CHECK(read_whole_file(profilePath) == before); // byte-identical, not merely equivalent

    // The gate is not a no-op: a Regular record from the same profile still lands in career history,
    // so the assertions above measure a router, not a profile that never appends.
    ShoeRecord ordinary = career;
    ordinary.shuffleSeed = 777;
    base.addShoeRecord(ordinary);
    CHECK(static_cast<int>(base.getLongHistory().size()) == careerBefore + 1);
}

TEST_CASE("ShoeImport: codeFor() encodes the live shoe, and refuses a continuation or Daily shoe",
          "[ShoeImport][rule2][rule8]")
{
    Deck deck;
    deck.create(8);
    deck.shuffleWithSeed(0x13579BDF08642ACEULL);

    const std::string code = shoeimport::codeFor(deck, static_cast<int>(deck.size()), ShoeMode::Regular,
                                                 GameRules{}, 4, 1, GameConfig::STARTING_BANKROLL,
                                                 /*isContinuation=*/false);
    REQUIRE_FALSE(code.empty());
    const ImportResult r = shoeimport::prepare(code);
    REQUIRE(r.ok);
    CHECK(r.setup.decks == 8);
    CHECK(r.setup.seed == deck.shuffleSeed());
    CHECK(r.setup.shoeCardCount == static_cast<int>(deck.size()));

    CHECK(shoeimport::codeFor(deck, static_cast<int>(deck.size()), ShoeMode::Regular, GameRules{}, 4, 1,
                              GameConfig::STARTING_BANKROLL, /*isContinuation=*/true)
              .empty());
    CHECK(shoeimport::codeFor(deck, static_cast<int>(deck.size()), ShoeMode::DailyChallenge, GameRules{}, 1, 1,
                              GameConfig::STARTING_BANKROLL, false)
              .empty());
}

// =============================================================================
// The WIRING (milestone 2b): the same invariants, on the live Game.
//
// Everything above is pure mapping. These drive the real session startImportedShoe() builds, because
// the danger was never the decode -- it is a session that WRITES. Three things must hold on the live
// object: the saved profile is byte-identical across a whole imported run (rule 5); the guest's
// non-persisting flag DIES with the session (the B25 shape -- a flag that outlives its session makes
// the next ordinary game stop saving); and the Daily's one-attempt gate cannot be reached through
// an import.
// =============================================================================

namespace {

// The alternating 10/7 shoe from tests/test_persists_progress.cpp: the human's two cards are always a
// hard 17, so exactly one hand settles per driven round and the write counts stay exact.
std::vector<Card> neutral_shoe(int n = 240)
{
    const Suit suits[4] = {Suit::Spades, Suit::Hearts, Suit::Diamonds, Suit::Clubs};
    std::vector<Card> shoe;
    shoe.reserve(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
        shoe.push_back(test_support::make_card((i % 2 == 0) ? 10 : 7, suits[i % 4]));
    return shoe;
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

void seat_persisting_human(Game& game)
{
    // B3: the fixture pins through the harness (a CONTROLLED deck — the alternating 10/7 shoe
    // is an exact card order, and the write counts below are exact).
    test_support::determinism::PinnedShoe watch(game, neutral_shoe());
    game.startTestRound();
    game.testPlayer(0).setPersistable(true);
}

shoeimport::Setup guest_setup()
{
    const ImportResult r = shoeimport::prepare(shoecode::encode(sample()));
    REQUIRE(r.ok);
    return r.setup;
}

} // namespace

TEST_CASE("The wiring: a whole imported run leaves the saved profile byte-identical, and the flag dies with the session",
          "[ShoeImport][rule5][Golden]")
{
    test_support::IsolatedHome home("shoe_import_wiring");
    const std::filesystem::path profilePath = home.profilePath();

    Game game(true);
    seat_persisting_human(game);

    // Phase 1 -- ordinary play, so a real career file exists with rounds in it.
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    REQUIRE(game.testPlayer(0).saveWriteCount >= 1);
    REQUIRE(std::filesystem::exists(profilePath));
    const std::string before = read_whole_file(profilePath);
    REQUIRE_FALSE(before.empty());
    const int writesBefore = game.testPlayer(0).saveWriteCount;
    REQUIRE(writesBefore >= 1);

    // Phase 2 -- the guest shoe, driven across the autosave cadence, a shoe boundary and the B7 exit
    // choke point: every write path the game owns.
    game.startImportedShoe(guest_setup());
    CHECK(game.importedActive());
    CHECK_FALSE(game.importedCode().empty());
    CHECK_FALSE(game.persistsProgress());
    // The guest session builds its OWN table, like the Daily's -- so seat 0 is now a fresh ephemeral
    // seat, and its write counter starts at zero. That is the point: the seat that would write is not
    // the seat that owns the career.
    CHECK_FALSE(game.testPlayer(0).isPersistable()); // ephemeral, like the Daily's
    const int guestWritesAtStart = game.testPlayer(0).saveWriteCount;

    drive_rounds(game, 12);
    // A DETERMINISTIC boundary (B18/B20: no OS RNG). `startNewShoe()` shuffles with the unseeded
    // OS shuffle, and a shoe whose order is random is a shoe whose round count is random -- an
    // Ace up card parks a round in OfferInsurance, where H/S are ignored, and the driven rounds
    // stop settling. That is how this test flaked 2 runs in 12 before this line existed.
    // B3: the boundary and the re-pin both go through the harness. The harness's pin IS
    // Game::startNewShoeWithSeedForTest(kShoeSeed) -- the same named seed the suite pins --
    // and the re-pin is the controlled neutral shoe, which is what keeps the round count exact.
    test_support::determinism::PinnedShoe watch(game, test_support::determinism::kShoeSeed);
    watch.pinControlled(neutral_shoe());
    drive_rounds(game, 6);
    game.persistOnExit();

    CHECK(game.testPlayer(0).saveWriteCount == guestWritesAtStart); // the guest seat never wrote
    CHECK(read_whole_file(profilePath) == before);
    CHECK(static_cast<int>(game.testPlayer(0).getProfile().getLongHistory().size()) == 0);

    // Phase 3 -- the flag dies with the session. Every entry point calls beginExclusiveSession(),
    // which restores persistsProgress_, so the NEXT ordinary game writes again. Without that, an
    // import would leave the player's career silently unsaved -- the B25 shape, one field over.
    game.startNewGame();
    CHECK(game.persistsProgress());
    CHECK_FALSE(game.importedActive());
    CHECK(game.importedCode().empty());
    game.testPlayer(0).setPersistable(true); // startNewGame builds fresh seats
    // B3: the re-pin after this boundary goes through the harness too.
    watch.pinControlled(neutral_shoe());  // deterministic hands (B18): no OS RNG
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    CHECK(game.testPlayer(0).saveWriteCount >= 1); // the ordinary seat writes again
    CHECK(read_whole_file(profilePath) != before);
}

TEST_CASE("The wiring: an imported shoe is never bookable as a Daily attempt", "[ShoeImport][rule8][guard]")
{
    test_support::IsolatedHome home("shoe_import_daily_gate");
    const std::filesystem::path profilePath = home.profilePath();

    Game game(true);
    seat_persisting_human(game);
    drive_rounds(game, 3);
    game.persistOnExit();
    REQUIRE(std::filesystem::exists(profilePath));

    PlayerProfile before = PlayerProfile::load(profilePath);
    const std::string beforeBytes = read_whole_file(profilePath);
    const bool hadActiveDaily = before.dailyHasActiveShoe();
    const std::string activeKey = before.dailyActiveDateKey;
    const std::string lastPlayed = before.dailyLastPlayed;
    const int dailyShoes = static_cast<int>(before.dailyShoes.size());
    const int streak = before.dailyStreak;
    REQUIRE_FALSE(hadActiveDaily); // a fresh profile has no Daily in flight

    // The guest shoe, played across a shoe boundary. Nothing about a Daily is touched: no shoe is ever
    // stamped STARTED on the career file, so the one-attempt gate sees exactly what it saw before the
    // import -- an imported shoe cannot be an attempt at anything.
    game.startImportedShoe(guest_setup());
    drive_rounds(game, 10);
    // B3: the boundary and the re-pin go through the harness — the same named seed (kShoeSeed
    // IS 0xC0FFEE), and the controlled neutral shoe keeps the driven round count exact.
    test_support::determinism::PinnedShoe watch(game, test_support::determinism::kShoeSeed);
    watch.pinControlled(neutral_shoe()); // deterministic boundary (B18): no OS RNG
    drive_rounds(game, 4);
    game.persistOnExit();

    PlayerProfile after = PlayerProfile::load(profilePath);
    CHECK(after.dailyHasActiveShoe() == hadActiveDaily);
    CHECK(after.dailyActiveDateKey == activeKey);
    CHECK(after.dailyLastPlayed == lastPlayed);
    CHECK(static_cast<int>(after.dailyShoes.size()) == dailyShoes);
    CHECK(after.dailyStreak == streak);
    CHECK(read_whole_file(profilePath) == beforeBytes); // the Daily gate's bytes did not move at all
}

TEST_CASE("The entry screen: the buffer clamps, and a pasted code with spaces and newlines decodes",
          "[ShoeImport][entry]")
{
    Game game(true);

    // The clamp is Constants::MAX_SHOE_CODE_INPUT, ABOVE the 26-character token, so a paste that
    // arrives wrapped by a chat client still fits and still decodes.
    const std::string code = shoecode::encode(sample());
    REQUIRE(code.size() == shoecode::kCodeLength);
    const std::string pasted = code.substr(0, 13) + "\n" + code.substr(13) + "  ";
    for (char c : pasted)
        game.shoeCodeEntryAppendChar(c);
    CHECK(game.shoeCodeEntryText().size() == pasted.size());

    // The wrapped paste decodes to the same shoe: whitespace is the decoder's to strip, not the
    // entry field's to reject.
    const ImportResult r = shoeimport::prepare(game.shoeCodeEntryText());
    REQUIRE(r.ok);
    CHECK(r.setup.code == code); // the canonical token, which is what the screen shows back

    // Overflow past the clamp is dropped, not appended: the field cannot grow without bound.
    game.shoeCodeEntryClear();
    for (int i = 0; i < 200; ++i)
        game.shoeCodeEntryAppendChar('A');
    CHECK(game.shoeCodeEntryText().size() == Constants::MAX_SHOE_CODE_INPUT);

    // Backspace edits; clearing drops both the text and the last rejection reason.
    game.shoeCodeEntryBackspace();
    CHECK(game.shoeCodeEntryText().size() == Constants::MAX_SHOE_CODE_INPUT - 1);
    game.setShoeCodeEntryStatus("some reason");
    game.shoeCodeEntryClear();
    CHECK(game.shoeCodeEntryText().empty());
    CHECK(game.shoeCodeEntryStatus().empty());
}

TEST_CASE("The pause panel's code: the shoe in play has one, a Daily's shoe has none",
          "[ShoeImport][rule8][entry]")
{
    // IsolatedHome for determinism, not safety: startDailySession() stamps the shoe STARTED on the
    // career file (the Daily's one-attempt gate), and this test wants a known profile under it.
    test_support::IsolatedHome home("shoe_import_pause_code");
    Game game(true);
    test_support::seed_deck(game, neutral_shoe());
    game.startTestRound();

    // Ordinary play: the shoe the player is standing in encodes, and the token round-trips to the same
    // decks and seed. Loading it produces a GUEST -- the mode is not carried across.
    game.startNewGame();
    const std::string code = game.currentShoeCode();
    REQUIRE_FALSE(code.empty());
    const ImportResult r = shoeimport::prepare(code);
    REQUIRE(r.ok);
    // The code describes THIS shoe: its deck count is the live shoe's, and the shoe's card count is
    // decks*52 + 1 (the cut card included), which is exactly the import's exactness guard.
    CHECK(r.setup.decks * 52 + 1 == static_cast<int>(game.deckSizeForTest()));
    CHECK(game.currentShoeCode() == code); // stable: the same shoe encodes to the same token
    CHECK(r.setup.recordMode == ShoeMode::Imported); // loading it produces a GUEST, never a Regular

    // A Daily's shoe has no code (rule 8): its seed IS the date, so sharing it invites a replay of a
    // scored attempt. The pause panel shows no line, and the copy key leaves the clipboard alone.
    game.startDailySession("2026-11-13", /*practice=*/true);
    CHECK(game.currentShoeCode().empty());
}
