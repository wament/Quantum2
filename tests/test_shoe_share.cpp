// Locks the SHARE side of a recorded shoe (include/ShoeShare.hpp) -- IDEAS.md #4, milestone 4a.
//
// WHAT THIS IS FOR. A shoe CODE shares how to BUILD a shoe. A shared ShoeRecord shares what
// HAPPENED on one, which is what "my shoe next to my friend's" needs -- the record carries the
// action sequence AND the cards, so Replay can render it with no seed and no code.
//
// THE HAZARD THESE TESTS EXIST FOR. The clipboard is input from ANOTHER MACHINE. The save path's
// nested readers are strict -- from_json(HandOutcome&) and from_json(Card&) use j.at() for every
// field -- and PlayerProfile::load()'s recovery from a throw is "relocate the whole profile to a
// dated .corrupt.<ts>.json and start fresh". A paste that reaches that path costs the player their
// career over one truncated field. parse() therefore never calls get<ShoeRecord>() and never
// throws: the truncated-paste and hostile-field cases below are the proof, and the byte-identical
// profile test is the same shape as the one that closes B24/B26.
//
// THE STAMP IS THE OTHER HALF. PlayerProfile::addShoeRecord() ROUTES ON record.mode, so a paste
// claiming DailyChallenge would land in dailyShoes and pollute the Daily's list and streak. parse()
// never reads the paste's mode: it stamps Imported (the case that reaches no list and feeds no
// stat) and clears dateKey, because the Daily pairs a run to its shoe by dateKey.

#include <catch2/catch_all.hpp>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "ShoeShare.hpp"
#include "Card.hpp"
#include "Constants.hpp"
#include "GameRecord.hpp"
#include "PlayerProfile.hpp"
#include "Serialization.hpp"
#include "test_support.hpp"

using shoeshare::ShareResult;

namespace {

std::string read_whole_file(const std::filesystem::path& p)
{
    std::ifstream in(p, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// A small but real shoe: two rounds, a hit, a split, a blackjack-shaped payout.
ShoeRecord makeRecord()
{
    ShoeRecord record{};
    record.shoeDecks = 6;
    record.shuffleSeed = 424242ULL;
    record.shoeCardCount = 313;
    record.completed = true;
    record.bankrollAtShoeEnd = 5250;
    record.mode = ShoeMode::DailyChallenge; // the sender's mode; a share must not carry it through
    record.dateKey = "2026-11-13";

    RoundRecord first{};
    first.dealerCards = {Card{10, Suit::Spades}, Card{7, Suit::Hearts}};
    HandOutcome stand{};
    stand.cards = {Card{9, Suit::Clubs}, Card{8, Suit::Diamonds}};
    stand.actions = {"S"};
    stand.wager = 100;
    stand.payout = 200;
    stand.won = true;
    first.playerHands.push_back(stand);
    first.runningCount = 3;
    first.trueCount = 0.5f;
    first.cardsRemaining = 309;
    first.timestamp = 1763000000;
    record.rounds.push_back(first);

    RoundRecord second{};
    second.dealerCards = {Card{6, Suit::Clubs}, Card{10, Suit::Clubs}, Card{4, Suit::Spades}};
    HandOutcome hit{};
    hit.cards = {Card{5, Suit::Hearts}, Card{9, Suit::Hearts}, Card{3, Suit::Spades}};
    hit.actions = {"H"};
    hit.wager = 50;
    hit.payout = 0;
    hit.won = false;
    HandOutcome bust{};
    bust.cards = {Card{10, Suit::Diamonds}, Card{14, Suit::Clubs}, Card{2, Suit::Hearts}};
    bust.actions = {"H"};
    bust.wager = 50;
    bust.payout = 0;
    bust.won = false;
    second.playerHands.push_back(hit);
    second.playerHands.push_back(bust);
    second.runningCount = -1;
    second.trueCount = -0.2f;
    second.cardsRemaining = 303;
    second.timestamp = 1763000100;
    record.rounds.push_back(second);

    return record;
}

} // namespace

TEST_CASE("ShoeShare: a record round-trips through the clipboard text", "[ShoeShare]")
{
    const ShoeRecord original = makeRecord();
    const std::string text = shoeshare::textFor(original);

    // Compact: one line, no indentation. It is pasted into chat clients and files.
    REQUIRE(text.find('\n') == std::string::npos);

    const ShareResult parsed = shoeshare::parse(text);
    REQUIRE(parsed.ok);
    const ShoeRecord& got = parsed.record;

    CHECK(got.rounds.size() == original.rounds.size());
    CHECK(got.rounds[0].dealerCards.size() == 2);
    CHECK(got.rounds[0].playerHands[0].actions.size() == 1);
    CHECK(got.rounds[0].playerHands[0].actions[0] == std::string("S"));
    CHECK(got.rounds[0].playerHands[0].payout == 200);
    CHECK(got.rounds[0].playerHands[0].cards[0].value == 9);
    CHECK(got.rounds[0].playerHands[0].cards[0].suit == Suit::Clubs);
    CHECK(got.rounds[1].playerHands.size() == 2);
    CHECK(got.rounds[1].playerHands[1].cards.size() == 3);
    CHECK(got.rounds[1].trueCount == Catch::Approx(-0.2f).margin(1e-5f));
    CHECK(got.rounds[1].timestamp == 1763000100);
    CHECK(got.shoeDecks == 6);
    CHECK(got.shuffleSeed == 424242ULL);
    CHECK(got.shoeCardCount == 313);
    CHECK(got.completed);
    CHECK(got.bankrollAtShoeEnd == 5250);

    // The net is what a comparison screen reads, so the round-trip has to preserve it exactly.
    CHECK(got.rounds[0].netProfit() == original.rounds[0].netProfit());
    CHECK(got.rounds[1].netProfit() == original.rounds[1].netProfit());
}

TEST_CASE("ShoeShare: the paste's mode and dateKey are overwritten on arrival", "[ShoeShare][rule5]")
{
    // makeRecord() claims DailyChallenge and carries a dateKey. addShoeRecord() routes ON mode, so
    // honouring either would let a friend's paste land in dailyShoes and pollute the streak.
    const ShareResult parsed = shoeshare::parse(shoeshare::textFor(makeRecord()));
    REQUIRE(parsed.ok);

    CHECK(parsed.record.mode == ShoeMode::Imported);
    CHECK(parsed.record.dateKey.empty());

    // And the router agrees: an Imported record reaches no list and feeds no stat.
    PlayerProfile profile;
    profile.addShoeRecord(parsed.record);
    CHECK(profile.getLongHistory().empty());
    CHECK(profile.getDailyShoes().empty());
    CHECK(profile.getTournamentShoes().empty());
}

TEST_CASE("ShoeShare: a truncated paste is refused, and nothing throws", "[ShoeShare][hazard]")
{
    // THE case the guard exists for. A clipboard read cut off mid-record is the ordinary failure of
    // the real path (chat clients truncate, selections get short), and in the save path a truncated
    // record is exactly what makes from_json throw -- and a throw there relocates the whole profile.
    const std::string full = shoeshare::textFor(makeRecord());
    REQUIRE(full.size() > 200);

    const std::size_t cuts[] = {std::size_t{1}, full.size() / 4, full.size() / 2, full.size() - 1};
    for (std::size_t keep : cuts)
    {
        const std::string cut = full.substr(0, keep);
        REQUIRE_NOTHROW(shoeshare::parse(cut));
        const ShareResult r = shoeshare::parse(cut);
        CHECK_FALSE(r.ok);
        CHECK_FALSE(r.error.empty()); // a refusal the player can read, not a silent no-op
    }
}

TEST_CASE("ShoeShare: hostile and malformed input is refused, never thrown", "[ShoeShare][hazard]")
{
    const auto refused = [](const std::string& text) {
        REQUIRE_NOTHROW(shoeshare::parse(text));
        const ShareResult r = shoeshare::parse(text);
        CHECK_FALSE(r.ok);
        CHECK_FALSE(r.error.empty());
        for (char c : r.error)
            CHECK(static_cast<unsigned char>(c) < 128); // reaches sf::Text; ASCII only (U13)
    };

    const std::string hand =
        R"({"cards":[{"value":2,"suit":0}],"actions":["S"],"wager":1,"payout":0,"won":true,"surrendered":false,"insuranceBet":0,"insuranceTaken":false})";
    const auto roundWith = [&](const std::string& dealer, const std::string& hands,
                               const std::string& tc = "0") {
        return R"({"dealerCards":)" + dealer + R"(,"playerHands":)" + hands +
               R"(,"runningCount":0,"trueCount":)" + tc +
               R"(,"cardsRemaining":1,"timestamp":0})";
    };
    const auto shoe = [&](const std::string& round) { return R"({"rounds":[)" + round + "]}"; };

    refused("");
    refused("   \n\t  ");
    refused("hello, this is my shoe");
    refused("[]");
    refused("{}");
    refused(R"({"rounds":[]})");
    refused(R"({"rounds":{}})");
    refused(R"({"rounds":[{}]})"); // a round with no cards and no hands
    refused(shoe(shoeshare::textFor(makeRecord()))); // "rounds" full of whole shoes

    // Out-of-range card fields. from_json(Card&) casts the suit with NO range check, and
    // Graphics::makeCardSprite indexes the sheet by (value-1, suit) -- these are the values that
    // would make the replay sample OUTSIDE the sheet.
    refused(shoe(roundWith(R"([{"value":15,"suit":0}])", "[" + hand + "]")));
    refused(shoe(roundWith(R"([{"value":2,"suit":4}])", "[" + hand + "]")));
    refused(shoe(roundWith(R"([{"value":2,"suit":-1}])", "[" + hand + "]")));
    refused(shoe(roundWith("[]", R"([{"cards":["Qc"],"actions":["S"],"wager":1,"payout":0,"won":true,"surrendered":false,"insuranceBet":0,"insuranceTaken":false}])")));
    // An action character the app never writes (Game.cpp pushes only H/S/D/P/R).
    refused(shoe(roundWith("[]", R"([{"cards":[{"value":2,"suit":0}],"actions":["Z"],"wager":1,"payout":0,"won":true,"surrendered":false,"insuranceBet":0,"insuranceTaken":false}])")));
    // A wager that would make every chart on screen unreadable.
    refused(shoe(roundWith("[]", R"([{"cards":[{"value":2,"suit":0}],"actions":["S"],"wager":999999999999,"payout":0,"won":true,"surrendered":false,"insuranceBet":0,"insuranceTaken":false}])")));
    // trueCount as null / a string: a NaN reaching sf::Text prints as garbage.
    refused(shoe(roundWith("[]", "[" + hand + "]", "null")));
    refused(shoe(roundWith("[]", "[" + hand + "]", R"("hot")")));
    // An impossible deck count.
    refused(R"({"shoeDecks":0,"rounds":[)" + roundWith("[]", "[" + hand + "]") + "]}");

    // Too many rounds to be a shoe.
    std::string many = R"({"rounds":[)";
    for (std::size_t i = 0; i <= shoeshare::kMaxRounds; ++i)
        many += roundWith("[]", "[" + hand + "]");
    many += "]}";
    refused(many);

    // Not a shoe, and large.
    refused(std::string(shoeshare::kMaxShareBytes + 1, 'x'));
}

TEST_CASE("ShoeShare: a hostile paste leaves the saved profile byte-identical", "[ShoeShare][rule5][Golden]")
{
    // The B24/B26 shape. The documented recovery for a throw inside the profile loader is "relocate
    // the profile to a dated .corrupt.<ts>.json and start fresh" -- so the proof that parse() cannot
    // reach that path is that the file on disk does not move, across a battery of the worst inputs,
    // and that no .corrupt. file is produced.
    test_support::IsolatedHome home("shoe_share_profile");
    const std::filesystem::path profilePath = home.profilePath();

    PlayerProfile base;
    ShoeRecord career;
    career.mode = ShoeMode::Regular;
    career.rounds.push_back(RoundRecord{});
    career.shuffleSeed = 1;
    career.shoeDecks = 6;
    career.shoeCardCount = 313;
    base.addShoeRecord(career);
    base.save(profilePath);
    REQUIRE(std::filesystem::exists(profilePath));
    const std::string before = read_whole_file(profilePath);
    REQUIRE_FALSE(before.empty());

    const std::string valid = shoeshare::textFor(makeRecord());
    const std::vector<std::string> attacks = {
        "",
        "not json at all",
        "{",
        valid.substr(0, valid.size() / 2),
        valid.substr(0, valid.size() - 1),
        R"({"rounds":[{"dealerCards":[{"value":999,"suit":99}]}]})",
        std::string(shoeshare::kMaxShareBytes + 1, 'x'),
        valid, // a VALID import must not touch it either
    };
    for (const std::string& attack : attacks)
    {
        REQUIRE_NOTHROW(shoeshare::parse(attack));
        const ShareResult r = shoeshare::parse(attack);
        if (r.ok)
        {
            // A successful share lands as a guest: the router drops it, on every list.
            PlayerProfile guest;
            guest.addShoeRecord(r.record);
            CHECK(guest.getLongHistory().empty());
            CHECK(guest.getDailyShoes().empty());
            CHECK(guest.getTournamentShoes().empty());
        }
    }

    base.save(profilePath);
    CHECK(read_whole_file(profilePath) == before); // byte-identical, not merely equivalent

    int corruptFiles = 0;
    for (const auto& entry : std::filesystem::directory_iterator(home.profilePath().parent_path()))
        if (entry.path().filename().string().find(".corrupt.") != std::string::npos)
            ++corruptFiles;
    CHECK(corruptFiles == 0); // the relocation never fired
}


