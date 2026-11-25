// B5b (IDEAS.md #8, "Practice Tool" -- the Counting branch of the drill): the pure drill + scorer.
//
// This module is pure -- no SFML type, no window, no `Game&` -- for the standing reason every label
// module has one (PracticeChooser.hpp, HistoryBrowser.hpp, ChartPrimitives.hpp): a string or a
// number that only exists inside draw() cannot be asserted headlessly, and the ASCII rule (U13)
// needs to reach it (rule 7). What lives here is the drill's OWN practice stack, its OWN shoe, the
// (true count, wager) series it records, the grade, and `drillBest` per drill type.
//
// Why the drill owns its shoe and its stack:
//  * `include/StrategyTrainer.hpp` is off-limits this round, so the drill gets NO new trainer
//    members and `draw(window, texture)`'s signature stays fixed -- the live instance is reached
//    through the one module-scope accessor below (`liveDrill()`), which is the shape a test can
//    also use. A round that wants real geometry accessors must widen that header.
//  * tests/test_practice_chooser.cpp pins that choosing Counting leaves the TRAINER's deck empty,
//    so the drill's shoe cannot live there.
//  * The idea's gotch: "If it reuses the betting path, the bankroll it wagers from is a practice
//    bankroll, seeded fresh -- never the career's." The drill therefore never calls
//    Game::confirmBet, which is what escrows career money.
//
// The two open decisions this round answers (recorded in RESULT.md):
//  (a) undefined correlation -- score() returns a struct carrying `correlation` PLUS a named
//     `correlationDefined` flag. An all-bets-identical series has zero variance, so the Pearson
//     denominator is 0 and the correlation is genuinely undefined: return 0.0 with the flag false,
//     never NaN (it reaches a chart and a string) and never 1.0 (a 1.0 tells a flat bettor they
//     bet the count perfectly -- the exact lie this drill exists to prevent).
//  (b) the mask's group names live in include/HUDState.hpp (Money, Count, Cards, Advisor,
//     Analytics, Streak, Overlays); this module only asks the state to apply them.
#pragma once

// Constants.hpp carries no includes of its own -- the app's convention (see src/HUD.cpp) is that a
// TU brings the std headers in BEFORE the project headers, so <cstddef> must precede it here or
// Constants.hpp's `std::size_t` caps do not name a type.
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "Constants.hpp"
#include "Deck.hpp"
#include "BasicStrategy.hpp"
#include "PracticeChooser.hpp"

namespace drill
{
    // The three counting sub-drills the idea names (running count / true count / bet-to-edge).
    // They ship as ONE mechanism -- the mask is general, the bet-to-edge drill is the valuable
    // one -- so the type is the reveal, not a separate feature.
    enum class DrillType
    {
        RunningCount,
        TrueCount,
        BetToEdge
    };

    // Which count scale the drill teaches. Reko and Hi-Lo differ, so the screen must say which
    // one it is teaching (the idea's gotch: "the drill teaches a number that will not match the
    // player's normal game"). The enum and its label live in PracticeChooser.hpp -- the module that
    // owns the strings -- and are brought in here rather than re-declared, so the screen and the
    // drill read the SAME enum and cannot drift apart (the same reason src/InputHandler.cpp names
    // practice::Branch directly instead of a parallel one).
    using practice::CountScale;
    using practice::countScaleLabel;

    // The grade. `correlation` is only meaningful when `correlationDefined` is true -- see open
    // decision (a) above.
    struct Score
    {
        int sampleSize = 0;
        double meanAbsoluteError = 0.0;  // mean |ideal bet - wager|, in chips
        double correlation = 0.0;        // Pearson r of the (true count, wager) series
        bool correlationDefined = false; // false: a flat series, or fewer than two samples
    };

    class DrillScorer
    {
      public:
        DrillScorer() = default;

        // An explicit reset so a test can start clean: the series, the stack and the shoe all go
        // back to their entry state. `drillBest` is deliberately NOT cleared here -- it is the
        // run's best across drills within one session, and reset() is what starts a drill.
        void reset();

        // Start a drill: its own shoe (rule 3 -- the shoe is built through Deck::create +
        // Deck::shuffleWithSeed, never a second RNG), its own fresh practice stack, and the scale
        // it teaches.
        void beginDrill(DrillType type, int decks, unsigned long long seed, CountScale scale = CountScale::HiLo);

        // Record one round of the (true count, wager) series plus the ideal bet the drill would
        // have played, so the error and the correlation come from one pass over one series.
        void recordRound(int trueCount, int wager, int idealBet);

        // The end-of-drill grade.
        Score score() const;

        // The drill's own wagering: clamped to [MINIMUM_BET, MAXIMUM_BET] AND to its own stack,
        // and never through Game::confirmBet. Returns the wager the drill actually placed.
        int placeWager(int suggested);

        // The practice stack. Seeded fresh from Constants::GameConfig::STARTING_BANKROLL on every
        // reset; a stake is placed against it, and the round's result settles it (see settleForTest).
        // C4a: the production names the Counting branch's screen and its cadence call. A session
        // driven from the screen must not reach a *ForTest() accessor (the convention's rule), so
        // every read-out below has a production name and the *ForTest() one delegates to it.
        void dealRound();
        void settle(int delta);
        std::string countLabel() const;
        int trueCount() const;
        int runningCount() const;
        int shoeRemaining() const;
        int practiceBankroll() const;
        void settleForTest(int delta);
        void setPracticeBankrollForTest(int value);

        // `drillBest` per drill type -- a PRACTICE stat, kept out of the career aggregates (rule
        // 6: a number earned with the bankroll hidden is not comparable to one earned in play).
        // Persisting it is deliberately NOT built this round (Serialization.hpp / PlayerProfile.cpp
        // are off-limits); the first round that persists it owes the schema round-trip test.
        void recordDrillResult(DrillType type, double value);
        double drillBestFor(DrillType type) const;

        // --- Test accessors (the *ForTest() convention) ---
        int sampleSizeForTest() const;
        int runningCountForTest() const;
        int trueCountForTest() const;
        std::string countLabelForTest() const;
        int shoeRemainingForTest() const;
        // Deal one card of the drill's own shoe through the counting scale it teaches.
        void dealCardForTest();
        void dealShoeRoundsForTest(int rounds);

      private:
        DrillType type_ = DrillType::BetToEdge;
        CountScale scale_ = CountScale::HiLo;
        int bankroll_ = 0;
        int runningCount_ = 0;
        int cardsRemaining_ = 0;
        std::vector<int> counts_;
        std::vector<int> wagers_;
        std::vector<double> errors_;
        std::array<double, 3> best_ {0.0, 0.0, 0.0};
        Deck shoe_ {};
    };

    // --- The strings the drill draws. Every one reaches sf::Text, so every one must be ASCII
    // (U13); the test asserts them through PresentationLayout::isSfmlSafeAscii. ---
    inline std::string drillTitleLine()
    {
        return "Count the cards. Bet the count.";
    }

    // The scale on screen -- the label the Count box carries while the drill runs.
    // The label itself is NOT defined here: PracticeChooser.hpp owns every string this module
    // shows, and the using-declaration above brings that one in, so drill::countScaleLabel and
    // practice::countScaleLabel are the same function -- the screen and the test cannot drift
    // apart, and a second definition here would conflict with it.

    // What the drill grades on, in one clause (the idea's row-subtext shape: "practice" is not a
    // thing to practise, so the screen says what is measured).
    inline std::string gradeLine()
    {
        return "You are graded on how closely your wagers tracked the edge, not on whether you won.";
    }

    // The branch is clearly not career play -- the screen says so, the way the Daily's practice
    // replay does.
    inline std::string notCareerPlayLine()
    {
        return "Practice never touches your bankroll, your stats, your achievements or a streak.";
    }

    // The live instance. include/StrategyTrainer.hpp is off-limits, so the drill gets no new
    // trainer members and draw()'s signature stays fixed -- the branch reaches its drill through
    // this one module-scope accessor, which is also the door a test uses.
    DrillScorer& liveDrill();
}