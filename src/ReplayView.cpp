// View layer for replay playback. The rendering methods below were moved from the Replay::draw*
// functions into this class; every access to the owning engine's members is qualified with
// `replay.` while window/font/cardTexture are this view's own resources.

#include "ReplayView.hpp"
#include "Replay.hpp"
#include "Graphics.hpp"
#include "Constants.hpp"
#include "BasicStrategy.hpp"
#include "ReplayLayout.hpp"
#include "ForkStrip.hpp" // B2c: the pure marker / two-line / label layer (rule 7)
#include <sstream>
#include <iomanip>
#include <string>
#include <algorithm>  // std::max for per-card animation elapsed time in the deal-animation draw loops below

// U14 / A3: the Replay screens' single coordinate basis -- the same rule GameRenderer::worldSizeOf
// and StatsDashboard::worldDrawSize follow. Game::gameView is a FIXED 1600x900 world rect whose
// viewport is letterboxed into the OS window (resizeView), so window pixels and world units
// coincide at exactly one size. Draw in WORLD units; convert the cursor with mapPixelToCoords
// before any hit-test. The fallback is the Constants default -- deliberately NOT the OS window's
// own extent (StatsDashboard's fallback reads that; copying it verbatim here would leave the
// window-pixel basis in this file).
namespace
{
sf::Vector2f worldDrawSize(const sf::RenderWindow& window)
{
    const sf::Vector2f view = window.getView().getSize();
    return (view.x > 0.0f && view.y > 0.0f)
               ? view
               : sf::Vector2f(static_cast<float>(Constants::WINDOW_WIDTH),
                              static_cast<float>(Constants::WINDOW_HEIGHT));
}
} // namespace

ReplayView::ReplayView(sf::RenderWindow &window, sf::Texture &cardTexture, sf::Font &font, Replay &replay)
    : window(window), cardTexture(cardTexture), font(font), replay(replay)
{
}

void ReplayView::drawHistoryList()
{
    // The source rides in the title: the three histories are separate vectors, so a player must be able
    // to see WHICH one a row came from. Labels are ASCII (U13: SFML decodes std::string as ANSI).
    const std::string sourceLabel = replay.historySourceLabel();
    const std::string titleText = "Review History - " + sourceLabel + " - Select a Shoe";
    sf::Text title(font, titleText, 28);
    title.setString(titleText);
    title.setPosition({60.f, 30.f});
    window.draw(title);

    const std::string instructionsText = "Up/Down navigate  *  Enter: replay  *  Tab: switch history  *  C: copy shoe  *  V: paste shoe  *  Esc: exit";
    sf::Text instructions(font, instructionsText, 16);
    instructions.setString(instructionsText);
    instructions.setPosition({60.f, 70.f});
    window.draw(instructions);

    // The last copy/paste outcome, on the line under the instructions. It is the visible half of the
    // share path: a 24 KB paste that is refused for one bad field must SAY why, or it reads as a
    // broken key. Cleared by the caller when it is shown once.
    if (!replay.statusMessage().empty())
    {
        sf::Text status(font, replay.statusMessage(), 16);
        status.setString(replay.statusMessage());
        status.setPosition({60.f, 92.f});
        window.draw(status);
    }

    if (replay.historyEntries.empty())
    {
        const std::string noneText = "No " + sourceLabel + " shoes recorded yet.";
        sf::Text none(font, noneText, 20);
        none.setString(noneText);
        none.setPosition({60.f, 120.f});
        window.draw(none);
        return;
    }

    int maxOffset = replay.maxHistoryScrollOffset();

    int hovered = replay.hoveredHistoryRow(replay.replayCursorPos);

    for (int i = 0; i < static_cast<int>(replay.historyEntries.size()); ++i)
    {
        const auto &entry = replay.historyEntries[i];

        // Scroll offset shifts every row up so off-screen entries are drawn and selectable in view.
        // Geometry is shared with Replay::hoveredHistoryRow via ReplayLayout, so a drawn row and its
        // hover target use identical math (helper returns -1 for a row scrolled into the header).
        float rowTop = ReplayLayout::historyRowTop(i, replay.historyScrollOffset);

        // Clip rows that have scrolled up into the header: once a row's top reaches the top of
        // the scroll area it disappears, so list text never draws over the title/instructions.
        if (rowTop < 0.f) continue;

        // Highlight both the keyboard-selected row and whichever row is under the cursor so a
        // hover then left-click gives the same feedback as every other menu.
        bool selected = (i == replay.selectedHistoryIndex || i == hovered);

        std::ostringstream oss;
        oss << "Shoe #" << (i + 1) << " - Rounds: " << entry.roundCount
            << " | Cards: " << entry.cardsDealt
            << " | Net: " << (entry.netProfit >= 0 ? "+" : "") << entry.netProfit
            << " | " << (entry.completed ? "Completed" : "Incomplete");

        sf::Text line(font, oss.str(), 18);
        line.setString(oss.str());

        if (selected)
        {
            sf::RectangleShape bg(sf::Vector2f(1200.f, ReplayLayout::kRowHeight));
            bg.setPosition({50.f, rowTop - 5.f});
            bg.setFillColor(sf::Color(30, 30, 50));
            bg.setOutlineColor(sf::Color(255, 215, 0));
            bg.setOutlineThickness(1.f);
            window.draw(bg);
        }

        line.setPosition({60.f, rowTop});
        window.draw(line);
    }

    // Vertical scrollbar: only drawn when the list overflows
    if (maxOffset > 0 && replay.historyVisibleRowCount() > 0)
    {
        float trackX = 1258.f;
        float trackW = 10.f;
        // U14 / A3: the track spans the WORLD below the header (kRowTopStart 120 -> worldH 900),
        // not the window's height -- at 900x560 the old read drew a 440-unit track into a 900-unit
        // view, leaving the lower half of the list without a track.
        const sf::Vector2f world = worldDrawSize(window);
        const ReplayLayout::Geometry g = ReplayLayout::geometryFor(world.x, world.y);
        float trackH = g.scrollTrackH;

        sf::RectangleShape track(sf::Vector2f(trackW, trackH));
        track.setPosition({trackX, ReplayLayout::kRowTopStart});
        track.setFillColor(sf::Color(60, 60, 80));
        window.draw(track);

        float thumbFrac = static_cast<float>(replay.historyVisibleRowCount()) /
                          static_cast<float>(replay.historyEntries.size());
        float scrollFrac = maxOffset > 0 ? static_cast<float>(replay.historyScrollOffset) /
                                           static_cast<float>(maxOffset) : 0.f;
        float thumbH = std::max(16.f, trackH * thumbFrac);
        float thumbTop = (trackH - thumbH) > 0.f ? ReplayLayout::kRowTopStart + scrollFrac * (trackH - thumbH) : ReplayLayout::kRowTopStart;

        sf::RectangleShape thumb(sf::Vector2f(trackW, thumbH));
        thumb.setPosition({trackX, thumbTop});
        thumb.setFillColor(sf::Color(255, 215, 0));
        window.draw(thumb);
    }
}

void ReplayView::drawReplayView()
{
    const auto &state = replay.currentState;

    // Background (reuse game's table feel)
    // U14 / A3: the table fills the WORLD rect, not the window -- at 900x560 the old read drew a
    // 900x560 table into the 1600x900 view, so the bottom-right corner showed backdrop.
    const sf::Vector2f world = worldDrawSize(window);
    const ReplayLayout::Geometry g = ReplayLayout::geometryFor(world.x, world.y);
    sf::RectangleShape table(sf::Vector2f(g.tableW, g.tableH));
    table.setFillColor(sf::Color(15, 50, 30));
    window.draw(table);

    // Title bar
    sf::Text title(font, "", 20);
    title.setString("Replay - Shoe #" + std::to_string(replay.currentShoeIndex + 1) +
                    " | Round " + std::to_string(state.roundIndex + 1) +
                    " of " + std::to_string(state.totalRounds));
    title.setPosition({60.f, 15.f});
    window.draw(title);

    // Dealer cards (top center)
    drawTable(state);

    // Right panel: analysis overlay
    drawAnalysisOverlay(state);

    // Bottom: round slider
    drawRoundSlider(state);

    // Bottom: controls
    drawControls(state);

    // Step summary
    drawStepSummary(state);

    // B2c: the Decision Fork strip -- the study label, the drift caveat, the taken line and
    // the what-if line, in ReplayLayout's strip band above the step-summary line.
    drawForkStrip(state);
}

void ReplayView::drawTable(const ReplayInternals::ReplayState &state)
{
    // U14 / A3: the dealer/player columns are placed off the WORLD geometry (geometryFor's
    // tableCenterX / dealerY / playerY), so the arc sits in the same place at every window size.
    const ReplayLayout::Geometry g = ReplayLayout::geometryFor(worldDrawSize(window).x, worldDrawSize(window).y);
    const float centerX = g.tableCenterX;
    const float dealerY = g.dealerY;
    const float playerY = g.playerY;

    // --- Dealer Cards ---
    for (size_t i = 0; i < state.dealerHand.size(); ++i)
    {
        float x = centerX + static_cast<float>(i) * 60.f;

        // -style card-deal animation in replay playback: ease this card from the shoe to its slot over a short
        // window so arriving cards slide/flip into place instead of popping. Settled frames (elapsed >= duration) land exactly
        // on (x, dealerY), matching the pre-animation layout pixel-for-pixel.
        Graphics::CardDealTween tween;
        tween.start = sf::Vector2f(Constants::SHOE_X, Constants::SHOE_Y);
        tween.end = sf::Vector2f(x, dealerY);
        tween.duration = Constants::DEAL_SLIDE_SECONDS;
        tween.elapsed = replay.animAgeForDealer(static_cast<int>(i));

        if (i == 0 && !state.dealerHoleCardVisible)
        {
            sf::Sprite back = Graphics::makeCardBackSprite(cardTexture);
            back.setPosition(tween.position());
            window.draw(back);
        }
        else
        {
            sf::Sprite card = Graphics::makeCardSprite(state.dealerHand.getCard(i), cardTexture);
            card.setPosition(tween.position());
            window.draw(card);
        }
    }

    // Dealer total label
    if (state.dealerHand.size() > 0)
    {
        int dealerValue = state.dealerHand.getValue();
        sf::Text label(font, "", 16);
        label.setString(state.dealerHoleCardVisible
                            ? "Dealer: " + std::to_string(dealerValue)
                            : "Dealer: ?");
        label.setPosition({centerX + state.dealerHand.size() * 60.f + 10.f, dealerY + 20.f});
        window.draw(label);
    }

    // --- Player hands ---
    for (size_t h = 0; h < state.playerHands.size(); ++h)
    {
        const auto &hand = state.playerHands[h];
        float handX = centerX - 100.f + static_cast<float>(h) * 140.f;

        for (size_t c = 0; c < hand.cards.size(); ++c)
        {
            // -style card-deal animation in replay playback: ease each player card from the shoe to its slot so
            // arriving cards slide into place instead of popping; settled frames land exactly on-slot.
            const sf::Vector2f slot{handX + static_cast<float>(c) * 16.f, playerY - c * 16.f};
            Graphics::CardDealTween tween;
            tween.start = sf::Vector2f(Constants::SHOE_X, Constants::SHOE_Y);
            tween.end = slot;
            tween.duration = Constants::DEAL_SLIDE_SECONDS;
            tween.elapsed = replay.animAgeForPlayer(static_cast<int>(h), static_cast<int>(c));

            sf::Sprite card = Graphics::makeCardSprite(hand.cards.getCard(c), cardTexture);
            card.setPosition(tween.position());
            window.draw(card);
        }

        sf::Text label(font, "", 14);
        std::string statusStr = std::to_string(hand.getValue());
        if (hand.isBlackjack())
            statusStr += " BJ";
        else if (hand.isBust())
            statusStr += " BUST";
        else if (hand.isSurrendered)
            statusStr += " S";

        label.setFillColor((h == static_cast<size_t>(state.currentHandIndex))

                               ? sf::Color(255, 215, 0)
                               : sf::Color(200, 200, 200));
        std::string seatName = hand.playerName.empty() ? "Player" : hand.playerName;
        label.setString(seatName + ": " + statusStr + " | $" + std::to_string(hand.bet));
        label.setPosition({handX, playerY - hand.cards.size() * 16.f - 20.f});
        window.draw(label);
    }
}

void ReplayView::drawAnalysisOverlay(const ReplayInternals::ReplayState &state)
{
    // U14 / A3: the panel is anchored to the WORLD's right edge (geometryFor's panelX / panelH),
    // so it stands beside the table at every window size instead of mid-table at 900x560.
    const ReplayLayout::Geometry g = ReplayLayout::geometryFor(worldDrawSize(window).x, worldDrawSize(window).y);
    const float panelX = g.panelX;
    int bankrollAtStep = replay.startingBankroll + state.shoeProfit;

    // Panel background -- the panel's OWN named width and top, never a literal.
    sf::RectangleShape bg(sf::Vector2f(g.panelW, g.panelH));
    bg.setPosition({panelX, g.panelTop});
    bg.setFillColor(sf::Color(15, 15, 25));
    bg.setOutlineColor(sf::Color(60, 60, 90));
    bg.setOutlineThickness(1.f);
    window.draw(bg);

    // --- The one stepped cursor the table draws from (D7c) ---------------------------------
    // The panel's lines come from ReplayLayout::analysisPanelLines() -- the ONE table the
    // layout dump and the tests read too -- and each line's box is MEASURED from the live
    // font here (the only place the box is produced), so the pitch is the font's own extent
    // plus the header's named gap rather than a typed 22. The conditions below are exactly
    // the ones the overlay had before: a line the state hides is simply not in the stack, so
    // the lines that ARE drawn never overlap and never leave a hole where a hidden line was.
    // The scroll offset is the literal 0: the wheel event is consumed in src/Replay.cpp, a
    // DO_NOT_TOUCH file this round, so nothing is scrolled past today -- analysisMaxScrollOffset
    // returns 0 at every window size (the world is the fixed 1600x900 view, so panelH is 680
    // and the measured stack fits), and the dump's scrolled_past row says so. Wiring the wheel
    // is the named follow-up.
    const int panelScrollOffset = 0;

    // The strings, colours and fills the overlay draws today, unchanged, resolved by key.
    // The size is carried here from the table so the draw and the box agree on ONE number.
    struct PanelLineDraw
    {
        std::string key;
        std::string text;
        sf::Color fill;
        unsigned size;
    };

    std::vector<PanelLineDraw> drawn;
    std::vector<ReplayLayout::AnalysisLineSpec> specs;

    // Push one panel line: the table's key/size/section, the box measured from the live font.
    auto pushLine = [&](const std::string& key, const std::string& text, const sf::Color& fill)
    {
        for (const ReplayLayout::AnalysisPanelLine& line : ReplayLayout::analysisPanelLines())
        {
            if (line.key != key)
                continue;
            specs.push_back({key,
                             font.getAscent(line.size) - font.getDescent(line.size),
                             line.startsSection});
            drawn.push_back({key, text, fill, line.size});
            return;
        }
    };

    pushLine("analysis_title", "Analysis", sf::Color::White);
    pushLine("running_count", "Running Count: " + std::to_string(state.runningCount), sf::Color::White);
    {
        std::ostringstream tcStream;
        tcStream << std::fixed << std::setprecision(1);
        tcStream << "True Count: " << state.trueCount;
        pushLine("true_count", tcStream.str(), sf::Color(200, 200, 200));
    }
    pushLine("cards_remaining", "Cards Remaining: " + std::to_string(state.cardsRemaining), sf::Color::White);

    // --- Basic Strategy overlay: only when the hand is live ------------------
    const bool handIsLive = !state.playerHands.empty() && state.dealerHand.size() >= 2 &&
        state.currentHandIndex >= 0 &&
        state.currentHandIndex < static_cast<int>(state.playerHands.size()) &&
        !state.playerHands[state.currentHandIndex].isFinished;
    char bookAction = 'S';
    if (handIsLive)
        bookAction = replay.getBasicStrategyAction(state);

    if (handIsLive)
    {
        pushLine("basic_strategy_header", "Basic Strategy:", sf::Color::White);

        std::string actionStr;
        switch (bookAction)
        {
        case 'H':
            actionStr = "Hit";
            break;
        case 'S':
            actionStr = "Stand";
            break;
        case 'D':
            actionStr = "Double";
            break;
        case 'P':
        case 'A':
            actionStr = "Split";
            break;
        case 'R':
            actionStr = "Surrender";
            break;
        default:
            actionStr = "-";
            break;
        }
        pushLine("book_action", actionStr, sf::Color(255, 215, 0));

        // The Actual: line only when the hand has taken an action.
        const int handIdx = state.currentHandIndex;
        if (handIdx >= 0 && handIdx < static_cast<int>(state.playerHands.size()) &&
            !state.playerHands[handIdx].actionsTaken.empty())
        {
            const std::string &actual = state.playerHands[handIdx].actionsTaken.back();

            std::string actualStr;
            if (actual == "H")
                actualStr = "Hit";
            else if (actual == "S")
                actualStr = "Stand";
            else if (actual == "D")
                actualStr = "Double";
            else if (actual == "P")
                actualStr = "Split";
            else if (actual == "R")
                actualStr = "Surrender";
            else
                actualStr = actual;

            const bool matches = (bookAction == actual[0] || bookAction == tolower(actual[0]));
            pushLine("actual_action", "Actual: " + actualStr + (matches ? " [ok]" : " (deviation)"),
                     matches ? sf::Color(100, 200, 100) : sf::Color(255, 200, 50));
        }
    }

    // --- Kelly Bet overlay ---------------------------------------------------
    pushLine("kelly_title", "Kelly Optimal Bet:", sf::Color::White);

    float kellyFraction = 0.33f;
    const int kellyBet = BasicStrategy::calculateKellyBet(
        state.trueCount,
        kellyFraction,
        bankrollAtStep,
        Constants::MINIMUM_BET,
        Constants::MAXIMUM_BET);
    pushLine("kelly_bet", "$" + std::to_string(kellyBet), sf::Color::White);

    if (!state.playerHands.empty())
    {
        int actualBet = 0;
        for (const auto &h : state.playerHands)
            actualBet += h.bet;
        const bool betMatches = (actualBet == kellyBet || actualBet == 0);
        pushLine("kelly_actual", std::string("Actual: $") + std::to_string(actualBet) +
                                  (betMatches ? " [ok]" : " (mismatch)"),
                 betMatches ? sf::Color(100, 200, 100) : sf::Color(255, 200, 50));
    }

    // --- Profit tracking -----------------------------------------------------
    pushLine("profit_title", "Profit", sf::Color::White);
    pushLine("round_profit", std::string("This Round: ") +
                               (state.roundProfit >= 0 ? "+" : "") +
                               std::to_string(state.roundProfit),
             state.roundProfit >= 0 ? sf::Color(100, 200, 100) : sf::Color(220, 100, 100));
    pushLine("shoe_profit", std::string("Shoe So Far: ") +
                              (state.shoeProfit >= 0 ? "+" : "") +
                              std::to_string(state.shoeProfit),
             state.shoeProfit >= 0 ? sf::Color(100, 200, 100) : sf::Color(220, 100, 100));

    // --- Session context -----------------------------------------------------
    pushLine("shoe_context", "Shoe " + std::to_string(replay.currentShoeIndex + 1), sf::Color::White);

    // ONE stack, one stepped cursor: every text lands on its own measured box's top.
    const ReplayLayout::AnalysisStack stack =
        ReplayLayout::analysisStack(specs, g.panelTop, g.panelH, panelScrollOffset);

    for (std::size_t i = 0; i < drawn.size(); ++i)
    {
        // The size and the box come from the SAME table entry the stack stepped over.
        sf::Text line(font, drawn[i].text, drawn[i].size);
        line.setString(drawn[i].text);
        line.setCharacterSize(drawn[i].size);
        line.setFillColor(drawn[i].fill);
        line.setPosition({panelX + ReplayLayout::kAnalysisInnerPadding, stack.boxes[i].top});
        window.draw(line);
    }
}

void ReplayView::drawRoundSlider(const ReplayInternals::ReplayState &state)
{
    // U14 / A3: this is the duplicate write of Replay::update()'s slider bounds -- both now call
    // the SAME geometryFor, so the drawn track and the hit-test cannot drift from each other, and
    // both live in WORLD units (the track sits at world y 750 at every window size).
    const ReplayLayout::Geometry g = ReplayLayout::geometryFor(worldDrawSize(window).x, worldDrawSize(window).y);
    replay.sliderBounds.position = sf::Vector2f(g.sliderLeft, g.sliderTop);
    replay.sliderBounds.size = sf::Vector2f(g.sliderW, g.sliderH);

    // Track background
    sf::RectangleShape track(sf::Vector2f(replay.sliderBounds.size.x, replay.sliderBounds.size.y));
    track.setPosition({replay.sliderBounds.position.x, replay.sliderBounds.position.y});
    track.setFillColor(sf::Color(40, 40, 50));
    track.setOutlineColor(sf::Color(80, 80, 100));
    track.setOutlineThickness(1.f);
    window.draw(track);

    if (state.totalRounds <= 1)
        return;

    // Round markers
    float markerSpacing = replay.sliderBounds.size.x / static_cast<float>(state.totalRounds - 1);
    for (int r = 0; r < state.totalRounds; ++r)
    {
        float x = replay.sliderBounds.position.x + r * markerSpacing;
        sf::RectangleShape marker(sf::Vector2f(3.f, replay.sliderBounds.size.y));
        marker.setPosition({x - 1.5f, replay.sliderBounds.position.y});

        const auto &info = replay.roundInfos[r];
        if (info.netProfit > 0)
            marker.setFillColor(sf::Color(80, 180, 80));
        else if (info.netProfit < 0)
            marker.setFillColor(sf::Color(180, 80, 80));
        else
            marker.setFillColor(sf::Color(120, 120, 120));

        window.draw(marker);
    }

    // B2c: the Decision Fork markers -- one ">>" centred ON the track band for every round
    // where the HUMAN faced a decision. The step list is the single source of truth
    // (Replay::buildSteps parses the ShoeRecord, and fork::forkMarkers reads the same record
    // for the module), so the drawn markers and the module's marker set cannot drift apart --
    // tests/test_fork_render.cpp asserts that equality by size AND membership.
    //
    // The marker is ASCII ">>" only (U13): a multi-byte literal reaching sf::Text is decoded
    // as ANSI and renders as tofu. The colour is cyan (0,220,220) -- nothing else on these
    // screens is cyan -- which is what makes check_fork.py's pixel count non-vacuous.
    // The marker set is the MODULE's: fork::forkMarkers(replay.currentShoe) through the
    // ReplayView friend of Replay (Replay.hpp:214). A second walk of the step list would be
    // a second source of truth -- the drawn marker set and the module's set could then
    // disagree, which is exactly what tests/test_fork_render.cpp asserts they cannot.
    for (const fork::ForkMarker &marker : ForkStrip::stripMarkers(replay.currentShoe))
    {
        const int r = marker.roundIndex;
        if (r < 0 || r >= state.totalRounds)
            continue;

        const float markerX = replay.sliderBounds.position.x +
                              static_cast<float>(r) * markerSpacing;
        sf::Text forkMark(font, ForkStrip::kForkMarker, 14);
        forkMark.setFillColor(sf::Color(0, 220, 220));
        const sf::FloatRect fb = forkMark.getLocalBounds();
        forkMark.setOrigin({fb.size.x / 2.f, 0.f});
        forkMark.setPosition({markerX, g.sliderTop + 2.f});
        window.draw(forkMark);
    }

    // Current position handle
    float frac = state.totalRounds > 1
                     ? static_cast<float>(state.roundIndex) / static_cast<float>(state.totalRounds - 1)
                     : 0.0f;
    float handleX = replay.sliderBounds.position.x + frac * replay.sliderBounds.size.x;

    sf::CircleShape handle(8.f);
    handle.setPosition({handleX - 8.f, replay.sliderBounds.position.y + replay.sliderBounds.size.y / 2.f - 8.f});
    handle.setFillColor(sf::Color(255, 215, 0));
    handle.setOutlineColor(sf::Color::White);
    handle.setOutlineThickness(2.f);
    window.draw(handle);

    // Round label below slider
    sf::Text roundLabel(font, "", 12);
    roundLabel.setString("Round " + std::to_string(state.roundIndex + 1) + " of " +
                         std::to_string(state.totalRounds));
    sf::FloatRect lb = roundLabel.getLocalBounds();
    roundLabel.setOrigin({lb.size.x / 2.f, 0.f});
    roundLabel.setPosition({handleX, replay.sliderBounds.position.y + replay.sliderBounds.size.y + 4.f});
    window.draw(roundLabel);

    // Hover info (if on a round marker)
    if (!replay.roundInfos.empty() && state.roundIndex >= 0 &&
        state.roundIndex < static_cast<int>(replay.roundInfos.size()))
    {
        const auto &info = replay.roundInfos[state.roundIndex];
        sf::Text hoverInfo(font, "", 11);
        hoverInfo.setString(std::string("Net: ") +
                            (info.netProfit >= 0 ? "+" : "") +
                            std::to_string(info.netProfit) +
                            " | Hands: " + std::to_string(info.handCount) +
                            " | Max TC: " + std::to_string(static_cast<int>(info.maxTrueCount)));
        hoverInfo.setPosition({handleX, replay.sliderBounds.position.y + replay.sliderBounds.size.y + 20.f});
        window.draw(hoverInfo);
    }
}

void ReplayView::drawControls(const ReplayInternals::ReplayState &state)
{
    // U14 / A3: the control bar sits at the WORLD's bottom edge (geometryFor's controlsTop / barW
    // / legendRightX), so it spans the same world band at every window size.
    const ReplayLayout::Geometry g = ReplayLayout::geometryFor(worldDrawSize(window).x, worldDrawSize(window).y);
    const float y = g.controlsTop;

    // Control bar background
    sf::RectangleShape bar(sf::Vector2f(g.barW, 60.f));
    bar.setPosition({60.f, y - 55.f});
    bar.setFillColor(sf::Color(20, 20, 30));
    bar.setOutlineColor(sf::Color(60, 60, 80));
    bar.setOutlineThickness(1.f);
    window.draw(bar);

    // Status: play/pause indicator
    sf::Text statusText(font, replay.autoPlay ? "Playing" : "Paused", 16);
    statusText.setString(replay.autoPlay ? "Playing" : "Paused");
    statusText.setPosition({70.f, y - 15.f});
    window.draw(statusText);

    // Step info
    sf::Text stepInfo(font, "", 12);
    stepInfo.setString("Step " + std::to_string(state.currentStepIndex + 1) +
                       " / " + std::to_string(state.totalSteps));
    stepInfo.setPosition({70.f, y + 5.f});
    window.draw(stepInfo);

    // Keyboard shortcuts legend (right side)
    // D7b: the legend is the on-screen contract for H/R, so it names what the keys NOW do --
    // "H" walks the round player by player and "R" ends the round then lands at the next
    // round's start. ASCII only, right-anchored on geometryFor's legendRightX (world units).
    sf::Text legend(font, "Left/Right Step  *  Space Play/Pause  *  H Next Player  *  R Next Round  *  Esc Exit", 12);
    legend.setString("Left/Right Step  *  Space Play/Pause  *  H Next Player  *  R Next Round  *  Esc Exit");
    sf::FloatRect lb = legend.getLocalBounds();
    legend.setPosition({g.legendRightX - lb.size.x, y - 15.f});
    window.draw(legend);
}

void ReplayView::drawStepSummary(const ReplayInternals::ReplayState &state)
{
    if (replay.steps.empty() || state.currentStepIndex < 0 ||
        state.currentStepIndex >= static_cast<int>(replay.steps.size()))
        return;

    const auto &step = replay.steps[state.currentStepIndex];

    // Seat identity for this step (falls back to "Player" for legacy records)
    std::string seatName = "Player";
    if (!state.playerHands.empty() &&
        static_cast<size_t>(step.handIndex) < state.playerHands.size())
        seatName = state.playerHands[step.handIndex].playerName;
    if (seatName.empty()) seatName = "Player";

    std::string summary;
    switch (step.type)
    {
    case ReplayInternals::ReplayStep::Type::DealCard:
        summary = step.isDealerCard
                      ? "Dealer receives " + step.card.getBlackjackValueToString()
                      : seatName + " receives " + step.card.getBlackjackValueToString();
        break;
    case ReplayInternals::ReplayStep::Type::PlayerDecision:
    {
        std::string actionName;
        if (step.action == "H")
            actionName = "Hit";
        else if (step.action == "S")
            actionName = "Stand";
        else if (step.action == "D")
            actionName = "Double";
        else if (step.action == "P")
            actionName = "Split";
        else if (step.action == "R")
            actionName = "Surrender";
        else
            actionName = step.action;
        summary = seatName + " " + actionName;
        break;
    }
    case ReplayInternals::ReplayStep::Type::InsuranceOffer:
        summary = "Insurance offered (Dealer shows Ace)";
        break;
    case ReplayInternals::ReplayStep::Type::InsuranceDecision:
        summary = step.insuranceTaken
                      ? "Insurance taken ($" + std::to_string(step.insuranceAmount) + ")"
                      : "Insurance declined";
        break;
    case ReplayInternals::ReplayStep::Type::DealerDraw:
        summary = "Dealer draws " + step.card.getBlackjackValueToString();
        break;
    case ReplayInternals::ReplayStep::Type::RoundEnd:
        summary = "Round " + std::to_string(step.roundIndex + 1) + " complete";
        break;
    }

    sf::Text summaryText(font, summary, 14);
    summaryText.setFillColor(sf::Color(255, 215, 0));

    // D7b: the refusal half of the shoe-end contract (OPERATOR D7b-2 = (a)). statusMessage_
    // is one field with two consumers -- the history list's line and this one -- so a key
    // that is refused says so on the line the operator is reading, at the same position,
    // same 14pt, world units. Nothing moves: the cursor stayed.
    if (!replay.statusMessage().empty())
        summary += "  |  " + replay.statusMessage();

    // U14 / A3: the step-summary line sits at the WORLD's summary band (geometryFor's summaryTop),
    // so it lands at world y 720 at every window size rather than 380 at 900x560.
    const ReplayLayout::Geometry g = ReplayLayout::geometryFor(worldDrawSize(window).x, worldDrawSize(window).y);
    summaryText.setPosition({60.f, g.summaryTop});
    window.draw(summaryText);
}

// B2c -- the Decision Fork strip: the four-line study readout in ReplayLayout's strip band.
// Every string comes from ForkStrip (the pure layer), so the drawn bytes and the headless
// assertion in tests/test_fork_render.cpp are the same bytes -- one source of truth.
//
// The band is world-unit geometry (stripTop = worldH - 280, pitch 24, x 60..panelX-20), so
// the same four lines land at 620/644/668/692 at 1600x900, 1280x800 AND 900x560 -- never at
// a window-pixel position (the A3 rule).
void ReplayView::drawForkStrip(const ReplayInternals::ReplayState &state)
{
    const ReplayLayout::Geometry g = ReplayLayout::geometryFor(worldDrawSize(window).x, worldDrawSize(window).y);

    // study label -- rule 8: this lens reveals the dealer's hole card, so it is a cheating
    // lens and must say so, unmissably (20pt red, the FIRST line of the strip). The string
    // is the shipped one (Game::replayForkStudyLabelForTest(), src/Game.cpp:155/:1177) pinned
    // against ForkStrip::kStudyLabel by the test -- rendered, never reworded here.
    sf::Text label(font, ForkStrip::kStudyLabel, 20);
    label.setFillColor(sf::Color(255, 60, 60));
    label.setPosition({g.stripLeft, g.labelTop});
    window.draw(label);

    // drift caveat -- rule 8's honesty half: a different action consumes a different number of
    // cards, so from the next round on everyone gets different cards. That is realistic, not a
    // bug, but it must be ON SCREEN or players read the second line as fate. A tooltip is not
    // in scope and does not count.
    sf::Text caveat(font, ForkStrip::kDriftCaveat, 14);
    caveat.setFillColor(sf::Color(200, 200, 210));
    caveat.setPosition({g.stripLeft, g.caveatTop});
    window.draw(caveat);

    // The two lines only make sense at a decision, so they are drawn from the step the
    // timeline is parked on -- the same step drawStepSummary reads.
    if (replay.steps.empty() || state.currentStepIndex < 0 ||
        state.currentStepIndex >= static_cast<int>(replay.steps.size()))
        return;

    const ReplayInternals::ReplayStep &step = replay.steps[state.currentStepIndex];
    const bool isDecision =
        step.type == ReplayInternals::ReplayStep::Type::PlayerDecision ||
        step.type == ReplayInternals::ReplayStep::Type::InsuranceDecision;
    if (!isDecision)
        return;

    // Line 1: the action the player actually took, with the 1-based (round N, hand M).
    const char taken = step.action.empty() ? '\0' : step.action[0];
    sf::Text takenLine(font, ForkStrip::takenLine(step.roundIndex, step.handIndex, taken), 14);
    takenLine.setFillColor(sf::Color(230, 230, 230));
    takenLine.setPosition({g.stripLeft, g.stripTop + 2.f * g.stripLineH});
    window.draw(takenLine);

    // Line 2: the alternative. In this pane no fork has been resolved yet (the F seam that
    // enters AppMode::ReplayFork is next round's), so the verdict is empty and ForkStrip's
    // whatIfLine prints "(fork this decision to see it)" rather than inventing one -- rule 2:
    // a refusal never invents a RoundRecord. The alternative shown is the book action when it
    // differs from the action taken; when the player already played the book there is no
    // different action to name, so the line is not drawn.
    const char book = replay.getBasicStrategyAction(state);
    if (book != taken && book != '\0')
    {
        sf::Text whatIf(font, ForkStrip::whatIfLine(book, std::string()), 14);
        whatIf.setFillColor(sf::Color(0, 220, 220)); // the fork line's colour, matching the markers
        whatIf.setPosition({g.stripLeft, g.stripTop + 3.f * g.stripLineH});
        window.draw(whatIf);
    }
}
