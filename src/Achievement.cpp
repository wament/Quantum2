#include "Achievement.hpp"
#include <algorithm>

namespace
{
    constexpr int kTextbookStreak = 50;   // consecutive strategy-following hands for Textbook Player (career)
    constexpr int kCountStreak = 10;      // positive-true-count hands in a row for Counter's Edge (shoe)
    constexpr int kStreakBjs = 3;         // blackjacks in one shoe for BlackJack Streak
    constexpr int kSplitTotal = 5;        // split pairs in one shoe for Split Master
    constexpr double kComebackThreshold = 500.0;   // $500 down then $500 up within a shoe (Comeback King)
    constexpr double kBigBetRatio = 0.10;           // wager >= 10% of bankroll for Big Bet
    // --- appended by D4b for the simple feats the operator moved out of the challenge tier
    // (R2-2, 2026-11-28). Named thresholds, same convention as the shipped ones above: a feat
    // whose target is 1 is a "first time" feat, and the name still says so rather than leaving
    // a bare literal in the predicate.
    constexpr int kFirstWin = 1;                    // winning rounds for First Win (career)
    constexpr int kWinStreak = 2;                   // consecutive winning rounds for Two In A Row (career)
    constexpr int kFirstSplit = 1;                  // split attempts for First Split (career)
    constexpr int kFirstDouble = 1;                 // doubled rounds for First Double (career)
    constexpr int kPatienceStands = 1;              // won hard-16-vs-ten stands for Patience Pays (career)
    constexpr int kSurrenderFreeShoeRounds = 1;     // a shoe at or below this length is not judged at all
    constexpr int kEightDeckShoe = 8;               // the deck count Eight-Deck Debut asks for (shoe)
}

AchievementManager::AchievementManager()
{
    // Build the static achievement table (id + name/description) once. The unlocked flag is filled from unlocked_
    // loadUnlockedFrom()'d persisted state shows up immediately in all().
    const std::vector<std::pair<Achievement::Id, std::pair<const char*, const char*>>> table = {
        {Achievement::Id::FirstDeal,        {"First Deal", "Play your first hand"}},
        {Achievement::Id::Natural21,        {"Natural 21", "Get your first blackjack"}},
        {Achievement::Id::SplitSuccess,     {"Split Success", "Split a pair and win both hands"}},
        {Achievement::Id::CountersEdge,     {"Counter's Edge", "Hold a positive true count for 10 consecutive hands (shoe)"}},
        {Achievement::Id::BigBet,           {"Big Bet", "Wager 10% or more of your bankroll"}},
        {Achievement::Id::KellyMaster,      {"Kelly Master", "Use full Kelly for an entire shoe (shoe)"}},
        {Achievement::Id::ComebackKing,     {"Comeback King", "Win $500 after being down $500 in a shoe (shoe)"}},
        {Achievement::Id::PerfectShoe,      {"Perfect Shoe", "Finish a shoe ahead without busting (shoe)"}},
        {Achievement::Id::SplitMaster,      {"Split Master", "Split 5 pairs in one shoe (shoe)"}},
        {Achievement::Id::BlackJackStreak,  {"Blackjack Streak", "Get 3 blackjacks in one shoe (shoe)"}},
        {Achievement::Id::TextbookPlayer,   {"Textbook Player", "Play 50 consecutive hands per basic strategy"}},
        {Achievement::Id::DeviationFree,    {"Deviation Free", "Finish a shoe with zero strategy deviations (shoe)"}},
        // --- appended by D4b: the seven operator-picked simple feats (R2-2, 2026-11-28). Appended
        // after the shipped twelve, never inserted, so definition order stays the toast priority
        // order and every shipped id/name/description stays byte-identical. Duplicate-checked first:
        // "Clean Hands" IS Deviation Free and the "50 perfect hands" tier IS Textbook Player, so
        // neither is booked here; Patience Pays is kept because Textbook Player never fires on one
        // hand. ASCII only (U13) -- these strings reach sf::Text through the achievements list.
        {Achievement::Id::FirstWin,         {"First Win", "Win your first hand (career)"}},
        {Achievement::Id::TwoInARow,        {"Two In A Row", "Win two hands in a row (career)"}},
        {Achievement::Id::FirstSplit,       {"First Split", "Split a pair for the first time (career)"}},
        {Achievement::Id::FirstDouble,      {"First Double", "Double a hand for the first time (career)"}},
        {Achievement::Id::NoFreeMoney,      {"No Free Money", "Finish a shoe without surrendering a hand (shoe)"}},
        {Achievement::Id::EightDeckDebut,   {"Eight-Deck Debut", "Play a shoe built from eight decks (shoe)"}},
        {Achievement::Id::PatiencePays,     {"Patience Pays", "Stand on a hard 16 against a dealer ten and win (career)"}},
    };
    definitions_.reserve(table.size());
    for (const auto& [id, names] : table)
        definitions_.push_back(Achievement{id, names.first, names.second, unlocked_.count(id) > 0});
}

bool AchievementManager::isUnlocked(Achievement::Id id) const
{
    const auto it = unlocked_.find(id);
    return it != unlocked_.end() && it->second;
}

void AchievementManager::unlock(Achievement::Id id, std::vector<Achievement::Id>& newlyUnlocked)
{
    if (unlocked_[id])
        return;  // already unlocked: don't report a repeat unlock within the same call/shoe
    unlocked_[id] = true;
    for (auto& def : definitions_)
        if (def.id == id)
            def.unlocked = true;
    newlyUnlocked.push_back(id);
}

void AchievementManager::resetPerShoe()
{
    shoe_.hands = 0;
    shoe_.blackjacks = 0;
    shoe_.splitWins = 0;
    shoe_.positiveCountStreak = 0;
    shoe_.anyDeviationThisShoe = false;
    shoe_.kellyFullAllShoe = true;
    shoe_.kellyHands = 0;
    // --- appended by D4b: every per-shoe counter added for the simple feats gets its reset
    // here, the standing rule that no per-shoe counter may exist without one. The next shoe's
    // surrender count and deck count are its own, so a shoe that surrendered nothing cannot
    // inherit the last shoe's zero and a 6-deck shoe cannot inherit an 8-deck signal.
    shoe_.surrenders = 0;
    shoe_.shoeDecks = 0;
    // Bankroll swing tracking (seed flag + start/low/high/last) is deliberately kept across the boundary
    // can measure a worst-to-recovered dip that spans shoes; career counters and permanent achievements are untouched here.
    shoe_.anyBustThisShoe = false;
}

std::vector<Achievement::Id> AchievementManager::recordHand(const HandEvent& e)
{
    std::vector<Achievement::Id> newlyUnlocked;

    // Career counters advance on every real hand.
    career_.hands++;
    career_.perfectStreak = e.followedStrategy ? career_.perfectStreak + 1 : 0;
    if (e.isBlackjack)
        career_.blackjacks++;
    if (e.splitHand && e.wonAny)
        career_.splitWins++;

    // --- appended by D4b: the simple-feat career tallies. career_.splits counts the ATTEMPT, not
    // the win -- that is what separates First Split from SplitSuccess, whose predicate above still
    // requires e.wonAny. winStreak is the only streak here that a non-win resets, which is what
    // makes Two In A Row refuse a win / non-win / win sequence.
    if (e.wonAny)
        career_.wins++;
    career_.winStreak = e.wonAny ? career_.winStreak + 1 : 0;
    if (e.splitHand)
        career_.splits++;
    if (e.doubled)
        career_.doubles++;
    if (e.stoodSixteenVsTen && e.wonAny)
        career_.patienceStands++;

    // Per-shoe counters. A non-full-kelly hand permanently breaks the "entire shoe full Kelly" condition for this shoe.
    shoe_.hands++;
    if (e.isBlackjack)
        shoe_.blackjacks++;
    if (e.splitHand && e.wonAny)
        shoe_.splitWins++;
    shoe_.positiveCountStreak = e.positiveTrueCount ? shoe_.positiveCountStreak + 1 : 0;
    if (!e.followedStrategy)
        shoe_.anyDeviationThisShoe = true;
    if (e.busted)
        shoe_.anyBustThisShoe = true;
    if (!e.kellyFull)
        shoe_.kellyFullAllShoe = false;
    // --- appended by D4b: the two shoe-end feats' counters. Both are per-shoe, so both are
    // reset in resetPerShoe() below. shoe_.shoeDecks takes the FIRST non-zero deck count the
    // shoe is fed -- a shoe is built once, so the first signal IS the shoe, and 0 means the
    // feeder did not know (an unknown deck count must never read as "eight decks").
    if (e.surrendered)
        shoe_.surrenders++;
    if (e.shoeDecks > 0 && shoe_.shoeDecks == 0)
        shoe_.shoeDecks = e.shoeDecks;

    // Bankroll tracking for per-shoe swing achievements. Seed the baseline on the first hand of the shoe.
    if (!bankrollSeeded_)
    {
        shoeBankrollStart_ = e.bankrollAfter;
        shoeBankrollLow_ = e.bankrollAfter;
        shoeBankrollHigh_ = e.bankrollAfter;
        bankrollSeeded_ = true;
    }
    shoeBankrollLow_ = std::min(shoeBankrollLow_, e.bankrollAfter);
    shoeBankrollHigh_ = std::max(shoeBankrollHigh_, e.bankrollAfter);
    shoeLastBankroll_ = e.bankrollAfter;

    // ---- Inline (per-hand) career unlocks ----
    if (career_.hands == 1) unlock(Achievement::Id::FirstDeal, newlyUnlocked);
    if (career_.blackjacks >= 1) unlock(Achievement::Id::Natural21, newlyUnlocked);
    if (career_.splitWins >= 1) unlock(Achievement::Id::SplitSuccess, newlyUnlocked);
    if (e.bet > 0 && e.bankrollAfter > 0.0f && static_cast<double>(e.bet) >= kBigBetRatio * e.bankrollAfter)
        unlock(Achievement::Id::BigBet, newlyUnlocked);
    if (career_.perfectStreak >= kTextbookStreak) unlock(Achievement::Id::TextbookPlayer, newlyUnlocked);

    // ---- Inline (per-hand) per-shoe unlocks ----
    if (shoe_.positiveCountStreak >= kCountStreak) unlock(Achievement::Id::CountersEdge, newlyUnlocked);
    if (shoe_.blackjacks >= kStreakBjs) unlock(Achievement::Id::BlackJackStreak, newlyUnlocked);
    if (shoe_.splitWins >= kSplitTotal) unlock(Achievement::Id::SplitMaster, newlyUnlocked);

    // ---- appended by D4b: the inline (per-hand) career unlocks for the simple feats ----
    // Each reads a named threshold, and each reads a counter that its near-miss case drives
    // below the threshold: a losing round leaves career_.wins at 0, a win / non-win / win
    // sequence never reaches kWinStreak, a round that never split leaves career_.splits at 0,
    // a round with no "D" token leaves career_.doubles at 0, and a lost or 16-vs-9 stand
    // never advances career_.patienceStands.
    if (career_.wins >= kFirstWin) unlock(Achievement::Id::FirstWin, newlyUnlocked);
    if (career_.winStreak >= kWinStreak) unlock(Achievement::Id::TwoInARow, newlyUnlocked);
    if (career_.splits >= kFirstSplit) unlock(Achievement::Id::FirstSplit, newlyUnlocked);
    if (career_.doubles >= kFirstDouble) unlock(Achievement::Id::FirstDouble, newlyUnlocked);
    if (career_.patienceStands >= kPatienceStands) unlock(Achievement::Id::PatiencePays, newlyUnlocked);

    return newlyUnlocked;
}

std::vector<Achievement::Id> AchievementManager::onNewShoe()
{
    std::vector<Achievement::Id> newlyUnlocked;

    // Resolve the conditions that only make sense once a shoe has actually been played, using its accumulated progress.
    if (shoe_.hands > 0)
    {
        // --- appended by D4b: the two shoe-end feats, INSIDE the existing hands > 0 gate so an
        // empty shoe still resolves nothing (a test asserts onNewShoe() is empty on a fresh
        // manager). Both are deliberately NOT in the reLock list below: they are permanent
        // badges of honour, exactly like the four shipped end-of-shoe resolves above.
        if (!shoe_.anyDeviationThisShoe)
            unlock(Achievement::Id::DeviationFree, newlyUnlocked);
        // A shoe is only judged surrender-free once it has played MORE than the minimum the
        // named threshold allows -- a single handed round is not a shoe worth a badge of, and
        // the shipped toast case settles exactly one such round per boundary.
        if (shoe_.hands > kSurrenderFreeShoeRounds && shoe_.surrenders == 0)
            unlock(Achievement::Id::NoFreeMoney, newlyUnlocked);
        if (shoe_.shoeDecks >= kEightDeckShoe)
            unlock(Achievement::Id::EightDeckDebut, newlyUnlocked);

        if (shoe_.kellyFullAllShoe)
            unlock(Achievement::Id::KellyMaster, newlyUnlocked);
        if (!shoe_.anyBustThisShoe && shoeLastBankroll_ > shoeBankrollStart_)
            unlock(Achievement::Id::PerfectShoe, newlyUnlocked);

        // Comeback King: was down at least the threshold from the start, then recovered at least the threshold above
        // that low point. Both measured against the shoe's bankroll extremes.
        const float wasDownBy = shoeBankrollStart_ - shoeBankrollLow_;
        const float gainedAfterLow = shoeLastBankroll_ - shoeBankrollLow_;
        if (wasDownBy >= kComebackThreshold && gainedAfterLow >= kComebackThreshold)
            unlock(Achievement::Id::ComebackKing, newlyUnlocked);
    }

    // Re-lock the inline, per-shoe achievements
    // end-of-shoe-resolved ones above stay permanently unlocked (a badge of honour): several tests assert isUnlocked() stays
    // true right after the resolving onNewShoe(). Only these three reset their "unlocked" flag at a shoe boundary.
    auto reLock = [&](Achievement::Id id)
    {
        unlocked_[id] = false;
        for (auto& def : definitions_)
            if (def.id == id)
                def.unlocked = false;
    };
    reLock(Achievement::Id::CountersEdge);
    reLock(Achievement::Id::BlackJackStreak);
    reLock(Achievement::Id::SplitMaster);

    resetPerShoe();
    return newlyUnlocked;
}

void AchievementManager::persistUnlockedTo(std::vector<int>& outIds) const
{
    outIds.clear();
    for (const auto& [id, on] : unlocked_)
        if (on)
            outIds.push_back(Achievement::toInt(id));
}

void AchievementManager::loadUnlockedFrom(const std::vector<int>& inIds)
{
    std::vector<Achievement::Id> discard;  // unlock() also stamps definitions_ flags, which is what we want live
    for (int v : inIds)
        unlock(Achievement::fromInt(v), discard);
}
