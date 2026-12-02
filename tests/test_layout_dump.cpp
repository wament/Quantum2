// Locks the layout-dump seam (include/LayoutDump.hpp) to the tables the renderer draws from.
//
// WHY THIS MATTERS. tools/visual_check/ clicks the row the renderer draws. It used to hard-code the
// pixels, and when mainMenuItems() gained Daily Challenge and Tournament every one of those pixels went
// stale: the script that "proved U3 on screen at 900x560" clicked y=460, which is Tournament now, and
// photographed the tournament screen while claiming it was the Achievements reflow check. The dump is the
// fix; these tests are what stop the dump from drifting from the table the way the pixels did. If a row
// is added, renamed, reordered or repositioned, the dump must move with it in the same commit.

#include <catch2/catch_all.hpp>

#include <algorithm>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

// Include order matters: Game.hpp owns AppMode/MenuOption and includes GameRenderer.hpp from inside its
// own guard, so GameRenderer.hpp must not be the first of the pair (repo convention).
#include "Constants.hpp"
#include "Game.hpp"
#include "GameRenderer.hpp"
#include "GameRules.hpp"
#include "Achievement.hpp"
#include "LayoutDump.hpp"
#include "PresentationLayout.hpp"
// D7c: the replay Analysis panel's line boxes. ReplayLayout.hpp is SFML-free, so the dump's
// rows and the draw site read ONE table (the A3 coordinate-basis rule) and this case can
// compare the emitted rows against the stack the panel builds without a renderer.
#include "ReplayLayout.hpp"

using Catch::Approx;

namespace {

struct Row
{
    std::string section;
    int index = -1;
    std::string key;
    float y = 0.f;
};

// The dump prints y with two decimals (a text contract), so comparisons against the exact
// computed value use a 0.005 margin -- half the format's resolution, not a fudge factor.
std::vector<Row> parse(const std::string &text)
{
    std::vector<Row> rows;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line))
    {
        if (line.empty())
            continue;
        std::istringstream cols(line);
        Row r;
        std::string idx;
        std::string ystr;
        if (!(std::getline(cols, r.section, '\t') && std::getline(cols, idx, '\t') &&
              std::getline(cols, r.key, '\t') && std::getline(cols, ystr)))
            throw std::runtime_error("malformed dump line: " + line);
        r.index = std::stoi(idx);
        r.y = std::stof(ystr);
        rows.push_back(r);
    }
    return rows;
}

std::vector<Row> section(const std::string &name, float w, float h)
{
    std::vector<Row> out;
    for (const Row &r : parse(layoutdump::dump(w, h)))
        if (r.section == name)
            out.push_back(r);
    return out;
}

// Resolve a row BY NAME -- the whole point of the dump (rule 2 of tools/visual_check/README.md
// is "never guess the pixels"), so a test that indexed rows positionally would not catch a
// rename, and the harness would not either.
const Row &rowByKey(const std::vector<Row> &rows, const std::string &key)
{
    for (const Row &r : rows)
        if (r.key == key)
            return r;
    throw std::runtime_error("the layout dump has no row named " + key);
}
} // namespace

TEST_CASE("the layout dump emits one row per main-menu item, in table order, at the drawn y",
          "[layout][dump][menu]")
{
    const std::vector<Row> rows = section("main", 1600.f, 900.f);
    const auto &items = mainMenuItems();

    REQUIRE(rows.size() == items.size());
    for (std::size_t i = 0; i < items.size(); ++i)
    {
        REQUIRE(rows[i].index == static_cast<int>(i));
        // The key is the option, not the rendered label -- labels carry state ("Players: 5", the Daily
        // streak) and a harness key must not depend on them.
        REQUIRE(rows[i].key == layoutdump::menuOptionName(items[i].option));
        // And the y is exactly what the renderer draws, from the one function both drawing and
        // hit-testing call.
        REQUIRE(rows[i].y == Approx(mainMenuRowYAt(static_cast<int>(i), 900.f)).margin(0.005));
    }
}

TEST_CASE("the layout dump covers every MenuOption exactly once, so a new row cannot be skipped",
          "[layout][dump][menu]")
{
    const std::vector<Row> rows = section("main", 1600.f, 900.f);
    // B4c: the Simulation Lab row is APPENDED, so it joins the end of this list — the
    // list must cover every MenuOption exactly once, which is what makes a new row
    // impossible to skip.
    const MenuOption all[] = {MenuOption::PlayGame,        MenuOption::PlayerCount,
                              MenuOption::GameSpeed,       MenuOption::ReviewHistory,
                              MenuOption::StrategyTrainer, MenuOption::Tournament,
                              MenuOption::Achievements,    MenuOption::GameRules,
                              MenuOption::Statistics,      MenuOption::DailyChallenge,
                              MenuOption::LoadShoeCode,    MenuOption::SimulationLab};

    std::set<std::string> keys;
    for (const MenuOption o : all)
    {
        const std::string name = layoutdump::menuOptionName(o);
        REQUIRE(name != std::string("Unknown"));
        std::size_t hits = 0;
        for (const Row &r : rows)
            if (r.key == name)
                ++hits;
        CHECK(hits == 1);
        keys.insert(name);
    }
    // No duplicates, and nothing in the dump that is not a known option.
    REQUIRE(keys.size() == rows.size());
}


TEST_CASE("resolving a row BY NAME finds the row the renderer draws (the stale-pixel regression)",
          "[layout][dump][menu][U11]")
{
    // The defect this seam exists to prevent: a harness clicked y=460 believing it was Achievements.
    // In the current table 460 is Tournament, so a name-based lookup must NOT land there.
    const std::vector<Row> rows = section("main", 1600.f, 900.f);

    const Row *ach = nullptr;
    const Row *tour = nullptr;
    for (const Row &r : rows)
    {
        if (r.key == "Achievements")
            ach = &r;
        if (r.key == "Tournament")
            tour = &r;
    }
    REQUIRE(ach != nullptr);
    REQUIRE(tour != nullptr);
    REQUIRE(ach->y == Approx(mainMenuRowYAt(ach->index, 900.f)));
    // D8a moved the design pitch from 40 to 46 (the measured 24 pt noto line box is 32.688
    // world units and a 40-unit design pitch collapses to 28.44 at 1024x640), so Tournament
    // -- index 6 -- now sits at 220 + 6*46 = 496. The `!=` form is kept on the NEW literal
    // so the case still proves the harness's old y=460 bug is dead: a name lookup for
    // Achievements must not land on the row the old table put Tournament on.
    REQUIRE(ach->y != Approx(496.f));
    REQUIRE(tour->y == Approx(496.f));
    // Distinct rows, distinct y -- a name lookup is unambiguous.
    REQUIRE(ach->index != tour->index);
}

TEST_CASE("the layout dump's pause rows match pauseMenuItems()", "[layout][dump][pause]")
{
    const std::vector<Row> rows = section("pause", 1600.f, 900.f);
    const auto &items = pauseMenuItems();

    REQUIRE(rows.size() == items.size());
    for (std::size_t i = 0; i < items.size(); ++i)
    {
        REQUIRE(rows[i].key == layoutdump::pauseOptionName(items[i].option));
        REQUIRE(rows[i].y == Approx(items[i].yFrac * 900.f).margin(0.005));
    }
}

TEST_CASE("the layout dump's rules rows match gameRuleRows() and the shared list layout",
          "[layout][dump][rules][U3]")
{
    const float w = 900.f, h = 560.f;   // the squashed world U3 was found at
    const std::vector<Row> all = section("rules", w, h);
    const auto &rules = gameRuleRows();
    const PresentationLayout::ListLayout L =
        PresentationLayout::gameRulesLayout(w, h, static_cast<int>(rules.size()));

    // rows + the title and footer markers the harness measures against (index -1).
    std::vector<Row> rows;
    const Row *footer = nullptr;
    const Row *title = nullptr;
    for (const Row &r : all)
    {
        if (r.index < 0)
        {
            if (r.key == "footer")
                footer = &r;
            if (r.key == "title")
                title = &r;
            continue;
        }
        rows.push_back(r);
    }
    REQUIRE(footer != nullptr);
    REQUIRE(title != nullptr);
    REQUIRE(footer->y == Approx(L.footerY).margin(0.005));
    REQUIRE(title->y == Approx(L.titleY).margin(0.005));

    REQUIRE(rows.size() == rules.size());
    for (std::size_t i = 0; i < rules.size(); ++i)
    {
        REQUIRE(rows[i].key == std::string(rules[i].label));
        REQUIRE(rows[i].y == Approx(L.startRowY + static_cast<float>(i) * L.rowHeight).margin(0.005));
    }

    // U3's invariant, on the values the harness will click: every row sits above the footer, and the LAST
    // row clears it by the gap the layout promises (the pre-fix screen drew the last row at 444 with the
    // instruction line at 436.8 -- i.e. on top of it).
    for (const Row &r : rows)
        REQUIRE(r.y < L.footerY);
    const float lastRowY = L.startRowY + static_cast<float>(std::max(1, L.visibleRows) - 1) * L.rowHeight;
    CHECK(L.footerY - lastRowY >= PresentationLayout::kListFooterGap);
}

TEST_CASE("the layout dump reflows: every main row scales by worldH / 900", "[layout][dump][reflow][U3]")
{
    const std::vector<Row> base = section("main", 1600.f, 900.f);

    const float heights[] = {900.f, 800.f, 560.f, 1200.f};
    for (const float h : heights)
    {
        const std::vector<Row> rows = section("main", 1600.f, h);
        REQUIRE(rows.size() == base.size());
        for (std::size_t i = 0; i < base.size(); ++i)
        {
            REQUIRE(rows[i].key == base[i].key);
            REQUIRE(rows[i].y == Approx(base[i].y * (h / PresentationLayout::kDesignWorldHeight)).margin(0.005));
        }
        // The whole menu stays inside the world at every height (U3's "stays on screen").
        REQUIRE(rows.back().y < h);
    }
}

TEST_CASE("the layout dump carries the Achievements list geometry U3 is about", "[layout][dump][ach][U3]")
{
    // The screen used to draw twelve rows of a fixed 60px pitch under a footer placed at window-pixel
    // h-28, so at a squashed world the footer landed in the middle of the list. Row pitch is derived now,
    // and the list is clipped to what fits -- the dump must expose exactly what the renderer obeys.
    const float w = 900.f, h = 560.f;
    const std::vector<Row> rows = section("ach", w, h);

    const AchievementManager manager;
    const int count = static_cast<int>(manager.all().size());
    const PresentationLayout::ListLayout A = PresentationLayout::achievementListLayout(w, h, count);

    // rows = the visible ones + the title + the footer marker.
    REQUIRE(static_cast<int>(rows.size()) == std::min(count, A.visibleRows) + 2);

    const Row *footer = nullptr;
    for (const Row &r : rows)
        if (r.key == "footer")
            footer = &r;
    REQUIRE(footer != nullptr);
    REQUIRE(footer->y == Approx(A.footerY).margin(0.005));

    int drawn = 0;
    for (const Row &r : rows)
    {
        if (r.key.rfind("row", 0) != 0)
            continue;
        REQUIRE(r.y == Approx(A.startRowY + static_cast<float>(r.index) * A.rowHeight).margin(0.005));
        // U3's invariant on the values the harness will measure: every drawn row clears the footer.
        REQUIRE(r.y < footer->y);
        ++drawn;
    }
    REQUIRE(drawn == std::min(count, A.visibleRows));

    // And the LAST drawn row clears it by the gap the layout promises. The pre-fix screen ran twelve rows
    // of a fixed 60px pitch to y=816 with the footer at 532 -- the footer sat inside the list.
    const float lastRowY = A.startRowY + static_cast<float>(drawn - 1) * A.rowHeight;
    CHECK(A.footerY - lastRowY >= PresentationLayout::kListFooterGap);
}

TEST_CASE("the Achievements list clip is real: a tiny world shows fewer rows, all clearing the footer",
          "[layout][dump][ach][U3]")
{
    // The pre-U3 screen drew all twelve rows at a fixed 60px pitch regardless of size. The clip is what
    // replaced that, so prove it bites somewhere -- otherwise "clipped to what fits" is an untested claim.
    const float w = 420.f, h = 300.f;
    const std::vector<Row> rows = section("ach", w, h);

    const AchievementManager manager;
    const int count = static_cast<int>(manager.all().size());
    const PresentationLayout::ListLayout A = PresentationLayout::achievementListLayout(w, h, count);

    CHECK(A.visibleRows < count);
    const int drawn = static_cast<int>(std::count_if(rows.begin(), rows.end(),
                                                     [](const Row &r) { return r.key.rfind("row", 0) == 0; }));
    REQUIRE(drawn == A.visibleRows);
    for (const Row &r : rows)
        if (r.key.rfind("row", 0) == 0)
            REQUIRE(r.y < A.footerY);
}

TEST_CASE("Replay:analysis: the layout dump reports the panel's line boxes and what is scrolled past",
          "[layout][dump][Replay][analysis]")
{
    // D7c: the panel's rows must come from the SAME stack the draw site builds, so the harness
    // resolves a panel line BY NAME and the dump can never disagree with the screen. The stack
    // here is the font-free reference stack (analysisReferenceSpecs maps the header's pinned
    // measured boxes over the panel's line table); the draw site builds the same boxes from the
    // live font, and tests/test_replay_layout.cpp pins the pinned boxes to that font.
    const ReplayLayout::Geometry g = ReplayLayout::geometryFor(1600.f, 900.f);
    const std::vector<ReplayLayout::AnalysisLineSpec> specs = ReplayLayout::analysisReferenceSpecs();
    const ReplayLayout::AnalysisStack stack =
        ReplayLayout::analysisStack(specs, g.panelTop, g.panelH, 0);

    const std::vector<Row> rows = section("replay", 1600.f, 900.f);

    // The panel's own rect, resolved BY NAME (the file's own precedent: never a guessed index).
    const Row &left = rowByKey(rows, "panel_left");
    const Row &right = rowByKey(rows, "panel_right");
    REQUIRE(left.y == Approx(g.panelX).margin(0.005));
    REQUIRE(right.y == Approx(g.panelX + g.panelW).margin(0.005));

    // One row per panel line, keyed by the name the draw site draws under, at the box's top.
    for (const ReplayLayout::AnalysisLineBox &box : stack.boxes)
    {
        const Row &r = rowByKey(rows, box.key);
        // The dump prints two decimals, so a box top whose third decimal is exactly 5 (155.875
        // here) rounds to the far side of the half-cent and lands 0.005 + float representation
        // error away from the parsed value. 0.01f is two text-resolution steps, still far below
        // the 4-unit line gap, so it cannot hide a moved or overlapping row.
        REQUIRE(r.y == Approx(box.top).margin(0.01f));
    }
    // The section carries nothing else: no row was renamed, added or dropped.
    REQUIRE(rows.size() == stack.boxes.size() + 6u); // four rect rows + the two scroll rows

    // What is scrolled past and how much the content overflows: truncation is never silent.
    const Row &scrolled = rowByKey(rows, "scrolled_past");
    REQUIRE(scrolled.y == Approx(static_cast<float>(stack.scrolledPastLines)).margin(0.005));
    const Row &overflow = rowByKey(rows, "overflow_units");
    REQUIRE(overflow.y == Approx(stack.contentHeight - g.panelH).margin(0.005));
    REQUIRE(overflow.y <= 0.f);
}
