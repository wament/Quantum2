#include "Tournament.hpp"

#include "BasicStrategy.hpp"

#include <algorithm>

using namespace BasicStrategy;

namespace
{
    // Clamp `stage` to the valid 1..stages range so callers (UI labels, HUD) never read out of bounds.
    int clampStage(int stage, int stages)
    {
        if (stage < 1)
            return 1;
        if (stage > stages)
            return stages;
        return stage;
    }

    // D5b: the run's OWN pace table. File-local on the same grounds as clampStage --
    // the magnitudes are the ones GameTiming already ships (include/Constants.hpp:15-19:
    // NPC_SLOW / NPC_NORMAL / NPC_FAST / NPC_HYPER), mirrored here so the tournament's
    // pace cannot drift from the main game's timings while staying a SEPARATE value
    // (no GameSpeed member is added, and nothing outside a tournament reads this).
    // Every delay is strictly positive.
    constexpr int kSpeedCount = 4;
    constexpr const char* kSpeedNames[kSpeedCount] = {"Slow", "Normal", "Fast", "Instant"};
    constexpr float kSpeedDelays[kSpeedCount] = {2.0f, 1.0f, 0.3f, 0.05f};
}

void Tournament::start(const TournamentConfig& config)
{
    config_ = config;
    // A sensible run always has at least one stage and a non-negative growth schedule; guard against malformed input.
    if (config_.stages < 1)
        config_.stages = 1;
    if (config_.minBetGrowth < 0)
        config_.minBetGrowth = 0;

    stage_ = 1;
    shoesPlayed_ = 0;
    complete_ = false;
    // A fresh run never inherits the last one's pace: the pace is a value on the
    // run, not a durable setting, so it always starts at the default index.
    speed_ = 1;
}

char Tournament::aiAdvice(const Hand& hand, const Card& dealerUpCard) const
{
    int value = hand.getValue();
    bool hasAce = hand.isSoft();
    bool isPair = hand.size() == 2 &&
                  hand.getCard(0).getBlackjackValue() == hand.getCard(1).getBlackjackValue();
    int pairValue = isPair ? hand.getCard(0).getBlackjackValue() : 0;

    // Tournament aggressions layered over the book play, in order of specificity -- both exist so seats try to grow their
    // bankroll inside the short window rather than playing conservatively to push:
    if (isPair && pairValue == 10)
        return 'P';                       // always split tens: a hard 20 is weak vs strong dealer up-cards in the short window
    if (!isPair && hand.size() == 2 && value == 8)
        return 'D';                       // double on any hard eight, even against dealers that normally stand

    // Everything else follows ordinary basic strategy unchanged.
    return getRecommendedAction(value, dealerUpCard.getBlackjackValue(), hasAce, isPair, pairValue);
}

int Tournament::minBetForStage(int stage) const
{
    int s = clampStage(stage, config_.stages);
    return config_.minBetStage1 + (s - 1) * config_.minBetGrowth;
}

// D5b: the pace table's read side. Out-of-line beside the rest of the controller so
// the table above is the ONLY definition of the values: the screen, the key, the click
// and the pacing site all ask these three, and none of them repeats a name or a
// magnitude. An out-of-range index reads the default rather than going out of bounds,
// so a malformed caller can never crash the run.
int Tournament::tournamentSpeedCount()
{
    return kSpeedCount;
}

const char* Tournament::tournamentSpeedName(int index)
{
    if (index < 0 || index >= kSpeedCount)
        return kSpeedNames[1];
    return kSpeedNames[index];
}

float Tournament::tournamentSpeedDelay(int index)
{
    if (index < 0 || index >= kSpeedCount)
        return kSpeedDelays[1];
    return kSpeedDelays[index];
}

// The write side: CLAMP, never wrap, so a keypress at either end holds the end value
// (D0b's published step semantics -- the same clamp the on-screen control shows).
void Tournament::setTournamentSpeed(int index)
{
    if (index < 0)
        index = 0;
    if (index >= kSpeedCount)
        index = kSpeedCount - 1;
    speed_ = index;
}

bool Tournament::advanceStage()
{
    if (complete_)
        return false;

    ++shoesPlayed_;
    if (stage_ >= config_.stages)
    {
        complete_ = true;
        return false;
    }
    ++stage_;
    return true;
}

std::vector<std::size_t> Tournament::rankOrder(const std::vector<std::string>&, const std::vector<int>& bankrolls) const
{
    std::vector<std::size_t> order(bankrolls.size());
    for (std::size_t i = 0; i < bankrolls.size(); ++i)
        order[i] = i;

    // Stable sort by chips descending: equal bankrolls keep their original seat order, so the leaderboard + winner are
    // deterministic regardless of how the seats were dealt.
    std::stable_sort(order.begin(), order.end(),
                     [&](std::size_t a, std::size_t b) { return bankrolls[a] > bankrolls[b]; });
    return order;
}
