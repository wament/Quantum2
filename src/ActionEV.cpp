#include "ActionEV.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace ActionEV
{
    // The dealer column, shared by every grid: dealerUpValue 2..11 -> 0..9,
    // 11 being an Ace. Same map as BasicStrategy's dealerIdx.
    static int dealerColumn(int dealerUpValue)
    {
        return dealerUpValue - 2;
    }

    static int hardRow(int playerValue)
    {
        return playerValue - 4;
    }

    static int softRow(int playerValue)
    {
        return playerValue - 13;
    }

    static int splitRow(int pairValue)
    {
        return pairValue == 11 ? 9 : pairValue - 2;
    }

    static float nanEV()
    {
        return std::numeric_limits<float>::quiet_NaN();
    }

    float actionEV(const HandSituation& s, char action, const GameRules& rules)
    {
        const int col = dealerColumn(s.dealerUpValue);
        if (col < 0 || col > 9)
            return nanEV();

        if (action == 'R')
            return rules.surrenderEnabled() ? kSurrenderEV : nanEV();

        if (action == 'P')
        {
            // A split is only a split when the hand is a pair. Otherwise the
            // advisor refuses it and plays the hand as a hard hand, so the
            // honest answer is the hit EV -- documented caller error.
            if (!s.wasPair)
                return actionEV(s, 'H', rules);
            const int row = splitRow(s.pairValue);
            if (row < 0 || row > 9)
                return nanEV();
            return SPLIT_EV[row][col];
        }

        // Soft 13..20 read the soft grid; a soft 21 falls through to the hard
        // 21 row, matching the advisor's branch, which only covers 13..20.
        if (s.wasSoft && s.playerValue >= 13 && s.playerValue <= 20)
        {
            const int row = softRow(s.playerValue);
            if (action == 'H')
                return SOFT_HIT_EV[row][col];
            if (action == 'S')
                return SOFT_STAND_EV[row][col];
            if (action == 'D')
                return SOFT_DOUBLE_EV[row][col];
            return nanEV();
        }

        const int row = hardRow(s.playerValue);
        if (row < 0 || row > 17)
            return nanEV();
        if (action == 'H')
            return HARD_HIT_EV[row][col];
        if (action == 'S')
            return HARD_STAND_EV[row][col];
        if (action == 'D')
            return HARD_DOUBLE_EV[row][col];
        return nanEV();
    }

    float leakDollars(const DeviationRecord& rec, const GameRules& rules)
    {
        const HandSituation s{rec.playerValue, rec.dealerUpValue, rec.wasSoft, rec.wasPair, rec.pairValue};
        const float taken = actionEV(s, rec.actionTaken, rules);
        const float correct = actionEV(s, rec.correctAction, rules);
        if (std::isnan(taken) || std::isnan(correct))
            return 0.0f;

        // Price what was actually wagered: a double puts a second unit on the
        // table, so its stake is twice the bet. rec.won is deliberately unused --
        // the price is the EV delta, never the outcome of the hand.
        const float stake = rec.bet * (rec.actionTaken == 'D' ? 2.0f : 1.0f);
        return (correct - taken) * stake;
    }

    std::vector<Leak> leakReportFor(const std::vector<DeviationRecord>& deviations, const GameRules& rules)
    {
        std::vector<Leak> report;

        for (const DeviationRecord& rec : deviations)
        {
            // A new hand-level group starts unless this is a continuation play
            // of the open group: same dealer up-card, same pair, consecutive.
            bool startGroup = true;
            if (rec.wasPair && !report.empty())
            {
                const Leak& open = report.back();
                if (open.wasPair && open.dealerUpValue == rec.dealerUpValue && open.pairValue == rec.pairValue)
                    startGroup = false;
            }

            if (startGroup)
            {
                Leak entry;
                entry.playerValue = rec.playerValue;
                entry.dealerUpValue = rec.dealerUpValue;
                entry.wasSoft = rec.wasSoft;
                entry.wasPair = rec.wasPair;
                entry.pairValue = rec.pairValue;
                entry.actionTaken = rec.actionTaken;
                entry.correctAction = rec.correctAction;
                entry.stake = rec.bet * (rec.actionTaken == 'D' ? 2 : 1);
                entry.plays = 1;
                report.push_back(entry);
            }

            Leak& target = report.back();
            target.dollars += leakDollars(rec, rules);
            if (!startGroup)
                target.plays += 1;
        }

        // The book being indifferent: a hand-level leak under one cent is not
        // worth showing.
        report.erase(std::remove_if(report.begin(), report.end(),
                                    [](const Leak& leak) { return std::fabs(leak.dollars) < kLeakEpsilonDollars; }),
                     report.end());

        // Stability is the tie-break: equal dollars keep input order, so there
        // is deliberately no secondary key here.
        std::stable_sort(report.begin(), report.end(),
                         [](const Leak& a, const Leak& b) { return a.dollars > b.dollars; });

        return report;
    }
}