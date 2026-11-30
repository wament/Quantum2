#include <catch2/catch_all.hpp>
#include "test_support.hpp"

#include "Game.hpp"
#include "InputHandler.hpp"
#include "LayoutDump.hpp"

#include <Constants.hpp>
#include <Card.hpp>
#include <Hand.hpp>
#include <BasicStrategy.hpp>
#include <Tournament.hpp>

#include <sstream>

// D5a: the per-speed table is printed to stdout (the precedent is
// tests/test_challenge_special.cpp:233, which prints its table the same way) because
// Catch2's INFO only reaches the console for FAILING assertions, and the table has to
// survive in the ctest output whether the case is red or green.
#include <iostream>

// ---------------------------------------------------------------------------
// Tournament mode (Feature): the rules controller + AI strategy are tested headless-first against an injected shoe,
// mirroring test_strategy_trainer.cpp. All pure-logic cases run over the Graphics-only Blackjack2Tests binary with no SFML.
// Game-integration cases then confirm the shared play path runs under tournament rules.
// ---------------------------------------------------------------------------

using namespace BasicStrategy;

namespace
{
    // Build a two-card hand from (value,suit) pairs for the advisor tests.
    Hand makeHand(int v0, int s0, int v1, int s1)
    {
        Hand h;
        h.addCard(test_support::make_card(v0, static_cast<Suit>(s0)));
        h.addCard(test_support::make_card(v1, static_cast<Suit>(s1)));
        return h;
    }
}

TEST_CASE("Tournament: config defaults are a six-stage tournament of four-deck shoes", "[Tournament][Setup]")
{
    Tournament t;
    Tournament::TournamentConfig cfg; // all defaults
    t.start(cfg);

    CHECK(t.stages() == 6);
    CHECK(t.decksPerShoe() == 4);
    // stage-1 minimum is ten, growing five units per stage across the six stages (10,15,20,25,30,35).
    for (int s = 1; s <= 6; ++s)
        CHECK(t.minBetForStageForTest(s) == 10 + (s - 1) * 5);
    CHECK(!t.isCompleteForTest());
    CHECK(t.currentStageForTest() == 1);
}

TEST_CASE("Tournament: min bet escalates per stage and clamps outside the range", "[Tournament][Betting]")
{
    Tournament t;
    Tournament::TournamentConfig cfg;
    cfg.stages = 4;
    cfg.minBetStage1 = 20;
    cfg.minBetGrowth = 7;   // 20, 27, 34, 41
    t.start(cfg);

    CHECK(t.minBetForStageForTest(1) == 20);
    CHECK(t.minBetForStageForTest(2) == 27);
    CHECK(t.minBetForStageForTest(4) == 41);
    // clamps: below range -> stage-1 minimum; past the end -> final stage's minimum.
    CHECK(t.minBetForStageForTest(0) == 20);
    CHECK(t.minBetForStageForTest(99) == 41);
}

TEST_CASE("Tournament: advancing through every stage completes it, then holds", "[Tournament][Stages]")
{
    Tournament t;
    Tournament::TournamentConfig cfg;
    cfg.stages = 3;
    t.start(cfg);

    CHECK(t.advanceStage() == true);   // -> stage 2 (another remains)
    CHECK(t.currentStageForTest() == 2);
    CHECK(t.advanceStage() == true);   // -> stage 3 (the final stage)
    CHECK(t.currentStageForTest() == 3);
    CHECK(t.advanceStage() == false);  // final stage run out -> tournament complete
    CHECK(t.isCompleteForTest());
    CHECK(t.shoesPlayedForTest() == 3);

    // Staying on the completed tournament is a no-op.
    CHECK(t.advanceStage() == false);
}

TEST_CASE("Tournament: AI opponents split tens and double any hard eight, else follow basic strategy", "[Tournament][Strategy]")
{
    Tournament t;
    Tournament::TournamentConfig cfg;
    t.start(cfg);

    // Always split tens (a hard 20) against ANY dealer up-card.
    auto tens = makeHand(10, 0, 10, 1);   // two ten-value cards
    CHECK(t.aiAdvice(tens, test_support::make_card(6, Suit::Spades)) == 'P');
    CHECK(t.aiAdvice(tens, test_support::make_card(11, Suit::Clubs)) == 'P'); // vs an ace too

    // Always double a hard eight, regardless of the dealer.
    auto eight = makeHand(5, 0, 3, 1);    // hard 8, not a pair
    CHECK(t.aiAdvice(eight, test_support::make_card(6, Suit::Spades)) == 'D');
    CHECK(t.aiAdvice(eight, test_support::make_card(10, Suit::Clubs)) == 'D');

    // Every other hand follows ordinary basic strategy unchanged: compare directly for the same parameters.
    auto sixteen = makeHand(10, 2, 6, 3); // hard 16
    Card up = test_support::make_card(6, Suit::Hearts);
    bool isPair = sixteen.size() == 2 &&
                  sixteen.getCard(0).getBlackjackValue() == sixteen.getCard(1).getBlackjackValue();
    int pairValue = isPair ? sixteen.getCard(0).getBlackjackValue() : 0;
    CHECK(t.aiAdvice(sixteen, up) ==
          getRecommendedAction(sixteen.getValue(), up.getBlackjackValue(), sixteen.isSoft(), isPair, pairValue));

    // Sanity: the plain advisor itself does NOT split tens and does not double a hard eight vs a 7 (so the override is real).
    CHECK(getRecommendedAction(20, 6, false, true, 10) != 'P');
    CHECK(getRecommendedAction(8, 7, false, false, 0) != 'D');
}

TEST_CASE("Tournament: leaderboard ranks by bankroll descending with stable ties", "[Tournament][Leaderboard]")
{
    Tournament t;
    std::vector<std::string> names = {"Alice", "Bob", "Carol", "Dan"};
    std::vector<int> chips = {1000, 2500, 2500, 500};

    auto order = t.rankOrder(names, chips);

    // Richest first: Bob and Carol (tie) keep original order, then Alice, then Dan.
    CHECK(order.size() == 4);
    CHECK(order[0] == 1);   // Bob
    CHECK(order[1] == 2);   // Carol (stable tie with Bob)
    CHECK(order[2] == 0);   // Alice
    CHECK(order[3] == 3);   // Dan
    // The winner is the first ranked seat.
    CHECK(names[order.front()] == "Bob");
}

// ---------------------------------------------------------------------------
// Game integration: the shared play path runs under tournament rules (equal chips, escalating stage minimum, human acts).
// ---------------------------------------------------------------------------

TEST_CASE("Tournament game: builds an equal-chip table under active tournament rules", "[Tournament][Game]")
{
    test_support::IsolatedHome home("tournament");   // B17: hermetic HOME (see test_support.hpp)
    Game game(true);  // headless: no window/assets/replay/HUD, pure game state only
    Tournament::TournamentConfig cfg;
    cfg.stages = 6;
    cfg.startingChips = 2000;
    cfg.minBetStage1 = 25;
    cfg.minBetGrowth = 5;

    game.startTournamentSession(cfg);

    REQUIRE(game.getAppModeForTest() == AppMode::Tournament);
    REQUIRE(game.tournamentActiveForTest());
    REQUIRE(game.currentTournamentStageForTest() == 1);

    auto& seats = game.playersForTest();
    REQUIRE(seats.size() >= 2);                 // human + at least one opponent to beat
    for (auto& p : seats)
        CHECK(p.getBankroll() == cfg.startingChips);   // equal starting chips for every seat

    // The stage-1 minimum bet is enforced as the betting floor for this run.
    REQUIRE(game.activeMinBet() == 25);
}

namespace
{
    // A finished stage shoe, stamped Tournament -- what dealerTurn captures at the boundary.
    ShoeRecord makeStageShoe(int bankrollAtShoeEnd, int handsWon, int rounds)
    {
        ShoeRecord shoe;
        shoe.mode = ShoeMode::Tournament;
        shoe.bankrollAtShoeEnd = bankrollAtShoeEnd;
        shoe.completed = true;
        for (int r = 0; r < rounds; ++r)
        {
            RoundRecord round;
            round.timestamp = 1000 + r;
            for (int i = 0; i < handsWon; ++i)
            {
                HandOutcome hand;
                hand.playerIndex = 0;
                hand.won = true;
                hand.wager = 10;
                hand.payout = 20;
                round.playerHands.push_back(hand);
            }
            shoe.rounds.push_back(round);
        }
        return shoe;
    }
}

// The tournament's ONLY durable write, and the producer this change adds. The seat is ephemeral
// (setPersistable(false)), so without commitTournamentShoe a run records nothing at all -- and with a
// router that falls through, a run would silently rewrite the player's career. Both directions.
TEST_CASE("Tournament: a stage shoe is recorded on the career file and never touches career stats", "[Tournament][Session]")
{
    test_support::IsolatedHome home("tournament_record");   // B17: hermetic HOME
    const std::string path = Player::savePath();

    // A real career profile to protect: a bankroll and one completed career shoe.
    {
        PlayerProfile seed("Career");
        seed.setBankroll(7777);
        RoundRecord round;
        round.timestamp = 1;
        HandOutcome hand;
        hand.playerIndex = 0;
        hand.won = true;
        hand.wager = 10;
        hand.payout = 20;
        round.playerHands.push_back(hand);
        seed.addRoundRecord(round);
        ShoeRecord meta;
        meta.mode = ShoeMode::Regular;
        meta.bankrollAtShoeEnd = 1500;
        seed.addShoeRecord(meta);
        seed.save(path);
    }

    Game game(true);   // headless
    Tournament::TournamentConfig cfg;
    cfg.stages = 2;
    game.startTournamentSession(cfg);

    // Stage 1 runs out: the shoe is booked on disk and the run advances to stage 2.
    game.finishTournamentShoeForTest(makeStageShoe(2400, 9, 2));

    {
        const PlayerProfile after = PlayerProfile::load(path);
        REQUIRE(after.getTournamentShoes().size() == 1);
        CHECK(after.getTournamentShoes()[0].mode == ShoeMode::Tournament);
        CHECK(after.getTournamentShoes()[0].bankrollAtShoeEnd == 2400);
        CHECK(after.tournamentModeStats().shoesPlayed == 1);
        CHECK(after.tournamentModeStats().bestBankroll == 2400);
        CHECK(after.tournamentModeStats().mostHandsWon == 18);   // 2 rounds x 9, per-SHOE total
        CHECK(after.tournamentModeStats().bestFinish == 1);      // the stage that just ran out
        CHECK(after.tournamentsCompleted == 0);                  // stage 2 remains

        // THE invariant: the career half is untouched by the run.
        CHECK(after.getBankroll() == 7777);
        REQUIRE(after.getLongHistory().size() == 1);
        CHECK(after.getLongHistory()[0].mode == ShoeMode::Regular);
        CHECK(after.applyRollup().wins == 1);
        CHECK(after.getDailyShoes().empty());
    }

    // The final stage runs out: recorded, the peak from stage 1 survives, and the run counts complete.
    game.finishTournamentShoeForTest(makeStageShoe(3100, 4, 1));

    const PlayerProfile after = PlayerProfile::load(path);
    CHECK(after.getTournamentShoes().size() == 2);
    CHECK(after.tournamentModeStats().shoesPlayed == 2);
    CHECK(after.tournamentModeStats().bestBankroll == 3100);
    CHECK(after.tournamentModeStats().mostHandsWon == 18);   // stage 1's peak survived stage 2
    CHECK(after.tournamentModeStats().bestFinish == 2);
    CHECK(after.tournamentsCompleted == 1);
    CHECK(after.getBankroll() == 7777);
    REQUIRE(after.getLongHistory().size() == 1);
    CHECK(after.applyRollup().wins == 1);
}

// ---------------------------------------------------------------------------
// C4b: the stage seam. A finished stage must START the next one -- the named
// entry point Game::startNextTournamentStage(), fired at the shoe end, plus the
// operator's visible key (N) that re-fires the same seam from a parked table.
// Every case name starts with `Tournament:stage:` so `ctest -R "Tournament:stage:"`
// RUNS them (a `[Tournament]` tag alone would not match).
// ---------------------------------------------------------------------------

namespace
{
    // A short deterministic stage shoe. Game::setDeck reverses into deal order and
    // Deck::draw() pops the BACK, so this vector reads as the cards are dealt; the
    // cut card sits at deal index `cutAtDealIndex` with a full shoe behind it, so
    // the boundary fires after a handful of rounds instead of after 183 cards.
    std::vector<Card> stageShoe(int cutAtDealIndex)
    {
        std::vector<Card> cards;
        for (int i = 0; i < 200; ++i)
        {
            if (i == cutAtDealIndex)
            {
                cards.push_back(test_support::make_card(Constants::CUT_CARD_VALUE, static_cast<Suit>(0)));
                continue;
            }
            cards.push_back(test_support::make_card(4 + (i % 6), static_cast<Suit>(i % 4)));
        }
        return cards;
    }

    // Deal real rounds through the shared machine until the shoe's cut card ends
    // the stage. The stage boundary is detected by the stage counter MOVING (the
    // seam re-opens the table in the same call, so gameState reads Started again
    // right after it) -- or by the run completing. Returns the rounds played.
    int playStageToCutCard(Game& game, int maxRounds)
    {
        const int stageAtStart = game.currentTournamentStageForTest();
        for (int r = 0; r < maxRounds; ++r)
        {
            game.nextRoundForTest();
            game.confirmBet();
            game.stand();
            test_support::settleRound(game);
            if (game.currentTournamentStageForTest() != stageAtStart || game.isTournamentCompleteForTest())
                return r + 1;
        }
        return maxRounds;
    }

    // Keep crossing stage boundaries until the run ends. Returns the number of
    // stage shoes that ran out, so the case can name how many stages it played.
    int playEveryStageToTheEnd(Game& game, int maxRounds)
    {
        int boundaries = 0;
        while (!game.isTournamentCompleteForTest() && boundaries < 8)
        {
            const int played = playStageToCutCard(game, maxRounds);
            if (played == 0)
                break;
            ++boundaries;
            if (game.currentTournamentStageForTest() == 0)
                break;
        }
        return boundaries;
    }

    // Park the table at the shoe end: what the operator is left staring at when a
    // stage's shoe has run out and the next one has not been dealt. The stage
    // counter has already moved (the machine booked the shoe); only the TABLE is
    // parked -- gameState GameOver, roundState Cleanup, no new shoe.
    void parkTableAtShoeEnd(Game& game)
    {
        game.setRoundStateForTest(RoundState::Cleanup);
        game.setGameSpeedForTest(GameSpeed::Normal);
        game.setGameStateForTest(GameState::GameOver);
    }

    // A synthetic KeyPressed event, the SFML-3 recipe tests/test_practice_chooser.cpp uses.
    sf::Event keyEvent(sf::Keyboard::Key code)
    {
        sf::Event::KeyPressed kp;
        kp.code = code;
        return sf::Event(kp);
    }
}

TEST_CASE("Tournament:stage: a seeded headless tournament reaches stage 2 at the shoe end, not GameOver",
          "[Tournament][stage]")
{
    test_support::IsolatedHome home("stage-seam");   // B17: hermetic HOME
    Game game(true);                                 // headless: state only
    Tournament::TournamentConfig cfg;
    cfg.stages = 2;
    cfg.decksPerShoe = 4;
    cfg.minBetStage1 = 10;
    cfg.minBetGrowth = 5;

    game.startTournamentSession(cfg);
    REQUIRE(game.tournamentActiveForTest());
    REQUIRE(game.currentTournamentStageForTest() == 1);
    REQUIRE(game.activeMinBet() == 10);

    // A deterministic stage-1 shoe through the real seam: the cut card sits at deal
    // index 45 with a full shoe behind it, so the boundary fires after a few rounds.
    game.setDeck(stageShoe(45));
    const int rounds = playStageToCutCard(game, 40);
    INFO("stage 1 rounds dealt before the cut card: " << rounds);
    INFO("deck size after the injected shoe: " << game.deckSizeForTest());

    // THE seam: the shoe end must START stage 2, not park the table.
    REQUIRE(game.currentTournamentStageForTest() == 2);
    REQUIRE(game.gameStateForTest() == GameState::Started);
    REQUIRE(game.roundStateForTest() == RoundState::PlaceBets);
    CHECK_FALSE(game.gameStateForTest() == GameState::GameOver);
    CHECK_FALSE(game.isTournamentCompleteForTest());
    // A fresh four-deck shoe (208 cards + the cut card), not the stage-1 shoe.
    CHECK(game.deckSizeForTest() == 4 * 52 + 1);
    CHECK(game.currentShoeRecordForTest().mode == ShoeMode::Tournament);
    CHECK(game.currentShoeRecordForTest().shoeDecks == 4);
    CHECK(game.currentShoeRecordForTest().shuffleSeed != 0);
    CHECK(game.currentShoeRecordForTest().shoeCardCount == 4 * 52 + 1);
}

TEST_CASE("Tournament:stage: stage 2's escalated minimum bet is in force for the next hand",
          "[Tournament][stage]")
{
    test_support::IsolatedHome home("stage-minbet");
    Game game(true);
    Tournament::TournamentConfig cfg;
    cfg.stages = 2;
    cfg.decksPerShoe = 4;
    cfg.minBetStage1 = 10;
    cfg.minBetGrowth = 5;

    game.startTournamentSession(cfg);
    game.setDeck(stageShoe(45));
    playStageToCutCard(game, 40);

    // The escalated floor is what betting reads for the NEXT hand, not the old one.
    REQUIRE(game.currentTournamentStageForTest() == 2);
    REQUIRE(game.activeMinBet() == 15);
    REQUIRE(game.gameStateForTest() == GameState::Started);
    REQUIRE(game.roundStateForTest() == RoundState::PlaceBets);
    // The seat is re-opened AT the new minimum, so the next hand is legal at once.
    REQUIRE(game.testHand(0, 0).getBet() == 15);
    INFO("stage 2 minimum bet in force: " << game.activeMinBet());
}

TEST_CASE("Tournament:stage: the stage banner names the next-stage control and the key",
          "[Tournament][stage]")
{
    Game game(true);
    Tournament::TournamentConfig cfg;
    cfg.stages = 2;
    cfg.decksPerShoe = 4;
    cfg.minBetStage1 = 10;
    cfg.minBetGrowth = 5;
    game.startTournamentSession(cfg);
    game.setDeck(stageShoe(45));
    playStageToCutCard(game, 40);
    REQUIRE(game.currentTournamentStageForTest() == 2);

    // The drawn strings come from ONE pure accessor -- no window, no SFML type --
    // so the screen, the layout dump and this case cannot drift apart (rule 7).
    const std::vector<std::string> lines = game.tournamentScreenLines();
    REQUIRE(lines.size() == 3);
    CHECK(lines[0] == "TOURNAMENT");
    CHECK(lines[1] == "Stage 2 of 2   |   Stage min bet: 15");
    // THE control the operator asked for: the key is named on the screen.
    CHECK(lines[2] == "N: start the next stage");
    INFO("banner lines: [" << lines[0] << "] [" << lines[1] << "] [" << lines[2] << "]");
    // ASCII only (U13).
    for (const std::string& line : lines)
        for (const char c : line)
        {
            CHECK(c >= 0x20);
            CHECK(c <= 0x7E);
        }
}

TEST_CASE("Tournament:stage: the operator's key starts the next stage from the parked table",
          "[Tournament][stage]")
{
    test_support::IsolatedHome home("stage-key");
    Game game(true);
    Tournament::TournamentConfig cfg;
    cfg.stages = 2;
    cfg.decksPerShoe = 4;
    cfg.minBetStage1 = 10;
    cfg.minBetGrowth = 5;
    game.startTournamentSession(cfg);

    // Park the table at the shoe end WITHOUT starting a stage -- the pre-fix state
    // the operator was left staring at. The run is live (not complete), so the
    // leaderboard is not up and nothing else is bound to the table.
    // First book the stage-1 shoe through the real boundary recorder: the machine
    // moves to stage 2, but the TABLE stays parked (the seam's live-stage guard means
    // it deals no shoe while one is already running) -- exactly what the operator saw.
    game.finishTournamentShoeForTest(makeStageShoe(1000, 1, 1));
    parkTableAtShoeEnd(game);
    REQUIRE(game.gameStateForTest() == GameState::GameOver);
    // The machine booked the stage-1 shoe and moved on; only the TABLE is parked -- the
    // helper's own contract. The key's job is to make that parked table playable again.
    REQUIRE(game.currentTournamentStageForTest() == 2);
    CHECK_FALSE(game.isTournamentCompleteForTest());

    InputHandler input(game);
    input.processTournamentEvents(keyEvent(sf::Keyboard::Key::N));

    // The key re-fires the SAME seam: a fresh stage-2 shoe, betting re-opened.
    REQUIRE(game.currentTournamentStageForTest() == 2);
    REQUIRE(game.gameStateForTest() == GameState::Started);
    REQUIRE(game.roundStateForTest() == RoundState::PlaceBets);
    REQUIRE(game.activeMinBet() == 15);
    CHECK(game.deckSizeForTest() == 4 * 52 + 1);

    // The key is one case, one key: Escape still leaves to the menu (the shared
    // returnToMainMenu collapse test_input_return_to_main_menu.cpp asserts).
    input.processTournamentEvents(keyEvent(sf::Keyboard::Key::Escape));
    REQUIRE(game.getAppModeForTest() == AppMode::MainMenu);
}

TEST_CASE("Tournament:stage: the final stage ends the run with the leaderboard",
          "[Tournament][stage]")
{
    test_support::IsolatedHome home("stage-final");
    Game game(true);
    Tournament::TournamentConfig cfg;
    cfg.stages = 2;
    cfg.decksPerShoe = 4;
    cfg.minBetStage1 = 10;
    cfg.minBetGrowth = 5;
    game.startTournamentSession(cfg);

    // Stage 1 -> stage 2 through the seam, then the final stage runs out.
    game.setDeck(stageShoe(45));
    playStageToCutCard(game, 40);
    REQUIRE(game.currentTournamentStageForTest() == 2);
    REQUIRE(game.activeMinBet() == 15);
    playStageToCutCard(game, 40);

    // The run ENDS: the machine says complete, and the renderer's dispatch key
    // (GameRenderer.cpp:149-152, `g.tournament->isComplete()`) is therefore true,
    // so drawTournamentLeaderboard is drawn and the banner is not.
    REQUIRE(game.isTournamentCompleteForTest());
    CHECK(game.currentTournamentStageForTest() == 2);
    CHECK(game.tournamentScreenLines().empty());
    // The final stage does NOT deal a third shoe: the seam bails out once complete.
    const int cardsLeft = game.deckSizeForTest();
    game.startNextTournamentStageForTest();
    CHECK(game.deckSizeForTest() == cardsLeft);
    CHECK(game.currentTournamentStageForTest() == 2);
    INFO("final stage: complete=" << game.isTournamentCompleteForTest()
         << ", stage=" << game.currentTournamentStageForTest());
}

TEST_CASE("Tournament:stage: one shoe record per stage, career stats unmoved",
          "[Tournament][stage]")
{
    test_support::IsolatedHome home("stage-record");
    const std::string path = Player::savePath();

    // A real career profile to protect: a bankroll and one completed career shoe.
    {
        PlayerProfile seed("Career");
        seed.setBankroll(7777);
        RoundRecord round;
        round.timestamp = 1;
        HandOutcome hand;
        hand.playerIndex = 0;
        hand.won = true;
        hand.wager = 10;
        hand.payout = 20;
        round.playerHands.push_back(hand);
        seed.addRoundRecord(round);
        ShoeRecord meta;
        meta.mode = ShoeMode::Regular;
        meta.bankrollAtShoeEnd = 1500;
        seed.addShoeRecord(meta);
        seed.save(path);
    }

    // A FULL two-stage run driven through the real machine, so the boundary -- and
    // with it the run's ONLY durable write, sessionLifecycle_.commitTournamentShoe --
    // is reached the way play reaches it, not through a hand-built record.
    Game game(true);
    Tournament::TournamentConfig cfg;
    cfg.stages = 2;
    cfg.decksPerShoe = 4;
    cfg.minBetStage1 = 10;
    cfg.minBetGrowth = 5;
    game.startTournamentSession(cfg);
    game.setDeck(stageShoe(45));
    playStageToCutCard(game, 40);
    REQUIRE(game.currentTournamentStageForTest() == 2);
    game.setDeck(stageShoe(45));
    playStageToCutCard(game, 40);
    REQUIRE(game.isTournamentCompleteForTest());

    const PlayerProfile after = PlayerProfile::load(path);
    // One record per stage, both tagged Tournament.
    REQUIRE(after.getTournamentShoes().size() == 2);
    CHECK(after.getTournamentShoes()[0].mode == ShoeMode::Tournament);
    CHECK(after.getTournamentShoes()[1].mode == ShoeMode::Tournament);
    CHECK(after.tournamentModeStats().shoesPlayed == 2);
    // The run counts complete EXACTLY once -- on the final stage only.
    REQUIRE(after.tournamentsCompleted == 1);
    INFO("tournament shoes recorded: " << after.getTournamentShoes().size()
         << ", runs completed: " << after.tournamentsCompleted);

    // THE invariant: the career half is untouched by the run.
    CHECK(after.getBankroll() == 7777);
    REQUIRE(after.getLongHistory().size() == 1);
    CHECK(after.getLongHistory()[0].mode == ShoeMode::Regular);
    CHECK(after.applyRollup().wins == 1);
    CHECK(after.getDailyShoes().empty());
}

TEST_CASE("Tournament:stage: the next-stage control's label resolves by name from the layout dump",
          "[Tournament][stage]")
{
    // The harness's handle on the tournament screen: the four slots the renderer
    // draws are emitted BY NAME, in world units, so a visual check never guesses a
    // pixel (tools/visual_check/README.md rule 2).
    const std::string base = layoutdump::dump(1600.f, 900.f);
    const std::string wide = layoutdump::dump(1600.f, 1800.f);

    auto rowsOf = [](const std::string& text, const std::string& name) {
        std::vector<std::pair<std::string, float>> out;
        std::istringstream in(text);
        std::string line;
        while (std::getline(in, line))
        {
            if (line.empty())
                continue;
            std::istringstream cols(line);
            std::string section;
            std::string index;
            std::string key;
            std::string y;
            if (!(std::getline(cols, section, '\t') && std::getline(cols, index, '\t') &&
                  std::getline(cols, key, '\t') && std::getline(cols, y)))
                continue;
            if (section == name)
                out.push_back({key, std::stof(y)});
        }
        return out;
    };

    const auto baseRows = rowsOf(base, "tournament");
    const auto wideRows = rowsOf(wide, "tournament");
    REQUIRE(baseRows.size() == 5);
    REQUIRE(wideRows.size() == 5);

    // Every slot resolves BY NAME, and the existing sections stay intact.
    for (const std::string& key : {"banner", "stage", "nextstage", "leaderboard"})
    {
        bool found = false;
        for (const auto& row : baseRows)
            found = found || row.first == key;
        CHECK(found);
        INFO("tournament slot '" << key << "' resolves in the dump");
    }
    CHECK(rowsOf(base, "main").size() > 0);
    CHECK(rowsOf(base, "simlab").size() > 0);

    // World units: doubling the view height doubles every y -- the screen reflows.
    for (std::size_t i = 0; i < baseRows.size(); ++i)
    {
        CHECK(baseRows[i].first == wideRows[i].first);
        CHECK(wideRows[i].second == Catch::Approx(baseRows[i].second * 2.0f).margin(0.01));
        INFO("slot " << baseRows[i].first << ": y " << baseRows[i].second << " -> " << wideRows[i].second);
    }
}

// ---------------------------------------------------------------------------
// D5a: the stage boundary at EVERY game speed. C4b landed the seam and its cases are
// green at Normal (manual play), but the operator still cannot advance when the table
// is on AutoPlay/Hyper/Gamer. The measured gate is RoundEngine::tick's autoplay
// auto-bet block pricing the human wager with Constants::MINIMUM_BET while
// Game::confirmBet refuses anything below Game::activeMinBet() -- the stage-2 floor
// (15) therefore refuses the 10-unit auto-wager and the round stays parked in
// PlaceBets. Every case name starts with `Tournament:stage2:` so
// `ctest -R "Tournament:stage2:"` RUNS them.
// ---------------------------------------------------------------------------

namespace
{
    // The four speeds the operator can be sitting in: Normal (manual, the shipped
    // driver) plus the three continuous-autoplay tiers GameTiming::isAutoPlaying
    // names.
    constexpr GameSpeed stageSpeeds[] = {GameSpeed::Normal, GameSpeed::AutoPlay, GameSpeed::Hyper, GameSpeed::Gamer};

    const char* stageSpeedName(GameSpeed speed)
    {
        switch (speed)
        {
        case GameSpeed::Normal:   return "Normal";
        case GameSpeed::AutoPlay: return "AutoPlay";
        case GameSpeed::Hyper:    return "Hyper";
        case GameSpeed::Gamer:    return "Gamer";
        default:                  return "other";
        }
    }

    // The round-state name for the per-speed table (the enum has no operator<<).
    const char* stageRoundStateName(RoundState rs)
    {
        switch (rs)
        {
        case RoundState::PlaceBets:      return "PlaceBets";
        case RoundState::OfferInsurance: return "OfferInsurance";
        case RoundState::PlayerTurn:     return "PlayerTurn";
        case RoundState::DealerTurn:     return "DealerTurn";
        case RoundState::Cleanup:        return "Cleanup";
        }
        return "other";
    }

    const char* stageGameStateName(GameState gs)
    {
        switch (gs)
        {
        case GameState::Started:   return "Started";
        case GameState::LastHand:  return "LastHand";
        case GameState::GameOver:  return "GameOver";
        }
        return "other";
    }

    // The stage-1 minimum that lets a run reach the boundary; the stage-2 floor is
    // what the autoplay wager must clear afterwards (minBetGrowth 5 -> 15).
    Tournament::TournamentConfig stageCfg()
    {
        Tournament::TournamentConfig cfg;
        cfg.stages = 2;
        cfg.decksPerShoe = 4;
        cfg.minBetStage1 = 10;
        cfg.minBetGrowth = 5;
        return cfg;
    }

    // Drive the REAL machine (Game::update -> RoundEngine::tick) for at most
    // `maxTicks` frames and report whether the round ever left PlaceBets -- i.e.
    // whether the machine can deal a hand at all without any human input.
    int driveUntilRoundOpens(Game& game, int maxTicks)
    {
        for (int t = 0; t < maxTicks; ++t)
        {
            game.update(100.0f);
            if (game.roundStateForTest() != RoundState::PlaceBets)
                return t + 1;
        }
        return 0;
    }

    // The gate's condition read through the PUBLIC test accessors, so the per-speed
    // table can print it before the named predicate exists; the fourth case asserts
    // Game::canAdvanceTournamentStage() agrees with this reading.
    bool stageGateReached(const Game& game)
    {
        return game.tournamentActiveForTest() && !game.isTournamentCompleteForTest() &&
               game.gameStateForTest() == GameState::GameOver;
    }
}

TEST_CASE("Tournament:stage2: a full autoplay run opens stage 2 and deals its first hand at every autoplay speed",
          "[Tournament][stage2]")
{
    for (const GameSpeed speed : stageSpeeds)
    {
        test_support::IsolatedHome home("stage2-speed");   // B17: hermetic HOME
        Game game(true);                                   // headless: state only
        game.startTournamentSession(stageCfg());
        REQUIRE(game.tournamentActiveForTest());
        REQUIRE(game.currentTournamentStageForTest() == 1);

        // A deterministic stage-1 shoe: the cut card at deal index 45 ends the stage
        // after a handful of rounds, so the boundary is reached through the real
        // machine rather than through a hand-built record.
        game.setDeck(stageShoe(45));
        game.setGameSpeedForTest(speed);
        game.deltaTime = 100.0f;   // the MEMBER the dealer-reveal pacing reads (include/Game.hpp:593)

        // Reach the stage boundary the way play reaches it at this speed. At an
        // autoplay tier the human seat is driven by RoundEngine, so game.update()
        // alone must carry the run to the shoe end; at Normal the autoplay blocks
        // are gated out and the shipped manual driver (the human seat acting) is
        // what reaches the boundary.
        const int stageAtStart = game.currentTournamentStageForTest();
        int ticks = 0;
        if (GameTiming::isAutoPlaying(speed))
        {
            while (ticks < 4000 && game.currentTournamentStageForTest() == stageAtStart && !game.isTournamentCompleteForTest())
            {
                game.update(100.0f);
                ++ticks;
            }
        }
        else
        {
            playStageToCutCard(game, 40);
        }
        INFO("speed " << stageSpeedName(speed) << ": ticks to the stage boundary: " << ticks);

        // THE stage opened: the machine moved on and the TABLE is not parked.
        REQUIRE(game.currentTournamentStageForTest() == 2);
        CHECK(game.gameStateForTest() != GameState::GameOver);
        CHECK(game.activeMinBet() == 15);
        // A real stage shoe, not an ordinary one: a fresh four-deck shoe tagged Tournament.
        CHECK(game.deckSizeForTest() == 4 * 52 + 1);
        CHECK(game.currentShoeRecordForTest().mode == ShoeMode::Tournament);

        // THE machine self-deals at an autoplay speed: the human seat is driven by
        // RoundEngine, so the next hand must open on its own at the STAGE floor.
        // At Normal the human seat acts, so the seat is only required to be legal
        // at the new floor (the shipped `Tournament:stage:` cases prove that half).
        if (GameTiming::isAutoPlaying(speed))
        {
            const int opened = driveUntilRoundOpens(game, 4000);
            CHECK(opened != 0);
            CHECK(game.roundStateForTest() != RoundState::PlaceBets);
            CHECK(game.testHand(0, 0).getBet() >= game.activeMinBet());
        }
        else
        {
            CHECK(game.roundStateForTest() == RoundState::PlaceBets);
            CHECK(game.testHand(0, 0).getBet() >= game.activeMinBet());
        }

        // The per-speed table the report carries: what the machine reached, and the
        // gate that blocked it. `stageGateReached` reads the gate's condition
        // through the public accessors; the fourth case asserts the named predicate
        // agrees with it. The row is emitted as an INFO attached to the assertion
        // below it, so it survives in the ctest output.
        const bool blocked = GameTiming::isAutoPlaying(speed) && game.testHand(0, 0).getBet() < game.activeMinBet();
        INFO("speed " << stageSpeedName(speed)
             << " | stage " << game.currentTournamentStageForTest()
             << " | gameState " << stageGameStateName(game.gameStateForTest())
             << " | roundState " << stageRoundStateName(game.roundStateForTest())
             << " | wager " << game.testHand(0, 0).getBet()
             << " | activeMinBet " << game.activeMinBet()
             << " | canAdvance " << (stageGateReached(game) ? "true" : "false")
             << " | blocking gate "
             << (blocked ? "RoundEngine::tick auto-bet priced below activeMinBet (src/RoundEngine.cpp:52-58)"
                         : "none"));
        // The stage stays 2 for the whole speed row: the run never silently rolls
        // back, and the table is never parked at GameOver.
        CHECK(game.currentTournamentStageForTest() == 2);
        CHECK(game.gameStateForTest() != GameState::GameOver);
    }
}

// The per-speed table the report carries: printed once, in one pass, so the rows
// survive in the ctest output whether the case is red or green (the precedent is
// tests/test_challenge_special.cpp:233, which prints its table to stdout the same
// way). `stageGateReached` reads the gate's condition through the public accessors;
// the fourth case asserts the named predicate agrees with it.
TEST_CASE("Tournament:stage2: the per-speed table names the state reached and the gate that blocked it",
          "[Tournament][stage2]")
{
    for (const GameSpeed speed : stageSpeeds)
    {
        test_support::IsolatedHome home("stage2-table");
        Game game(true);
        game.startTournamentSession(stageCfg());
        game.setDeck(stageShoe(45));
        game.setGameSpeedForTest(speed);
        game.deltaTime = 100.0f;

        const int stageAtStart = game.currentTournamentStageForTest();
        int ticks = 0;
        if (GameTiming::isAutoPlaying(speed))
        {
            while (ticks < 4000 && game.currentTournamentStageForTest() == stageAtStart && !game.isTournamentCompleteForTest())
            {
                game.update(100.0f);
                ++ticks;
            }
        }
        else
        {
            playStageToCutCard(game, 40);
        }

        // Keep ticking: at an autoplay speed the machine must self-deal the next
        // hand; the row records whether it ever left PlaceBets.
        const int opened = driveUntilRoundOpens(game, 4000);

        std::cout << "STAGE-GATE-TABLE " << stageSpeedName(speed) << " | stage "
                  << game.currentTournamentStageForTest() << " | gameState "
                  << stageGameStateName(game.gameStateForTest()) << " | roundState "
                  << stageRoundStateName(game.roundStateForTest()) << " | wager "
                  << game.testHand(0, 0).getBet() << " | activeMinBet "
                  << game.activeMinBet() << " | canAdvance "
                  << (stageGateReached(game) ? "true" : "false")
                  << " | selfDealt " << (opened != 0 ? "true" : "false")
                  << " | blocking gate "
                  << (GameTiming::isAutoPlaying(speed) && game.testHand(0, 0).getBet() < game.activeMinBet()
                           ? "RoundEngine::tick auto-bet priced below activeMinBet (src/RoundEngine.cpp:52-58)"
                           : "none")
                  << "\n";
        CHECK(game.currentTournamentStageForTest() == 2);
    }
}

TEST_CASE("Tournament:stage2: autoplay never converts a parked tournament stage into an ordinary shoe",
          "[Tournament][stage2]")
{
    test_support::IsolatedHome home("stage2-ordinary-shoe");
    Game game(true);
    game.startTournamentSession(stageCfg());

    // Book the stage-1 shoe through the real boundary recorder: the machine moves to
    // stage 2 while a stage is live, so only the TABLE is parked afterwards -- exactly
    // what the operator was left staring at.
    game.finishTournamentShoeForTest(makeStageShoe(1000, 1, 1));
    parkTableAtShoeEnd(game);
    REQUIRE(game.gameStateForTest() == GameState::GameOver);
    REQUIRE(game.currentTournamentStageForTest() == 2);
    CHECK_FALSE(game.isTournamentCompleteForTest());

    game.setGameSpeedForTest(GameSpeed::AutoPlay);
    game.deltaTime = 100.0f;
    // The FIRST tick is the one that answers the parked table: the seam must deal a
    // fresh stage shoe there, so the fresh-shoe assertions are taken at that moment
    // (later ticks deal from it, which is the point of the following loop).
    game.update(100.0f);
    CHECK(game.currentShoeRecordForTest().mode == ShoeMode::Tournament);
    // The seam's own stamped record is the fresh four-deck stage shoe; the deck itself
    // is short only by the cards the SAME tick dealt the first hand (RoundEngine's
    // auto-bet block follows the new-shoe block inside one tick). An ordinary
    // startNewShoe() would stamp ShoeMode::Regular over gameRules_.numDecks = 6 -> 313
    // cards (src/Game.cpp:1263), which fails both of these.
    CHECK(game.currentShoeRecordForTest().shoeDecks == 4);
    CHECK(game.currentShoeRecordForTest().shoeCardCount == 4 * 52 + 1);
    CHECK(game.deckSizeForTest() <= 4 * 52 + 1);
    CHECK(game.activeMinBet() == 15);
    REQUIRE(game.currentTournamentStageForTest() == 2);
    REQUIRE(game.gameStateForTest() == GameState::Started);
    CHECK_FALSE(game.isTournamentCompleteForTest());

    // Keep ticking: the run must stay in the tournament -- never converted into an
    // ordinary ShoeMode::Regular shoe, never rolled back, never parked at GameOver.
    for (int t = 0; t < 8; ++t)
        game.update(100.0f);
    CHECK(game.currentShoeRecordForTest().mode == ShoeMode::Tournament);
    CHECK(game.currentTournamentStageForTest() == 2);
    CHECK(game.activeMinBet() == 15);
    CHECK(game.gameStateForTest() != GameState::GameOver);
    CHECK_FALSE(game.isTournamentCompleteForTest());
}

TEST_CASE("Tournament:stage2: the named stage gate is true at the shoe end in every game speed",
          "[Tournament][stage2]")
{
    for (const GameSpeed speed : stageSpeeds)
    {
        test_support::IsolatedHome home("stage2-gate");
        Game game(true);
        game.startTournamentSession(stageCfg());

        // Book the stage-1 shoe through the real boundary recorder: the machine moves
        // to stage 2 while a stage is live, so only the TABLE is parked afterwards.
        game.finishTournamentShoeForTest(makeStageShoe(1000, 1, 1));
        parkTableAtShoeEnd(game);
        game.setGameSpeedForTest(speed);
        REQUIRE(game.gameStateForTest() == GameState::GameOver);
        REQUIRE(game.currentTournamentStageForTest() == 2);
        CHECK_FALSE(game.isTournamentCompleteForTest());

        // THE named predicate: true at the shoe end at EVERY speed -- the gate is a
        // property of the parked table, not of the game speed.
        CHECK(game.canAdvanceTournamentStage());

        // Once the seam has run, the table is live and the gate is false again: the
        // predicate keeps the seam idempotent, so a second call deals no second shoe.
        game.startNextTournamentStageForTest();
        CHECK_FALSE(game.canAdvanceTournamentStage());
        CHECK(game.gameStateForTest() == GameState::Started);
        CHECK(game.currentTournamentStageForTest() == 2);
    }

    // A completed run never advances: the gate is false once the machine says complete.
    test_support::IsolatedHome home("stage2-gate-complete");
    Game game(true);
    game.startTournamentSession(stageCfg());
    game.finishTournamentShoeForTest(makeStageShoe(1000, 1, 1));
    game.finishTournamentShoeForTest(makeStageShoe(1100, 1, 1));
    REQUIRE(game.isTournamentCompleteForTest());
    CHECK_FALSE(game.canAdvanceTournamentStage());
}

TEST_CASE("Tournament:stage2: the next-stage control's label resolves by name at 1280x720 and 1024x640",
          "[Tournament][stage2]")
{
    auto rowsOf = [](const std::string& text, const std::string& name) {
        std::vector<std::pair<std::string, float>> out;
        std::istringstream in(text);
        std::string line;
        while (std::getline(in, line))
        {
            if (line.empty())
                continue;
            std::istringstream cols(line);
            std::string section;
            std::string index;
            std::string key;
            std::string y;
            if (!(std::getline(cols, section, '\t') && std::getline(cols, index, '\t') &&
                  std::getline(cols, key, '\t') && std::getline(cols, y)))
                continue;
            if (section == name)
                out.push_back({key, std::stof(y)});
        }
        return out;
    };

    // The control resolves BY NAME at both sizes the operator names, in world units.
    for (const std::pair<float, float> view : {std::pair<float, float>{1280.f, 720.f}, std::pair<float, float>{1024.f, 640.f}})
    {
        const std::string text = layoutdump::dump(view.first, view.second);
        const auto rows = rowsOf(text, "tournament");
        REQUIRE(rows.size() == 5);
        bool named = false;
        for (const auto& row : rows)
            named = named || row.first == "nextstage";
        CHECK(named);
        // World units: the y is a fraction of the view height, never a window pixel.
        for (const auto& row : rows)
            CHECK(row.second > 0.0f);
        // The y is the shared slot fraction (LayoutDump.hpp:109-110, 74/900), so the
        // screen reflows with the view -- never a window-pixel literal.
        float nextstageY = 0.0f;
        for (const auto& row : rows)
            if (row.first == "nextstage")
                nextstageY = row.second;
        CHECK(nextstageY == Catch::Approx(view.second * 0.0822f).margin(0.01));
    }

    // The label itself is the same ASCII string at every speed -- the banner's three
    // lines come from the untouched pure accessor, and the label has no speed term.
    for (const GameSpeed speed : stageSpeeds)
    {
        Game game(true);
        game.startTournamentSession(stageCfg());
        game.setGameSpeedForTest(speed);
        const std::vector<std::string> lines = game.tournamentScreenLines();
        REQUIRE(lines.size() == 3);
        CHECK(lines[2] == "N: start the next stage");
        for (const char c : lines[2])
        {
            CHECK(c >= 0x20);
            CHECK(c <= 0x7E);
        }
        INFO("label at " << stageSpeedName(speed) << ": \"" << lines[2] << "\"");
    }
}

TEST_CASE("Tournament:stage2: the N key opens stage 2 at AutoPlay speed",
          "[Tournament][stage2]")
{
    test_support::IsolatedHome home("stage2-key-autoplay");
    Game game(true);
    game.startTournamentSession(stageCfg());

    game.finishTournamentShoeForTest(makeStageShoe(1000, 1, 1));
    parkTableAtShoeEnd(game);
    game.setGameSpeedForTest(GameSpeed::AutoPlay);
    REQUIRE(game.gameStateForTest() == GameState::GameOver);
    REQUIRE(game.currentTournamentStageForTest() == 2);
    CHECK_FALSE(game.isTournamentCompleteForTest());

    // The key is NOT gated out by autoplay: src/InputHandler.cpp:964-965 handles N
    // inside processTournamentEvents BEFORE the autoplay bail-out at :1728-1729,
    // which lives in processGameEvents and is only reached through the :966-967
    // fall-through. This passes on the UNEDITED file -- the measured answer to the
    // operator's "is it the key?" reading.
    InputHandler input(game);
    input.processTournamentEvents(keyEvent(sf::Keyboard::Key::N));

    REQUIRE(game.currentTournamentStageForTest() == 2);
    REQUIRE(game.gameStateForTest() == GameState::Started);
    REQUIRE(game.roundStateForTest() == RoundState::PlaceBets);
    REQUIRE(game.activeMinBet() == 15);
    CHECK(game.deckSizeForTest() == 4 * 52 + 1);
    CHECK(game.testHand(0, 0).getBet() >= 15);
}

// ---------------------------------------------------------------------------
// D5c: tournaments refuse AutoPlay, Hyper and Gamer. The operator sat in an
// autoplay tier and could not act at all inside a tournament -- the human seat
// is NPC-driven there (src/Game.cpp:2223, src/InputHandler.cpp:1728-1729). This
// round refuses the three tiers AT THE BOUNDARY: entering on one clamps the run
// to a playable GameSpeed (D5b's tournament-owned speed is NOT in the tree --
// `grep -c tournamentSpeed include/Tournament.hpp` is 0), the refusal is stated
// by name on the tournament screen at the named `noautoplay` layout slot, and
// the player's own speed is restored EXACTLY on exit. The main game keeps all
// three. Every case name starts with `Tournament:noautoplay:` so
// `ctest -R "Tournament:noautoplay:"` RUNS them.
// ---------------------------------------------------------------------------

namespace
{
    // The three continuous-autoplay tiers GameTiming::isAutoPlaying names, and the
    // three the tournament's lever may land on.
    constexpr GameSpeed refusedSpeeds[] = {GameSpeed::AutoPlay, GameSpeed::Hyper, GameSpeed::Gamer};
    constexpr GameSpeed playableSpeeds[] = {GameSpeed::Fast, GameSpeed::Normal, GameSpeed::Slow};

    const char* noautoplaySpeedName(GameSpeed speed)
    {
        switch (speed)
        {
        case GameSpeed::Fast:      return "Fast";
        case GameSpeed::Normal:    return "Normal";
        case GameSpeed::Slow:      return "Slow";
        case GameSpeed::AutoPlay: return "AutoPlay";
        case GameSpeed::Hyper:    return "Hyper";
        case GameSpeed::Gamer:     return "Gamer";
        }
        return "other";
    }

    // The speed the run is really playing at, read through the public accessor and
    // back into the enum so GameTiming::isAutoPlaying can be asked about it.
    GameSpeed liveGameSpeed(const Game& game)
    {
        return static_cast<GameSpeed>(game.gameSpeedForTest());
    }

    // The refusal line the screen shows, by name, for a refused tier.
    std::string expectedRefusal(GameSpeed speed)
    {
        return std::string(noautoplaySpeedName(speed)) + " is refused in a tournament - speed is Normal";
    }

    // The per-speed table the report carries (the D5a precedent: stdout, because
    // Catch2's INFO only reaches the console for FAILING assertions). One row per
    // speed: entry speed, the speed the run plays at, isAutoPlaying, canPlaceBets,
    // the refusal line, the speed after exit, whether the main game reaches it.
    void printNoAutoplayTable()
    {
        for (const GameSpeed speed : {GameSpeed::Fast, GameSpeed::Normal, GameSpeed::Slow, GameSpeed::AutoPlay,
                                      GameSpeed::Hyper, GameSpeed::Gamer})
        {
            test_support::IsolatedHome home("noautoplay-table");
            Game game(true);
            game.setGameSpeedForTest(speed);
            game.startTournamentSession(stageCfg());
            game.setDeck(stageShoe(45));
            const bool inTournament = game.tournamentActiveForTest();
            const GameSpeed live = liveGameSpeed(game);
            const bool canAct = game.canPlaceBets();
            const std::string refusal = game.tournamentSpeedRefusalLineForTest();
            const int entry = game.gameSpeedAtTournamentEntryForTest();
            InputHandler input(game);
            input.processTournamentEvents(keyEvent(sf::Keyboard::Key::Escape));
            const int restored = game.gameSpeedForTest();
            // Outside a tournament the main game's lever must still reach every tier.
            Game plain(true);
            plain.setGameSpeedForTest(GameSpeed::Normal);
            bool reached = false;
            for (int step = 0; step < 6 && !reached; ++step)
            {
                InputHandler lever(plain);
                lever.cycleGameSpeedForTest(1);
                reached = plain.gameSpeedForTest() == static_cast<int>(speed);
            }
            std::cout << "NO-AUTOPLAY-TABLE " << noautoplaySpeedName(speed) << " | entry "
                      << (inTournament ? "tournament" : "no tournament") << " | in-tournament speed "
                      << noautoplaySpeedName(live) << " | isAutoPlaying "
                      << (GameTiming::isAutoPlaying(live) ? "true" : "false") << " | canPlaceBets "
                      << (canAct ? "true" : "false") << " | refusal \"" << refusal << "\" | speed after exit "
                      << noautoplaySpeedName(static_cast<GameSpeed>(restored))
                      << " | entry snapshot " << noautoplaySpeedName(static_cast<GameSpeed>(entry))
                      << " | main game reaches it " << (reached ? "true" : "false") << '\n';
        }
    }
}

TEST_CASE("Tournament:noautoplay: entering on AutoPlay leaves the human seat able to act",
          "[Tournament][noautoplay]")
{
    printNoAutoplayTable();

    test_support::IsolatedHome home("noautoplay-entry-autoplay");
    Game game(true);
    // The speed is set BEFORE the entry: refusing is an entry property, not a per-frame one.
    game.setGameSpeedForTest(GameSpeed::AutoPlay);
    game.startTournamentSession(stageCfg());
    game.setDeck(stageShoe(45));

    REQUIRE(game.tournamentActiveForTest());
    REQUIRE(game.currentTournamentStageForTest() == 1);
    // The player's own speed is remembered exactly, untouched by the clamp.
    REQUIRE(game.gameSpeedAtTournamentEntryForTest() == static_cast<int>(GameSpeed::AutoPlay));
    // The run plays at a playable speed instead: no autoplay tier survives the boundary.
    CHECK_FALSE(GameTiming::isAutoPlaying(liveGameSpeed(game)));
    REQUIRE(game.gameSpeedForTest() == static_cast<int>(GameSpeed::Normal));
    // THE operator's complaint, answered: the human seat can act.
    REQUIRE(game.canPlaceBets());
    // The named predicate: false for a refused tier while a tournament is live, true otherwise.
    REQUIRE_FALSE(game.tournamentAllowsAutoPlay(GameSpeed::AutoPlay));
    REQUIRE(game.tournamentAllowsAutoPlay(GameSpeed::Normal));
    REQUIRE(game.tournamentAllowsAutoPlay(GameSpeed::Fast));
    REQUIRE(game.tournamentAllowsAutoPlay(GameSpeed::Slow));
    // The refusal is stated by name, ASCII only (U13).
    const std::string refusal = game.tournamentSpeedRefusalLineForTest();
    REQUIRE(refusal == expectedRefusal(GameSpeed::AutoPlay));
    for (const char c : refusal)
    {
        CHECK(c >= 0x20);
        CHECK(c <= 0x7E);
    }
    // The banner keeps its three shipped lines and appends the refusal as a FOURTH.
    const std::vector<std::string> lines = game.tournamentScreenLines();
    REQUIRE(lines.size() == 4);
    CHECK(lines[0] == "TOURNAMENT");
    CHECK(lines[2] == "N: start the next stage");
    CHECK(lines[3] == refusal);
}

TEST_CASE("Tournament:noautoplay: entering on Hyper and Gamer leaves the human seat able to act",
          "[Tournament][noautoplay]")
{
    for (const GameSpeed speed : refusedSpeeds)
    {
        if (speed == GameSpeed::AutoPlay)
            continue;   // the case above owns that tier
        test_support::IsolatedHome home("noautoplay-entry-hyper-gamer");
        Game game(true);
        game.setGameSpeedForTest(speed);
        game.startTournamentSession(stageCfg());
        game.setDeck(stageShoe(45));

        REQUIRE(game.tournamentActiveForTest());
        REQUIRE(game.gameSpeedAtTournamentEntryForTest() == static_cast<int>(speed));
        CHECK_FALSE(GameTiming::isAutoPlaying(liveGameSpeed(game)));
        REQUIRE(game.gameSpeedForTest() == static_cast<int>(GameSpeed::Normal));
        REQUIRE(game.canPlaceBets());
        REQUIRE_FALSE(game.tournamentAllowsAutoPlay(speed));
        const std::string refusal = game.tournamentSpeedRefusalLineForTest();
        REQUIRE(refusal == expectedRefusal(speed));
        const std::vector<std::string> lines = game.tournamentScreenLines();
        REQUIRE(lines.size() == 4);
        CHECK(lines[3] == refusal);
        INFO("entry " << noautoplaySpeedName(speed) << ": refusal \"" << refusal << "\"");
    }
}

TEST_CASE("Tournament:noautoplay: the speed key inside a tournament never lands on AutoPlay, Hyper or Gamer",
          "[Tournament][noautoplay]")
{
    for (const GameSpeed start : playableSpeeds)
    {
        test_support::IsolatedHome home("noautoplay-lever");
        Game game(true);
        game.startTournamentSession(stageCfg());
        game.setGameSpeedForTest(start);
        REQUIRE(game.tournamentActiveForTest());
        REQUIRE(game.gameSpeedForTest() == static_cast<int>(start));

        InputHandler input(game);
        // A full cycle in each direction: every step the operator can press.
        for (int step = 0; step < 6; ++step)
        {
            input.cycleGameSpeedForTest(1);
            CHECK_FALSE(GameTiming::isAutoPlaying(liveGameSpeed(game)));
            input.cycleGameSpeedForTest(-1);
            CHECK_FALSE(GameTiming::isAutoPlaying(liveGameSpeed(game)));
        }
        // A full cycle in ONE direction: from Fast the 6-value table would step
        // Fast -> Normal -> Slow -> AutoPlay, so the third press is the one the
        // tournament must refuse. Stepping back and forth from Fast never leaves
        // the playable three, so it proves nothing on its own.
        for (int step = 0; step < 6; ++step)
        {
            input.cycleGameSpeedForTest(1);
            CHECK_FALSE(GameTiming::isAutoPlaying(liveGameSpeed(game)));
        }
        // The lever only ever moves among the three playable values.
        bool landed = false;
        for (const GameSpeed playable : playableSpeeds)
            landed = landed || game.gameSpeedForTest() == static_cast<int>(playable);
        REQUIRE(landed);
        REQUIRE(game.canPlaceBets());
        // A step that WOULD have landed on a refused tier says so on the screen.
        input.cycleGameSpeedForTest(1);
        CHECK_FALSE(game.tournamentSpeedRefusalLineForTest().empty());
        const std::string refusal = game.tournamentSpeedRefusalLineForTest();
        CHECK(refusal.find("refused in a tournament") != std::string::npos);
        for (const char c : refusal)
        {
            CHECK(c >= 0x20);
            CHECK(c <= 0x7E);
        }
        INFO("lever from " << noautoplaySpeedName(start) << ": speed "
             << noautoplaySpeedName(liveGameSpeed(game)) << ", refusal \"" << refusal << "\"");
    }
}

TEST_CASE("Tournament:noautoplay: the refusal is on screen by name at 1280x720 and 1024x640",
          "[Tournament][noautoplay]")
{
    auto rowsOf = [](const std::string& text, const std::string& name) {
        std::vector<std::pair<std::string, float>> out;
        std::istringstream in(text);
        std::string line;
        while (std::getline(in, line))
        {
            if (line.empty())
                continue;
            std::istringstream cols(line);
            std::string section;
            std::string index;
            std::string key;
            std::string y;
            if (!(std::getline(cols, section, '\t') && std::getline(cols, index, '\t') &&
                  std::getline(cols, key, '\t') && std::getline(cols, y)))
                continue;
            if (section == name)
                out.push_back({key, std::stof(y)});
        }
        return out;
    };

    for (const GameSpeed speed : refusedSpeeds)
    {
        // The refusal resolves BY NAME at both sizes the operator names, in world units.
        for (const std::pair<float, float> view : {std::pair<float, float>{1280.f, 720.f}, std::pair<float, float>{1024.f, 640.f}})
        {
            const std::string text = layoutdump::dump(view.first, view.second);
            const auto rows = rowsOf(text, "tournament");
            // The tournament screen now has FIVE named rows: banner, stage, nextstage,
            // noautoplay, leaderboard (the D5c refusal slot).
            REQUIRE(rows.size() == 5);
            float refusalY = 0.0f;
            for (const auto& row : rows)
                if (row.first == "noautoplay")
                    refusalY = row.second;
            CHECK(refusalY > 0.0f);
            // World units: the y is the shared slot fraction (LayoutDump.hpp, 94/900),
            // clear of nextstage at 0.0822 -- the screen reflows with the view.
            CHECK(refusalY == Catch::Approx(view.second * 0.1044f).margin(0.01));
            CHECK(refusalY > view.second * 0.0822f);
        }
        // The drawn string itself names the refused tier, ASCII only, at every size.
        Game game(true);
        game.setGameSpeedForTest(speed);
        game.startTournamentSession(stageCfg());
        const std::vector<std::string> lines = game.tournamentScreenLines();
        REQUIRE(lines.size() == 4);
        REQUIRE(lines[3] == expectedRefusal(speed));
        for (const char c : lines[3])
        {
            CHECK(c >= 0x20);
            CHECK(c <= 0x7E);
        }
        INFO("refusal at " << noautoplaySpeedName(speed) << ": \"" << lines[3] << "\" at y "
             << layoutdump::dump(1280.f, 720.f).find("noautoplay"));
    }
}

TEST_CASE("Tournament:noautoplay: the player's speed is restored exactly on exit, for each refused speed",
          "[Tournament][noautoplay]")
{
    for (const GameSpeed speed : refusedSpeeds)
    {
        test_support::IsolatedHome home("noautoplay-restore");
        Game game(true);
        game.setGameSpeedForTest(speed);
        game.startTournamentSession(stageCfg());
        game.setDeck(stageShoe(45));
        // The request is what the player asked for BEFORE the entry -- the run clamps
        // it, so reading gameSpeed after the entry would read the clamped tier.
        const int entry = static_cast<int>(speed);
        REQUIRE(game.gameSpeedAtTournamentEntryForTest() == static_cast<int>(speed));
        REQUIRE(game.gameSpeedForTest() == static_cast<int>(GameSpeed::Normal));
        REQUIRE(!game.tournamentSpeedRefusalLineForTest().empty());

        // The exit route the operator takes: Escape inside the tournament screen.
        InputHandler input(game);
        input.processTournamentEvents(keyEvent(sf::Keyboard::Key::Escape));

        // THE request: the speed is exactly what it was, not the clamped one.
        REQUIRE(game.gameSpeedForTest() == entry);
        REQUIRE(game.gameSpeedForTest() == static_cast<int>(speed));
        // The run is over: no stale refusal, no stale snapshot, no stale gate.
        CHECK(game.tournamentSpeedRefusalLineForTest().empty());
        // The gate is tournament-scoped: for a refused tier its answer is exactly the
        // opposite of a live tournament. tournamentActive_ itself is cleared by
        // SessionLifecycle::beginExclusiveSession() on the NEXT entry (B25), which is
        // why the restore is gated on the snapshot rather than on the flag alone.
        CHECK(game.tournamentAllowsAutoPlay(speed) == !game.tournamentActiveForTest());
        // The restore is one-shot: a second exit changes nothing, so no route can
        // double-apply it and no stale snapshot can fire outside a tournament.
        const int afterExit = game.gameSpeedForTest();
        game.restoreSpeedAfterTournament();
        REQUIRE(game.gameSpeedForTest() == afterExit);
        REQUIRE(game.gameSpeedForTest() == static_cast<int>(speed));
        // The restored tier is the player's OWN request, so at an autoplay tier the
        // main game is back in autoplay -- that is what "restored exactly" means, and
        // it is the opposite of what the tournament run plays at.
        CHECK(GameTiming::isAutoPlaying(liveGameSpeed(game)) == GameTiming::isAutoPlaying(speed));
        INFO("exit from " << noautoplaySpeedName(speed) << ": speed restored to "
             << noautoplaySpeedName(static_cast<GameSpeed>(game.gameSpeedForTest())));
    }
}

TEST_CASE("Tournament:noautoplay: the main game still reaches AutoPlay, Hyper and Gamer outside a tournament",
          "[Tournament][noautoplay]")
{
    for (const GameSpeed speed : refusedSpeeds)
    {
        Game plain(true);
        plain.setGameSpeedForTest(GameSpeed::Normal);
        CHECK_FALSE(plain.tournamentActiveForTest());

        InputHandler lever(plain);
        bool reached = false;
        for (int step = 0; step < 6 && !reached; ++step)
        {
            lever.cycleGameSpeedForTest(1);
            reached = plain.gameSpeedForTest() == static_cast<int>(speed);
        }
        // The main game KEEPS all three: this round gates them at the tournament
        // boundary, it does not delete them.
        REQUIRE(reached);
        REQUIRE(GameTiming::isAutoPlaying(liveGameSpeed(plain)));
        // No refusal is armed outside a tournament -- the gate is tournament-scoped.
        CHECK(plain.tournamentSpeedRefusalLineForTest().empty());
        REQUIRE(plain.tournamentAllowsAutoPlay(speed));
        INFO("main game reaches " << noautoplaySpeedName(speed));
    }
    // include/Constants.hpp is byte-identical: the enum still names all three.
    CHECK(GameTiming::isAutoPlaying(GameSpeed::AutoPlay));
    CHECK(GameTiming::isAutoPlaying(GameSpeed::Hyper));
    CHECK(GameTiming::isAutoPlaying(GameSpeed::Gamer));
}

// ---------------------------------------------------------------------------
// D5b: the tournament gets its OWN speed on the run. A separate stored value
// (an index on the tournament run inside `class Tournament`), NOT a GameSpeed
// value and NOT a profile field -- the main game's six-value lever stays
// untouched. It is changed by pressing the authored `T` key or by clicking D0b's
// `tournament_tempo` control on the HUD (left half down, right half up), and
// `gameSpeed` is byte-identical in BOTH directions: the tempo never moves
// gameSpeed, and the real lever never moves the tempo. Every case name carries
// the D5b tag so `ctest -R` on that tag RUNS them -- the tag itself appears
// ONLY in the TEST_CASE names below, never in a comment here.
// ---------------------------------------------------------------------------

namespace
{
    // The six GameSpeed values, for the round-trip table (the D5c precedent).
    constexpr GameSpeed allSpeeds[] = {GameSpeed::Fast, GameSpeed::Normal, GameSpeed::Slow,
                                       GameSpeed::AutoPlay, GameSpeed::Hyper, GameSpeed::Gamer};

    const char* speedLabel(GameSpeed speed)
    {
        return noautoplaySpeedName(speed);
    }

    // A left-click event. With no synthesised position a headless window reads
    // (0,0), which is outside every authored rect -- so the click is consumed and
    // steps nothing: the geometry itself is asserted through valuecontrol::rect /
    // valuecontrol::clickAction at both sizes, which is the D2c precedent.
    sf::Event leftClick()
    {
        sf::Event::MouseButtonPressed mb;
        mb.button = sf::Mouse::Button::Left;
        return sf::Event(mb);
    }

    // The authored row, reached through Game's own by-name lookup -- never a
    // hand-rolled Spec, never a literal key.
    const valuecontrol::Spec* tempoSpecOf(Game& game)
    {
        return game.tournamentTempoSpec();
    }

    // Parse the `valuecontrol` section of a dump into (name, y) rows.
    std::vector<std::pair<std::string, float>> valueRows(const std::string& text)
    {
        std::vector<std::pair<std::string, float>> out;
        std::istringstream in(text);
        std::string line;
        while (std::getline(in, line))
        {
            if (line.empty())
                continue;
            std::istringstream cols(line);
            std::string section;
            std::string index;
            std::string key;
            std::string y;
            if (!(std::getline(cols, section, '\t') && std::getline(cols, index, '\t') &&
                  std::getline(cols, key, '\t') && std::getline(cols, y)))
                continue;
            if (section == "valuecontrol")
                out.push_back({key, std::stof(y)});
        }
        return out;
    }

    int countNamedValueRow(const std::vector<std::pair<std::string, float>>& rows,
                          const std::string& name)
    {
        int n = 0;
        for (const auto& row : rows)
            if (row.first == name)
                ++n;
        return n;
    }

    // Exactly one authored control carries a given Scope (the table is authored
    // data, so this counts the table's rows -- the control is not widened).
    int countScopeControls(valuecontrol::Scope wanted)
    {
        int n = 0;
        for (const valuecontrol::Spec& s : valuecontrol::authoredControls())
            if (s.scope == wanted)
                ++n;
        return n;
    }

    // Count the rows of a named section in a layoutdump::dump() body -- the same
    // 4-tab parse the harness does, kept file-local so the shipped case's own
    // rowsOf (which lives inside its TEST_CASE) is untouched.
    int countSectionRows(const std::string& text, const std::string& section)
    {
        int n = 0;
        std::istringstream in(text);
        std::string line;
        while (std::getline(in, line))
        {
            if (line.empty())
                continue;
            std::istringstream cols(line);
            std::string got;
            if (!(std::getline(cols, got, '\t')))
                continue;
            if (got == section)
                ++n;
        }
        return n;
    }

    // The frames it takes the REAL machine to reach the dealer's turn at the
    // run's current tempo. Step at 0.1f, never 100.0f: at 100.0f every tempo
    // measures one frame and the pacing is unobservable.
    int framesToDealerTurn(Game& game, int maxFrames)
    {
        for (int f = 1; f <= maxFrames; ++f)
        {
            game.update(0.1f);
            if (game.roundStateForTest() == RoundState::DealerTurn)
                return f;
        }
        return -1;
    }

    // Open a round at the run's current tempo so the pacing measurement has a
    // real hand to pace.
    void openRoundForPacing(Game& game)
    {
        game.setDeck(stageShoe(45));
        game.nextRoundForTest();
        game.setGameSpeedForTest(GameSpeed::AutoPlay);
    }
}

TEST_CASE("Tournament:speed: the run carries its own speed, distinct from gameSpeed",
          "[Tournament][speed]")
{
    test_support::IsolatedHome home("speed-own-value");
    Game game(true);
    // The main game's speed is set BEFORE the entry: the run's own pace must
    // ignore it entirely.
    game.setGameSpeedForTest(GameSpeed::Fast);
    game.startTournamentSession(stageCfg());
    REQUIRE(game.tournamentActiveForTest());

    // The run carries its own value, at its own default, and it is NOT the main
    // speed's index.
    REQUIRE(game.tournamentTempoForTest() == 1);
    REQUIRE(game.tournamentTempoForTest() != game.gameSpeedForTest());

    // The value set: four named values, every delay strictly positive.
    REQUIRE(Tournament::tournamentSpeedCount() == 4);
    for (int i = 0; i < Tournament::tournamentSpeedCount(); ++i)
    {
        CHECK(Tournament::tournamentSpeedDelay(i) > 0.0f);
        CHECK(Tournament::tournamentSpeedName(i) != nullptr);
    }
    REQUIRE(std::string(Tournament::tournamentSpeedName(0)) == "Slow");
    REQUIRE(std::string(Tournament::tournamentSpeedName(1)) == "Normal");
    REQUIRE(std::string(Tournament::tournamentSpeedName(2)) == "Fast");
    REQUIRE(std::string(Tournament::tournamentSpeedName(3)) == "Instant");

    // The printed value list (the D5a/D5c precedent: stdout, so the table
    // survives in the ctest output whether the case is red or green).
    std::cout << "TEMPO-TABLE: count " << Tournament::tournamentSpeedCount();
    for (int i = 0; i < Tournament::tournamentSpeedCount(); ++i)
        std::cout << " | index " << i << " " << Tournament::tournamentSpeedName(i)
                  << " " << Tournament::tournamentSpeedDelay(i) << "s";
    std::cout << " | run index " << game.tournamentTempoForTest()
              << " | main speed index " << game.gameSpeedForTest()
              << " | main speed name " << speedLabel(static_cast<GameSpeed>(game.gameSpeedForTest())) << '\n';

    // The run's pace is a value on the run, not a GameSpeed member: the enum
    // keeps exactly its six members.
    CHECK(GameTiming::isAutoPlaying(GameSpeed::AutoPlay));
    CHECK(GameTiming::isAutoPlaying(GameSpeed::Hyper));
    CHECK(GameTiming::isAutoPlaying(GameSpeed::Gamer));
}

TEST_CASE("Tournament:speed: the T key steps the tournament speed through its own values",
          "[Tournament][speed]")
{
    test_support::IsolatedHome home("speed-key");
    Game game(true);
    game.startTournamentSession(stageCfg());
    REQUIRE(game.tournamentActiveForTest());

    const valuecontrol::Spec* spec = tempoSpecOf(game);
    REQUIRE(spec != nullptr);
    // The key comes from the authored Spec, never a literal.
    const sf::Keyboard::Key tempoKey = static_cast<sf::Keyboard::Key>(spec->key);

    InputHandler input(game);
    // D0b's step CLAMPS at the ends -- it never wraps. The manifest's "wraps
    // inside them" predates D0b; the shipped, published semantics are the clamp,
    // so the walk is 1 -> 2 -> 3 -> 3 -> 3.
    REQUIRE(game.tournamentTempoForTest() == 1);
    input.processTournamentEvents(keyEvent(tempoKey));
    REQUIRE(game.tournamentTempoForTest() == 2);
    input.processTournamentEvents(keyEvent(tempoKey));
    REQUIRE(game.tournamentTempoForTest() == 3);
    input.processTournamentEvents(keyEvent(tempoKey));
    REQUIRE(game.tournamentTempoForTest() == 3);
    input.processTournamentEvents(keyEvent(tempoKey));
    REQUIRE(game.tournamentTempoForTest() == 3);

    // The key still works from the parked table the shoe end leaves behind --
    // it is handled before the completion gate, like the N key.
    parkTableAtShoeEnd(game);
    input.processTournamentEvents(keyEvent(tempoKey));
    REQUIRE(game.tournamentTempoForTest() == 3);

    // The main game's speed never moved.
    REQUIRE(game.gameSpeedForTest() == static_cast<int>(GameSpeed::Normal));
    std::cout << "TEMPO-KEY: walk 1 -> 2 -> 3 -> 3 -> 3 (clamp, never wrap) | key from Spec "
              << spec->key << " | gameSpeed index " << game.gameSpeedForTest() << '\n';
}

TEST_CASE("Tournament:speed: the HUD control's click steps the tournament speed",
          "[Tournament][speed]")
{
    test_support::IsolatedHome home("speed-click");
    Game game(true);
    game.startTournamentSession(stageCfg());
    REQUIRE(game.tournamentActiveForTest());

    const valuecontrol::Spec* spec = tempoSpecOf(game);
    REQUIRE(spec != nullptr);

    const float sizes[][2] = {{1280.f, 720.f}, {1024.f, 640.f}};
    for (const auto& size : sizes)
    {
        const sf::Vector2f draw(size[0], size[1]);
        const sf::FloatRect r = valuecontrol::rect(*spec, draw);
        // The rect is non-empty at both sizes -- world units, so it reflows.
        REQUIRE(r.size.x > 0.f);
        REQUIRE(r.size.y > 0.f);

        const float midY = r.position.y + r.size.y * 0.5f;
        const float leftX = r.position.x + r.size.x * 0.25f;
        const float rightX = r.position.x + r.size.x * 0.75f;
        const float outsideX = r.position.x + r.size.x * 1.5f;

        REQUIRE(valuecontrol::clickAction(*spec, sf::Vector2f(leftX, midY), draw) ==
                valuecontrol::ClickAction::Down);
        REQUIRE(valuecontrol::clickAction(*spec, sf::Vector2f(rightX, midY), draw) ==
                valuecontrol::ClickAction::Up);
        REQUIRE(valuecontrol::clickAction(*spec, sf::Vector2f(outsideX, midY), draw) ==
                valuecontrol::ClickAction::None);

        // Feed each action through the SAME step seam the key takes, from a known
        // index at every size: Down steps one, Up steps one, and a step at an end
        // holds that end (CLAMP, never wrap).
        game.setTournamentTempoForTest(1);
        game.stepTournamentTempo(-1);   // the left half's Down
        REQUIRE(game.tournamentTempoForTest() == 0);
        game.stepTournamentTempo(1);    // the right half's Up
        REQUIRE(game.tournamentTempoForTest() == 1);
        game.stepTournamentTempo(1);
        REQUIRE(game.tournamentTempoForTest() == 2);
        const int top = Tournament::tournamentSpeedCount() - 1;
        game.setTournamentTempoForTest(top);
        game.stepTournamentTempo(1);
        REQUIRE(game.tournamentTempoForTest() == top);
        game.stepTournamentTempo(-1);
        REQUIRE(game.tournamentTempoForTest() == top - 1);
        game.setTournamentTempoForTest(0);
        game.stepTournamentTempo(-1);
        REQUIRE(game.tournamentTempoForTest() == 0);

        // The real click path exists and is inert outside the rect (a headless
        // window reads (0,0), which is outside every authored rect).
        InputHandler input(game);
        const int beforeRealClick = game.tournamentTempoForTest();
        input.processTournamentEvents(leftClick());
        REQUIRE(game.tournamentTempoForTest() == beforeRealClick);

        std::cout << "TEMPO-CLICK: " << size[0] << "x" << size[1]
                  << " | rect " << r.size.x << "x" << r.size.y
                  << " | centre y " << valuecontrol::slotYAt(spec->name, size[1])
                  << " | left Down, right Up, outside None" << '\n';
    }
    REQUIRE(game.gameSpeedForTest() == static_cast<int>(GameSpeed::Normal));
}

TEST_CASE("Tournament:speed: bi-directional isolation between the tempo and gameSpeed",
          "[Tournament][speed]")
{
    test_support::IsolatedHome home("speed-isolation");
    Game game(true);
    game.setGameSpeedForTest(GameSpeed::Slow);
    game.startTournamentSession(stageCfg());
    REQUIRE(game.tournamentActiveForTest());

    // Direction one: setting every tempo index leaves gameSpeed untouched.
    const int entrySpeed = game.gameSpeedForTest();
    std::cout << "ISOLATION: gameSpeed before " << entrySpeed;
    for (int i = 0; i < Tournament::tournamentSpeedCount(); ++i)
    {
        game.setTournamentTempoForTest(i);
        REQUIRE(game.tournamentTempoForTest() == i);
        REQUIRE(game.gameSpeedForTest() == entrySpeed);
        std::cout << " | tempo " << i << " -> gameSpeed " << game.gameSpeedForTest();
    }
    std::cout << '\n';

    // Direction two: walking the REAL lever leaves the tempo untouched and puts
    // gameSpeed back where it started.
    const int tempoBefore = game.tournamentTempoForTest();
    std::cout << "ISOLATION: tempo before " << tempoBefore;
    InputHandler lever(game);
    for (int step = 0; step < 4; ++step)
    {
        lever.cycleGameSpeedForTest(step % 2 == 0 ? 1 : -1);
        REQUIRE(game.tournamentTempoForTest() == tempoBefore);
        std::cout << " | lever " << (step % 2 == 0 ? "+1" : "-1")
                  << " -> tempo " << game.tournamentTempoForTest();
    }
    REQUIRE(game.gameSpeedForTest() == entrySpeed);
    REQUIRE(game.tournamentTempoForTest() == tempoBefore);
    std::cout << " | gameSpeed back to " << game.gameSpeedForTest() << '\n';
}

TEST_CASE("Tournament:speed: entering and leaving a tournament leaves gameSpeed exactly as it was",
          "[Tournament][speed]")
{
    // D5c's Game::restoreSpeedAfterTournament() already does this from
    // InputHandler::returnToMainMenu and the pause QuitToMenu -- this case ASSERTS
    // that contract for all six speeds; it does not add a second restore.
    std::cout << "ROUND-TRIP:";
    for (const GameSpeed speed : allSpeeds)
    {
        test_support::IsolatedHome home("speed-roundtrip");
        Game game(true);
        game.setGameSpeedForTest(speed);
        const int entry = game.gameSpeedForTest();
        game.startTournamentSession(stageCfg());
        REQUIRE(game.gameSpeedAtTournamentEntryForTest() == entry);

        // Step the tempo, then drive the machine.
        game.stepTournamentTempo(1);
        game.setDeck(stageShoe(45));
        game.nextRoundForTest();
        game.confirmBet();
        game.stand();
        test_support::settleRound(game);

        InputHandler input(game);
        input.processTournamentEvents(keyEvent(sf::Keyboard::Key::Escape));
        std::cout << " " << speedLabel(speed) << " -> "
                  << speedLabel(static_cast<GameSpeed>(game.gameSpeedForTest()));
        REQUIRE(game.gameSpeedForTest() == entry);
    }
    std::cout << '\n';
}

TEST_CASE("Tournament:speed: the control resolves BY NAME in the tournament section and is ABSENT elsewhere",
          "[Tournament][speed]")
{
    const float sizes[][2] = {{1280.f, 720.f}, {1024.f, 640.f}};
    for (const auto& size : sizes)
    {
        const float w = size[0];
        const float h = size[1];

        // In a tournament context: exactly one tournament_tempo row at the rect's
        // centre y, with index -1.
        const std::string inTournament =
            valuecontrol::dumpSection(w, h, valuecontrol::Context{true, false, false});
        const auto rows = valueRows(inTournament);
        REQUIRE(countNamedValueRow(rows, "tournament_tempo") == 1);
        for (const auto& row : rows)
            if (row.first == "tournament_tempo")
                REQUIRE(row.second == Catch::Approx(valuecontrol::slotYAt("tournament_tempo", h)).margin(0.01));
        REQUIRE(inTournament.find("valuecontrol\t-1\ttournament_tempo") != std::string::npos);

        // Outside: ZERO tournament_tempo rows. The control is ABSENT, not greyed,
        // not off-screen (the default dump still carries the Scope::Always rows).
        const std::string def = valuecontrol::dumpSection(w, h, valuecontrol::Context{});
        REQUIRE(countNamedValueRow(valueRows(def), "tournament_tempo") == 0);
        REQUIRE(def.find("tournament_tempo") == std::string::npos);

        // The tournament section of layoutdump::dump() still has exactly FIVE
        // rows (D5c added noautoplay) and zero tournament_tempo rows.
        const std::string base = layoutdump::dump(w, h);
        REQUIRE(countSectionRows(base, "tournament") == 5);
        REQUIRE(base.find("tournament_tempo") == std::string::npos);

        // Exactly one Scope::Tournament control exists in the authored table.
        REQUIRE(countScopeControls(valuecontrol::Scope::Tournament) == 1);

        std::cout << "TEMPO-DUMP: " << w << "x" << h << " | in-tournament rows "
                  << countNamedValueRow(rows, "tournament_tempo") << " at y "
                  << valuecontrol::slotYAt("tournament_tempo", h) << " | default rows 0"
                  << " | tournament rows " << countSectionRows(base, "tournament") << '\n';
    }
}

TEST_CASE("Tournament:speed: the tempo changes NPC pacing, and no value is zero or negative",
          "[Tournament][speed]")
{
    int frames[Tournament::tournamentSpeedCount()];
    for (int i = 0; i < Tournament::tournamentSpeedCount(); ++i)
    {
        test_support::IsolatedHome home("speed-pacing");
        Game game(true);
        game.startTournamentSession(stageCfg());
        REQUIRE(game.tournamentActiveForTest());
        game.setTournamentTempoForTest(i);
        REQUIRE(game.tournamentTempoForTest() == i);
        // Re-seed the deck for every row (B18/B20) so the measurement is one
        // deterministic shoe per tempo.
        game.setDeck(stageShoe(45));
        game.nextRoundForTest();
        // AFTER the entry, so the entry clamp never fires and every seat
        // self-acts through the real NPC path.
        game.setGameSpeedForTest(GameSpeed::AutoPlay);
        // Step at 0.1f, never 100.0f: at 100.0f every tempo measures one frame.
        frames[i] = framesToDealerTurn(game, 4000);
        REQUIRE(frames[i] > 0);
        CHECK(Tournament::tournamentSpeedDelay(i) > 0.0f);
        std::cout << "TEMPO-PACING: index " << i << " " << Tournament::tournamentSpeedName(i)
                  << " | delay " << Tournament::tournamentSpeedDelay(i) << "s"
                  << " | frames to DealerTurn " << frames[i]
                  << " | measured interval " << static_cast<float>(frames[i]) * 0.1f << "s\n";
    }
    int slowest = frames[0];
    int fastest = frames[0];
    for (int i = 0; i < Tournament::tournamentSpeedCount(); ++i)
    {
        if (frames[i] > slowest)
            slowest = frames[i];
        if (frames[i] < fastest)
            fastest = frames[i];
    }
    REQUIRE(slowest > fastest);
    REQUIRE(static_cast<float>(slowest) >= 4.0f * static_cast<float>(fastest));
    std::cout << "TEMPO-PACING: slowest " << slowest << " frames vs fastest " << fastest
              << " frames, ratio " << (static_cast<float>(slowest) / static_cast<float>(fastest)) << "x\n";
}
