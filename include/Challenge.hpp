// A challenge: a CONSTRAINT a seat plays under plus an all-or-nothing predicate over the shoe it
// produced. This is a pure module (rule 7): no SFML, no window, no `Game&`, no filesystem -- the
// table, the constraint overlay and the predicate are all assertable headless, which is the half
// that is testable; the screen is B6b's and is not here.
//
// A challenge is NOT an achievement. An achievement is something that happened to you while you
// played, and its shape is cumulative counters crossing a threshold; a challenge is a rule set you
// chose before the shoe and a predicate that is met or missed all at once, with no progress bar.
// A challenge whose only difficulty is "do it N times" is an achievement wearing a costume, so
// every def names which kind of hard it is: `Difficult` (a hard predicate under a constraint) or
// `Streak` (a run of met shoes that one bad shoe ends).
//
// The constraint is a `GameRules` VALUE plus a mask of which existing fields it overlays --
// `GameRules` is not widened (rule 2). The Daily already proves a seat can play a rule set that is
// not the career's; that is the precedent this rides on.
//
// A9 #7 is law here: a challenge is cosmetic-only for v1, so nothing in this module pays anything
// out and a definition carries no such field. A9 #9 is law here: exactly one challenge is armed at
// a time, so there is no picker and no multi-arm set.
#pragma once

// The table rules a challenge overlays. Read-only include: this module never edits GameRules.
#include "GameRules.hpp"
// Read-only include: the challenge predicate consumes the SAME HandEvent the achievements consume
// (one feed, two evaluators), and this module never edits Achievement.hpp either.
#include "Achievement.hpp"
// Read-only include: the boundary reads a booked shoe's facts off the record (the near-miss must
// survive resetPerShoe()), and this module never edits GameRecord.hpp either.
#include "GameRecord.hpp"

#include <cstdint>
#include <vector>

// ---------------------------------------------------------------------------
// Which kind of hard a challenge is. A grind ("do it 20 times") is not a kind.
// ---------------------------------------------------------------------------
enum class Kind
{
    Difficult = 0,       // a hard predicate under a constraint, inside one shoe
    Streak = 1,          // a run of met shoes; one missed shoe ends the whole attempt
};

// ---------------------------------------------------------------------------
// What the predicate is measured over. `StreakOfShoes` means the attempt spans shoes, so it must be
// settled at the shoe boundary rather than by scanning history later (the per-mode vectors are
// capped 30/20/20, so a scan would silently read a window).
// ---------------------------------------------------------------------------
enum class Scope
{
    OneShoe = 0,
    StreakOfShoes = 1,
};

// ---------------------------------------------------------------------------
// The constraint: a GameRules value plus one named bit per overlayable field. A bit says which
// field the constraint writes onto a COPY of the caller's rules; an unset bit leaves the player's
// own table rule alone. This is why the constraint is a value -- the seven fields a constraint may
// set already exist, and widening the struct would fork the rule model in two places.
// ---------------------------------------------------------------------------
struct Constraint
{
    GameRules rules;
    std::uint32_t applies = 0;

    enum FieldMask : std::uint32_t
    {
        kNumDecks = 1u << 0u,
        kDealerStandsOnSoft17 = 1u << 1u,
        kDoublesAfterSplit = 1u << 2u,
        kResplitAces = 1u << 3u,
        kResplitTens = 1u << 4u,
        kSurrenderType = 1u << 5u,
        kMaxSplitHands = 1u << 6u,
    };
};

// The requirement a predicate needs FROM the table, in the same bit space: a bit set here means the
// predicate can only be satisfied when the table offers that affordance. `completable()` compares a
// def's requirement against the fields its own constraint writes, which is what keeps a challenge
// from being un-completable by accident. The meaning of each bit is stated where the requirement is
// declared (see Challenge::requiredAffordance) so the validator and the table cannot drift.
using FieldMask = Constraint::FieldMask;

// ---------------------------------------------------------------------------
// One challenge definition. There is deliberately no such thing as a progress field here: a
// challenge is cosmetic-only for v1 and a live attempt is not a resource that accumulates.
// ---------------------------------------------------------------------------
struct ChallengeDef
{
    int id = 0;
    const char* name = "";
    const char* description = "";
    Constraint constraint;
    Scope scope = Scope::OneShoe;
    int target = 1;
    Kind kind = Kind::Difficult;
};

// ---------------------------------------------------------------------------
// What survives a save/reload mid-run. The met set rides on PlayerProfile::challengesMetIds; the
// per-challenge streak rides on PlayerProfile::challengeProgress. A streak is settled at booking, so
// it survives the 30/20/20 eviction of the shoe vectors it was computed from.
// ---------------------------------------------------------------------------
struct ChallengeProgress
{
    int id = 0;
    int current = 0;
    int best = 0;
};

// ---------------------------------------------------------------------------
// The per-shoe accumulators a predicate reads. This is the challenge's live attempt -- deliberately
// NOT a progress bar and deliberately not persisted: the only persisted challenge state is the met
// set and the current/best streak.
//
// Every field is opt-in and defaults to "did not happen", so a test may feed a partial HandEvent
// exactly as the achievement feed allows.
// ---------------------------------------------------------------------------
struct ShoeAttempt
{
    int hands = 0;                    // hands fed this shoe
    int handsWon = 0;                 // rounds on which a human hand won
    int blackjacks = 0;               // naturals dealt
    int splits = 0;                   // rounds on which a pair was split
    int busts = 0;                    // rounds on which a human hand busted
    int deviations = 0;               // rounds that departed from basic strategy
    int positiveCountStreak = 0;      // consecutive hands with a positive true count
    int bestPositiveCountStreak = 0;  // the shoe's peak run of those
    bool anyBust = false;             // at least one human hand busted
    bool anyDeviation = false;        // at least one round departed from basic strategy
    // --- appended by D4a for the special tier (ids 4-11). Appended, never inserted: the fields
    // above are the shipped feed and stay exactly as they were. Every one defaults to "did not
    // happen", so a test may still feed a partial HandEvent exactly as the achievement feed allows.
    // `feed` sets these from the HandEvent's OWN fields only -- it never reads a live counter,
    // never moves a streak and never resolves anything.
    int fullKellyRounds = 0;        // rounds whose wager was full Kelly (HandEvent::kellyFull)
    int naturalsAtNegativeCount = 0; // naturals dealt while the true count was negative
    int standsOnSixteenVsTen = 0;   // rounds that stood on a hard 16 against a dealer ten
    int surrenderOpportunities = 0; // rounds the chart names a surrender on (16 vs 9/10/A)
    int doubledHardTenVsTen = 0;    // rounds that doubled a hard 10 against a dealer ten
};

// ---------------------------------------------------------------------------
// The shoe's outcome read FROM THE RECORD at booking time. This is deliberately a separate struct
// from the accumulators above: the near-miss readout is drawn after the shoe boundary, i.e. after
// resetPerShoe() has run, so the numbers it names must come from the record and can never be read
// off a live counter (the B26 shape).
// ---------------------------------------------------------------------------
struct RecordFacts
{
    int rounds = 0;              // rounds in the booked shoe
    int handsWon = 0;            // hands the human seat won (GameRecord's handsWonInShoe)
    int netProfit = 0;           // the shoe's summed RoundRecord::netProfit()
    int surrenderedHands = 0;    // hands the human seat surrendered
    int naturals = 0;            // naturals the human seat was dealt
    int busts = 0;               // rounds on which a human hand busted
    bool completed = true;       // the cut card was reached rather than the player quitting
    // --- appended by D4a for the special tier (ids 4-11). Appended, never inserted: the fields
    // above are the shipped record read and stay exactly as they were. Every one is filled by
    // Challenge::factsFromRecord from the BOOKED shoe only -- the boundary is the only place a
    // measure may be read from (the B26 shape), so a near-miss stays correct after resetPerShoe()
    // has run. `shoeDecks` is the shoe's own construction (GameRecord carries it); the bankroll
    // pair is the shoe's cumulative RoundRecord::netProfit() walk; the decision measures are read
    // off the record's own cards, dealer cards and action tokens -- never off a live counter.
    int shoeDecks = 0;               // the shoe's deck count (ShoeRecord::shoeDecks)
    int netProfitLow = 0;            // the shoe's deepest cumulative net (a negative number)
    int recovery = 0;                // net units climbed back off that deepest point
    int naturalsAtNegativeCount = 0; // naturals in rounds whose recorded true count was negative
    int standsOnSixteenVsTen = 0;    // human hands that ended on a hard 16 vs a dealer ten
    int surrenderOpportunities = 0;  // rounds whose first two cards name a chart surrender
    int doubledHardTenVsTen = 0;     // doubled hard-ten hands that beat a dealer ten
};

// ---------------------------------------------------------------------------
// The static table and the predicate. A handful of genuinely hard shoes, not a grind list.
// ---------------------------------------------------------------------------
class Challenge
{
  public:
    static const std::vector<ChallengeDef>& table();
    static const ChallengeDef* find(int id);

    // The (constraint, predicate) pair validator, called at construction and by arm(). A predicate
    // that needs an affordance the constraint turns off is not selectable.
    static bool completable(const ChallengeDef& def);

    // What a predicate needs FROM the table, as the FieldMask bits above. 0 means the predicate
    // asks nothing of the rules and is always completable.
    static FieldMask requiredAffordance(int id);

    // The same validator for a pair built by hand rather than read from the table -- the shape a
    // caller (or a test) uses to ask "may this predicate be played under these rules?".
    static bool completable(FieldMask requirement, const Constraint& constraint);

    // The predicate over the feed, the accumulators and the booked record. A measure the record can
    // state (hands won, naturals, a surrendered hand) is read from `facts` and NOT from the
    // accumulators, so a summary drawn after the boundary stays correct once resetPerShoe() has run.
    static bool predicate(int id, const ShoeAttempt& acc, const RecordFacts& facts, int target);

    // How far short of the target a MISS was, in the predicate's own unit. Computed from the same
    // arguments the predicate reads, so the margin a caller shows is the margin the predicate used.
    static int margin(int id, const ShoeAttempt& acc, const RecordFacts& facts, int target);

    // The facts a predicate reads, filled from a booked record. The record is the only source the
    // boundary is allowed to read a measure from, so this mapping lives beside the predicate rather
    // than being duplicated by every caller.
    static RecordFacts factsFromRecord(const ShoeRecord& shoe);

    // The unit a predicate's target is counted in, so a caller can label a `byHowMuch` honestly:
    // 0 = hands won, 1 = hands the human seat surrendered, 2 = naturals dealt,
    // 3 = rounds that departed from basic strategy.
    //
    // The special tier (ids 4-11) extends that unit space, appended in the same order the
    // predicates are declared: 4 = net units of recovery off the shoe's deepest loss,
    // 4 = net units of loss the shoe must reach and climb back out of, 5 = rounds that departed
    // from the chart's own full-Kelly wager, 6 = naturals dealt at a negative true count,
    // 7 = stand-on-16-vs-dealer-ten rounds, 8 = chart-named surrender opportunities,
    // 9 = decks short of the shoe the feat names, 10 = doubled hard-ten-vs-ten wins,
    // 11 = rounds on which a pair was split. A caller labels a `byHowMuch` with the def's OWN
    // unit, which is what makes the number honest rather than a guess.
    static int predicateUnit(int id);

    // The requirement a predicate reads FROM THE RECORD rather than from the feed, in that same
    // unit space. A measure the record can state is read from RecordFacts -- the same reason
    // `byHowMuch` is record-derived.
    static int recordRequirement(int id);
    // Feed one settled hand into the accumulators ONLY: it updates the shoe's live attempt, never a
    // streak, and never resolves anything, which is what keeps the streak break in one place.
    static void feed(ShoeAttempt& acc, const AchievementManager::HandEvent& event, int handsWonThisRound);

    // The shoe's live attempt, cleared for the next shoe. Mirrors AchievementManager::resetPerShoe().
    static void resetPerShoe(ShoeAttempt& acc);
};