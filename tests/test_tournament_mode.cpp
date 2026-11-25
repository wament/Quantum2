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
    REQUIRE(baseRows.size() == 4);
    REQUIRE(wideRows.size() == 4);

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
