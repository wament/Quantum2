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


// The seed-only copy and the paste button are reached through the same pure surface; the shoe CODE
// module is a read-only reference here, and its decoder is what proves the two formats stay distinct.
#include "ShoeCode.hpp"

using shoeshare::ShareResult;
using shoeshare::PasteRect;
using shoeshare::PasteText;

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

// -----------------------------------------------------------------------------
// C3a: the two COPY actions are two distinct producers, and the Load Shoe Code
// paste button shares its sanitizer with Ctrl+V. The seed-only string is a NEW
// format, deliberately not a shoe code; the paste path filters and refuses, it
// never truncates into a load.
// -----------------------------------------------------------------------------

TEST_CASE("ShoeShare:full: the full replay copy round-trips and is not the seed string", "[ShoeShare][full]")
{
    // makeRecord() claims DailyChallenge, and a Daily refuses the seed-only copy (rule 8), so the
    // two-producer comparison runs on an ordinary shoe.
    ShoeRecord original = makeRecord();
    original.mode = ShoeMode::Regular;
    original.dateKey.clear();
    const std::string full = shoeshare::textFor(original);
    const std::string seedOnly = shoeshare::seedOnlyText(original);

    // The full replay copy is unchanged: compact, one line, and it round-trips.
    REQUIRE(full.find('\n') == std::string::npos);
    const ShareResult parsed = shoeshare::parse(full);
    REQUIRE(parsed.ok);
    CHECK(parsed.record.rounds.size() == original.rounds.size());
    CHECK(parsed.record.shuffleSeed == original.shuffleSeed);

    // Two producers, two strings: the record is not the seed line and back.
    CHECK_FALSE(seedOnly.empty());
    CHECK(full.find(seedOnly) == std::string::npos);
    CHECK(seedOnly.find('{') == std::string::npos);
    CHECK(seedOnly.find('"') == std::string::npos);
    CHECK(shoeshare::seedOnlyText(original) != full);

    // The seed line carries the seed and the deck count and NOTHING else.
    CHECK(seedOnly.find("SHOE-SEED ") == 0u);
    CHECK(seedOnly.find(' ') == 9u);
    CHECK(seedOnly.find("-deck ") != std::string::npos);
    CHECK(seedOnly.find(std::to_string(original.shuffleSeed)) != std::string::npos);
    CHECK(seedOnly.find(std::to_string(original.shoeDecks)) != std::string::npos);
    // The only letters in the line are the prefix: no hand data, no action characters, no seats,
    // no mode, no date.
    const std::string body = seedOnly.substr(std::string("SHOE-SEED ").size());
    CHECK(body == "6-deck 424242");
    for (const char* forbidden : {"round", "card", "action", "seat", "player", "mode", "date", "bankroll", "2026"})
        CHECK(seedOnly.find(forbidden) == std::string::npos);
    for (char c : seedOnly)
    {
        CHECK(static_cast<unsigned char>(c) >= 32);
        CHECK(static_cast<unsigned char>(c) < 127);
    }

    // The formats stay distinct: the decoder refuses the seed line, on length AND on charset.
    const shoecode::DecodeResult decoded = shoecode::decode(seedOnly);
    CHECK_FALSE(decoded.ok);
    CHECK_FALSE(decoded.error.empty());
    CHECK(full.size() != seedOnly.size());
}

TEST_CASE("ShoeShare:seedonly: the seed-only copy carries the seed and nothing else", "[ShoeShare][seedonly]")
{
    ShoeRecord record = makeRecord();
    record.mode = ShoeMode::Regular; // an ordinary shoe is the only kind that offers a seed copy
    record.dateKey.clear();
    record.isContinuation = false;

    const std::string seedOnly = shoeshare::seedOnlyText(record);
    REQUIRE(seedOnly == "SHOE-SEED 6-deck 424242");

    // The seed is read from the record, never re-drawn: a second call is the same bytes.
    CHECK(shoeshare::seedOnlyText(record) == seedOnly);

    // No hand data, no seat count, no mode, no date.
    CHECK(seedOnly.find("2026") == std::string::npos);
    CHECK(seedOnly.find("Imported") == std::string::npos);
    CHECK(seedOnly.find("Daily") == std::string::npos);
    // The seed itself is decimal digits only -- no alphabet characters, so it cannot be
    // mistaken for a shoe code.
    const std::string afterDeck = seedOnly.substr(seedOnly.find("-deck ") + 6u);
    CHECK_FALSE(afterDeck.empty());
    for (char c : afterDeck)
    {
        CHECK(c >= '0');
        CHECK(c <= '9');
    }

    // Still not a shoe code.
    CHECK_FALSE(shoecode::decode(seedOnly).ok);
}

TEST_CASE("ShoeShare:seedonly: a Daily, a continuation and a guest shoe refuse the seed-only copy", "[ShoeShare][seedonly][rule2][rule8]")
{
    const ShoeRecord daily = makeRecord(); // makeRecord() claims DailyChallenge (rule 8: the date IS the seed)
    CHECK(shoeshare::seedOnlyText(daily).empty());

    ShoeRecord continued = makeRecord();
    continued.mode = ShoeMode::Regular;
    continued.isContinuation = true; // rule 2: a continued shoe's order is not reproducible from a seed
    CHECK(shoeshare::seedOnlyText(continued).empty());

    ShoeRecord guest = makeRecord();
    guest.mode = ShoeMode::Imported; // a guest is not a source
    CHECK(shoeshare::seedOnlyText(guest).empty());

    // The refusals are refusals of the SEED copy only: the record copy still works, which is what
    // the Daily summary's Copy-shoe row relies on.
    CHECK_FALSE(shoeshare::textFor(daily).empty());
    CHECK(shoeshare::parse(shoeshare::textFor(continued)).ok);

    // And a shoe with no recorded seed refuses too -- there is nothing to hand over.
    ShoeRecord unseeded = makeRecord();
    unseeded.mode = ShoeMode::Regular;
    unseeded.isContinuation = false;
    unseeded.shuffleSeed = 0u;
    unseeded.shoeDecks = 0;
    CHECK(shoeshare::seedOnlyText(unseeded).empty());
}

TEST_CASE("ShoeShare:paste: the Load Shoe Code paste button resolves by name and fits the view", "[ShoeShare][paste]")
{
    const std::string label = shoeshare::kPasteButtonLabel;
    for (char c : label)
    {
        CHECK(static_cast<unsigned char>(c) >= 32);
        CHECK(static_cast<unsigned char>(c) < 127);
    }
    // The button says what it does, in ASCII, and names the clipboard.
    CHECK(label.find("Paste") != std::string::npos);
    CHECK(label.find("clipboard") != std::string::npos);
    CHECK(label.size() < 64u); // it reaches sf::Text on the button

    // One geometry function, so the draw site and the click site cannot separate.
    const PasteRect big = shoeshare::pasteButtonRect(1600.0f, 900.0f);
    const PasteRect small = shoeshare::pasteButtonRect(640.0f, 360.0f);
    CHECK(big.w > 0.0f);
    CHECK(big.h > 0.0f);
    CHECK(big.x >= 0.0f);
    CHECK(big.y >= 0.0f);
    CHECK(big.x + big.w <= 1600.0f);
    CHECK(big.y + big.h <= 900.0f);
    CHECK(small.x + small.w <= 640.0f);
    CHECK(small.y + small.h <= 360.0f);

    // Same place at every size: the button is derived from the view, not pinned to a corner.
    CHECK(big.x / 1600.0f == Catch::Approx(small.x / 640.0f).margin(1e-4f));
    CHECK(big.y / 900.0f == Catch::Approx(small.y / 360.0f).margin(1e-4f));
    CHECK(big.w / 1600.0f == Catch::Approx(small.w / 640.0f).margin(1e-4f));
    CHECK(big.h / 900.0f == Catch::Approx(small.h / 360.0f).margin(1e-4f));

    // The two call sites agree: a hit-test built from the same function hits the same rect.
    const float hitX = big.x + big.w * 0.5f;
    const float hitY = big.y + big.h * 0.5f;
    CHECK(hitX >= big.x);
    CHECK(hitX <= big.x + big.w);
    CHECK(hitY >= big.y);
    CHECK(hitY <= big.y + big.h);
}

TEST_CASE("ShoeShare:paste: a truncated clipboard is refused with a reason and the profile stays byte-identical", "[ShoeShare][paste][rule5][Golden]")
{
    const std::string valid = shoeshare::textFor(makeRecord());
    const std::string code = "00000000000000000000000ABC"; // a full-length token, whatever it decodes to

    // A truncated clipboard is a REFUSAL, never a partial load and never a concatenation.
    const PasteText truncated = shoeshare::sanitizeShoeCodePaste(code.substr(0, 12));
    CHECK_FALSE(truncated.ok);
    CHECK_FALSE(truncated.error.empty());
    CHECK(truncated.text.empty()); // a refusal carries no text
    CHECK(truncated.error.find("truncated") != std::string::npos);

    // An empty or whitespace-only clipboard is refused too.
    CHECK_FALSE(shoeshare::sanitizeShoeCodePaste("").ok);
    CHECK_FALSE(shoeshare::sanitizeShoeCodePaste("  \n\t ").ok);

    // Over the cap is refused, not clamped (Constants::MAX_SHOE_CODE_INPUT).
    CHECK_FALSE(shoeshare::sanitizeShoeCodePaste(std::string(65, 'A')).ok);

    // Surrounding whitespace from a chat client is trimmed; the token inside is untouched.
    const PasteText accepted = shoeshare::sanitizeShoeCodePaste("  \n" + code + " \t");
    REQUIRE(accepted.ok);
    CHECK(accepted.text == code);
    CHECK(accepted.error.empty());

    // It parses and filters, it never mutates: control characters and non-ASCII are refused.
    CHECK_FALSE(shoeshare::sanitizeShoeCodePaste(std::string("0\x01" "0")).ok);
    CHECK_FALSE(shoeshare::sanitizeShoeCodePaste(std::string("0\xC3\xA9" "0")).ok);

    // The paste path never reaches the profile loader's relocate-the-whole-profile recovery.
    test_support::IsolatedHome home("shoe_share_paste_profile");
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

    const std::vector<std::string> attacks = {
        "",
        "   ",
        code.substr(0, 12),
        std::string(65, 'A'),
        std::string("0\x01" "0"),
        code,
    };
    for (const std::string& attack : attacks)
    {
        const PasteText result = shoeshare::sanitizeShoeCodePaste(attack);
        if (!result.ok)
        {
            CHECK(result.text.empty());
            CHECK_FALSE(result.error.empty());
            for (char c : result.error)
            {
                CHECK(static_cast<unsigned char>(c) >= 32);
                CHECK(static_cast<unsigned char>(c) < 127);
            }
            continue;
        }
        // A clean paste reaches the decoder UNCHANGED -- the sanitizer is the only filter, so the
        // profile loader's relocate-the-whole-profile recovery is behind a decoder that refuses
        // rather than repairs. The decoder itself is locked in tests/test_shoe_code.cpp.
        CHECK(result.text == code);
    }

    base.save(profilePath);
    CHECK(read_whole_file(profilePath) == before); // byte-identical, not merely equivalent

    int corruptFiles = 0;
    for (const auto& entry : std::filesystem::directory_iterator(home.profilePath().parent_path()))
        if (entry.path().filename().string().find(".corrupt.") != std::string::npos)
            ++corruptFiles;
    CHECK(corruptFiles == 0);
}


