// B5b (IDEAS.md #8, "Practice Tool" -- the Counting branch): the drill's own shoe, stack, series and
// grade. Pure: no SFML, no Game& (rule 7). The shoe is built through Deck::create +
// Deck::shuffleWithSeed -- the one RNG seam the app has (rule 3) -- so a drill run is reproducible
// the way a career shoe is, and no second engine is introduced.
#include "DrillScorer.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace drill
{
    static DrillScorer g_liveDrill;

    DrillScorer& liveDrill()
    {
        return g_liveDrill;
    }

    // D6a: the watch-only table's seat count (critiques.md:16 asks for "3 npcs spots"). A file
    // constant, not a new enum or a new config value -- the deck control and the speeds are other
    // items' (D6e/D6b).
    // D6a: the most cards one seat's hand may take in one round. A guard, not a rule: a hand busts
    // long before it, and the shoe stops at the cut card long before that.
    static constexpr int MAX_SEAT_STEPS = 12;

    void DrillScorer::reset()
    {
        counts_.clear();
        wagers_.clear();
        errors_.clear();
        runningCount_ = 0;
        // GameConfig is a SIBLING of Constants in include/Constants.hpp (Constants closes at
        // "} // namespace Constants" above it), so the spelling is GameConfig::, not
        // Constants::GameConfig:: -- see src/Player.cpp's `GameConfig::STARTING_BANKROLL`.
        bankroll_ = GameConfig::STARTING_BANKROLL;
        shoe_ = Deck {};
        cardsRemaining_ = 0;
        shoeTotal_ = 0;
        // D6a: the table goes back to its entry state with the rest of the drill -- no seats, no
        // cards on it, no count source, no hands.
        seats_.clear();
        countedCards_.clear();
        dealerCards_.clear();
        handsPlayed_ = 0;
        cardsDealt_ = 0;
        // drillBest is a PRACTICE stat and a reset starts a drill, so a previous run's best must
        // not be readable as this run's -- the test names it ("drillBest ... never leaks across a
        // reset"). A session-wide best across drills would need a separate accessor, which is
        // deliberately not built this round (rule 6: it stays out of the career aggregates).
        best_.fill(0.0);
        // `beginDrill` re-seeds the shoe; reset() alone leaves no shoe at all, which is what a
        // fresh-constructed scorer looks like.
    }

    void DrillScorer::beginDrill(DrillType type, int decks, unsigned long long seed, CountScale scale)
    {
        reset();
        type_ = type;
        scale_ = scale;
        shoe_.create(decks > 0 ? decks : 1);
        shoe_.shuffleWithSeed(seed);
        cardsRemaining_ = static_cast<int>(shoe_.size());
        shoeTotal_ = cardsRemaining_; // the shoe's own card count (313 for six decks + the cut card)

        // D6a (critiques.md:16): the drill is a WATCH-ONLY table, so it arms three NPC seats on the
        // shoe it just built -- the ONE shoe, the ONE RNG (rule 3: no second mt19937, no
        // std::random_device). The names come from the game's own NPC roster (GameConfig::NPC_CONFIGS,
        // include/Constants.hpp:342), the same seats the table seats; there is no human seat and no
        // new name type. The names are ASCII (U13).
        for (int seat = 0; seat < TABLE_SEATS; ++seat)
        {
            SeatView view;
            view.name = GameConfig::NPC_CONFIGS[static_cast<std::size_t>(seat)].name;
            view.bankroll = 0;
            seats_.push_back(view);
        }
    }

    void DrillScorer::recordRound(int trueCount, int wager, int idealBet)
    {
        counts_.push_back(trueCount);
        wagers_.push_back(wager);
        errors_.push_back(static_cast<double>(idealBet) - static_cast<double>(wager));
    }

    Score DrillScorer::score() const
    {
        Score out;
        out.sampleSize = static_cast<int>(errors_.size());
        if (out.sampleSize == 0)
            return out;

        double sumError = 0.0;
        for (const double e : errors_)
            sumError += std::fabs(e);
        out.meanAbsoluteError = sumError / static_cast<double>(out.sampleSize);

        // Pearson r of the (true count, wager) series. A flat series -- or fewer than two samples --
        // has a zero denominator: the correlation is genuinely undefined, so the flag says so and
        // the number stays 0.0 (open decision (a): never NaN, never 1.0).
        const std::size_t n = counts_.size();
        if (n < 2)
            return out;

        double meanCount = 0.0;
        double meanWager = 0.0;
        for (std::size_t i = 0; i < n; ++i)
        {
            meanCount += static_cast<double>(counts_[i]);
            meanWager += static_cast<double>(wagers_[i]);
        }
        meanCount /= static_cast<double>(n);
        meanWager /= static_cast<double>(n);

        double cov = 0.0;
        double varCount = 0.0;
        double varWager = 0.0;
        for (std::size_t i = 0; i < n; ++i)
        {
            const double dc = static_cast<double>(counts_[i]) - meanCount;
            const double dw = static_cast<double>(wagers_[i]) - meanWager;
            cov += dc * dw;
            varCount += dc * dc;
            varWager += dw * dw;
        }

        if (varCount <= 0.0 || varWager <= 0.0)
            return out; // a flat series: correlationDefined stays false

        out.correlation = cov / std::sqrt(varCount * varWager);
        out.correlationDefined = true;
        return out;
    }

    int DrillScorer::placeWager(int suggested)
    {
        // The drill's own stack, clamped to the table AND to itself -- never through
        // Game::confirmBet, which escrows the career seat's money.
        int wager = suggested;
        if (wager > Constants::MAXIMUM_BET)
            wager = Constants::MAXIMUM_BET;
        // The stack is the second clamp, but the table minimum is the FLOOR of the whole thing: a
        // stack thinner than the minimum still bets the minimum -- the drill must always be able to
        // place something, and its stack is not a career resource that can be exhausted. Clamping
        // to the stack first and re-raising to the minimum is what keeps a thin stack from betting
        // 0 and from betting more than it has.
        if (wager > bankroll_)
            wager = bankroll_;
        if (wager < Constants::MINIMUM_BET)
            wager = Constants::MINIMUM_BET;
        return wager;
    }

    int DrillScorer::practiceBankroll() const
    {
        return bankroll_;
    }

    void DrillScorer::settleForTest(int delta)
    {
        settle(delta);
    }

    void DrillScorer::setPracticeBankrollForTest(int value)
    {
        bankroll_ = value;
    }

    // --- D6a: the live table. Everything here runs on the ONE shoe (Deck::create +
    // Deck::shuffleWithSeed + Deck::draw + Deck::reachedCutCard), over the game's own Hand/Card,
    // and every seat acts through the ONE advisor primitive -- the same one Game::giveBasicStrategy
    // Advice wraps at src/Game.cpp:2102 and the same one Game::npcTakeTurn drives at src/Game.cpp:
    // 2403. The drill holds no Game&, so it calls that shared primitive directly rather than the
    // literal driver; there is no second strategy table, no second card layout and no second RNG.
    //
    // Draw ONE card of the shoe onto the table: the count is updated through the scale's own
    // per-card updater (the shape at dealRound above) and the card is recorded, so the count and
    // the cards on the table are the same list. Returns false when the shoe has stopped -- no card
    // is dealt past the cut card.
    bool DrillScorer::dealTableCard(Card& out)
    {
        if (shoeIsOver())
            return false;
        const Card card = shoe_.draw();
        if (card.isCutCard())
        {
            // The cut card turned: the shoe has stopped. Deck::draw may already have popped the
            // card behind it, so the read-out follows the shoe exactly -- nothing is dealt.
            cardsRemaining_ = static_cast<int>(shoe_.size());
            return false;
        }
        runningCount_ = BasicStrategy::updateCount(
            runningCount_, card.value,
            scale_ == CountScale::Reko ? BasicStrategy::CountingStyle::REKO
                                       : BasicStrategy::CountingStyle::HI_LO);
        countedCards_.push_back(card);
        cardsDealt_ += 1;
        cardsRemaining_ = static_cast<int>(shoe_.size());
        out = card;
        return true;
    }

    // The advisor's inputs for one hand, spelled the way Game::giveBasicStrategyAdvice spells them
    // (src/Game.cpp:2102-2113) -- a faithful port, not a second table.
    static void readSituation(const Hand& hand, int dealerUpValue, SeatAction& acted)
    {
        acted.playerValue = hand.getValue();
        acted.dealerUpValue = dealerUpValue;
        acted.hasAce = hand.isSoft();
        acted.isPair = hand.size() == 2 &&
                       hand.getCard(0).getBlackjackValue() == hand.getCard(1).getBlackjackValue();
        acted.pairValue = acted.isPair ? hand.getCard(0).getBlackjackValue() : 0;
    }

    void DrillScorer::dealTableRound()
    {
        if (shoeIsOver())
            return; // the shoe has stopped: no card is dealt past the cut card

        // D6a's decision (recorded in RESULT.md): a seat keeps EVERY hand it has held and the
        // dealer keeps every card it has shown, so the union of the seats' cards plus the dealer's
        // IS exactly the list the count has seen -- one source of truth for both, which is what the
        // acceptance's "the count is driven by exactly the cards on the table" asks for. A finished
        // hand is never acted again; the seat's NEXT hand is opened for the next round. Nothing is
        // cleared mid-shoe, so the count can never disagree with the table.
        for (auto& view : seats_)
        {
            bool open = false;
            for (const auto& hand : view.hands)
                if (hand.size() == 0 || (!hand.isFinished() && !hand.isBust() && !hand.isBlackjack()))
                    open = true;
            if (!open)
            {
                // A seat always sits at the table with a hand slot; a split appends to this vector,
                // and the loop below holds a reference into it, so the capacity is reserved up front
                // (the table's own split cap) -- no reallocation, no dangling hand.
                view.hands.reserve(static_cast<std::size_t>(Constants::MAX_SPLIT_HANDS));
                view.hands.push_back(Hand {});
            }
        }

        // Deal the initial two cards to every hand that has none, then the dealer's exposed card,
        // from the ONE shoe. A round that runs into the cut card is cut short -- the seats keep
        // exactly what they were dealt.
        int dealtSeats = 0;
        for (int seat = 0; seat < TABLE_SEATS; ++seat)
            for (auto& hand : seats_[static_cast<std::size_t>(seat)].hands)
            {
                if (hand.size() != 0)
                    continue; // a hand that already has cards is acted below, never re-dealt
                for (int hole = 0; hole < 2; ++hole)
                {
                    Card card {};
                    if (!dealTableCard(card))
                        break;
                    hand.addCard(card);
                }
                if (hand.size() == 2)
                    ++dealtSeats;
            }
        handsPlayed_ += dealtSeats;

        Card up {};
        if (!dealTableCard(up))
            return; // no up-card: there is no situation to act against
        dealerCards_.push_back(up);

        const int dealerUp = up.getBlackjackValue();

        // Act every seat, copying Game::npcTakeTurn's decision shape (src/Game.cpp:2403-2447): the
        // advice, the max-split fallback to the hard-hand table, and D/P/R degrading to a hit when
        // the play is unavailable. A split appends a hand, which the loop below then acts -- the
        // same shape the driver has when it works through a seat's hands.
        for (int seat = 0; seat < TABLE_SEATS; ++seat)
        {
            SeatView& view = seats_[static_cast<std::size_t>(seat)];
            for (std::size_t h = 0; h < view.hands.size(); ++h)
            {
                Hand& hand = view.hands[h];
                if (hand.size() == 0 || hand.isFinished() || hand.isBust() || hand.isBlackjack())
                    continue; // a finished hand is never acted again; a natural stands, a bust is never hit
                if (shoeIsOver())
                    return; // no card is dealt past the cut card, mid-round too
                for (int step = 0; step < MAX_SEAT_STEPS; ++step)
                {
                    SeatAction acted {};
                    readSituation(hand, dealerUp, acted);
                    acted.action = BasicStrategy::getRecommendedAction(acted.playerValue, acted.dealerUpValue,
                                                                      acted.hasAce, acted.isPair, acted.pairValue);
                    // The max-split fallback, exactly as the driver spells it (src/Game.cpp:2417-2423).
                    if (acted.action == 'P' &&
                        static_cast<int>(view.hands.size()) >= Constants::MAX_SPLIT_HANDS)
                    {
                        acted.isPair = false;
                        acted.pairValue = 0;
                        acted.action = BasicStrategy::getRecommendedAction(acted.playerValue, acted.dealerUpValue,
                                                                          acted.hasAce, false, 0);
                    }
                    view.actions.push_back(acted);

                    if (acted.action == 'P')
                    {
                        if (!hand.canSplit())
                        {
                            Card card {};
                            if (dealTableCard(card))
                                hand.addCard(card);
                            continue; // can't split: hit instead, exactly as the driver does
                        }
                        const Card second = hand.takeLastCard();
                        Hand split {};
                        split.addCard(second);
                        hand.setSplit(true, acted.pairValue);
                        split.setSplit(true, acted.pairValue);
                        view.hands.push_back(split);
                        handsPlayed_ += 1; // the split opened another hand at the table
                        continue; // both hands are played out, as the driver plays them
                    }
                    if (acted.action == 'D')
                    {
                        if (!hand.canDouble())
                        {
                            Card card {};
                            if (dealTableCard(card))
                                hand.addCard(card);
                            continue; // can't double: hit instead
                        }
                        hand.setDoubledDown(true);
                        hand.setFinished(true);
                        Card card {};
                        if (dealTableCard(card))
                            hand.addCard(card);
                        break; // a double receives exactly one card and stands
                    }
                    if (acted.action == 'R')
                    {
                        hand.setSurrendered(true); // the table is watch-only: the play is always offered
                        hand.setFinished(true);
                        break;
                    }
                    if (acted.action == 'S')
                    {
                        hand.setFinished(true);
                        break; // stand: the hand is done
                    }

                    Card card {};
                    if (!dealTableCard(card))
                        break; // hit: one more card, and the shoe may have stopped
                    hand.addCard(card);
                    if (hand.isBust())
                        break;
                }
            }
        }
    }
    const std::vector<SeatView>& DrillScorer::seats() const
    {
        return seats_;
    }

    const std::vector<Card>& DrillScorer::dealerCards() const
    {
        return dealerCards_;
    }

    const std::vector<Card>& DrillScorer::countedCards() const
    {
        return countedCards_;
    }

    bool DrillScorer::shoeIsOver() const
    {
        // The cut card (src/Deck.cpp:175 sets it, :195 reads it) or an empty shoe.
        return shoe_.reachedCutCard() || shoe_.size() == 0;
    }

    int DrillScorer::handsPlayed() const
    {
        return handsPlayed_;
    }

    int DrillScorer::cardsDealt() const
    {
        return cardsDealt_;
    }

    // The end-of-shoe summary. ASCII (U13), and every number is the drill's own read-out -- the
    // penetration is the cards the table dealt of the shoe's own card count.
    std::vector<std::string> DrillScorer::summaryLines() const
    {
        std::vector<std::string> lines;
        const int shoe = shoeTotal_; // the shoe's own card count (313 for six decks + the cut card)
        const int percent = shoe > 0 ? cardsDealt_ * 100 / shoe : 0;
        lines.push_back("End of shoe: Running " + std::to_string(runningCount_) +
                        "   True " + std::to_string(trueCount()));
        lines.push_back("Penetration: " + std::to_string(cardsDealt_) + " of " + std::to_string(shoe) +
                        " (" + std::to_string(percent) + "%)");
        lines.push_back("Hands played: " + std::to_string(handsPlayed_) +
                        "   Seats: " + std::to_string(static_cast<int>(seats_.size())));
        lines.push_back("Practice stack: " + std::to_string(bankroll_) +
                        "   Cards left: " + std::to_string(shoeRemaining()));
        return lines;
    }

    void DrillScorer::recordDrillResult(DrillType type, double value)
    {
        const std::size_t i = static_cast<std::size_t>(type);
        if (i < best_.size() && value > best_[i])
            best_[i] = value;
    }

    double DrillScorer::drillBestFor(DrillType type) const
    {
        const std::size_t i = static_cast<std::size_t>(type);
        return i < best_.size() ? best_[i] : 0.0;
    }

    // --- C4a: the production names. The Counting branch of the Practice Tool drives a session from
    // its own screen, so it may only call these -- a production caller never reaches a *ForTest()
    // accessor. Every one of the read-outs below is the body the *ForTest() name used to have; the
    // test accessor now delegates here, so tests/test_drill_scorer.cpp and tests/test_practice_drill
    // .cpp stay green untouched and there is exactly one implementation of each number.
    void DrillScorer::dealRound()
    {
        if (shoe_.size() == 0)
            return;
        const Card card = shoe_.draw();
        runningCount_ = BasicStrategy::updateCount(runningCount_, card.value,
                                                   scale_ == CountScale::Reko ? BasicStrategy::CountingStyle::REKO
                                                                              : BasicStrategy::CountingStyle::HI_LO);
        cardsRemaining_ = static_cast<int>(shoe_.size());
    }

    void DrillScorer::settle(int delta)
    {
        bankroll_ += delta;
    }

    std::string DrillScorer::countLabel() const
    {
        return countScaleLabel(scale_);
    }

    int DrillScorer::trueCount() const
    {
        // The count the drill teaches, as the number its own shoe produces. The scale decides the
        // normalisation: Hi-Lo divides by decks remaining, Reko is unbalanced so the running count
        // IS the betting count (the same contract Game::syncCounting uses).
        if (scale_ == CountScale::Reko)
            return runningCount_;
        return static_cast<int>(BasicStrategy::computeTrueCount(runningCount_, cardsRemaining_));
    }

    int DrillScorer::runningCount() const
    {
        return runningCount_;
    }

    int DrillScorer::shoeRemaining() const
    {
        return cardsRemaining_;
    }

    int DrillScorer::sampleSizeForTest() const
    {
        return static_cast<int>(errors_.size());
    }

    int DrillScorer::runningCountForTest() const
    {
        return runningCount();
    }

    int DrillScorer::trueCountForTest() const
    {
        return trueCount();
    }

    std::string DrillScorer::countLabelForTest() const
    {
        return countLabel();
    }

    int DrillScorer::shoeRemainingForTest() const
    {
        return shoeRemaining();
    }

    void DrillScorer::dealCardForTest()
    {
        dealRound();
    }

    void DrillScorer::dealShoeRoundsForTest(int rounds)
    {
        for (int r = 0; r < rounds; ++r)
        {
            dealRound();
            dealRound();
        }
    }
}