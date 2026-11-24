#include "ShoeShare.hpp"

// Read-only reference: the seed-only line must never be a valid shoe code, and kCodeLength is
// what makes the two formats distinct. The shoe-code module is not changed this round.
#include "ShoeCode.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include <nlohmann/json.hpp>

#include "Card.hpp"
#include "Constants.hpp"
#include "Serialization.hpp" // to_json(ShoeRecord&) -- the SAME schema the profile is written with

namespace shoeshare
{

bool isActionChar(char c)
{
    return c == 'H' || c == 'S' || c == 'D' || c == 'P' || c == 'R';
}

std::string textFor(const ShoeRecord& record)
{
    const json j = record; // to_json(ShoeRecord&) in Serialization.hpp
    return j.dump();       // compact: no indentation, one line
}

// The seed-only copy: a SECOND producer, not a mode flag on textFor. Two names because they are
// two different acts -- handing over a result, and handing over a shoe to be rebuilt. It carries
// the seed and the deck count (rule 1) and nothing else: no rounds, no cards, no actions, no
// seat count, no mode, no dateKey. Refusals return "" so the caller can leave the clipboard
// untouched and say why: a continuation shoe (rule 2), a Daily (rule 8, the date IS the seed),
// an Imported guest (a guest is not a source), and a shoe with no recorded seed.
std::string seedOnlyText(const ShoeRecord& record)
{
    if (record.isContinuation)
        return std::string();
    if (record.mode == ShoeMode::DailyChallenge || record.mode == ShoeMode::Imported)
        return std::string();
    if (record.shuffleSeed == 0ULL)
        return std::string(); // no seed was recorded: there is nothing to hand over
    if (record.shoeDecks < 1 || record.shoeDecks > 12) // the same bound parse() accepts
        return std::string();

    return "SHOE-SEED " + std::to_string(record.shoeDecks) + "-deck " +
           std::to_string(record.shuffleSeed);
}

namespace
{
// Every reader below REFUSES rather than defaults. That is the opposite of the save path, which
// defaults on purpose (a hand-edited profile should not destroy itself over one field). Here the
// input came from another machine, and a record that half-parses would draw a half-shoe next to a
// real one -- which reads as a wrong comparison, the most expensive kind of wrong this app makes.

bool readInt(const json& o, const char* key, long long& out, long long lo, long long hi)
{
    const auto it = o.find(key);
    if (it == o.end() || !it->is_number_integer())
        return false;
    const long long v = it->get<long long>();
    if (v < lo || v > hi)
        return false;
    out = v;
    return true;
}

bool readBool(const json& o, const char* key, bool& out)
{
    const auto it = o.find(key);
    if (it == o.end() || !it->is_boolean())
        return false;
    out = it->get<bool>();
    return true;
}

bool readString(const json& o, const char* key, std::string& out, std::size_t maxLen)
{
    const auto it = o.find(key);
    if (it == o.end() || !it->is_string())
        return false;
    out = it->get<std::string>();
    return out.size() <= maxLen;
}

// A card the renderer can draw. from_json(Card&) does `static_cast<Suit>(j.at("suit").get<int>())`
// with NO range check, and Graphics::makeCardSprite indexes the sheet at
// ((value-1)*CARD_WIDTH, suit*CARD_HEIGHT) -- an unchecked suit samples OUTSIDE the sheet.
// Values are 2..14 (14 is Ace-high, and also Constants::CUT_CARD_VALUE, a 14 of a suit).
bool readCard(const json& c, Card& out)
{
    if (!c.is_object())
        return false;
    long long value = 0;
    long long suit = 0;
    if (!readInt(c, "value", value, 2, 14))
        return false;
    if (!readInt(c, "suit", suit, 0, 3))
        return false;
    out.value = static_cast<int>(value);
    out.suit = static_cast<Suit>(suit);
    return true;
}

bool readHand(const json& h, HandOutcome& out)
{
    if (!h.is_object())
        return false;

    const auto cards = h.find("cards");
    if (cards == h.end() || !cards->is_array() || cards->empty() || cards->size() > kMaxCardsPerHand)
        return false;
    for (const auto& cj : *cards)
    {
        Card card{};
        if (!readCard(cj, card))
            return false;
        out.cards.push_back(card);
    }

    // actions is a VECTOR of action tokens (Game.cpp pushes one per decision), not one string.
    const auto actionsIt = h.find("actions");
    if (actionsIt == h.end() || !actionsIt->is_array() || actionsIt->size() > kMaxActionsChars)
        return false;
    for (const auto& a : *actionsIt)
    {
        if (!a.is_string())
            return false;
        const std::string token = a.get<std::string>();
        if (token.empty() || token.size() > 8)
            return false;
        for (char c : token)
            if (!isActionChar(c))
                return false;
        out.actions.push_back(token);
    }

    long long wager = 0;
    long long payout = 0;
    if (!readInt(h, "wager", wager, 0, kMaxChips))
        return false;
    if (!readInt(h, "payout", payout, -kMaxChips, kMaxChips))
        return false;
    out.wager = static_cast<int>(wager);
    out.payout = static_cast<int>(payout);

    if (!readBool(h, "won", out.won))
        return false;
    if (!readBool(h, "surrendered", out.surrendered))
        return false;

    long long insuranceBet = 0;
    if (!readInt(h, "insuranceBet", insuranceBet, 0, kMaxChips))
        return false;
    out.insuranceBet = static_cast<int>(insuranceBet);
    if (!readBool(h, "insuranceTaken", out.insuranceTaken))
        return false;

    // Additive fields: the save schema reads these with defaults, so a record from an older build
    // imports with no seat label and no side bet, exactly as an old profile does.
    if (h.find("playerName") != h.end())
    {
        std::string label;
        if (!readString(h, "playerName", label, 32))
            return false;
        out.playerName = label;
    }
    long long sideKind = 0;
    if (h.find("sideBetKind") != h.end() && !readInt(h, "sideBetKind", sideKind, 0, 8))
        return false;
    out.sideBetKind = static_cast<SideBetKind>(sideKind);
    long long sideWager = 0;
    long long sidePayout = 0;
    if (h.find("sideBetWager") != h.end() && !readInt(h, "sideBetWager", sideWager, 0, kMaxChips))
        return false;
    if (h.find("sideBetPayout") != h.end() && !readInt(h, "sideBetPayout", sidePayout, -kMaxChips, kMaxChips))
        return false;
    out.sideBetWager = static_cast<int>(sideWager);
    out.sideBetPayout = static_cast<int>(sidePayout);
    return true;
}

bool readRound(const json& r, RoundRecord& out)
{
    if (!r.is_object())
        return false;

    const auto dealer = r.find("dealerCards");
    if (dealer == r.end() || !dealer->is_array() || dealer->size() > kMaxCardsPerHand)
        return false;
    for (const auto& cj : *dealer)
    {
        Card card{};
        if (!readCard(cj, card))
            return false;
        out.dealerCards.push_back(card);
    }

    const auto hands = r.find("playerHands");
    if (hands == r.end() || !hands->is_array() || hands->empty() || hands->size() > kMaxHandsPerRound)
        return false;
    for (const auto& hj : *hands)
    {
        HandOutcome hand{};
        if (!readHand(hj, hand))
            return false;
        out.playerHands.push_back(hand);
    }

    long long running = 0;
    long long remaining = 0;
    long long stamp = 0;
    if (!readInt(r, "runningCount", running, -2000, 2000))
        return false;
    if (!readInt(r, "cardsRemaining", remaining, 0, 12 * 52 + 1))
        return false;
    if (!readInt(r, "timestamp", stamp, 0, 4102444800LL)) // <= 2100-01-01
        return false;
    out.runningCount = static_cast<int>(running);
    out.cardsRemaining = static_cast<int>(remaining);
    out.timestamp = stamp;

    // trueCount is a float in the record. NaN/inf are rejected explicitly: the value reaches the
    // replay's count readout and every chart fed from it, and a NaN prints as garbage.
    const auto tc = r.find("trueCount");
    if (tc == r.end() || !tc->is_number())
        return false;
    const double trueCount = tc->get<double>();
    if (!std::isfinite(trueCount) || trueCount < -100.0 || trueCount > 100.0)
        return false;
    out.trueCount = static_cast<float>(trueCount);
    return true;
}

} // namespace

ShareResult parse(std::string_view text)
{
    ShareResult result{};

    if (text.find_first_not_of(" \t\r\n") == std::string_view::npos)
    {
        result.error = "Nothing to import.";
        return result;
    }
    if (text.size() > kMaxShareBytes)
    {
        result.error = "That is too large to be a shoe.";
        return result;
    }

    // Non-throwing parse. The throwing form is what the profile loader wraps in a relocation, and a
    // clipboard read is exactly the input that must never be able to trigger one.
    const json j = json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object())
    {
        result.error = "That is not a shoe record.";
        return result;
    }

    const auto rounds = j.find("rounds");
    if (rounds == j.end() || !rounds->is_array())
    {
        result.error = "That record has no rounds.";
        return result;
    }
    if (rounds->empty())
    {
        result.error = "That shoe has no rounds.";
        return result;
    }
    if (rounds->size() > kMaxRounds)
    {
        result.error = "That shoe has too many rounds.";
        return result;
    }

    ShoeRecord record{};
    for (const auto& rj : *rounds)
    {
        RoundRecord round{};
        if (!readRound(rj, round))
        {
            result.error = "That record is not a shoe I can read.";
            return result;
        }
        record.rounds.push_back(round);
    }

    // Identity fields, capped. The save schema DEFAULTS these, and so does this: a record from an
    // older build imports with the same defaults. None of them can make the replay draw a sprite
    // outside the sheet, which is what the caps protect.
    long long decks = Constants::NUM_DECKS;
    if (j.find("shoeDecks") != j.end() && !readInt(j, "shoeDecks", decks, 1, 12))
    {
        result.error = "That record has an impossible deck count.";
        return result;
    }
    record.shoeDecks = static_cast<int>(decks);

    long long seed = 0;
    if (j.find("shuffleSeed") != j.end() && !readInt(j, "shuffleSeed", seed, 0, 0x7FFFFFFFFFFFFFFFLL))
    {
        result.error = "That record has an impossible seed.";
        return result;
    }
    record.shuffleSeed = static_cast<unsigned long long>(seed);

    long long cardCount = 0;
    if (j.find("shoeCardCount") != j.end() && !readInt(j, "shoeCardCount", cardCount, 0, 12 * 52 + 1))
    {
        result.error = "That record has an impossible card count.";
        return result;
    }
    record.shoeCardCount = static_cast<int>(cardCount);

    bool flag = false;
    if (j.find("isContinuation") != j.end() && !readBool(j, "isContinuation", flag))
    {
        result.error = "That record is not a shoe I can read.";
        return result;
    }
    record.isContinuation = flag;

    flag = true; // a shoe with no "completed" key is the completed kind, as in the save schema
    if (j.find("completed") != j.end() && !readBool(j, "completed", flag))
    {
        result.error = "That record is not a shoe I can read.";
        return result;
    }
    record.completed = flag;

    long long bankroll = 0;
    if (j.find("bankrollAtShoeEnd") != j.end() && !readInt(j, "bankrollAtShoeEnd", bankroll, -kMaxChips, kMaxChips))
    {
        result.error = "That record has an impossible bankroll.";
        return result;
    }
    record.bankrollAtShoeEnd = static_cast<int>(bankroll);

    // THE STAMP. The paste's own "mode" is never read. PlayerProfile::addShoeRecord() ROUTES on
    // record.mode, so honouring it would let a paste claim DailyChallenge and land in dailyShoes,
    // polluting the Daily's list and streak. Imported is the case that reaches NO history list and
    // feeds NO stat. dateKey is cleared for the same reason: the Daily pairs a run to its shoe by
    // dateKey, and a guest must never be pairable with a real run.
    record.mode = ShoeMode::Imported;
    record.dateKey.clear();

    result.ok = true;
    result.record = std::move(record);
    return result;
}

// =============================================================================
// The paste surface of the Load Shoe Code screen. Pure: no window, no clipboard read
// here -- the caller owns sf::Clipboard. The label and the geometry live in this
// module so the draw site and the click site cannot separate, which is the same
// reason hoveredHistoryRow and drawHistoryList share one row function.
// =============================================================================

namespace
{
// The button is derived from the view, never pinned to a pixel: the entry screen is
// drawn in window pixels (its documented basis), so the caller passes window.getSize()
// and both sites get the same box. Fractions keep it inside the view at any size and
// below the hint line, clear of the prompt, the code and the status area.
constexpr float kButtonXFrac = 0.38f;
constexpr float kButtonYFrac = 0.78f;
constexpr float kButtonWFrac = 0.24f;
constexpr float kButtonHFrac = 0.05f;

bool isPrintableAscii(unsigned char c)
{
    return c >= 32 && c < 127;
}

bool isWhitespace(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f';
}
} // namespace

PasteRect pasteButtonRect(float viewW, float viewH)
{
    if (!(viewW > 0.0f) || !(viewH > 0.0f))
        return PasteRect{};

    PasteRect rect{};
    rect.w = kButtonWFrac * viewW;
    rect.h = kButtonHFrac * viewH;
    rect.x = kButtonXFrac * viewW;
    rect.y = kButtonYFrac * viewH;

    // A fraction can never put the box outside a positive view, but a degenerate
    // view could: clamp rather than let a negative width reach sf::RectangleShape.
    if (rect.x < 0.0f)
        rect.x = 0.0f;
    if (rect.y < 0.0f)
        rect.y = 0.0f;
    if (rect.x + rect.w > viewW)
        rect.w = viewW - rect.x;
    if (rect.y + rect.h > viewH)
        rect.h = viewH - rect.y;
    if (rect.w < 0.0f)
        rect.w = 0.0f;
    if (rect.h < 0.0f)
        rect.h = 0.0f;
    return rect;
}

PasteText sanitizeShoeCodePaste(std::string_view clipboard)
{
    PasteText result{};

    std::string_view trimmed = clipboard;
    while (!trimmed.empty() && isWhitespace(trimmed.front()))
        trimmed.remove_prefix(1);
    while (!trimmed.empty() && isWhitespace(trimmed.back()))
        trimmed.remove_suffix(1);

    if (trimmed.empty())
    {
        result.error = "Nothing to paste.";
        return result;
    }

    for (char c : trimmed)
        if (!isPrintableAscii(static_cast<unsigned char>(c)))
        {
            result.error = "The clipboard holds characters this app cannot show.";
            return result;
        }

    if (trimmed.size() > Constants::MAX_SHOE_CODE_INPUT)
    {
        result.error = "The clipboard is longer than a shoe code. Nothing was pasted.";
        return result;
    }

    // A shoe code is one fixed-width token, so anything shorter cannot be one -- and the
    // honest reason is that the clipboard was cut, which is the ordinary failure of a
    // chat client or a short selection. Refusing here is the whole point: a truncated
    // paste must never reach a load, and must never concatenate with what is already
    // in the buffer.
    if (trimmed.size() < shoecode::kCodeLength)
    {
        result.error = "The clipboard text is truncated: a shoe code is " +
                       std::to_string(shoecode::kCodeLength) + " characters.";
        return result;
    }

    result.ok = true;
    result.text = std::string(trimmed);
    return result;
}

} // namespace shoeshare
