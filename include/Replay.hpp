#pragma once

#include <SFML/Graphics.hpp>
#include <vector>
#include <string>
#include <deque>
#include <utility>

#include "GameRecord.hpp"
#include "HistoryBrowser.hpp"  // pure source-switch model for the history list (headlessly testable)
#include "Hand.hpp"
#include "Card.hpp"

// Forward declaration so the extracted view layer can be granted friendship without a circular include.
class ReplayView;

namespace ReplayInternals
{

    // A single navigable step in the replay timeline.
    // Each step corresponds to one discrete action or card dealt.
    struct ReplayStep
    {
        enum class Type
        {
            DealCard,          // Any card dealt to player or dealer
            PlayerDecision,    // Hit/Stand/Double/Split/Surrender
            InsuranceOffer,    // Insurance was offered (ace up)
            InsuranceDecision, // Insurance taken or declined
            DealerDraw,        // Dealer draws a card
            RoundEnd           // Round evaluation complete
        };

        Type type = Type::DealCard;
        int roundIndex = 0; // Which round this step belongs to
        int handIndex = 0;  // Which player hand (for DealCard/PlayerDecision)

        Card card; // The card dealt (for DealCard/DealerDraw)
        bool isDealerCard = false;

        std::string action; // "H"/"S"/"D"/"P"/"R" for PlayerDecision,
                            // "I"/"N" for insurance decision
        bool insuranceTaken = false;
        int insuranceAmount = 0;

        // Count and state at this step
        int runningCount = 0;
        float trueCount = 0.f;
        int cardsRemaining = 0;

        // Cumulative shoe profit up to this step
        int cumulativeProfit = 0;

        // Whether dealer's hole card is visible at this step
        bool dealerHoleCardVisible = false;
    };

    struct ReplayState
    {
        // Dealer's hand
        Hand dealerHand;
        bool dealerHoleCardVisible = false;

        // One entry per player hand being played
        struct HandSnapshot
        {
            Hand cards; // Use the real Hand class

            // Keep these as snapshot metadata (Hand doesn't own these)
            int bet = 0;
            bool isFinished = false;
            bool isSplit = false;
            bool isDoubledDown = false;
            bool isSurrendered = false;
            std::vector<std::string> actionsTaken;
            std::string playerName = "";  // seat identity (the player's entered name, or an NPC name)

            // Computed properties: derive them from Hand on demand, or cache lazily:
            bool isBlackjack() const { return cards.isBlackjack(); }
            bool isBust() const { return cards.isBust(); }
            int getValue() const { return cards.getValue(); }
        };
        std::vector<HandSnapshot> playerHands;
        int currentHandIndex = 0;

        // Round-level info
        int roundIndex = 0;
        int runningCount = 0;
        float trueCount = 0.f;
        int cardsRemaining = 0;

        // Profit tracking
        int roundProfit = 0; // Net for this round so far
        int shoeProfit = 0;  // Net for entire shoe so far

        // Insurance state (for the first hand in the round)
        int insuranceBet = 0;
        bool insuranceActive = false;

        // Step info for slider/overlays
        int currentStepIndex = 0;
        int totalSteps = 0;
        int totalRounds = 0;
        bool isLastRound = false;
        bool shoeCompleted = false;
    };

}

// One entry in the history list (selectable shoe).
struct ReplayHistoryEntry
{
    int index = 0;
    int roundCount = 0;
    int cardsDealt = 0;
    int netProfit = 0;
    bool completed = false;
    long long timestamp = 0;
    int startingCount = 0; // runningCount carried from previous shoe
};

// C3b: the replay's deal-animation AGE is a pure function of the STEPPED POSITION, not of a
// wall clock that keeps running while the replay is parked. A card's age is how far the deal
// sweep has reached it -- the stagger offset of its deal ordinal within the cards the current
// step shows, plus the time spent since the step landed -- clamped into [0, duration] so a
// parked replay never skips a tween and a jump never freezes one. Header-only, no SFML type,
// no Game&, no Replay state: that is what makes tests/test_deal_timing.cpp reach it headlessly.
namespace ReplayAnim
{
    // D7a: the ONE card a step reveals. The deal ordinal of the card the current step put on
    // the table, or -1 when there is no such card (a step that reveals nothing, or a slot
    // outside the shown slice). Pure, header-only, SFML-free.
    inline int animatingCardOrdinal(int cardsShown, int revealedOrdinal)
    {
        return (revealedOrdinal >= 0 && revealedOrdinal < cardsShown) ? revealedOrdinal : -1;
    }
    // D7a: the age of one card given the single animating ordinal. The animating card ages
    // with the time spent since the step landed, clamped into [0, duration]; every OTHER
    // shown card is already finished, so its age is exactly duration -- a settled tween lands
    // on its slot and cannot move again. No sweep, no stagger: one step means one card.
    inline float ageForCard(int dealOrdinal, int animatingOrdinal, float secondsSinceStep, float duration)
    {
        if (dealOrdinal != animatingOrdinal)
            return duration;
        const float sinceStep = secondsSinceStep < 0.f ? 0.f : secondsSinceStep;
        return sinceStep > duration ? duration : sinceStep;
    }

    // The frozen five-parameter surface the shipped cases call: redefined in terms of the two
    // helpers above, taking the newest shown card as the revealed ordinal. `stagger` stays a
    // parameter (the signature is byte-identical) and is no longer used -- the sweep window
    // has collapsed to a single card.
    inline float animAge(int dealOrdinal, int cardsShown, float secondsSinceStep, float stagger, float duration)
    {
        return ageForCard(dealOrdinal, animatingCardOrdinal(cardsShown, cardsShown - 1), secondsSinceStep, duration);
    }
}

class Replay
{
public:
    // Current mode of the replay system
    enum class Mode
    {
        HistoryList, // User is selecting a shoe from history
        Playing      // User is actively replaying a shoe
    };

    // Which recorded history the list is showing. The model (cycling, labels, open-on choice) lives in
    // HistoryBrowser.hpp so it is headlessly testable; this alias keeps the nested name the call sites
    // already use.
    using HistorySource = historybrowser::Source;

    explicit Replay(sf::RenderWindow &window,
                    sf::Texture &cardTexture,
                    sf::Font &font);

    // Load all three recorded histories and show `source`. The caller passes the profile's vectors
    // once; cycleHistorySource() switches between them without going back to the profile.
    void loadHistory(const std::vector<ShoeRecord> &careerShoes,
                     const std::vector<ShoeRecord> &dailyShoes,
                     const std::vector<ShoeRecord> &tournamentShoes,
                     HistorySource source = HistorySource::Career);

    // Switch the list to the next NON-EMPTY source (Career -> Daily -> Tournament -> Career). Empty
    // sources are skipped so a player who has never played a Daily never lands on a blank list.
    void cycleHistorySource();
    HistorySource historySource() const { return historySource_; }
    // Display name for the title strip. ASCII only -- it reaches sf::Text (U13).
    const char *historySourceLabel() const;

    // Start replaying a specific shoe from history
    void loadShoe(const ShoeRecord &shoe, int shoeIndex);

    // --- Shared shoes (IDEAS.md #4, milestone 4a) ---
    // Read the clipboard, and if it holds a shoe record, add it as a GUEST shoe and switch the list
    // to it. Returns "" on success, and the refusal reason otherwise (ASCII, safe for sf::Text). The
    // parse is shoeshare::parse: guarded, non-throwing, and it stamps mode = Imported, so a paste
    // cannot reach a recorded history or a stat no matter what its own "mode" claims.
    std::string importSharedShoeFromClipboard();

    // Put the selected list row's shoe record on the clipboard, in the form shoeshare::parse reads.
    // Returns "" on success, and the reason nothing was copied otherwise.
    std::string copySelectedShoeToClipboard();

    // The last copy/import outcome, for the list's status line. ASCII.
    const std::string &statusMessage() const { return statusMessage_; }

    // Exit replay and return to live game
    void exitReplay();

    // --- Navigation ---
    void stepForward();
    void stepBackward();
    void goToRound(int roundIndex);
    void skipHand();
    void skipRound();
    // D7b: the per-player half of "H" -- finish the CURRENT player and stop with the NEXT
    // player acting (or the dealer's first action, or the next round's start). skipHand()
    // dispatches to this once the round has finished. The landing math is ReplaySkip::nextPlayerLanding.
    void skipToNextPlayer();
    void setAutoPlay(bool enable, float stepsPerSecond = 2.0f);
    void setStartingBankroll(int bankroll);

    // --- History list navigation ---
    void selectPreviousShoe();
    void selectNextShoe();
    // Index of the history-list row under `mousePos` (WORLD units -- the caller converts the
    // cursor with window.mapPixelToCoords first, U14/A3), or -1 if none. Shared by drawHistoryList
    // (hover highlight) and processEvents (click selection) so they agree on which shoe is under
    // the cursor.
    int hoveredHistoryRow(sf::Vector2i mousePos) const;

    // --- Queries ---
    Mode getMode() const;
    const ReplayInternals::ReplayState &getCurrentState() const;
    const std::vector<ReplayHistoryEntry> &getHistoryEntries() const;
    int getSelectedHistoryIndex() const;

    // The selected history-list row's record, or nullptr when nothing is selected (empty list,
    // out-of-range index, or an entry whose row is gone). Header-only on purpose: the seed-only
    // copy is a separate action owned by the input layer, and this file is the only place it can
    // reach the record without moving src/Replay.cpp -- which next round's owner must not churn.
    // The bounds mirror copySelectedShoeToClipboard's, so the two copy actions select the same row.
    const ShoeRecord *selectedShoeRecord() const
    {
        if (historyEntries.empty() || selectedHistoryIndex < 0 ||
            selectedHistoryIndex >= static_cast<int>(historyEntries.size()))
            return nullptr;
        const int shoeIndex = historyEntries[static_cast<std::size_t>(selectedHistoryIndex)].index;
        if (shoeIndex < 0 || shoeIndex >= static_cast<int>(allShoes.size()))
            return nullptr;
        return &allShoes[static_cast<std::size_t>(shoeIndex)];
    }

    bool isAtStart() const;
    bool isAtEnd() const;

    // --- Core loop ---
    void processEvents(sf::Event &event);
    void update(float deltaTime);
    void draw();

    // Card-deal animation (-style, mirrored from GameRenderer): expose the shared reveal clock and seed + return the
    // reveal-start time for a card slot. ReplayView calls these while drawing
    // the first sight of a slot seeds it at `now + ordinal*stagger`
    float replayClock() const { return replayDealClock_; }
    float dealerRevealAt(int i);
    float playerRevealAt(int handIndex, int cardIndex);

    // C3b: the deal-animation age of a card slot, derived from the STEPPED POSITION (the
    // cards the current step shows) plus the time spent since the current step landed -- so
    // stepping card-by-card, jumping mid-shoe, landing mid-hand and stepping backward all
    // keep every age inside [0, DEAL_SLIDE_SECONDS]. No second clock: secondsSinceStep()
    // reads the same replayDealClock_ the update() path already advances.
    float animAgeForDealer(int dealerIndex) const;
    float animAgeForPlayer(int handIndex, int cardIndex) const;
    float secondsSinceStep() const { return replayDealClock_ - stepAnimStart_; }

    // D7a: the deal ordinal of the card the CURRENT step revealed, or -1 when the current
    // step reveals no card (a round boundary, a settlement step, a decision step). The one
    // place that maps a step type to a slot ordinal -- the two animAgeFor* bodies above
    // consume it, and a future round that changes where a jump LANDS reuses this mapping.
    int animatingCardOrdinal() const;

    // Allow the extracted view layer to read this class's private step/state data for rendering.
    friend class ReplayView;

private:
    // Parse ShoeRecord into an ordered sequence of ReplaySteps
    std::vector<ReplayInternals::ReplayStep> buildSteps(const ShoeRecord &shoe);

    // Reconstruct the visual ReplayState from steps[0..stepIndex]
    ReplayInternals::ReplayState buildStateAtStep(int stepIndex) const;

    // The current round's shown-card count (player cards + dealer cards), read from
    // currentState -- the cardsShown source for the deal-animation age. Private: the three
    // animAge* methods above are the only new surface.
    int shownCardCount() const;

    // Navigation helpers
    int findRoundStartStep(int roundIndex) const;
    int findHandStartStep(int roundIndex, int handIndex) const;
    int findRoundEndStep(int roundIndex) const;
    int findNextDecisionStep(int fromStepIndex) const;

    // --- History list scrolling ---
    // Number of rows currently fitting above the window bottom edge (rows start at y=120, 40px tall).
    int historyVisibleRowCount() const;
    // Largest scroll offset that still leaves at least one shoe row visible in the list.
    int maxHistoryScrollOffset() const;
    // After arrow-key navigation, clamp the scroll offset so the selected row stays within view.
    void adjustHistorySelectionVisibility();

    // Basic strategy lookup (mirrors Game::giveBasicStrategyAdvice)
    char getBasicStrategyAction(const ReplayInternals::ReplayState &state) const;

    // --- Resources (references from Game) ---
    sf::RenderWindow &window;
    sf::Texture &cardTexture;
    sf::Font &font;

    // --- History list ---
    std::vector<ShoeRecord> allShoes; // the ACTIVE source's records, for loading a shoe later
    // All three recorded histories, kept so the browser can switch views without the caller
    // re-supplying them. Only one is shown at a time (allShoes is a copy of the active one).
    std::vector<ShoeRecord> careerShoes;
    std::vector<ShoeRecord> dailyShoes;
    std::vector<ShoeRecord> tournamentShoes;
    // Shoes shared in from another machine this session (IDEAS.md #4 milestone 4a). Deliberately NOT
    // one of the three recorded histories above: a shared record is a guest, it is never written to a
    // profile, and its mode is stamped Imported so addShoeRecord() drops it. Capped at
    // kMaxSharedShoes, oldest out.
    std::vector<ShoeRecord> sharedShoes;
    std::string statusMessage_; // the last copy/import outcome, drawn under the list's instructions
    // A shared shoe is ephemeral, so the list is capped: enough to compare a few friends' shoes, small
    // enough that a session cannot grow it without bound. Oldest goes out first.
    static constexpr std::size_t kMaxSharedShoes = 20;
    HistorySource historySource_ = HistorySource::Career;

    // Rebuild historyEntries from allShoes and select the newest shoe. Shared by loadHistory and
    // cycleHistorySource so switching a view cannot drift from the initial one.
    void rebuildHistoryEntries();
    const std::vector<ShoeRecord> &shoesFor(HistorySource source) const;
    // Which of the three histories currently have shoes (the cycling model's input).
    historybrowser::Populated sourcePopulated() const;

    std::vector<ReplayHistoryEntry> historyEntries;
    int selectedHistoryIndex = 0;

    // Number of rows scrolled past the top
    int historyScrollOffset = 0;

    // Current cursor (WORLD units, U14/A3: the event's window-pixel position is converted with
    // mapPixelToCoords before it is stored), updated each frame so the hover highlight and the
    // click-selection path agree on which list row is under the mouse.
    sf::Vector2i replayCursorPos{0, 0};

    // --- Replay state ---
    Mode mode = Mode::HistoryList;
    ShoeRecord currentShoe;
    int currentShoeIndex = -1;

    std::vector<ReplayInternals::ReplayStep> steps;
    int currentStepIndex = 0;
    ReplayInternals::ReplayState currentState;

    // --- Auto-play ---
    bool autoPlay = false;
    float autoPlayInterval = 0.5f; // seconds per step (1 / stepsPerSecond)
    float autoPlayTimer = 0.0f;

    // --- Slider interaction ---
    bool sliderDragging = false;
    // The slider track in WORLD units -- written from ReplayLayout::geometryFor by both
    // Replay::update() and ReplayView::drawRoundSlider, and hit-tested against a cursor that
    // has been converted with mapPixelToCoords. Never window pixels (U14/A3).
    sf::FloatRect sliderBounds;

    // --- Round info cache (for slider hover) ---
    struct RoundInfo
    {
        int netProfit = 0;
        float maxTrueCount = 0.f;
        int handCount = 0;
    };
    std::vector<RoundInfo> roundInfos;

    // --- Bankroll for Kelly overlay ---
    // Set when loadShoe is called from Game (Game knows the real bankroll)
    int startingBankroll = 1000;
    int currentBankroll = 1000;

    // --- Card-deal animation in replay playback (-style, mirrored from GameRenderer). A shared reveal clock plus
    // per-slot reveal times so arriving cards slide/flip into their resting slot over time instead of popping; settled frames
    // are pixel-for-pixel identical to the pre-animation layout. Presentation-only: the step/tick logic above is untouched.
    float replayDealClock_ = 0.f;
    std::map<int, float> dealerRevealAt_;      // dealer card index -> reveal-start time (seconds)
    std::map<std::pair<int, int>, float> playerRevealAt_; // (handIndex, cardIndex) -> reveal-start time (seconds)
    int prevTotalCards_ = -1;                  // previous frame's shown-card count, for step-boundary reset detection
    // C3b: the phase of the CURRENT step, so a card's animation age comes from the stepped
    // position rather than from a clock that keeps running while the replay is parked.
    // stepAnimStart_ is stamped once, in update(), when currentStepIndex changes -- that one
    // site covers stepForward/stepBackward/goToRound/skipHand/skipRound and the slider drag.
    float stepAnimStart_ = 0.f;                // replayDealClock_ value at the step that landed last
    int prevStepIndex_ = -2;                   // previous frame's currentStepIndex, for the one change detector
};

// D7b: the skip keys' LANDING RULE, as a pure header-only namespace -- the same seam shape
// ReplayAnim is (`:122`): no SFML type, no Game&, no Replay state, it takes the step vector
// and returns a step index. That is what lets tests/test_deal_timing.cpp drive "H" and "R"
// headlessly -- Replay itself cannot be constructed in a test TU (it takes a window, a texture
// and a font). skipHand / skipToNextPlayer / skipRound in src/Replay.cpp are thin wrappers
// over these names; future rounds extend THIS namespace, not the class.
//
// The rule is pure: it reads the step vector and returns a step index -- no second position,
// no playhead. -1 means "there is nowhere to go" (no next round); the callers keep the cursor
// there. The engine's own findRoundStartStep / findHandStartStep / findRoundEndStep /
// findNextDecisionStep are the same scans over the same steps; this namespace is the headless
// mirror of them so a test TU can assert the landings without constructing Replay.
namespace ReplaySkip
{
    // The first step of a round -- the round's start, or -1 when the shoe has no such round.
    inline int roundStartStep(const std::vector<ReplayInternals::ReplayStep> &steps, int roundIndex)
    {
        for (int i = 0; i < static_cast<int>(steps.size()); ++i)
            if (steps[static_cast<std::size_t>(i)].roundIndex == roundIndex)
                return i;
        return -1;
    }

    // The last step of a round, or -1 when the shoe has no such round.
    inline int roundEndStep(const std::vector<ReplayInternals::ReplayStep> &steps, int roundIndex)
    {
        for (int i = static_cast<int>(steps.size()) - 1; i >= 0; --i)
            if (steps[static_cast<std::size_t>(i)].roundIndex == roundIndex)
                return i;
        return -1;
    }

    // The first step of the NEXT round, or -1 at the shoe's end.
    inline int nextRoundStartStep(const std::vector<ReplayInternals::ReplayStep> &steps, int roundIndex)
    {
        return roundStartStep(steps, roundIndex + 1);
    }

    // "H" on a fresh round: the round's first NON-deal step -- the initial deal is all DealCard
    // steps, so this is the InsuranceOffer, else the first PlayerDecision, else the first DealerDraw,
    // else RoundEnd, in that natural order. Falls back to the round's start when the round is empty.
    inline int postDealActionStep(const std::vector<ReplayInternals::ReplayStep> &steps, int roundIndex)
    {
        const int start = roundStartStep(steps, roundIndex);
        if (start < 0)
            return -1;
        for (int i = start; i < static_cast<int>(steps.size()); ++i)
        {
            const ReplayInternals::ReplayStep &s = steps[static_cast<std::size_t>(i)];
            if (s.roundIndex != roundIndex)
                break;
            if (s.type != ReplayInternals::ReplayStep::Type::DealCard)
                return i;
        }
        return start;
    }

    // The hand that has PLAYED at a step: the hand of the last PlayerDecision at or before it
    // in that round, or -1 while the initial deal is still running -- no hand has played yet,
    // so "H" from a round's first step must NOT exclude the first player (that is what makes
    // the fresh-round landing the post-deal action point with the FIRST player acting).
    inline int playedHand(const std::vector<ReplayInternals::ReplayStep> &steps, int fromStep)
    {
        if (fromStep < 0 || fromStep >= static_cast<int>(steps.size()))
            return -1;
        const int round = steps[static_cast<std::size_t>(fromStep)].roundIndex;
        int decision = -1;
        for (int i = 0; i <= fromStep; ++i)
        {
            const ReplayInternals::ReplayStep &s = steps[static_cast<std::size_t>(i)];
            if (s.roundIndex == round && s.type == ReplayInternals::ReplayStep::Type::PlayerDecision)
                decision = s.handIndex;
        }
        return decision;
    }

    // "H": finish the CURRENT player and stop with the NEXT player acting -- the first
    // PlayerDecision after the cursor whose handIndex is above the acting hand. From the
    // round's first step that is the first player's first action, i.e. the post-deal action
    // point (the deal has put two cards on every hand by then). Past the last player it lands
    // on the dealer's FIRST action (the first DealerDraw after the cursor), not past the
    // settlement. When the round has run out -- no player decision and no dealer draw left --
    // it advances to the NEXT round's START (OPERATOR D7b-1 = (b): the deal is seen, the deal
    // is where the count moves), and -1 when there is no next round.
    inline int nextPlayerLanding(const std::vector<ReplayInternals::ReplayStep> &steps, int fromStep)
    {
        if (fromStep < 0 || fromStep >= static_cast<int>(steps.size()))
            return fromStep;
        const int round = steps[static_cast<std::size_t>(fromStep)].roundIndex;
        const int played = playedHand(steps, fromStep);
        for (int i = fromStep + 1; i < static_cast<int>(steps.size()); ++i)
        {
            const ReplayInternals::ReplayStep &s = steps[static_cast<std::size_t>(i)];
            if (s.roundIndex != round)
                break;
            if (s.type == ReplayInternals::ReplayStep::Type::PlayerDecision && s.handIndex > played)
                return i;
        }
        for (int i = fromStep + 1; i < static_cast<int>(steps.size()); ++i)
        {
            const ReplayInternals::ReplayStep &s = steps[static_cast<std::size_t>(i)];
            if (s.roundIndex != round)
                break;
            if (s.type == ReplayInternals::ReplayStep::Type::DealerDraw)
                return i;
        }
        return nextRoundStartStep(steps, round);
    }

    // "R": end the CURRENT round -- the round's end step when the cursor is before it. From
    // that end step the next press lands on the FIRST step of the NEXT round (OPERATOR: "R
    // then R = skip the current round, then the BEGINNING of the next"), and a third press
    // ends that round. At the shoe's end there is no next round: the cursor is returned
    // unchanged (OPERATOR D7b-2 = (a): stop and say so -- a replay is a record, not a loop).
    inline int skipRoundLanding(const std::vector<ReplayInternals::ReplayStep> &steps, int fromStep)
    {
        if (fromStep < 0 || fromStep >= static_cast<int>(steps.size()))
            return fromStep;
        const int round = steps[static_cast<std::size_t>(fromStep)].roundIndex;
        const int end = roundEndStep(steps, round);
        if (fromStep < end)
            return end;
        const int nextStart = nextRoundStartStep(steps, round);
        return nextStart >= 0 ? nextStart : fromStep;
    }
}