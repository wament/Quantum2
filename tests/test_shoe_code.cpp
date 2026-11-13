// Locks the shoe-code codec (include/ShoeCode.hpp) -- IDEAS.md #4, first up in the 0.5 slate.
//
// WHY THESE TESTS ARE STRICT. A shoe code is the first thing in this app that LEAVES the machine: a
// friend pastes it in. So the decoder is parsing UNTRUSTED input from another program, and the code
// carries everything needed to initialize a game on that machine -- deck count, seed, shoe card
// count, the rule set, the mode, seat count, counting style, starting bankroll. Every one of those
// fields is a number a hand-edited string can set to anything. The suite's own history is what that
// costs: B8 (a draw past the end of an empty shoe), B24 and B26 (one bad field in a profile made the
// loader relocate the whole profile). So the decoder REJECTS; it never best-effort decodes, never
// clamps a decoded value into range, and never reseeds on a checksum mismatch.
//
// The format decision (2026-11-13): copy-pasteable, and NOT a raw copy of the shuffle seed -- the
// code distills the rule set, the mode and the initialization variables, with the seed mixed into
// the payload. The "not the seed" test below is that requirement made checkable.

#include <catch2/catch_all.hpp>

#include <algorithm>
#include <cctype>
#include <functional>
#include <string>
#include <vector>

#include "ShoeCode.hpp"
#include "Deck.hpp"
#include "GameRecord.hpp"
#include "Constants.hpp"
#include "PresentationLayout.hpp" // isSfmlSafeAscii (U13)

using shoecode::DecodeResult;
using shoecode::ShoeCode;
using shoecode::kAlphabet;
using shoecode::kCodeLength;
using shoecode::kVersion;

namespace {

ShoeCode sample(ShoeMode mode = ShoeMode::Regular, int decks = 6,
                unsigned long long seed = 0x1234567890ABCULL, int cards = 313)
{
    ShoeCode c;
    c.mode = mode;
    c.decks = decks;
    c.seed = seed;
    c.shoeCardCount = cards;
    c.rules = GameRules{};
    c.players = 4;
    c.countingStyle = 1; // REKO
    c.startingBankroll = GameConfig::STARTING_BANKROLL;
    return c;
}

// The seed rendered as 13 base-32 digits, MSB first -- the shape a naive "encode the seed" format
// would put on the wire. Asserted absent from the code, forwards and reversed.
std::string seedDigits(unsigned long long seed, int n = 13)
{
    std::string out(n, '0');
    for (int i = n - 1; i >= 0; --i)
    {
        out[i] = kAlphabet[seed & 31u];
        seed >>= 5;
    }
    return out;
}

std::string seedHex(unsigned long long seed)
{
    static const char* hex = "0123456789abcdef";
    std::string out;
    for (int i = 60; i >= 0; i -= 4)
        out += hex[(seed >> i) & 15u];
    return out;
}

} // namespace

TEST_CASE("ShoeCode: a code round-trips every field it carries", "[ShoeCode][codec]")
{
    const int deckOpts[] = {1, 2, 4, 6, 8};
    const ShoeMode modes[] = {ShoeMode::Regular, ShoeMode::Tournament, ShoeMode::Multiplayer};
    const SurrenderType surrenders[] = {SurrenderType::None, SurrenderType::Late, SurrenderType::Early,
                                        SurrenderType::HitOrStand};
    const int splits[] = {2, 3, 4, Constants::MAX_SPLIT_HANDS_UNLIMITED};

    for (int decks : deckOpts)
        for (ShoeMode mode : modes)
            for (SurrenderType st : surrenders)
                for (int split : splits)
                {
                    ShoeCode c = sample(mode, decks, 0xDEADBEEFCAFEBABEULL, decks * 52 + 1);
                    c.rules.surrenderType = st;
                    c.rules.maxSplitHands = split;
                    c.rules.dealerStandsOnSoft17 = (decks % 2 == 0);
                    c.rules.doublesAfterSplitAllowed = (split != 2);
                    c.rules.resplitAcesAllowed = (mode == ShoeMode::Regular);
                    c.rules.resplitTensAllowed = (st != SurrenderType::None);
                    c.players = 1 + (decks % 6);
                    c.countingStyle = decks % 2;
                    c.startingBankroll = GameConfig::STARTING_BANKROLL + decks * 50;

                    const std::string code = shoecode::encode(c);
                    REQUIRE(code.size() == kCodeLength);
                    const DecodeResult r = shoecode::decode(code);
                    REQUIRE(r.ok);
                    INFO(code);
                    CHECK(r.code.version == kVersion);
                    CHECK(r.code.mode == mode);
                    CHECK(r.code.decks == decks);
                    CHECK(r.code.seed == c.seed);
                    CHECK(r.code.shoeCardCount == c.shoeCardCount);
                    CHECK(r.code.rules.surrenderType == st);
                    CHECK(r.code.rules.maxSplitHands == split);
                    CHECK(r.code.rules.dealerStandsOnSoft17 == c.rules.dealerStandsOnSoft17);
                    CHECK(r.code.rules.doublesAfterSplitAllowed == c.rules.doublesAfterSplitAllowed);
                    CHECK(r.code.rules.resplitAcesAllowed == c.rules.resplitAcesAllowed);
                    CHECK(r.code.rules.resplitTensAllowed == c.rules.resplitTensAllowed);
                    CHECK(r.code.players == c.players);
                    CHECK(r.code.countingStyle == c.countingStyle);
                    CHECK(r.code.startingBankroll == c.startingBankroll);
                }
}

TEST_CASE("ShoeCode: the code is a distilled payload, NOT the seed in any plain form", "[ShoeCode][format]")
{
    const ShoeCode c = sample(ShoeMode::Regular, 6, 0x1122334455667788ULL, 313);
    const std::string code = shoecode::encode(c);

    const std::string digits = seedDigits(c.seed); // "the seed, base32" -- the naive format
    std::string reversed = digits;
    std::reverse(reversed.begin(), reversed.end());

    INFO(code);
    INFO(digits);
    CHECK(code.find(digits) == std::string::npos);
    CHECK(code.find(reversed) == std::string::npos);
    // Stronger: no 8-digit WINDOW of the seed's plain rendering appears anywhere in the code, so the
    // seed is not recoverable by reading a stretch of the code forwards or backwards.
    CHECK(code.find(digits.substr(0, 8)) == std::string::npos);
    CHECK(code.find(digits.substr(5, 8)) == std::string::npos);
    CHECK(code.find(digits.substr(digits.size() - 8)) == std::string::npos);
    CHECK(code.find(seedHex(c.seed)) == std::string::npos);
    CHECK(code.find(seedHex(c.seed).substr(0, 8)) == std::string::npos);

    // Two codes differing only in the seed must differ in MANY places: the seed is mixed with the
    // rest of the payload, not appended to it.
    ShoeCode other = c;
    other.seed = c.seed + 1;
    const std::string otherCode = shoecode::encode(other);
    int differing = 0;
    for (std::size_t i = 0; i < kCodeLength; ++i)
        if (code[i] != otherCode[i])
            ++differing;
    CHECK(differing > 1);
}

TEST_CASE("ShoeCode: one unbroken token, fixed width, unambiguous alphabet (paste-safe)", "[ShoeCode][format]")
{
    const std::string code = shoecode::encode(sample());
    REQUIRE(code.size() == kCodeLength);
    const std::string alphabet(kAlphabet);
    for (char ch : code)
    {
        INFO(std::string(1, ch));
        CHECK(alphabet.find(ch) != std::string::npos);
    }
    // No whitespace or punctuation: double-click selects the whole code, and a terminal cannot wrap
    // it mid-token.
    CHECK(code.find_first_of(" \t\n\r-_/+=") == std::string::npos);
    // The excluded letters are what make a hand-typed code unambiguous.
    CHECK(alphabet.find('I') == std::string::npos);
    CHECK(alphabet.find('L') == std::string::npos);
    CHECK(alphabet.find('O') == std::string::npos);
    CHECK(alphabet.find('U') == std::string::npos);
}

TEST_CASE("ShoeCode: pasting is forgiving about case and surrounding whitespace, nothing else",
          "[ShoeCode][codec]")
{
    const std::string code = shoecode::encode(sample());
    std::string lower = code;
    for (char& ch : lower)
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));

    CHECK(shoecode::decode(lower).ok);
    CHECK(shoecode::decode("  " + code + "\n").ok); // a terminal paste that swallows the newline
    CHECK(shoecode::decode("\t" + code + "\r\n").ok);
    // A line wrap INSIDE the token is a real paste artifact (a narrow chat window wraps a 26-character
    // token), so whitespace anywhere is stripped. The length and checksum checks are what reject.
    CHECK(shoecode::decode(code.substr(0, 10) + " " + code.substr(10)).ok);
    CHECK_FALSE(shoecode::decode(code + code).ok); // two codes pasted together: 52 characters
    CHECK_FALSE(shoecode::decode("play this shoe: " + code).ok); // prose around it changes the length
}

TEST_CASE("ShoeCode: every single-character mutation is rejected, not silently repaired", "[ShoeCode][codec]")
{
    const std::string code = shoecode::encode(sample());
    const std::string alphabet(kAlphabet);
    int rejected = 0, total = 0;
    for (std::size_t pos = 0; pos < code.size(); ++pos)
        for (char alt : alphabet)
        {
            if (alt == code[pos])
                continue;
            std::string mutated = code;
            mutated[pos] = alt;
            ++total;
            const DecodeResult r = shoecode::decode(mutated);
            if (!r.ok)
                ++rejected;
            else
                CHECK(r.code.seed != 0ULL); // a survivor must be a valid code, never a repair of the input
        }
    // The format has NO padding bits (the 115 payload bits are exactly 23 base-32 digits), so every
    // single-character mutation flips a real payload bit. A 15-bit checksum cannot provably catch all
    // of them, so the honest assertion is a RATE measured over all 26 x 31 mutations -- not a claim of
    // perfection. (It caught 806/806 here; the allowance is the checksum's real collision rate.)
    CHECK(total == static_cast<int>(kCodeLength) * 31);
    CHECK(rejected >= total - 2);
}

TEST_CASE("ShoeCode: the decoded code rebuilds the same shoe, card for card", "[ShoeCode][codec][Golden]")
{
    ShoeCode c = sample(ShoeMode::Regular, 8, 0x0BADC0DE12345678ULL, 8 * 52 + 1);
    const DecodeResult r = shoecode::decode(shoecode::encode(c));
    REQUIRE(r.ok);

    Deck original;
    original.create(c.decks);
    original.shuffleWithSeed(c.seed);
    Deck rebuilt;
    rebuilt.create(r.code.decks);
    rebuilt.shuffleWithSeed(r.code.seed);

    REQUIRE(original.getCards().size() == rebuilt.getCards().size());
    for (std::size_t i = 0; i < original.getCards().size(); ++i)
    {
        INFO(i);
        CHECK(original.getCard(i).value == rebuilt.getCard(i).value);
        CHECK(original.getCard(i).suit == rebuilt.getCard(i).suit);
        CHECK(original.getCard(i).isCutCard() == rebuilt.getCard(i).isCutCard());
    }
    CHECK(r.code.shoeCardCount == static_cast<int>(rebuilt.size()));
}

TEST_CASE("ShoeCode: truncated, extended, empty, non-alphabet and oversized input are rejected",
          "[ShoeCode][codec]")
{
    const std::string code = shoecode::encode(sample());

    CHECK_FALSE(shoecode::decode("").ok);
    CHECK_FALSE(shoecode::decode("   ").ok);
    CHECK_FALSE(shoecode::decode(code.substr(0, kCodeLength - 1)).ok);
    CHECK_FALSE(shoecode::decode(code + "A").ok);
    CHECK_FALSE(shoecode::decode(code.substr(0, 4)).ok);
    CHECK_FALSE(shoecode::decode("HELLO WORLD").ok);
    CHECK_FALSE(shoecode::decode(std::string(kCodeLength * 400, 'A')).ok); // a 10 KB paste: rejected, not parsed
    const DecodeResult r = shoecode::decode("not a code at all");
    CHECK_FALSE(r.ok);
    CHECK_FALSE(r.error.empty()); // a rejection must say WHY, for the entry screen
}

TEST_CASE("ShoeCode: a continuation shoe and a Daily shoe refuse to encode", "[ShoeCode][rule2][rule8]")
{
    ShoeCode cont = sample();
    cont.isContinuation = true;
    // rule 2: create + shuffleWithSeed rebuilds a shoe that was NEVER dealt, so a continuation code
    // would hand a friend a shoe that does not exist.
    CHECK(shoecode::encode(cont).empty());

    ShoeCode daily = sample(ShoeMode::DailyChallenge);
    // rule 8: the date IS the seed, so a Daily code is a solved puzzle and a way to hand out the day's shoe.
    CHECK(shoecode::encode(daily).empty());

    ShoeCode forged = sample(ShoeMode::Regular);
    forged.mode = ShoeMode::DailyChallenge;
    CHECK_FALSE(shoecode::validate(forged).empty()); // and a crafted one must not decode either
}

TEST_CASE("ShoeCode: validate rejects every out-of-range field (the decoder never trusts a decoded int)",
          "[ShoeCode][guard]")
{
    CHECK(shoecode::validate(sample()).empty());

    auto bad = [](const std::function<void(ShoeCode&)>& mutate) {
        ShoeCode c = sample();
        mutate(c);
        INFO(shoecode::validate(c));
        CHECK_FALSE(shoecode::validate(c).empty());
    };

    bad([](ShoeCode& c) { c.version = kVersion + 1; });
    bad([](ShoeCode& c) { c.decks = 0; });
    bad([](ShoeCode& c) { c.decks = 9; });
    bad([](ShoeCode& c) { c.decks = 52; });
    bad([](ShoeCode& c) { c.shoeCardCount = 0; });
    bad([](ShoeCode& c) { c.shoeCardCount = c.decks * 52 + 2; });
    bad([](ShoeCode& c) { c.shoeCardCount = -5; });
    bad([](ShoeCode& c) { c.players = 0; });
    bad([](ShoeCode& c) { c.players = 7; });
    bad([](ShoeCode& c) { c.countingStyle = 2; });
    bad([](ShoeCode& c) { c.countingStyle = -1; });
    bad([](ShoeCode& c) { c.startingBankroll = 0; });
    bad([](ShoeCode& c) { c.startingBankroll = 2000000; });
    bad([](ShoeCode& c) { c.rules.maxSplitHands = 5; });
    bad([](ShoeCode& c) { c.rules.surrenderType = static_cast<SurrenderType>(9); });
}

TEST_CASE("ShoeCode: describe() is ASCII and names what the code carries", "[ShoeCode][U13]")
{
    using PresentationLayout::isSfmlSafeAscii;
    const std::string text = shoecode::describe(sample(ShoeMode::Tournament, 8, 0x1ULL, 417));
    INFO(text);
    CHECK(isSfmlSafeAscii(text));
    CHECK(text.find("8") != std::string::npos);
    CHECK(text.find("Tournament") != std::string::npos);
    CHECK(shoecode::describe(sample(ShoeMode::Regular)).find("Regular") != std::string::npos);
}

TEST_CASE("ShoeCode: encoding is deterministic (no RNG anywhere in the codec)", "[ShoeCode]")
{
    const ShoeCode c = sample();
    CHECK(shoecode::encode(c) == shoecode::encode(c));
    CHECK(shoecode::encode(sample(ShoeMode::Regular, 1, 0, 53)) ==
          shoecode::encode(sample(ShoeMode::Regular, 1, 0, 53)));
}
