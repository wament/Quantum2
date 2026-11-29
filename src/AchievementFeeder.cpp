#include "AchievementFeeder.hpp"
#include "GameRecord.hpp"  // handIsNaturalBJ: single record-derived source of truth for every blackjack tally
#include "Game.hpp"  // complete type: RoundRecord, HandOutcome, Hand: needed to qualify game.* members used below.

// B6b (IDEAS.md #7): the ONE feed, two evaluators. This file already owned the game->manager seam
// and the toast, so it is the only place that knows both: the HandEvent built below is handed to
// AchievementManager AND to ChallengeManager, and the round's win count -- which the challenge's
// predicate reads -- is counted in the SAME loop that sets `wonAny`, so no new plumbing enters the
// round path and Game::recordHandAchievements' persistsProgress_ gate covers both evaluators.
#include "Challenge.hpp"        // ChallengeDef / Challenge::predicateUnit: the unit a margin is counted in
#include "ChallengeManager.hpp" // ShoeVerdict: the boundary's verdict, surfaced as a toast
#include "ToastQueue.hpp"       // the queue with a real lifetime -- two toasts, one hand

AchievementFeeder::AchievementFeeder(Game& game) : game(game) {}

// feed one settled round's human-seat outcome into the achievement engine and surface any
// just-unlocked popup. The human seat is index 0; a split yields multiple seat-0 outcomes on the record
// OR'd. True count comes straight from the settled round; bankroll is read live. Shoe-end achievements resolve in
// Game::resetShoeAnalytics() via AchievementManager::onNewShoe(), not here. Moved verbatim from Game::recordHandAchievements().
void AchievementFeeder::recordHandAchievements(const RoundRecord& round)
{
    AchievementManager::HandEvent e;
    int bet = 0;
    int seat0Outcomes = 0;
    // B6b: the round's win count the CHALLENGE predicate reads. Declared here so it is counted in
    // the SAME loop below that already sets `wonAny` -- one pass over the record, no second pass,
    // which is why no new plumbing enters the round path (B6 hard rule: one HandEvent, two evaluators).
    int handsWonThisRound = 0;
    for (const auto& h : round.playerHands)
    {
        if (h.playerIndex != 0)
            continue;
        ++seat0Outcomes;
        const Hand hand(h.cards);
        e.isBlackjack = e.isBlackjack || handIsNaturalBJ(h.cards);   // same record-derived predicate computeCareerStats uses
        e.busted = e.busted || hand.getValue() > 21;
        e.wonAny = e.wonAny || h.won;
        bet += h.wager;
        // B6b: the round's win count the CHALLENGE predicate reads is counted in this SAME loop --
        // the one that already sets `wonAny` -- so no new pass over the record and no new plumbing
        // enters the round path. One HandEvent, two evaluators.
        if (h.won)
            ++handsWonThisRound;
        // --- appended by D4b: the four new signals for the simple-feat tier, derived IN THIS
        // SAME loop from the record's own data -- no second pass, no new call site, no new
        // event, no Game header change. Each mirrors the shipped record-derived read it shares:
        // the "D" action token is the one src/Challenge.cpp's doubledHardTenVsTen read looks at,
        // h.surrendered is HandOutcome's own field, and the hard-16-vs-ten stand is the exact
        // predicate Challenge::factsFromRecord uses for standsOnSixteenVsTen -- the same cards,
        // the same dealer up-card, never a live counter.
        e.doubled = e.doubled || h.actions.end() !=
                                      std::find(h.actions.begin(), h.actions.end(), std::string("D"));
        e.surrendered = e.surrendered || h.surrendered;
        // The Hand above (`hand`) is already built from h.cards in this loop, so the stand read
        // reuses it rather than constructing a second one -- still one pass over the record.
        const int dealerUp = round.dealerCards.empty()
                                ? 0
                                : round.dealerCards.front().getBlackjackValue();
        e.stoodSixteenVsTen = e.stoodSixteenVsTen ||
                              (!hand.isSoft() && !hand.isBlackjack() && hand.getValue() == 16 &&
                               dealerUp == 10 && hand.size() == 2u);
    }
    // The deck count is the shoe's own construction -- Deck::shoeDecks(), the same value
    // ShoeRecord::shoeDecks is stamped from -- read once after the loop, not per hand.
    e.shoeDecks = game.deck.shoeDecks();
    e.splitHand = seat0Outcomes > 1;                   // a split produces more than one seat-0 outcome on the record
    e.followedStrategy = (game.deviationsThisRound_ == 0); // whole round matched basic strategy if no deviation was logged
    e.bet = bet;
    e.bankrollAfter = game.players.empty() ? 0.0f : static_cast<float>(game.players[0].getBankroll());
    e.positiveTrueCount = round.trueCount > 0.0f;

    std::vector<Achievement::Id> newly = game.achievementManager_.recordHand(e);
    game.challengeManager_.recordHand(e, handsWonThisRound);
    surfaceNewlyUnlocked(newly);
}

// B6b (IDEAS.md #7, B6 hard rule 8): surface ONE booked-shoe verdict as a toast. A Met and a near-Miss
// both surface; a NotShoe (a continuation, an unarmed manager) surfaces nothing -- the rule lives in
// ChallengeManager::onShoeBooked, not here, so a tournament stage / mid-shoe reshuffle moves nothing.
//
// The margin is labelled honestly: Challenge::predicateUnit names the unit the predicate counts in, and
// ShoeVerdict::byHowMuch is how far short it fell IN THAT UNIT, so the readout never says a generic
// "failed". The strings built here are ASCII-only (U13) and go through the queue, so a challenge verdict
// and an achievement unlock on the same hand are BOTH readable -- the pre-fix single-slot overwrite.
// The unit a predicate's target is counted in, spelled out so a near-Miss names its margin honestly
// (Challenge::predicateUnit's documented space: 0 hands won, 1 surrendered hands, 2 naturals dealt,
// 3 rounds that departed from basic strategy). ASCII-only (U13). Kept beside the only consumer so the
// label and the unit cannot drift.
static const char* unitLabel(int unit)
{
    switch (unit)
    {
        case 1: return "surrendered";
        case 2: return "natural";
        case 3: return "deviating round";
        default: return "hand"; // 0 = hands the human seat won
    }
}

void AchievementFeeder::surfaceShoeVerdict(const ShoeVerdict& verdict, const ChallengeDef& def)
{
    if (verdict.outcome == ShoeVerdict::Outcome::NotShoe)
        return;

    std::string text(def.name);
    text += " - ";
    if (verdict.outcome == ShoeVerdict::Outcome::Met)
    {
        text += "met";
    }
    else
    {
        // A near-Miss: name the shortfall in the predicate's own unit, never a generic "failed".
        text += "missed by ";
        text += std::to_string(verdict.byHowMuch);
        text += ' ';
        text += unitLabel(Challenge::predicateUnit(def.id));
    }

    game.toastQueue.push(text, GameTiming::ACHIEVEMENT_TOAST_SECONDS, ToastQueue::Kind::Challenge);
    game.syncToastToHud();
}

// Given the just-unlocked achievement ids, queue them in definition order -- the front of the queue is
// therefore the highest-priority one, exactly the entry the pre-fix single HUD slot chose to show, so
// tests/test_achievements.cpp's readouts stay byte-identical while the rest of the unlocks are no longer
// silently lost. Pure lookup over the manager's fixed name table; needs no friendship. Shared by the
// recordHandAchievements() path and Game::resetShoeAnalytics()'s onNewShoe() call.
void AchievementFeeder::surfaceNewlyUnlocked(const std::vector<Achievement::Id>& newly)
{
    if (newly.empty())
        return;
    // A NEW batch of notifications replaces what an older batch put on screen. This is the pre-fix
    // last-write-wins behaviour of the single HUD slot, and tests/test_achievements.cpp:472 asserts
    // it UNTOUCHED: a per-hand unlock followed by a shoe-boundary unlock must show the boundary's
    // ("Deviation Free"), and one 5 s tick must leave nothing on screen (:559/:560).
    //
    // This does NOT reintroduce the defect the queue exists to kill. The defect is a SECOND toast
    // INSIDE ONE batch overwriting the first -- an achievement and a challenge completing on the
    // SAME hand, which the source calls NORMAL -- and within one batch nothing is overwritten: every
    // entry is queued, in push order, each with its own finite lifetime (tests/test_toast_queue.cpp).
    game.toastQueue.clear();
    // Definition order is the priority order, so the first push is what a consumer reads first.
    for (const auto& def : game.achievementManager_.all())
        for (auto id : newly)
            if (def.id == id)
            {
                game.toastQueue.push(def.name, GameTiming::ACHIEVEMENT_TOAST_SECONDS, ToastQueue::Kind::Achievement);
                break;
            }
    // The legacy HUD pair is a MIRROR of the queue's front, never a second source of truth: syncing here
    // (and in RoundEngine::tick) is what keeps the two from drifting, and what keeps a never-cleared
    // banner impossible.
    game.syncToastToHud();
}
