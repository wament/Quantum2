// A shoe code: the distilled, copy-pasteable description of ONE SHOE, designed to leave the machine.
//
// WHY THIS MODULE IS PURE AND WHY ITS VALIDATION IS PARANOID. A code is the first thing in this app
// that travels between machines: one player encodes a shoe they played, a friend pastes the code in
// and plays the same shoe. That makes the decoder a parser for UNTRUSTED input from another program,
// and it makes the shoe's identity a support promise -- `Deck::shuffleWithSeed` is program-defined
// (rule 3), so the same seed must keep producing the same order on every machine and every version.
// The shuffle is therefore FROZEN: changing `shuffleShoe` invalidates every code in the wild, so it
// is a version bump with a stated migration, never a silent edit.
//
// The code is NOT a seed dump (decided 2026-11-13). It carries the shoe identity (deck count, seed,
// shoe card count) plus everything needed to initialize the same game elsewhere: the rule set, the
// mode the shoe was played in, the seat count, the counting style and the starting bankroll. The seed
// is mixed into that payload -- fixed field order, a fixed digit permutation, a checksum -- so the
// code is not the seed in hex and the seed is not a contiguous run of characters inside it.
//
// Refusals, and what they protect:
//   * a CONTINUATION shoe refuses to encode (rule 2: create + shuffleWithSeed rebuilds a shoe that
//     was NEVER dealt, so a continuation code would hand a friend a shoe that does not exist);
//   * a DAILY shoe refuses to encode (rule 8: the date IS the seed, so a Daily code is a solved
//     puzzle and a way to hand out the day's shoe);
//   * the decoder REJECTS -- never best-effort decodes, never clamps a decoded number into range,
//     never reseeds on a checksum mismatch. B8, B24 and B26 are the precedent for what an
//     unvalidated field does to this app.
//
// What an import must never do lives with the caller, not here: an imported shoe runs as a
// NON-CAREER session (`Game::persistsProgress()`, rule 5, with the byte-identical-profile test) and
// is never bookable as a Daily attempt. The code's mode field says how the shoe was PLAYED; it does
// not decide where the import LANDS.
//
// No SFML, no Game&, no filesystem: the codec is fully headless-testable (tests/test_shoe_code.cpp).
#pragma once

#include <string>
#include <string_view>

#include "Constants.hpp"
#include "GameRecord.hpp" // ShoeMode
#include "GameRules.hpp"

namespace shoecode
{
// Format version, carried in the code. A decoder rejects any version it does not know; it never
// guesses. Bump this only with a stated migration -- codes are already in friends' hands.
inline constexpr int kVersion = 1;

// Crockford-style base 32: no I, L, O or U, so a code a human reads off a screenshot cannot collide.
inline constexpr const char* kAlphabet = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";

// 23 payload digits + 3 checksum digits. Fixed width, one unbroken token: double-click selects it,
// and a terminal cannot wrap it mid-token.
inline constexpr std::size_t kCodeLength = 26;

// Field ranges. The decoder enforces these on every decoded value; a value outside them is a
// REJECTION, never a clamp.
inline constexpr int kMaxDecks = 8;
inline constexpr int kMaxPlayers = 6;            // Game::setPlayerCount clamps to [1, 6]
inline constexpr int kBankrollUnit = 50;         // the bankroll travels in $50 units
inline constexpr int kMinBankroll = 100;
inline constexpr int kMaxBankroll = 1000000;

struct ShoeCode
{
    int version = kVersion;
    ShoeMode mode = ShoeMode::Regular;      // how the shoe was PLAYED (never where an import lands)
    int decks = Constants::NUM_DECKS;
    unsigned long long seed = 0;            // Deck::shuffleSeed(); mixed into the payload, never raw
    int shoeCardCount = 0;                  // Deck::size() at creation, cut card included
    GameRules rules{};
    int players = GameConfig::DEFAULT_PLAYER_COUNT;
    int countingStyle = 1;                  // BasicStrategy::CountingStyle: 0 = HI_LO, 1 = REKO
    int startingBankroll = GameConfig::STARTING_BANKROLL;
    bool isContinuation = false;            // true => encode refuses (rule 2)
};

struct DecodeResult
{
    bool ok = false;
    ShoeCode code{};
    std::string error; // human-readable, ASCII, safe for sf::Text; empty when ok
};

// "" when every field is inside the app's own ranges; otherwise the reason. Exposed so the guard is
// testable directly -- a checksum-protected wire format cannot be fed an out-of-range field by hand.
std::string validate(const ShoeCode& code);

// The code, or "" when the code refuses (continuation shoe, Daily shoe, or an invalid field).
std::string encode(const ShoeCode& code);

// Decodes `text`, tolerating only what a paste produces: surrounding whitespace and lowercase.
// Everything else is a rejection with a reason.
DecodeResult decode(std::string_view text);

// One ASCII line naming what the code carries, for the entry screen: mode, decks, cards, rules,
// seats, counting style, starting bankroll.
std::string describe(const ShoeCode& code);

const char* modeName(ShoeMode mode);
} // namespace shoecode
