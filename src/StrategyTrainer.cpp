#include "StrategyTrainer.hpp"
#include "BasicStrategy.hpp"
#include "Constants.hpp"
#include "DrillScorer.hpp"
#include "FontManager.hpp"
#include "Graphics.hpp"   // Graphics::makeCardSprite renders the real cards on screen (shared tilemap from game.cardTexture).

#include "TextDraw.hpp"   // R1: the ONE text-drawing layer -- this file no longer re-invents centeredText

// D6e: the deck count is D0b's authored control, consumed as published -- the range, the step,
// the clamp, the label and the value string all come from the one authored table (no hand-rolled
// rect, no second stepper, no widened Spec). Pure-logic header, no include cycle.
#include "ValueControl.hpp"

#include <algorithm>

// C4a: the Counting branch settles its practice stack from the edge the count implies on the
// wager, through the landed BasicStrategy::estimateEdgePercent -- std::lround rounds that figure
// to whole chips, so <cmath> is needed here.
#include <cmath>

// (R1) the file-local centeredText is gone: textdraw::centeredText(..., Anchor::Center) is
// the same origin math (centre of the text), and the argument order is (cx, y) before the
// colour -- every call site below was repointed.

using namespace BasicStrategy;

namespace
{
    // Faithful port of Game::giveBasicStrategyAdvice's inputs to the shared advisor primitive. Returns one of
    // H/D/S/P/R (soft 'Y'->H and pair 'M' resolve inside getRecommendedAction)
    // is exactly equivalent to what the in-game Book box shows.
    char recommendAction(const Hand& playerHand, const Hand& dealerHand)
    {
        int playerValue = playerHand.getValue();
        int dealerUpValue = dealerHand.getDealerUpCard().getBlackjackValue();
        bool hasAce = playerHand.isSoft();
        bool isPair = playerHand.size() == 2 &&
                      playerHand.getCard(0).getBlackjackValue() == playerHand.getCard(1).getBlackjackValue();
        int pairValue = isPair ? playerHand.getCard(0).getBlackjackValue() : 0;
        return getRecommendedAction(playerValue, dealerUpValue, hasAce, isPair, pairValue);
    }

    // The game's surrender key is 'Y'; basic strategy reports surrender as 'R'. Both must grade identically.
    char normalizeInput(char chosen)
    {
        if (chosen == 'y' || chosen == 'Y')
            return 'R';
        return chosen;
    }

    const char* actionName(char action)
    {
        switch (action)
        {
        case 'H': return "Hit";
        case 'D': return "Double Down";
        case 'S': return "Stand";
        case 'P': return "Split";
        case 'R': return "Surrender";
        default:  return "?";
        }
    }
}

StrategyTrainer::StrategyTrainer() = default;

void StrategyTrainer::startSession(int deckCount_, int secondsPerSession_)
{
    startSessionWith(deckCount_, secondsPerSession_, std::nullopt);
}

void StrategyTrainer::startSessionWithSeedForTest(int deckCount_, int secondsPerSession_, unsigned long long seed)
{
    startSessionWith(deckCount_, secondsPerSession_, seed);
}

// D6e: the authored row, looked up BY NAME in the one authored table (rule 7) -- the range, the
// step, the key, the label and the value string all come from it, so the screen, the key, the
// click and the dump index the same control. This round CONSUMES D0b's Spec; it does not re-author
// it and the Spec is never widened.
static const valuecontrol::Spec* drillDecksSpec()
{
    for (const valuecontrol::Spec& s : valuecontrol::authoredControls())
        if (s.name == "drill_decks")
            return &s;
    return nullptr;
}

// D6e (milestone 3): the ONE mint, the D2a-2 shape -- a base seed plus the session's counter, so
// a session's shoes are a reproducible SERIES. Pure: it advances nothing, so only the one arm door
// below can move the counter, and the value reaches the RNG only through Deck::shuffleWithSeed
// (which beginDrill already does) -- no new RNG, no second generator.
unsigned long long StrategyTrainer::drillNextSeedFor(unsigned long long baseSeed, unsigned long long runIndex) const
{
    return baseSeed + runIndex;
}

// D6e: the Counting branch's ONE arm door. Both of the branch's call sites go through here, so
// the deck count and the seed a shoe is built from are minted in one place -- never a literal at
// a call site. The deck count is the named value (the control's, clamped by the control's stepper),
// and any count stepped mid-shoe is applied HERE, at the point the shoe is re-entered -- never in
// update(), which is the one place the live shoe is advanced (OPERATOR DECISION 2026-11-28,
// answer (b): a step taken mid-shoe does not restart the running shoe).
void StrategyTrainer::startDrill(drill::CountScale scale)
{
    // A new shoe is armed, so the counter mints this session's seed and then advances.
    drillSessionSeed = drillNextSeedFor(drillBaseSeed, drillSeedIndex);
    drillSeedIndex += 1;
    // The pending count becomes the count in play -- the shoe is re-entered at the CURRENT value,
    // so no step is waiting any more and the pending value equals the one in play.
    drillDecksInPlay = drillDeckCount;
    drillDecksPending = drillDecksInPlay;

    drill::liveDrill().reset();
    drill::liveDrill().beginDrill(drill::DrillType::BetToEdge, drillDecksInPlay, drillSessionSeed, scale);

    // The branch is up: no trainer session and no chooser (the drill owns its shoe and its
    // practice stack, so tests/test_practice_chooser.cpp stays green untouched).
    branch = Branch::Counting;
    chooserActive = false;
    active = false;
    complete = false;
    drillClock_ = 0.f;
}

// The same door with the seed the caller names -- the seam that lets a test reproduce the shoe of
// the seed the panel prints. It does NOT advance the counter: replaying a printed seed is not a
// new session of the series.
void StrategyTrainer::startDrillWithSeedForTest(drill::CountScale scale, unsigned long long seed)
{
    drillSessionSeed = seed;
    drillDecksInPlay = drillDeckCount;
    drillDecksPending = drillDecksInPlay;

    drill::liveDrill().reset();
    drill::liveDrill().beginDrill(drill::DrillType::BetToEdge, drillDecksInPlay, drillSessionSeed, scale);

    branch = Branch::Counting;
    chooserActive = false;
    active = false;
    complete = false;
    drillClock_ = 0.f;
}

// D6e: one step of the deck count. The step goes through the authored Spec's own stepper, so the
// grid, the clamp and the range live THERE -- never a bounds compare here, never a widened Spec,
// and the clamp never wraps (a deck count that walked 8->1 mid-shoe is a defect). The stepped
// value is a named PENDING state: the shoe in play keeps its own count.
void StrategyTrainer::stepDrillDeckCount(int direction)
{
    const valuecontrol::Spec* decks = drillDecksSpec();
    if (!decks)
        return;
    double value = static_cast<double>(drillDeckCount);
    if (direction > 0)
        value = valuecontrol::stepUp(*decks, value).value;
    else if (direction < 0)
        value = valuecontrol::stepDown(*decks, value).value;
    drillDeckCount = static_cast<int>(value);
    // A shoe in play does not restart, so the stepped value waits as a named pending state.
    drillDecksPending = drillDecksInPlay > 0 ? drillDeckCount : -1;
}

// The named value, set directly (the *ForTest() seam for the range and the clamp cases). The
// authored Spec still owns the bounds, so a value outside them is CLAMPED here, not wrapped.
void StrategyTrainer::setDrillDeckCountForTest(int decks)
{
    const valuecontrol::Spec* spec = drillDecksSpec();
    if (!spec)
        return;
    double value = static_cast<double>(decks);
    if (value < spec->min)
        value = spec->min;
    if (value > spec->max)
        value = spec->max;
    drillDeckCount = static_cast<int>(value);
}

int StrategyTrainer::drillDeckCountForTest() const
{
    return drillDeckCount;
}

int StrategyTrainer::drillDecksPendingForTest() const
{
    return drillDecksPending;
}

int StrategyTrainer::drillDecksInPlayForTest() const
{
    return drillDecksInPlay;
}

unsigned long long StrategyTrainer::drillSessionSeedForTest() const
{
    return drillSessionSeed;
}

unsigned long long StrategyTrainer::drillSeedIndexForTest() const
{
    return drillSeedIndex;
}

// B5a: the chooser's entry state. Deliberately does NOT touch `deck`, `deckCount`, `timed` or
// secondsPerSession -- the menu row used to call startSession() here, which dealt a shoe before the player
// chose anything. A shoe is dealt only after a branch is chosen, so the tool's own entry point deals none.
void StrategyTrainer::openChooser()
{
    chooserActive = true;
    chooserRow = -1; // no row selected yet: the chooser cannot be skipped
    branch = Branch::None;
    active = false;
    complete = false;
    lastVerdict.clear();
    // D6e: a new drill session begins a NEW seed series -- the counter is reset here and nowhere
    // else, so two sessions in a row mint different seeds and a session's shoes are reproducible
    // as a series (the D2a-2 rule). The deck count is a SETTING, not a session's state, so it
    // stays exactly as the player left it.
    drillSeedIndex = 0;
}

// B5a: the only transition out of the chooser. Exactly one branch, and the chooser is gone. This does not
// start a session either -- the input path does, right after, so the tool never deals a shoe behind a
// choice the player has not confirmed, and B5a's Counting branch stays a labelled stub (no shoe, no session).
void StrategyTrainer::chooseBranch(Branch chosen)
{
    if (!chooserActive)
        return; // already past the chooser: a choosing event cannot re-pick
    branch = chosen;
    chooserActive = false;
    chooserRow = practice::indexOf(branch);
}

// B5a: move the selection. The list does not wrap, so a chooser can never be walked past its end and
// silently skipped; from the entry state (no row yet) either arrow lands on a row.
void StrategyTrainer::moveChooserRow(int direction)
{
    if (!chooserActive)
        return; // past the chooser: the arrows belong to the branch, not to the list
    chooserRow = practice::nextRow(chooserRow, direction);
}

// Shared body of startSession() and startSessionWithSeedForTest(); the seed is the only thing that differs, so the
// production and test paths cannot drift. With no seed, Deck's own RNG drives the deal order (reseeded from the OS
// each shuffle), so auto-generated questions are unpredictable; the trainer only needs to grade whatever the shoe deals.
void StrategyTrainer::startSessionWith(int deckCount_, int secondsPerSession_, std::optional<unsigned long long> seed)
{
    deckCount = deckCount_;
    // B5a: a session is a session -- if a chooser was up, it has been left by the time one starts. This
    // changes nothing about how the shoe is built (startSession()/startSessionWithSeedForTest() semantics are
    // unchanged); it only keeps the chooser and the session from being up at the same time.
    chooserActive = false;
    // Rebuild a fresh shoe and shuffle it.
    deck.create(deckCount);
    if (seed)
        deck.shuffleWithSeed(*seed);
    else
        deck.shuffle();

    stats = SessionStats{};
    elapsedSeconds = 0.0f;
    timed = secondsPerSession_ > 0;
    secondsPerSession = secondsPerSession_;
    active = true;
    complete = false;
    lastVerdict.clear();

    nextQuestion(); // present the first hand immediately so the screen is never blank on entry
}

char StrategyTrainer::loadQuestion(const Hand& playerHand, const Card& dealerUpCard)
{
    questionHand.clear();
    for (std::size_t i = 0; i < playerHand.size(); ++i)
        questionHand.addCard(playerHand.getCard(i));
    questionDealer.clear();
    questionDealer.addCard(dealerUpCard);

    computeBookAction();
    return currentCorrect;
}

bool StrategyTrainer::submitAction(char chosen)
{
    if (!active || complete)
        return false; // no live question to grade

    char answer = normalizeInput(chosen);
    bool matched = (answer == currentCorrect);

    lastVerdict = matched ? ("Correct! " + std::string(1, currentCorrect) + " - " + actionName(currentCorrect))
                          : ("Incorrect. The book says " + std::string(1, currentCorrect) + " - " + actionName(currentCorrect));

    stats.totalQuestions++;
    if (matched)
    {
        stats.correctAnswers++;
        stats.currentStreak++;
        stats.bestStreak = std::max(stats.bestStreak, stats.currentStreak);
    }
    else
    {
        stats.currentStreak = 0;
    }

    nextQuestion(); // advance to the next hand automatically after every graded answer
    return matched;
}

void StrategyTrainer::nextQuestion()
{
    if (!active)
        return;

    // A question needs two player cards plus the dealer's up-card. Fewer than three left means the shoe is spent.
    if (deck.size() < 3)
    {
        active = false;
        complete = !timed; // an untimed session ends on exhaustion; a timed one keeps running until its timer elapses
        if (lastVerdict.empty())
            lastVerdict = "Shoe finished - press Enter for a new session.";
        return;
    }

    // A natural blackjack (2 cards = 21) needs no decision
    // Rejected hands are simply removed from this training shoe (it isn't a saved record)
    int attempts = 0;
    do
    {
        questionHand.clear();
        questionHand.addCard(deck.draw());
        questionHand.addCard(deck.draw());

        questionDealer.clear();
        questionDealer.addCard(deck.draw());
        ++attempts;
    } while (questionHand.isBlackjack() && attempts < 500 && deck.size() >= 3);

    // B19 — the loop's `deck.size() >= 3` term can stop it with a blackjack still in hand: the entry guard above only
    // requires three cards, so the very first pass can draw the shoe dry. computeBookAction() would then present a
    // natural 21, which has no decision to train. Treat that as what it is -- shoe exhaustion -- and end the session
    // exactly as the exhaustion branch at the top of this function does, rather than showing the hand.
    if (questionHand.isBlackjack())
    {
        questionHand.clear();
        questionDealer.clear();
        active = false;
        complete = !timed;
        if (lastVerdict.empty())
            lastVerdict = "Shoe finished - press Enter for a new session.";
        return;
    }

    computeBookAction();
}

void StrategyTrainer::update(float deltaTime)
{
    // C4a: the Counting branch's drill runs on this machine's own updater, BEFORE the session guard
    // below -- a drill session has no trainer session and is not timed, so the guard would starve
    // it. Nothing here touches deck / active / complete / stats / questionHand: the drill owns its
    // shoe and its practice stack, and its wagers never go through Game::confirmBet (the thing that
    // escrows career money). One round per fixed interval of frames, so the cadence is the machine's
    // and not a wall-clock session timer.
    if (branch == Branch::Counting && !chooserActive)
    {
        // D6c (operator answer 8): the shoe PAUSES while the box is open. A pause is a GATE on
        // the tick below, not a timer change -- while the box is up the tick must not fire at
        // all, so no card is dealt behind an unanswered box. The 3-second hold that follows a
        // verdict is counted on this machine's own frame accumulation (never a wall-clock read,
        // and never divided by the drill's 1x/2x/4x multiplier: drillRoundSeconds() stays the
        // ONE place the multiplier is applied), so the pause is the same length at every tier.
        if (quizPaused())
        {
            if (quizHoldRemaining_ > 0.f)
            {
                quizHoldRemaining_ -= deltaTime;
                if (quizHoldRemaining_ <= 0.f)
                {
                    quizHoldRemaining_ = 0.f;
                    quizStage_ = QuizStage::Off; // the box closes: the five plays are restored
                }
            }
            return;
        }
        // D6d: the pause is a GATE on the cadence tick -- it returns BEFORE the clock accumulates,
        // so an open prompt holds the drill still without changing any timer and without being
        // scaled by the drill's own speed multiplier.
        if (promptPaused())
            return;
        drillClock_ += deltaTime;
        // D6b: the ONE place the drill's own speed is applied. The base interval stays
        // DRILL_ROUND_SECONDS; the multiplier only ever divides it, and nothing here reads or
        // writes the main game's speed -- the drill's pacing is its own, in both directions.
        if (drillClock_ < drillRoundSeconds())
            return; // not a round yet: the cadence is the machine's, so a frame cannot deal two
        drillClock_ = 0.f;
        drill::DrillScorer& live = drill::liveDrill();
        if (live.shoeIsOver())
            return; // the shoe stopped at the cut card (or ran out): the screen says so, nothing is re-dealt
        const int tc = live.trueCount();
        const int ideal = BasicStrategy::calculateRekoBet(static_cast<float>(tc), Constants::MINIMUM_BET,
                                                         Constants::MINIMUM_BET, Constants::MAXIMUM_BET);
        const int wager = live.placeWager(ideal);
        live.recordRound(tc, wager, ideal);
        // D6a (critiques.md:16): the round's cards now come from the LIVE table -- 3 NPC seats plus
        // the dealer's exposed card, dealt from the ONE shoe and acted through the ONE advisor
        // primitive. The two single-card draws the text-only drill used are replaced by this one
        // table round (the acceptance requires the count to be driven by exactly the cards on the
        // table), while the wager/recordRound/settle sequence above stays exactly as it was and the
        // shoe still shrinks every round, so the shipped screen case stays green. Guarded so no
        // card is dealt past the cut card.
        if (!live.shoeIsOver())
            live.dealTableRound();
        // D6d: the prompt's trigger, after the round's cards are on the table. A pure function of
        // the drill's OWN dealt state -- no RNG, no OS draw, no clock, no new seed. Capped per hand
        // and never fired when the seat has no recorded action or the shoe has stopped.
        if (promptOn_)
            maybeOpenPrompt(live);
        // The round's result, as the edge the count implied on the wager the player placed -- the
        // number the bet-to-edge drill exists to grade. Deterministic (no RNG, rule 3's one seam
        // stays the shoe's), and it is what makes the practice stack move while the career's does
        // not.
        const double edgePercent = static_cast<double>(BasicStrategy::estimateEdgePercent(static_cast<float>(tc)));
        // D6a: the round's result, in the table's own chip unit. The edge is a PERCENTAGE of the
        // stake, and the stake the drill can actually place is a multiple of MINIMUM_BET (placeWager
        // never bets below it), so the result is priced per minimum stake -- the same figure the
        // screen's "Practice stack" line shows. Truncating wager * edge / 100 to whole chips was
        // always 0 at these counts (a 30-chip bet at a 0.5% edge is 0.15 chips), which is why the
        // shipped C4a assertion that the stack MOVED went red when the table replaced the two-card
        // draw: the count swings harder, so the per-round figure is smaller in whole chips, not
        // larger. Nothing here is scaled to make a test pass: the figure is the edge on the unit
        // the drill stakes in, and it is the same number for the text drill and the table.
        const double units = static_cast<double>(wager) / static_cast<double>(Constants::MINIMUM_BET);
        live.settle(static_cast<int>(std::lround(units * edgePercent)));
        // D6c: the round is COMPLETE -- the box opens here, and the shoe pauses (the gate above
        // stops the next tick until the answer arrives). The ask never keeps a count of its own
        // and never starts a second shoe: it reads the drill's own stage through liveDrill().
        askQuiz();
        return;
    }

    if (!active || !timed)
        return;

    elapsedSeconds += deltaTime;
    if (elapsedSeconds >= static_cast<float>(secondsPerSession))
    {
        active = false;
        complete = true;
        lastVerdict = "Time's up! Session finished - press Enter for a new session.";
    }
}

void StrategyTrainer::computeBookAction()
{
    currentCorrect = recommendAction(questionHand, questionDealer);
}

void StrategyTrainer::draw(sf::RenderWindow& window, const sf::Texture& cardTexture) const
{
    const float w = static_cast<float>(window.getSize().x);
    const float h = static_cast<float>(window.getSize().y);
    const float cx = w / 2.0f;

    // D6a: the ONE card renderer, hoisted so both the Counting branch's table and the Basic
    // Strategy branch's question draw through it (Graphics::makeCardSprite, the shared tilemap
    // passed in -- draw() never mutates any game state). There is no second card renderer.
    auto drawCardAt = [&](const Card& card, float px, float py, float scale = 2.f) {
        sf::Sprite sprite(Graphics::makeCardSprite(card, cardTexture));
        const auto r = sprite.getTextureRect();
        sprite.setOrigin(sf::Vector2f(r.size.x / 2.f, r.size.y / 2.f));
        sprite.setScale(sf::Vector2f(scale, scale));
        sprite.setPosition(sf::Vector2f(px, py));
        window.draw(sprite);
    };

    // B5a: the row is named for what the tool already is, so the screen says the same thing as the menu.
    // Every string here comes from the pure module (PracticeChooser.hpp) -- the labels the headless ASCII
    // test asserts and the ones drawn are the same strings, so they cannot drift.
    textdraw::centeredText(window, practice::inToolTitle(), 34, cx, h * 0.09f,
                           sf::Color(255, 215, 0), textdraw::Anchor::Center);
    // The chosen branch is named under the title so the screen always says which half is running.
    const std::string branchName = practice::branchLabel(branch);
    if (!branchName.empty())
        textdraw::centeredText(window, branchName, 18, cx, h * 0.09f + 40.f,
                               sf::Color(255, 215, 0), textdraw::Anchor::Center);
    else
        textdraw::centeredText(window, practice::notCareerPlayLine(), 15, cx, h * 0.09f + 40.f,
                               sf::Color(200, 200, 200), textdraw::Anchor::Center);

    // B5a: the chooser -- two rows, drawn from the same geometry the hit-test uses, both derived from the
    // size passed in (world units, never window pixels read off a comment). Nothing is dealt here.
    if (chooserActive)
    {
        const auto rows = chooserRowRects(w, h);
        for (int i = 0; i < static_cast<int>(rows.size()); ++i)
        {
            const float rowCx = rows[i].position.x + rows[i].size.x / 2.f;
            const float rowTop = rows[i].position.y;
            const bool selected = (i == chooserRow);
            textdraw::centeredText(window, practice::branchLabel(practice::chooserRows()[static_cast<std::size_t>(i)]),
                                   selected ? 26 : 22,
                                   rowCx, rowTop + 12.f,
                                   selected ? sf::Color(255, 215, 0) : sf::Color(200, 200, 200),
                                   textdraw::Anchor::Center);
            textdraw::centeredText(window, practice::rowSubtext(i), 13, rowCx, rowTop + 40.f,
                                   sf::Color(170, 170, 170), textdraw::Anchor::Center);
        }
        textdraw::centeredText(window, practice::chooserHintLine(), 14, cx, h * 0.86f,
                               sf::Color(150, 150, 150), textdraw::Anchor::Center);
        return;
    }

    // C4a: the Counting branch is the drill B5b landed -- its own shoe, its own practice stack,
    // its own grade. The lines come from the pure accessor (countingScreenLines(), rule 7), so the
    // screen and the test share one source of truth; the positions come from the w/h parameters in
    // the same world-unit shape chooserRowRects uses (:426-441), never window pixels.
    //
    // D6a (critiques.md:16 -- "no actual cards being dealt on the screen"): the branch also plays a
    // WATCH-ONLY table. The seats and their cards are drawn from countingSeatRects(w, h) -- world
    // units from the w/h parameters only -- with the ONE card renderer (Graphics::makeCardSprite,
    // the same lambda the Basic Strategy branch uses below) and the game's own Hand/Card. Nothing
    // here grows a second layout, a second renderer or a second seat type.
    if (branch == Branch::Counting)
    {
        // D8c: every band on this screen is solved from the ONE stack -- the panel, the dealer,
        // the seats, the count box, the ask line and the tiles. Nothing below authors its own
        // fraction of the world again.
        const CountingStack L = countingStack(w, h);
        const std::vector<std::string> lines = countingScreenLines();
        // D8c: the panel draws at most L.visibleLines. The pitch compresses to the 15 pt line
        // box floor as the panel grows; past that the stack clips rather than overlapping, so a
        // long end-of-shoe summary can never push the dealer, the seats or the tiles down.
        const std::size_t drawnLines = std::min(lines.size(), static_cast<std::size_t>(std::max(1, L.visibleLines)));
        for (std::size_t i = 0; i < drawnLines; ++i)
        {
            const bool heading = (i == 0);
            textdraw::centeredText(window, lines[i], static_cast<unsigned>(heading ? L.headingPt : L.bodyPt),
                                   // D6b: the y comes from the ONE line-geometry source the --print-layout
                                   // table asks too, so the screen and the harness cannot drift apart (rule 7).
                                   cx, countingLineYAt(static_cast<int>(i), h),
                                   heading ? sf::Color(255, 215, 0) : sf::Color(225, 225, 225),
                                   textdraw::Anchor::Center);
        }

        // The table itself, under the text panel: the seats' hands, the dealer's exposed card, and
        // each seat's name + total.
        const std::vector<sf::Rect<float>> bands = countingSeatRects(w, h);
        const std::vector<drill::SeatView> seats = countingSeats();
        // D8c: the drill's card is 1.25x the table's 64, scaled with the world -- not the fixed
        // 2x (128) it drew, which is what made the table too tall for the screen.
        const float cardEdge = L.cardEdge;
        const float cardScale = cardEdge / static_cast<float>(Constants::CARD_WIDTH);
        const float fanStep = static_cast<float>(Constants::CARD_X_PADDING) * 2.f * L.scale;
        const std::size_t seatCount = std::min(seats.size(), bands.size());
        for (std::size_t s = 0; s < seatCount; ++s)
        {
            const sf::Rect<float>& band = bands[s];
            const drill::SeatView& seat = seats[s];
            const float seatCx = band.position.x + band.size.x / 2.f;
            // D8c: the cards start at the band's TOP (the stack sized the band to cards + name),
            // not 45% into a band that was 198 tall.
            const float cardsY = band.position.y;
            for (std::size_t hIdx = 0; hIdx < seat.hands.size(); ++hIdx)
            {
                const Hand& hand = seat.hands[hIdx];
                const int nCards = static_cast<int>(hand.size());
                if (nCards == 0)
                    continue;
                // The fan geometry GameRenderer::drawPlayers uses (cardFanCenterShift): a fan of n
                // cards is centred on its seat, so a long hand does not fan right into its
                // neighbour. The step is scaled down only when a fan would not fit its band.
                float step = cardEdge + fanStep;
                const float fanW = static_cast<float>(nCards) * cardEdge + static_cast<float>(nCards - 1) * fanStep;
                if (fanW > band.size.x)
                    step = band.size.x / static_cast<float>(nCards);
                const float fanLeft = seatCx - (static_cast<float>(nCards) * step) / 2.f;
                const float handY = cardsY + static_cast<float>(hIdx) * 16.f * L.scale;
                for (int c = 0; c < nCards; ++c)
                    drawCardAt(hand.getCard(c), fanLeft + static_cast<float>(c) * step + step / 2.f,
                               handY + cardEdge / 2.f, cardScale);
                textdraw::centeredText(window, seat.name + " - " + std::to_string(hand.getValue()),
                                       static_cast<unsigned>(L.seatNamePt), seatCx,
                                       L.seatNameY + static_cast<float>(hIdx) * 16.f * L.scale,
                                       sf::Color(180, 255, 180), textdraw::Anchor::Center);
            }
        }

        // The dealer's exposed card, in its own band below the panel -- the same cards the seats'
        // actions were graded against. D8c: it was pinned ABOVE the seats, which put it inside
        // the text panel; the stack gives it a band of its own.
        const std::vector<Card> dealer = drill::liveDrill().dealerCards();
        if (!dealer.empty())
        {
            drawCardAt(dealer[0], cx, L.dealerTop + cardEdge / 2.f, cardScale);
            textdraw::centeredText(window, "Dealer shows - " + dealer[0].getBlackjackValueToString(),
                                   static_cast<unsigned>(L.labelPt), cx, L.dealerLabelY,
                                   sf::Color(255, 215, 0), textdraw::Anchor::Center);
        }

        // D6c: the count box, drawn from the ONE box-geometry source (world units from the h
        // parameter only, never window pixels) -- the same shape the --print-layout table asks,
        // so the screen and the harness cannot disagree about where the box sits (rule 7). The
        // border's colour IS the verdict: neutral while the box asks, red on a wrong answer,
        // green on a right one. The box's own rows (the prompt, the typed buffer, the border
        // state word) come from quizLines(), the same source the panel's text lines come from.
        if (quizActive())
        {
            const QuizStage stage = quizStage();
            const sf::Color border = stage == QuizStage::Wrong   ? sf::Color(235, 70, 70)
                                     : stage == QuizStage::Green ? sf::Color(90, 220, 110)
                                                                : sf::Color(225, 215, 0);
            const float boxTop = L.boxFrameTop;
            // D8c: the frame's bottom comes from the stack. It was countingBoxYAt(2,h) + 26,
            // which put the whole box INSIDE the seat band -- the "Scan box overlapping cards"
            // the vision pass scored.
            const float boxBottom = L.boxFrameBottom;
            const float boxLeft = cx - w * 0.22f;
            const float boxRight = cx + w * 0.22f;
            const sf::Rect<float> frame{{boxLeft, boxTop}, {boxRight - boxLeft, boxBottom - boxTop}};
            sf::RectangleShape shape(sf::Vector2f(frame.size.x, frame.size.y));
            shape.setPosition(sf::Vector2f(frame.position.x, frame.position.y));
            shape.setFillColor(sf::Color(18, 18, 24, 235));
            shape.setOutlineColor(border);
            shape.setOutlineThickness(3.f);
            window.draw(shape);
            const std::vector<std::string> boxLines = quizLines();
            for (std::size_t i = 0; i < boxLines.size(); ++i)
                textdraw::centeredText(window, boxLines[i], static_cast<unsigned>(L.boxPt),
                                       cx, countingBoxYAt(static_cast<int>(i), h), border,
                                       textdraw::Anchor::Center);
        }
        // D6d: the five targets, drawn from the ONE geometry the hit-test and the --print-layout
        // rows ask too, filled by the light each box shows (red on a wrong click, green on the
        // truth, neutral before a click). World units from the w/h parameters only.
        const std::vector<sf::Rect<float>> boxes = promptBoxes(w, h);
        const std::vector<Action> actions = buttonActions();
        for (int i = 0; i < static_cast<int>(boxes.size()); ++i)
        {
            const PromptColour colour = promptBoxColour(i);
            sf::RectangleShape tile(sf::Vector2f(boxes[static_cast<std::size_t>(i)].size.x, boxes[static_cast<std::size_t>(i)].size.y));
            tile.setPosition(boxes[static_cast<std::size_t>(i)].position);
            tile.setFillColor(colour == PromptColour::Green ? sf::Color(60, 200, 90, 220)
                            : colour == PromptColour::Red ? sf::Color(210, 60, 60, 220)
                                                         : sf::Color(60, 60, 70, 200));
            window.draw(tile);
            if (i < static_cast<int>(actions.size()))
                textdraw::centeredText(window, std::string(1, static_cast<char>(actions[static_cast<std::size_t>(i)])),
                                       18,
                                       boxes[static_cast<std::size_t>(i)].position.x + boxes[static_cast<std::size_t>(i)].size.x / 2.f,
                                       boxes[static_cast<std::size_t>(i)].position.y + boxes[static_cast<std::size_t>(i)].size.y / 2.f,
                                       sf::Color(235, 235, 235), textdraw::Anchor::Center);
        }
        // The ask itself, from the same accessor the panel appends. D8c: the stack's ask band,
        // which sits a full ask-box below the count box -- boxes[0].position.y - 26 landed it
        // inside the box's frame.
        for (const auto& line : promptLines())
            textdraw::centeredText(window, line, static_cast<unsigned>(L.askPt), cx, L.askY,
                                   sf::Color(255, 215, 0), textdraw::Anchor::Center);

        // D6d: the drill's own HUD switch, drawn from the authored Spec -- the rect, the label and
        // the value string all come from the ONE table, so the screen and the dump cannot drift.
        for (const valuecontrol::Spec& s : valuecontrol::authoredControls())
        {
            if (s.name != "drill_npc_prompt")
                continue;
            const sf::FloatRect slot = valuecontrol::rect(s, sf::Vector2f(w, h));
            sf::RectangleShape tile(sf::Vector2f(slot.size.x, slot.size.y));
            tile.setPosition(slot.position);
            tile.setFillColor(sf::Color(40, 40, 50, 200));
            window.draw(tile);
            const double value = promptOn_ ? 1.0 : 0.0;
            textdraw::centeredText(window, s.label + ": " + valuecontrol::valueString(s, value),
                                   static_cast<unsigned>(s.fontPx),
                                   slot.position.x + slot.size.x / 2.f, valuecontrol::slotYAt(s.name, h),
                                   sf::Color(200, 200, 200), textdraw::Anchor::Center);
            break;
        }

        // The Counting branch owns its whole screen -- the text panel and the table -- so it never
        // falls through to the Basic Strategy prompt below (the shipped shape at HEAD:330).
        return;
    }

    // Basic Strategy is today's trainer, unchanged.
    textdraw::centeredText(window, "Call the play basic strategy prescribes.", 15, cx,
                           h * 0.09f + 74.f, sf::Color(200, 200, 200), textdraw::Anchor::Center);

    if (!active)
    {
        std::string prompt = lastVerdict.empty() ? "Press Enter to start." : lastVerdict;
        textdraw::centeredText(window, prompt, 20, cx, h * 0.46f,
                               sf::Color(235, 235, 235), textdraw::Anchor::Center);
        textdraw::centeredText(window, "Enter: start / restart    Esc: back to menu", 14, cx,
                               h * 0.46f + 38.f, sf::Color(150, 150, 150), textdraw::Anchor::Center);
        return;
    }

    const float cardEdge = static_cast<float>(Constants::CARD_WIDTH) * 2.f;
    const float cardsMidY = h * 0.39f;
    const int playerCount = static_cast<int>(questionHand.size());
    const float gap = 28.f;
    const float playerTotalW = playerCount > 0 ?
        static_cast<float>(playerCount) * cardEdge + static_cast<float>(playerCount - 1) * gap : 0.f;
    const float playerCx = cx - cardEdge * 1.5f;
    for (int i = 0; i < playerCount; ++i)
    {
        const float px = playerCx - playerTotalW / 2.f + i * (cardEdge + gap) + cardEdge / 2.f;
        drawCardAt(questionHand.getCard(i), px, cardsMidY);
    }

    const float dealerCx = cx + cardEdge * 1.5f;
    if (questionDealer.size() > 0)
        drawCardAt(questionDealer.getCard(0), dealerCx, cardsMidY);

    textdraw::centeredText(window, "Your hand - " + std::to_string(questionHand.getValue()),
                           18, playerCx, cardsMidY + cardEdge / 2.f + 30.f,
                           sf::Color(230, 230, 230), textdraw::Anchor::Center);
    if (questionDealer.size() > 0)
        textdraw::centeredText(window, "Dealer shows - " + questionDealer.getCard(0).getBlackjackValueToString(),
                               18, dealerCx, cardsMidY + cardEdge / 2.f + 30.f,
                               sf::Color(255, 215, 0), textdraw::Anchor::Center);

    std::string statsText = "Accuracy " + std::to_string(static_cast<int>(stats.accuracyPercent() + 0.5f)) + "%" +
                            "   Correct " + std::to_string(stats.correctAnswers) + "/" +
                            std::to_string(stats.totalQuestions) + "   Streak " + std::to_string(stats.currentStreak);
    textdraw::centeredText(window, statsText, 16, cx, h * 0.565f,
                           sf::Color(220, 220, 220), textdraw::Anchor::Center);

    if (complete)
    {
        std::string summary = "Session over - Accuracy " + std::to_string(static_cast<int>(stats.accuracyPercent() + 0.5f)) + "%" +
                              "   Best streak " + std::to_string(stats.bestStreak);
        textdraw::centeredText(window, summary, 24, cx, h * 0.50f,
                               sf::Color(255, 215, 0), textdraw::Anchor::Center);
        textdraw::centeredText(window, "Press Enter for a new session", 15, cx,
                               h * 0.50f + 40.f, sf::Color(150, 150, 150), textdraw::Anchor::Center);
        return;
    }

    const float buttonY = h * 0.68f;
    const auto rects = buttonRects(w, h);
    int hovered = -1;
    const sf::Vector2f mouse(sf::Mouse::getPosition(window));
    for (int i = 0; i < 5; ++i)
        if (mouse.x >= rects[i].position.x && mouse.x <= rects[i].position.x + rects[i].size.x &&
            mouse.y >= rects[i].position.y && mouse.y <= rects[i].position.y + rects[i].size.y)
        {
            hovered = i;
            break;
        }

    const std::vector<Action>& actions = buttonActions();
    for (int i = 0; i < 5; ++i)
    {
        const auto& rect = rects[i];
        sf::RectangleShape bg(sf::Vector2f(rect.size.x, rect.size.y));
        bg.setPosition(sf::Vector2f(rect.position.x, rect.position.y));
        bg.setFillColor(i == hovered ? sf::Color(70, 70, 100) : sf::Color(45, 45, 62));
        window.draw(bg);
        if (i == hovered)
        {
            sf::RectangleShape frame(sf::Vector2f(rect.size.x + 4.f, rect.size.y + 4.f));
            frame.setPosition(sf::Vector2f(rect.position.x - 2.f, rect.position.y - 2.f));
            frame.setFillColor(sf::Color(255, 215, 0));
            window.draw(frame);
        }
        textdraw::centeredText(window, actionName(static_cast<char>(actions[i])),
                               20, rect.position.x + rect.size.x / 2.f,
                               rect.position.y + rect.size.y / 2.f,
                               sf::Color(255, 255, 255), textdraw::Anchor::Center);
    }

    const float keyHintY = buttonY + 46.f;
    textdraw::centeredText(window, "Keyboard:   H=Hit   D=Double Down   S=Stand   P=Split   Y or R=Surrender",
                           13, cx, keyHintY, sf::Color(150, 150, 150), textdraw::Anchor::Center);

    if (!lastVerdict.empty())
        textdraw::centeredText(window, lastVerdict, 18, cx, keyHintY + 28.f,
                               sf::Color(255, 235, 130), textdraw::Anchor::Center);

    if (!timed)
        textdraw::centeredText(window, "Cards left: " + std::to_string(remainingCardsForTest()),
                               12, cx, h - 24.f, sf::Color(120, 120, 120), textdraw::Anchor::Center);
}

std::vector<StrategyTrainer::Action> StrategyTrainer::buttonActions()
{
    return { Action::Hit, Action::DoubleDown, Action::Stand, Action::Split, Action::Surrender };
}

std::vector<sf::Rect<float>> StrategyTrainer::buttonRects(float w, float h) const
{
    std::vector<sf::Rect<float>> rects;
    const float cx = w / 2.0f;
    const float buttonH = 56.f;
    const float gap = 16.f;
    const float availW = w * 0.84f;
    const float btnW = (availW - 4.f * gap) / 5.f;
    const float totalW = btnW * 5.f + 4.f * gap;
    const float startX = cx - totalW / 2.f;
    const float buttonY = h * 0.68f;
    for (int i = 0; i < 5; ++i)
        rects.emplace_back(sf::Rect<float>(sf::Vector2f(startX + i * (btnW + gap), buttonY - buttonH / 2.f), sf::Vector2f(btnW, buttonH)));
    return rects;
}

int StrategyTrainer::buttonIndexAt(float x, float y, float w, float h) const
{
    const auto rects = buttonRects(w, h);
    for (int i = 0; i < static_cast<int>(rects.size()); ++i)
    {
        const float left = rects[i].position.x;
        const float top = rects[i].position.y;
        const float right = left + rects[i].size.x;
        const float bottom = top + rects[i].size.y;
        if (x >= left && x <= right && y >= top && y <= bottom)
            return i;
    }
    return -1;
}

// B5a: the chooser's two rows, derived from the size passed in -- the same shape as buttonRects (world
// units from w/h, one source of truth shared by draw() and the hit-test). The rows are a list, so they
// are layout: full-width bands, centred, spaced off h.
std::vector<sf::Rect<float>> StrategyTrainer::chooserRowRects(float w, float h) const
{
    std::vector<sf::Rect<float>> rects;
    const int count = practice::rowCount();
    if (count <= 0)
        return rects;
    const float bandW = w * 0.84f;
    const float bandH = 56.f;
    const float gap = 24.f;
    const float totalH = static_cast<float>(count) * bandH + static_cast<float>(count - 1) * gap;
    const float startY = h * 0.30f;
    const float startX = w / 2.0f - bandW / 2.f;
    for (int i = 0; i < count; ++i)
        rects.emplace_back(sf::Rect<float>(sf::Vector2f(startX, startY + i * (bandH + gap)), sf::Vector2f(bandW, bandH)));
    return rects;
}

// B5a: the row under (x,y), or -1 if outside every row -- the same hit-test shape as buttonIndexAt, so
// a click chooses exactly the row that is drawn.
int StrategyTrainer::chooserIndexAt(float x, float y, float w, float h) const
{
    const auto rects = chooserRowRects(w, h);
    for (int i = 0; i < static_cast<int>(rects.size()); ++i)
    {
        const float left = rects[i].position.x;
        const float top = rects[i].position.y;
        const float right = left + rects[i].size.x;
        const float bottom = top + rects[i].size.y;
        if (x >= left && x <= right && y >= top && y <= bottom)
            return i;
    }
    return -1;
}

// C4a: the Counting branch's drill screen, as the lines it shows. Pure -- no window, no Game&
// (rule 7): the strings draw() renders and the test asserts come from ONE place, so they cannot
// drift apart and the ASCII guard (U13) reaches them headlessly. Every number comes from the
// landed drill's own read-out, so nothing here re-implements it (its shoe, its stack, its grade)
// and nothing here reaches a *ForTest() accessor -- production names only.
std::vector<std::string> StrategyTrainer::countingScreenLines()
{
    std::vector<std::string> lines;
    drill::DrillScorer& live = drill::liveDrill();
    lines.push_back(drill::drillTitleLine());
    // D6b: the footer, appended as the LAST line of every path -- it names the two controls the
    // branch owns, so the reveal key is discoverable on the panel and resolvable by name from
    // --print-layout (the `reveal` row). ASCII (U13); it names the action the key takes NOW. The
    // three tiers and their pacing are spelled out here rather than one of them being claimed,
    // because this accessor is static (the speed is an instance's own state, asserted through
    // drillRoundSeconds()) and a second copy of it here would be a second source of truth.
    const std::string footer = std::string(countRevealed_ ? "C: hide the count" : "C: show the count") +
                               "    F: speed Steady (1x) / Brisk (2x) / Rapid (4x)";
    // D6a (milestone 4: join, do not delete): every line this accessor emits today is still here.
    // The end-of-shoe summary is APPENDED to the panel, only once the shoe has stopped, so the
    // text panel and the table come from one source -- the summary is not a second screen.
    if (live.shoeIsOver())
    {
        lines.push_back("The drill's shoe is done. Enter: start a new drill    Esc: back to menu");
        // The summary is the drill's own accessor -- the same one the machine's named seam
        // delegates to, so the panel and the table cannot drift apart.
        for (const auto& line : live.summaryLines())
        {
            // D6b (operator D6b-2): the count stays hidden at the shoe's end -- only the summary's
            // count line is masked, and only in this display copy. The drill's own summaryLines()
            // stays verbatim (its named seam, countingSummaryLines(), is untouched), and Penetration
            // / Hands played / Practice stack stay exactly as they are.
            if (!countRevealed_ && line.compare(0, 12, "End of shoe:") == 0)
                lines.push_back("End of shoe: the count is hidden - press C to reveal");
            else
                lines.push_back(line);
        }
        lines.push_back(footer);
        return lines;
    }
    if (live.shoeRemaining() <= 0)
    {
        lines.push_back("The drill's shoe is done. Enter: start a new drill    Esc: back to menu");
        lines.push_back(footer);
        return lines;
    }
    // The count, labelled with the scale it teaches -- a bare number would let a Reko count be
    // read as a true count and graded against the wrong number (the idea's gotch).
    // D6b: the drill exists to train the COUNT, so by default the number is not handed to the
    // player. The scale's label stays on the line (the shipped C4a case requires it, and a hidden
    // line that dropped the label would not say which scale is being hidden) -- the digits go, and
    // the running count is gone from the panel entirely. Revealed, today's line is emitted verbatim.
    if (countRevealed_)
        lines.push_back(live.countLabel() + ": " + std::to_string(live.trueCount()) +
                        "   (running " + std::to_string(live.runningCount()) + ")");
    else
        lines.push_back(live.countLabel() + ": hidden - press C to reveal");
    // D6e (milestone 5): the deck count and the seed this session minted, on the panel, from the
    // ONE line source the screen and the test share (rule 7). The count and the value string come
    // from D0b's authored Spec -- valueString is the published API, so the label, the number's
    // format and the range live in the table, not here. Joined AFTER the count line, so the
    // shipped `count->index == 1` dump assertion and the count line's own index stay true.
    if (const valuecontrol::Spec* decks = drillDecksSpec())
        lines.push_back(decks->label + ": " + valuecontrol::valueString(*decks, static_cast<double>(drillDecksInPlay)) +
                           "    seed #" + std::to_string(drillSessionSeed));
    lines.push_back("Practice stack: " + std::to_string(live.practiceBankroll()) +
                    "   Cards left: " + std::to_string(live.shoeRemaining()));
    const drill::Score grade = live.score();
    lines.push_back(drill::gradeLine());
    // The running grade. `correlation` is only printed when it is defined -- an all-bets-identical
    // series has a zero Pearson denominator, so a bare 1.0 would tell a flat bettor they bet the
    // count perfectly, which is the exact lie this drill exists to prevent.
    std::string running = "Samples: " + std::to_string(grade.sampleSize) +
                          "   Mean error: " + std::to_string(grade.meanAbsoluteError);
    if (grade.correlationDefined)
        running += "   Correlation: " + std::to_string(grade.correlation);
    else
        running += "   Correlation: n/a";
    lines.push_back(running);
    lines.push_back(drill::notCareerPlayLine());
    // D6c: the count box's rows are APPENDED here -- every line the branch draws today stays,
    // and the footer stays the LAST line of the panel (the shipped cases read it off lines.back()
    // and the --print-layout `reveal` row is index-derived from the live set's size, so both
    // move together). While the box is open the asked rows carry the prompt and the typed
    // buffer and NO answer: the number the drill exists to train is not handed over. The wrong
    // row is the ONE reveal (the running count, verbatim from the drill's own read-out) -- the
    // single exception to D6b's no-auto-reveal, and only in this display copy: the drill's own
    // summaryLines() stays byte-for-byte as it is.
    for (const auto& line : quizLines())
        lines.push_back(line);
    lines.push_back(footer);
    // D6d: the ask and the verdict, appended ONLY when the modifier is on. With it off this
    // accessor emits today's lines byte-for-byte and the footer above stays the last line.
    for (const auto& line : promptLines())
        lines.push_back(line);
    return lines;
}

// D6b: the drill's own state. The visibility is a shared module-scope state because the pure line
// accessor that owns the panel is static (it reads the drill through drill::liveDrill(), the same
// door the branch uses at runtime) -- so the state it reads is shared on the same footing.
bool StrategyTrainer::countRevealed()
{
    return countRevealed_;
}

void StrategyTrainer::toggleCountRevealed()
{
    countRevealed_ = !countRevealed_;
}

void StrategyTrainer::setCountRevealedForTest(bool revealed)
{
    countRevealed_ = revealed;
}

// D6c: the count quiz's ONE named state. The stage IS the pause -- while it is anything other
// than Off the cadence tick is gated in update() and the five plays are suspended in the input
// path, so there is no second boolean beside it (D6d's prompt shares this one gate). The state
// is shared at module scope on the same footing as the visibility above and the drill singleton
// the branch reads through: the pure line accessor is static, so the state it reads is too, and
// every case sets it explicitly at its top. The quiz keeps NO count of its own -- the typed
// buffer is the only string it holds, and the answer is graded against the drill's read-outs.
bool StrategyTrainer::quizActive()
{
    return quizStage_ != QuizStage::Off;
}

StrategyTrainer::QuizStage StrategyTrainer::quizStage()
{
    return quizStage_;
}

bool StrategyTrainer::quizPaused()
{
    return quizStage_ != QuizStage::Off;
}

// Open the box at the end of a round: stage 1 asks the RUNNING count on every scale. The ask
// reads no count itself -- it only names the stage the answer is graded against.
void StrategyTrainer::askQuiz()
{
    quizStage_ = QuizStage::Running;
    quizBuffer_.clear();
    quizHoldRemaining_ = 0.f;
}

// One typed key. `code` is the ASCII code the input path maps a key onto (a digit, '+' or '-'),
// so this module never reaches an SFML key enum. The buffer is bounded so a held key cannot
// grow an unbounded string.
void StrategyTrainer::appendQuizKey(int code)
{
    if (quizStage_ == QuizStage::Off)
        return;
    if (code == '+' || code == '-' || (code >= '0' && code <= '9'))
    {
        if (quizBuffer_.size() < 8u)
            quizBuffer_.push_back(static_cast<char>(code));
    }
}

void StrategyTrainer::quizBackspace()
{
    if (!quizBuffer_.empty())
        quizBuffer_.pop_back();
}

std::string StrategyTrainer::quizBufferForTest()
{
    return quizBuffer_;
}

void StrategyTrainer::setQuizBufferForTest(const std::string& typed)
{
    quizBuffer_.clear();
    for (const char c : typed)
        if (c == '+' || c == '-' || (c >= '0' && c <= '9'))
            if (quizBuffer_.size() < 8u)
                quizBuffer_.push_back(c);
}

void StrategyTrainer::setQuizForTest(QuizStage stage)
{
    quizStage_ = stage;
    if (stage == QuizStage::Off)
    {
        quizBuffer_.clear();
        quizHoldRemaining_ = 0.f;
    }
}

// Grade the typed buffer against the drill's OWN read-outs (ONE SCORER): stage 1 against
// runningCount(), stage 2 against trueCount(). A buffer that is empty, a bare '-', or that does
// not parse is simply NOT correct -- never a crash, never a silent 0. The quiz keeps no count
// of its own and never re-derives one.
//
// The verdicts: a wrong running answer goes red AND reveals the running count (the one
    // exception to D6b's no-auto-reveal, and only in this display copy). A right running answer
    // escalates to the true count; a right answer there goes green. On a single-count scale the
    // box asks ONCE: DrillScorer::trueCount() returns the running count itself for Reko
    // ("Reko is unbalanced so the running count IS the betting count"), so a second question
    // would grade ONE number twice -- a fake skill. The scale is read from the drill's own
    // label, never from a second enum, and the ANSWER is still graded only against the drill's
    // runningCount()/trueCount() read-outs.
void StrategyTrainer::submitQuizAnswer()
{
    drill::DrillScorer& live = drill::liveDrill();

    // Sanitise: only ASCII digits and a leading minus are a number; an empty buffer, a bare
    // '-', or something that does not parse is simply NOT correct -- never a crash, never a
    // silent 0.
    std::string digits;
    for (const char c : quizBuffer_)
        if (c >= '0' && c <= '9')
            digits.push_back(c);
    const bool negative = !quizBuffer_.empty() && quizBuffer_.front() == '-';
    const bool parseable = !digits.empty() && digits.size() <= 7u;

    const int typed = parseable ? std::stoi((negative ? "-" : "") + digits) : 0;
    const bool hasTrueCount = live.countLabel() != drill::countScaleLabel(drill::CountScale::Reko);

    if (quizStage_ == QuizStage::Running)
    {
        if (parseable && typed == live.runningCount())
        {
            // Right: on a scale with a separate true count, ask for it; on a single-count scale
            // the one answer IS the whole quiz, so it goes green here.
            quizStage_ = hasTrueCount ? QuizStage::True : QuizStage::Green;
        }
        else
            quizStage_ = QuizStage::Wrong; // the reveal is the box's own row (quizLines()), never
            // a change to the drill's visibility state -- D6b's hidden/revealed contract stays as
            // shipped, and the panel's count line stays exactly as D6b left it.
    }
    else if (quizStage_ == QuizStage::True)
    {
        if (parseable && typed == live.trueCount())
            quizStage_ = QuizStage::Green;
        else
            quizStage_ = QuizStage::Wrong;
    }

    // A verdict (right or wrong) closes the box after the hold; an escalation keeps it open and
    // asks again, so the shoe stays paused until the player has answered every stage.
    if (quizStage_ == QuizStage::Wrong || quizStage_ == QuizStage::Green)
        quizHoldRemaining_ = QUIZ_HOLD_SECONDS;
    else
        quizBuffer_.clear();
}

// D6c: the box's own rows -- the prompt that names the keys and the minus sign, the typed
// buffer, and the border state word. ASCII (U13): a minus sign '-', never a Unicode dash. The
// asked rows carry NO answer: the number the drill exists to train is not handed over while the
// box is open. The wrong row is the ONE reveal (the running count, verbatim from the drill).
std::vector<std::string> StrategyTrainer::quizLines()
{
    std::vector<std::string> lines;
    if (quizStage_ == QuizStage::Off)
        return lines;
    drill::DrillScorer& live = drill::liveDrill();

    std::string prompt;
    if (quizStage_ == QuizStage::Running)
        prompt = "Count box: type the RUNNING count. Keys: the digit keys, + for plus, - for minus, Enter submits";
    else if (quizStage_ == QuizStage::True)
        prompt = "Count box: now type the TRUE count. Keys: the digit keys, + for plus, - for minus, Enter submits";
    else if (quizStage_ == QuizStage::Wrong)
        prompt = "Count box: wrong - the running count is " + std::to_string(live.runningCount()) +
                 ". Enter: continue";
    else
        prompt = "Count box: correct - all green. Enter: continue";
    lines.push_back(prompt);
    lines.push_back("You typed: " + quizBuffer_);

    std::string state;
    if (quizStage_ == QuizStage::Wrong)
        state = "border: red";
    else if (quizStage_ == QuizStage::Green)
        state = "border: green";
    else
        state = "border: asking";
    lines.push_back(state);
    return lines;
}

// D8c: the ONE stack the Counting screen is solved from. Top-anchored, every band scaled by
// h/WINDOW_HEIGHT so the ratios hold at 1600x900 and 900x560, and driven by the panel's OWN
// line count -- which is data (3 lines at the shoe's end, 9 mid-shoe, more with the deck/seed
// line), read from the same accessor the screen draws from. The design units below are the
// 900-tall numbers; the whole stack fits in 707 of them, so at 900x560 it is 440 of 560.
StrategyTrainer::CountingStack StrategyTrainer::countingStack(float /*w*/, float h)
{
    const float s = h / static_cast<float>(Constants::WINDOW_HEIGHT);
    CountingStack L;
    L.scale = s;

    // The shipped noto font's line box is 1.362 * pt (ascent + descent) -- the same box the
    // overlap guard measures from the real face. Every gap below is DERIVED from the two boxes it
    // has to clear, so no band is a bare magic number. This is the fix for the screen's root
    // defect: the strings were drawn at fixed pt literals (24/15/16/14) while every band was a
    // fraction of the world, so at 1024x640 and 900x560 the bands shrank and the text boxes did
    // not -- the pitch collapsed under the line box and the count box's frame climbed over the
    // seat names.
    constexpr float kLineBox = 1.362f;

    L.cardEdge = 80.f * s;   // the drill's card: 1.25x the table's 64, not the 2x it drew
    // D8c: the floors are READABILITY floors, not arithmetic ones. The first cut floored at
    // 9 pt and the vision pass scored the 900x560 screen "Text is extremely small and
    // unreadable" -- a layout that fits by making the words illegible has not fit, it has
    // cheated. 11 pt is the floor; when the stack cannot fit at the floor the panel CLIPS
    // (visibleLines) rather than shrinking the type further.
    L.headingPt = std::max(15.f, 24.f * s);
    L.bodyPt = std::max(11.f, 15.f * s);
    L.labelPt = std::max(13.f, 16.f * s);
    L.seatNamePt = std::max(11.f, 14.f * s);
    L.boxPt = std::max(11.f, 15.f * s);
    L.askPt = std::max(11.f, 15.f * s);

    const float headBox = kLineBox * L.headingPt;
    const float bodyBox = kLineBox * L.bodyPt;
    const float labelBox = kLineBox * L.labelPt;
    const float nameBox = kLineBox * L.seatNamePt;
    const float boxBox = kLineBox * L.boxPt;
    const float askBox = kLineBox * L.askPt;

    // The branch's own title block sits above the panel: "PRACTICE TOOL" at 0.09*h in 34 pt and
    // the 18 pt branch name at 0.09*h + 40 (src/StrategyTrainer.cpp:488-492). The panel's heading
    // starts below BOTH. The first cut put the panel at 54 design units and the vision pass
    // scored the title colliding with the panel's lines at 900x560.
    const float titleBlockBottom = h * 0.09f + 40.f + kLineBox * 18.f / 2.f;
    L.titleY = std::max(198.f * s, titleBlockBottom + headBox / 2.f + 8.f);

    L.linePitch = std::max(bodyBox + 3.f, 24.f * s);
    L.bodyTop = L.titleY + headBox / 2.f + bodyBox / 2.f + 6.f;

    // The panel's line count is DATA, read from the ONE accessor the screen draws from.
    const int n = std::max(2, static_cast<int>(countingScreenLines().size()));
    L.panelBottom = L.bodyTop + static_cast<float>(n - 2) * L.linePitch + bodyBox / 2.f;

    L.dealerTop = L.panelBottom + 6.f;
    L.dealerLabelY = L.dealerTop + L.cardEdge + labelBox / 2.f + 4.f;

    L.seatTop = L.dealerLabelY + labelBox / 2.f + 6.f;
    L.seatNameY = L.seatTop + L.cardEdge + nameBox / 2.f + 4.f;
    L.seatHeight = L.seatNameY + nameBox / 2.f - L.seatTop;

    // D8c: the 16 is the seat-name box's half, the box row's half, the frame's 6-unit pad and
    // 5 units of real clearance. The frame's top is derived from boxTop, so a pad added to the
    // frame comes OUT of this gap -- the first cut kept the old 5 and the frame's pad ate it,
    // putting the frame 1.0 units over all three seat names (the guard caught it at 1600x900).
    L.boxTop = L.seatNameY + nameBox / 2.f + boxBox / 2.f + 16.f;
    L.boxPitch = std::max(boxBox + 3.f, 24.f * s);
    L.boxBottom = L.boxTop + 2.f * L.boxPitch + boxBox / 2.f + 6.f;
    L.boxFrameTop = L.boxTop - boxBox / 2.f - 6.f;
    L.boxFrameBottom = L.boxBottom + 6.f;

    // The ask sits below the count box's FRAME, not below boxBottom -- the frame extends 6
    // units past it, and the ask's own box reaches askBox/2 above its centre. 10 = the 6-unit
    // frame pad plus 4 units of real clearance.
    L.askY = L.boxFrameBottom + askBox / 2.f + 4.f;
    L.tileTop = L.askY + askBox / 2.f + 4.f;
    L.tileHeight = 44.f * s;

    // The panel CLIPS when the stack would run past the world. The pitch is already at its floor,
    // so the only honest answer left is to draw fewer lines -- an omitted line is a line the
    // screen says it omitted, never a line that overlaps its neighbour.
    L.visibleLines = n;
    const float stackBottom = L.tileTop + L.tileHeight;
    if (stackBottom > h)
    {
        const float belowPanel = stackBottom - L.panelBottom;   // everything under the panel
        const float room = h - belowPanel - (L.bodyTop + bodyBox / 2.f);
        L.visibleLines = std::max(2, static_cast<int>(room / L.linePitch) + 2);
    }
    return L;
}

// D8c: the card rects the screen draws, computed with the SAME fan math draw() uses -- the
// dealer's exposed card and every seat hand's fan bounding box. The guard reads this so a card
// landing on a text line is a collision it can see.
std::vector<sf::Rect<float>> StrategyTrainer::countingCardRects(float w, float h) const
{
    const CountingStack L = countingStack(w, h);
    const float cx = w / 2.f;
    std::vector<sf::Rect<float>> rects;

    const std::vector<Card> dealer = drill::liveDrill().dealerCards();
    if (!dealer.empty())
        rects.push_back(sf::Rect<float>(sf::Vector2f(cx - L.cardEdge / 2.f, L.dealerTop),
                                        sf::Vector2f(L.cardEdge, L.cardEdge)));

    const std::vector<sf::Rect<float>> bands = countingSeatRects(w, h);
    const std::vector<drill::SeatView> seats = countingSeats();
    const float fanStep = static_cast<float>(Constants::CARD_X_PADDING) * 2.f * L.scale;
    const std::size_t seatCount = std::min(seats.size(), bands.size());
    for (std::size_t s = 0; s < seatCount; ++s)
    {
        const sf::Rect<float>& band = bands[s];
        const drill::SeatView& seat = seats[s];
        const float seatCx = band.position.x + band.size.x / 2.f;
        const float cardsY = band.position.y;
        for (std::size_t hIdx = 0; hIdx < seat.hands.size(); ++hIdx)
        {
            const Hand& hand = seat.hands[hIdx];
            const int nCards = static_cast<int>(hand.size());
            if (nCards == 0)
                continue;
            float step = L.cardEdge + fanStep;
            const float fanW = static_cast<float>(nCards) * L.cardEdge +
                               static_cast<float>(nCards - 1) * fanStep;
            if (fanW > band.size.x)
                step = band.size.x / static_cast<float>(nCards);
            const float fanLeft = seatCx - (static_cast<float>(nCards) * step) / 2.f;
            const float handY = cardsY + static_cast<float>(hIdx) * 16.f * L.scale;
            // Each card is centred on fanLeft + c*step + step/2 and spans cardEdge/2 either
            // side, so the fan's box runs from the leftmost card's left edge to the rightmost
            // card's right edge.
            const float x0 = fanLeft + (step - L.cardEdge) / 2.f;
            const float width = static_cast<float>(nCards - 1) * step + L.cardEdge;
            rects.push_back(sf::Rect<float>(sf::Vector2f(x0, handY),
                                            sf::Vector2f(width, L.cardEdge)));
        }
    }
    return rects;
}

// D6c: the ONE box-geometry source, the same idiom as the line source below -- world units
// from the height passed in, never window pixels. The box sits below the panel's rows, and the
// prompt row (index 0) is below the count row, as the by-name layout case asserts.
// D8c: it reads the stack, so the box can never land inside the seat band again.
float StrategyTrainer::countingBoxYAt(int index, float h)
{
    const CountingStack L = countingStack(0.f, h);
    return L.boxTop + static_cast<float>(index) * L.boxPitch;
}

// D6d: the prompt's own modifier and its doors, on the same module-scope footing as the visibility
// above -- the line accessor that owns the panel is static, so the state it reads is too.
bool StrategyTrainer::promptOn()
{
    return promptOn_;
}

void StrategyTrainer::togglePrompt()
{
    promptOn_ = !promptOn_;
    if (!promptOn_)
    {
        promptState_ = PromptState::Off;
        promptClicked_ = 0;
        promptSeat_ = -1;
        promptHand_ = -1;
        promptsThisHand_ = 0;
        for (int i = 0; i < 5; ++i)
            promptBoxColours_[i] = PromptColour::None;
    }
}

void StrategyTrainer::setPromptOnForTest(bool on)
{
    promptOn_ = on;
    if (!on)
    {
        promptState_ = PromptState::Off;
        promptClicked_ = 0;
        promptSeat_ = -1;
        promptHand_ = -1;
        promptsThisHand_ = 0;
        for (int i = 0; i < 5; ++i)
            promptBoxColours_[i] = PromptColour::None;
    }
}

// D6d: is a prompt open, and is the cadence tick held behind it? The pause is a GATE on the tick
// (update() returns before the clock accumulates), never a timer change and never scaled by the
// drill's own speed multiplier.
bool StrategyTrainer::promptActive()
{
    return promptOn_ && (promptState_ == PromptState::Asked);
}

bool StrategyTrainer::promptPaused()
{
    return promptActive();
}

StrategyTrainer::PromptState StrategyTrainer::promptState() const
{
    return promptState_;
}

char StrategyTrainer::promptCorrectAction() const
{
    return promptCorrect_;
}

char StrategyTrainer::promptClickedAction() const
{
    return promptClicked_;
}

bool StrategyTrainer::promptIsRight() const
{
    return promptState_ == PromptState::Right;
}

int StrategyTrainer::promptSeat() const
{
    return promptSeat_;
}

int StrategyTrainer::promptHand() const
{
    return promptHand_;
}

StrategyTrainer::PromptColour StrategyTrainer::promptBoxColour(int index) const
{
    if (index < 0 || index >= 5)
        return PromptColour::None;
    return promptBoxColours_[index];
}

// D6d: the click that resolves the prompt. It stores the letter clicked, sets the light on the
// clicked box and (when wrong) the light on the truth, and clears the pause so the drill resumes.
void StrategyTrainer::clickPrompt(int index)
{
    // With the modifier off or no prompt asked, a click resolves nothing.
    if (!promptOn_ || promptState_ == PromptState::Off)
        return;
    const std::vector<StrategyTrainer::Action> actions = buttonActions();
    if (index < 0 || index >= static_cast<int>(actions.size()))
        return;
    const char chosen = static_cast<char>(actions[static_cast<std::size_t>(index)]);
    promptClicked_ = chosen;
    const bool right = (chosen == promptCorrect_);
    promptState_ = right ? PromptState::Right : PromptState::Wrong;
    for (int i = 0; i < 5; ++i)
        promptBoxColours_[i] = PromptColour::None;
    promptBoxColours_[index] = right ? PromptColour::Green : PromptColour::Red;
    if (!right)
    {
        for (int i = 0; i < static_cast<int>(actions.size()); ++i)
            if (static_cast<char>(actions[static_cast<std::size_t>(i)]) == promptCorrect_)
                promptBoxColours_[i] = PromptColour::Green;
    }
}

// D6d: the prompt's trigger. A pure function of the drill's OWN dealt state -- the round ordinal,
// the cards dealt and the running count -- so the sequence reproduces from the shoe's seed with no
// RNG, no OS draw and no clock anywhere on the path. Capped per hand, and never fired when the
// seat it would ask about has no recorded action or the shoe has stopped.
void StrategyTrainer::maybeOpenPrompt(drill::DrillScorer& live)
{
    if (promptActive())
        return; // one open prompt at a time: the pause already holds the drill still
    if (live.shoeIsOver())
        return;

    const int hand = live.handsPlayed();
    if (hand != promptHand_)
    {
        promptHand_ = hand;
        promptsThisHand_ = 0;
    }
    if (promptsThisHand_ >= MAX_PROMPTS_PER_HAND)
        return;

    // The round ordinal the table has played -- the drill's own dealt state, not a draw. The
    // cadence is a fixed stride over that state, so the sequence reproduces from the shoe's seed.
    const int round = (hand + 2) / 3;
    if (round < 1)
        return; // the first round's cards are on the table, so the ask can be about them
    if (round % 2 == 0)
        return; // every other table round asks: a stride, never a draw

    const int seatCount = drill::TABLE_SEATS;
    const std::vector<drill::SeatView> views = live.seats();
    if (views.empty())
        return;
    const int seatIndex = (round + live.cardsDealt() / 7 + live.runningCount() + 1024) % seatCount;
    if (seatIndex < 0)
        return;
    if (seatIndex >= static_cast<int>(views.size()))
        return;
    const drill::SeatView& view = views[static_cast<std::size_t>(seatIndex)];
    if (view.actions.empty())
        return; // no recorded situation: there is nothing to ask about

    // The truth: ONE call to the ONE advisor primitive, from the inputs the seat's own record
    // stores. No second table, no re-derivation, and the chart file is untouched.
    const drill::SeatAction& acted = view.actions.back();
    promptSeat_ = seatIndex;
    promptCorrect_ = BasicStrategy::getRecommendedAction(acted.playerValue, acted.dealerUpValue,
                                                         acted.hasAce, acted.isPair, acted.pairValue);
    promptState_ = PromptState::Asked;
    promptClicked_ = 0;
    for (int i = 0; i < 5; ++i)
        promptBoxColours_[i] = PromptColour::None;
    ++promptsThisHand_;
}

// D6d: the five targets, in the fixed buttonActions() order (H, D, S, P, R), in world units from
// the w/h parameters only -- never window pixels, never a pixel literal read off a comment. The row
// sits in a band clear of the seat bands: below them when that fits, above them when it does not,
// always inside the view. Pairwise non-overlapping at 1280x720 and 1024x640.
std::vector<sf::Rect<float>> StrategyTrainer::promptBoxes(float w, float h) const
{
    std::vector<sf::Rect<float>> boxes;
    const float availW = w * 0.84f;
    const float gap = 16.f;
    const float boxW = (availW - 4.f * gap) / 5.f;
    const float totalW = boxW * 5.f + 4.f * gap;
    const float startX = w / 2.0f - totalW / 2.f;
    if (boxW < 1.f)
        return boxes;

    // D8c: the tile row comes from the stack, so it sits a full ask-box below the count box and
    // never needs the old "does it fit under the seats, else shove it above them" fallback --
    // that fallback is what put the tiles on top of the cards when the band ran out of room.
    const CountingStack L = countingStack(w, h);
    const float boxH = L.tileHeight;
    const float rowTop = L.tileTop;
    if (boxH < 1.f)
        return boxes;

    for (int i = 0; i < 5; ++i)
        boxes.emplace_back(sf::Rect<float>(sf::Vector2f(startX + static_cast<float>(i) * (boxW + gap), rowTop),
                                           sf::Vector2f(boxW, boxH)));
    return boxes;
}

// D6d: the box under (x,y) in world units, or -1 when the click is outside every box -- the same
// hit-test shape as buttonIndexAt/chooserIndexAt, so a click resolves exactly what is drawn.
int StrategyTrainer::promptIndexAt(float x, float y, float w, float h) const
{
    const auto boxes = promptBoxes(w, h);
    for (int i = 0; i < static_cast<int>(boxes.size()); ++i)
    {
        const float left = boxes[i].position.x;
        const float top = boxes[i].position.y;
        const float right = left + boxes[i].size.x;
        const float bottom = top + boxes[i].size.y;
        if (x >= left && x <= right && y >= top && y <= bottom)
            return i;
    }
    return -1;
}

// D6d: the ask and the verdict, as the lines the screen shows. Pure, ASCII, and EMPTY when the
// modifier is off -- the OFF path emits nothing here, so countingScreenLines() stays byte-identical.
std::vector<std::string> StrategyTrainer::promptLines()
{
    std::vector<std::string> lines;
    if (!promptOn_)
        return lines;
    if (promptState_ == PromptState::Off)
        return lines;

    const drill::SeatView* seat = nullptr;
    const drill::SeatAction* acted = nullptr;
    const std::vector<drill::SeatView> seats = drill::liveDrill().seats();
    if (promptSeat_ >= 0 && promptSeat_ < static_cast<int>(seats.size()))
    {
        seat = &seats[static_cast<std::size_t>(promptSeat_)];
        if (!seat->actions.empty())
            acted = &seat->actions.back();
    }
    if (seat == nullptr || acted == nullptr)
        return lines;

    if (promptState_ == PromptState::Asked)
    {
        lines.push_back("What should I do? Seat " + seat->name + " holds " + std::to_string(acted->playerValue) +
                        ", dealer shows " + std::to_string(acted->dealerUpValue));
        lines.push_back("Choose one: Hit / Double / Stand / Split / Surrender");
        return lines;
    }

    lines.push_back("You chose " + std::string(1, promptClicked_) + ". Correct: " + std::string(1, promptCorrect_) +
                    " -- the play basic strategy prescribes.");
    if (promptState_ == PromptState::Right)
        lines.push_back("Green: that is the play basic strategy prescribes.");
    else
        lines.push_back("Red on your box, green on the one that is right.");
    return lines;
}

// D6b: the drill's OWN pacing -- a separate enum, never GameSpeed. Steady keeps the base interval
// byte-for-byte; the other two divide it, so the drill's rounds are faster while the main game's
// one lever (InputHandler::cycleGameSpeed and the tables that key off GameSpeed's last value) is
// never read or written from here.
float StrategyTrainer::drillRoundSeconds() const
{
    switch (drillSpeed_)
    {
    case DrillSpeed::Brisk:
        return DRILL_ROUND_SECONDS / 2.f;
    case DrillSpeed::Rapid:
        return DRILL_ROUND_SECONDS / 4.f;
    case DrillSpeed::Steady:
        break;
    }
    return DRILL_ROUND_SECONDS;
}

void StrategyTrainer::cycleDrillSpeed(int direction)
{
    int step = static_cast<int>(drillSpeed_);
    if (direction > 0)
        step += 1;
    else if (direction < 0)
        step -= 1;
    // The list does not wrap past its ends: a speed cannot be walked off the fastest tier and
    // silently land on the slowest one (the same rule the chooser's rows follow).
    if (step < 0)
        step = 0;
    if (step > 2)
        step = 2;
    drillSpeed_ = static_cast<DrillSpeed>(step);
}

// D6b: the ONE line-geometry source. draw() and the --print-layout table both ask this, so the
// screen and the harness cannot drift apart (rule 7). World units from the height passed in.
float StrategyTrainer::countingLineYAt(int index, float h)
{
    // D8c: from the stack. The 24 pt heading (index 0) gets a taller band than the 15 pt body,
    // so the body starts below the heading's box -- one uniform pitch put the heading's descender
    // on line 1.
    const CountingStack L = countingStack(0.f, h);
    if (index <= 0)
        return L.titleY;
    return L.bodyTop + static_cast<float>(index - 1) * L.linePitch;
}

// D6c: the hold's length, read through the same named door the cadence is read through -- the
// value is the constant above and is deliberately NOT divided by the drill's 1x/2x/4x
// multiplier, so the pause is the same length at every tier (D6b-3's rule, asserted in tests).
float StrategyTrainer::quizHoldSeconds()
{
    return QUIZ_HOLD_SECONDS;
}

// C4a: is the Counting branch's drill live? The drill is not a member of this machine -- it lives
// in its own module and is reached through drill::liveDrill() -- so this seam only reports what
// the branch is showing.
bool StrategyTrainer::countingDrillActiveForTest() const
{
    return branch == Branch::Counting && !chooserActive && !drill::liveDrill().shoeIsOver();
}

// D6a: the machine's named seams. Every one is a thin delegation to the drill's own live instance
// -- no state is copied here, there is no second table, no second card layout, no second strategy
// table and no second RNG (the drill owns the ONE shoe, the ONE count and the ONE advisor
// primitive, and the trainer holds no Game& -- see the TABLE-SEAM line in the report).
std::vector<drill::SeatView> StrategyTrainer::countingSeats() const
{
    return drill::liveDrill().seats();
}

bool StrategyTrainer::shoeIsOver() const
{
    return drill::liveDrill().shoeIsOver();
}

std::vector<std::string> StrategyTrainer::countingSummaryLines() const
{
    return drill::liveDrill().summaryLines();
}

// The seat bands the table draws into, given the size passed in -- the same size-parameterised
// shape as buttonRects/chooserRowRects: world units derived from w/h only, never window pixels
// read off a comment. The lane shape mirrors GameRenderer::drawPlayers (src/GameRenderer.cpp:742-800)
// and PlayerHandLayout (include/GameRenderer.hpp:102-107): the seats sit in the band between the
// two side panels (the HANDS_LEFT/RIGHT_MARGIN clamp, scaled with the window), at the game's own
// PLAYER_Y row, and each band is wide enough for a card fan at CARD_WIDTH with the CARD_X_PADDING
// step. Three non-overlapping bands, asserted at 1280x720 and 1024x640.
std::vector<sf::Rect<float>> StrategyTrainer::countingSeatRects(float w, float h) const
{
    std::vector<sf::Rect<float>> bands;
    const float refW = static_cast<float>(Constants::WINDOW_WIDTH);
    const float refH = static_cast<float>(Constants::WINDOW_HEIGHT);
    // The side-panel clamp, scaled with the window so the seats stay in the usable band at any
    // size (the same clamp drawPlayers applies to a long fan).
    const float inset = Constants::Hud::SIDE_WIDTH * (w / refW) + 20.f;
    const float left = inset;
    const float right = w - inset;
    const float gap = static_cast<float>(Constants::CARD_X_PADDING) * 2.f;
    const int seats = drill::TABLE_SEATS;
    const float bandW = (right - left - gap * (seats - 1)) / static_cast<float>(seats);
    if (bandW < 1.f)
        return bands;

    // D8c: the seat row comes from the stack, not from a 7-line guess. The old form was
    // max(PLAYER_Y, h*0.30 + 34*7 + 20) -- SEVEN lines -- while the mid-shoe panel emits NINE,
    // so the panel's last lines landed below the seat top and the dealer card, pinned above the
    // seats, sat on top of them.
    const CountingStack L = countingStack(w, h);
    const float top = L.seatTop;
    float bandH = L.seatHeight;
    if (top + bandH > h)
        bandH = h - top;
    if (bandH < 1.f)
        return bands;
    if (top < 0.f)
        return bands;

    for (int seat = 0; seat < seats; ++seat)
    {
        sf::Rect<float> band;
        band.position.x = left + static_cast<float>(seat) * (bandW + gap);
        band.position.y = top;
        band.size.x = bandW;
        band.size.y = bandH;
        bands.push_back(band);
    }
    return bands;
}
