// D3d -- the DeviationRecord schema: the two appended signals (isSplit, forcedAction), their
// save/load round-trip, and the migration for records/shoes serialized BEFORE this item.
//
// The ground truth this item starts from: DeviationRecord (include/GameRecord.hpp) had NINE fields
// and no way to say "this stand was forced" or "this play was made on a split hand". The signals
// exist elsewhere -- Hand::isSplitAce()/splitAceNeedsMoreCards() (include/Hand.hpp:22,24) and the
// replay record's isSplit (include/Replay.hpp:72) -- so the split-ace case (an ace split that
// received a ten is FORCED to stand, and standing on 21 is not a leak) was inexpressible. This
// item ships the SIGNAL only: the fields, the writer that fills them from the hand, the round-trip,
// and the migration. No leak policy -- D3c consumes it.
//
// APPEND, never INSERT: the two fields go after `won`; the nine keep their names, order and types.
// The offsetof asserts below are what prove that -- a renumbered field is a broken save.

#include <catch2/catch_all.hpp>

#include "GameRecord.hpp"
#include "Serialization.hpp"
#include "PlayerProfile.hpp"
#include "Game.hpp"
#include "GameRules.hpp"
#include "Constants.hpp"
#include "test_support.hpp"

#include <cstddef>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

// The fixture is a checked-in pre-item artifact, read from disk through __FILE__ because the test
// binary runs from build/ (the convention tests/fixtures/leak_impossible.json and
// tests/test_leak_report.cpp:491 follow).
fs::path preSplitFixturePath()
{
    return fs::path(__FILE__).parent_path() / "fixtures" / "record_pre_split.json";
}

// A record for a play made ON a split hand that the engine left no legal alternative for: the
// split-ace forced stand. Values match what Game::logStrategyDeviation writes for that situation
// (soft 17 vs a 6; the book says D, the player stood).
DeviationRecord splitForcedRecord()
{
    DeviationRecord r;
    r.playerValue = 17;
    r.dealerUpValue = 6;
    r.wasSoft = true;
    r.wasPair = false;
    r.pairValue = 0;
    r.actionTaken = 'S';
    r.correctAction = 'D';
    r.bet = 100;
    r.won = false;
    r.isSplit = true;
    r.forcedAction = true;
    return r;
}

// The nine fields, exactly as a pre-item writer would have produced them: hard 16 vs a 10, hit
// where the book says stand. No new field is set, because none existed.
DeviationRecord nineFieldRecord()
{
    DeviationRecord r;
    r.playerValue = 16;
    r.dealerUpValue = 10;
    r.wasSoft = false;
    r.wasPair = false;
    r.pairValue = 0;
    r.actionTaken = 'H';
    r.correctAction = 'S';
    r.bet = 100;
    r.won = true;
    return r;
}

// The evidence the report asks for: the serialized record before and after the round-trip.
void printEvidence(const std::string& label, const nlohmann::json& j)
{
    std::cout << "[D3d-evidence] " << label << ": " << j.dump() << std::endl;
}

} // namespace

// --------------------------------------------------------------------------
// The named red test. Red today because DeviationRecord::isSplit / ::forcedAction do not exist,
// so this TU does not compile and `ctest --test-dir build -R "Record:split:"` matches nothing.
// The test is NOT weakened to make it compile.
// --------------------------------------------------------------------------
TEST_CASE("Record:split: a split hand's record round-trips isSplit and forcedAction", "[D3d][Record][Serialization]")
{
    const DeviationRecord rec = splitForcedRecord();

    nlohmann::json j;
    nlohmann::to_json(j, rec);

    // The keys are written, and written as booleans -- not as a re-derived guess.
    CHECK(j.contains("isSplit"));
    CHECK(j.contains("forcedAction"));
    CHECK(j.at("isSplit").is_boolean());
    CHECK(j.at("forcedAction").is_boolean());
    CHECK(j.at("isSplit").get<bool>() == true);
    CHECK(j.at("forcedAction").get<bool>() == true);

    printEvidence("before the round-trip (the record as the writer built it)", j);

    DeviationRecord back;
    nlohmann::from_json(j, back);

    // Both flags survive exactly.
    CHECK(back.isSplit == true);
    CHECK(back.forcedAction == true);

    nlohmann::json again;
    nlohmann::to_json(again, back);
    printEvidence("after the round-trip (must be byte-identical to the first)", again);
    CHECK(again == j);

    // The nine existing fields are unchanged through the same round-trip.
    CHECK(back.playerValue == rec.playerValue);
    CHECK(back.dealerUpValue == rec.dealerUpValue);
    CHECK(back.wasSoft == rec.wasSoft);
    CHECK(back.wasPair == rec.wasPair);
    CHECK(back.pairValue == rec.pairValue);
    CHECK(back.actionTaken == rec.actionTaken);
    CHECK(back.correctAction == rec.correctAction);
    CHECK(back.bet == rec.bet);
    CHECK(back.won == rec.won);
}

// The nine keys survive by name and value, and the two new ones APPEND rather than insert.
TEST_CASE("Record:split: the nine existing fields round-trip unchanged and the two new ones append", "[D3d][Record][Schema]")
{
    // APPEND, never INSERT: the two new fields sit AFTER `won` in the struct. A renumbered field
    // would move these offsets and break every save written before this item.
    static_assert(offsetof(DeviationRecord, isSplit) > offsetof(DeviationRecord, won), "isSplit must APPEND after won");
    static_assert(offsetof(DeviationRecord, forcedAction) > offsetof(DeviationRecord, isSplit), "forcedAction must APPEND after isSplit");

    const DeviationRecord rec = nineFieldRecord();

    nlohmann::json j;
    nlohmann::to_json(j, rec);

    // The nine keys, by name.
    for (const char* key : {"playerValue", "dealerUpValue", "wasSoft", "wasPair", "pairValue",
                            "actionTaken", "correctAction", "bet", "won"})
        CHECK(j.contains(key));

    // The char fields ride as one-character strings -- the existing fixture convention
    // (tests/fixtures/leak_impossible.json), which keeps an old file readable.
    CHECK(j.at("actionTaken").get<std::string>() == std::string(1, rec.actionTaken));
    CHECK(j.at("correctAction").get<std::string>() == std::string(1, rec.correctAction));
    CHECK(j.at("playerValue").get<int>() == 16);
    CHECK(j.at("dealerUpValue").get<int>() == 10);
    CHECK(j.at("bet").get<int>() == 100);
    CHECK(j.at("won").get<bool>() == true);

    // The two new keys are written too, unconditionally, after the nine.
    CHECK(j.contains("isSplit"));
    CHECK(j.contains("forcedAction"));
    CHECK(j.at("isSplit").get<bool>() == false);
    CHECK(j.at("forcedAction").get<bool>() == false);

    printEvidence("a nine-field record, serialized by the new schema", j);

    DeviationRecord back;
    nlohmann::from_json(j, back);
    CHECK(back.playerValue == 16);
    CHECK(back.dealerUpValue == 10);
    CHECK(back.wasSoft == false);
    CHECK(back.wasPair == false);
    CHECK(back.pairValue == 0);
    CHECK(back.actionTaken == 'H');
    CHECK(back.correctAction == 'S');
    CHECK(back.bet == 100);
    CHECK(back.won == true);
    CHECK(back.isSplit == false);
    CHECK(back.forcedAction == false);
}

// The migration, proven against a real pre-item artifact rather than one generated at test time.
TEST_CASE("Record:split: a pre-item record loads with safe defaults and loses nothing", "[D3d][Record][Migration]")
{
    std::ifstream in(preSplitFixturePath());
    if (!in)
        throw std::runtime_error("fixture: cannot open " + preSplitFixturePath().string());

    nlohmann::json root;
    in >> root;

    // The fixture is a pre-item artifact: exactly the nine keys, neither new key present.
    const nlohmann::json& stored = root.at("record");
    CHECK(!stored.contains("isSplit"));
    CHECK(!stored.contains("forcedAction"));

    DeviationRecord rec;
    nlohmann::from_json(stored, rec);

    // Nothing is lost...
    CHECK(rec.playerValue == 16);
    CHECK(rec.dealerUpValue == 10);
    CHECK(rec.wasSoft == false);
    CHECK(rec.wasPair == false);
    CHECK(rec.pairValue == 0);
    CHECK(rec.actionTaken == 'H');
    CHECK(rec.correctAction == 'S');
    CHECK(rec.bet == 100);
    CHECK(rec.won == false);
    // ...and the new fields default safe.
    CHECK(rec.isSplit == false);
    CHECK(rec.forcedAction == false);

    // A pre-item shoe, in the exact RoundRecord/HandOutcome wire shape, still loads: the nested
    // reads are j.at() strict, so every required key has to be in the fixture.
    ShoeRecord shoe;
    nlohmann::from_json(root.at("shoe"), shoe);
    CHECK(shoe.shoeDecks == 6);
    CHECK(shoe.shuffleSeed == 20251128ull);
    CHECK(shoe.shoeCardCount == 312);
    CHECK(shoe.isContinuation == false);
    CHECK(shoe.completed == true);
    CHECK(shoe.bankrollAtShoeEnd == 900);
    CHECK(shoe.rounds.size() == 1u);
    const RoundRecord& round = shoe.rounds[0];
    CHECK(round.dealerCards.size() == 2u);
    CHECK(round.playerHands.size() == 1u);
    CHECK(round.runningCount == -1);
    CHECK(round.cardsRemaining == 309);
    CHECK(round.timestamp == 1764950400ll);
    const HandOutcome& outcome = round.playerHands[0];
    CHECK(outcome.cards.size() == 2u);
    CHECK(outcome.actions.size() == 2u);
    CHECK(outcome.wager == 100);
    CHECK(outcome.playerName == "Player");

    // The same shoe through the profile's own save/load path -- the file boundary, not just the
    // in-memory hook. temp_path, never ~/.local/share/blackjack/saves/.
    PlayerProfile profile;
    // The profile's career path completes a Regular shoe's rounds from its in-progress history
    // (src/PlayerProfile.cpp:125), so the round is fed the way the engine feeds it: one settled
    // round record, then the shoe that carries it.
    profile.addRoundRecord(shoe.rounds[0]);
    profile.addShoeRecord(shoe);
    const std::string path = test_support::temp_path("record", "pre_split").string();
    profile.save(path);

    // The written bytes, read back as JSON: the shoe's rounds must be IN the file. This separates
    // "the profile dropped the round on write" from "the load path refused it".
    {
        std::ifstream written(path);
        nlohmann::json writtenJson;
        written >> writtenJson;
        const bool fileHasTheRound = writtenJson.contains("longHistory") && writtenJson.at("longHistory").is_array() &&
                                     writtenJson.at("longHistory").size() == 1u &&
                                     writtenJson.at("longHistory")[0].contains("rounds") &&
                                     writtenJson.at("longHistory")[0].at("rounds").is_array() &&
                                     writtenJson.at("longHistory")[0].at("rounds").size() == 1u;
        CHECK(fileHasTheRound);
    }

    const PlayerProfile loaded = PlayerProfile::load(path);
    REQUIRE(loaded.getLongHistory().size() == 1u);
    const ShoeRecord& again = loaded.getLongHistory()[0];
    CHECK(again.rounds.size() == 1u);
    CHECK(again.shuffleSeed == shoe.shuffleSeed);
    CHECK(again.shoeDecks == shoe.shoeDecks);
    CHECK(again.shoeCardCount == shoe.shoeCardCount);
    CHECK(again.isContinuation == shoe.isContinuation);
    CHECK(again.completed == shoe.completed);
    CHECK(again.bankrollAtShoeEnd == shoe.bankrollAtShoeEnd);
    CHECK(again.rounds[0].playerHands.size() == 1u);
    CHECK(again.rounds[0].playerHands[0].cards.size() == 2u);
    CHECK(again.rounds[0].playerHands[0].wager == 100);
    CHECK(again.mode == shoe.mode);
}

// An unknown extra key must not throw: the reader names what it reads, it does not validate the object.
TEST_CASE("Record:split: an unknown extra key in a record's JSON does not throw", "[D3d][Record][Schema]")
{
    nlohmann::json j = nlohmann::json::object();
    j["playerValue"] = 12;
    j["dealerUpValue"] = 4;
    j["wasSoft"] = false;
    j["wasPair"] = false;
    j["pairValue"] = 0;
    j["actionTaken"] = "H";
    j["correctAction"] = "S";
    j["bet"] = 25;
    j["won"] = false;
    j["tomorrowField"] = 7; // a key no writer produces

    DeviationRecord rec;
    nlohmann::from_json(j, rec); // must not throw

    CHECK(rec.playerValue == 12);
    CHECK(rec.dealerUpValue == 4);
    CHECK(rec.actionTaken == 'H');
    CHECK(rec.correctAction == 'S');
    CHECK(rec.bet == 25);
    CHECK(rec.isSplit == false);
    CHECK(rec.forcedAction == false);
}

// The writer fills the flags from the hand, not from a guess: the headless engine produces both
// the flagged and the unflagged record.
TEST_CASE("Record:split: the writer fills the flags from the hand, not from a guess", "[D3d][Record][Writer]")
{
    // (i) The split-ace forced stand. Deal order is player card, dealer up-card, player card,
    // dealer hole card, then the draws: A,A vs a 6, so the pair of aces splits and the first
    // split hand receives a 6 -- soft 17, and a split ace takes exactly one card.
    {
        Game game(true);
        test_support::start_round(game, {test_support::make_card(1, Suit::Spades), test_support::make_card(6, Suit::Hearts),
                                        test_support::make_card(1, Suit::Hearts), test_support::make_card(10, Suit::Clubs),
                                        test_support::make_card(6, Suit::Diamonds), test_support::make_card(9, Suit::Spades),
                                        test_support::make_card(4, Suit::Clubs), test_support::make_card(8, Suit::Hearts)});

        CHECK(game.testPlayer(0).hands.size() == 1u);
        CHECK(game.split()); // the split play itself: logStrategyDeviation('P') at :1902 fires BEFORE setSplit at :1926
        CHECK(game.testPlayer(0).hands.size() == 2u);

        test_support::tickFrame(game); // RoundEngine gives each split hand its one permitted card
        CHECK(game.testHand(0, 0).size() == 2u);
        CHECK(game.testHand(0, 0).getValue() == 17);

        // The chart says D for soft 17 vs 6 (SOFT A6 row, dealer 6), and the engine refuses both
        // alternatives: double is refused for a split ace (src/Game.cpp:1823), hit is refused once
        // the one permitted card is in (src/Game.cpp:1768). So standing is not a choice.
        game.stand();

        const PlayerStats& stats = game.testPlayer(0).getStats();
        REQUIRE(!stats.recentDeviations.empty());
        const DeviationRecord& rec = stats.recentDeviations.back();
        CHECK(rec.actionTaken == 'S');
        CHECK(rec.correctAction == 'D');
        CHECK(rec.playerValue == 17);
        CHECK(rec.dealerUpValue == 6);
        CHECK(rec.wasSoft == true);
        CHECK(rec.isSplit == true);
        CHECK(rec.forcedAction == true);

        nlohmann::json j;
        nlohmann::to_json(j, rec);
        printEvidence("the record the writer produced for the split-ace forced stand", j);
        CHECK(j.at("isSplit").get<bool>() == true);
        CHECK(j.at("forcedAction").get<bool>() == true);
    }

    // (ii) The ordinary case: hard 16 (10+6) vs a 10, hit where the book says something else.
    // Nothing is forced and nothing was split, so both flags stay false.
    {
        Game game(true);
        test_support::start_round(game, {test_support::make_card(10, Suit::Spades), test_support::make_card(10, Suit::Hearts),
                                        test_support::make_card(6, Suit::Diamonds), test_support::make_card(7, Suit::Clubs),
                                        test_support::make_card(2, Suit::Spades), test_support::make_card(9, Suit::Hearts)});
        game.hit();

        const PlayerStats& stats = game.testPlayer(0).getStats();
        REQUIRE(!stats.recentDeviations.empty());
        const DeviationRecord& rec = stats.recentDeviations.back();
        CHECK(rec.actionTaken == 'H');
        // The book's letter is asserted, not assumed. The manifest names S for hard 16 vs 10, and the
        // HARD table does say S (src/BasicStrategy.cpp:29) -- but Game::logStrategyDeviation calls the
        // LEGACY getRecommendedAction overload (src/BasicStrategy.cpp:91), which delegates with GameRules{}
        // defaults, and the default rules enable late surrender, whose table offers R for 16 vs 10
        // (src/BasicStrategy.cpp:135). So the engine's own record names R. setGameRulesForTest cannot
        // change that call site -- the legacy overload ignores the live ruleset -- and the two flags
        // this item ships do not depend on which action the book names.
        CHECK(rec.correctAction == 'R');
        CHECK(rec.playerValue == 16);
        CHECK(rec.dealerUpValue == 10);
        CHECK(rec.wasSoft == false);
        CHECK(rec.isSplit == false);
        CHECK(rec.forcedAction == false);

        nlohmann::json j;
        nlohmann::to_json(j, rec);
        printEvidence("the record the writer produced for an ordinary 16-vs-10 hit", j);
        CHECK(j.at("isSplit").get<bool>() == false);
        CHECK(j.at("forcedAction").get<bool>() == false);
    }
}
