// a self-contained, headless-safe achievement engine. The manager owns a fixed set of
// achievements (career-long and per-shoe conditions) plus the progress counters that feed them, exposes which ones just
// unlocked so Game can surface a popup, and serialises its unlocked set as plain ints in the player profile (additive:
// legacy profiles without the field load with nothing unlocked). All of this is pure logic: no SFML anywhere
// over the Graphics-only test binary. Presentation of the list/notification lives in GameRenderer/HUDState; Game wires the
// checks into real play (after each settled hand and at every shoe boundary) via recordHand()/onNewShoe().
#pragma once

#include <string>
#include <vector>
#include <map>
#include <algorithm>

// A single achievement: its identity, human-readable title/description and whether it is currently unlocked. Value type.
struct Achievement
{
    enum class Id : int
    {
        FirstDeal = 0,          // First Steps - play your first hand
        Natural21 = 1,          // First Steps - get your first blackjack
        SplitSuccess = 2,       // First Steps - split a pair and win both hands
        CountersEdge = 3,       // Card Counting - maintain a positive true count for 10 consecutive hands (shoe)
        BigBet = 4,             // Card Counting - place a bet of 10% or more of your bankroll
        KellyMaster = 5,        // Card Counting - use full Kelly (fraction == 1.0) for an entire shoe (shoe)
        ComebackKing = 6,       // Performance - win $500 after being down $500 in a shoe (shoe)
        PerfectShoe = 7,        // Performance - finish a shoe ahead without busting (shoe)
        SplitMaster = 8,        // Performance - split 5 pairs in a single shoe (shoe)
        BlackJackStreak = 9,    // Performance - get 3 blackjacks in one shoe (shoe)
        TextbookPlayer = 10,    // Strategy - play 50 consecutive hands perfectly per basic strategy (career)
        DeviationFree = 11,     // Strategy - complete a full shoe with zero strategy deviations (shoe)
        FirstWin = 12,          // Career - win your first hand
        TwoInARow = 13,         // Career - win two hands in a row
        FirstSplit = 14,        // Career - split a pair for the first time
        FirstDouble = 15,       // Career - double a hand for the first time
        NoFreeMoney = 16,       // Shoe - finish a shoe without surrendering a single hand
        EightDeckDebut = 17,    // Shoe - play a shoe built from eight decks
        PatiencePays = 18       // Career - stand on a hard 16 against a dealer ten and win
    };

    Id id = Id::FirstDeal;
    const char* name = "";
    const char* description = "";
    bool unlocked = false;

    // Stable integer encoding used for persistence. The scoped enum carries an explicit int base
    // directly and the profile stores no enum-name dependency (mirrors preferredSpeed / preferredCountingStyle).
    static int toInt(Id id) { return static_cast<int>(id); }
    static Id fromInt(int v) { return static_cast<Id>(v); }
};

class AchievementManager
{
  public:
    // A single completed hand, fed by Game after it settles. Only seat-0 (human) data is meaningful; the game aggregates
    // the human seat's outcome(s) into one event per round before calling recordHand(). Fields are opt-in: every field
    // defaults to "not applicable" so tests and the game only pass what they actually know.
    struct HandEvent
    {
        bool isBlackjack = false;     // the human hand was a natural 21
        bool followedStrategy = true; // matched basic strategy advice (no deviation logged for this round)
        bool busted = false;          // at least one of the human's hands bust this round
        bool splitHand = false;       // the human split a pair this round
        bool wonAny = false;          // at least one of the human's hands won
        int  bet = 0;                 // the human's total wager for the round
        float bankrollAfter = 0.0f;   // human bankroll immediately after the round
        bool kellyFull = false;       // the human's bet this round was full Kelly (fraction == 1.0)
        bool positiveTrueCount = false;  // true count > 0 for this hand (Counter's Edge needs a run of these)
        // --- appended by D4b for the simple feats (ids 12..18). Appended, never inserted: the fields
        // above are the shipped feed and stay exactly as they were. Every one defaults to "did not
        // happen", so a test may still feed a partial HandEvent exactly as the achievement feed allows.
        // The feeder derives these from the record's own cards/actions and the shoe's own construction
        // -- the same record-derived shape Challenge::factsFromRecord uses -- never off a live counter.
        bool doubled = false;             // the human doubled a hand this round (the record's "D" action token)
        bool surrendered = false;         // the human surrendered a hand this round (HandOutcome::surrendered)
        bool stoodSixteenVsTen = false;   // the human stood on a hard 16 vs a dealer ten (record cards + dealer up-card)
        int  shoeDecks = 0;               // the deck count the shoe in play was built from (0 = unknown)
    };

    AchievementManager();

    // Record one completed hand: updates career + per-shoe counters and returns the ids of any achievements that became
    // unlocked by this call. Pure logic; safe to call from tests with any HandEvent you like.
    std::vector<Achievement::Id> recordHand(const HandEvent& event);

    // End a shoe: resolve the conditions that only make sense once the shoe is finished (Deviation Free, Comeback King,
    // Perfect Shoe, Kelly Master) using this shoe's accumulated progress, then reset every per-shoe counter for the next
    // shoe. Returns newly-unlocked ids. A no-op-resolve when no hand was played in the finished shoe.
    std::vector<Achievement::Id> onNewShoe();

    // --- Read-only accessors (mirror the *ForTest() convention) ---
    const std::vector<Achievement>& all() const { return definitions_; }
    bool isUnlocked(Achievement::Id id) const;
    size_t unlockedCount() const
    {
        return static_cast<size_t>(std::count_if(unlocked_.begin(), unlocked_.end(),
            [](const auto& kv) { return kv.second; }));
    }
    int totalAchievements() const { return static_cast<int>(definitions_.size()); }

    // Career tallies the manager keeps (useful for the achievements list view and tests). Grouped behind the accessors below,
    // which read from CareerProgress_
    int careerHands() const { return career_.hands; }
    int careerBlackjacks() const { return career_.blackjacks; }
    int careerSplitWins() const { return career_.splitWins; }
    int perfectStreak() const { return career_.perfectStreak; }

    // Stamp the manager's currently-unlocked set into a profile field; load it back. Round-trips as plain ints
    // JSON stays additive: profiles saved before achievements existed simply contribute an empty list here.
    void persistUnlockedTo(std::vector<int>& outIds) const;
    void loadUnlockedFrom(const std::vector<int>& inIds);

  private:
    void unlock(Achievement::Id id, std::vector<Achievement::Id>& newlyUnlocked);

    // Static achievement table (name/description) merged with live unlocked flags into definitions_. Built once.
    std::vector<Achievement> definitions_;
    std::map<Achievement::Id, bool> unlocked_;

    // Career progress (accumulates across shoes; never reset by onNewShoe()). Grouped
    // one unit instead of being scattered (Phase 4 refactor).
    struct CareerProgress {
        int hands = 0;
        int blackjacks = 0;
        int splitWins = 0;
        int perfectStreak = 0;   // consecutive strategy-following hands, ever (spans shoes)
        // --- appended by D4b for the simple feats (ids 12..18). Appended, never inserted: the
        // counters above are the shipped career feed and stay exactly as they were. These are
        // career-long (never reset by onNewShoe()), which is why the win/split/double/patience
        // tallies live here rather than in ShoeProgress.
        int wins = 0;            // rounds on which at least one human hand won
        int winStreak = 0;       // consecutive winning rounds (a non-win resets it to 0)
        int splits = 0;          // rounds on which the human split a pair (win or loss: the feat is the attempt)
        int doubles = 0;         // rounds on which the human doubled a hand
        int patienceStands = 0;  // rounds that stood on a hard 16 vs a dealer ten AND won
    };

    CareerProgress career_;

    // Per-shoe progress counters/flags, reset in resetPerShoe() each shoe boundary. Grouped as one unit (Phase 4).
    struct ShoeProgress {
        int hands = 0;
        int blackjacks = 0;
        int splitWins = 0;
        int positiveCountStreak = 0;   // consecutive hands with true count > 0 this shoe
        bool anyDeviationThisShoe = false;
        bool kellyFullAllShoe = true;  // stays true only while every fed hand was full Kelly
        int kellyHands = 0;            // number of hands told full-kelly (so an empty shoe can't "win")
        bool anyBustThisShoe = false;
        // --- appended by D4b for the shoe-end feats (No Free Money, Eight-Deck Debut). Appended,
        // never inserted. Both are per-shoe, so both are reset in resetPerShoe() -- the standing
        // rule that no per-shoe counter may exist without a reset.
        int surrenders = 0;      // hands the human surrendered this shoe (No Free Money wants 0)
        int shoeDecks = 0;       // the deck count this shoe was built from (0 = unknown; first non-zero wins)
    };

    ShoeProgress shoe_;

    // Bankroll swing tracking for Comeback King. Deliberately kept across the shoe boundary (not inside ShoeProgress)
    // measure a worst-to-recovered dip that spans shoes; only the seed flag + start/low/high/last are carried over here.
    bool bankrollSeeded_ = false;
    float shoeBankrollStart_ = 0.0f;
    float shoeBankrollLow_ = 0.0f;
    float shoeBankrollHigh_ = 0.0f;
    float shoeLastBankroll_ = 0.0f;

    void resetPerShoe();
};
