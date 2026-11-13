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
#include "Deck.hpp"
#include "GameRecord.hpp"
#include "PlayerProfile.hpp"
#include "test_support.hpp"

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
