// The import side of shoe codes: turn a pasted code into the session it describes. See
// include/ShoeCode.hpp for the format and why the decoder rejects rather than repairs.
//
// THE TWO INVARIANTS THIS MODULE OWNS
//   1. A GUEST SHOE, NOT A CAREER. An imported shoe runs as a non-persisting session and its record
//      is tagged ShoeMode::Imported, which PlayerProfile::addShoeRecord() routes to NOTHING. That is
//      structural -- a switch case, not a convention a test polices -- and tests/test_shoe_import.cpp
//      proves the saved profile stays BYTE-IDENTICAL across an import (rule 5; B24/B26 are what a bad
//      write does to this app). The importer's own bankroll, seats and rules are never touched: the
//      setup carries the SENDER's values, and the caller applies them to the live session only.
//   2. EXACTNESS OR NOTHING. A code is imported only if the shoe it describes is reproducible: a
//      continuation shoe (rule 2) and a Daily shoe (rule 8) never encode, so they can never import,
//      and a code whose mode is Imported is rejected -- a guest shoe is not a source, so a chain of
//      re-imports cannot launder a shoe's provenance.
//
// Pure: no window, no Game&, no filesystem. The Game wiring (startImportedShoe) is thin because all
// the decisions are made here, where they are headless-testable.
#pragma once

#include <string>
#include <string_view>

#include "Deck.hpp"
#include "GameRecord.hpp" // ShoeMode, ShoeRecord
#include "GameRules.hpp"
#include "ShoeCode.hpp"

namespace shoeimport
{
// Everything the live session needs in order to play the sender's shoe. Plain data, so the mapping is
// testable without a Game, and the wiring in Game has nothing left to decide.
struct Setup
{
    std::string code;                 // the canonical code, for the screen that shows what was loaded
    int decks = 0;
    unsigned long long seed = 0;
    int shoeCardCount = 0;            // == decks*52 + 1: a fresh full shoe, cut card included
    GameRules rules{};                // the SENDER's rules -- the importer's custom rules are not used
    int players = 1;
    int countingStyle = 1;            // BasicStrategy::CountingStyle
    int startingBankroll = 0;         // the session's stack; the importer's career bankroll is untouched
    ShoeMode recordMode = ShoeMode::Imported; // routed to nothing by addShoeRecord()
    bool persistsProgress = false;    // Game::setPersistsProgress(false): the guest session cannot write
};

struct ImportResult
{
    bool ok = false;
    Setup setup{};
    std::string error; // ASCII, safe for sf::Text; the reason a code was refused, empty when ok
};

// Decode + map + guard. `text` is exactly what the entry screen collected (paste, typing, both).
ImportResult prepare(std::string_view text);

// The code for the shoe the player is standing in. `shoeCardCount` is the shoe's ORIGINAL card
// count (Deck::size() shrinks as cards are dealt, and a code describes the SHOE, not the state: a
// friend who loads it plays the same order from the start). Refuses (returns "") a CONTINUATION shoe
// (rule 2), a DAILY shoe (rule 8) and an Imported shoe -- a guest shoe is not a source.
std::string codeFor(const Deck& deck, int shoeCardCount, ShoeMode mode, const GameRules& rules,
                    int players, int countingStyle, int startingBankroll, bool isContinuation);
} // namespace shoeimport
