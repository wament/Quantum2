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