// The second evaluator, beside AchievementManager and deliberately not merged into it.
//
// Two evaluators over ONE feed: the achievements answer their twelve questions about ordinary play,
// this class answers the challenge's question about a shoe played under a constraint. Both consume
// the same AchievementManager::HandEvent, so nothing new is plumbed into the round path.
//
// The one contract this class owns and nothing else may duplicate: a streak advances or breaks in
// exactly one place, onShoeBooked(), at the moment the shoe is booked. recordHand() updates
// accumulators only. A continuation shoe is not a new shoe and moves nothing.
#include "ChallengeManager.hpp"

#include <algorithm>

ChallengeManager::ChallengeManager() = default;

// --- Arming (A9 #9: exactly one at a time) -----------------------------------------------------
// arm() refuses an id the table does not have and refuses a def that fails Challenge::completable(),
// so an un-completable (constraint, predicate) pair is rejected where the manager is built and can
// never be armed mid-run. Arming a second replaces the armed one: there is no multi-arm set.
bool ChallengeManager::arm(int id)
{
    const ChallengeDef* def = Challenge::find(id);
    if (def == nullptr)
        return false;
    if (!Challenge::completable(*def))
        return false;

    armed_ = id;
    // A fresh attempt belongs to the newly armed challenge; the streak STATE (current/best) is
    // keyed by id and stays, because a streak a player once reached is still visible.
    attempt_ = ShoeAttempt{};
    return true;
}

void ChallengeManager::disarm()
{
    armed_ = -1;
    attempt_ = ShoeAttempt{};
}

int ChallengeManager::active() const
{
    return armed_;
}

// --- The constraint reaching the table ---------------------------------------------------------
// A COPY of the caller's rules with only the flagged fields overlaid. The argument is const& and is
// never mutated, so the career's table stays exactly as it was while the seat plays a rule set that
// is not the career's -- the same precedent the Daily seat rides on.
GameRules ChallengeManager::rulesForShoe(const GameRules& baseRules) const
{
    GameRules played = baseRules;

    const ChallengeDef* def = armed_ >= 0 ? Challenge::find(armed_) : nullptr;
    if (def == nullptr)
        return played;

    const Constraint& c = def->constraint;
    if ((c.applies & Constraint::kNumDecks) != 0u)
        played.numDecks = c.rules.numDecks;
    if ((c.applies & Constraint::kDealerStandsOnSoft17) != 0u)
        played.dealerStandsOnSoft17 = c.rules.dealerStandsOnSoft17;
    if ((c.applies & Constraint::kDoublesAfterSplit) != 0u)
        played.doublesAfterSplitAllowed = c.rules.doublesAfterSplitAllowed;
    if ((c.applies & Constraint::kResplitAces) != 0u)
        played.resplitAcesAllowed = c.rules.resplitAcesAllowed;
    if ((c.applies & Constraint::kResplitTens) != 0u)
        played.resplitTensAllowed = c.rules.resplitTensAllowed;
    if ((c.applies & Constraint::kSurrenderType) != 0u)
        played.surrenderType = c.rules.surrenderType;
    if ((c.applies & Constraint::kMaxSplitHands) != 0u)
        played.maxSplitHands = c.rules.maxSplitHands;

    return played;
}

// --- The feed --------------------------------------------------------------------------------
// Accumulators only. Nothing here touches a streak and nothing resolves, which is what keeps the
// streak break in exactly one place.
void ChallengeManager::recordHand(const AchievementManager::HandEvent& event)
{
    Challenge::feed(attempt_, event, 0);
}

void ChallengeManager::recordHand(const AchievementManager::HandEvent& event, int handsWonThisRound)
{
    Challenge::feed(attempt_, event, handsWonThisRound);
}

// --- The boundary (the ONLY place a streak moves) ---------------------------------------------
// Resolve from the booked RECORD, then advance or break, then reset the per-shoe attempt. The near-
// miss is computed from the record, so the readout a caller draws after this boundary is still
// correct once the reset below has run.
ShoeVerdict ChallengeManager::onShoeBooked(const ShoeRecord& shoe)
{
    ShoeVerdict verdict;

    ChallengeProgress* progress = nullptr;
    for (auto& p : progress_)
        if (p.id == armed_)
            progress = &p;

    // A continuation is not a new shoe: the deck ran out mid-hand and the same session continued.
    // Report that and move nothing -- not the streak, not the met set.
    if (armed_ < 0 || shoe.isContinuation)
    {
        verdict.outcome = ShoeVerdict::Outcome::NotShoe;
        verdict.streakAfter = progress != nullptr ? progress->current : 0;
        return verdict;
    }

    const ChallengeDef* def = Challenge::find(armed_);
    if (def == nullptr)
    {
        verdict.outcome = ShoeVerdict::Outcome::NotShoe;
        return verdict;
    }

    const RecordFacts facts = Challenge::factsFromRecord(shoe);
    const bool met = Challenge::predicate(def->id, attempt_, facts, def->target);

    if (progress == nullptr)
    {
        ChallengeProgress fresh;
        fresh.id = armed_;
        progress_.push_back(fresh);
        progress = &progress_.back();
    }

    if (met)
    {
        verdict.outcome = ShoeVerdict::Outcome::Met;
        ++progress->current;
        if (progress->current > progress->best)
            progress->best = progress->current;
        markMet(def->id);
    }
    else
    {
        verdict.outcome = ShoeVerdict::Outcome::Missed;
        verdict.byHowMuch = Challenge::margin(def->id, attempt_, facts, def->target);
        if (verdict.byHowMuch < 0)
            verdict.byHowMuch = 0;
        // A miss breaks the run; the best a player reached is never taken back.
        progress->current = 0;
    }

    verdict.streakAfter = progress->current;

    // The attempt is over: clear it for the next shoe, exactly as AchievementManager's boundary
    // resolves and then resets.
    Challenge::resetPerShoe(attempt_);

    return verdict;
}

// --- Read-only accessors ---------------------------------------------------------------------
bool ChallengeManager::met(int id) const
{
    return std::find(metIds_.begin(), metIds_.end(), id) != metIds_.end();
}

int ChallengeManager::currentStreak(int id) const
{
    for (const ChallengeProgress& p : progress_)
        if (p.id == id)
            return p.current;
    return 0;
}

int ChallengeManager::bestStreak(int id) const
{
    for (const ChallengeProgress& p : progress_)
        if (p.id == id)
            return p.best;
    return 0;
}

// --- The state that survives a save/reload mid-run --------------------------------------------
// The streak is settled at booking, so it survives the 30/20/20 eviction of the shoe vectors it was
// computed from; it rides on the profile rather than being read back off a history window.
void ChallengeManager::persistProgressTo(std::vector<ChallengeProgress>& out) const
{
    out = progress_;
}

void ChallengeManager::loadProgressFrom(const std::vector<ChallengeProgress>& in)
{
    progress_ = in;
}

void ChallengeManager::markMet(int id)
{
    if (std::find(metIds_.begin(), metIds_.end(), id) == metIds_.end())
        metIds_.push_back(id);
}

void ChallengeManager::loadMetIds(const std::vector<int>& ids)
{
    metIds_ = ids;
}