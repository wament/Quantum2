// Implementation of the import mapping. See include/ShoeImport.hpp for the two invariants.
#include "ShoeImport.hpp"

namespace shoeimport
{
ImportResult prepare(std::string_view text)
{
    ImportResult r;

    const shoecode::DecodeResult d = shoecode::decode(text);
    if (!d.ok)
    {
        r.error = d.error; // the codec's own reason, already worded for the entry screen
        return r;
    }

    // EXACTNESS. A code imports only if the shoe it describes can be rebuilt exactly.
    if (d.code.isContinuation)
    {
        r.error = "A continuation shoe cannot be imported: its order is a shuffle of a reduced deck "
                  "that no seed reproduces.";
        return r;
    }
    if (d.code.mode == ShoeMode::Imported)
    {
        r.error = "That code came from an imported shoe. A guest shoe is not a source -- codes come "
                  "from shoes that were played, not from shoes that were loaded.";
        return r;
    }
    if (d.code.shoeCardCount != d.code.decks * 52 + 1)
    {
        r.error = "That code describes a shoe that is not a fresh full shoe, so it cannot be rebuilt "
                  "card for card.";
        return r;
    }
    const std::string why = shoecode::validate(d.code);
    if (!why.empty())
    {
        r.error = why;
        return r;
    }

    // The mapping. Every value is the SENDER's: the importer's saved rules, seat count, counting
    // style and bankroll are not consulted, and the session this produces cannot write a profile.
    r.setup.code = shoecode::encode(d.code); // canonical: what the screen shows is what was decoded
    r.setup.decks = d.code.decks;
    r.setup.seed = d.code.seed;
    r.setup.shoeCardCount = d.code.shoeCardCount;
    r.setup.rules = d.code.rules;
    r.setup.players = d.code.players;
    r.setup.countingStyle = d.code.countingStyle;
    r.setup.startingBankroll = d.code.startingBankroll;
    r.setup.recordMode = ShoeMode::Imported;
    r.setup.persistsProgress = false;
    r.ok = true;
    return r;
}

std::string codeFor(const Deck& deck, int shoeCardCount, ShoeMode mode, const GameRules& rules, int players,
                    int countingStyle, int startingBankroll, bool isContinuation)
{
    shoecode::ShoeCode c;
    c.mode = mode;
    c.decks = deck.shoeDecks();
    c.seed = deck.shuffleSeed();
    // The shoe's ORIGINAL size, passed in: Deck::size() shrinks as cards are dealt, and a code
    // describes the SHOE, not the state -- a friend who loads it plays the same order from the start.
    c.shoeCardCount = shoeCardCount;
    c.rules = rules;
    c.players = players;
    c.countingStyle = countingStyle;
    c.startingBankroll = startingBankroll;
    c.isContinuation = isContinuation;
    return shoecode::encode(c); // encode() refuses continuation, Daily and Imported shoes
}
} // namespace shoeimport
