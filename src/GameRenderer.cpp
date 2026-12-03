#include <cmath>
#include "Game.hpp"
#include "GameRenderer.hpp"
#include "SideBetLabels.hpp"
#include "ModeStatsLabels.hpp"  // pure main-menu label builders for the Daily / Tournament mode rows
#include "Constants.hpp"
#include "Graphics.hpp"
#include "Replay.hpp"
// C3a: the review screen names BOTH copy actions, and the Load Shoe Code screen draws the
// paste button. The label and the button's geometry come from shoeshare so the draw site and
// the click site cannot separate -- the same reason the pause rows share *RowAt() helpers.
#include "ShoeShare.hpp"
#include "StrategyTrainer.hpp"
#include "Tournament.hpp"
// drawn via game.statsDashboard->draw(); the renderer needs the complete type, just as
// it already fully-includes Replay/StrategyTrainer/Tournament above.
#include "StatsDashboard.hpp"
#include "FontManager.hpp"
// B2c (the Decision Fork strip): the Replay screens' world-units geometry (the same
// ReplayLayout the Replay pane draws into -- the A3 rule) and the pure marker/label layer
// both draw sites read. Rule 7: the strings and the marker walk live in the pure layer so a
// headless test reaches the drawn data without a window.
#include "ReplayLayout.hpp"
#include "ForkStrip.hpp"
// B4c: the Simulation Lab draws its rows, its plot series and its row geometry from this
// pure helper (rule 7) — the same table tests/test_sim_lab_surface.cpp asserts, so the
// screen and the test cannot disagree — and shades the convergence plot through ChartPrimitives,
// which gains its first live consumer here (StatsDashboard's is the only other one).
// C4b: the tournament screen's slot geometry -- the ONE table the banner, the
// leaderboard and the --print-layout dump read, so the harness resolves the
// operator's next-stage control BY NAME and a slot cannot move without the dump
// following it (rule 7).
#include "LayoutDump.hpp"

#include "SimLabSurface.hpp"
#include "ChartPrimitives.hpp"
#include "ValueControl.hpp" // D0b's authored controls: D2c's run-history switch row is drawn from that table

#include <algorithm>
#include <functional>
#include <optional>
#include <sstream> // wrap_status_lines() on the shoe-code entry screen
#include <string>
#include "SideBet.hpp"

// The pure presentation geometry (U1/U2/U3/U6/U11) is used unqualified throughout this file.
using namespace PresentationLayout;

// ---- U11: the renderer's single coordinate basis ------------------------------
// Game::gameView is a FIXED world rect (1600x900, Game.cpp:100-111) whose viewport is letterboxed into the OS
// window by resizeView(). Window pixels and world units therefore coincide only at exactly 1600x900: every site
// that read window.getSize() while drawing into that view drew at the wrong place after a resize, and every
// hit-test that used raw sf::Mouse::getPosition (window pixels) against a world-space row pointed at a row that
// was not there.
//
// The rule for this file: draw in WORLD units (this function) and convert the cursor with
// window.mapPixelToCoords(...) before comparing it. Never mix the two.
// The world rect the renderer draws into. A static member because Game::gameView is private and GameRenderer is
// its friend; every layout call site in this file must use this, never window.getSize().
sf::Vector2f GameRenderer::worldSizeOf(const Game& game)
{
    const sf::Vector2f size = game.gameView.getSize();
    return (size.x > 0.f && size.y > 0.f)
               ? size
               : sf::Vector2f(static_cast<float>(Constants::WINDOW_WIDTH),
                              static_cast<float>(Constants::WINDOW_HEIGHT));
}

// C3a: the review screen's two COPY actions, named on screen. ReplayView's own
// instruction line is another round's file, so the names are drawn here -- in
// WORLD units (this file's rule: never window pixels), right-aligned at the far
// edge so they cannot collide with the title (window px 60,30), the instruction
// line (60,70), the status line (60,92) or the list rows from y=120. ASCII only
// (U13). The window and the world size are passed in because a file-local static
// is not a member of GameRenderer and therefore cannot reach Game's private
// window/gameView; the call site (inside modeTable(), a member) resolves both.
static void drawReplayShareKeys(sf::RenderWindow& window, const sf::Vector2f& world)
{
    const float right = world.x - 40.0f;

    sf::Text full(FontManager::get(), "C: copy the full replay", 16);
    full.setFillColor(sf::Color(200, 200, 200));
    sf::FloatRect fb = full.getLocalBounds();
    full.setOrigin(sf::Vector2f(fb.size.x, 0.0f));
    full.setPosition(sf::Vector2f(right, 0.035f * world.y));
    window.draw(full);

    sf::Text seed(FontManager::get(), "S: copy the shuffle seed only", 16);
    seed.setFillColor(sf::Color(255, 215, 0));
    sf::FloatRect sb = seed.getLocalBounds();
    seed.setOrigin(sf::Vector2f(sb.size.x, 0.0f));
    seed.setPosition(sf::Vector2f(right, 0.075f * world.y));
    window.draw(seed);
}

// Single source of truth for draw()'s AppMode->{backdrop, render} dispatch: one table replaces the old backdrop
// if/else-if chain + separate dispatch switch
// Per-mode modules still call their own ->draw(window); this only routes to them after clearing. Render lambdas use the
// enclosing GameRenderer via implicit `this`
// are non-const and must be called on that live renderer).
const std::map<AppMode, ModeEntry>& GameRenderer::modeTable()
{
    // Single source of truth for draw()'s AppMode->{backdrop, render} dispatch: one table replaces the old
    // backdrop if/else-if chain + separate dispatch switch
    // drift apart. Built once on first use; the render lambdas capture this directly (we are in the GameRenderer member), so
    // they call the non-const draw* methods on that live instance
    static std::map<AppMode, ModeEntry> table;
    if (!table.empty())
        return table;

    // Populating for the first time: one row per AppMode. `t[X] = {backdrop, render}` keeps each entry's backdrop color and
    // its render fn on the same line so they can't drift apart either.
    table[AppMode::MainMenu] = {std::nullopt, [=](Game& g)
                                { drawMainMenu(g); }};
    // U7 name-entry screen: plain backdrop so the editor stands apart from the menu; rendered by drawNameEntry().
    table[AppMode::NameEntry] = {std::nullopt, [=](Game& g)
                                 { drawNameEntry(g); }};
    // The shoe-code entry screen: same plain backdrop as the name entry, so both editors stand apart
    // from the menu (IDEAS.md #4 milestone 2b).
    table[AppMode::ShoeCodeEntry] = {std::nullopt, [=](Game& g)
                                     { drawShoeCodeEntry(g); }};
    // The Daily's one-and-done screens: a scored day lands on the summary, never on another shoe, and
    // the summary's list is where past runs (and their replays) live.
    table[AppMode::DailySummary] = {std::nullopt, [=](Game& g)
                                    { drawDailySummary(g); }};
    table[AppMode::DailyHistory] = {std::nullopt, [=](Game& g)
                                    { drawDailyHistory(g); }};
    // Shared felt table + HUD + betting/side-bet/summary/achievement readouts, shared by Playing and Tournament (so a tournament
    // renders exactly like an ordinary game with no duplicate rendering). Drawn once per frame by whichever mode is active.
    table[AppMode::Playing] = {std::nullopt, [=](Game& g)
                               {
                                   drawPlaySession(g);
                                   // A Daily IS ordinary play on a seeded shoe, so it reuses this screen
                                   // exactly. The one thing it adds is the banner, which no-ops when no
                                   // Daily is running -- so ordinary play is byte-for-byte unchanged.
                                   if (g.dailyActive())
                                       drawDailyBanner(g);
                               }};
    // Paused: same felt + HUD readout as Playing but with the pause menu instead of betting/side-bet overlays.
    table[AppMode::Paused] = {std::nullopt, [=](Game& g)
                              {
                                  drawGameTable(g);
                                  g.updateHUDState();
                                  g.hud.update(g.hudState);
                                  g.hud.draw(g.window);
                                  drawSoundStatus(g);
                                  drawPauseMenu(g);
                              }};
    table[AppMode::StrategyTrainer] = {sf::Color(96, 0, 128), [=](Game& g)
                                       { g.trainer->draw(g.window, g.cardTexture); }};
    // Tournament: reuses the felt table + HUD exactly like Playing (maximum code reuse -- you play an ordinary shoe with real
    // decisions), then layers on the tournament banner during play and the end-of-tournament leaderboard once it is complete.
    table[AppMode::Tournament] = {std::nullopt, [=](Game& g)
                                  {
                                      drawPlaySession(g);
                                      if (g.tournament && !g.tournament->isComplete())
                                          drawTournamentBanner(g);
                                      else if (g.tournament && g.tournament->isComplete())
                                          drawTournamentLeaderboard(g);
                                  }};
    table[AppMode::Achievements] = {sf::Color(18, 28, 24), [=](Game& g)
                                    { drawAchievementList(g); }};
    table[AppMode::GameRules] = {sf::Color(30, 30, 40), [=](Game& g)
                                 { drawGameRules(g); }};
    table[AppMode::StatsDashboard] = {sf::Color(15, 22, 30), [=](Game& g)
                                      { if (g.statsDashboard) g.statsDashboard->draw(g.window); }};
    // ReplayHistory + ReplayPlaying share one render fn; felt cleared by the default branch above.
    table[AppMode::ReplayHistory] = {std::nullopt, [=](Game& g)
                                     {
                                         g.replay->draw();
                                         // The two copy actions are named here, not in ReplayView's
                                         // instruction line (that file is next round's).
                                         drawReplayShareKeys(g.window, worldSizeOf(g));
                                     }};
    table[AppMode::ReplayPlaying] = {std::nullopt, [=](Game& g)
                                     { g.replay->draw(); }};
    // B2c: AppMode::ReplayFork had NO row here before this round, so the mode drew nothing at
    // all -- the study lens was reachable only from tests. Same plain backdrop as the Replay
    // pair (default clear + backgroundSprite felt): the fork is the Replay pane plus the strip.
    table[AppMode::ReplayFork] = {std::nullopt, [=](Game& g)
                                   { drawReplayFork(g); }};
    // B4c: the Simulation Lab (A9 #5 is answered MODE, so it is a screen of its own and not
    // a StatsDashboard panel). An explicit backdrop distinct from StatsDashboard's (15,22,30)
    // and Achievements' (18,28,24) — the value is recorded in RESULT.md and asserted by
    // tests/test_rendering.cpp's expectedBackdrops(), so a mode's clear color and its draw
    // fn cannot drift apart (one table, one line).
    table[AppMode::Simulation] = {sf::Color(24, 40, 34), [=](Game& g)
                                   { drawSimulationLab(g); }};

    return table;
}

void GameRenderer::draw(Game& game)
{
    // Unknown mode: default backdrop (plain clear + backgroundSprite) and no render
    static const ModeEntry fallback{std::nullopt, [](Game&) {}};
    auto it = modeTable().find(game.appMode);
    const ModeEntry& entry = (it != modeTable().end()) ? it->second : fallback;

    if (entry.backdrop)
        game.window.clear(*entry.backdrop);
    else
    {
        game.window.clear();
        game.window.draw(*game.backgroundSprite);
    }

    entry.render(game);

    game.window.display();
}

ModeEntry GameRenderer::modeEntryForTest(AppMode appMode)
{
    static const ModeEntry fallback{std::nullopt, [](Game&) {}}; // nullopt backdrop (=> default clear + backgroundSprite), no-op render for an unknown mode
    auto it = modeTable().find(appMode);
    return (it != modeTable().end()) ? it->second : fallback;
}

// render the full achievement list: each entry shows its unlocked/locked state plus name and
// description. Pure presentation; reads game.achievementManager_ through the shared Game friend link, exactly like drawSoundStatus
// reads sound_. The Escape-to-menu control lives in InputHandler::processAchievementEvents.
void GameRenderer::drawAchievementList(Game& game)
{
    const auto& defs = game.achievementManager_.all();
    const sf::Vector2f world = worldSizeOf(game);
    const float cx = world.x / 2.0f;

    // U3 + C2b: this screen reads ONE space -- the world rect from worldSizeOf().
    // Row pitch is derived from the space between header and footer, and the list is
    // clipped to the rows that actually fit, so overlap is impossible by construction
    // at any window size. C2b adds the second half: the screen has two SECTIONS, and
    // BOTH own the whole list band -- the challenges are no longer the leftover sliver
    // under the achievement rows. The section is state inside AppMode::Achievements
    // (InputHandler owns it; AppMode itself is append-only and gains no value), and
    // the geometry comes from the SAME achievementsLayout the tests read -- one source
    // of truth (milestone 3). For the Achievements section that function IS
    // achievementListLayout verbatim, so the `ach` dump rows do not move.
    const auto& chDefs = Challenge::table();
    const AchievementsSection section = game.inputHandler.achievementsSection();
    const int rowCount = (section == AchievementsSection::Achievements)
                            ? static_cast<int>(defs.size())
                            : static_cast<int>(chDefs.size());
    const AchievementsLayout L = achievementsLayout(world.x, world.y, rowCount, section);

    // The title names the section the screen is showing -- the same label the switcher
    // logs and the tests read, so the on-screen check can prove the switch happened.
    sf::Text title(FontManager::get(), achievementsSectionLabel(section), 34);
    title.setFillColor(sf::Color(255, 215, 0));
    const auto tb = title.getLocalBounds();
    title.setOrigin(sf::Vector2f(tb.size.x / 2.0f, 0));
    title.setPosition(sf::Vector2f(cx, L.titleY));
    game.window.draw(title);

    // Type scales with the row pitch so a compressed list stays readable rather than colliding.
    const float rowH = L.rowHeight;
    const int stateFont = std::max(12, static_cast<int>(rowH * 0.36f));
    const int nameFont  = std::max(12, static_cast<int>(rowH * 0.33f));
    const int descFont  = std::max(10, static_cast<int>(rowH * 0.23f));

    // The Achievements section: the twelve rows, unchanged in content, drawn from the
    // layout's own columns (L.leftX / L.nameX) instead of the cx - 224 / cx - 184
    // window-pixel literals, and clipped to L.visibleRows.
    if (section == AchievementsSection::Achievements)
    {
        float y = L.startRowY;
        int drawn = 0;
        for (const auto& def : defs)
        {
            if (drawn >= L.visibleRows)
                break;  // the rest would collide with the footer

            sf::Text state(FontManager::get(), def.unlocked ? "[X]" : "[ ]", stateFont);
            state.setFillColor(def.unlocked ? sf::Color(103, 255, 103) : sf::Color(160, 160, 160));
            state.setPosition(sf::Vector2f(L.leftX, y));
            game.window.draw(state);

            sf::Text name(FontManager::get(), def.name, nameFont);
            name.setFillColor(def.unlocked ? sf::Color::White : sf::Color(190, 190, 190));
            name.setPosition(sf::Vector2f(L.nameX, y));
            game.window.draw(name);

            sf::Text desc(FontManager::get(), def.description, descFont);
            desc.setFillColor(sf::Color(160, 160, 160));
            desc.setPosition(sf::Vector2f(L.nameX, y + rowH * 0.43f));
            game.window.draw(desc);

            y += rowH;
            ++drawn;
        }
    }
    // C2b -- the CHALLENGES section, drawn into the WHOLE list band (the same
    // bandTop/bandBottom/listHeight the Achievements rows own), at the layout's
    // own L.rowHeight, which is clamped to the 26-world-unit floor -- the old
    // 13-window-pixel kMinChallengeLine and the sectionTop/sectionBottom/sectionH
    // sliver math are gone, and the row pitch no longer depends on how many
    // achievement rows happen to exist. The readouts still come from the
    // manager's own accessors -- active()/met()/currentStreak()/bestStreak() --
    // never a second counter, which is the one contract the screen must not break.
    if (section == AchievementsSection::Challenges)
    {
        const int activeId = game.challengeManager_.active();
        const float lineH = L.rowHeight;
        const int headFont = std::max(10, static_cast<int>(lineH * 0.40f));
        const int nameFont = std::max(10, static_cast<int>(lineH * 0.36f));
        const int descFont = std::max(9, static_cast<int>(lineH * 0.26f));

        float cy = L.bandTop;
        int chDrawn = 0;
        for (const auto& def : chDefs)
        {
            if (chDrawn >= L.visibleRows)
                break;  // the rest would collide with the footer

            const int id = def.id;
            const bool armed = (id == activeId);
            const bool met = game.challengeManager_.met(id);

            // The armed marker is '>' on the armed id; '[X]' marks a challenge already met.
            const std::string marker = met ? std::string("[X]") : (armed ? std::string(">  ") : std::string("[ ]"));
            sf::Text chState(FontManager::get(), marker, headFont);
            chState.setFillColor(armed ? sf::Color(255, 215, 0) : (met ? sf::Color(103, 255, 103) : sf::Color(160, 160, 160)));
            chState.setPosition(sf::Vector2f(L.leftX, cy));
            game.window.draw(chState);

            sf::Text chName(FontManager::get(), def.name, nameFont);
            chName.setFillColor(armed ? sf::Color(255, 215, 0) : sf::Color(190, 190, 190));
            chName.setPosition(sf::Vector2f(L.nameX, cy));
            game.window.draw(chName);

            sf::Text chDesc(FontManager::get(), def.description, descFont);
            chDesc.setFillColor(sf::Color(160, 160, 160));
            chDesc.setPosition(sf::Vector2f(L.nameX, cy + lineH * 0.43f));
            game.window.draw(chDesc);

            // The streak readout is the manager's own -- never a second counter.
            const std::string streak = std::string("streak ") + std::to_string(game.challengeManager_.currentStreak(id)) +
                                       std::string(" / best ") + std::to_string(game.challengeManager_.bestStreak(id));
            sf::Text chStreak(FontManager::get(), streak, descFont);
            chStreak.setFillColor(sf::Color(160, 160, 160));
            chStreak.setPosition(sf::Vector2f(L.nameX, cy + lineH * 0.70f));
            game.window.draw(chStreak);
            cy += lineH;
            ++chDrawn;
        }

        // The section's note line: the tag rule, in the same band, only if it fits
        // above the footer gap.
        if (cy + lineH <= L.bandBottom)
        {
            sf::Text chNote(FontManager::get(), "A constrained shoe is tagged in its career history.", descFont);
            chNote.setFillColor(sf::Color(140, 140, 140));
            chNote.setPosition(sf::Vector2f(L.leftX, cy));
            game.window.draw(chNote);
        }
    }

    // Milestone 5 -- the rule stated in the UI, in the exact locked words. One
    // contiguous ASCII literal (no concatenation) so the postcheck grep and the
    // on-screen gold-pixel probe both find it. Drawn at world x 40.f on the
    // footer line, left-aligned, so it never collides with the centred "Esc:
    // back" hint that stays exactly where it is.
    sf::Text dailyRule(FontManager::get(), "Challenges never run inside the Daily", 14);
    dailyRule.setFillColor(sf::Color(255, 215, 0));
    dailyRule.setPosition(sf::Vector2f(40.f, L.footerY));
    game.window.draw(dailyRule);

    sf::Text hint(FontManager::get(), "Esc: back", 14);
    hint.setFillColor(sf::Color(140, 140, 140));
    hint.setPosition(sf::Vector2f(cx, L.footerY));
    game.window.draw(hint);

    // C2b -- the switcher has to be findable on screen: the hint names the keys
    // the switcher actually answers (Left/Right, Tab also accepted), sits on the
    // same footer line to the right of the centred "Esc: back" hint, and is ASCII
    // only. It is drawn in BOTH sections, so neither view is a dead end.
    sf::Text switchHint(FontManager::get(), "Left/Right: switch between Achievements and Challenges", 14);
    switchHint.setFillColor(sf::Color(140, 140, 140));
    switchHint.setPosition(sf::Vector2f(world.x - 40.f, L.footerY));
    switchHint.setOrigin(sf::Vector2f(switchHint.getLocalBounds().size.x, 0));
    game.window.draw(switchHint);
}


// brief popup for the most recently unlocked achievement during play. Shown only while HUDState has a name set;
// Game arms its lifetime on unlock and RoundEngine::tick clears the name once that lifetime elapses, so it never
// persists past ~ACHIEVEMENT_TOAST_SECONDS. Drawn just above the end-of-round summary line.
void GameRenderer::drawPendingAchievement(Game& game)
{
    if (game.hudState.pendingAchievementName.empty())
        return;

    const float w = static_cast<float>(game.window.getSize().x);
    sf::Text banner(FontManager::get(), std::string("NEW! ") + game.hudState.pendingAchievementName, 18);
    banner.setFillColor(sf::Color(255, 215, 0));
    const auto bb = banner.getLocalBounds();
    banner.setOrigin(sf::Vector2f(bb.size.x / 2.0f, 0));
    banner.setPosition(sf::Vector2f(w / 2.0f, 452.f));
    game.window.draw(banner);
}

// Shared table-draw for Playing and Paused states (dealer + players + chips).
void GameRenderer::drawGameTable(Game& game)
{
    // advance the reveal clock by one frame and clear stale reveal state if a round reset is detected, before
    // any cards are drawn so every card in this table share one consistent animation timeline. Presentation only.
    advanceRevealClock(game);

    // draw the shoe stack first so it sits behind every dealt card. Cards slide out from this
    // single visible deck near the dealer
    drawDeck(game);

    // Lay out split hands once so cards, chips and the active-player highlight all line up.
    std::vector<PlayerHandLayout> lanes = allocatePlayerLanes(game);

    drawDealer(game);
    drawPlayers(game, lanes);
    drawChips(game, lanes);
}

// thin sound-status indicator at the bottom-right corner
void GameRenderer::drawSoundStatus(Game& game) const
{
    const SoundManager::Settings s = game.sound_.settings();
    std::string label = s.muted ? "Sound: Muted" : "Sound: On";

    sf::Text text(FontManager::get());
    text.setString(label);
    text.setCharacterSize(14);
    text.setFillColor(sf::Color::White);

    const float x = static_cast<float>(Constants::WINDOW_WIDTH) - 96.f;
    const float y = static_cast<float>(Constants::WINDOW_HEIGHT) - 26.f;
    text.setPosition(sf::Vector2f{x, y});

    game.window.draw(text);
}

// Split hands fan up-and-to-the-right from each seat's betting circle; the vertical step keeps them from piling on
// one another or onto a neighbour, whose group is nudged outward when their footprints collide (below).
std::vector<PlayerHandLayout> GameRenderer::allocatePlayerLanes(Game& game) const
{
    const std::size_t n = game.players.size();
    if (n == 0)
        return {};

    const float spreadX = Constants::SPLIT_SPREAD_X;
    const float spreadY = Constants::SPLIT_SPREAD_Y;
    const float leftBound = Constants::HANDS_LEFT_MARGIN;
    const float rightBound = Constants::HANDS_RIGHT_MARGIN;

    // Cascade step per split hand (0 for a single hand; else j-(hands-2)): newest takes the up-right slot, earlier ones
    // shift one step down-left; <=2 hands reproduce the original staircase exactly.
    auto stepAt = [](int j, int hands) -> float
    {
        if (hands <= 1)
            return 0.f;
        return static_cast<float>(j - (hands - 2));
    };

    // Track each seat's horizontal footprint (card left..right edge + padding) for neighbour collisions; for 3-4 hands
    // it extends left of the anchor because earlier split hands step down-left.
    std::vector<float> cx(n), leftEdge(n), rightEdge(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        cx[i] = Constants::PLAYER_X + getPlayerPosition(game, i, n).x;

        const int hands = static_cast<int>(game.players[i].hands.size());
        float minX = cx[i], maxX = cx[i];
        for (int j = 0; j < hands; ++j)
        {
            const float xj = cx[i] + stepAt(j, hands) * spreadX;
            minX = std::min(minX, xj);
            maxX = std::max(maxX, xj + Constants::CARD_WIDTH);
        }
        leftEdge[i] = minX;
        rightEdge[i] = maxX + Constants::BOX_PAD;
    }

    // Split each seat overlap and cascade the push outward
    // colliders); repeated passes settle it within MAX_SPLIT_HANDS+1 seats, leaving uncollided ones exactly put.
    for (std::size_t pass = 0; pass < n; ++pass)
    {
        bool changed = false;
        for (std::size_t i = 0; i + 1 < n; ++i)
        {
            const float overlap = rightEdge[i] - leftEdge[i + 1];
            if (overlap > 0.0f)
            {
                const float half = overlap * 0.5f;
                cx[i] -= half;
                leftEdge[i] -= half;
                rightEdge[i] -= half;
                cx[i + 1] += half;
                leftEdge[i + 1] += half;
                rightEdge[i + 1] += half;
                changed = true;
            }
        }
        if (!changed)
            break;
    }

    // Clamp the row into the usable band: a no-op when seats fit, else nudge the whole row to clear an overflowing
    // margin (right on left-edge overflow, left on right). We only move on actual overflow
    // is room on one side would drag hands and chips off their rings in normal play.
    float shift = 0.0f;
    if (leftEdge[0] < leftBound)
        shift = leftBound - leftEdge[0]; // too far left: nudge right
    else if (rightEdge[n - 1] > rightBound)
        shift = rightBound - rightEdge[n - 1]; // too far right: nudge left
    for (std::size_t i = 0; i < n; ++i)
    {
        cx[i] += shift;
        leftEdge[i] += shift;
        rightEdge[i] += shift;
    }

    // Convert seats to per-hand x/y. drawChips reads the same leftX/offsetY
    // own slot (e.g. the 3rd of 4 hands sits at step 0 = its original betting circle).
    std::vector<PlayerHandLayout> lanes(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        const int hands = static_cast<int>(game.players[i].hands.size());
        PlayerHandLayout& lane = lanes[i];
        lane.cx = cx[i];
        lane.cw = Constants::CARD_WIDTH + static_cast<float>((hands > 0 ? hands : 1) - 1) * spreadX + Constants::BOX_PAD;
        for (int j = 0; j < hands; ++j)
        {
            const float step = stepAt(j, hands);
            lane.leftX.push_back(cx[i] + step * spreadX);
            lane.offsetY.push_back(-step * spreadY);
        }
    }

    return lanes;
}

void GameRenderer::resizeView(sf::RenderWindow& window, sf::View& view)
{
    float windowRatio = static_cast<float>(window.getSize().x) /
                        static_cast<float>(window.getSize().y);
    float viewRatio = view.getSize().x / view.getSize().y;

    if (windowRatio > viewRatio)
    {
        view.setViewport(sf::FloatRect(
            {(1.f - viewRatio / windowRatio) / 2.f, 0.f},
            {viewRatio / windowRatio, 1.f}));
    }
    else
    {
        view.setViewport(sf::FloatRect(
            {0.f, (1.f - windowRatio / viewRatio) / 2.f},
            {1.f, windowRatio / viewRatio}));
    }

    window.setView(view);
}

void GameRenderer::drawDealer(Game& game)
{
    if (game.roundState == RoundState::PlayerTurn || game.roundState == RoundState::OfferInsurance)
    {
        // slide the up card and the (face-down) hole card in from the shoe over their staggered reveal window.
        // The two end-points match the settled DealerTurn layout (DEALER_X, then +card spacing)
        // a seamless flip rather than a jump
        Graphics::CardDealTween upTween;
        upTween.start = sf::Vector2f(Constants::SHOE_X, Constants::SHOE_Y);
        upTween.end = sf::Vector2f(Constants::DEALER_X, Constants::DEALER_Y);
        upTween.duration = dealSlideSeconds(game);
        upTween.elapsed = std::max(0.f, dealClock_ - dealerRevealAtFor(game, 0, dealClock_));
        auto up = Graphics::makeCardSprite(game.dealer.getCard(0), game.cardTexture);
        up.setPosition(upTween.position());
        game.window.draw(up);

        Graphics::CardDealTween holeTween;
        holeTween.start = sf::Vector2f(Constants::SHOE_X, Constants::SHOE_Y);
        holeTween.end = sf::Vector2f(Constants::DEALER_X + Constants::CARD_WIDTH + 8.f, Constants::DEALER_Y);
        holeTween.duration = dealSlideSeconds(game);
        holeTween.elapsed = std::max(0.f, dealClock_ - dealerRevealAtFor(game, 1, dealClock_));
        auto back = Graphics::makeCardBackSprite(game.cardTexture);
        back.setPosition(holeTween.position());
        game.window.draw(back);
        return;
    }

    // seed the hole-card flip the first time this round's full dealer hand is revealed (the transition into
    // DealerTurn / Cleanup). The turn then eases that card from an edge-on pose to flat
    if (!dealerFlipStarted_ && game.dealer.size() >= 2)
    {
        dealerFlipStarted_ = true;
        dealerFlipStart_ = dealClock_;
    }

    for (std::size_t i = 0; i < game.dealer.size(); i++)
    {
        // slide each revealed card in from the shoe over its staggered reveal window. Cards are spaced one
        // width plus a small gap apart, matching the PlayerTurn end-points
        Graphics::CardDealTween tween;
        tween.start = sf::Vector2f(Constants::SHOE_X, Constants::SHOE_Y);
        tween.end = sf::Vector2f(Constants::DEALER_X + i * (Constants::CARD_WIDTH + 8.f), Constants::DEALER_Y);
        tween.duration = dealSlideSeconds(game);
        tween.elapsed = std::max(0.f, dealClock_ - dealerRevealAtFor(game, (int)i, dealClock_));

        auto sprite = Graphics::makeCardSprite(game.dealer.getCard(i), game.cardTexture);
        sprite.setPosition(tween.position());

        // flip the hole card (index 1) as it is revealed
        // pivot is set to the card's centre first, then positioned by an extra half-card
        // slot (identical to the non-flipped cards), while rotating around the geometric centre --
        // always settles exactly upright instead of drifting off-slot or getting stuck edge-on.
        if (i == 1 && dealerFlipStarted_ && dealerFlipStart_ >= 0.f)
        {
            tween.flipping = true;
            tween.flipDuration = holeFlipSeconds(game);
            tween.flipElapsed = std::max(0.f, dealClock_ - dealerFlipStart_);
            float rotationDeg = 90.f * (1.f - tween.flipProgress());

            sprite.setOrigin(sf::Vector2f(Constants::CARD_WIDTH / 2.f, Constants::CARD_HEIGHT / 2.f));
            sprite.setPosition(sf::Vector2f(tween.position().x + Constants::CARD_WIDTH / 2.f,
                                            tween.position().y + Constants::CARD_HEIGHT / 2.f));
            sprite.rotate(sf::degrees(rotationDeg));
        }

        game.window.draw(sprite);
    }
    // Draw the dealer's total to the left of their hand, once the hand has finished.
    if (game.roundState == RoundState::DealerTurn || game.roundState == RoundState::Cleanup)
    {
        if (game.dealer.size() > 0)
            drawTotal(game, game.dealer.getValue(), Constants::DEALER_X - 40.f,
                      Constants::DEALER_Y + Constants::CARD_HEIGHT / 2.f, true);

        // Center the label horizontally over the dealer's card row and vertically on the cards' midline.
        int n = static_cast<int>(game.dealer.size());
        float cx = Constants::DEALER_X + static_cast<float>(n - 1) * 30.f + Constants::CARD_WIDTH / 2.f;
        float cy = Constants::DEALER_Y + Constants::CARD_HEIGHT / 2.f;

        // Draw BUSTED label centered over the busted dealer hand.
        if (game.dealer.isBust())
            drawStatusLabel(game, "BUSTED", cx, cy, sf::Color(255, 0, 0));

        // Draw BLACKJACK! callout centered over a blackjack dealer hand.
        if (game.dealer.isBlackjack())
            drawStatusLabel(game, "BLACKJACK!", cx, cy, sf::Color(0, 180, 0));
    }
}

sf::Vector2f GameRenderer::getPlayerPosition(Game& game, size_t playerIndex, size_t totalPlayers) const
{
    // Seats map onto fixed betting-circle rings (0-indexed); the six-row layout below is that projection and smaller
    // seat counts reuse a subset, so every hand stays on a ring.
    static const int slotMap[7][6] = {
        {},
        {2},               // 1 player -> circle 3 (centre)
        {2, 4},            // 2 players -> circles 2 and 4
        {1, 2, 3},         // 3 players -> circles 1, 3, 5
        {1, 2, 3, 4},      // 4 players -> circles 1, 3, 4, 6
        {0, 1, 2, 3, 4},   // 5 players -> every ring except circle 6
        {0, 1, 2, 3, 4, 5} // 6 players -> all rings (unchanged)
    };

    const size_t slot = slotMap[totalPlayers][playerIndex];

    // Manual per-player offsets for fine-tuning placement
    static const sf::Vector2f playerOffsets[6] = {
        {-21.f, -1.f}, // Player 0
        {-3.f, -9.f},  // Player 1
        {-1.f, 0.f},   // Player 2
        {8.f, 0.f},    // Player 3
        {7.f, -3.f},   // Player 4
        {6.f, 7.f}     // Player 5
    };
    // Arrange players in an arc around the table. The felt
    // with the window, while card sprites stay a fixed 64px
    // and fitted so each seat's chip stack lands in its printed ring: radiusX tracks the window width (the rings
    // spread horizontally), radiusY the height, and centerY absorbs the fixed card-height + chip offset that
    // sits between a seat anchor and its ring.
    float centerX = static_cast<float>(Constants::WINDOW_WIDTH) / 2.f - 12;
    float centerY = static_cast<float>(Constants::WINDOW_HEIGHT) * 0.888f;
    float radiusX = static_cast<float>(Constants::WINDOW_WIDTH) * 0.286f;
    float radiusY = static_cast<float>(Constants::WINDOW_HEIGHT) * 0.5f;

    // Fixed six-ring projection: reuse the 6-player ring centers
    const size_t n = 6;
    float arcSpan = 60.f + (n - 2) * 15.f;
    float startAngle = -arcSpan / 2.f;
    float angleStep = arcSpan / (n - 1);

    float angle = startAngle + static_cast<float>(slot) * angleStep;
    float angleRad = angle * 3.14159f / 180.f;

    float x = centerX + radiusX * sin(angleRad);
    float y = static_cast<float>(centerY - radiusY * cosh(0.78 * angleRad));

    sf::Vector2f offset = (slot < 6) ? playerOffsets[slot] : sf::Vector2f(0.f, 0.f);
    return {x - Constants::PLAYER_X + offset.x, y - Constants::PLAYER_Y + offset.y};
}

// Draws a numeric hand total (16pt) on a small dark pill. With rightAlign the number's right edge sits at x
// (used for the dealer, flush left of its cards); otherwise it is centered on the anchor (player hands above
// each card fan). U6: the number used to be bare white text straight on the green felt arc, the lowest-contrast
// placement in the game; the dark backing makes it readable over any card that reaches up behind it.
void GameRenderer::drawTotal(Game& game, int value, float x, float y, bool rightAlign) const
{
    sf::Text text(FontManager::get(), std::to_string(value), 16.f);
    text.setFillColor(sf::Color::White);
    sf::FloatRect bounds = text.getLocalBounds();

    // The pill is centred on the anchor; the text is placed to match its own origin convention.
    const float textCx = rightAlign ? x - bounds.size.x / 2.f : x;
    const sf::Rect<float> pill = totalPillRect(textCx, y, bounds.size.x, bounds.size.y);
    sf::RectangleShape backing(sf::Vector2f(pill.size.x, pill.size.y));
    backing.setPosition(sf::Vector2f(pill.position.x, pill.position.y));
    backing.setFillColor(sf::Color(0, 0, 0, 165));
    game.window.draw(backing);

    if (rightAlign)
        text.setOrigin(sf::Vector2f(bounds.size.x, bounds.size.y / 2.f));
    else
        text.setOrigin(sf::Vector2f(bounds.size.x / 2.f, bounds.size.y / 2.f));
    text.setPosition(sf::Vector2f(x, y));
    game.window.draw(text);
}


// Draw a status label ("BUSTED"/"BLACKJACK!") centered horizontally and vertically over a hand's anchor
// point so it sits squarely on the cards instead of flush to one corner. 18pt bold text; color is chosen
// by the caller (red for busted, green for "Blackjack!").
void GameRenderer::drawStatusLabel(Game& game, const std::string& label, float cx, float cy, const sf::Color& color) const
{
    sf::Text text(FontManager::get(), label, 18.f);
    text.setStyle(sf::Text::Bold);
    text.setFillColor(color);
    sf::FloatRect bounds = text.getLocalBounds();
    text.setOrigin(sf::Vector2f(bounds.size.x / 2.f, bounds.size.y / 2.f));
    text.setPosition(sf::Vector2f(cx, cy));
    game.window.draw(text);
}

void GameRenderer::drawPlayers(Game& game, const std::vector<PlayerHandLayout>& lanes)
{
    for (size_t playerIndex = 0; playerIndex < game.players.size(); playerIndex++)
    {
        auto& p = game.players[playerIndex];
        sf::Vector2f pos = getPlayerPosition(game, playerIndex, game.players.size());
        float xOffset = pos.x;
        float yOffset = pos.y;

        // Draw player name and bankroll above their hand
        std::string playerLabel = p.getName() + "  $" + std::to_string(p.getBankroll());
        sf::Text bankrollText(FontManager::get(), playerLabel, 16.f);
        bankrollText.setFillColor(sf::Color(180, 255, 180));
        bankrollText.setPosition(sf::Vector2f(Constants::PLAYER_X + xOffset - 20, Constants::PLAYER_Y + yOffset + 160.f));
        game.window.draw(bankrollText);

        if (playerIndex == game.activePlayerIndex && game.roundState == RoundState::PlayerTurn)
        {
            const PlayerHandLayout& lane = lanes[playerIndex];
            sf::RectangleShape highlight(sf::Vector2f(lane.cw + 80.f, 260.f));
            highlight.setFillColor(sf::Color(255, 255, 0, 30));
            highlight.setOutlineColor(sf::Color(255, 255, 0, 150));
            highlight.setOutlineThickness(2.f);
            highlight.setPosition(sf::Vector2f(lane.cx - (lane.cw) * 0.5f, Constants::PLAYER_Y + yOffset - 40.f));
            game.window.draw(highlight);

            sf::Text turnLabel(FontManager::get(), "YOUR TURN", 14.f);
            turnLabel.setFillColor(sf::Color(255, 255, 0));
            turnLabel.setPosition(sf::Vector2f(lane.cx, Constants::PLAYER_Y + yOffset + 180.f));
            game.window.draw(turnLabel);
        }

        for (std::size_t handIndex = 0; handIndex < p.hands.size(); handIndex++)
        {
            const Hand& hand = p.hands[handIndex];
            float handX = lanes[playerIndex].leftX[handIndex];
            float handY = Constants::PLAYER_Y + yOffset + lanes[playerIndex].offsetY[handIndex];

            // Rebalance so the bet stays centered on the hand instead of fanning right into the neighbour. This applies to
            // any long fan (>=4 cards, even or odd) and to doubled-down hands; -8*N centers the whole row on the chips (the
            // two middle cards for even counts, the single middle card for odd). A single card, the initial 2-card deal and
            // non-doubled 3-card hands stay put. Note: odd long hands rebalance too
            // them snap back to the original position before.
            const int nCards = static_cast<int>(hand.size());
            float cardShift = 0.f;
            if (nCards > 2 && (nCards >= 4 || hand.isDoubledDown()))
                cardShift = cardFanCenterShift(nCards);   // exactly -(n-1)*step/2, so the fan centres on the anchor
            float fanLeftX = handX + cardShift; // where card 0 actually sits after rebalancing

            // Safety clamp: keep the whole row inside the side-panel band
            // long rebalanced / doubled-down fan. Normal single and double hands sit well within the band and are left
            // exactly put; only an overflowing fan is nudged back in-bounds (preserving its anchored seat).
            const float fanWidth = cardFanWidth(nCards);
            if (fanLeftX < Constants::HANDS_LEFT_MARGIN)
                fanLeftX = Constants::HANDS_LEFT_MARGIN;
            else
            {
                float rightmost = fanLeftX + fanWidth;
                if (rightmost > Constants::HANDS_RIGHT_MARGIN)
                    fanLeftX = Constants::HANDS_RIGHT_MARGIN - fanWidth;
            }

            // Draw cards for this hand
            for (std::size_t i = 0; i < hand.size(); i++)
            {
                float cardX = fanLeftX + i * kCardFanStep;
                float cardY = handY - i * kCardFanStep;

                // ease this card in from the shoe over its staggered reveal window. A fully-arrived card sits
                // exactly on (cardX, cardY), so settled frames are pixel-for-pixel identical to the pre-animation layout.
                Graphics::CardDealTween tween;
                tween.start = sf::Vector2f(Constants::SHOE_X, Constants::SHOE_Y);
                tween.end = sf::Vector2f(cardX, cardY);
                tween.duration = dealSlideSeconds(game);
                tween.elapsed = std::max(0.f, dealClock_ - playerRevealAtFor(game, (int)playerIndex, (int)handIndex, (int)i, dealClock_));

                // Only rotate the third card (double down card) 90 degrees
                if (hand.isDoubledDown() && i == 2)
                {
                    auto sprite = Graphics::makeCardSprite(hand.getCard(i), game.cardTexture);
                    sprite.setPosition(tween.position());
                    sprite.setOrigin(sf::Vector2f(Constants::CARD_WIDTH / 2.f, Constants::CARD_HEIGHT / 2.f));
                    sprite.move(sf::Vector2f(Constants::CARD_WIDTH / 2.f, Constants::CARD_HEIGHT / 2.f));
                    sprite.rotate(sf::degrees(90.f));
                    game.window.draw(sprite);
                }
                else
                {
                    auto sprite = Graphics::makeCardSprite(hand.getCard(i), game.cardTexture);
                    sprite.setPosition(tween.position());
                    game.window.draw(sprite);
                }
            }

            // Draw the hand's total above it, once the hand has finished.
            if ((game.roundState == RoundState::DealerTurn ||
                 game.roundState == RoundState::Cleanup) &&
                hand.size() > 0)
            {
                const std::size_t n = hand.size();
                float fanRight = cardFanWidth(static_cast<int>(n));                                     // right edge of the card row
                float cx = fanLeftX + fanRight / 2.f;                                                     // center horizontally over this hand's rebalanced cards
                float cy = handY - static_cast<float>(n - 1) * kCardFanStep - 16.f;                       // sit above the topmost rising card
                drawTotal(game, hand.getValue(), cx, cy, false);
            }

            // Draw BUSTED label on top of busted hands
            if (hand.isBust())
            {
                sf::Text bustedText(FontManager::get(), "BUSTED", 18.f);
                bustedText.setFillColor(sf::Color(255, 0, 0));
                bustedText.setStyle(sf::Text::Bold);
                bustedText.setPosition(sf::Vector2f(fanLeftX, handY + 5.f));
                game.window.draw(bustedText);
            }

            // Draw BLACKJACK! callout centered over a blackjack hand (green).
            if (hand.isBlackjack() && hand.size() > 0)
            {
                int pn = static_cast<int>(hand.size());
                float fanRight = cardFanWidth(pn);                                                        // right edge of the rebalanced card row
                float pcx = fanLeftX + fanRight / 2.f;                                               // center horizontally over the rebalanced card row
                float pcy = handY - static_cast<float>(pn - 1) * (kCardFanStep / 2.f) + Constants::CARD_HEIGHT / 2.f; // vertical center of the rising cards
                drawStatusLabel(game, "BLACKJACK!", pcx, pcy, sf::Color(0, 180, 0));
            }

            // Draw white flag for surrendered hands
            if (hand.isSurrendered())
            {
                sf::RectangleShape pole(sf::Vector2f(3.f, 30.f));
                pole.setFillColor(sf::Color(128, 128, 128));
                pole.setPosition(sf::Vector2f(fanLeftX + 10, handY - 40));

                sf::RectangleShape flag(sf::Vector2f(20.f, 12.f));
                flag.setFillColor(sf::Color::White);
                flag.setOutlineColor(sf::Color::Black);
                flag.setOutlineThickness(1.f);
                flag.setPosition(sf::Vector2f(fanLeftX + 13, handY - 40));

                game.window.draw(pole);
                game.window.draw(flag);
            }
        }
    }
}

void GameRenderer::drawChips(Game& game, const std::vector<PlayerHandLayout>& lanes)
{
    struct Chip
    {
        int value;
        sf::Color color;
    };

    const std::vector<Chip> denominations =
        {
            {50000, sf::Color(128, 0, 128)},
            {10000, sf::Color::Black},
            {2500, sf::Color(0, 180, 0)},
            {500, sf::Color::Red},
            {250, sf::Color(255, 105, 180)},
            {100, sf::Color::White}};

    for (size_t playerIndex = 0; playerIndex < game.players.size(); playerIndex++)
    {
        auto& p = game.players[playerIndex];
        sf::Vector2f pos = getPlayerPosition(game, playerIndex, game.players.size());
        float xOffset = pos.x;
        float yOffset = pos.y;

        int handIndex = 0;
        for (Hand& hand : p.hands)
        {
            int totalBet = hand.getBet();
            int stackBet = hand.isDoubledDown() ? totalBet / 2 : totalBet;

            if (totalBet <= 0)
            {
                handIndex++;
                continue;
            }

            float chipX = lanes[playerIndex].leftX[handIndex] + Constants::CHIP_BET_X_OFFSET; // sit centered in the felt betting ring, ahead of each hand's first card
            float chipY = Constants::PLAYER_Y + yOffset + lanes[playerIndex].offsetY[handIndex] + Constants::CARD_HEIGHT + 45.f;

            int remaining = stackBet * 100;
            std::vector<Chip> stack;

            for (const auto& chip : denominations)
            {
                while (remaining >= chip.value)
                {
                    stack.push_back(chip);
                    remaining -= chip.value;
                }
            }

            for (std::size_t i = 0; i < stack.size(); i++)
            {
                sf::CircleShape chipShape(Constants::CHIP_RADIUS);
                chipShape.setFillColor(stack[i].color);
                chipShape.setOutlineColor(sf::Color::White);
                chipShape.setOutlineThickness(1.f);
                chipShape.setOrigin(sf::Vector2f(Constants::CHIP_RADIUS, Constants::CHIP_RADIUS));
                chipShape.setPosition(sf::Vector2f(chipX, chipY - i * 3.f));
                game.window.draw(chipShape);
            }

            // Use black text when the top chip is white for contrast
            sf::Color textColor = sf::Color::White;
            if (!stack.empty() && stack.back().color == sf::Color::White)
            {
                textColor = sf::Color::Black;
            }
            sf::Text text(FontManager::get(), "$" + std::to_string(totalBet), 16.f);
            text.setFillColor(textColor);
            sf::FloatRect bounds = text.getLocalBounds();
            text.setOrigin(sf::Vector2f(bounds.size.x / 2.f, bounds.size.y / 2.f));
            text.setPosition(sf::Vector2f(chipX, chipY - stack.size() * 3.f));
            game.window.draw(text);

            if (hand.isDoubledDown())
            {
                float secondX = chipX + 35.f;
                for (std::size_t i = 0; i < stack.size(); i++)
                {
                    sf::CircleShape chipShape(Constants::CHIP_RADIUS);
                    chipShape.setFillColor(stack[i].color);
                    chipShape.setOutlineColor(sf::Color::White);
                    chipShape.setOutlineThickness(1.f);
                    chipShape.setOrigin(sf::Vector2f(Constants::CHIP_RADIUS, Constants::CHIP_RADIUS));
                    chipShape.setPosition(sf::Vector2f(secondX, chipY - i * 3.f));
                    game.window.draw(chipShape);
                }
            }
            handIndex++;
        }
    }
}

void GameRenderer::drawDeck(Game& game)
{
    // Only show the top few cards of the shoe as a stacked face-down edge, positioned at the shoe. Drawing all 52+
    // cards would sprawl across the screen; a short stack reads clearly as a deck while still being "near the dealer".
    if (game.deck.size() == 0)
        return;

    const int show = std::min<int>(static_cast<int>(game.deck.size()), 6);
    for (int i = 0; i < show; ++i)
    {
        auto back = Graphics::makeCardBackSprite(game.cardTexture);
        back.setPosition(sf::Vector2f(Constants::SHOE_X + static_cast<float>(i) * 3.f,
                                      Constants::SHOE_Y + static_cast<float>(i) * 3.f));
        game.window.draw(back);
    }
}

void GameRenderer::drawInsurance(Game& game)
{
    auto& p = game.players[game.activePlayerIndex];
    sf::Text text(FontManager::get(),
                  "Dealer shows an Ace\n\n"
                  "Insurance Bet: $" +
                      std::to_string(p.hands[p.currentHand].getInsuranceBet()) +
                      "\n\n"
                      "Up/Down : Change\n"
                      "Enter : Confirm\n"
                      "Esc : Decline",
                  12.f);
    text.setFillColor(sf::Color::White);
    text.setPosition(sf::Vector2f(400.f, 500.f));
    game.window.draw(text);
}

static std::string sideBetKindName(SideBetKind kind)
{
    switch (kind)
    {
    case SideBetKind::PerfectPairs:
        return "Perfect Pairs";
    case SideBetKind::TwentyOneThree:
        return "21+3";
    default:
        return "None";
    }
}

// presentation-only reveal-timing helpers. They own NO game state -- only animation
// clocks keyed by a stable card slot, advanced one frame at a time from game.deltaTime and cleared on round reset. All
// three are pure presentation; the logic/tick path never calls them

void GameRenderer::advanceRevealClock(Game& game)
{
    // Total cards can only grow within a round; any drop means the previous reveal state is stale (a new round begins
    // with empty hands), so clear it and reset flip state before starting a fresh sweep.
    int total = 0;
    for (auto& p : game.players)
        for (const Hand& hh : p.hands)
            total += static_cast<int>(hh.size());
    total += static_cast<int>(game.dealer.size());

    if (total < prevTotalCards_)
    {
        playerRevealAt_.clear();
        dealerRevealAt_.clear();
        dealerFlipStarted_ = false;
        dealerFlipStart_ = -1.f;
        // Re-baseline on the current (low) count instead of retaining the previous round's peak. If we kept the old
        // maximum here, every later round whose card count stayed below that retained peak would keep tripping this
        // test and re-clear the freshly-assigned reveals EVERY frame -- which froze each card's progress near 0
        // never finished sliding into its slot (the "cards get stuck / wrong spot after round 1" bug). A single drop
        // still clears exactly once per round boundary; subsequent frames in that round only clear on a real new one.
        prevTotalCards_ = total;
    }
    else
    {
        // Never let the running count go backwards mid-round
        prevTotalCards_ = std::max(prevTotalCards_, total);
    }

    // Advance the shared animation clock by this frame, in seconds (game.deltaTime), matching the rest of the timing
    // system. Rendering-only: the logic/tick path is untouched.
    dealClock_ += game.deltaTime;
}

float GameRenderer::playerRevealAtFor(Game& game, int p, int h, int i, float now)
{
    auto key = std::make_tuple(p, h, i);
    auto it = playerRevealAt_.find(key);
    if (it != playerRevealAt_.end())
        return it->second; // already animating / arrived: keep the original start so progress continues smoothly

    // Flattened deal-order index -- all earlier seats' and hands' cards come first, then this hand's earlier cards.
    // Captured once at first sight, so a later split in an earlier hand shifts nothing visually (progress only grows).
    int ordinal = 0;
    for (int q = 0; q < p; ++q)
        for (const Hand& hh : game.players[q].hands)
            ordinal += static_cast<int>(hh.size());
    for (std::size_t k = 0; k < static_cast<std::size_t>(h); ++k)
        ordinal += static_cast<int>(game.players[p].hands[k].size());
    ordinal += i;

    // Reveal time INCREASES with deal order
    // crucially, every card starts at progress ~0 on its first sighting being past DEAL_SLIDE_SECONDS.
    // high-ordinal slots (later seats / NPCs / dealer) that exceed their slide duration
    // pop into place without animation — later deals reveal after earlier ones.
    float revealAt = now + static_cast<float>(ordinal) * dealStaggerSeconds(game);
    playerRevealAt_[key] = revealAt;
    return revealAt;
}

float GameRenderer::dealerRevealAtFor(Game& game, int i, float now)
{
    auto it = dealerRevealAt_.find(i);
    if (it != dealerRevealAt_.end())
        return it->second;

    int totalPlayerCards = 0;
    for (auto& p : game.players)
        for (const Hand& hh : p.hands)
            totalPlayerCards += static_cast<int>(hh.size());
    // Dealer cards reveal after the player's
    // ordinal maps to a later reveal time
    float revealAt = now + static_cast<float>(totalPlayerCards + i) * dealStaggerSeconds(game);
    dealerRevealAt_[i] = revealAt;
    return revealAt;
}

// effective durations for the selected game speed. Each base Feature-8
// constant is scaled by GameTiming::dealDurationScale(game.gameSpeed)
// Hyper/Gamer collapse to 0 (Graphics::CardDealTween::progress() then returns exactly 1 -> no visible animation). Presentation-only.
float GameRenderer::dealSlideSeconds(Game& game) const { return Constants::DEAL_SLIDE_SECONDS * GameTiming::dealDurationScale(game.gameSpeed); }
float GameRenderer::dealStaggerSeconds(Game& game) const { return Constants::DEAL_STAGGER_SECONDS * GameTiming::dealDurationScale(game.gameSpeed); }
float GameRenderer::holeFlipSeconds(Game& game) const { return Constants::DEALER_HOLE_FLIP_SECONDS * GameTiming::dealDurationScale(game.gameSpeed); }

// Felt table + HUD + betting/side-bet/summary/achievement readouts shared by Playing and Tournament, so both modes render the
// exact same table without duplicating the call sequence in their dispatch entries. Pure presentation; reads live game state.
void GameRenderer::drawPlaySession(Game& g)
{
    drawGameTable(g);
    if (g.roundState == RoundState::OfferInsurance)
        drawInsurance(g);

    g.updateHUDState();
    g.hud.update(g.hudState);
    g.hud.draw(g.window);
    drawSideBet(g);
    drawSoundStatus(g);
    drawSummaryOverlay(g);
    // brief popup for the most recently unlocked achievement (set by Game at settlement). No-op when none.
    drawPendingAchievement(g);

    // betting-phase control hints, drawn just above the main controls strip in the central play band so they sit clear of the
    // left-panel stats charts. The general main-bet controls are shown throughout PlaceBets; the side-bet line is shown only when
    // the human seat can actually place bets interactively (Game::canPlaceBets).
    if (g.roundState == RoundState::PlaceBets)
    {
        constexpr float controlsY = static_cast<float>(Constants::WINDOW_HEIGHT) - Constants::Hud::BOTTOM_HEIGHT - 24.f; // row of the main controls strip
        const float hintX = Constants::HANDS_LEFT_MARGIN;                                                              // just inside the play band, past the left-panel charts

        sf::Text hint(FontManager::get(), g.bettingControlsHint(), 13.f);
        hint.setFillColor(sf::Color(180, 180, 180));
        hint.setPosition(sf::Vector2f(hintX, controlsY - 30.f));
        g.window.draw(hint);

        if (g.canPlaceBets())
        {
            sf::Text sideHint(FontManager::get(), g.sideBetControlsHint(), 13.f);
            sideHint.setFillColor(sf::Color(255, 215, 0));
            sideHint.setPosition(sf::Vector2f(hintX, controlsY - 14.f));
            g.window.draw(sideHint);

            // Show the active side bet's paytable so a player can read the odds before confirming (U9). Single source of truth:
            // SideBetEvaluator::paytableText(); rendered only when a non-None kind has been selected.
            std::string paytable = SideBetEvaluator::paytableText(g.activeSideBetKind());
            if (!paytable.empty())
            {
                sf::Text pay(FontManager::get(), paytable, 12.f);
                pay.setFillColor(sf::Color(230, 230, 230));
                pay.setPosition(sf::Vector2f(hintX, controlsY - 46.f));
                g.window.draw(pay);
            }
        }
    }
}

// Live tournament banner during play: a top-centred "Tournament -- Stage X of N" with this stage's minimum bet, so the marathon's
// progress and escalating pressure are always visible on top of the ordinary felt table. Pure presentation; no-op unless a live,
// incomplete tournament is running.
void GameRenderer::drawTournamentBanner(Game& g)
{
    if (!g.tournamentActive_ || !g.tournament || g.tournament->isComplete())
        return;

    // The renderer's single coordinate basis: world units, never window pixels.
    const float cx = worldSizeOf(g).x / 2.0f;
    auto center = [&](const std::string& label, int size, sf::Color color, float y)
    {
        sf::Text t(FontManager::get(), label, static_cast<unsigned int>(size));
        t.setFillColor(color);
        sf::FloatRect b = t.getLocalBounds();
        t.setOrigin(sf::Vector2f(b.size.x / 2.0f, b.size.y / 2.0f));
        t.setPosition(sf::Vector2f(cx, y));
        g.window.draw(t);
    };

    // The drawn strings come from Game's pure accessor -- the same source the tests
    // and the --print-layout dump read -- and every y comes from the shared slot
    // table in LayoutDump.hpp, so the screen, the dump and the tests cannot drift.
    const std::vector<std::string> lines = g.tournamentScreenLines();
    const float worldH = worldSizeOf(g).y;
    // D5c: a fourth slot -- the speed-refusal line, drawn at the named `noautoplay` row of
    // the shared LayoutDump.hpp table (world units, never window pixels). tournamentScreenLines
    // only ever yields a 4th line when a speed was refused, so an ordinary tournament run draws
    // exactly the three lines it always did.
    const int sizes[] = {22, 16, 14, 14};
    const sf::Color colors[] = {sf::Color(255, 215, 0), sf::Color(220, 220, 220), sf::Color(200, 200, 200), sf::Color(235, 90, 90)};
    const char* keys[] = {"banner", "stage", "nextstage", "noautoplay"};
    for (std::size_t i = 0; i < lines.size() && i < 4; ++i)
        center(lines[i], sizes[i], colors[i], layoutdump::tournamentSlotYAt(keys[i], worldH));

    // D5b: the run's own tempo, drawn from the authored Spec -- the label, the value
    // string and the y are the table's (valuecontrol::slotYAt, the rect's centre), so
    // the screen, the click's rect and --print-layout index the SAME control. No
    // hand-rolled rect, no new layoutdump key, no new banner line. This function
    // early-returns outside a live tournament, so the control is drawn nowhere else.
    if (const valuecontrol::Spec* tempo = g.tournamentTempoSpec())
    {
        const int index = g.tournamentTempoForTest();
        if (index >= 0)
            center(tempo->label + " " + valuecontrol::valueString(*tempo, static_cast<double>(index)),
                   static_cast<int>(tempo->fontPx), sf::Color(255, 215, 0),
                   valuecontrol::slotYAt(tempo->name, worldH));
    }
}

// Daily Challenge banner. While the shoe runs: the date, the streak, and the fixed chips the run is
// scored on. Once complete: the booked net, the streak, and how to leave. Pure presentation -- it
// reads Game's Daily accessors and draws nothing that affects play.
void GameRenderer::drawDailyBanner(Game& g)
{
    if (!g.dailyActive())
        return;

    const float cx = g.window.getSize().x / 2.0f;
    auto center = [&](const std::string& label, int size, sf::Color color, float y)
    {
        sf::Text t(FontManager::get(), label, static_cast<unsigned int>(size));
        t.setFillColor(color);
        sf::FloatRect b = t.getLocalBounds();
        t.setOrigin(sf::Vector2f(b.size.x / 2.0f, b.size.y / 2.0f));
        t.setPosition(sf::Vector2f(cx, y));
        g.window.draw(t);
    };

    const int streak = g.players.empty() ? 0 : g.players[0].dailyStreak();
    const std::string title = g.dailyPractice() ? "DAILY CHALLENGE (PRACTICE)" : "DAILY CHALLENGE";

    if (!g.dailyComplete())
    {
        center(title, 22, sf::Color(255, 215, 0), 34.f);
        center(g.dailyDateKey() + "   |   Streak: " + std::to_string(streak) + "   |   Start: " +
                   std::to_string(Daily::kStartingBankroll) + " chips",
               16, sf::Color(220, 220, 220), 54.f);
        return;
    }

    // Shoe finished and booked: show the score, then stop. One shoe per day.
    center(title + " COMPLETE", 22, sf::Color(255, 215, 0), 34.f);
    const std::string net = (g.dailyNet() >= 0 ? "+" : "") + std::to_string(g.dailyNet());
    center(g.dailyDateKey() + "   |   Net: " + net + "   |   Streak: " + std::to_string(streak),
           16, sf::Color(220, 220, 220), 54.f);
    center("Press R for the main menu", 14, sf::Color(170, 170, 170), 74.f);
}

// End-of-tournament ranked leaderboard + winner, drawn once the final stage has run out. Seats are listed richest-first by bankroll
// (the tournament's real scoring) with the winner highlighted; Escape returns to the menu. Pure presentation.
void GameRenderer::drawTournamentLeaderboard(Game& g)
{
    if (!g.tournamentActive_ || !g.tournament || !g.tournament->isComplete())
        return;

    const float cx = g.window.getSize().x / 2.0f;
    auto center = [&](const std::string& label, int size, sf::Color color, float y)
    {
        sf::Text t(FontManager::get(), label, static_cast<unsigned int>(size));
        t.setFillColor(color);
        sf::FloatRect b = t.getLocalBounds();
        t.setOrigin(sf::Vector2f(b.size.x / 2.0f, b.size.y / 2.0f));
        t.setPosition(sf::Vector2f(cx, y));
        g.window.draw(t);
    };

    std::vector<std::string> names;
    std::vector<int> chips;
    for (const auto& p : g.players)
    {
        names.push_back(p.getName());
        chips.push_back(p.getBankroll());
    }
    const auto order = g.tournament->rankOrder(names, chips);

    // The title sits at the shared slot table's y -- the same one the --print-layout
    // dump emits under `leaderboard`, in world units.
    center("TOURNAMENT COMPLETE", 34, sf::Color(255, 215, 0),
           layoutdump::tournamentSlotYAt("leaderboard", worldSizeOf(g).y));

    float y = 120.f;
    for (std::size_t rank = 0; rank < order.size(); ++rank)
    {
        const std::size_t seat = order[rank];
        center("#" + std::to_string(rank + 1) + "  " + names[seat] + ": " + std::to_string(chips[seat]),
               22, rank == 0 ? sf::Color(120, 255, 160) : sf::Color(230, 230, 230), y);
        y += 30.f;
    }

    center("Winner: " + names[order.front()] + " (" + std::to_string(chips[order.front()]) + " chips)",
           26, sf::Color(255, 215, 0), y + 10.f);
    center("Press Escape to return to the menu", 14, sf::Color(150, 150, 150), y + 38.f);
}
// show the human seat's current round side bet in its betting area while it is active, plus the
// resolved outcome once the round settles (DealerTurn/Cleanup). Reads hudState
// the live hand. Only drawn when a side bet was actually placed this round.
void GameRenderer::drawSideBet(Game& game)
{
    if (!game.hudState.hasSideBet || game.players.empty())
        return;

    const auto pos = getPlayerPosition(game, 0, game.players.size());
    float x = Constants::PLAYER_X + pos.x + Constants::CARD_WIDTH / 2.f - 45.f;
    // The seat name + bankroll is drawn at PLAYER_Y + yOffset + 160; the side-bet label shared that exact row
    // (CARD_HEIGHT + 96 == 160) so its text ran straight into the name. Sit it a clear row beneath the name, past the
    // chip stack and the "YOUR TURN" turn-label (+180), so neither overlaps.
    float y = Constants::PLAYER_Y + pos.y + Constants::CARD_HEIGHT + 150.f;

    std::string label = "Side Bet: " + sideBetKindName(game.hudState.sideBetKind) + " $" + std::to_string(game.hudState.sideBetWager);
    if (game.roundState == RoundState::DealerTurn || game.roundState == RoundState::Cleanup)
    {
        label += sidebet::resultLabel(game.hudState.sideBetWager, game.hudState.sideBetPayout);
    }

    sf::Text text(FontManager::get(), label, 12.f);
    text.setFillColor(sf::Color(255, 215, 0));
    text.setPosition(sf::Vector2f(x, y));
    game.window.draw(text);
}

void GameRenderer::drawSummaryOverlay(Game& game)
{
    if (game.hudState.playerSummaries.empty() || game.hudState.summaryTimer <= 0.0f)
        return;

    // Presentation-only pacing: ramp opacity across a ~6s window
    // The display duration itself is decided in GameTiming (game logic); this is purely how it renders.
    constexpr float summaryFadeFactorPerSecond = 255.0f / 6.0f; // == 42.5, full opacity over ~6s of remaining time
    float alpha = static_cast<float>(std::min(255.0f, game.hudState.summaryTimer * summaryFadeFactorPerSecond));
    sf::Color textColor(255, 255, 255, static_cast<unsigned char>(alpha));

    // B9 -- one summary string per seat, but this loop indexes BOTH playerSummaries[i] and game.players[i], and feeds i
    // into getPlayerPosition which slots it against players.size(). Iterating past the smaller of the two vectors reads
    // out of bounds on both; when they diverge (e.g. a seat cleared under a stale summary list) that was a real crash.
    // summaryOverlayRowCount() is the one shared definition of "min of the two"; when they agree it changes nothing.
    const size_t rows = summaryOverlayRowCount(game.hudState.playerSummaries.size(), game.players.size());
    for (size_t i = 0; i < rows; i++)
    {
        sf::Vector2f pos = getPlayerPosition(game, i, game.players.size());
        // A hand's fan grows 16px per extra split beyond the first. summaryRowFanWidth() guards the subtraction so an
        // empty/divergent seat (zero hands) cannot underflow size_t into a huge width; lone or missing hand -> zero.
        const float handWidth = Constants::CARD_WIDTH + summaryRowFanWidth(game.players[i].hands.size());
        float summaryX = Constants::PLAYER_X + pos.x + handWidth / 2.f - 50.f;
        float summaryY = Constants::PLAYER_Y + pos.y + Constants::CARD_HEIGHT + 120.f;

        sf::Text text(FontManager::get(), game.hudState.playerSummaries[i], 14.f);
        text.setFillColor(textColor);
        text.setPosition(sf::Vector2f(summaryX, summaryY));
        game.window.draw(text);
    }
}

void GameRenderer::drawMenuItem(Game& game, const std::string& label, bool selected, float y, bool hovered)
{
    // U1: hover and keyboard selection used to render identically (`if (hovered || selected)` -> both gold,
    // hover only added Bold), so two rows looked selected at once and it was genuinely ambiguous what a click
    // would do. Gold is now RESERVED for the keyboard-selected row; a merely-hovered row gets a background pill
    // plus a leading ">" marker in its own colour, so the row under the cursor and the row Enter will activate
    // are always visually distinct.
    const MenuRowVisual visual = menuRowVisualFor(hovered, selected);

    sf::Text text(FontManager::get(), label, 24);
    sf::FloatRect bounds = text.getLocalBounds();

    const float worldCx = worldSizeOf(game).x / 2.0f;

    if (visual == MenuRowVisual::Hovered)
    {
        // Pill sized from the label's own bounds so it hugs any string length.
        const sf::Rect<float> pill = menuRowPill(worldCx, y, bounds.size.x, bounds.size.y);
        sf::RectangleShape backing(sf::Vector2f(pill.size.x, pill.size.y));
        backing.setPosition(sf::Vector2f(pill.position.x, pill.position.y));
        backing.setFillColor(sf::Color(255, 255, 255, 26));
        backing.setOutlineColor(sf::Color(255, 255, 255, 90));
        backing.setOutlineThickness(1.f);
        game.window.draw(backing);

        // Chevron just left of the label.
        sf::Text marker(FontManager::get(), menuHoverMarker(), 24);
        marker.setFillColor(sf::Color(255, 255, 255, 200));
        sf::FloatRect mb = marker.getLocalBounds();
        marker.setOrigin(sf::Vector2f(mb.size.x, mb.size.y / 2.0f));
        marker.setPosition(sf::Vector2f(worldCx - bounds.size.x / 2.0f - 10.f, y));
        game.window.draw(marker);
    }

    // Gold = selected. A hovered row stays near-white (bold, so it still reads as "under the cursor"), which is
    // what makes the two states distinguishable at a glance.
    text.setFillColor(visual == MenuRowVisual::Selected ? sf::Color(255, 215, 0) : sf::Color(200, 200, 200));
    if (visual == MenuRowVisual::Hovered)
        text.setStyle(sf::Text::Bold);

    text.setOrigin(sf::Vector2f(bounds.size.x / 2.0f, bounds.size.y / 2.0f));
    text.setPosition(sf::Vector2f(worldCx, y));
    game.window.draw(text);
}


// ---- U11: one coordinate basis -------------------------------------------------
// Game::gameView is a FIXED world rect (1600x900) whose viewport is letterboxed into the OS window by
// resizeView(). Window pixels and world units therefore coincide only at exactly 1600x900. The three hit-tests
// used to disagree about which one they were reading -- getHoveredMenuItemIndex compared mapPixelToCoords output
// against absolute-pixel item.y, getHoveredGameRulesRowIndex compared mapPixelToCoords against h*0.30, and
// getHoveredPauseMenuItemIndex used RAW sf::Mouse::getPosition (window pixels) against a world-space pauseRowY.
// All three now convert the cursor to world units once (see worldSizeOf, top of file) and delegate to a *RowAt()
// helper that computes the row centres with exactly the same function the draw code uses.

float GameRenderer::mainMenuRowYForTest(int index, const sf::Vector2f& worldSize) const
{
    return mainMenuRowYAt(index, worldSize.y);
}

float GameRenderer::pauseMenuRowYForTest(int index, const sf::Vector2f& worldSize) const
{
    if (index < 0 || index >= static_cast<int>(pauseMenuItems().size()))
        return -1.f;
    // The yFrac table is the authored source of the row positions; the panel rect is derived from the same
    // fractions (pausePanelLayout), so drawing, hit-testing and the panel cannot disagree.
    return worldSize.y * pauseMenuItems()[static_cast<std::size_t>(index)].yFrac;
}

float GameRenderer::gameRulesRowYForTest(int index, const sf::Vector2f& worldSize) const
{
    const int n = static_cast<int>(gameRuleRows().size());
    if (index < 0 || index >= n)
        return -1.f;
    const ListLayout L = gameRulesLayout(worldSize.x, worldSize.y, n);
    return L.startRowY + static_cast<float>(index) * L.rowHeight;
}

// C2c -- the ONE left x every rules row is drawn at: the block's left edge, derived from the widest row
// (see PresentationLayout's width table), never from a per-row measurement and never a fixed offset.
float GameRenderer::gameRulesRowLeftXForTest(int index, const sf::Vector2f& worldSize) const
{
    const int n = static_cast<int>(gameRuleRows().size());
    if (index < 0 || index >= n)
        return -1.f;
    const ListLayout L = gameRulesLayout(worldSize.x, worldSize.y, n);
    return L.leftX;
}

int GameRenderer::hoveredMainRowAt(const sf::Vector2f& worldCursor, const sf::Vector2f& worldSize) const
{
    const int n = static_cast<int>(mainMenuItems().size());
    std::vector<RowBand> bands;
    bands.reserve(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
        bands.push_back(RowBand{mainMenuRowYAt(i, worldSize.y), 30.f, 250.f});

    return hitTestRowBand(worldCursor, worldSize.x / 2.f, bands);
}

int GameRenderer::hoveredPauseRowAt(const sf::Vector2f& worldCursor, const sf::Vector2f& worldSize) const
{
    const int n = static_cast<int>(pauseMenuItems().size());
    const PausePanelLayout L = pausePanelLayout(worldSize.x, worldSize.y, n);
    std::vector<RowBand> bands;
    bands.reserve(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
        bands.push_back(RowBand{pauseMenuRowYForTest(i, worldSize), L.rowHalfHeight, 190.f});

    return hitTestRowBand(worldCursor, worldSize.x / 2.f, bands);
}

int GameRenderer::hoveredRulesRowAt(const sf::Vector2f& worldCursor, const sf::Vector2f& worldSize) const
{
    const int n = static_cast<int>(gameRuleRows().size());
    const ListLayout L = gameRulesLayout(worldSize.x, worldSize.y, n);
    std::vector<RowBand> bands;
    bands.reserve(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
        // C2c: the band is the BLOCK, not a literal 420 around the world centre -- the rows moved left, so
        // their hover target must move with them. Half the row spacing keeps adjacent rows unambiguous.
        bands.push_back(RowBand{L.startRowY + static_cast<float>(i) * L.rowHeight, L.rowHeight / 2.f, 0.5f * L.blockWidth});

    return hitTestRowBand(worldCursor, L.leftX + 0.5f * L.blockWidth, bands);
}


PresentationLayout::ListLayout GameRenderer::achievementListLayoutForTest(int rowCount, const sf::Vector2f& worldSize)
{
    return achievementListLayout(worldSize.x, worldSize.y, rowCount);
}

PresentationLayout::ListLayout GameRenderer::gameRulesLayoutForTest(int rowCount, const sf::Vector2f& worldSize)
{
    return gameRulesLayout(worldSize.x, worldSize.y, rowCount);
}

PresentationLayout::PausePanelLayout GameRenderer::pausePanelLayoutForTest(const sf::Vector2f& worldSize)
{
    return pausePanelLayout(worldSize.x, worldSize.y, static_cast<int>(pauseMenuItems().size()));
}

PresentationLayout::MenuRowVisual GameRenderer::menuRowVisualForTest(bool hovered, bool selected)
{
    return menuRowVisualFor(hovered, selected);
}

float GameRenderer::cardFanStepForTest()
{
    return kCardFanStep;
}

float GameRenderer::cardFanWidthForTest(int cardCount)
{
    return cardFanWidth(cardCount);
}

// Menu-item index under the cursor, or -1. The cursor is converted to WORLD units here -- the single place the
// window->world conversion happens for menu hover -- so the drawn row and its hover target can never separate.
int GameRenderer::getHoveredMenuItemIndex(Game& game) const
{
    const sf::Vector2f world = worldSizeOf(game);
    const sf::Vector2f cursor = game.window.mapPixelToCoords(sf::Mouse::getPosition(game.window));
    return hoveredMainRowAt(cursor, world);
}

// Rules-row index under the cursor, or -1. Rows sit at gameRulesLayout()'s startRowY + i*rowHeight (see
// drawGameRules), so this matches the drawn rows exactly -- one source of truth for hover->selection that
// processMenuEvents()/processRulesEvents() both consume, keeping pointing-at-a-rule consistent across menus.
int GameRenderer::getHoveredGameRulesRowIndex(Game& game) const
{
    const sf::Vector2f world = worldSizeOf(game);
    const sf::Vector2f cursor = game.window.mapPixelToCoords(sf::Mouse::getPosition(game.window));
    return hoveredRulesRowAt(cursor, world);
}

// Vertical centre of pause-menu row `index` at the current WORLD height. Uses the same formula as drawPauseMenu,
// the panel rect and the hit-test -- one source of truth for where those rows sit.
float GameRenderer::pauseRowY(Game& game, int index) const
{
    return pauseMenuRowYForTest(index, worldSizeOf(game));
}

// Index of the pause-menu row currently under the mouse cursor, or -1 if none. Nearest-centre within each row's
// half-height, horizontally centred on the world centre, so hover highlighting (drawPauseMenu) and click
// selection (processPauseEvents) agree at every window size.
int GameRenderer::getHoveredPauseMenuItemIndex(Game& game) const
{
    const sf::Vector2f world = worldSizeOf(game);
    const sf::Vector2f cursor = game.window.mapPixelToCoords(sf::Mouse::getPosition(game.window));
    return hoveredPauseRowAt(cursor, world);
}


void GameRenderer::drawNameEntry(Game& game)
{
    // U7 name-entry screen: clear the window, then render the prompt, the in-progress name (with a trailing cursor underscore),
    // and a hint line showing Enter/Esc plus how many characters remain before MAX_PLAYER_NAME_LENGTH. Reads game.nameEntryText()
    // so it always reflects what InputHandler has edited this frame.
    game.window.clear(sf::Color(20, 20, 30));
    const float cx = static_cast<float>(game.window.getSize().x) / 2.0f;

    sf::Text prompt(FontManager::get(), "Enter your name", 36);
    prompt.setFillColor(sf::Color(255, 215, 0));
    sf::FloatRect pb = prompt.getLocalBounds();
    prompt.setOrigin(sf::Vector2f(pb.size.x / 2.0f, 0));
    prompt.setPosition(sf::Vector2f(cx, 180.0f));
    game.window.draw(prompt);

    const std::string current = game.nameEntryText();
    sf::Text nameFont(FontManager::get(), current.empty() ? "_" : current + "_", 30);
    nameFont.setFillColor(sf::Color(240, 240, 240));
    nameFont.setPosition(sf::Vector2f(cx, 260.0f));
    game.window.draw(nameFont);

    const unsigned remaining = Constants::MAX_PLAYER_NAME_LENGTH - static_cast<unsigned>(current.size());
    // ASCII-only: sf::String decodes std::string as ANSI, so the previous U+2022 bullets arrived as mojibake.
    sf::Text hint(FontManager::get(), nameEntryHintText(remaining), 20);
    hint.setFillColor(sf::Color(180, 180, 180));
    sf::FloatRect hb = hint.getLocalBounds();
    hint.setOrigin(sf::Vector2f(hb.size.x / 2.0f, 0));
    hint.setPosition(sf::Vector2f(cx, 340.0f));
    game.window.draw(hint);
}

// Greedy word wrap in ASCII, for the rejection reason on the shoe-code screen. The reason strings come
// from ShoeImport/ShoeCode and are plain ASCII (the font rule: sf::String decodes std::string as
// ANSI, so non-ASCII arrives as mojibake); a fixed character budget keeps them inside the window at
// any size, because the entry screen is drawn in window pixels like drawNameEntry above.
static std::vector<std::string> wrap_status_lines(const std::string& text, std::size_t width)
{
    std::vector<std::string> lines;
    std::string line;
    std::istringstream words(text);
    std::string word;
    while (words >> word)
    {
        if (!line.empty() && line.size() + 1 + word.size() > width)
        {
            lines.push_back(line);
            line.clear();
        }
        if (!line.empty())
            line += ' ';
        line += word;
    }
    if (!line.empty())
        lines.push_back(line);
    return lines;
}

void GameRenderer::drawShoeCodeEntry(Game& game)
{
    // The shoe-code entry screen (IDEAS.md #4 milestone 2b). Same shape as drawNameEntry: plain
    // backdrop, prompt, in-progress text with a cursor, hint line. The difference is the status area:
    // a refused code prints WHY in red and KEEPS the text, so the player can fix a mistyped character
    // instead of retyping the whole token. A decoder that repairs would need no such line -- it
    // refuses, so the reason is the interface.
    game.window.clear(sf::Color(20, 20, 30));
    const float cx = static_cast<float>(game.window.getSize().x) / 2.0f;

    sf::Text prompt(FontManager::get(), "Load a shoe code", 36);
    prompt.setFillColor(sf::Color(255, 215, 0));
    sf::FloatRect pb = prompt.getLocalBounds();
    prompt.setOrigin(sf::Vector2f(pb.size.x / 2.0f, 0));
    prompt.setPosition(sf::Vector2f(cx, 150.0f));
    game.window.draw(prompt);

    const std::string current = game.shoeCodeEntryText();
    sf::Text codeFont(FontManager::get(), current.empty() ? "_" : current + "_", 28);
    codeFont.setFillColor(sf::Color(240, 240, 240));
    sf::FloatRect cb = codeFont.getLocalBounds();
    codeFont.setOrigin(sf::Vector2f(cb.size.x / 2.0f, 0));
    codeFont.setPosition(sf::Vector2f(cx, 240.0f));
    game.window.draw(codeFont);

    const unsigned remaining = Constants::MAX_SHOE_CODE_INPUT - static_cast<unsigned>(current.size());
    sf::Text hint(FontManager::get(),
                  "Ctrl+V pastes   type to correct   Backspace edits   Enter loads   Esc cancels   " +
                      std::to_string(remaining) + " characters left",
                  18);
    hint.setFillColor(sf::Color(180, 180, 180));
    sf::FloatRect hb = hint.getLocalBounds();
    hint.setOrigin(sf::Vector2f(hb.size.x / 2.0f, 0));
    hint.setPosition(sf::Vector2f(cx, 310.0f));
    game.window.draw(hint);

    // C3a: the paste BUTTON. The label and the box come from shoeshare, so the click
    // site in InputHandler hits exactly what is drawn here -- and this screen keeps
    // its documented window-pixel basis (re-basing it is A3/U14 work, not this
    // round's), so the rect is derived from the window size, not from worldSizeOf.
    const sf::Vector2u view = game.window.getSize();
    const shoeshare::PasteRect button =
        shoeshare::pasteButtonRect(static_cast<float>(view.x), static_cast<float>(view.y));
    if (button.w > 0.0f && button.h > 0.0f)
    {
        sf::RectangleShape box(sf::Vector2f(button.w, button.h));
        box.setPosition(sf::Vector2f(button.x, button.y));
        box.setFillColor(sf::Color(40, 40, 55));
        box.setOutlineColor(sf::Color(180, 180, 180));
        box.setOutlineThickness(1.0f);
        game.window.draw(box);

        sf::Text label(FontManager::get(), shoeshare::kPasteButtonLabel, 18);
        label.setFillColor(sf::Color(220, 220, 160));
        sf::FloatRect lb = label.getLocalBounds();
        label.setOrigin(sf::Vector2f(lb.size.x / 2.0f, 0.0f));
        label.setPosition(sf::Vector2f(button.x + button.w / 2.0f, button.y + button.h * 0.15f));
        game.window.draw(label);
    }

    const std::string& status = game.shoeCodeEntryStatus();
    if (status.empty())
        return;
    float y = 380.0f;
    for (const std::string& line : wrap_status_lines(status, 52))
    {
        sf::Text statusText(FontManager::get(), line, 20);
        statusText.setFillColor(sf::Color(255, 120, 120));
        sf::FloatRect sb = statusText.getLocalBounds();
        statusText.setOrigin(sf::Vector2f(sb.size.x / 2.0f, 0));
        statusText.setPosition(sf::Vector2f(cx, y));
        game.window.draw(statusText);
        y += 28.0f;
    }
}

// The Daily summary / past-dailies rows under the cursor. Same shape as hoveredPauseRowAt: the
// renderer draws at dailySummaryRowYAt()/dailyHistoryRowYAt(), and the hit-test bands are built from
// the SAME functions, so a drawn row and its click target cannot separate at any window size.
int GameRenderer::hoveredDailySummaryRowAt(const sf::Vector2f& worldCursor, const sf::Vector2f& worldSize) const
{
    const int n = static_cast<int>(dailySummaryRows().size());
    std::vector<RowBand> bands;
    bands.reserve(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
        bands.push_back(RowBand{dailySummaryRowYAt(i, worldSize.y), 22.f, 250.f});

    return hitTestRowBand(worldCursor, worldSize.x / 2.f, bands);
}

int GameRenderer::hoveredDailyHistoryRowAt(const sf::Vector2f& worldCursor, const sf::Vector2f& worldSize,
                                            int visibleRows) const
{
    std::vector<RowBand> bands;
    bands.reserve(static_cast<std::size_t>(visibleRows > 0 ? visibleRows : 0));
    for (int i = 0; i < visibleRows; ++i)
        bands.push_back(RowBand{dailyHistoryRowYAt(i, worldSize.y), 22.f, 300.f});

    return hitTestRowBand(worldCursor, worldSize.x / 2.f, bands);
}

int GameRenderer::getHoveredDailySummaryIndex(Game& game) const
{
    const sf::Vector2f world = worldSizeOf(game);
    const sf::Vector2f cursor = game.window.mapPixelToCoords(sf::Mouse::getPosition(game.window));
    return hoveredDailySummaryRowAt(cursor, world);
}

int GameRenderer::getHoveredDailyHistoryIndex(Game& game) const
{
    const sf::Vector2f world = worldSizeOf(game);
    const sf::Vector2f cursor = game.window.mapPixelToCoords(sf::Mouse::getPosition(game.window));
    const int rows = static_cast<int>(game.dailyHistoryRows().size());
    const int visible = std::min(kDailyHistoryVisibleRows, rows - game.dailyHistoryScroll());
    return hoveredDailyHistoryRowAt(cursor, world, visible < 0 ? 0 : visible);
}

void GameRenderer::drawDailySummary(Game& game)
{
    // The run the player just finished. The numbers come from game.dailySummaryData(), which reads the
    // CAREER FILE -- the Daily seat is ephemeral, and B23 is the defect of a consumer reading a value
    // nothing syncs. The rows are the shared table, so drawing / hover / click / keyboard and the
    // layout dump all index the same three rows. Text is placed in WORLD units like drawMainMenu, so
    // the title, the numbers and the rows stay aligned at every window size.
    game.window.clear(sf::Color(20, 20, 30));
    const sf::Vector2f world = worldSizeOf(game);
    const float cx = world.x / 2.0f;
    auto center = [&](const std::string& label, unsigned int size, sf::Color color, float yWorld)
    {
        sf::Text t(FontManager::get(), label, size);
        t.setFillColor(color);
        sf::FloatRect b = t.getLocalBounds();
        t.setOrigin(sf::Vector2f(b.size.x / 2.0f, b.size.y / 2.0f));
        t.setPosition(sf::Vector2f(cx, yWorld));
        game.window.draw(t);
    };

    const Daily::SummaryData d = game.dailySummaryData();
    center(d.practice ? "DAILY CHALLENGE (PRACTICE)" : "DAILY CHALLENGE", 36, sf::Color(255, 215, 0),
           0.16f * world.y);

    const std::string net = (d.net >= 0 ? "+" : "") + std::to_string(d.net);
    const std::string best = (d.best >= 0 ? "+" : "") + std::to_string(d.best);
    center(d.dateKey.empty() ? "No daily challenge booked yet" : d.dateKey, 30, sf::Color(240, 240, 240),
           0.27f * world.y);
    center("Net   " + net + "        Streak   " + std::to_string(d.streak) + "        Best   " + best, 30,
           sf::Color(240, 240, 240), 0.35f * world.y);
    if (d.found)
        center(std::to_string(d.decks) + "-deck shoe, " + std::to_string(d.hands) + " hands" +
                   (d.isContinuation ? ", continued shoe" : "") + ", " + std::to_string(d.runsPlayed) +
                   (d.runsPlayed == 1 ? " daily" : " dailies") + " played",
               20, sf::Color(180, 180, 180), 0.43f * world.y);

    const int hovered = getHoveredDailySummaryIndex(game);
    for (int i = 0; i < static_cast<int>(dailySummaryRows().size()); ++i)
    {
        const DailySummaryItem& item = dailySummaryRows()[static_cast<std::size_t>(i)];
        drawMenuItem(game, item.label, game.dailySummarySelection() == i, dailySummaryRowYAt(i, world.y),
                     i == hovered);
    }

    center("Up/Down: navigate   Enter: select   C: copy the summary   Esc: main menu", 14,
           sf::Color(140, 140, 140), 0.88f * world.y);
}

void GameRenderer::drawDailyHistory(Game& game)
{
    // The list of past runs. Each run contributes a row (Enter plays that day as PRACTICE) and a
    // Replay row (Enter opens the recorded shoe in the replay). The list is the pure
    // dailyhistory::rowsFor() model, so the screen, the hit-test, the keyboard and the layout dump all
    // index one list. The profile keeps up to 30 runs (60 rows), so the screen draws a WINDOW of the
    // newest rows and PageUp/PageDown move it.
    game.window.clear(sf::Color(20, 20, 30));
    const sf::Vector2f world = worldSizeOf(game);
    const float cx = world.x / 2.0f;
    auto center = [&](const std::string& label, unsigned int size, sf::Color color, float yWorld)
    {
        sf::Text t(FontManager::get(), label, size);
        t.setFillColor(color);
        sf::FloatRect b = t.getLocalBounds();
        t.setOrigin(sf::Vector2f(b.size.x / 2.0f, b.size.y / 2.0f));
        t.setPosition(sf::Vector2f(cx, yWorld));
        game.window.draw(t);
    };

    center("PAST DAILY CHALLENGES", 36, sf::Color(255, 215, 0), 0.16f * world.y);

    const std::vector<dailyhistory::Row>& rows = game.dailyHistoryRows();
    const int total = static_cast<int>(rows.size());
    if (total == 0)
    {
        center("No daily challenges booked yet.", 22, sf::Color(200, 200, 200), 0.40f * world.y);
    }
    else
    {
        const int scroll = game.dailyHistoryScroll();
        const int visible = std::min(kDailyHistoryVisibleRows, total - scroll);
        const int hovered = getHoveredDailyHistoryIndex(game);
        for (int w = 0; w < visible; ++w)
        {
            const int index = scroll + w;
            const dailyhistory::Row& row = rows[static_cast<std::size_t>(index)];
            drawMenuItem(game, row.label(), game.dailyHistorySelection() == index,
                         dailyHistoryRowYAt(w, world.y), w == hovered);
        }

        if (total > visible)
            center("rows " + std::to_string(scroll + 1) + "-" + std::to_string(scroll + visible) + " of " +
                       std::to_string(total) + "   (PageUp / PageDown to scroll)",
                   16, sf::Color(180, 180, 180), 0.84f * world.y);
    }

    center("Up/Down: navigate   Enter: play as practice, or replay a shoe   Esc: summary", 14,
           sf::Color(140, 140, 140), 0.88f * world.y);
}

void GameRenderer::drawMainMenu(Game& game)
{
    game.window.clear(sf::Color(20, 20, 30));
    const sf::Vector2f world = worldSizeOf(game);
    const float cx = world.x / 2.0f;
    const float scale = world.y / PresentationLayout::kDesignWorldHeight;

    // U10b: render from the single canonical window-title brand string instead of a hardcoded uppercase literal, so the in-app
    // banner and the OS window title can never drift apart (both read Constants::WINDOW_TITLE).
    sf::Text title(FontManager::get(), Constants::WINDOW_TITLE, 36);
    title.setFillColor(sf::Color(255, 215, 0));
    sf::FloatRect tb = title.getLocalBounds();
    title.setOrigin(sf::Vector2f(tb.size.x / 2.0f, 0));
    title.setPosition(sf::Vector2f(cx, 150.0f * scale));
    game.window.draw(title);

    int hoveredIndex = getHoveredMenuItemIndex(game);

    for (int i = 0; i < static_cast<int>(mainMenuItems().size()); ++i)
    {
        const MainMenuItem& item = mainMenuItems()[i];
        std::string label;
        switch (item.option)
        {
        case MenuOption::PlayGame:
            label = "Play Game";
            break;
        case MenuOption::DailyChallenge:
        {
            // The streak rides on the menu row: it is the whole retention hook, and a player who has
            // never played sees the plain label rather than a "streak 0" that reads like a defect.
            // Player::dailyStreak() is a direct field read, not getProfile()'s by-value copy. The label
            // itself is built by a pure helper so it is locked headlessly (ModeStatsLabels.hpp).
            const int streak = game.players.empty() ? 0 : game.players[0].dailyStreak();
            label = modestats::dailyMenuLabel(streak);
            break;
        }
        case MenuOption::PlayerCount:
            label = "Players: " + std::to_string(game.playerCount);
            break;
        case MenuOption::GameSpeed:
        {
            std::string speedLabel = "Speed: ";
            switch (game.gameSpeed)
            {
            case GameSpeed::Fast:
                speedLabel += "Fast";
                break;
            case GameSpeed::Normal:
                speedLabel += "Normal";
                break;
            case GameSpeed::Slow:
                speedLabel += "Slow";
                break;
            case GameSpeed::AutoPlay:
                speedLabel += "AutoPlay";
                break;
            case GameSpeed::Hyper:
                speedLabel += "Hyper";
                break;
            case GameSpeed::Gamer:
                speedLabel += "Gamer";
                break;
            }
            label = speedLabel;
            break;
        }
        case MenuOption::ReviewHistory:
            label = "Review History";
            break;
        case MenuOption::StrategyTrainer:
            // B5a (IDEAS.md #8): the one string that changes. The row is named for what the tool already
            // is -- a place to practise -- and the branch is chosen on a screen inside it. Everything keyed
            // off the row is an enum (MenuOption::StrategyTrainer, mainMenuItems()'s geometry, the
            // --print-layout dump key in LayoutDump.hpp), so the row stays where it is and the menu does
            // not reflow. The label is never a key.
            label = "Practice Tool";
            break;
        case MenuOption::Tournament:
        {
            // The tournament's own aggregates ride on its row, mirroring the Daily streak row above.
            // Cheap direct reads for the same reason (Player.hpp), plain label until the player has
            // actually completed a run or reached a recorded stage.
            const int runs = game.players.empty() ? 0 : game.players[0].tournamentRunsCompleted();
            const int best = game.players.empty() ? 0 : game.players[0].tournamentBestFinish();
            label = modestats::tournamentMenuLabel(runs, best);
            break;
        }
        case MenuOption::Achievements:
            label = "Achievements & Challenges";
            break;
        case MenuOption::GameRules:
            label = "Custom Game Rules";
            break;
        case MenuOption::Statistics:
            label = "Statistics Dashboard";
            break;
        case MenuOption::LoadShoeCode:
            label = "Load Shoe Code";
            break;
        case MenuOption::SimulationLab:
            // B4c: the Lab's row. Appended, never inserted — the label switch mirrors the
            // enum, and the row's position comes from mainMenuItems().
            label = "Simulation Lab";
            break;
        }

        bool hovered = (i == hoveredIndex);
        // U11/U3: the row is drawn at mainMenuRowYAt(), the exact value the hover hit-test uses, and the value
        // scales with the world height so the last row always clears the hint line below it.
        drawMenuItem(game, label, game.menuSelection == item.option, mainMenuRowYAt(i, world.y), hovered);
    }

    // Controls hint sits below every menu row, derived from the last row's position (it previously sat at a fixed
    // y=470, directly on top of the Achievements row). Kept centred horizontally like the title above.
    sf::Text instr(FontManager::get(), "Up/Down: navigate  Enter: select  Esc: quit", 14);
    instr.setFillColor(sf::Color(140, 140, 140));
    instr.setPosition(sf::Vector2f(cx, mainMenuHintYAt(world.y)));
    game.window.draw(instr);
}

// render the in-game rules-config panel. Each editable rule is one row: label on the left,
// current value on the right: with the selected row highlighted. Pure presentation: it reads the live gameRules_ plus the
// shared gameRuleRows()/gameRuleDescription() helpers through the Game friend link. Navigation and editing live in
// Game::update(); Escape persists there via rememberTableSettings().
void GameRenderer::drawGameRules(Game& game)
{
    const sf::Vector2f world = worldSizeOf(game);
    const float cx = world.x / 2.0f;

    // U3: spacing was a fixed 46px while the instruction line sat at h*0.78, so at a squashed world the
    // instruction (436.8) landed inside the last rule row (444). Row pitch is now derived from the space between
    // the first row and the instruction line, and the list is clipped to what fits.
    const auto& rows = gameRuleRows();
    const ListLayout L = gameRulesLayout(world.x, world.y, static_cast<int>(rows.size()));

    sf::Text title(FontManager::get(), "Custom Game Rules", 36);
    title.setFillColor(sf::Color(255, 215, 0));
    {
        sf::FloatRect tb = title.getLocalBounds();
        title.setOrigin(sf::Vector2f(tb.size.x / 2.0f, 0));
    }
    title.setPosition(sf::Vector2f(cx, L.titleY));
    game.window.draw(title);

    const int visible = std::min(static_cast<int>(rows.size()), L.visibleRows);
    for (int i = 0; i < visible; ++i)
    {
        bool selected = (i == game.gameRulesSelectedRow);
        std::string lineText = std::string(selected ? "> " : "  ") + rows[i].label + "   " + gameRuleDescription(game.gameRules_, rows[i].id);
        sf::Text line(FontManager::get(), lineText, 24);
        line.setFillColor(selected ? sf::Color(255, 255, 255) : sf::Color(200, 200, 200));
        // C2c: the row's text keeps its default (0,0) origin, so its LEFT edge is the position -- one shared
        // x for every row (left-aligned), derived from the widest row. The old defect drew at cx, which put
        // the text's left edge on the world centre and read the whole panel off to the right.
        line.setPosition(sf::Vector2f(L.leftX, L.startRowY + static_cast<float>(i) * L.rowHeight));
        game.window.draw(line);
    }

    sf::Text instr(FontManager::get(), "Up/Down: select   Left/Right: change   Esc: done", 14);
    instr.setFillColor(sf::Color(140, 140, 140));
    {
        sf::FloatRect ib = instr.getLocalBounds();
        instr.setOrigin(sf::Vector2f(ib.size.x / 2.0f, 0));
    }
    instr.setPosition(sf::Vector2f(cx, L.footerY));
    game.window.draw(instr);
}


void GameRenderer::drawPauseMenu(Game& game)
{
    const sf::Vector2f world = worldSizeOf(game);
    const float cx = world.x / 2.0f;

    sf::RectangleShape overlay(sf::Vector2f(world.x, world.y));
    overlay.setFillColor(sf::Color(0, 0, 0, 128));
    game.window.draw(overlay);

    // U2: the pause menu was bare text over the dimmed felt, so "Quit to Menu" collided with the seat-name
    // labels drawn under it. A centred panel with padding now sits behind the items, reusing the HUD side-panel
    // style (dark fill + 2px grey outline), sized from the same layout the rows and the hit-test use.
    const PausePanelLayout L = pausePanelLayout(world.x, world.y, static_cast<int>(pauseMenuItems().size()));
    sf::RectangleShape panel(sf::Vector2f(L.panel.size.x, L.panel.size.y));
    panel.setPosition(sf::Vector2f(L.panel.position.x, L.panel.position.y));
    panel.setFillColor(sf::Color(40, 40, 40, 240));
    panel.setOutlineColor(sf::Color(80, 80, 80));
    panel.setOutlineThickness(2.f);
    game.window.draw(panel);

    sf::Text title(FontManager::get(), "PAUSED", 36);
    title.setFillColor(sf::Color(255, 215, 0));
    sf::FloatRect tb = title.getLocalBounds();
    title.setOrigin(sf::Vector2f(tb.size.x / 2.0f, 0));
    title.setPosition(sf::Vector2f(cx, L.titleY));
    game.window.draw(title);

    int hoveredIndex = getHoveredPauseMenuItemIndex(game);
    for (int i = 0; i < static_cast<int>(pauseMenuItems().size()); ++i)
    {
        const PauseMenuItem& item = pauseMenuItems()[i];
        bool selected = (game.pauseSelection == item.option);
        bool hovered = (i == hoveredIndex);

        drawMenuItem(game, item.label, selected, pauseRowY(game, i), hovered);
    }

    sf::Text instr(FontManager::get(), "Up/Down: navigate  Enter: select  Esc: resume", 14);
    instr.setFillColor(sf::Color(140, 140, 140));
    sf::FloatRect ib = instr.getLocalBounds();
    instr.setOrigin(sf::Vector2f(ib.size.x / 2.0f, 0));
    instr.setPosition(sf::Vector2f(cx, L.instrY));
    game.window.draw(instr);

    // IDEAS.md #4: the shoe's code, shown while paused -- the one screen where the player has the time
    // to read it and copy it. Drawn in WORLD units at the overlay's top-left, clear of the centred
    // panel, so it lands on screen at every window size (the overlay itself is world-sized).
    // A guest shoe shows the code it was LOADED from: copying that re-shares the original token, which
    // is not the same act as encoding a guest shoe (refused -- a guest is not a source).
    const std::string code = game.importedActive() ? game.importedCode() : game.currentShoeCode();
    if (!code.empty())
    {
        sf::Text codeText(FontManager::get(), "Shoe code   " + code, 22);
        codeText.setFillColor(sf::Color(255, 215, 0));
        codeText.setPosition(sf::Vector2f(40.f, 40.f));
        game.window.draw(codeText);

        sf::Text codeHint(FontManager::get(),
                          game.importedActive()
                              ? "the code you loaded   C copies it to the clipboard"
                              : "C copies it to the clipboard   a friend pastes it under Load Shoe Code",
                          14);
        codeHint.setFillColor(sf::Color(190, 190, 190));
        codeHint.setPosition(sf::Vector2f(40.f, 70.f));
        game.window.draw(codeHint);
    }
}

// B2c -- the Decision Fork study lens (AppMode::ReplayFork). The mode had NO render path at
// all before this round (modeTable() had no row), so the study lens was reachable only from
// tests. This is the fork pane: the Replay pane it was paused in, plus the strip.
//
// Every string comes from ForkStrip -- the SAME pure layer ReplayView draws and
// tests/test_fork_render.cpp asserts -- so the two panes and the test are one source of truth.
// The band is ReplayLayout's world-unit geometry (stripTop = worldH - 280, pitch 24,
// x 60..panelX-20), never a window pixel (the A3 rule).
//
// The row list the fork pane draws, exposed through the *ForTest() accessor so the draw and
// the test read ONE list -- the strings, the order and the divergence key are shared, never
// copied. Empty when no fork is live, so the caller never draws an invented strip.
std::vector<std::string> GameRenderer::forkStripRowsForTest(Game& game) const
{
    if (game.replayForks_.empty())
        return {};
    const Game::ReplayForkEntry& entry = game.replayForks_.back();
    const std::string verdict = entry.decision ? entry.decision->verdict() : std::string();
    return ForkStrip::stripRows(game.replayForkStudyLabelForTest(), entry.roundIndex,
                                entry.handIndex, entry.action, entry.action, verdict);
}

void GameRenderer::drawReplayFork(Game& game)
{
    // The frozen Replay pane the fork was paused in. `replay` is null under Game(true), so the
    // headless path stops at the strip below.
    if (game.replay)
        game.replay->draw();

    if (game.replayForks_.empty())
        return;

    // The renderer's single coordinate basis (worldSizeOf, never window.getSize()).
    const sf::Vector2f world = worldSizeOf(game);
    const ReplayLayout::Geometry g = ReplayLayout::geometryFor(world.x, world.y);

    // The rows ARE the accessor's list -- the draw and the test call the same function, so
    // there is no second copy of the strings, the order or the divergence key anywhere
    // (line 1 = the played line, line 2 = the forked line, ">>" at the divergence).
    const std::vector<std::string> rows = forkStripRowsForTest(game);
    if (rows.size() < 4u)
        return;

    // study label -- rule 8: this lens reveals the dealer's hole card, so it is a cheating
    // lens and must say so, unmissably (20pt red, the FIRST line of the strip). The string is
    // rows[0], which Game's own accessor put there -- it is never restated or reworded here;
    // the test pins ForkStrip::kStudyLabel against it byte-for-byte.
    sf::Text label(FontManager::get(), rows[0], 20);
    label.setFillColor(sf::Color(255, 60, 60));
    label.setPosition({g.stripLeft, g.labelTop});
    game.window.draw(label);

    // drift caveat -- rule 8's honesty half: a different action consumes a different number of
    // cards, so from the next round on everyone gets different cards. Realistic, not a bug,
    // but it must be ON SCREEN or players read the second line as fate. A tooltip is not in
    // scope and does not count.
    sf::Text caveat(FontManager::get(), rows[1], 14);
    caveat.setFillColor(sf::Color(200, 200, 210));
    caveat.setPosition({g.stripLeft, g.caveatTop});
    game.window.draw(caveat);

    // Line 1 -- the played line, rows[2], whose divergence key is the fork's own
    // (round, hand): the two lines split at exactly this decision.
    sf::Text taken(FontManager::get(), rows[2], 14);
    taken.setFillColor(sf::Color(230, 230, 230));
    taken.setPosition({g.stripLeft, g.stripTop + 2.f * g.stripLineH});
    game.window.draw(taken);

    // Line 2 -- the forked line, rows[3], built from the module's verdict (DecisionFork::verdict
    // returns the literal "fork", so the text is built from result() + the markers, never from
    // prose). The ">>" opens it at the divergence point.
    sf::Text whatIf(FontManager::get(), rows[3], 14);
    whatIf.setFillColor(sf::Color(0, 220, 220)); // the fork line's colour, matching the ">>" markers
    whatIf.setPosition({g.stripLeft, g.stripTop + 3.f * g.stripLineH});
    game.window.draw(whatIf);
}

// ---- B4c: the Simulation Lab (AppMode::Simulation) --------------------------
// The Lab is a MODE (A9 #5 is answered mode), so it owns a screen of its own rather than
// a StatsDashboard panel. Everything it draws comes from the pure simlab:: surface helper
// — the rows, the seed line, the real-time line, the plot series and the row geometry —
// which is the same table tests/test_sim_lab_surface.cpp asserts (rule 7: one source of
// truth for the screen and the test). Every position is a fraction of worldSizeOf(game)
// (A3/U3: never window pixels), and every string is the helper's, which is ASCII (U13).
float GameRenderer::simulationLabRowYForTest(int index, const sf::Vector2f& worldSize) const
{
    const auto& rows = simlab::setupRows();
    if (index < 0 || index >= static_cast<int>(rows.size()))
        return -1.f;
    return simlab::setupRowYAt(rows[static_cast<std::size_t>(index)].key, worldSize.y);
}

// The Lab's setup rows under the cursor. Same hitTestRowBand path as the main menu, the
// pause menu and the rules panel (U11), and the band centres come from the helper's own
// setupRowYAt, so a drawn row and its hover target cannot separate at any window size.
int GameRenderer::hoveredSimulationLabRowAt(const sf::Vector2f& worldCursor, const sf::Vector2f& worldSize) const
{
    const auto& rows = simlab::setupRows();
    std::vector<RowBand> bands;
    bands.reserve(rows.size());
    for (const simlab::SetupRow& row : rows)
    {
        const float centreY = simlab::setupRowYAt(row.key, worldSize.y);
        if (centreY < 0.f)
            continue;
        // Half the helper's own row pitch keeps adjacent rows unambiguous, scaled the way
        // every other row band is.
        bands.push_back(RowBand{centreY, 13.f * worldSize.y / PresentationLayout::kDesignWorldHeight, 300.f});
    }
    return hitTestRowBand(worldCursor, worldSize.x / 2.f, bands);
}

// The cursor -> row conversion happens exactly once, here, like getHoveredMenuItemIndex.
int GameRenderer::getHoveredSimulationLabRowIndex(Game& game) const
{
    const sf::Vector2f world = worldSizeOf(game);
    const sf::Vector2f cursor = game.window.mapPixelToCoords(sf::Mouse::getPosition(game.window));
    return hoveredSimulationLabRowAt(cursor, world);
}

void GameRenderer::drawSimulationLab(Game& game)
{
    const sf::Vector2f world = worldSizeOf(game);
    const float cx = world.x / 2.0f;
    const float scale = world.y / PresentationLayout::kDesignWorldHeight;

    // D2b — the results rows are laid out in COLUMNS, so the x a string is centred
    // on is the model's, not the world's middle. `center` keeps its old meaning --
    // centred on cx -- by calling this with cx, so the header, the setup rows, the
    // progress bar and the footer are unchanged.
    auto centerAt = [&](float x, const std::string& text, unsigned int size,
                        const sf::Color& color, float yWorld)
    {
        if (yWorld < 0.f)
            return;
        sf::Text t(FontManager::get(), text, size);
        t.setFillColor(color);
        sf::FloatRect b = t.getLocalBounds();
        t.setOrigin(sf::Vector2f(b.size.x / 2.0f, b.size.y / 2.0f));
        t.setPosition(sf::Vector2f(x, yWorld));
        game.window.draw(t);
    };

    auto center = [&](const std::string& text, unsigned int size, const sf::Color& color, float yWorld)
    {
        centerAt(cx, text, size, color, yWorld);
    };

    // The header always rides at the top slot, and it says DEMO while the run engine is
    // not in the tree — the screen never claims a number the app did not compute.
    const simlab::RunSummary& summary = game.simulationLabSummary_;
    center(summary.demo ? "SIMULATION LAB - DEMO (run engine B4b pending)" : "SIMULATION LAB",
           30u, sf::Color(255, 215, 0), simlab::slotYAt("header", world.y));

    if (game.simulationLabPhase_ == simlab::Phase::Setup)
    {
        // The setup screen: the helper's rows, each with the value the player has chosen.
        // The row under the cursor and the row keyboard selection points at are visually
        // distinct (U1) exactly like the main menu's.
        const int hovered = getHoveredSimulationLabRowIndex(game);
        const auto& rows = simlab::setupRows();
        for (std::size_t i = 0; i < rows.size(); ++i)
        {
            const std::string key = rows[i].key;
            std::string value = "0";
            if (key == "hands")
                value = std::to_string(game.simulationLabHands_);
            else if (key == "policy")
                value = std::string(betPolicyName(game.simulationLabPolicy_));
            else if (key == "bankroll")
                value = std::to_string(game.simulationLabBankroll_);

            const float y = simlab::setupRowYAt(key, world.y);
            const bool selected = (game.simulationLabRow_ == static_cast<int>(i));
            // D8a FIX-NOW: the drawn size scales with the world height, matching the
            // world-scaled pitch in setupRowYAt. A 20 pt UNSCALED literal (box 27.24)
            // against a 28-unit SCALED pitch (19.91 at 640) collided -- the "Bet policy
            // (Flat / Kelly / RekoRamp)" row overlapped its neighbours. Drawing at
            // 20 * scale keeps the box under the pitch at every size.
            const unsigned setupPt = static_cast<unsigned>(20u * scale);
            center(rows[i].label + "   " + value, setupPt,
                   selected ? sf::Color(255, 215, 0) : sf::Color(200, 200, 200), y);
            // U1: a hovered row gets the same leading marker the menu rows use, so the
            // row under the cursor and the row Enter will edit are never the same colour.
            if (static_cast<int>(i) == hovered)
                center(menuHoverMarker(), setupPt, sf::Color(255, 255, 255, 200), y);
        }
        center("Up/Down: choose a row   Left/Right: change it   Enter: run it   Esc: main menu",
               14u, sf::Color(140, 140, 140), 0.92f * world.y);
        // D2c — the run-history switch, drawn from the authored table: the label and
        // the value string are the Spec's, and the y is valuecontrol::slotYAt, so the
        // screen, --print-layout and the test agree on where it is. It is NOT a 4th
        // simlab::setupRows() entry — the 3-row setup band and its tests do not move.
        for (const valuecontrol::Spec& s : valuecontrol::authoredControls())
        {
            if (s.name != "keep_run_history")
                continue;
            const float switchY = valuecontrol::slotYAt(s.name, world.y);
            center(s.label + "   " + valuecontrol::valueString(
                       s, game.keepRunHistory() ? 1.0 : 0.0),
                   static_cast<unsigned>(s.fontPx * scale),
                   game.keepRunHistory() ? sf::Color(255, 215, 0) : sf::Color(160, 160, 160),
                   switchY);
            break;
        }
        return;
    }

    if (game.simulationLabPhase_ == simlab::Phase::Running)
    {
        // The progress poll: the bar's width is a fraction of the world width, so it reads
        // the same at 900x560 as at 1600x900.
        const float done = static_cast<float>(game.simulationLabHandsDone_);
        const float total = std::max(1.0f, static_cast<float>(game.simulationLabHands_));
        const float frac = done / total;
        const float bandY = simlab::slotYAt("progress", world.y);
        const float barW = 0.6f * world.x;

        sf::RectangleShape track(sf::Vector2f(barW, 10.f * scale));
        track.setFillColor(sf::Color(255, 255, 255, 22));
        track.setPosition(sf::Vector2f(cx - barW / 2.0f, bandY));
        game.window.draw(track);

        sf::RectangleShape fill(sf::Vector2f(barW * frac, 10.f * scale));
        fill.setFillColor(sf::Color(120, 200, 160));
        fill.setPosition(sf::Vector2f(cx - barW / 2.0f, bandY));
        game.window.draw(fill);

        center("running   " + std::to_string(game.simulationLabHandsDone_) + " of " +
                   std::to_string(game.simulationLabHands_) + " hands",
               20u, sf::Color(220, 220, 220), bandY - 24.f * scale);
        return;
    }

    // D2c — the history screen. A History phase would otherwise fall through into the
    // Results draw below, so this block is explicit and returns. Every position comes
    // from simlab::slotYAt/slotXAt times worldSizeOf(game) — world units, never
    // window pixels (A3) — and every string is ASCII (U13).
    if (game.simulationLabPhase_ == simlab::Phase::History)
    {
        const std::vector<simlab::history::RunRecord>& retained = game.simulationLabHistory_;
        const simlab::history::HistoryAggregate agg =
            simlab::history::aggregateOf(retained);

        // D8c: the header's size SCALES with the world, like every row below it. It was a 22 pt
        // UNSCALED literal while the aggregate rows are kResultRowFontPt SCALED, so its 29.97-unit
        // box reached the first aggregate row at every squashed size (1.2 units of overlap at
        // 1024x640). Same defect class as the Setup rows the round already fixed.
        centerAt(simlab::slotXAt("history_header", world.x),
                 "SIMULATION LAB - RUN HISTORY", static_cast<unsigned>(22u * scale),
                 sf::Color(255, 215, 0), simlab::slotYAt("history_header", world.y));

        for (const simlab::Row& row : simlab::aggregateRows(agg))
        {
            const float y = simlab::slotYAt(row.key, world.y);
            if (y < 0.f)
                continue;
            const auto pt = static_cast<unsigned>(simlab::kResultRowFontPt * scale);
            centerAt(simlab::slotXAt(row.key, world.x), row.label + "   " + row.value,
                     pt, sf::Color(220, 220, 220), y);
        }

        for (const simlab::Row& row : simlab::historyRows(retained, simlab::history::kHistoryCap))
        {
            const float y = simlab::slotYAt(row.key, world.y);
            if (y < 0.f)
                continue;
            const auto pt = static_cast<unsigned>(simlab::kResultRowFontPt * scale);
            centerAt(simlab::slotXAt(row.key, world.x), row.label + "   " + row.value,
                     pt, sf::Color(180, 200, 190), y);
        }

        center(simlab::historyFooter(retained.size(), simlab::history::kHistoryCap),
               14u, sf::Color(140, 140, 140), 0.92f * world.y);
        return;
    }

    // Results. The rows are the helper's, drawn at the helper's slots, in the helper's
    // order — the harness resolves each one BY NAME from --print-layout, so a row cannot
    // move without the check following it.
    // The seed rides WITH the result: a run can be re-run or argued about (rule 1/3).
    // It is drawn at the helper's own `seed` slot, so the on-screen check resolves it
    // by name rather than by a remembered y.
    const std::string seed = simlab::seedLine(summary);
    // D2b — the seed line rides in the column the model put the `seed` row in, so
    // the gold line and the row it belongs to are drawn at the same x.
    centerAt(simlab::slotXAt("seed", world.x), seed, 22u, sf::Color(255, 215, 0),
             simlab::slotYAt("seed", world.y));

    for (const simlab::Row& row : simlab::resultRows(summary))
    {
        const float y = simlab::slotYAt(row.key, world.y);
        if (y < 0.f)
            continue;
        // The font is the helper's size SCALED by the world height, the same basis the
        // row pitch uses — so the pitch the test asserts and the glyph box the screen
        // draws cannot separate at 900x560 (the A5 overlap seam).
        const auto pt = static_cast<unsigned>(simlab::kResultRowFontPt * scale);
        // D2b — the row is drawn at its column's x, which is the model's rowCentresX
        // resolved by key. The font size, the colour and the pitch basis are unchanged.
        centerAt(simlab::slotXAt(row.key, world.x), row.label + "   " + row.value,
                 pt, sf::Color(220, 220, 220), y);
    }

    // The convergence plot, on the world-units basis: chart::frame takes fractions of the
    // DRAW SIZE, so the plot reflows with the view rather than overlapping at small sizes
    // (U3). chart::isFlat guards a flat series, and the shading is chart::drawdownBands —
    // the same running-peak base the "Max drawdown" row reports, so the two cannot
    // disagree on screen.
    const simlab::PlotFrame pf = simlab::plotFrame();
    const chart::Frame f = chart::frame(world, pf.leftFrac, pf.rightFrac, pf.topFrac, pf.bottomFrac);
    const std::vector<double> series = simlab::convergenceSeries(summary);
    const chart::Range r = chart::range(series);

    // D8b-4 -- the plot's furniture comes from the ONE chart::axesLayout call this
    // graph makes, over the strings that live in simlab::plotLabels(). Before this
    // the plot had NO title, NO axis labels, NO unit and NO legend key: its only
    // axis furniture was a hand-placed loop of bucket-max numbers (deleted below),
    // which named neither axis nor unit and moved over the curve at small windows.
    // The layout insets the frame away from the label boxes it measures, so the
    // curve, the band and the zero line are drawn into axes.plot -- the inset one --
    // which is what keeps the ink inside the plot band the on-screen check reads.
    const simlab::PlotLabels labLabels = simlab::plotLabels();
    const chart::AxisLayout labAxes =
        chart::axesLayout(labLabels.title, labLabels.yText, labLabels.xText, r, !series.empty(),
                          labLabels.series, f, world, 12.f, 12.f);
    const chart::Frame plot = labAxes.plot;

    // The frame itself carries ink, so the check can assert the plot is on screen even
    // when the series is flat.
    sf::RectangleShape frameShape(sf::Vector2f(f.right - f.left, f.bottom - f.top));
    frameShape.setPosition(sf::Vector2f(f.left, f.top));
    frameShape.setFillColor(sf::Color(255, 255, 255, 10));
    frameShape.setOutlineColor(sf::Color(120, 140, 130));
    frameShape.setOutlineThickness(1.f);
    game.window.draw(frameShape);

    if (!chart::isFlat(r))
    {
        const std::vector<sf::Vertex> bands = chart::drawdownBands(series, plot, sf::Color(200, 90, 90, 60));
        if (!bands.empty())
        {
            sf::VertexArray shading(sf::PrimitiveType::Triangles);
            for (const sf::Vertex& v : bands)
                shading.append(v);
            game.window.draw(shading);
        }

        const std::vector<sf::Vertex> line = chart::polyline(series, plot, sf::Color(120, 220, 170));
        if (line.size() >= 2)
        {
            sf::VertexArray curve(sf::PrimitiveType::Lines);
            for (const sf::Vertex& v : line)
                curve.append(v);
            game.window.draw(curve);
        }

        // The zero line: where the bankroll neither gained nor lost, so the player can
        // read the swing against a real reference rather than the frame's edge.
        const float zeroY = chart::scaleY(0.0, r, plot);
        sf::VertexArray zeroLine(sf::PrimitiveType::Lines, 2);
        zeroLine[0].position = sf::Vector2f(plot.left, zeroY);
        zeroLine[0].color = sf::Color(160, 160, 160, 120);
        zeroLine[1].position = sf::Vector2f(plot.right, zeroY);
        zeroLine[1].color = sf::Color(160, 160, 160, 120);
        game.window.draw(zeroLine);

        // D8b -- the hand-placed bucket-max numbers are GONE: they named no axis,
        // no unit and no interval, and their count was a fixed 8 rather than the
        // density the frame's own world size implies. The ticks now come from the
        // layout, at chart::autoTickCount's density, and the numbers printed on
        // them are the tick's own VALUE -- the honest answer for "what is this
        // position worth" -- rather than a bucket maximum.
        for (const chart::Tick& t : labAxes.yTicks)
        {
            sf::VertexArray mark(sf::PrimitiveType::Lines, 2);
            mark[0].position = sf::Vector2f(plot.left - 4.f, t.pos);
            mark[1].position = sf::Vector2f(plot.left, t.pos);
            mark[0].color = mark[1].color = sf::Color(150, 150, 150);
            game.window.draw(mark);

            std::ostringstream oss;
            oss << static_cast<long long>(t.value);
            sf::Text label(FontManager::get(), oss.str(), static_cast<unsigned>(12u * scale + 0.5f));
            label.setFillColor(sf::Color(150, 150, 150));
            const sf::FloatRect lb = label.getLocalBounds();
            label.setOrigin(sf::Vector2f(lb.size.x + 6.f, lb.size.y * 0.5f));
            label.setPosition(sf::Vector2f(plot.left, t.pos));
            game.window.draw(label);
        }
        for (const chart::Tick& t : labAxes.xTicks)
        {
            sf::VertexArray mark(sf::PrimitiveType::Lines, 2);
            mark[0].position = sf::Vector2f(t.pos, plot.bottom);
            mark[1].position = sf::Vector2f(t.pos, plot.bottom + 4.f);
            mark[0].color = mark[1].color = sf::Color(150, 150, 150);
            game.window.draw(mark);
        }
    }

    // The title, the two axis labels and the legend keys -- all from the ONE call
    // above, so the screen and the audit name one string (rule 7). The x label is
    // drawn in the strip the layout measured for it; the y label right-aligned to
    // the gutter it owns, the tree's convention.
    if (!labAxes.title.text.empty())
    {
        sf::Text t(FontManager::get(), labAxes.title.text, static_cast<unsigned>(14u * scale + 0.5f));
        t.setFillColor(sf::Color(220, 220, 220));
        t.setPosition(sf::Vector2f(labAxes.title.box.left, labAxes.title.box.top));
        game.window.draw(t);
    }
    if (!labAxes.labels.x.text.empty())
    {
        sf::Text t(FontManager::get(), labAxes.labels.x.text, 12u);
        t.setFillColor(sf::Color(150, 150, 150));
        t.setPosition(sf::Vector2f(labAxes.labels.x.box.left, labAxes.labels.x.box.top));
        game.window.draw(t);
    }
    if (!labAxes.labels.y.text.empty())
    {
        sf::Text t(FontManager::get(), labAxes.labels.y.text, 12u);
        t.setFillColor(sf::Color(150, 150, 150));
        const sf::FloatRect lb = t.getLocalBounds();
        t.setOrigin(sf::Vector2f(lb.size.x, lb.size.y * 0.5f));
        t.setPosition(sf::Vector2f(labAxes.labels.y.box.right,
                                   (labAxes.labels.y.box.top + labAxes.labels.y.box.bottom) * 0.5f));
        game.window.draw(t);
    }
    {
        // The legend keys: one swatch per series, in the ink that series draws.
        const std::vector<chart::LegendRow> rows = labAxes.legend;
        std::size_t row = 0;
        for (const chart::LegendRow& lr : rows)
        {
            if (!(lr.swatch.right > lr.swatch.left) || !(lr.swatch.bottom > lr.swatch.top))
            {
                ++row;
                continue;   // the gutter had no room for this row -- draw no key
            }
            sf::RectangleShape swatch(sf::Vector2f(lr.swatch.right - lr.swatch.left,
                                                  lr.swatch.bottom - lr.swatch.top));
            swatch.setPosition(sf::Vector2f(lr.swatch.left, lr.swatch.top));
            swatch.setFillColor(row < labLabels.series.size()
                                    ? labLabels.series[row].color
                                    : sf::Color(200, 90, 90));
            game.window.draw(swatch);
            // The name is the tree's naming mechanism (R2-3(a)): the layout gives
            // the box, the string comes from the surface's own labels.
            if (row < labLabels.series.size() && !labLabels.series[row].name.empty())
            {
                sf::Text name(FontManager::get(), labLabels.series[row].name, 12u);
                name.setFillColor(sf::Color(180, 180, 180));
                name.setPosition(sf::Vector2f(lr.text.left, lr.text.top));
                game.window.draw(name);
            }
            ++row;
        }
    }

    // C2a — the footer must say what Enter now DOES: the re-run goes through
    // D2a — the footer's string now lives in the surface, simlab::resultsFooter(),
    // so changing what a key DOES is a one-line edit there and not a hunt through
    // the draw code. The draw site keeps its world-units position (0.92f * world.y)
    // and its 14u size; the string is ASCII by construction (U13).
    center(simlab::resultsFooter(),
           14u, sf::Color(140, 140, 140), 0.92f * world.y);
}
