#pragma once
#include "GameRecord.hpp"
#include "SideBet.hpp"
#include <string>
#include <vector>
#include <cstdint>

// B5b (IDEAS.md #8, "Practice Tool" -- the Counting drill): the display mask.
//
// The mask is a bitmask over THIS struct, not a new render path: the drill builds a normal
// HUDState, applies a group mask to the copy it hands the renderer, and the existing renderer
// draws what it is told. `visibleFields` defaults to every group visible, so ordinary play is
// bit-for-bit unchanged and only a caller that opts in sees anything blanked.
//
// The unit a caller can address is a GROUP, never a field. The idea names the per-field mask as
// the defect ("Faces hidden but totals visible defeats the drill"), so there are deliberately no
// single-field bits: a value that is not a whole group changes nothing. The group names below
// are the extension point -- a later round adds a group, it does not invent a field.
//
// The enum is at global scope so the helpers below can name it before the struct exists; HUDState
// re-exports it (see the alias inside the struct) so both spellings name the same type.
enum class FieldGroup : std::uint32_t
{
    // Every wager and every money amount on the screen: the bankroll, the current bet, the other
    // seats' stacks, the side-bet readout and the Kelly sizing. Hiding this group is what makes a
    // drill "not career play" visible as such.
    Money = 1u << 0u,
    // The count itself: running count, true count, its highlight, the active system's name and the
    // true-count box's title. This is the one group the Counting drill keeps bright.
    Count = 1u << 1u,
    // The shoe: cards and decks left, and which shoe this is. Hiding the cards must hide the shoe
    // identity too -- a total with no shoe behind it is the coherence defect.
    Cards = 1u << 2u,
    // The book advisor: the advised action and the verdict on the last one.
    Advisor = 1u << 3u,
    // The analytics dashboard and the chart series: std dev, streak records, the edge level and the
    // two curves.
    Analytics = 1u << 4u,
    // The round-result streak.
    Streak = 1u << 5u,
    // The transient overlays: end-of-round summaries and the achievement toast.
    Overlays = 1u << 6u
};

// The whole-group bit for one group, and the all-visible default. Declared before the struct so
// `visibleFields` can default to them; defined after it, where the struct's own defaults are in
// scope. Pure and header-only: no SFML, no Game&, so a test TU can build a state, mask it and
// assert on it without a window (rule 7).
inline std::uint32_t fieldMask(FieldGroup group);
inline std::uint32_t allFieldsMask();
// applyFieldMask is DECLARED ONLY AFTER the struct -- its first parameter is a HUDState&, so a
// declaration before the struct would name an undeclared type (that is what broke the build).
struct HUDState
{
    // Bottom Bar
    int bankroll = 0;
    int currentBet = 0;
    std::vector<int> playerBankrolls;

    int streak = 0;
    bool streakIsWin = false;

    int runningCount = 0;
    // True count of the HI_LO system regardless of which style is currently active (see Game::updateHUDState).
    float trueCount = 0.f;

    // Yellow when Reko is active and we surface the Hi-Lo true count as a cross-check; white otherwise.
    bool trueCountHighlighted = false;
 
    float kellyFraction = 0.33f;
    bool riskSliderDragging = false;

    // The per-shoe analytics snapshot (Game::shoe_): backs the Std Dev / Long Win / Long Loss / Edge % / Strategy
    // boxes and the Bets Placed histogram. Game zeroes it at every shoe boundary
    // Bankroll restarts with the new shoe.
    const ShoeAnalytics* shoeAnalytics = nullptr;

    // Right Panel
    const ShoeRecord* currentShoe = nullptr;

    // Bumped by the game whenever a new shoe begins (fresh deal or a deck reshuffle). The HUD uses it as the
    // graph-recalibration signal: when it changes every accumulated chart series is cleared
    // this shoe's data instead of drifting persistently upward across shoes/sessions.
    int currentShoeId = 0;

    // U12 session view: which accumulation the side-panel charts display -- per-shoe (default) or per-session. A session
    // spans every shoe in one open play window and resets only on relaunch, distinct from career longHistory.
    enum class GraphViewMode { Shoe, Session };
    GraphViewMode graphView = GraphViewMode::Shoe;

    // U12 session view: the live session analytics, set by Game::syncShoeAnalytics so HUD can render either view.
    const SessionAnalytics* sessionAnalytics = nullptr;

    // Internal
    int cardsRemaining = 0;
    int decksRemaining = 0;

    // Basic Strategy Advisor
    std::string basicStrategyHint;
    // Verdict on the Book box after a completed action: Correct -> green, Deviated -> red. None while advising live.
    AdvisorFeedback advisorFeedback = AdvisorFeedback::None;

    // Advanced Analytics dashboard values, all derived from ShoeAnalytics and therefore all per-shoe:
    // they return to their baseline the moment a new shoe starts.
    double analyticsStdDev = 0.0;   // standard deviation of this shoe's per-hand net profits
    int longestWinningStreak = 0;   // longest winning run this shoe
    int longestLosingStreak = 0;    // longest losing run this shoe
    double edgePercent = 0.0;       // live estimated player edge (%), read from the current count
    std::vector<float> bankrollSeries; // your cumulative net profit per round this shoe (bankroll curve)
    std::vector<double> edgeSeries;    // estimated edge sampled once per round of the current shoe (a level)

    // Human-readable name of the active counting style (e.g. "Hi-Lo"/"Reko"), used to title the Count box.
    std::string countingStyleName;
    // Title for the true-count box, recomputed each frame from Game::trueCountStatusLabel() so it stays correct as the active
    // system flips (Hi-Lo -> "True Count", Reko -> "Betting Count (Reko)"). HUD.cpp applies it via StatBox::setTitle().
    std::string countingBoxLabel;

    // True while it's the dealer's turn. The book advisor hides its action during this window.
    bool isDealerTurn = false;

    // Sound & music status, populated from Game::sound_ in updateHUDState()
    // a single data source of truth to read. Volumes are in SFML's 0..100 units, matching the profile.
    float soundVolume = 100.f;
    float musicVolume = 60.f;
    bool soundMuted = false;

    // Side bets: the human seat's current-round side bet, read off the live hand in Game::updateHUDState so
    // the HUD and betting-area renderer share one source of truth. Defaults mean "no side bet this round".
    bool hasSideBet = false;
    SideBetKind sideBetKind = SideBetKind::None;
    int sideBetWager = 0;
    int sideBetPayout = 0; // gross returned on a win (stake + winnings), 0 on a loss

    // End-of-round summary overlay
    std::vector<std::string> playerSummaries;
    float summaryTimer = 0.0f;

    // name of the most recently unlocked achievement, set by Game when an unlock fires so
    // HUDState/GameRenderer can surface a brief popup. Empty means "no notification pending"; cleared once its
    // lifetime (achievementToastTimer) elapses via RoundEngine::tick — never left on screen forever.
    std::string pendingAchievementName;
    float achievementToastTimer = 0.0f;   // seconds remaining for the popup; 0 means no toast is armed

    // Auto-play timers (0 means no wait)
    float afterHandTimer = 0.0f;
    float afterShoeTimer = 0.0f;

    // Every group visible by default: the mask is a property of the display copy a drill builds,
    // never of the Game's own hudState, so ordinary play is unchanged. A5 (the state-field sweep)
    // owns the reset case for this field -- see tests/test_state_resets.cpp.
    std::uint32_t visibleFields = allFieldsMask();
};

// The whole-group bit for one group. Kept in one place so a caller cannot hand a half-group value
// and get a half-blank panel.
inline std::uint32_t fieldMask(FieldGroup group)
{
    return static_cast<std::uint32_t>(group);
}

// Every group visible -- the default of HUDState::visibleFields, and what ordinary play runs with.
inline std::uint32_t allFieldsMask()
{
    return fieldMask(FieldGroup::Money) | fieldMask(FieldGroup::Count) | fieldMask(FieldGroup::Cards) |
           fieldMask(FieldGroup::Advisor) | fieldMask(FieldGroup::Analytics) |
           fieldMask(FieldGroup::Streak) | fieldMask(FieldGroup::Overlays);
}

// Blank the fields whose group is outside `mask`, by assigning each one its OWN struct default --
// never a sentinel, so a blanked field is indistinguishable from one the game never populated.
//
// The group is the smallest unit a caller can address: a mask that names a bit no group owns is
// not a group mask at all, so it addresses nothing and the state is left untouched. That is what
// makes "faces hidden but totals visible" impossible to reach by accident.
//
// Fields with no group of their own (graphView, the sound readouts, the auto-play timers, the
// risk-slider drag flag, the shoe/session analytics pointers) are never masked: they are controls
// and internal plumbing, not displayed numbers, and a later round that gives one a group extends
// the enum rather than editing this function.
inline void applyFieldMask(HUDState& state, std::uint32_t mask)
{
    const std::uint32_t known = allFieldsMask();
    if ((mask & ~known) != 0u)
        return; // not a group mask: the group is the smallest unit, so nothing is addressed

    if ((mask & fieldMask(FieldGroup::Money)) == 0u)
    {
        state.bankroll = 0;
        state.currentBet = 0;
        state.playerBankrolls = {};
        state.kellyFraction = 0.33f;
        state.hasSideBet = false;
        state.sideBetKind = SideBetKind::None;
        state.sideBetWager = 0;
        state.sideBetPayout = 0;
    }

    if ((mask & fieldMask(FieldGroup::Count)) == 0u)
    {
        state.runningCount = 0;
        state.trueCount = 0.f;
        state.trueCountHighlighted = false;
        state.countingStyleName.clear();
        state.countingBoxLabel.clear();
    }

    if ((mask & fieldMask(FieldGroup::Cards)) == 0u)
    {
        state.cardsRemaining = 0;
        state.decksRemaining = 0;
        state.currentShoe = nullptr;
        state.currentShoeId = 0;
    }

    if ((mask & fieldMask(FieldGroup::Advisor)) == 0u)
    {
        state.basicStrategyHint.clear();
        state.advisorFeedback = AdvisorFeedback::None;
        state.isDealerTurn = false;
    }

    if ((mask & fieldMask(FieldGroup::Analytics)) == 0u)
    {
        state.shoeAnalytics = nullptr;
        state.sessionAnalytics = nullptr;
        state.analyticsStdDev = 0.0;
        state.longestWinningStreak = 0;
        state.longestLosingStreak = 0;
        state.edgePercent = 0.0;
        state.bankrollSeries = {};
        state.edgeSeries = {};
    }

    if ((mask & fieldMask(FieldGroup::Streak)) == 0u)
    {
        state.streak = 0;
        state.streakIsWin = false;
    }

    if ((mask & fieldMask(FieldGroup::Overlays)) == 0u)
    {
        state.playerSummaries = {};
        state.summaryTimer = 0.0f;
        state.pendingAchievementName.clear();
        state.achievementToastTimer = 0.0f;
    }
}