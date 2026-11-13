// Implementation of the shoe-code codec. See include/ShoeCode.hpp for the rules this enforces and
// why (untrusted input, frozen shuffle, continuation/Daily refusals).
#include "ShoeCode.hpp"

#include <algorithm>
#include <cctype>
#include <vector>

namespace shoecode
{
namespace
{
// Bit layout, MSB-first, fixed forever (a layout change is a version bump):
//   version 4 | mode 3 | decks 4 | shoeCardCount 9 | rules 8 | players 3 | style 2 | bankroll 18 | seed 64
//   = 115 bits = exactly 23 base-32 digits (NO padding bits: a padding bit is a bit a mutation can
//   flip invisibly, and the mutation test below is what found that) -> reversed -> + 3 checksum digits.
constexpr int kPayloadBits = 115;
constexpr int kPayloadDigits = 23;
constexpr int kChecksumBits = 15; // 3 digits

void pushBits(std::vector<int>& bits, unsigned long long value, int n)
{
    for (int i = n - 1; i >= 0; --i)
        bits.push_back(static_cast<int>((value >> i) & 1ULL));
}

unsigned long long popBits(const std::vector<int>& bits, std::size_t& pos, int n)
{
    unsigned long long v = 0;
    for (int i = 0; i < n; ++i)
        v = (v << 1) | static_cast<unsigned long long>(bits[pos++]);
    return v;
}

// FNV-1a over the payload bits packed into bytes (the last byte zero-padded). Chosen because the app
// already uses FNV-1a for the Daily's date seed, so there is one hash in the tree, not two.
unsigned long long payloadHash(const std::vector<int>& bits)
{
    unsigned long long h = 14695981039346656037ULL;
    for (std::size_t i = 0; i < bits.size(); i += 8)
    {
        unsigned int byte = 0;
        for (int b = 0; b < 8; ++b)
            byte = (byte << 1) | static_cast<unsigned int>(i + b < bits.size() ? bits[i + b] : 0);
        h ^= byte;
        h *= 1099511628211ULL;
    }
    return h;
}

int rulesBits(const GameRules& r)
{
    int v = 0;
    if (r.dealerStandsOnSoft17) v |= 1 << 7;
    if (r.doublesAfterSplitAllowed) v |= 1 << 6;
    if (r.resplitAcesAllowed) v |= 1 << 5;
    if (r.resplitTensAllowed) v |= 1 << 4;
    v |= (static_cast<int>(r.surrenderType) & 3) << 2;
    const int msh = r.maxSplitHands;
    const int code = (msh == 2) ? 0 : (msh == 3) ? 1 : (msh == 4) ? 2 : 3; // 3 == unlimited
    return v | code;
}

GameRules rulesFromBits(int v)
{
    GameRules r{};
    r.dealerStandsOnSoft17 = (v >> 7) & 1;
    r.doublesAfterSplitAllowed = (v >> 6) & 1;
    r.resplitAcesAllowed = (v >> 5) & 1;
    r.resplitTensAllowed = (v >> 4) & 1;
    r.surrenderType = static_cast<SurrenderType>((v >> 2) & 3);
    const int code = v & 3;
    r.maxSplitHands = (code == 0) ? 2 : (code == 1) ? 3 : (code == 2) ? 4 : Constants::MAX_SPLIT_HANDS_UNLIMITED;
    return r;
}

std::vector<int> packBits(const ShoeCode& c)
{
    std::vector<int> bits;
    bits.reserve(kPayloadBits);
    pushBits(bits, static_cast<unsigned long long>(c.version), 4);
    pushBits(bits, static_cast<unsigned long long>(static_cast<int>(c.mode)), 3);
    pushBits(bits, static_cast<unsigned long long>(c.decks), 4);
    pushBits(bits, static_cast<unsigned long long>(c.shoeCardCount), 9);
    pushBits(bits, static_cast<unsigned long long>(rulesBits(c.rules)), 8);
    pushBits(bits, static_cast<unsigned long long>(c.players), 3);
    pushBits(bits, static_cast<unsigned long long>(c.countingStyle), 2);
    pushBits(bits, static_cast<unsigned long long>(c.startingBankroll / kBankrollUnit), 18);
    pushBits(bits, c.seed, 64);
    return bits;
}
} // namespace

const char* modeName(ShoeMode mode)
{
    switch (mode)
    {
    case ShoeMode::Regular: return "Regular";
    case ShoeMode::DailyChallenge: return "Daily Challenge";
    case ShoeMode::Tournament: return "Tournament";
    case ShoeMode::Multiplayer: return "Multiplayer";
    case ShoeMode::Imported: return "Imported";
    }
    return "Unknown";
}

std::string validate(const ShoeCode& c)
{
    if (c.version != kVersion)
        return "This shoe code uses a newer format (" + std::to_string(c.version) +
               "); update Blackjack2 to play it.";
    if (c.isContinuation)
        return "A continuation shoe cannot be shared: its exact order is not reproducible from a seed.";
    if (c.mode == ShoeMode::DailyChallenge)
        return "Daily shoes cannot be shared: the date is the seed, so a Daily code is a solved puzzle.";
    if (static_cast<int>(c.mode) < 0 || static_cast<int>(c.mode) > static_cast<int>(ShoeMode::Imported))
        return "Unknown game mode in the shoe code.";
    if (c.mode == ShoeMode::Imported)
        return "That code came from an imported shoe. A guest shoe is not a source: codes describe "
               "shoes that were played.";
    if (c.decks < 1 || c.decks > kMaxDecks)
        return "Deck count out of range in the shoe code.";
    if (c.shoeCardCount < 1 || c.shoeCardCount > c.decks * 52 + 1)
        return "Card count out of range for this shoe.";
    if (c.players < 1 || c.players > kMaxPlayers)
        return "Seat count out of range in the shoe code.";
    if (c.countingStyle < 0 || c.countingStyle > 1)
        return "Counting style out of range in the shoe code.";
    if (c.startingBankroll < kMinBankroll || c.startingBankroll > kMaxBankroll)
        return "Starting bankroll out of range in the shoe code.";
    if (c.startingBankroll % kBankrollUnit != 0)
        return "Starting bankroll is not expressible in this format.";
    const int msh = c.rules.maxSplitHands;
    if (!(msh == 2 || msh == 3 || msh == 4 || msh == Constants::MAX_SPLIT_HANDS_UNLIMITED))
        return "Split limit out of range in the shoe code.";
    const int st = static_cast<int>(c.rules.surrenderType);
    if (st < 0 || st > 3)
        return "Surrender rule out of range in the shoe code.";
    return {};
}

std::string encode(const ShoeCode& c)
{
    if (!validate(c).empty())
        return {};

    const std::vector<int> bits = packBits(c);
    const unsigned long long hash = payloadHash(bits);

    // Digits, MSB-first, zero-padded to a multiple of 5.
    std::string digits;
    digits.reserve(kCodeLength);
    for (int d = 0; d < kPayloadDigits; ++d)
    {
        int v = 0;
        for (int b = 0; b < 5; ++b)
        {
            const std::size_t i = static_cast<std::size_t>(d) * 5 + b;
            v = (v << 1) | (i < bits.size() ? bits[i] : 0);
        }
        digits += kAlphabet[v];
    }
    // The permutation: a multiplicative scramble (stride 7, coprime with 23). A plain REVERSAL is not
    // enough and the test caught why: the seed is 64 bits ending at the last payload bit, so it is
    // digit-aligned at the end of the stream, and reversing the payload left the whole seed readable
    // backwards at the front of the code. Scattering the digits is what makes the code a distilled
    // payload rather than a seed dump.
    std::string out;
    out.reserve(kCodeLength);
    for (int i = 0; i < kPayloadDigits; ++i)
        out += digits[(static_cast<long long>(i) * 7) % kPayloadDigits];

    const unsigned int checksum = static_cast<unsigned int>(hash & ((1u << kChecksumBits) - 1u));
    for (int b = kChecksumBits - 5; b >= 0; b -= 5)
        out += kAlphabet[(checksum >> b) & 31u];

    return out;
}

DecodeResult decode(std::string_view text)
{
    DecodeResult result;

    // Tolerate exactly what a paste produces: whitespace anywhere around the token, and lowercase.
    // Stripping whitespace EVERYWHERE (not just trimming) is what makes a code that was joined to
    // other text fail the length check below, rather than decoding as a "valid" 26 characters.
    std::string s;
    s.reserve(text.size());
    for (char ch : text)
    {
        if (std::isspace(static_cast<unsigned char>(ch)))
            continue;
        s += static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    if (s.size() != kCodeLength)
    {
        result.error = "That is not a shoe code: expected " + std::to_string(kCodeLength) +
                       " characters, got " + std::to_string(s.size()) + ".";
        return result;
    }

    const std::string alphabet(kAlphabet);
    std::vector<int> digitValues;
    digitValues.reserve(kCodeLength);
    for (char ch : s)
    {
        const std::size_t idx = alphabet.find(ch);
        if (idx == std::string::npos)
        {
            result.error = std::string("That is not a shoe code: '") + ch +
                           "' is not in the shoe-code alphabet (no I, L, O or U).";
            return result;
        }
        digitValues.push_back(static_cast<int>(idx));
    }

    // Undo the scramble (stride 7 mod 23), then rebuild the payload bits.
    std::vector<int> payload(kPayloadDigits);
    for (int i = 0; i < kPayloadDigits; ++i)
        payload[(i * 7) % kPayloadDigits] = digitValues[i];

    std::vector<int> bits;
    bits.reserve(static_cast<std::size_t>(kPayloadDigits) * 5);
    for (int d : payload)
        for (int b = 4; b >= 0; --b)
            bits.push_back((d >> b) & 1);
    bits.resize(kPayloadBits);

    unsigned int checksum = 0;
    for (std::size_t i = kPayloadDigits; i < kCodeLength; ++i)
        checksum = (checksum << 5) | static_cast<unsigned int>(digitValues[i]);
    const unsigned int expected = static_cast<unsigned int>(payloadHash(bits) & ((1u << kChecksumBits) - 1u));
    if (checksum != expected)
    {
        result.error = "That shoe code is corrupted (checksum mismatch). A mistyped character is never "
                       "repaired, and the shoe is never reseeded.";
        return result;
    }

    std::size_t pos = 0;
    ShoeCode c;
    c.version = static_cast<int>(popBits(bits, pos, 4));
    c.mode = static_cast<ShoeMode>(popBits(bits, pos, 3));
    c.decks = static_cast<int>(popBits(bits, pos, 4));
    c.shoeCardCount = static_cast<int>(popBits(bits, pos, 9));
    c.rules = rulesFromBits(static_cast<int>(popBits(bits, pos, 8)));
    c.players = static_cast<int>(popBits(bits, pos, 3));
    c.countingStyle = static_cast<int>(popBits(bits, pos, 2));
    c.startingBankroll = static_cast<int>(popBits(bits, pos, 18)) * kBankrollUnit;
    c.seed = popBits(bits, pos, 64);
    c.isContinuation = false;

    // The decoder never clamps a decoded value into range: an out-of-range field is a rejection.
    const std::string why = validate(c);
    if (!why.empty())
    {
        result.error = why;
        return result;
    }

    result.ok = true;
    result.code = c;
    return result;
}

std::string describe(const ShoeCode& c)
{
    std::string out = std::string("Shoe code v") + std::to_string(c.version) + " - " + modeName(c.mode) +
                      " - " + std::to_string(c.decks) + " decks, " + std::to_string(c.shoeCardCount) +
                      " cards - " + std::to_string(c.players) + " seats - " +
                      (c.countingStyle == 0 ? "Hi-Lo" : "Reko") + " - start " +
                      std::to_string(c.startingBankroll) + " - " +
                      (c.rules.dealerStandsOnSoft17 ? "dealer stands on soft 17" : "dealer hits soft 17") +
                      ", double after split " + (c.rules.doublesAfterSplitAllowed ? "on" : "off") +
                      ", resplit aces " + (c.rules.resplitAcesAllowed ? "on" : "off") + ", resplit tens " +
                      (c.rules.resplitTensAllowed ? "on" : "off") + ", surrender ";
    switch (c.rules.surrenderType)
    {
    case SurrenderType::None: out += "off"; break;
    case SurrenderType::Late: out += "late"; break;
    case SurrenderType::Early: out += "early"; break;
    case SurrenderType::HitOrStand: out += "hit or stand"; break;
    }
    out += ", split up to ";
    out += (c.rules.maxSplitHands == Constants::MAX_SPLIT_HANDS_UNLIMITED) ? "unlimited"
                                                                           : std::to_string(c.rules.maxSplitHands);
    return out;
}
} // namespace shoecode
