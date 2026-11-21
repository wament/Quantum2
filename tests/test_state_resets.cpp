// A5 Seam 2 -- the "state field written but never cleared" sweep, run as a TEST rather than as a grep.
//
// 0.4's testing strategy listed this class of check and never built it: grep every `hudState.` field for a
// reset path. The grep is the wrong instrument -- it proves a name appears near a name, not that a value
// returns to its baseline -- and B2 (the achievement toast left on screen forever) and B25 (a session-kind
// flag cleared by nothing) are exactly the shape a grep reports green. So the sweep is one named
// TEST_CASE per HUDState field, driven through a real Game.
//
// Every case here classifies its field by NAMING THE FUNCTION that writes it and the path that clears it
// -- never a line number, which is the convention the docs inherit. The four classifications:
//
//   * per-frame synced   -- Game::updateHUDState composes six sync* writers; poisoning the field and
//                           calling updateHUDStateForTest() must put it back at the value derived from
//                           live state. A field that is "sticky" (kept across frames) is the defect.
//   * self-expiring timer-- Game::tickTimer via RoundEngine::tick (reached through
//                           Game::advanceTurnState) counts the lifetime down to 0.
//   * cleared with its partner -- playerSummaries is rebuilt by HandEvaluator's settlement path;
//                           pendingAchievementName is cleared by RoundEngine::tick when its timer expires.
//   * dead: no writer    -- nothing in the tree writes it. Those cases are PLACEHOLDERS, not proofs:
//                           they assert the field sits at its default after a driven session, so the first
//                           round that adds a real writer is forced to add a real reset path too.
//
// Plus the leak this seam caught: HUDState::graphView, written only by Game::cycleGraphView() and cleared
// by nothing until A5 added the clear in SessionLifecycle::beginExclusiveSession().
//
// Two invariants every case inherits, both load-bearing:
//   * Game::updateHUDState reads players[0] and players[0].hands[0] UNGUARDED (syncBettingAndSideBet),
//     so a bare Game(true) with no seat CRASHES. Every case startNewGame()s first.
//   * Any test driving a real Game/Player runs under test_support::IsolatedHome (B17): the profile is
//     written at entry, so the developer's real save must stay untouched. Never add a per-test HOME
//     guard beyond this one -- the process-scope guard already covers it.

#include <catch2/catch_all.hpp>

#include "test_support.hpp"

#include "Constants.hpp"
#include "Game.hpp"
#include "GameRecord.hpp"
#include "HUDState.hpp"
#include "SideBet.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace {

// hudStateForTest() hands back a const reference; poisoning a field needs the object itself, which is
// not const (Game::hudState is a plain member). const_cast is the narrowest way to write it, and it is
// the whole point of the sweep: put a value in that live state could NOT have produced, then ask whether
// the field comes back.
HUDState& poison(const HUDState& read)
{
    return const_cast<HUDState&>(read);
}

// The one setup every case needs, written out in each case rather than hidden in a fixture: an isolated
// profile home, a headless Game, and a real table (startNewGame seats the human and deals a round) so
// updateHUDState's unguarded players[0] read is defined.

} // namespace

// ---------------------------------------------------------------------------
// per-frame synced -- Game::updateHUDState composes the six sync* writers, so a poisoned field must
// come back at the value derived from live state. A field that survives the call is sticky, which is
// the defect class this seam exists to catch.
// ---------------------------------------------------------------------------

TEST_CASE("State field reset bankroll", "[state][reset][A5]")
{
    // per-frame synced: Game::syncBettingAndSideBet writes it from Player::getBankroll() every frame.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).bankroll = -424242;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().bankroll == game.testPlayer(0).getBankroll());
}

TEST_CASE("State field reset currentBet", "[state][reset][A5]")
{
    // per-frame synced: Game::syncBettingAndSideBet reads players[0].hands[0] via Hand::getBet().
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).currentBet = -424242;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().currentBet == game.testPlayer(0).hands[0].getBet());
}

TEST_CASE("State field reset playerBankrolls", "[state][reset][A5]")
{
    // per-frame synced: Game::syncPlayerBankrolls clears the vector and republishes every seat.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).playerBankrolls = {-1, -2, -3};
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().playerBankrolls.size() == game.playersForTest().size());
    for (std::size_t i = 0; i < game.hudStateForTest().playerBankrolls.size(); ++i)
        REQUIRE(game.hudStateForTest().playerBankrolls[i] == game.playersForTest()[i].getBankroll());
}

TEST_CASE("State field reset runningCount", "[state][reset][A5]")
{
    // per-frame synced: Game::syncCounting republishes Game::runningCount every frame.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).runningCount = -424242;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().runningCount == game.runningCountForTest());
}

TEST_CASE("State field reset trueCount", "[state][reset][A5]")
{
    // per-frame synced: Game::syncCounting recomputes it from the running count and the live shoe size
    // (BasicStrategy::computeTrueCount, or the running count itself under Reko).
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).trueCount = -4242.42f;
    game.updateHUDStateForTest();
    // The same expression Game::syncCounting writes: Hi-Lo normalises by decks remaining, Reko is
    // unbalanced so the true count IS the running count.
    const bool reko = (game.countingStyleForTest()
                    == static_cast<int>(BasicStrategy::CountingStyle::REKO));
    const float expected = reko ? static_cast<float>(game.runningCountForTest())
                                : BasicStrategy::computeTrueCount(game.runningCountForTest(),
                                                                 game.deckSizeForTest());
    REQUIRE(game.hudStateForTest().trueCount == expected);
}

TEST_CASE("State field reset trueCountHighlighted", "[state][reset][A5]")
{
    // per-frame synced: Game::syncCounting sets it from the active counting style (Reko surfaces the
    // Hi-Lo count as a cross-check, which is why the flag is yellow rather than a separate field).
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).trueCountHighlighted = true;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().trueCountHighlighted
            == (game.countingStyleForTest() == static_cast<int>(BasicStrategy::CountingStyle::REKO)));
}

TEST_CASE("State field reset countingStyleName", "[state][reset][A5]")
{
    // per-frame synced: Game::syncCounting titles the Count box from BasicStrategy::countingStyleName.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).countingStyleName = "poisoned";
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().countingStyleName ==
            std::string(BasicStrategy::countingStyleName(
                static_cast<BasicStrategy::CountingStyle>(game.countingStyleForTest()))));
}

TEST_CASE("State field reset countingBoxLabel", "[state][reset][A5]")
{
    // per-frame synced: Game::syncCounting re-derives the box title from Game::trueCountStatusLabel()
    // so it stays correct as the active system flips (U5).
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).countingBoxLabel = "poisoned";
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().countingBoxLabel == game.trueCountStatusLabel());
}

TEST_CASE("State field reset cardsRemaining", "[state][reset][A5]")
{
    // per-frame synced: Game::syncCounting reads the live shoe (Deck::size) every frame.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).cardsRemaining = -424242;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().cardsRemaining == game.deckSizeForTest());
}

TEST_CASE("State field reset soundVolume", "[state][reset][A5]")
{
    // per-frame synced: Game::syncSoundState republishes SoundManager::settings().soundVolume.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).soundVolume = -4242.42f;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().soundVolume == game.soundVolumeForTest());
}

TEST_CASE("State field reset musicVolume", "[state][reset][A5]")
{
    // per-frame synced: Game::syncSoundState republishes SoundManager::settings().musicVolume.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).musicVolume = -4242.42f;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().musicVolume == game.musicVolumeForTest());
}

TEST_CASE("State field reset soundMuted", "[state][reset][A5]")
{
    // per-frame synced: Game::syncSoundState republishes SoundManager::isMuted().
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).soundMuted = true;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().soundMuted == false);
}

TEST_CASE("State field reset isDealerTurn", "[state][reset][A5]")
{
    // per-frame synced: Game::syncBookAdvisor derives it from the round-state machine, so the book
    // advisor can hide its action while the dealer acts.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).isDealerTurn = true;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().isDealerTurn == (game.roundStateForTest() == RoundState::DealerTurn));
}

TEST_CASE("State field reset basicStrategyHint", "[state][reset][A5]")
{
    // per-frame synced: Game::syncBookAdvisor either surfaces the live advice or clears the field --
    // it never leaves a previous round's letter on screen.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).basicStrategyHint = "poisoned";
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().basicStrategyHint.size() <= 1u);
}

TEST_CASE("State field reset advisorFeedback", "[state][reset][A5]")
{
    // per-frame synced: Game::syncBookAdvisor republishes Game::advisorFeedback, which the settlement
    // path sets per action and resets per round.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).advisorFeedback = AdvisorFeedback::Deviated;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().advisorFeedback == game.advisorFeedbackForTest());
}

TEST_CASE("State field reset sideBetKind", "[state][reset][A5]")
{
    // per-frame synced: Game::syncBettingAndSideBet reads the live hand, and its else-branch resets
    // every side-bet field when there is no seat or hand -- the "no side bet this round" default.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).sideBetKind = SideBetKind::PerfectPairs;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().sideBetKind == game.testPlayer(0).hands[0].getSideBetKind());
}

TEST_CASE("State field reset sideBetWager", "[state][reset][A5]")
{
    // per-frame synced: same writer as sideBetKind (Game::syncBettingAndSideBet).
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).sideBetWager = -424242;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().sideBetWager == game.testPlayer(0).hands[0].getSideBetWager());
}

TEST_CASE("State field reset sideBetPayout", "[state][reset][A5]")
{
    // per-frame synced: same writer as sideBetKind (Game::syncBettingAndSideBet).
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).sideBetPayout = -424242;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().sideBetPayout == game.testPlayer(0).hands[0].getSideBetPayout());
}

TEST_CASE("State field reset hasSideBet", "[state][reset][A5]")
{
    // per-frame synced: derived in the same statement as sideBetKind, so the flag and the kind cannot
    // disagree -- the pair is one source of truth for the HUD and the betting-area renderer.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).hasSideBet = true;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().hasSideBet == (game.hudStateForTest().sideBetKind != SideBetKind::None));
}

TEST_CASE("State field reset shoeAnalytics", "[state][reset][A5]")
{
    // per-frame synced: Game::syncShoeAnalytics republishes the address of Game::shoe_ every frame, so
    // the readouts the boxes render come from the live per-shoe tracker rather than a stale snapshot.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).shoeAnalytics = nullptr;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().shoeAnalytics == &game.shoeAnalyticsForTest());
}

TEST_CASE("State field reset sessionAnalytics", "[state][reset][A5]")
{
    // per-frame synced: Game::syncShoeAnalytics republishes the address of Game::session_ every frame,
    // which is what lets the side panel render either view from one set of accumulators.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).sessionAnalytics = nullptr;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().sessionAnalytics != nullptr);
    REQUIRE(game.hudStateForTest().sessionAnalytics->bankrollSeries.size()
            == game.sessionBankrollSeriesForTest().size());
    REQUIRE(game.hudStateForTest().sessionAnalytics->edgeSeries.size()
            == game.sessionEdgeSeriesForTest().size());
}

TEST_CASE("State field reset currentShoe", "[state][reset][A5]")
{
    // per-frame synced: Game::syncShoeAnalytics republishes the address of Game::currentShoeRecord, and
    // currentShoeId is the recalibration signal that tells the HUD when that record was replaced.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).currentShoe = nullptr;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().currentShoe != nullptr);
    REQUIRE(game.hudStateForTest().currentShoeId == game.shoeGenerationForTest());
}

TEST_CASE("State field reset currentShoeId", "[state][reset][A5]")
{
    // per-frame synced: Game::syncShoeAnalytics mirrors Game::shoeGeneration, which Game::resetShoeAnalytics
    // bumps at every shoe boundary (fresh deal or reshuffle). The graph series key off it.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).currentShoeId = -424242;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().currentShoeId == game.shoeGenerationForTest());
}

TEST_CASE("State field reset analyticsStdDev", "[state][reset][A5]")
{
    // per-frame synced, shoe-analytics-derived: Game::syncShoeAnalytics recomputes the non-negative root
    // of the per-hand profit variance from Game::shoe_'s accumulators, and returns 0.0 when the shoe
    // holds no hands -- which is what Game::resetShoeAnalytics zeroes.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).analyticsStdDev = -4242.0;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().analyticsStdDev == 0.0);
}

TEST_CASE("State field reset longestWinningStreak", "[state][reset][A5]")
{
    // per-frame synced, shoe-analytics-derived: Game::syncShoeAnalytics copies Game::shoe_.longestWinningStreak,
    // which Game::resetShoeAnalytics zeroes at the boundary.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).longestWinningStreak = -424242;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().longestWinningStreak == game.shoeAnalyticsForTest().longestWinningStreak);
}

TEST_CASE("State field reset longestLosingStreak", "[state][reset][A5]")
{
    // per-frame synced, shoe-analytics-derived: the same writer as longestWinningStreak.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).longestLosingStreak = -424242;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().longestLosingStreak == game.shoeAnalyticsForTest().longestLosingStreak);
}

TEST_CASE("State field reset streak", "[state][reset][A5]")
{
    // per-frame synced, shoe-analytics-derived: Game::syncShoeAnalytics mirrors Game::shoe_.roundStreak,
    // the human's round-to-round run, restarted with the shoe so the box never reports last shoe's run.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).streak = -424242;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().streak == game.shoeAnalyticsForTest().roundStreak);
}

TEST_CASE("State field reset streakIsWin", "[state][reset][A5]")
{
    // per-frame synced, shoe-analytics-derived: the sign half of the same pair (Game::shoe_.roundStreakIsWin).
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).streakIsWin = true;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().streakIsWin == game.shoeAnalyticsForTest().roundStreakIsWin);
}

TEST_CASE("State field reset bankrollSeries", "[state][reset][A5]")
{
    // per-frame synced, shoe-analytics-derived: Game::syncShoeAnalytics copies Game::shoe_.bankrollSeries,
    // which Game::resetShoeAnalytics clears at the boundary. The graph must plot THIS shoe's curve.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).bankrollSeries = {-1.f, -2.f, -3.f};
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().bankrollSeries == game.bankrollSeriesForTest());
}

TEST_CASE("State field reset edgeSeries", "[state][reset][A5]")
{
    // per-frame synced, shoe-analytics-derived: the same writer as bankrollSeries.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).edgeSeries = {-1.0, -2.0, -3.0};
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().edgeSeries == game.edgeSeriesForTest());
}

TEST_CASE("State field reset edgePercent", "[state][reset][A5]")
{
    // per-frame synced, shoe-analytics-derived: Game::syncShoeAnalytics samples BasicStrategy::estimateEdgePercent
    // off the live Hi-Lo count. A fresh shoe is NOT an edge of zero -- it is the house's usual half percent --
    // so the baseline is whatever the count says, not the field's default.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    poison(game.hudStateForTest()).edgePercent = -4242.0;
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().edgePercent
            == static_cast<double>(BasicStrategy::estimateEdgePercent(game.hiLoTrueCountForTest())));
}

// ---------------------------------------------------------------------------
// self-expiring timers -- Game::tickTimer, reached through Game::advanceTurnState -> RoundEngine::tick.
// The contract is that an armed lifetime counts DOWN to 0 and nothing keeps it armed: B2 was a toast left
// on screen forever, which is the same shape one field further down.
//
// The round state is parked at Cleanup and the speed set to a non-AutoPlay one before ticking, which is the
// idiom the existing toast test uses: RoundEngine::tick's timer countdown runs alone, with no seat or deck
// access, so the case measures the countdown rather than a round.
// ---------------------------------------------------------------------------

TEST_CASE("State field reset summaryTimer", "[state][reset][A5]")
{
    // self-expiring timer: armed by HandEvaluator's settlement path (GameTiming::summaryDisplayTime /
    // the Gamer refresh-rate interval) and counted down by RoundEngine::tick through Game::tickTimer.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    game.setRoundStateForTest(RoundState::Cleanup);
    game.setGameSpeedForTest(GameSpeed::Normal);

    poison(game.hudStateForTest()).summaryTimer = 4.0f;
    game.advanceTurnState(5.0f);
    REQUIRE(game.hudStateForTest().summaryTimer == 0.0f);
}

TEST_CASE("State field reset afterHandTimer", "[state][reset][A5]")
{
    // self-expiring timer: armed by HandEvaluator's settlement path (GameTiming::afterHandWait) and
    // counted down by RoundEngine::tick; the AutoPlay inter-hand hold reads it at Cleanup.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    game.setRoundStateForTest(RoundState::Cleanup);
    game.setGameSpeedForTest(GameSpeed::Normal);

    poison(game.hudStateForTest()).afterHandTimer = 4.0f;
    game.advanceTurnState(5.0f);
    REQUIRE(game.hudStateForTest().afterHandTimer == 0.0f);
}

TEST_CASE("State field reset afterShoeTimer", "[state][reset][A5]")
{
    // self-expiring timer: armed on the AutoPlay shoe boundary in Game's shoe-completion path
    // (GameTiming::afterShoeWait) and counted down by RoundEngine::tick, which then starts the new shoe.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    game.setRoundStateForTest(RoundState::Cleanup);
    game.setGameSpeedForTest(GameSpeed::Normal);

    poison(game.hudStateForTest()).afterShoeTimer = 4.0f;
    game.advanceTurnState(5.0f);
    REQUIRE(game.hudStateForTest().afterShoeTimer == 0.0f);
}

TEST_CASE("State field reset achievementToastTimer", "[state][reset][A5]")
{
    // self-expiring timer: armed by AchievementFeeder when an unlock surfaces
    // (GameTiming::ACHIEVEMENT_TOAST_SECONDS) and counted down by RoundEngine::tick.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    game.setRoundStateForTest(RoundState::Cleanup);
    game.setGameSpeedForTest(GameSpeed::Normal);

    poison(game.hudStateForTest()).achievementToastTimer = 4.0f;
    game.advanceTurnState(5.0f);
    REQUIRE(game.hudStateForTest().achievementToastTimer == 0.0f);
}

// ---------------------------------------------------------------------------
// cleared with its partner -- the field has no timer of its own; it is emptied by the same path that
// owns the value it belongs to.
// ---------------------------------------------------------------------------

TEST_CASE("State field reset pendingAchievementName", "[state][reset][A5]")
{
    // cleared with its partner: set by AchievementFeeder when an unlock surfaces, and cleared by
    // RoundEngine::tick in the same branch that expires achievementToastTimer. The name and its lifetime
    // are one pair -- a name with no timer is B2, a banner that never goes away.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    game.setRoundStateForTest(RoundState::Cleanup);
    game.setGameSpeedForTest(GameSpeed::Normal);

    poison(game.hudStateForTest()).pendingAchievementName = "A toast that must not persist";
    poison(game.hudStateForTest()).achievementToastTimer = 4.0f;
    game.advanceTurnState(5.0f);
    REQUIRE(game.hudStateForTest().pendingAchievementName.empty());
}

TEST_CASE("State field reset playerSummaries", "[state][reset][A5]")
{
    // cleared with its partner: HandEvaluator::evaluateHands clears the vector and republishes exactly
    // one line per seat, so a stale longer list cannot survive a round -- the summary overlay indexes
    // playerSummaries[i] and players[i] with the same index (B9), so a divergence is a real crash.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();

    // startNewGame leaves the machine at PlaceBets, which settleRound's driver would not advance, so the
    // case seeds a deterministic one-seat round through the shared helper (the settlement tests' idiom).
    test_support::start_round(game, {test_support::make_card(13, Suit::Spades), test_support::make_card(6, Suit::Hearts),
                                    test_support::make_card(1, Suit::Clubs), test_support::make_card(7, Suit::Diamonds),
                                    test_support::make_card(9, Suit::Clubs), test_support::make_card(9, Suit::Clubs)});

    poison(game.hudStateForTest()).playerSummaries = {"stale one", "stale two", "stale three", "stale four"};
    test_support::settleRound(game);
    REQUIRE(game.hudStateForTest().playerSummaries.size() == game.playersForTest().size());
}

// ---------------------------------------------------------------------------
// dead -- no writer anywhere in the tree. These cases are PLACEHOLDERS, not proofs: they assert only that
// the field sits at its default after a driven session, so the day a real writer appears the case starts
// failing and that round owes a real reset path. The name carries the suffix so the placeholder status is
// visible in the test list rather than only in this comment.
// ---------------------------------------------------------------------------

TEST_CASE("State field reset kellyFraction (dead: no writer)", "[state][reset][A5]")
{
    // dead: no writer. HUDState::kellyFraction is initialised to 0.33 and nothing assigns it; the Kelly
    // stake is computed from a parameter (Game::calculateOptimalBet) rather than from this field.
    // PLACEHOLDER -- see the block comment above.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().kellyFraction == 0.33f);
}

TEST_CASE("State field reset riskSliderDragging (dead: no writer)", "[state][reset][A5]")
{
    // dead: no writer. Nothing sets or clears the drag flag; the risk slider's drag state lives in the
    // input layer. PLACEHOLDER -- see the block comment above.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().riskSliderDragging == false);
}

TEST_CASE("State field reset decksRemaining (dead: no writer)", "[state][reset][A5]")
{
    // dead: no writer. The Hi-Lo calibration divides by decks remaining computed from the live shoe
    // (BasicStrategy::computeTrueCount / BettingHandler), never from this field. PLACEHOLDER.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().decksRemaining == 0);
}

// ---------------------------------------------------------------------------
// the leak this seam caught
// ---------------------------------------------------------------------------

TEST_CASE("State field reset graphView", "[state][reset][A5]")
{
    // THE LEAK: HUDState::graphView is written by exactly one function -- Game::cycleGraphView() -- and
    // cleared by nothing. Game::resetShoeAnalytics() deliberately leaves it (the documented contract is
    // that the view persists across shoes inside one play window), and SessionLifecycle::beginExclusiveSession()
    // -- the single B25 clear site every table-building entry point calls -- did not name it until A5 did.
    // So a second session inherited the first one's session-wide charts.
    //
    // The HUD keeps the same preference per pane (three independent flags set by Game::cycleGraphView
    // through HUD::setAllGraphScope), so resetting one without the other is half a fix: the case asserts
    // all three panes come back to per-shoe too.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();

    REQUIRE(game.graphViewForTest() == HUDState::GraphViewMode::Shoe);

    game.cycleGraphView();
    REQUIRE(game.graphViewForTest() == HUDState::GraphViewMode::Session);   // the write happened
    REQUIRE(game.graphScopeIsSessionForTest(0));
    REQUIRE(game.graphScopeIsSessionForTest(1));
    REQUIRE(game.graphScopeIsSessionForTest(2));

    game.startNewGame();
    REQUIRE(game.graphViewForTest() == HUDState::GraphViewMode::Shoe);      // cleared on session entry
    REQUIRE_FALSE(game.hudGraphScopeIsSessionForTest(0));
    REQUIRE_FALSE(game.hudGraphScopeIsSessionForTest(1));
    REQUIRE_FALSE(game.hudGraphScopeIsSessionForTest(2));
}

// ---------------------------------------------------------------------------
// B5b's new field
// ---------------------------------------------------------------------------

TEST_CASE("State field reset visibleFields", "[state][reset][A5]")
{
    // CLASSIFICATION: written by one path, cleared on session entry -- the same shape as graphView
    // above, and the reason the A5 contract a new HUDState field inherits.
    //
    // WRITER: the Counting drill's display copy. Nothing in Game::updateHUDState (or any of its six
    // sync* writers) ever assigns hudState.visibleFields -- the mask is a property of the COPY a drill
    // builds and hands HUD::update, never of the Game's own state. So the field's only writer is a
    // drill path that sets it to a partial group mask; the Game's own hudState keeps the struct
    // default (all groups visible) for the whole of a career session.
    //
    // CLEAR PATH: the struct default itself. HUDState::visibleFields defaults to allFieldsMask(), and
    // SessionLifecycle::beginExclusiveSession() -- the single B25 clear site every table-building
    // entry point calls, the one that names graphView at src/SessionLifecycle.cpp -- leaves a
    // default-constructed HUDState at that default, so a second session cannot inherit a first one's
    // mask. If a later round ever lets a drill write the Game's OWN hudState, this case is what
    // forces that round to name the clear too.
    test_support::IsolatedHome home("state-reset");
    Game game(true);
    game.startNewGame();

    // The field sits at its struct default -- every group visible -- so ordinary play is bit-for-bit
    // unchanged and the existing renderer draws everything it is told.
    REQUIRE(game.hudStateForTest().visibleFields == allFieldsMask());

    // Drive real play: the mask is not one of the six sync* writers, so a driven session must not
    // blank anything. The count and the money are both still populated -- "hide" is never "don't
    // compute" (the idea's gotcha), and the mask never silently opts a session out of showing it.
    game.startTestRound();
    game.nextRoundForTest();
    game.confirmBet();
    game.stand();
    game.updateHUDStateForTest();
    REQUIRE(game.hudStateForTest().visibleFields == allFieldsMask());
    REQUIRE(game.hudStateForTest().bankroll == game.testPlayer(0).getBankroll());

    // A second session entry: the field comes back at the default, so a previous session's mask
    // cannot leak into this one.
    game.startNewGame();
    REQUIRE(game.hudStateForTest().visibleFields == allFieldsMask());
}