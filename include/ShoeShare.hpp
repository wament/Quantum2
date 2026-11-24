// The SHARE side of a recorded shoe: put one shoe's record on the clipboard, and read one back.
// IDEAS.md #4, milestone 4a. The shoe CODE (include/ShoeCode.hpp) shares a shoe -- how to build it.
// This shares a RESULT -- what happened on it, which is what "my shoe next to my friend's" needs.
//
// WHY THE RECORD AND NOT A NEW FORMAT. A ShoeRecord already carries the action sequence AND the
// cards, and Replay::loadShoe() builds its steps from RoundRecord::dealerCards / HandOutcome::cards.
// So a shared record is directly replayable with no seed and no code. A hand-designed distilled
// payload would be a second thing to validate, version, and keep in step with the save schema.
// Measured on the real profile: a 54-round Daily shoe is 23,928 compact JSON bytes.
//
// THE PARSE IS GUARDED, AND THAT IS THE POINT. The nested readers in Serialization.hpp are strict --
// from_json(HandOutcome&) and from_json(Card&) use j.at() for EVERY field -- and the profile loader's
// recovery from a throw is "relocate the whole profile to a dated .corrupt.<ts>.json and start
// fresh". Handing clipboard text (input from ANOTHER MACHINE, typed by no one) to that path means one
// truncated paste costs the player their career. So parse() never calls get<ShoeRecord>() and never
// throws: it walks the JSON itself, refuses the first thing it cannot vouch for, and reports why in
// ASCII. Card ranges are checked here because from_json(Card&) does `static_cast<Suit>(...)` with no
// range check at all, and Graphics::makeCardSprite indexes the sheet by (value-1, suit) -- an
// unchecked suit draws from outside the sheet.
//
// A parsed record is stamped ShoeMode::Imported and its dateKey is cleared, on arrival, here.
// PlayerProfile::addShoeRecord() ROUTES ON record.mode, so a paste claiming DailyChallenge would
// land in dailyShoes and pollute the Daily's list and streak; Imported is the case that reaches no
// history list and feeds no stat. Clearing dateKey keeps it out of the Daily's date-pairing, which
// pairs a run to its shoe by dateKey.
//
// Pure: no window, no Game&, no filesystem, no clipboard. The clipboard is the caller's.
#pragma once

#include <cstddef>
#include <string>
#include <string_view>

#include "GameRecord.hpp"

namespace shoeshare
{
// Caps, all far above anything a real shoe produces (measured: 54 rounds, 65 hands, 23,928 bytes) and
// far below anything that would make a paste expensive to parse. A cap is a refusal, not a truncation:
// a half-read shoe drawn next to a real one reads as a bad comparison, not as a partial import.
constexpr std::size_t kMaxShareBytes = 1u << 20; // 1 MB; a real shoe is ~24 KB
constexpr std::size_t kMaxRounds = 400;          // a shoe is ~60-70 rounds
constexpr std::size_t kMaxHandsPerRound = 8;     // seats at a table
constexpr std::size_t kMaxCardsPerHand = 21;     // 21 is the hand total; a hand cannot exceed it
constexpr std::size_t kMaxActionsChars = 32;     // H/S/D/P/R per action taken
constexpr long long kMaxChips = 100000000LL;     // wager/payout magnitude, in chips

// The clipboard text for one shoe: compact JSON, one line, no indentation. Round-trips through
// parse(). Compact because it is pasted into chat clients and files, and indentation doubles it.
std::string textFor(const ShoeRecord& record);

// THE SECOND, SEPARATE PRODUCER: the seed-only copy. Not a flag on textFor -- two actions, two
// names, so the screen and the key cannot drift into one string that is half a record. A friend who
// is GIVEN the seed rebuilds the shoe themselves and plays their own result on it; a friend who is
// GIVEN the record replays what happened. The seed-only line carries the seed and the deck count
// (rule 1: Deck::create + shuffleWithSeed rebuilds a shoe only together with its deck count) and
// NOTHING else -- no rounds, no cards, no actions, no seat count, no mode, no dateKey. It refuses
// (returns "") a continuation shoe (rule 2: its order is a shuffle of a reduced set the seed cannot
// describe), a Daily (rule 8: the date IS the seed, so handing it out solves the day) and an
// Imported guest (a guest is not a source). The format is deliberately NOT a shoe code: it is
// decimal, prefixed and spaced, so shoecode::decode refuses it on length and on charset -- the two
// formats stay distinct and a seed line can never be mistaken for a loadable token.
//   Format: "SHOE-SEED <decks>-deck <decimal seed>" -- one ASCII line, e.g. "SHOE-SEED 6-deck 424242".
std::string seedOnlyText(const ShoeRecord& record);

struct ShareResult
{
    bool ok = false;
    ShoeRecord record{};
    std::string error; // ASCII, safe for sf::Text; the reason it was refused, empty when ok
};

// Clipboard text -> a shoe record that is safe to hand to Replay. Never throws, never touches a
// profile, never reads a file. On success `record.mode == ShoeMode::Imported` and
// `record.dateKey` is empty, whatever the paste claimed.
ShareResult parse(std::string_view text);

// The charset HandOutcome::actions carries. `actions` is a VECTOR of tokens, one pushed per
// decision: Game.cpp pushes exactly "H", "S", "D", "P", "R" (insurance lives in its own fields, not
// in the action list).
bool isActionChar(char c);

// --- The paste surface of the Load Shoe Code screen (C3a) -------------------------------------
// Pure, so the tests can reach it: the button's label and its geometry come from here, which is
// what keeps the draw site and the click site from separating -- the same reason hoveredHistoryRow
// and drawHistoryList share one row function.

// The button's label. ASCII (U13: SFML decodes std::string as ANSI).
inline constexpr const char* kPasteButtonLabel = "Paste from clipboard";

// The button's box, derived from the view size so the two call sites agree at any window size.
struct PasteRect
{
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
};

// The one geometry function the draw site and the hit-test site both call.
PasteRect pasteButtonRect(float viewW, float viewH);

// A clipboard read, filtered and refused-with-a-reason. Printable ASCII only, surrounding
// whitespace trimmed; an empty clipboard and anything over Constants::MAX_SHOE_CODE_INPUT are
// REFUSALS, never truncations -- a half-read code must never reach a load, and a refusal carries
// no text so a truncated paste cannot concatenate with a stale partial code.
struct PasteText
{
    std::string text;
    bool ok = false;
    std::string error; // ASCII, safe for sf::Text; the reason it was refused, empty when ok
};

PasteText sanitizeShoeCodePaste(std::string_view clipboard);

} // namespace shoeshare
