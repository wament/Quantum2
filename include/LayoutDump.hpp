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
// D7c: the replay Analysis panel's line boxes. ReplayLayout.hpp is SFML-free (it takes the
// measured box as an argument), so the dump builds the panel's stack from the header's pinned
// reference table and the draw site builds the SAME boxes from the live font -- one table, and
// tests/test_replay_layout.cpp pins the two together.
#include "ReplayLayout.hpp"
// D1a: the Profits tab's graph furniture -- the SAME profitsGraphLayout() the renderer
// draws from, so --print-layout emits the title slot, the axis labels and the legend
// rows at the y the graph draws them at, and the harness resolves them BY NAME
// (rule 7). Include-order rule as above: this header is not the first of its pair.
#include "StatsDashboard.hpp"
// B4c: the Lab's own row geometry — the same table drawSimulationLab and the Lab's test
// read, so --print-layout emits the Lab's rows at the y the renderer draws them at.
#include "SimLabSurface.hpp"
// D0b: the ONE shared on-screen editable-value control — the same table its rect, its
// hit test and its test read, so the harness resolves a control BY NAME and a control
// cannot move without this table following it (rule 7).
// D6b: the Counting drill's own panel rows -- the same line geometry and the same live line set
// StrategyTrainer::draw() renders, so the harness resolves the reveal control BY NAME (milestone 5)
// and a row cannot move without this table following it (rule 7). Include-order rule as above:
// Game.hpp only forward-declares the trainer, and this header is not the first of its pair.
#include "StrategyTrainer.hpp"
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
    if (key == "noautoplay")
        return worldH * 0.1044f;   // 94 / 900 -- D5c: the speed-refusal line, clear of nextstage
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
    // D5c: the tournament screen now has FIVE named rows -- banner, stage, nextstage,
    // noautoplay (the speed-refusal line) and leaderboard. A case that counts them says 5.
    for (const char* key : {"banner", "stage", "nextstage", "noautoplay", "leaderboard"})
        out << "tournament\t-1\t" << key << "\t" << tournamentSlotYAt(key, worldH) << '\n';

    // D0b: the shared on-screen editable-value controls. Appended as ONE new section at
    // the END of dump() -- no existing section's line changes a byte, which is what keeps
    // tests/test_layout_dump.cpp, tests/test_daily_summary.cpp and tests/test_tournament_mode.cpp
    // green. The geometry is the control's own, so the renderer, the hit test and this dump
    // index the same rect. Only the controls VISIBLE in this context are emitted: a
    // tournament-scoped control is ABSENT from the default dump, not greyed (D5b answer 5).
    out << valuecontrol::dumpSection(worldW, worldH, valuecontrol::Context{});

    // D1a: the Profits tab's graph furniture, appended as ONE new section at the END
    // of dump() -- no existing section's line changes a byte, which is what keeps
    // tests/test_layout_dump.cpp, tests/test_daily_summary.cpp and tests/test_tournament_mode.cpp
    // green. The geometry is the panel's OWN profitsGraphLayout() -- the same call
    // drawProfitsTab() draws from -- so the harness resolves the title slot, the y
    // axis label, the x axis label and the legend rows BY NAME at the y the graph
    // draws them at, and a label cannot move on the screen without this table
    // following it (rule 7). The keys are stable and generic so D1b appends its own
    // section rather than editing this one.
    {
        // The layout is DATA-DEPENDENT: axisTicks() returns EMPTY for a chart with
        // no data (there is nothing to read a scale off), and an empty tick set is
        // what tells the caller to draw no axis at all -- so a default-constructed
        // panel would emit a title slot at y 0 and no ticks at all, which is a
        // table the harness cannot resolve. feed() is pure (no window, no font, no
        // render target -- the same contract the *ForTest() accessors drive), so
        // the dump feeds the SAME shape of fixture the headless case uses: a
        // career long enough that the window is strictly smaller than the series
        // at every size the harness measures at. The fixture's LENGTH cannot move
        // a label: titleSlot/axisLabels/legendRows read only the plot, the draw
        // size and the text, so the ys here are the ys the renderer draws at for
        // any career. Only the tick slots depend on the data -- and a chart with
        // no data draws no ticks, so a fixture-free dump would verify nothing.
        StatsDashboard dashboard;
        std::vector<RoundRecord> fixture;
        fixture.reserve(600u);
        for (int i = 0; i < 600; ++i)
        {
            RoundRecord round;
            HandOutcome hand;
            // The same two cards the headless case's fixture carries: feed() runs
            // handFromCards(hand.cards).isBust() over every hand, so an empty
            // hand is a hand the bust detection reads a card-less total of.
            hand.cards = {Card{10, Suit::Hearts}, Card{7, Suit::Spades}};
            const int net = (i < 300) ? ((i % 2 == 0) ? -25 : 1) : ((i % 2 == 0) ? 11 : -9);
            hand.wager = 25;
            hand.payout = 25 + net;
            hand.won = net > 0;
            round.playerHands.push_back(hand);
            fixture.push_back(round);
        }
        dashboard.feed(PlayerStats{}, fixture);
        const StatsDashboard::ProfitsGraphLayout g = dashboard.profitsGraphLayout(worldW, worldH);
        out << "profits\t-1\ttitle\t" << g.axes.title.box.top << '\n';
        out << "profits\t-1\tylabel\t" << g.axes.labels.y.box.top << '\n';
        out << "profits\t-1\txlabel\t" << g.axes.labels.x.box.top << '\n';
        for (std::size_t i = 0; i < g.axes.legend.size(); ++i)
        {
            out << "profits\t" << i << "\tlegend_row" << i << "\t" << g.axes.legend[i].text.top << '\n';
            out << "profits\t" << i << "\tlegend_swatch" << i << "\t" << g.axes.legend[i].swatch.top << '\n';
        }
        for (std::size_t i = 0; i < g.axes.yTicks.size(); ++i)
            out << "profits\t" << i << "\tytick" << i << "\t" << g.axes.yTicks[i].pos << '\n';
        for (std::size_t i = 0; i < g.axes.xTicks.size(); ++i)
            out << "profits\t" << i << "\txtick" << i << "\t" << g.axes.xTicks[i].pos << '\n';
    }

    // D8a -- the Statistics row panels (Leaks / Hands / Overview) and the dashboard's OWN
    // title. These three tabs emitted no layout line at all before, so the guard could not
    // see the dashboard title land on the tab's section title -- the collision the operator
    // saw. The keys are the strings the tabs draw; every y comes from the panel's own layout
    // (leakLayout, whose titleY is statsSectionTitleY) and from statsDashboardTitleY, so the
    // screen and this table cannot drift (rule 7). Hands and Overview share the titleY and
    // the header stack, so one section covers all three row panels.
    {
        const PresentationLayout::LeakPanelLayout L =
            PresentationLayout::leakLayout(worldW, worldH, 12);
        out << "statspanels\t-1\tdashboard_title\t"
            << PresentationLayout::statsDashboardTitleY(worldH) << '\n';
        out << "statspanels\t-1\tsection_title\t" << L.titleY << '\n';
        out << "statspanels\t-1\tmode_line\t" << L.modeLineY << '\n';
        out << "statspanels\t-1\thonesty_line\t" << L.honestyY << '\n';
        out << "statspanels\t-1\theadline\t" << L.headlineY << '\n';
        for (int i = 0; i < L.visibleRows; ++i)
            out << "statspanels\t" << i << "\trow" << i << "\t"
                << L.startRowY + L.rowPitch * static_cast<float>(i) << '\n';
        out << "statspanels\t-1\toverflow\t" << L.overflowY << '\n';
    }

    // D1b -- the Progress tab's legend rows, emitted BY NAME so the on-screen
    // check resolves them from the binary rather than guessing a pixel. The keys
    // are the tab's OWN spec ids -- the same strings progressChartSpec() builds
    // and tests/test_progress_tab.cpp looks elements up by -- so D8b inherits
    // these keys rather than re-deriving them, and a legend line that moved on
    // the screen moves here too (rule 7). The geometry is the panel's own
    // progressPanelLayout at the legendLines count drawProgressTab() passes
    // (4 since D1b: the curve's line, the gain fill's, the loss fill's, the
    // strokes'), so the two cannot disagree about where a row sits.
    {
        const int legendLines = 4;
        const PresentationLayout::ProgressPanelLayout top =
            PresentationLayout::progressPanelLayout(worldW, worldH, true, legendLines);
        const PresentationLayout::ProgressPanelLayout bottom =
            PresentationLayout::progressPanelLayout(worldW, worldH, false, legendLines);
        out << "progress\t-1\tplot_top\t" << top.plotTop << '\n';
        out << "progress\t-1\tplot_bottom\t" << top.plotBottom << '\n';
        out << "progress\t-1\tplot_bottom_panel_top\t" << bottom.plotTop << '\n';
        out << "progress\t-1\tplot_bottom_panel_bottom\t" << bottom.plotBottom << '\n';
        // The rows the top chart draws, in draw order, keyed by spec id. The
        // drawdown band has no row of its own -- it is named ON the curve's
        // legend line, which is what the existing case at
        // tests/test_progress_tab.cpp:315 asserts -- so its key resolves to
        // that line's y rather than to a fifth line nobody draws. A check that
        // looked the drawdown up would then crop the row that actually names it.
        struct ProgressLegendRow
        {
            const char* key;
            int line;
        };
        const ProgressLegendRow rows[] = {
            {"top-career-curve", 0},
            {"top-gain-shading", 1},
            {"top-loss-shading", 2},
            {"top-maxmin-strokes", 3},
            {"top-drawdown-shading", 0},   // named on the curve's line
        };
        for (const ProgressLegendRow& r : rows)
            out << "progress\t" << r.line << "\t" << r.key << "\t"
                << top.legendY + static_cast<float>(r.line) * PresentationLayout::kProgressLegendHeight << '\n';
    }

    // D6b: the Counting drill's panel, appended as ONE new section at the END of dump() -- no
    // existing section's line changes a byte, which is what keeps tests/test_layout_dump.cpp,
    // tests/test_daily_summary.cpp and tests/test_tournament_mode.cpp green. The y come from the
    // trainer's ONE line-geometry source, the same one draw() asks, so the harness resolves the
    // reveal control BY NAME at 1280x720 and 1024x640 and the two cannot disagree about where a
    // row sits (rule 7). `count` is the count line's index in the live line set; `reveal` is the
    // footer that names the key, at the last index of that set -- both read from the live set's
    // size, so a row that moves here moves on the screen.
    {
        const std::vector<std::string> lines = StrategyTrainer::countingScreenLines();
        const int countIndex = 1; // the count line, right under the title
        const int revealIndex = static_cast<int>(lines.size()) - 1; // the footer line
        if (lines.size() >= 2u)
        {
            out << "counting\t" << countIndex << "\tcount\t"
                << StrategyTrainer::countingLineYAt(countIndex, worldH) << '\n';
            out << "counting\t" << revealIndex << "\treveal\t"
                << StrategyTrainer::countingLineYAt(revealIndex, worldH) << '\n';
        }

        // D6c: the count box's rows, appended at the END of the same section -- no existing
        // section's line changes a byte, which is what keeps tests/test_layout_dump.cpp,
        // tests/test_daily_summary.cpp and tests/test_tournament_mode.cpp green. The box, its
        // border state and its prompt resolve BY NAME at 1280x720 and 1024x640, and their y
        // come from the trainer's ONE box-geometry source (the same one draw() asks), so the
        // screen and the harness cannot disagree about where the box sits (rule 7). The indices
        // are read from the live line set's size -- the quiz rows sit just above the footer --
        // so a row that moves here moves on the screen.
        if (StrategyTrainer::quizActive() && lines.size() >= 4u)
        {
            const int promptIndex = static_cast<int>(lines.size()) - 4u; // the box's prompt row
            const int typedIndex = static_cast<int>(lines.size()) - 3u; // the box's typed buffer
            const int borderIndex = static_cast<int>(lines.size()) - 2u; // the box's border state
            out << "counting\t" << promptIndex << "\tprompt\t"
                << StrategyTrainer::countingBoxYAt(0, worldH) << '\n';
            out << "counting\t" << typedIndex << "\tbox\t"
                << StrategyTrainer::countingBoxYAt(1, worldH) << '\n';
            out << "counting\t" << borderIndex << "\tborder\t"
                << StrategyTrainer::countingBoxYAt(2, worldH) << '\n';
        }
        // D6d: the prompt's five targets and its ask line, appended at the END of this section --
        // no existing row changes a byte. The geometry is the prompt's own (the same boxes the
        // hit-test and draw() ask), so the harness resolves each target BY NAME at 1280x720 and
        // 1024x640 and the three cannot disagree about where it sits (rule 7). Geometry only is
        // read -- no prompt state -- so the rows resolve with the modifier OFF.
        const StrategyTrainer trainer;
        const std::vector<sf::Rect<float>> targets = trainer.promptBoxes(worldW, worldH);
        for (std::size_t i = 0; i < targets.size(); ++i)
        {
            const float centerY = targets[i].position.y + targets[i].size.y / 2.f;
            out << "counting\t" << i << "\tprompt_box_" << i << "\t" << centerY << '\n';
        }
        if (!targets.empty())
            out << "counting\t" << targets.size() << "\tprompt_ask\t" << targets[0].position.y - 26.f << '\n';
    }

    // D7c: the replay Analysis panel's line boxes, appended as ONE new section at the END of
    // dump() -- no existing section's line changes a byte, which is what keeps the other dump
    // tests green. The rows come from the header's font-free reference stack (analysisReferenceSpecs
    // maps the pinned measured boxes over the panel's line table), so the harness resolves a
    // panel line BY NAME and the dump can never disagree with the screen: the draw site builds
    // the same boxes from the live font, and tests/test_replay_layout.cpp pins the pinned boxes
    // to that font. `scrolled_past` and `overflow_units` are what make a dropped line LOUD
    // rather than silent (rule 7) -- the panel's scroll is not wired to the wheel yet, so both
    // say "nothing is past the top" today, and they stop saying it the moment anything is.
    {
        const ReplayLayout::Geometry g = ReplayLayout::geometryFor(worldW, worldH);
        const std::vector<ReplayLayout::AnalysisLineSpec> specs = ReplayLayout::analysisReferenceSpecs();
        const ReplayLayout::AnalysisStack stack =
            ReplayLayout::analysisStack(specs, g.panelTop, g.panelH, 0);
        // The panel's own rect first, so the harness crops the band by name (the value column
        // carries an x for the two vertical edges -- the contract is one number per row).
        out << "replay\t" << -1 << "\tpanel_left\t" << g.panelX << '\n';
        out << "replay\t" << -1 << "\tpanel_right\t" << g.panelX + g.panelW << '\n';
        out << "replay\t" << -1 << "\tpanel_top\t" << g.panelTop << '\n';
        out << "replay\t" << -1 << "\tpanel_bottom\t" << g.panelTop + g.panelH << '\n';
        // Then one row per panel line, in panel order, at the box's top.
        for (std::size_t i = 0; i < stack.boxes.size(); ++i)
            out << "replay\t" << i << '\t' << stack.boxes[i].key << '\t' << stack.boxes[i].top << '\n';
        // What is past the top edge and how much the content overflows: a dropped line says
        // so rather than being silently gone.
        out << "replay\t" << -1 << "\tscrolled_past\t" << stack.scrolledPastLines << '\n';
        out << "replay\t" << -1 << "\toverflow_units\t" << stack.contentHeight - g.panelH << '\n';
    }

    return out.str();
}

} // namespace layoutdump
