// B5a (IDEAS.md #8, "Practice Tool"): the pure chooser that sits in front of the Practice Tool's two branches.
//
// This module is pure -- no SFML type, no Game&, no window -- for the standing reason every label module has one
// (ModeStatsLabels.hpp, HistoryBrowser.hpp, LayoutDump.hpp): a string that only exists inside draw() cannot be
// asserted headlessly, and the ASCII rule (U13) needs to reach it. The strings below are what StrategyTrainer's
// draw() renders and what tests/test_practice_chooser.cpp asserts, so the screen and the test cannot drift apart.
//
// The chooser is a STATE inside the Practice Tool's machine, not a new AppMode: AppMode grows only by adding a
// value that owns its own state machine, and a two-row list is not one. The row's identity (MenuOption::StrategyTrainer,
// its geometry in mainMenuItems(), its --print-layout key in LayoutDump.hpp) stays exactly where it is, which is
// why the rename is one string in the menu-label switch and nothing else.
#pragma once

#include <string>
#include <vector>

namespace practice
{
    // The branch the player chose. `None` is the chooser's entry state -- there is deliberately no default:
    // "the chooser cannot be skipped", so Enter on entry chooses nothing.
    enum class Branch
    {
        None,
        Counting,
        BasicStrategy
    };

    // B5b (milestone 6): WHICH count the Counting branch teaches. Reko and Hi-Lo differ, so the
    // screen must say which one it is teaching -- the idea's gotch is that "the drill teaches a
    // number that will not match the player's normal game". One enum, owned here because this is
    // the module that owns the strings; DrillScorer.hpp only `using`-declares it, so the drill and
    // the screen read the SAME enum and cannot drift apart. There is deliberately no parallel
    // enum in the drill module.
    enum class CountScale
    {
        HiLo,
        Reko
    };

    // The chooser's state: awaiting a decision, and (once made) which row resolved to which branch.
    struct State
    {
        bool awaitingChoice = true;
        Branch branch = Branch::None;
        int row = -1; // -1 means no row is selected yet -- the entry state of the list
    };

    // The entry state of the chooser: no branch, no row. openChooser() lands here.
    inline State entryState()
    {
        return State{};
    }

    // The rows in draw order. Row 0 is Counting, row 1 is Basic Strategy -- the order the screen draws, the
    // hit-test resolves and the test walks, from one table.
    inline const std::vector<Branch>& chooserRows()
    {
        static const std::vector<Branch> rows { Branch::Counting, Branch::BasicStrategy };
        return rows;
    }

    inline int rowCount()
    {
        return static_cast<int>(chooserRows().size());
    }

    // The one transition out of the chooser: a row index resolves exactly one branch and ends the chooser.
    // An off-list index (-1, or anything outside the rows) changes nothing -- the chooser is never skipped
    // and never silently defaults. Pure: it reads no game state, so the same input gives the same branch.
    inline State advance(const State& current, int rowIndex)
    {
        if (!current.awaitingChoice)
            return current; // already past the chooser: a choosing event cannot re-pick
        if (rowIndex < 0 || rowIndex >= rowCount())
            return current; // no row selected: stay on the chooser
        State next;
        next.awaitingChoice = false;
        next.row = rowIndex;
        next.branch = chooserRows()[static_cast<std::size_t>(rowIndex)];
        return next;
    }

    inline Branch branchOf(int rowIndex)
    {
        if (rowIndex < 0 || rowIndex >= rowCount())
            return Branch::None;
        return chooserRows()[static_cast<std::size_t>(rowIndex)];
    }

    inline int indexOf(Branch branch)
    {
        const auto& rows = chooserRows();
        for (int i = 0; i < rowCount(); ++i)
            if (rows[static_cast<std::size_t>(i)] == branch)
                return i;
        return -1;
    }

    // Move the selection by `direction` (-1 = Up, +1 = Down). From the entry state (no row yet) either
    // arrow lands on a row -- the nearer end of the list, so the first press never leaves the chooser
    // without a selection. The list does not wrap: the first row is the first row, so a chooser can
    // never be walked past its end and silently skipped.
    inline int nextRow(int row, int direction)
    {
        const int count = rowCount();
        if (row < 0)
            return direction > 0 ? 0 : count - 1;
        int next = row + direction;
        if (next < 0)
            next = 0;
        if (next >= count)
            next = count - 1;
        return next;
    }

    // --- The strings. Every one of these reaches sf::Text, so every one must be ASCII (U13); the test
    // asserts them through PresentationLayout::isSfmlSafeAscii. Spelling: "Practice Tool" -- the word is
    // practice (the request's "Pratice" is a typo, recorded so nobody "restores" it), and the app's own
    // voice for the branch labels is plain: Counting, Basic Strategy.
    inline std::string menuRowLabel()
    {
        return "Practice Tool";
    }

    // The tool's own on-screen title (the trainer's used to say "STRATEGY TRAINER"; the row now describes
    // what the tool already is, so the screen says the same thing).
    inline std::string inToolTitle()
    {
        return "PRACTICE TOOL";
    }

    inline std::string branchLabel(Branch branch)
    {
        switch (branch)
        {
        case Branch::Counting:      return "Counting";
        case Branch::BasicStrategy: return "Basic Strategy";
        case Branch::None:          break;
        }
        return "";
    }

    // B5b (milestone 6): the label the Count box carries while the drill runs. The label names the
    // scale, because a bare number on screen would let the player read a Reko count as a true count
    // and grade themselves against the wrong number. ASCII (U13) -- the test asserts it through
    // PresentationLayout::isSfmlSafeAscii.
    inline std::string countScaleLabel(CountScale scale)
    {
        switch (scale)
        {
        case CountScale::HiLo: return "True Count (Hi-Lo)";
        case CountScale::Reko: return "Betting Count (Reko)";
        }
        return "True Count (Hi-Lo)";
    }

    // Each row says in one clause what the player will see and what they will be graded on, because
    // "practice" is not a thing to practise.
    inline std::string rowSubtext(int row)
    {
        switch (row)
        {
        case 0: return "Cards deal dimmed, the count box bright. Bet the count; you are graded on how closely your wagers tracked the edge.";
        case 1: return "A hand, your decision, the correct decision. You are graded on the deviations.";
        }
        return "";
    }

    // B5a ships the Counting branch as a labelled stub: the branch is recorded, no shoe is dealt, and the
    // screen says the drill arrives in B5b. It must never read as a working drill.
    inline std::string countingArrivesInB5bLine()
    {
        return "The Counting drill arrives in B5b. Nothing is dealt here yet.";
    }

    // The chooser's hint line: Up/Down moves the selection, Enter/Space or a click confirms, Escape leaves.
    inline std::string chooserHintLine()
    {
        return "Up/Down: choose    Enter/Space or click: confirm    Esc: back to menu";
    }

    // Both branches are clearly not career play -- the screen says so, the way the Daily's practice replay does.
    inline std::string notCareerPlayLine()
    {
        return "Practice never touches your bankroll, your stats, your achievements or a streak.";
    }
}