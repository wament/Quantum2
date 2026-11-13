#pragma once
//
// The past-dailies list, as a pure row model (IDEAS.md #4's sibling: the Daily's one-and-done
// summary). The screen draws these rows, the click/hover hit-test indexes them, and `--print-layout`
// prints their keys -- ONE table, three consumers, the pattern mainMenuItems()/pauseMenuItems()/
// gameRuleRows() already follow. A row is the unit the harness resolves BY NAME, so nothing here may
// depend on a pixel.
//
// Each booked run contributes TWO rows: the run itself (Enter plays that day as PRACTICE -- the
// escape hatch the Daily has always had, now with the player choosing which day) and its Replay row
// (Enter opens the recorded shoe in the replay). Two rows rather than a side-by-side button because
// a row is what the row machinery can hover, click, dump and keyboard-navigate; a second hit target
// inside a row needs its own geometry, and geometry is what went stale in U15.
//
// Pure: no Game, no window, no clock. Locked by tests/test_daily_summary.cpp.

#include <string>
#include <vector>

#include "DailyChallenge.hpp"
#include "GameRecord.hpp"

namespace dailyhistory
{

struct Row
{
    enum class Kind
    {
        Run,    // the booked run: Enter plays that day as practice
        Replay  // the recorded shoe for that day: Enter opens it in the replay
    };

    Kind kind = Kind::Run;
    std::string dateKey;
    int net = 0;
    bool practice = false;
    bool isContinuation = false;

    // The key `--print-layout` prints, and the harness resolves by name: "2026-11-13" for a run row,
    // "replay:2026-11-13" for its replay row.
    std::string key() const { return (kind == Kind::Replay ? "replay:" : "") + dateKey; }

    // ASCII only: it reaches sf::Text (U13).
    std::string label() const
    {
        if (kind == Kind::Replay)
            return "[ Replay ]  " + dateKey;
        const std::string sign = (net >= 0 ? "+" : "") + std::to_string(net);
        std::string text = dateKey + "   Net " + sign;
        if (practice)
            text += "   practice";
        if (isContinuation)
            text += "   continued";
        return text;
    }
};

// Newest run first (the profile keeps dailyHistory newest-first), each followed by its Replay row.
// A run with NO recorded shoe for its date gets no Replay row: the pairing is by dateKey, and the
// lists are capped independently, so an old run can have rolled off the shoe cap while its result
// survives. Offering a Replay for a shoe that is not there is the defect this avoids.
inline std::vector<Row> rowsFor(const std::vector<Daily::DailyResult>& history,
                                const std::vector<ShoeRecord>& shoes)
{
    std::vector<Row> rows;
    for (const Daily::DailyResult& result : history)
    {
        Row run;
        run.kind = Row::Kind::Run;
        run.dateKey = result.dateKey;
        run.net = result.net;
        run.practice = result.practice;
        run.isContinuation = result.isContinuation;
        rows.push_back(run);

        for (const ShoeRecord& shoe : shoes)
        {
            if (shoe.dateKey == result.dateKey)
            {
                Row replay;
                replay.kind = Row::Kind::Replay;
                replay.dateKey = result.dateKey;
                rows.push_back(replay);
                break;
            }
        }
    }
    return rows;
}

} // namespace dailyhistory