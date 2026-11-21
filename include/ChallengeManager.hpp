// The second evaluator, beside AchievementManager and deliberately not merged into it.
//
// The architecture is two evaluators over ONE feed: AchievementManager answers its twelve questions
// about ordinary play, and this class answers the challenge's question about a shoe played under a
// constraint. Both consume the same `AchievementManager::HandEvent`, so nothing new is plumbed into
// the round path and the achievements cannot regress because their code path is not this one.
//
// The shape mirrors AchievementManager on the three axes that matter: a table built in the
// constructor, per-shoe accumulators, and a boundary hook that resolves and then resets. What
// AchievementManager is NOT is a rule setter, so this class adds the one thing a challenge needs:
// `rulesForShoe()`, which hands the seat a rule set that is not the career's -- exactly as the
// Daily seat plays the Daily's fixed set.
//
// The one contract this class owns and nothing else may duplicate: a streak advances or breaks in
// exactly one place, `onShoeBooked()`, at the moment the shoe is booked. `recordHand()` updates
// accumulators only. A continuation shoe is not a new shoe and moves nothing.
#pragma once

#include "Challenge.hpp"
#include "GameRules.hpp"
#include "GameRecord.hpp"
#include "Achievement.hpp"

#include <vector>

// The verdict one booked shoe produced. `byHowMuch` is the margin of a MISS, measured from the
// shoe RECORD (net profit, hands won) rather than from a live accumulator, so the readout stays
// correct after resetPerShoe() has run -- the near-miss summary is drawn after the boundary.
struct ShoeVerdict
{
    enum class Outcome
    {
        Met = 0,      // the predicate held for this shoe
        Missed = 1,   // it did not; byHowMuch names how far short, in the predicate's own unit
        NotShoe = 2,  // the argument is not a new shoe (a continuation), so nothing moved
    };

    Outcome outcome = Outcome::NotShoe;
    int byHowMuch = 0;    // a Miss: how far short of the target. 0 for a Met / a NotShoe.
    int streakAfter = 0;  // the challenge's streak immediately after this boundary
};

class ChallengeManager
{
  public:
    ChallengeManager();

    // --- Arming (A9 #9: exactly one at a time) -------------------------------------
    // Arm refuses an id that is not in the table and refuses a def that fails
    // Challenge::completable() -- an un-completable (constraint, predicate) pair is not
    // selectable, so it can never be armed and never silently unwinnable mid-run. Arming a second
    // challenge replaces the armed one; there is no multi-arm set and no picker.
    bool arm(int id);
    void disarm();
    int active() const;   // the armed id, or -1 when nothing is armed

    // --- The constraint reaching the table (milestone 3) ---------------------------
    // Returns a COPY of the caller's rules with only the flagged constraint fields overlaid. The
    // argument is const& and is never mutated: the career's rule set stays exactly as it was.
    GameRules rulesForShoe(const GameRules& baseRules) const;

    // --- The feed (one HandEvent, two evaluators) ---------------------------------
    // Updates the per-shoe accumulators ONLY. It never touches a streak and never resolves
    // anything, which is what keeps the streak break in exactly one place.
    void recordHand(const AchievementManager::HandEvent& event);

    // The same feed as the achievements, plus what the record says about this round's wins. The
    // feeder owns the one place that knows both, so the count is passed in rather than re-derived.
    void recordHand(const AchievementManager::HandEvent& event, int handsWonThisRound);

    // --- The boundary (the ONLY place a streak moves) ------------------------------
    // Resolve the predicate for the booked shoe, then advance or break the streak, then reset the
    // per-shoe accumulators. The near-miss is computed from the record, never from the
    // accumulators, so the summary survives the reset that follows.
    ShoeVerdict onShoeBooked(const ShoeRecord& shoe);

    // --- Read-only accessors (the *ForTest() convention the suite already uses) ----
    bool met(int id) const;
    int currentStreak(int id) const;
    int bestStreak(int id) const;

    // The manager's live streak state, stamped into / loaded from the profile's
    // challengeProgress field so a streak survives a save/reload mid-run.
    void persistProgressTo(std::vector<ChallengeProgress>& out) const;
    void loadProgressFrom(const std::vector<ChallengeProgress>& in);
    void markMet(int id);
    void loadMetIds(const std::vector<int>& ids);

  private:
    int armed_ = -1;

    // Per-challenge streak state, keyed by id rather than stored per def: only the armed challenge
    // has a live attempt, but a streak a player once reached stays visible on the screen.
    std::vector<ChallengeProgress> progress_;
    std::vector<int> metIds_;

    // The armed challenge's live attempt. Cleared on arm() and at every shoe boundary.
    ShoeAttempt attempt_;
};