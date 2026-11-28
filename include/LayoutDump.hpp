// The row geometry the renderer draws, emitted for the on-screen verification harness.
//
// WHY THIS EXISTS. tools/visual_check/ drives the real binary under Xvfb and has to click the row the
// renderer draws. Its first version hard-coded those pixels ("y=460 is Achievements"), and the menu grew:
// Daily Challenge and Tournament landed in mainMenuItems(), so 460 became Tournament and the screenshots
// labelled `achievements_900x560` were photographing the *tournament* screen. A harness whose coordinates
// are guessed from an old screenshot verifies nothing -- tools/visual_check/README.md rule 2 is exactly
// this ("derive crop regions from the layout constants; never guess them"). This seam makes the binary
// print the table it actually draws, so the harness asks for a row BY NAME and resolves its y at run time.
//
// Pure: no window, no font, no render target. It reads the same tables the drawing code and the hover
// hit-tests read -- mainMenuItems()/mainMenuRowYAt(), pauseMenuItems(), gameRuleRows()/gameRulesLayout()
// -- so the harness, the renderer and tests/test_layout_dump.cpp cannot drift apart.

#pragma once

#include <algorithm>
#include <sstream>
#include <string>

// Include order matters: Game.hpp owns AppMode/MenuOption/PauseOption and includes GameRenderer.hpp from
// inside its own guard, so GameRenderer.hpp must not be the first of the pair (repo convention, see
// test_rendering.cpp / test_presentation_layout.cpp).
#include "Game.hpp"
#include "GameRenderer.hpp"
#include "GameRules.hpp"
#include "Achievement.hpp"
#include "PresentationLayout.hpp"
// B4c: the Lab's own row geometry — the same table drawSimulationLab and the Lab's test
// read, so --print-layout emits the Lab's rows at the y the renderer draws them at.
#include "SimLabSurface.hpp"
// D0b: the ONE shared on-screen editable-value control — the same table its rect, its
// hit test and its test read, so the harness resolves a control BY NAME and a control
// cannot move without this table following it (rule 7).
#include "ValueControl.hpp"

namespace layoutdump
{
// Stable key for one main-menu row. Deliberately NOT the label: labels are state-dependent ("Players: 5",
// the Daily streak), so a harness key must never be built from rendered text.
inline const char *menuOptionName(MenuOption option)
{
    switch (option)
    {
    case MenuOption::PlayGame:        return "PlayGame";
    case MenuOption::PlayerCount:     return "PlayerCount";
    case MenuOption::GameSpeed:       return "GameSpeed";
    case MenuOption::ReviewHistory:   return "ReviewHistory";
    case MenuOption::StrategyTrainer: return "StrategyTrainer";
    case MenuOption::Tournament:      return "Tournament";
    case MenuOption::Achievements:    return "Achievements";
    case MenuOption::GameRules:       return "GameRules";
    case MenuOption::Statistics:      return "Statistics";
    case MenuOption::DailyChallenge:  return "DailyChallenge";
    case MenuOption::LoadShoeCode:    return "LoadShoeCode";
    // B4c: the Lab's row. Appended, never inserted — every MenuOption needs a key or
    // --print-layout prints "Unknown" and the harness cannot resolve the row by name.
    case MenuOption::SimulationLab:   return "SimulationLab";
    }
    return "Unknown";
}

// The Daily summary screen's rows, keyed for the harness.
inline const char *dailySummaryOptionName(DailySummaryOption option)
{
    switch (option)
    {
    case DailySummaryOption::Copy:     return "Copy";
    case DailySummaryOption::CopyShoe: return "CopyShoe";
    case DailySummaryOption::History:  return "History";
    case DailySummaryOption::Menu:     return "Menu";
    }
    return "Unknown";
}

inline const char *pauseOptionName(PauseOption option)
{
    switch (option)
    {
    case PauseOption::Resume:     return "Resume";
    case PauseOption::Restart:    return "Restart";
    case PauseOption::QuitToMenu: return "QuitToMenu";
    }
    return "Unknown";
}

// One tab-separated line per drawn row:  section \t index \t key \t y-in-world-units
//
// `worldW`/`worldH` is the view rect the renderer draws into (Game::gameView, a fixed 1600x900 whose
// viewport is letterboxed into the OS window by resizeView) -- NOT the OS window size. A caller that has
// a window size must map world -> screen with the same viewport math resizeView applies; that transform
// lives in tools/visual_check/harness.py:world_to_screen and is what the old harness got wrong.

// The tournament screen's slots, in world units, as ONE table shared by the renderer
// (GameRenderer::drawTournamentBanner / drawTournamentLeaderboard) and this dump. The
// banner's three lines and the leaderboard's title are fractions of the view height, so
// the screen reflows with the view -- never a pixel literal (U15's class).
inline float tournamentSlotYAt(const std::string& key, float worldH)
{
    if (key == "banner")
        return worldH * 0.0378f;   // 34 / 900 -- the "TOURNAMENT" title line
    if (key == "stage")
        return worldH * 0.06f;     // 54 / 900 -- "Stage X of N | Stage min bet"
    if (key == "nextstage")
        return worldH * 0.0822f;   // 74 / 900 -- the operator's next-stage control
    if (key == "leaderboard")
        return worldH * 0.0778f;   // 70 / 900 -- "TOURNAMENT COMPLETE" title
    return 0.0f;
}

inline std::string dump(float worldW, float worldH)
{
    std::ostringstream out;
    out.setf(std::ios::fixed);
    out.precision(2);

    const std::vector<MainMenuItem> &mainRows = mainMenuItems();
    for (std::size_t i = 0; i < mainRows.size(); ++i)
        out << "main\t" << i << '\t' << menuOptionName(mainRows[i].option) << '\t'
            << mainMenuRowYAt(static_cast<int>(i), worldH) << '\n';

    const std::vector<PauseMenuItem> &pauseRows = pauseMenuItems();
    for (std::size_t i = 0; i < pauseRows.size(); ++i)
        out << "pause\t" << i << '\t' << pauseOptionName(pauseRows[i].option) << '\t'
            << pauseRows[i].yFrac * worldH << '\n';

    // The Daily's one-and-done screens. The summary's three rows are a fixed table, keyed by option.
    const std::vector<DailySummaryItem> &summaryRows = dailySummaryRows();
    for (std::size_t i = 0; i < summaryRows.size(); ++i)
        out << "dailysummary\t" << i << '\t' << dailySummaryOptionName(summaryRows[i].option) << '\t'
            << dailySummaryRowYAt(static_cast<int>(i), worldH) << '\n';

    // The past-dailies list is a WINDOW of the newest rows, and the dump has no profile to read, so it
    // emits the window's GEOMETRY: slot 0..kDailyHistoryVisibleRows-1 at the y the renderer draws
    // them at. A harness resolves a slot by index, clicks it, and reads what the app put there --
    // which is the point: the geometry comes from the app, the content comes from the screen.
    for (int i = 0; i < kDailyHistoryVisibleRows; ++i)
        out << "dailyhistory\t" << i << '\t' << "slot" << i << '\t' << dailyHistoryRowYAt(i, worldH) << '\n';

    const std::vector<GameRuleRow> &rules = gameRuleRows();
    const PresentationLayout::ListLayout L =
        PresentationLayout::gameRulesLayout(worldW, worldH, static_cast<int>(rules.size()));
    for (std::size_t i = 0; i < rules.size(); ++i)
        out << "rules\t" << i << '\t' << rules[i].label << '\t'
            << L.startRowY + static_cast<float>(i) * L.rowHeight << '\n';
    // U3's second half: the Game Rules list and its instruction line were the same defect (fixed 46px pitch,
    // instruction at h*0.78). The harness measures the gap between the LAST drawn row and that line, so the
    // line's y has to come out of the same layout the renderer obeys -- index -1 marks a non-row marker.
    out << "rules\t-1\ttitle\t" << L.titleY << '\n';
    out << "rules\t-1\tfooter\t" << L.footerY << '\n';

    // The Achievements list -- U3's screen. Row pitch is DERIVED from the space between header and
    // footer, and the list is clipped to the rows that fit, so the harness must read the same derived
    // values rather than assume twelve rows of a fixed pitch. `visibleRows` is the clip the renderer
    // obeys; `footer` is the line the rows must never reach. Default-constructing the manager builds the
    // static 12-row table and touches no window.
    const AchievementManager manager;
    const int achCount = static_cast<int>(manager.all().size());
    const PresentationLayout::ListLayout A =
        PresentationLayout::achievementListLayout(worldW, worldH, achCount);
    const int achDrawn = std::min(achCount, A.visibleRows);
    for (int i = 0; i < achDrawn; ++i)
        out << "ach\t" << i << "\trow" << i << '\t'
            << A.startRowY + static_cast<float>(i) * A.rowHeight << '\n';
    out << "ach\t-1\ttitle\t" << A.titleY << '\n';
    out << "ach\t-1\tfooter\t" << A.footerY << '\n';

    // B4c: the Simulation Lab's rows. The geometry is the simlab:: helper's own — the same
    // table drawSimulationLab draws at and tests/test_sim_lab_surface.cpp asserts — so the
    // harness resolves the Lab's rows BY NAME and a row cannot move without the check
    // following it (rule 7). The main-menu row itself already appears above via
    // menuOptionName(SimulationLab); this section is the Lab's OWN screen.
    // Every slot of the helper's own table (header/setup/progress/plot and the result rows)
    // plus the setup rows, each keyed by the helper's key — no duplicates, one table.
    for (const simlab::Slot& slot : simlab::rowGeometry())
        out << "simlab\t-1\t" << slot.key << "\t" << simlab::slotYAt(slot.key, worldH) << '\n';
    for (const simlab::SetupRow& row : simlab::setupRows())
        out << "simlab\t-1\tsetup_" << row.key << "\t" << simlab::setupRowYAt(row.key, worldH) << '\n';

    // C4b: the tournament screen. The banner's slots and the leaderboard's title
    // are emitted BY NAME at the y GameRenderer draws them at, so a visual check
    // resolves the operator's next-stage control by name and a slot cannot move
    // without this table following it (rule 7). The y are fractions of the view
    // height -- the same helper the renderer calls -- so the screen reflows.
    for (const char* key : {"banner", "stage", "nextstage", "leaderboard"})
        out << "tournament\t-1\t" << key << "\t" << tournamentSlotYAt(key, worldH) << '\n';

    // D0b: the shared on-screen editable-value controls. Appended as ONE new section at
    // the END of dump() -- no existing section's line changes a byte, which is what keeps
    // tests/test_layout_dump.cpp, tests/test_daily_summary.cpp and tests/test_tournament_mode.cpp
    // green. The geometry is the control's own, so the renderer, the hit test and this dump
    // index the same rect. Only the controls VISIBLE in this context are emitted: a
    // tournament-scoped control is ABSENT from the default dump, not greyed (D5b answer 5).
    out << valuecontrol::dumpSection(worldW, worldH, valuecontrol::Context{});

    return out.str();
}

} // namespace layoutdump
