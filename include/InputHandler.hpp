#pragma once

#include <SFML/Graphics.hpp>

// C2b: the Achievements screen's two SECTIONS are state inside AppMode::Achievements,
// and the pure two-value type + the next/prev step live in the presentation layout
// header (one source of truth for the screen, the switcher and the tests). That
// header is pure geometry -- no SFML runtime type -- so this stays headless-testable.
#include "PresentationLayout.hpp"

class Game;
enum class MenuOption;
enum class PauseOption;

class InputHandler
{
public:
    InputHandler(Game& game);
    void processEvents();
    // Main-menu Up/Down navigation over the full option cycle (PlayGame -> PlayerCount -> ... -> Statistics -> wrap). Exposed
    // public so headless tests can drive it directly; InputHandler is a friend of Game, so it reads/writes the private menuSelection.
    void navigateMenu(bool forward);

    // D5c: the Speed lever through a public door, so a headless test drives the REAL cycle
    // (cycleGameSpeed, the one source the arrow keys, the mouse wheel and Left/Right share)
    // instead of hand-setting a speed. Same shape as openPracticeToolForTest(): the windowed
    // run loop keeps calling the private cycleGameSpeed() directly; this is only the test's
    // side door to it. It is what lets a test assert the tournament's gate -- inside a live
    // tournament the lever never lands on AutoPlay, Hyper or Gamer, and outside one it does.
    void cycleGameSpeedForTest(int direction) { cycleGameSpeed(game, direction); }

    // Per-mode event handlers exposed
    // Like the public navigateMenu(), these let a test call a mode handler without an SFML window; InputHandler is a friend of Game,
    // so they read/write the private appMode/menuSelection exactly as processEvents() does at runtime.
    void processTrainerEvents(const sf::Event& event);
    void processTournamentEvents(const sf::Event& event);
    void processStatsDashboardEvents(const sf::Event& event);
    void processNameEntryEvents(const sf::Event& event);
    // The shoe-code entry screen (IDEAS.md #4 milestone 2b): typing, Ctrl+V paste, Enter to decode and
    // start the guest shoe, Escape to cancel.
    void processShoeCodeEntryEvents(const sf::Event& event);
    // The Daily's one-and-done screens: the summary (copy / past runs / menu) and the past-runs list
    // (play as practice / replay the recorded shoe).
    void processDailySummaryEvents(const sf::Event& event);
    void processDailyHistoryEvents(const sf::Event& event);
    // B5a: the Practice Tool chooser is a STATE inside StrategyTrainer's machine, so it has no AppMode and
    // no Game accessor of its own (include/Game.hpp is untouched by this round). InputHandler is a friend
    // of Game, so these are the read-out side of the *ForTest() convention for that one member: they let
    // tests/test_practice_chooser.cpp assert what the chooser did (or deliberately did not) do after an
    // event. Every one is nullptr-safe -- no trainer means no chooser, which is what a headless Game
    // that never entered the tool looks like. Defined in src/InputHandler.cpp, where Game and StrategyTrainer
    // are complete (this header only forward-declares Game).
    bool practiceChooserActiveForTest() const;
    int practiceChooserRowForTest() const;
    int practiceBranchForTest() const;
    bool practiceSessionActiveForTest() const;
    int practiceRemainingCardsForTest() const;
    // B5b: the Counting drill's read-outs. The drill is NOT a trainer member -- include/StrategyTrainer
    // .hpp is off-limits this round and draw(window, texture)'s signature is fixed -- so the live
    // instance lives in the pure drill module (drill::liveDrill(), DrillScorer.hpp) and these are the
    // *ForTest() side of it, same shape as the B5a accessors above. Defined in src/InputHandler.cpp,
    // where the drill header is included; this header only declares them.
    int practiceDrillBankrollForTest() const;
    int practiceDrillRoundsForTest() const;
    int practiceDrillCountForTest() const;
    // B5a: the Practice Tool row's activation through a public door, so a headless test drives the REAL
    // entry path (activateMainMenuOption's `case MenuOption::StrategyTrainer:`) rather than hand-building
    // the state the chooser needs. The windowed run loop keeps calling the private activateMainMenuOption()
    // below; this is only the test's side door to it -- the same shape the other per-mode handlers have.
    void openPracticeToolForTest();
    // B2b: the Decision Fork study mode. Its own handler -- NOT the Replay pair's, which
    // forwards every event into replay->processEvents() and would double-fire the branch
    // choice. Public so a headless test can deliver one synthetic event to it.
    void processReplayForkEvents(const sf::Event& event);
    // B4c: the Simulation Lab (AppMode::Simulation). Its own handler -- the mode owns its
    // input path exactly like it owns its state machine and its tick path (A9 #5 is answered
    // MODE). Setup editing: Up/Down choose the row, Left/Right adjust the selected value,
    // Return starts the run, Escape returns to the menu. Public so a headless test can
    // deliver one synthetic event to it.
    void processSimulationEvents(const sf::Event& event);
    // The Lab's setup rows, shared by keyboard and click so both agree, exactly like
    // activateMainMenuOption() does for the main menu. `direction` is the Left/Right step;
    // 0 means "select this row" (the click path), which lands on the row's first option.
    void activateSimulationLabOption(int index, int direction = 0);
    // The summary screen's rows and the past-runs list's actions, shared by keyboard and click so both
    // agree, exactly like activateMainMenuOption() does for the main menu.
    void activateDailySummaryOption(int index);
    void copyDailySummaryToClipboard();
    // The run's RECORDED SHOE, as compact JSON (IDEAS.md #4 milestone 4a). The record carries the
    // cards, so whoever pastes it can replay the shoe in their own Replay with no code and no seed.
    void copyDailyShoeToClipboard();
    void openDailyReplay(const std::string& dateKey);
    void processAchievementEvents(const sf::Event& event);
    void processRulesEvents(const sf::Event& event);

    // C2b (critiques.MD:9): the Achievements screen's SECTIONS -- "the challenges
    // and achievements to be together", one screen, no new AppMode. The state is
    // held HERE, not on Game (include/Game.hpp is off-limits this round) and not on
    // HUDState (a per-frame sticky field would need an A5 reset case): InputHandler
    // already owns the per-screen input state and is a friend of Game, so
    // GameRenderer reads it through `game.inputHandler` with no Game.hpp edit.
    PresentationLayout::AchievementsSection achievementsSection() const
    {
        return achievementsSection_;
    }
    // The *ForTest() side of the same member, so a headless test can seed a section
    // and read what one synthetic event did -- the convention every other per-mode
    // handler in this class already follows.
    PresentationLayout::AchievementsSection achievementsSectionForTest() const
    {
        return achievementsSection_;
    }
    void setAchievementsSectionForTest(PresentationLayout::AchievementsSection section)
    {
        achievementsSection_ = section;
    }
    // The screen's entry through the REAL main-menu path (activateMainMenuOption's
    // `case MenuOption::Achievements:`), mirroring openPracticeToolForTest(): a
    // headless test drives the entry the app takes rather than hand-building the
    // state, which is what lets it assert the section is reset on entry.
    void openAchievementsForTest();

private:
    Game& game;
    // The section the Achievements screen is showing. Sticky inside the screen --
    // only the switch keys move it -- and reset to Achievements on menu entry so a
    // visit never inherits the last one. It is NOT profile state: a visit books
    // nothing, and persistsProgress() stays the one profile predicate.
    PresentationLayout::AchievementsSection achievementsSection_ =
        PresentationLayout::AchievementsSection::Achievements;
    // Debounce for the rules-config mouse-wheel rate limit (see processRulesEvents and processEvents). Seconds remaining
    // before the next scroll is allowed through; decays by real elapsed time once per frame in processEvents().
    float scrollCooldown_ = 0.f;
    void processMenuEvents(const sf::Event& event);
    void activateMainMenuOption(Game &game, MenuOption option);
    // Pause-menu activation for Enter/click: see activateMainMenuOption(). Runs only while paused;
    // Restart/QuitToMenu persist the shoe record before changing mode.
    void activatePauseOption(Game &game, PauseOption option);

    // Advances a value option (player count or game speed) in the given direction. `option` is
    // whichever row is under the cursor when called from scroll handling, so scrolling changes a
    // value without that row having to be keyboard-selected first (game.menuSelection).
    void adjustValue(bool forward, MenuOption option);

    // Cycles the Speed row (Fast -> Normal -> Slow -> AutoPlay -> Fast) with wraparound: shared by arrow
    // keys, the mouse wheel, and Left/Right
    // stopping at either end. A static member
    static void cycleGameSpeed(Game &game, int direction);

    // Baseline hover-selection shared by every list-style menu (main menu + Game Rules), generic over an int- or enum-based
    // selection field so any future menu can reuse it. Updates `selection` to the row under the cursor only when it actually
    // changes, so pointing at an item selects it exactly like Up/Down would. `hoveredIndex` < 0 means off-list, leaving the
    // current selection untouched (it is never reset to a null row). Defined inline in the header because it is templated.
    template <typename Selection>
    void applyMenuRowSelection(int hoveredIndex, Selection& selection)
    {
        if (hoveredIndex >= 0 && static_cast<int>(selection) != hoveredIndex)
            selection = static_cast<Selection>(hoveredIndex);
    }

    // Browse-only modes not exercised by this refactor's tests; kept private.
    void processGameEvents(const sf::Event& event);
    void processPauseEvents(const sf::Event& event);
    // Shared "Escape returns to main menu" for every per-mode process* method: one log line naming the source mode, then a
    // single AppMode/selection reset. Each caller passes its own mode string
    void returnToMainMenu(Game& game, const char* fromMode);
};