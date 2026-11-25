#include "StrategyTrainer.hpp"
#include "BasicStrategy.hpp"
#include "Constants.hpp"
#include "DrillScorer.hpp"
#include "FontManager.hpp"
#include "Graphics.hpp"   // Graphics::makeCardSprite renders the real cards on screen (shared tilemap from game.cardTexture).

#include <algorithm>

// C4a: the Counting branch settles its practice stack from the edge the count implies on the
// wager, through the landed BasicStrategy::estimateEdgePercent -- std::lround rounds that figure
// to whole chips, so <cmath> is needed here.
#include <cmath>

// Draw a string centred horizontally at (cx, y) using the shared font. Centralises the origin/position boilerplate
// label in draw() lines up consistently and draw() stays readable.
void centeredText(sf::RenderWindow& window, const std::string& text, unsigned size, sf::Color color, float cx, float y)
{
    sf::Text t(FontManager::get(), text, size);
    t.setFillColor(color);
    const auto b = t.getLocalBounds();
    t.setOrigin(sf::Vector2f(b.size.x / 2.0f, b.size.y / 2.0f));
    t.setPosition(sf::Vector2f(cx, y));
    window.draw(t);
}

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
        drillClock_ += deltaTime;
        if (drillClock_ < DRILL_ROUND_SECONDS)
            return; // not a round yet: the cadence is the machine's, so a frame cannot deal two
        drillClock_ = 0.f;
        drill::DrillScorer& live = drill::liveDrill();
        if (live.shoeRemaining() <= 0)
            return; // the drill's own shoe is done; the screen says so, nothing is re-dealt
        const int tc = live.trueCount();
        const int ideal = BasicStrategy::calculateRekoBet(static_cast<float>(tc), Constants::MINIMUM_BET,
                                                         Constants::MINIMUM_BET, Constants::MAXIMUM_BET);
        const int wager = live.placeWager(ideal);
        live.recordRound(tc, wager, ideal);
        live.dealRound();
        live.dealRound();
        // The round's result, as the edge the count implied on the wager the player placed -- the
        // number the bet-to-edge drill exists to grade. Deterministic (no RNG, rule 3's one seam
        // stays the shoe's), and it is what makes the practice stack move while the career's does
        // not.
        const double edgePercent = static_cast<double>(BasicStrategy::estimateEdgePercent(static_cast<float>(tc)));
        live.settle(static_cast<int>(std::lround(static_cast<double>(wager) * edgePercent / 100.0)));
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

    // B5a: the row is named for what the tool already is, so the screen says the same thing as the menu.
    // Every string here comes from the pure module (PracticeChooser.hpp) -- the labels the headless ASCII
    // test asserts and the ones drawn are the same strings, so they cannot drift.
    centeredText(window, practice::inToolTitle(), 34, sf::Color(255, 215, 0), cx, h * 0.09f);
    // The chosen branch is named under the title so the screen always says which half is running.
    const std::string branchName = practice::branchLabel(branch);
    if (!branchName.empty())
        centeredText(window, branchName, 18, sf::Color(255, 215, 0), cx, h * 0.09f + 40.f);
    else
        centeredText(window, practice::notCareerPlayLine(), 15, sf::Color(200, 200, 200), cx, h * 0.09f + 40.f);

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
            centeredText(window, practice::branchLabel(practice::chooserRows()[static_cast<std::size_t>(i)]),
                         selected ? 26 : 22,
                         selected ? sf::Color(255, 215, 0) : sf::Color(200, 200, 200),
                         rowCx, rowTop + 12.f);
            centeredText(window, practice::rowSubtext(i), 13, sf::Color(170, 170, 170), rowCx, rowTop + 40.f);
        }
        centeredText(window, practice::chooserHintLine(), 14, sf::Color(150, 150, 150), cx, h * 0.86f);
        return;
    }

    // C4a: the Counting branch is the drill B5b landed -- its own shoe, its own practice stack,
    // its own grade. The lines come from the pure accessor (countingScreenLines(), rule 7), so the
    // screen and the test share one source of truth; the positions come from the w/h parameters in
    // the same world-unit shape chooserRowRects uses (:426-441), never window pixels.
    if (branch == Branch::Counting)
    {
        const std::vector<std::string> lines = countingScreenLines();
        const float bandTop = h * 0.30f;
        const float lineStep = 34.f;
        for (std::size_t i = 0; i < lines.size(); ++i)
        {
            const bool heading = (i == 0);
            centeredText(window, lines[i], heading ? 24 : 15,
                         heading ? sf::Color(255, 215, 0) : sf::Color(225, 225, 225),
                         cx, bandTop + static_cast<float>(i) * lineStep);
        }
        centeredText(window, "Esc: back to menu", 14, sf::Color(150, 150, 150), cx, h * 0.86f);
        return;
    }

    // Basic Strategy is today's trainer, unchanged.
    centeredText(window, "Call the play basic strategy prescribes.", 15, sf::Color(200, 200, 200), cx, h * 0.09f + 74.f);

    if (!active)
    {
        std::string prompt = lastVerdict.empty() ? "Press Enter to start." : lastVerdict;
        centeredText(window, prompt, 20, sf::Color(235, 235, 235), cx, h * 0.46f);
        centeredText(window, "Enter: start / restart    Esc: back to menu", 14, sf::Color(150, 150, 150), cx, h * 0.46f + 38.f);
        return;
    }

    const float cardEdge = static_cast<float>(Constants::CARD_WIDTH) * 2.f;
    const float cardsMidY = h * 0.39f;

    auto drawCardAt = [&](const Card& card, float px, float py) {
        sf::Sprite sprite(Graphics::makeCardSprite(card, cardTexture));
        const auto r = sprite.getTextureRect();
        sprite.setOrigin(sf::Vector2f(r.size.x / 2.f, r.size.y / 2.f));
        sprite.setScale(sf::Vector2f(2.f, 2.f));
        sprite.setPosition(sf::Vector2f(px, py));
        window.draw(sprite);
    };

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

    centeredText(window, "Your hand - " + std::to_string(questionHand.getValue()),
                 18, sf::Color(230, 230, 230), playerCx, cardsMidY + cardEdge / 2.f + 30.f);
    if (questionDealer.size() > 0)
        centeredText(window, "Dealer shows - " + questionDealer.getCard(0).getBlackjackValueToString(),
                     18, sf::Color(255, 215, 0), dealerCx, cardsMidY + cardEdge / 2.f + 30.f);

    std::string statsText = "Accuracy " + std::to_string(static_cast<int>(stats.accuracyPercent() + 0.5f)) + "%" +
                            "   Correct " + std::to_string(stats.correctAnswers) + "/" +
                            std::to_string(stats.totalQuestions) + "   Streak " + std::to_string(stats.currentStreak);
    centeredText(window, statsText, 16, sf::Color(220, 220, 220), cx, h * 0.565f);

    if (complete)
    {
        std::string summary = "Session over - Accuracy " + std::to_string(static_cast<int>(stats.accuracyPercent() + 0.5f)) + "%" +
                              "   Best streak " + std::to_string(stats.bestStreak);
        centeredText(window, summary, 24, sf::Color(255, 215, 0), cx, h * 0.50f);
        centeredText(window, "Press Enter for a new session", 15, sf::Color(150, 150, 150), cx, h * 0.50f + 40.f);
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
        centeredText(window, actionName(static_cast<char>(actions[i])),
                     20, sf::Color(255, 255, 255), rect.position.x + rect.size.x / 2.f, rect.position.y + rect.size.y / 2.f);
    }

    const float keyHintY = buttonY + 46.f;
    centeredText(window, "Keyboard:   H=Hit   D=Double Down   S=Stand   P=Split   Y or R=Surrender",
                 13, sf::Color(150, 150, 150), cx, keyHintY);

    if (!lastVerdict.empty())
        centeredText(window, lastVerdict, 18, sf::Color(255, 235, 130), cx, keyHintY + 28.f);

    if (!timed)
        centeredText(window, "Cards left: " + std::to_string(remainingCardsForTest()),
                     12, sf::Color(120, 120, 120), cx, h - 24.f);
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
    if (live.shoeRemaining() <= 0)
    {
        lines.push_back("The drill's shoe is done. Enter: start a new drill    Esc: back to menu");
        return lines;
    }
    // The count, labelled with the scale it teaches -- a bare number would let a Reko count be
    // read as a true count and graded against the wrong number (the idea's gotch).
    lines.push_back(live.countLabel() + ": " + std::to_string(live.trueCount()) +
                    "   (running " + std::to_string(live.runningCount()) + ")");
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
    return lines;
}

// C4a: is the Counting branch's drill live? The drill is not a member of this machine -- it lives
// in its own module and is reached through drill::liveDrill() -- so this seam only reports what
// the branch is showing.
bool StrategyTrainer::countingDrillActiveForTest() const
{
    return branch == Branch::Counting && !chooserActive && drill::liveDrill().shoeRemaining() > 0;
}
