#include "RoundEngine.hpp"
#include "BasicStrategy.hpp"
#include "Game.hpp"
#include "Logger.hpp"

// State-machine step moved from Game::update(); every access below is qualified with the
// passed-in `game` because those members/methods are private to Game; Game grants RoundEngine
// friendship so this direct access compiles and behaves identically.

void RoundEngine::tick(float deltaTime, Game& game)
{
    // Shared timer countdown for the three HUD timers.
    game.tickTimer(game.hudState.summaryTimer, deltaTime);
    game.tickTimer(game.hudState.afterHandTimer, deltaTime);
    game.tickTimer(game.hudState.afterShoeTimer, deltaTime);
    // Achievement toast: tick its lifetime alongside the other HUD timers and clear the popup once it
    // elapses so a never-cleared banner cannot persist across rounds (B2).
    //
    // B6b (IDEAS.md #7, B6 hard rule 8): the lifetime is now the QUEUE's -- a queue has a real
    // lifetime from nowhere else, and this is the one place that drives it. Only the visible front
    // ages; when its lifetime reaches zero the entry behind it starts its own, so a same-hand pair
    // (an achievement AND a challenge completing together -- the NORMAL case) is readable in turn
    // rather than the first being overwritten by the second, which is the pre-fix single-slot defect
    // this module exists to kill.
    //
    // The legacy pair (hudState.pendingAchievementName + achievementToastTimer) stays working through
    // ONE mirror implementation, Game::syncToastToHud(), shared with the feeder's push site -- the
    // compatibility contract tests/test_achievements.cpp asserts UNTOUCHED. The queue is the source
    // of truth; the legacy fields are a mirror of its front, so neither can drift from the other.
    game.toastQueue.tick(deltaTime);
    game.syncToastToHud();

    // Auto-play: auto-advance past a shoe end. A finished tournament holds here instead so Escape can return to the
    // menu rather than looping into another stage.
    if (game.gameState == GameState::GameOver && GameTiming::isAutoPlaying(game.gameSpeed))
    {
        bool tournamentDone = game.tournamentActive_ && game.tournament && game.tournament->isComplete();
        if (!tournamentDone && game.hudState.afterShoeTimer <= 0.0f)
        {
            // A live tournament stage parked at the shoe end is answered by the STAGE seam, never by the ordinary
            // shoe boundary: startNewShoe() would substitute ShoeMode::Regular at gameRules_.numDecks (src/Game.cpp:1263)
            // and drop the stage's escalated floor back to MINIMUM_BET, so the run would silently leave the tournament.
            // The seam re-opens betting and calls nextRound() itself, so no second nextRound() is added here.
            if (game.canAdvanceTournamentStage())
            {
                Logger::info() << "Auto-play: starting the next tournament stage.";
                game.startNextTournamentStage();
            }
            else
            {
                Logger::info() << "Auto-play: starting new shoe.";
                // startNewShoe() is the shared shoe boundary: it rebuilds + shuffles the shoe, starts a fresh shoe
                // record, and runs resetShoeAnalytics() (shoeGeneration++, clears the bankroll/edge series, re-seeds the
                // running count for the active style). This path used to hand-roll only part of that: it left the edge
                // series and the recalibration signal untouched
                // the previous shoe's drift instead of returning to baseline.
                game.startNewShoe();
                game.nextRound();
            }
        }
    }

    // Auto-play: auto-bet with Kelly strategy
    if (game.roundState == RoundState::PlaceBets && GameTiming::isAutoPlaying(game.gameSpeed))
    {
        float tc = game.activeTrueCount();
        // The wager is priced at the ACTIVE floor, not at the table constant: a tournament
        // escalates the minimum every stage (Game::activeMinBet reads minBetForStage(currentStage())),
        // and Game::confirmBet refuses anything below that same floor -- so a wager pinned to
        // Constants::MINIMUM_BET is refused from stage 2 on and the round never leaves PlaceBets.
        // clampBet returns max(minBet, ...), so the auto-wager is >= the stage minimum at every
        // stage, and ordinary play is byte-identical because activeMinBet() == MINIMUM_BET outside
        // a tournament (src/Game.cpp:2109-2116).
        int optimal = game.calculateOptimalBet(tc, GameConfig::KELLY_FRACTION, game.players[0].getBankroll(),
                                               game.activeMinBet(), Constants::MAXIMUM_BET);
        game.players[0].hands[0].setBet(optimal);
        Logger::info() << "Auto-play betting " << optimal << " (TC=" << tc << ")";
        game.confirmBet();
    }

    if (game.roundState == RoundState::OfferInsurance)
    {
        game.offerInsurance();
    }

    if (game.roundState == RoundState::PlayerTurn)
    {
        // Check if all players are done (check ALL hands, not just current)
        bool allDone = true;
        for (auto& p : game.players)
        {
            // Skip players who didn't bet
            if (p.hands[0].getBet() == 0)
                continue;

            for (auto& hand : p.hands)
            {
                if (!hand.isFinished())
                {
                    allDone = false;
                    break;
                }
            }
            if (!allDone)
                break;
        }
        if (allDone)
        {
            game.roundState = RoundState::DealerTurn;
            return;
        }

        // Advance active player to next unfinished hand or next player
        while (game.activePlayerIndex < game.players.size())
        {
            auto& p = game.players[game.activePlayerIndex];
            // Skip players who didn't bet (sitting out)
            if (p.hands[0].getBet() == 0)
            {
                ++game.activePlayerIndex;
                continue;
            }
            // Skip finished hands
            while (p.currentHand < p.hands.size() && p.hands[p.currentHand].isFinished())
            {
                ++p.currentHand;
            }
            // If this player has unfinished hands, process them
            if (p.currentHand < p.hands.size())
            {
                break;
            }
            ++game.activePlayerIndex; // next player
        }

        if (game.activePlayerIndex >= game.players.size())
        {
            game.roundState = RoundState::DealerTurn;
            return;
        }

        auto& p = game.players[game.activePlayerIndex];

        // Each split hand must reach two cards before it stands; a split ace takes exactly one more card
        // then auto-finishes unless the rules allow re-splitting aces.
        if (p.hands[p.currentHand].size() == 1)
        {
            game.dealCardToPlayer(p.hands[p.currentHand]);
            if (p.hands[p.currentHand].isSplitAce())
            {
                // Re-split only when permitted and another split slot is open. the resplit-aces
                // flag and max-hand cap come from the live ruleset (RoundEngine is a friend of Game)
                // affect re-split eligibility immediately; defaults preserve current behaviour.
                // Unlimited cap (< 0) always leaves another split slot open for re-splitting aces.
                bool resplitCapOpen = game.gameRules_.maxSplitHands < 0 ||
                                      p.hands.size() < game.gameRules_.maxSplitHands;
                bool canResplit = game.gameRules_.resplitAcesAllowed &&
                                  p.hands[p.currentHand].canSplit() &&
                                  resplitCapOpen;
                if (!canResplit)
                {
                    p.hands[p.currentHand].setFinished(true);
                }
            }
        }

        if (game.activePlayerIndex > 0 || GameTiming::isAutoPlaying(game.gameSpeed))
        {
            // NPC pacing is taken from the single timing table (GameTiming), keyed by the selected speed, so
            // it can't drift apart from the dealer/feedback timings tuned in the same place.
            // D5b: while a tournament is live, NPC pacing comes from the RUN's own
            // tempo -- a separate stored value on the tournament, not a GameSpeed
            // value. NPC pacing ONLY: the dealer reveal, the summary overlay and the
            // deal-animation scale stay keyed to gameSpeed below.
            if (game.tournamentActive_ && game.tournament)
                game.npcActionDelay = game.tournament->tournamentSpeedDelay(game.tournament->tournamentSpeed());
            else if (game.gameSpeed == GameSpeed::Gamer)
                game.npcActionDelay = GameTiming::gamerStepInterval(game.refreshRateHz);
            else
                game.npcActionDelay = GameTiming::npcActionDelay(game.gameSpeed);

            // Use timer to delay NPC actions
            game.npcActionTimer -= deltaTime;
            if (game.npcActionTimer <= 0.0f)
            {
                game.npcTakeTurn();
                game.npcActionTimer = game.npcActionDelay;
            }
        }
        else
        {
            // Human player - no delay
            game.npcActionTimer = game.npcActionDelay;
        }
    }

    if (game.roundState == RoundState::DealerTurn)
    {
        game.dealerTurn();
    }

    if (game.roundState == RoundState::Cleanup && GameTiming::isAutoPlaying(game.gameSpeed))
    {
        if (game.gameState != GameState::GameOver && game.hudState.afterHandTimer <= 0.0f)
        {
            game.nextRound();
        }
    }
}
