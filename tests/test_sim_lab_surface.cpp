// B4c — the Simulation Lab as AppMode::Simulation (IDEAS.md #2, the strategic bet).
//
// Nine cases, all headless: Game(true) + the *ForTest() accessors, no window, no audio, and the
// only filesystem touched is test_support::IsolatedHome. The point of this TU is rule 7: the rows,
// the plot series and the row geometry live in a PURE helper (SimLabSurface.hpp — no SFML window
// type, no Game&), so the screen and the test read one source of truth. Nothing here asserts a
// drawn pixel; the on-screen half of every claim is tools/visual_check/check_simulation_lab.py.
//
// B4b is NOT in this tree (no Simulator.hpp / SimResult), so the summary is the aggregate the
// surface owns — simlab::RunSummary — filled by simlab::demoSummary(seed, hands, policyId).
// That path is labelled on screen; see RESULT.md §0.

#include <catch2/catch_all.hpp>

#include "test_support.hpp"

#include "Game.hpp"
#include "InputHandler.hpp"
#include "GameRenderer.hpp"
#include "LayoutDump.hpp"
#include "SimLabSurface.hpp"
#include "BetPolicy.hpp"
#include "Constants.hpp"
#include "PresentationLayout.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <map>
// D2a: the measured seed series is printed into the run's output (the same
// convention tests/test_simulator.cpp uses), so the report can quote the numbers.
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace {

// The three-phase shape copied from tests/test_persists_progress.cpp, not re-derived: a
// persisting human seat on a deterministic shoe, ordinary play, then the Lab.
std::vector<Card> neutral_shoe()
{
    std::vector<Card> cards;
    for (int value = 2; value <= 10; ++value)
        for (int suit = 0; suit < 4; ++suit)
            cards.push_back(Card{value, static_cast<Suit>(suit)});
    return cards;
}

void seat_persisting_human(Game& game)
{
    test_support::seed_deck(game, neutral_shoe());
    game.startTestRound();
    game.testPlayer(0).setPersistable(true);
}

void drive_rounds(Game& game, int rounds)
{
    for (int r = 0; r < rounds; ++r)
    {
        game.nextRoundForTest();
        game.confirmBet();
        game.stand();
        test_support::settleRound(game);
    }
}

std::string readWholeFile(const std::filesystem::path& p)
{
    std::ifstream in(p, std::ios::binary);
    if (!in)
        return {};
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// The results rows as key -> Row, so a case can name the row it means instead of indexing a list.
std::map<std::string, const simlab::Row&> rowsByKey(const std::vector<simlab::Row>& rows)
{
    std::map<std::string, const simlab::Row&> out;
    for (const simlab::Row& r : rows)
        out.emplace(r.key, r);
    return out;
}

const simlab::Row* rowFor(const std::vector<simlab::Row>& rows, const std::string& key)
{
    for (const simlab::Row& r : rows)
        if (r.key == key)
            return &r;
    return nullptr;
}

} // namespace

// ---------------------------------------------------------------------------
// 1. One source of truth: the row strings come from the run's own data.
// ---------------------------------------------------------------------------
TEST_CASE("SimLab surface: the results rows come from the run's own data", "[SimLab][Surface]")
{
    // The summary is the run's data; resultRows() is a pure function of it. The renderer draws
    // exactly these rows, so a row that is wrong here is wrong on screen.
    const simlab::RunSummary s = simlab::demoSummary(0xB4C5EEDULL, 2000, BetPolicyId::Flat);
    const std::vector<simlab::Row> rows = simlab::resultRows(s);

    REQUIRE_FALSE(rows.empty());

    // Every headline number is a row, and a row carries a key, a label and a value — never a
    // pre-formatted blob the harness would have to parse off a rendered string.
    for (const simlab::Row& r : rows)
    {
        REQUIRE_FALSE(r.key.empty());
        REQUIRE_FALSE(r.label.empty());
        CHECK_FALSE(r.value.empty());
    }

    // The keys are stable names, not positions: the harness resolves a row by name.
    const std::set<std::string> expectedKeys = {"policy",  "seed",     "hands",  "shoes",
                                                "net",     "peak",     "drawdown", "edge",
                                                "riskofruin", "timetodouble", "variance", "realtime"};
    std::set<std::string> keys;
    for (const simlab::Row& r : rows)
        keys.insert(r.key);
    REQUIRE(keys == expectedKeys);

    // The values are the summary's own numbers, formatted — not a constant.
    CHECK(rowFor(rows, "hands")->value == std::to_string(s.hands));
    CHECK(rowFor(rows, "shoes")->value == std::to_string(s.shoes));
    CHECK(rowFor(rows, "net")->value == std::to_string(s.net));
    CHECK(rowFor(rows, "peak")->value == std::to_string(s.peak));
    CHECK(rowFor(rows, "drawdown")->value == std::to_string(s.maxDrawdown));
    CHECK(rowFor(rows, "policy")->value == std::string(betPolicyName(BetPolicyId::Flat)));

    // Two different runs give two different rows — the helper is not a canned screen.
    const simlab::RunSummary other = simlab::demoSummary(0xB4C5EEDULL, 2000, BetPolicyId::Kelly);
    CHECK(rowFor(resultRows(other), "policy")->value == betPolicyName(BetPolicyId::Kelly));
    CHECK(rowFor(resultRows(other), "net")->value != rowFor(rows, "net")->value);
}

// ---------------------------------------------------------------------------
// 2. The seed is displayed WITH the result, so a run can be re-run or argued about.
// ---------------------------------------------------------------------------
TEST_CASE("SimLab surface: the seed is displayed with the result", "[SimLab][Surface][Seed]")
{
    const simlab::RunSummary s = simlab::demoSummary(0xB4C5EEDULL, 2000, BetPolicyId::Flat);
    const std::vector<simlab::Row> rows = simlab::resultRows(s);

    const simlab::Row* seedRow = rowFor(rows, "seed");
    REQUIRE(seedRow != nullptr);
    // The seed string is in the rows, so the screen shows it next to the numbers it produced.
    CHECK(seedRow->value.find("0xb4c5eed") != std::string::npos);
    // And the same seed appears in the header line the results screen draws.
    CHECK(simlab::seedLine(s).find("0xb4c5eed") != std::string::npos);

    // A different seed is a different line — the row is not a constant.
    const simlab::RunSummary other = simlab::demoSummary(0x1234ULL, 2000, BetPolicyId::Flat);
    CHECK(rowFor(resultRows(other), "seed")->value != seedRow->value);
    CHECK(simlab::seedLine(other).find("0x1234") != std::string::npos);
}

// ---------------------------------------------------------------------------
// 3. Hands count AND the real-time estimate are both displayed, as separate rows.
// ---------------------------------------------------------------------------
TEST_CASE("SimLab surface: hands count and the real-time estimate are both displayed",
          "[SimLab][Surface][Realtime]")
{
    const simlab::RunSummary s = simlab::demoSummary(0xB4C5EEDULL, 5000, BetPolicyId::Flat);
    const std::vector<simlab::Row> rows = simlab::resultRows(s);

    const simlab::Row* hands = rowFor(rows, "hands");
    const simlab::Row* realtime = rowFor(rows, "realtime");
    REQUIRE(hands != nullptr);
    REQUIRE(realtime != nullptr);
    // Two rows, not one line: the player can ask either question alone.
    CHECK(hands->key != realtime->key);
    CHECK(hands->value == std::to_string(s.hands));
    CHECK(realtime->value.find("s") != std::string::npos);
    CHECK(realtime->value == simlab::realTimeLine(s));

    // The estimate scales with the work: a longer run is a longer wait.
    const simlab::RunSummary longer = simlab::demoSummary(0xB4C5EEDULL, 50000, BetPolicyId::Flat);
    CHECK(rowFor(resultRows(longer), "realtime")->value != realtime->value);
    CHECK(rowFor(resultRows(longer), "hands")->value == std::to_string(longer.hands));
}

// ---------------------------------------------------------------------------
// 4. The four headline numbers are each a row.
// ---------------------------------------------------------------------------
TEST_CASE("SimLab surface: realised edge, risk of ruin, expected time to double and the "
          "variance band are each a row",
          "[SimLab][Surface][Headline]")
{
    const simlab::RunSummary s = simlab::demoSummary(0xB4C5EEDULL, 10000, BetPolicyId::Kelly);
    const std::vector<simlab::Row> rows = simlab::resultRows(s);

    for (const std::string key : {"edge", "riskofruin", "timetodouble", "variance"})
    {
        const simlab::Row* r = rowFor(rows, key);
        REQUIRE(r != nullptr);
        CHECK_FALSE(r->label.empty());
        CHECK_FALSE(r->value.empty());
    }

    // The values come from the summary, formatted once.
    CHECK(rowFor(rows, "edge")->value.find('%') != std::string::npos);
    CHECK(rowFor(rows, "riskofruin")->value.find('%') != std::string::npos);
    CHECK(rowFor(rows, "variance")->value.find('%') != std::string::npos);

    // The band is a real interval: lower percentile <= upper percentile.
    REQUIRE(s.varianceBandLow <= s.varianceBandHigh);
    CHECK(rowFor(rows, "variance")->value ==
          simlab::formatPercent(s.varianceBandLow) + " to " + simlab::formatPercent(s.varianceBandHigh));
}

// ---------------------------------------------------------------------------
// 5. The convergence series is the plot's ONLY source, sampled every k hands.
// ---------------------------------------------------------------------------
TEST_CASE("SimLab surface: the convergence series is the plot's only source",
          "[SimLab][Surface][Plot]")
{
    const simlab::RunSummary s = simlab::demoSummary(0xB4C5EEDULL, 4000, BetPolicyId::Flat);
    const std::vector<double> series = simlab::convergenceSeries(s);

    REQUIRE_FALSE(series.empty());
    // The renderer feeds THIS vector to chart::polyline; nothing else reaches the plot.
    CHECK(series == s.convergence);
    // Sampled every k hands, so the plot survives a resize by having fewer points, not by lying.
    REQUIRE(s.sampleStride >= 1u);
    REQUIRE(series.size() == (s.hands + s.sampleStride - 1u) / s.sampleStride);

    // The series is the bankroll curve: it starts at the first hand's outcome and ends at the
    // net AT THE LAST SAMPLED HAND — the plot's last point is the run's last reported point,
    // not a value the plot never drew.
    REQUIRE(series.size() >= 2u);
    CHECK(series.front() == static_cast<double>(s.convergenceFront));
    CHECK(series.back() == static_cast<double>(s.convergenceBack));

    // The variance band is the second series the plot shades, and it is the same length.
    const std::vector<double> band = simlab::bandSeries(s);
    CHECK(band.size() == series.size());

    // A flat series must be detectable so the renderer can skip the curve (chart::isFlat guard).
    const simlab::RunSummary flat = simlab::demoSummary(0xB4C5EEDULL, 1, BetPolicyId::Flat);
    CHECK(simlab::convergenceSeries(flat).size() <= 1u);
}

// ---------------------------------------------------------------------------
// 6. U13: every string that can reach sf::Text is SFML-safe ASCII.
// ---------------------------------------------------------------------------
TEST_CASE("SimLab surface: every results string is SFML-safe ASCII", "[SimLab][Surface][U13]")
{
    const simlab::RunSummary s = simlab::demoSummary(0xB4C5EEDULL, 3000, BetPolicyId::RekoRamp);

    for (const simlab::Row& r : simlab::resultRows(s))
    {
        REQUIRE(PresentationLayout::isSfmlSafeAscii(r.key));
        REQUIRE(PresentationLayout::isSfmlSafeAscii(r.label));
        REQUIRE(PresentationLayout::isSfmlSafeAscii(r.value));
    }
    REQUIRE(PresentationLayout::isSfmlSafeAscii(simlab::seedLine(s)));
    REQUIRE(PresentationLayout::isSfmlSafeAscii(simlab::realTimeLine(s)));
    REQUIRE(PresentationLayout::isSfmlSafeAscii(simlab::headerLine(s)));
    for (const simlab::Slot& slot : simlab::rowGeometry())
        REQUIRE(PresentationLayout::isSfmlSafeAscii(slot.key));
}

// ---------------------------------------------------------------------------
// 7. The Lab is a MODE, appended, and the menu reaches it.
// ---------------------------------------------------------------------------
TEST_CASE("SimLab surface: the Lab is a mode, appended, and the menu reaches it",
          "[SimLab][Surface][Mode]")
{
    // Appended, never inserted: Simulation is the LAST AppMode and SimulationLab the last MenuOption.
    CHECK(static_cast<int>(AppMode::Simulation) ==
          static_cast<int>(AppMode::ReplayFork) + 1);
    CHECK(static_cast<int>(MenuOption::SimulationLab) ==
          static_cast<int>(MenuOption::LoadShoeCode) + 1);

    // The menu table ENDS with the Lab row, and the row is keyed for the harness.
    const auto& items = mainMenuItems();
    REQUIRE(items.size() == 12u);
    REQUIRE(items.back().option == MenuOption::SimulationLab);
    REQUIRE(items.back().y > items[items.size() - 2u].y);   // the table stays ordered downward
    CHECK(std::string(layoutdump::menuOptionName(MenuOption::SimulationLab)) == "SimulationLab");

    // Entering the Lab sets persistsProgress() false BEFORE anything runs — the gate is the whole
    // predicate, not a per-path conditional (rule 5).
    test_support::IsolatedHome home("simlab_mode");
    Game game(true);
    game.startTestRound();
    REQUIRE(game.persistsProgress());

    game.startSimulationLabSession(200, 4, BetPolicyId::Flat, 1000);
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Running);
    REQUIRE_FALSE(game.persistsProgress());

    // update() in that mode advances the Lab's OWN progress and returns before RoundEngine, so
    // the live round is untouched.
    const RoundState liveRound = game.roundStateForTest();
    const std::size_t pollsBefore = game.simulationLabPollsForTest();
    game.update(0.016f);
    game.update(0.016f);
    CHECK(game.simulationLabPollsForTest() == pollsBefore + 2u);
    REQUIRE(game.getAppModeForTest() == AppMode::Simulation);
    REQUIRE(game.roundStateForTest() == liveRound);

    // The menu reaches the row: Up from the first row wraps to the LAST row of the table, which
    // is the Lab (the row is appended, so navigation reaches it by index, not by a switch entry).
    Game fromMenu(true);
    InputHandler input(fromMenu);
    fromMenu.setMenuSelectionForTest(MenuOption::PlayGame);
    input.navigateMenu(false); // Up -> wraps to last
    REQUIRE(fromMenu.menuSelectionForTest() == MenuOption::SimulationLab);

    // The refusal is recorded by name: a Lab cannot start while a Daily is active.
    Game busy(true);
    busy.startDailySession("2026-11-20", false);
    busy.startSimulationLabSession(100, 4, BetPolicyId::Flat, 500);
    // The refusal is recorded BY NAME — compare the string, not the pointer (the same
    // shape tests/test_replay_fork_mode.cpp uses for replayForkRefusalForTest()).
    CHECK(std::string(busy.simulationLabRefusalForTest()) == "daily-active");
    REQUIRE(busy.getAppModeForTest() != AppMode::Simulation);
    REQUIRE(busy.persistsProgress());
}

// ---------------------------------------------------------------------------
// 8. Rule 5's mandatory test: a Lab run leaves the saved profile byte-identical.
//    test_persists_progress's three-phase shape: a real write first, then the Lab writes
//    nothing, then the gate is reversible.
// ---------------------------------------------------------------------------
TEST_CASE("SimLab surface: a Lab run leaves the saved profile byte-identical",
          "[SimLab][Surface][Persists]")
{
    test_support::IsolatedHome home("simlab_bytes");
    const std::filesystem::path profilePath = home.profilePath();

    Game game(true);

    // Phase 1 — ordinary play, so a real career file exists with rounds in it.
    seat_persisting_human(game);
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    REQUIRE(game.testPlayer(0).saveWriteCount >= 1);
    REQUIRE(std::filesystem::exists(profilePath));
    const std::string before = readWholeFile(profilePath);
    REQUIRE_FALSE(before.empty());
    const int writesBefore = game.testPlayer(0).saveWriteCount;

    // Phase 2 — the identical play, marked non-persisting by the Lab's own entry point.
    // Crosses the autosave cadence, a shoe boundary and the exit choke point: every write path
    // the game owns. The Lab sets the gate BEFORE anything runs, so nothing here is conditional.
    game.startSimulationLabSession(400, 6, BetPolicyId::Kelly, 500);
    CHECK_FALSE(game.persistsProgress());
    drive_rounds(game, 12);
    game.startNewShoeWithSeedForTest(0xC0FFEEULL);
    test_support::seed_deck(game, neutral_shoe());
    drive_rounds(game, 6);
    game.finishSimulationLabSession();
    game.persistOnExit();
    CHECK(game.testPlayer(0).saveWriteCount == writesBefore);
    CHECK(readWholeFile(profilePath) == before);

    // Phase 3 — the gate is reversible: the next ordinary session writes again.
    game.setPersistsProgress(true);
    REQUIRE(game.persistsProgress());
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    CHECK(game.testPlayer(0).saveWriteCount > writesBefore);
    CHECK(readWholeFile(profilePath) != before);
}


// ---------------------------------------------------------------------------
// 9. Results are EPHEMERAL: no run is stored, so the profile bytes are unchanged.
// ---------------------------------------------------------------------------
TEST_CASE("SimLab surface: results are ephemeral", "[SimLab][Surface][Ephemeral]")
{
    test_support::IsolatedHome home("simlab_ephemeral");
    const std::filesystem::path profilePath = home.profilePath();

    Game game(true);
    seat_persisting_human(game);
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    REQUIRE(std::filesystem::exists(profilePath));
    const std::string before = readWholeFile(profilePath);
    REQUIRE_FALSE(before.empty());

    // A COMPLETED run: setup -> progress -> results, then back to the menu. Nothing is stored.
    game.startSimulationLabSession(120, 4, BetPolicyId::Flat, 250);
    int polls = 0;
    while (game.simulationLabPhaseForTest() != simlab::Phase::Results && polls < 500)
    {
        game.update(0.05f);
        ++polls;
    }
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Results);
    CHECK(game.simulationLabSummaryForTest().hands == 120u);
    CHECK(readWholeFile(profilePath) == before);

    // The profile has no place for a run: no `simulations` array was widened into the schema.
    CHECK(readWholeFile(profilePath).find("simulations") == std::string::npos);

    // Leaving the Lab returns to the menu and restores the gate.
    game.exitSimulationLabSession();
    REQUIRE(game.getAppModeForTest() == AppMode::MainMenu);
    REQUIRE(game.persistsProgress());
    CHECK(readWholeFile(profilePath) == before);
}

// ---------------------------------------------------------------------------
// 10. A5's mandatory test for this screen: no overlapping result rows. The rows are
//     drawn at simlab::kResultRowFontPt SCALED by worldH / kDesignWorldHeight, and the
//     pitch comes from the same helper, so the headless assertion is the drawn-rect
//     form: consecutive result-row slots must be >= (font height + clearance) world px
//     apart at the default world AND at the squashed ones. The old table packed 12 rows
//     into 0.62–0.86 — an 18 px pitch under 18 pt text — and this is the case that
//     would have caught it.
// ---------------------------------------------------------------------------
TEST_CASE("SimLab surface: no overlapping result rows at any world size",
          "[SimLab][Surface][Overlap][A5]")
{
    // The result-row keys in the order the screen draws them — the same list resultRows()
    // emits, read from the helper rather than typed here, so the case follows a new row.
    const simlab::RunSummary s = simlab::demoSummary(0xB4C5EEDULL, 100, BetPolicyId::Flat);
    std::vector<std::string> keys;
    for (const simlab::Row& r : simlab::resultRows(s))
        keys.push_back(r.key);
    REQUIRE_FALSE(keys.empty());

    // D2b — the rows are TWO COLUMNS, so "adjacent" is per column: the y of a row in
    // column 1 is not below the y of a row in column 2, it is beside it. Group the
    // keys by the x the surface resolves for them — the column is layout, and the
    // surface's slotXAt() is the only way to name it — then assert the pitch floor
    // WITHIN a column and every band inside the world.
    const std::vector<float> worldHeights = {900.f, 800.f, 560.f};

    for (const float worldH : worldHeights)
    {
        const float worldW = worldH * 16.f / 9.f;
        const float scale = worldH / PresentationLayout::kDesignWorldHeight;
        const float rowHeight = simlab::kResultRowFontHeight * scale;
        const float minimumGap = rowHeight + simlab::kResultRowClearance * scale;

        // Group the keys by the x they resolve to: same x == same column.
        std::map<float, std::vector<std::string>> columns;
        for (const std::string& key : keys)
        {
            const float x = simlab::slotXAt(key, worldW);
            REQUIRE(x >= 0.f);
            columns[x].push_back(key);
        }
        REQUIRE(columns.size() >= 2u);

        for (const auto& column : columns)
        {
            float previousY = -1.f;
            for (const std::string& key : column.second)
            {
                const float y = simlab::slotYAt(key, worldH);
                REQUIRE(y >= 0.f);
                // The whole set lies inside the world.
                REQUIRE(y - rowHeight / 2.f >= 0.f);
                REQUIRE(y + rowHeight / 2.f <= worldH);
                if (previousY >= 0.f)
                    REQUIRE(y - previousY >= minimumGap);
                previousY = y;
            }
        }

        // The plot frame stays ABOVE the first row of EVERY column — the frame is
        // full-width, so a row in either column may not walk into it.
        const simlab::PlotFrame pf = simlab::plotFrame();
        for (const auto& column : columns)
        {
            float topMost = worldH;
            for (const std::string& key : column.second)
                topMost = std::min(topMost, simlab::slotYAt(key, worldH));
            REQUIRE(pf.bottomFrac * worldH <= topMost - rowHeight / 2.f);
        }
        // The frame itself is inside the world and below the header.
        REQUIRE(pf.topFrac * worldH >= 0.f);
        REQUIRE(pf.bottomFrac * worldH <= worldH);
    }
}

// ---------------------------------------------------------------------------
// C2a — the results rows in WORLD UNITS, and Enter that re-runs.
//
// The cases below are the C2a pair: the row pitch is a MEASURED line box in world
// units (the A5 case above scales the font with the world, which is why it never
// saw the defect), and the results screen's Enter actually re-runs. The pitch
// floor is the UNSCALED 14 pt line box plus the surface's own clearance — 22
// world units — so a pitch that is a fraction of the world eventually touches the
// row below it, which is exactly what the shipped table does.
// ---------------------------------------------------------------------------

// The result-row keys in draw order, read from the surface rather than typed, so
// a new row cannot quietly escape the cases below.
static std::vector<std::string> resultKeys()
{
    const simlab::RunSummary s = simlab::demoSummary(0xB4C5EEDULL, 100, BetPolicyId::Flat);
    std::vector<std::string> keys;
    for (const simlab::Row& r : simlab::resultRows(s))
        keys.push_back(r.key);
    return keys;
}

// A row's drawn band: centred on the slot the screen draws at, as tall as the
// measured line box. This is the shape the renderer's sf::Text occupies, so
// overlapping bands is the headless form of "the strings touch on screen".
static sf::Rect<float> bandAt(float worldCx, float centreY, float worldW, float lineHeight)
{
    return PresentationLayout::rowRect(worldCx, centreY, worldW, lineHeight / 2.f);
}

// D2b — the rows are TWO COLUMNS, so a pair's floor is derived from the two rows'
// MEASURED line boxes plus the surface's clearance: 0.5 * (own + next) + 2, i.e.
// 22 between two 14 pt rows and 27 across a seed pair. Never a constant a smaller
// window outruns, and never a fraction of the world.
static float pairPitchFloor(const std::string& a, const std::string& b)
{
    const float aHeight = (a == "seed") ? 32.f : 20.f;
    const float bHeight = (b == "seed") ? 32.f : 20.f;
    return 0.5f * (aHeight + bHeight) + simlab::kResultRowClearance;
}

// The column a key belongs to, named through the surface's own x seam — the
// column index is layout, so this is the only honest way to group the rows.
static std::map<float, std::vector<std::string>> columnsOf(float worldW,
                                                           const std::vector<std::string>& keys)
{
    std::map<float, std::vector<std::string>> columns;
    for (const std::string& key : keys)
        columns[simlab::slotXAt(key, worldW)].push_back(key);
    return columns;
}

TEST_CASE("SimLab:layout: the results rows keep a measured pitch at 1280x720",
          "[SimLab][Layout]")
{
    const float worldW = 1280.f;
    const float worldH = 720.f;
    const std::vector<std::string> keys = resultKeys();
    REQUIRE_FALSE(keys.empty());

    // The floor: each row's MEASURED line box (the app's own font is 1.362 * pt, so
    // 14 pt is 20 world units rounded up and the 22 pt seed line's band is 32) plus
    // the surface's clearance. This is a WORLD-UNIT floor, never a fraction of the
    // world — the A5 case above scales the font with the world, which is why it
    // never saw the defect.
    const float rowLineHeight = 20.f;
    const float seedLineHeight = 32.f;

    // D2b — the rows are TWO COLUMNS: adjacency is PER COLUMN and a band is as
    // wide as the column it belongs to, centred on the x the surface resolves.
    const std::map<float, std::vector<std::string>> columns = columnsOf(worldW, keys);
    REQUIRE(columns.size() >= 2u);

    for (const auto& column : columns)
    {
        const float columnCentreX = column.first;
        const float columnWidth = (worldW * 0.80f) / static_cast<float>(columns.size());
        for (const std::string& key : column.second)
        {
            const float y = simlab::slotYAt(key, worldH);
            REQUIRE(y >= 0.f);
            const float lineHeight = (key == "seed") ? seedLineHeight : rowLineHeight;
            // The whole row lies inside the world.
            REQUIRE(y - lineHeight / 2.f >= 0.f);
            REQUIRE(y + lineHeight / 2.f <= worldH);
            // The band lies inside its column — a row cannot run into the next
            // column's label.
            const sf::Rect<float> band = PresentationLayout::rowRect(
                columnCentreX, y, columnWidth, lineHeight / 2.f);
            REQUIRE(PresentationLayout::rectInside(
                band,
                sf::Rect<float>(sf::Vector2f(columnCentreX - columnWidth / 2.f, 0.f),
                                sf::Vector2f(columnWidth, worldH))));
        }
        // Adjacency is PER COLUMN: consecutive rows of the SAME column must clear
        // the pair's measured floor.
        for (std::size_t i = 1; i < column.second.size(); ++i)
        {
            const std::string prev = column.second[i - 1];
            const std::string cur = column.second[i];
            const float dy = simlab::slotYAt(cur, worldH) - simlab::slotYAt(prev, worldH);
            CHECK(dy >= 0.f);
            REQUIRE(dy >= pairPitchFloor(prev, cur));
        }
    }

    // The pitch the table implies, named so the failure says what it is. Both keys
    // are in the same column, so this is a within-column pair.
    REQUIRE(simlab::slotXAt(keys[0], worldW) == simlab::slotXAt(keys[1], worldW));
    const float pitch = simlab::slotYAt(keys[1], worldH) - simlab::slotYAt(keys[0], worldH);
    CHECK(pitch >= pairPitchFloor(keys[0], keys[1]));
}


TEST_CASE("SimLab:layout: the results rows keep a measured pitch at 1024x640",
          "[SimLab][Layout]")
{
    const float worldW = 1024.f;
    const float worldH = 640.f;
    const std::vector<std::string> keys = resultKeys();
    REQUIRE_FALSE(keys.empty());

    // The floor: each row's MEASURED line box plus the surface's clearance — a
    // WORLD-UNIT floor, never a fraction of the world, so the squashed window the
    // shipped table broke at cannot outrun it.
    const float rowLineHeight = 20.f;
    const float seedLineHeight = 32.f;

    // D2b — the rows are TWO COLUMNS: adjacency is PER COLUMN and a band is as
    // wide as the column it belongs to, centred on the x the surface resolves.
    const std::map<float, std::vector<std::string>> columns = columnsOf(worldW, keys);
    REQUIRE(columns.size() >= 2u);

    for (const auto& column : columns)
    {
        const float columnCentreX = column.first;
        const float columnWidth = (worldW * 0.80f) / static_cast<float>(columns.size());
        for (const std::string& key : column.second)
        {
            const float y = simlab::slotYAt(key, worldH);
            REQUIRE(y >= 0.f);
            const float lineHeight = (key == "seed") ? seedLineHeight : rowLineHeight;
            // The whole row lies inside the world.
            REQUIRE(y - lineHeight / 2.f >= 0.f);
            REQUIRE(y + lineHeight / 2.f <= worldH);
            // The band lies inside its column — a row cannot run into the next
            // column's label.
            const sf::Rect<float> band = PresentationLayout::rowRect(
                columnCentreX, y, columnWidth, lineHeight / 2.f);
            REQUIRE(PresentationLayout::rectInside(
                band,
                sf::Rect<float>(sf::Vector2f(columnCentreX - columnWidth / 2.f, 0.f),
                                sf::Vector2f(columnWidth, worldH))));
        }
        // Adjacency is PER COLUMN: consecutive rows of the SAME column must clear
        // the pair's measured floor.
        for (std::size_t i = 1; i < column.second.size(); ++i)
        {
            const std::string prev = column.second[i - 1];
            const std::string cur = column.second[i];
            const float dy = simlab::slotYAt(cur, worldH) - simlab::slotYAt(prev, worldH);
            CHECK(dy >= 0.f);
            REQUIRE(dy >= pairPitchFloor(prev, cur));
        }
    }

    // The pitch the table implies, named so the failure says what it is. Both keys
    // are in the same column, so this is a within-column pair.
    REQUIRE(simlab::slotXAt(keys[0], worldW) == simlab::slotXAt(keys[1], worldW));
    const float pitch = simlab::slotYAt(keys[1], worldH) - simlab::slotYAt(keys[0], worldH);
    CHECK(pitch >= pairPitchFloor(keys[0], keys[1]));
}

TEST_CASE("SimLab:layout: no band touches the plot frame, the seed row, the setup rows or the footer",
          "[SimLab][Layout]")
{
    const std::vector<std::string> keys = resultKeys();
    REQUIRE_FALSE(keys.empty());
    const std::vector<float> worldHeights = {720.f, 640.f};

    for (const float worldH : worldHeights)
    {
        const float worldW = worldH * 16.f / 9.f;
        const float cx = worldW / 2.f;
        const simlab::PlotFrame pf = simlab::plotFrame();

        // The plot frame's band, from the model — the same numbers simlab::plotFrame()
        // returns, asserted here so the draw site and the model cannot separate.
        const sf::Rect<float> plotBand(sf::Vector2f(worldW * 0.10f, pf.topFrac * worldH),
                                       sf::Vector2f(worldW * 0.80f,
                                                    (pf.bottomFrac - pf.topFrac) * worldH));

        // The footer hint's band — the string the screen draws at 0.92 * worldH, 14 pt.
        const float footerLineHeight = 20.f;
        const float footerY = 0.92f * worldH;
        const sf::Rect<float> footerBand(sf::Vector2f(worldW * 0.10f,
                                                      footerY - footerLineHeight / 2.f),
                                         sf::Vector2f(worldW * 0.80f, footerLineHeight));

        // The seed line is drawn at 22 pt, so its band is taller than a row's.
        const float seedLineHeight = 30.f;
        const float seedY = simlab::slotYAt("seed", worldH);

        // D2b — the rows are TWO COLUMNS, so every band is as wide as the COLUMN it
        // belongs to and centred on the x the surface resolves: a full-width band
        // would read as an overlap with a row that is beside it, not under it.
        const std::map<float, std::vector<std::string>> columns = columnsOf(worldW, keys);
        REQUIRE(columns.size() >= 2u);
        const float columnWidth = (worldW * 0.80f) / static_cast<float>(columns.size());

        // The seed line's band lives in the seed row's column, at the seed row's x.
        const float seedX = simlab::slotXAt("seed", worldW);
        REQUIRE(seedX >= 0.f);
        const sf::Rect<float> seedBand(sf::Vector2f(seedX - columnWidth / 2.f,
                                                    seedY - seedLineHeight / 2.f),
                                       sf::Vector2f(columnWidth, seedLineHeight));

        // The Setup screen's band, read from the model's REPORTED bottom — the
        // results stack no longer reserves it (it is a different screen), so the
        // model names where it ends and this case still forbids walking into it.
        const PresentationLayout::SimLabResultsLayout model =
            PresentationLayout::simLabResultsLayout(worldW, worldH, static_cast<int>(keys.size()));
        REQUIRE(model.fits);
        const sf::Rect<float> setupBandRect(
            sf::Vector2f(worldW * 0.10f, model.setupTopY),
            sf::Vector2f(worldW * 0.80f,
                         model.setupBandBottom - model.setupTopY));

        for (const std::string& key : keys)
        {
            const float y = simlab::slotYAt(key, worldH);
            const float x = simlab::slotXAt(key, worldW);
            REQUIRE(y >= 0.f);
            REQUIRE(x >= 0.f);
            const float lineHeight = (key == "seed") ? seedLineHeight : 20.f;
            const sf::Rect<float> row = bandAt(x, y, columnWidth, lineHeight);

            REQUIRE_FALSE(PresentationLayout::rectsOverlap(row, plotBand));
            REQUIRE_FALSE(PresentationLayout::rectsOverlap(row, footerBand));
            if (key != "seed")
                REQUIRE_FALSE(PresentationLayout::rectsOverlap(row, seedBand));
            REQUIRE_FALSE(PresentationLayout::rectsOverlap(row, setupBandRect));

            // The setup rows live on the setup screen, but the results screen still
            // forbids a results row walking into any of them.
            for (const simlab::SetupRow& setup : simlab::setupRows())
            {
                const float sy = simlab::setupRowYAt(setup.key, worldH);
                if (sy < 0.f)
                    continue;
                const sf::Rect<float> setupRow = bandAt(cx, sy, worldW, 20.f);
                REQUIRE_FALSE(PresentationLayout::rectsOverlap(row, setupRow));
            }
        }

        // The rows sit below the plot and above the footer, in order — for EVERY
        // column, since the plot frame is full-width.
        float topMost = worldH;
        float bottomMost = 0.f;
        for (const std::string& key : keys)
        {
            const float y = simlab::slotYAt(key, worldH);
            topMost = std::min(topMost, y);
            bottomMost = std::max(bottomMost, y);
        }
        REQUIRE(pf.bottomFrac * worldH <= topMost - 20.f / 2.f);
        REQUIRE(bottomMost + 20.f / 2.f <= footerY - 12.f);
    }
}

TEST_CASE("SimLab:layout: the drawn row table is simLabResultsLayout (one source of truth)",
          "[SimLab][Layout]")
{
    using Catch::Approx;   // the same recipe tests/test_layout_dump.cpp uses
    // The table the renderer, --print-layout and this TU index is the model's output,
    // not a second set of numbers: every result-row slot equals the model's centre and
    // the plot frame equals the model's plot rect.
    const int count = static_cast<int>(resultKeys().size());
    const PresentationLayout::SimLabResultsLayout L =
        PresentationLayout::simLabResultsLayout(1600.f, PresentationLayout::kDesignWorldHeight, count);
    REQUIRE(L.fits);

    const std::vector<std::string> keys = resultKeys();
    for (int i = 0; i < count; ++i)
    {
        const float modelCentre = L.rowCentres[static_cast<std::size_t>(i)];
        const float tableY = simlab::slotYAt(keys[static_cast<std::size_t>(i)],
                                             PresentationLayout::kDesignWorldHeight);
        REQUIRE(tableY >= 0.f);
        REQUIRE(tableY == Approx(modelCentre).margin(0.01f));
    }

    const simlab::PlotFrame pf = simlab::plotFrame();
    REQUIRE(pf.topFrac * PresentationLayout::kDesignWorldHeight ==
            Approx(L.plotTop).margin(0.01f));
    REQUIRE(pf.bottomFrac * PresentationLayout::kDesignWorldHeight ==
            Approx(L.plotBottom).margin(0.01f));
    REQUIRE(L.seedY == Approx(simlab::slotYAt("seed", PresentationLayout::kDesignWorldHeight))
                          .margin(0.01f));
}

TEST_CASE("SimLab:layout: every results string is ASCII-safe", "[SimLab][Layout]")
{
    const simlab::RunSummary s = simlab::demoSummary(0xB4C5EEDULL, 2000, BetPolicyId::Kelly);
    for (const simlab::Row& r : simlab::resultRows(s))
    {
        REQUIRE(PresentationLayout::isSfmlSafeAscii(r.key));
        REQUIRE(PresentationLayout::isSfmlSafeAscii(r.label));
        REQUIRE(PresentationLayout::isSfmlSafeAscii(r.value));
    }
    REQUIRE(PresentationLayout::isSfmlSafeAscii(simlab::seedLine(s)));
    REQUIRE(PresentationLayout::isSfmlSafeAscii(simlab::realTimeLine(s)));
    REQUIRE(PresentationLayout::isSfmlSafeAscii(simlab::headerLine(s)));
    for (const simlab::SetupRow& row : simlab::setupRows())
        REQUIRE(PresentationLayout::isSfmlSafeAscii(row.label));
}

// ---------------------------------------------------------------------------
// C2a's second half: the results screen's Enter re-runs the SAME seeded run.
// The screen already promises it ("Enter: run it again"); the code never did it.
// ---------------------------------------------------------------------------

static sf::Event keyEvent(sf::Keyboard::Key code)
{
    sf::Event::KeyPressed kp;
    kp.code = code;
    return sf::Event(kp);
}

TEST_CASE("SimLab:rerun: Enter on the results screen starts a second run with the same setup",
          "[SimLab][Rerun]")
{
    Game game(true);
    InputHandler input(game);

    game.startSimulationLabSession(120, 4, BetPolicyId::Kelly, 250);
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Running);
    game.finishSimulationLabSession();
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Results);

    // The setup survives: the re-run must not zero it (exitSimulationLabSession does).
    const std::size_t hands = game.simulationLabHandsForTest();
    const int decks = game.simulationLabDecksForTest();
    const int bankroll = game.simulationLabBankrollForTest();
    const BetPolicyId policy = game.simulationLabPolicyForTest();

    input.processSimulationEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Running);
    REQUIRE(game.simulationLabHandsForTest() == hands);
    REQUIRE(game.simulationLabDecksForTest() == decks);
    REQUIRE(game.simulationLabBankrollForTest() == bankroll);
    REQUIRE(game.simulationLabPolicyForTest() == policy);
    REQUIRE(game.simulationLabPollsForTest() == 0u);   // the re-run starts from zero work
    REQUIRE(game.getAppModeForTest() == AppMode::Simulation);
    REQUIRE_FALSE(game.persistsProgress());

    // The run completes through the mode's own poll, and the second run is a run.
    int polls = 0;
    while (game.simulationLabPhaseForTest() != simlab::Phase::Results && polls < 500)
    {
        game.update(0.05f);
        ++polls;
    }
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Results);
    REQUIRE(game.simulationLabSummaryForTest().hands == hands);
    REQUIRE(polls > 0);
}

TEST_CASE("SimLab:rerun: the re-run leaves the saved profile byte-identical", "[SimLab][Rerun]")
{
    test_support::IsolatedHome home("simlab_rerun_bytes");
    const std::filesystem::path profilePath = home.profilePath();

    Game game(true);
    InputHandler input(game);

    // Phase 1 — ordinary play, so a real career file exists with rounds in it.
    seat_persisting_human(game);
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    REQUIRE(game.testPlayer(0).saveWriteCount >= 1);
    REQUIRE(std::filesystem::exists(profilePath));
    const std::string before = readWholeFile(profilePath);
    REQUIRE_FALSE(before.empty());
    const int writesBefore = game.testPlayer(0).saveWriteCount;

    // Phase 2 — a run, a re-run, and a second re-run. The gate is set by the ONE
    // session starter on every entry, so no write path runs while the Lab is open.
    game.startSimulationLabSession(120, 4, BetPolicyId::Flat, 250);
    CHECK_FALSE(game.persistsProgress());
    game.finishSimulationLabSession();
    input.processSimulationEvents(keyEvent(sf::Keyboard::Key::Enter));
    // The re-run must actually start — today Enter is swallowed on the results screen.
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Running);
    game.finishSimulationLabSession();
    CHECK_FALSE(game.persistsProgress());
    input.processSimulationEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Running);
    game.finishSimulationLabSession();
    CHECK_FALSE(game.persistsProgress());
    drive_rounds(game, 12);
    game.startNewShoeWithSeedForTest(0xC0FFEEULL);
    // B18/B20: a test that crosses a shoe boundary re-seeds the deck afterwards.
    test_support::seed_deck(game, neutral_shoe());
    game.persistOnExit();
    CHECK(game.testPlayer(0).saveWriteCount == writesBefore);
    CHECK(readWholeFile(profilePath) == before);
    CHECK(readWholeFile(profilePath).find("simulations") == std::string::npos);

    // Phase 3 — the gate is reversible: the next ordinary session writes again.
    game.setPersistsProgress(true);
    REQUIRE(game.persistsProgress());
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    CHECK(game.testPlayer(0).saveWriteCount > writesBefore);
    CHECK(readWholeFile(profilePath) != before);
}


// ---------------------------------------------------------------------------
// D2a — the same-seed re-run is DELETED (DECISIONS_07.md D2a-1: "re-running the
// same shoe never gives us a different result"). Enter on the results screen now
// means the SAME settings with a NEW seed, and the seed is minted as baseSeed +
// runIndex so a session's runs are a reproducible SERIES. These six cases are the
// item's red-first proof: they do not compile today (no simlab::resultsFooter, no
// RunSummary::runIndex), and the first one prints two IDENTICAL seeds while red.
// All headless: Game(true), no window, IsolatedHome only where a profile is read.
// ---------------------------------------------------------------------------

TEST_CASE("SimLab:seed: Enter on the results screen starts a run with a NEW seed",
          "[SimLab][Seed]")
{
    Game game(true);
    InputHandler input(game);

    game.startSimulationLabSession(120, 4, BetPolicyId::Kelly, 250);
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Running);
    game.finishSimulationLabSession();
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Results);

    const unsigned long long first = game.simulationLabSummaryForTest().seed;

    input.processSimulationEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Running);
    game.finishSimulationLabSession();
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Results);

    const unsigned long long second = game.simulationLabSummaryForTest().seed;

    // The named red assertion: today simlabSeedFor is a PURE function of an
    // unchanged setup, so first == second and this is red.
    REQUIRE(second != first);
}

TEST_CASE("SimLab:seed: the run counter reproduces run #3 exactly",
          "[SimLab][Seed]")
{
    Game game(true);
    InputHandler input(game);

    // Series one: three runs of the same setup, Enter between each.
    game.startSimulationLabSession(120, 4, BetPolicyId::Kelly, 250);
    game.finishSimulationLabSession();
    const unsigned long long s0 = game.simulationLabSummaryForTest().seed;
    const long long n0 = game.simulationLabSummaryForTest().net;

    input.processSimulationEvents(keyEvent(sf::Keyboard::Key::Enter));
    game.finishSimulationLabSession();
    const unsigned long long s1 = game.simulationLabSummaryForTest().seed;
    const long long n1 = game.simulationLabSummaryForTest().net;
    input.processSimulationEvents(keyEvent(sf::Keyboard::Key::Enter));
    game.finishSimulationLabSession();
    const unsigned long long s2 = game.simulationLabSummaryForTest().seed;
    const long long n2 = game.simulationLabSummaryForTest().net;
    // The measured series is printed into the run's output (the same convention
    // tests/test_simulator.cpp uses for CONVERGENCE), so the report can quote the
    // three seeds and the three nets rather only assert them.
    std::cout << "D2A-SERIES run#1 seed=0x" << std::hex << s0 << " net=" << std::dec << n0
              << " | run#2 seed=0x" << std::hex << s1 << " net=" << std::dec << n1
              << " | run#3 seed=0x" << std::hex << s2 << " net=" << std::dec << n2
              << " | seedLine(run#3)=" << simlab::seedLine(game.simulationLabSummaryForTest())
              << " | runIndex=" << game.simulationLabSummaryForTest().runIndex << "\n";

    // Series two: the SAME setup after leaving the mode. The counter, not a draw,
    // is what makes run #3 re-derivable, so the triple must match exactly.
    game.exitSimulationLabSession();
    game.startSimulationLabSession(120, 4, BetPolicyId::Kelly, 250);
    game.finishSimulationLabSession();
    REQUIRE(game.simulationLabSummaryForTest().seed == s0);
    REQUIRE(game.simulationLabSummaryForTest().net == n0);
    input.processSimulationEvents(keyEvent(sf::Keyboard::Key::Enter));
    game.finishSimulationLabSession();
    REQUIRE(game.simulationLabSummaryForTest().seed == s1);
    REQUIRE(game.simulationLabSummaryForTest().net == n1);
    input.processSimulationEvents(keyEvent(sf::Keyboard::Key::Enter));
    game.finishSimulationLabSession();
    REQUIRE(game.simulationLabSummaryForTest().seed == s2);
    REQUIRE(game.simulationLabSummaryForTest().net == n2);
    REQUIRE(game.simulationLabSummaryForTest().runIndex == 2u);
}

TEST_CASE("SimLab:seed: the same seed reproduces the same summary numbers",
          "[SimLab][Seed]")
{
    // Determinism is PROTECTED, not removed: the mint moves the seed, it does not
    // make a seed stop meaning one shoe.
    const simlab::RunSummary a = simlab::demoSummary(0xB4C5EEDULL, 120, BetPolicyId::Kelly, 250, 4);
    const simlab::RunSummary b = simlab::demoSummary(0xB4C5EEDULL, 120, BetPolicyId::Kelly, 250, 4);

    REQUIRE(a.hands == b.hands);
    REQUIRE(a.net == b.net);
    REQUIRE(a.maxDrawdown == b.maxDrawdown);
}

TEST_CASE("SimLab:seed: the setup survives a re-run and the run number is printed with the result",
          "[SimLab][Seed]")
{
    Game game(true);
    InputHandler input(game);

    game.startSimulationLabSession(120, 4, BetPolicyId::Kelly, 250);
    game.finishSimulationLabSession();
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Results);

    const std::size_t hands = game.simulationLabHandsForTest();
    const int decks = game.simulationLabDecksForTest();
    const int bankroll = game.simulationLabBankrollForTest();
    const BetPolicyId policy = game.simulationLabPolicyForTest();
    const std::string firstSeedText = simlab::formatSeed(game.simulationLabSummaryForTest().seed);

    input.processSimulationEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Running);
    game.finishSimulationLabSession();
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Results);

    // The re-run must NOT go through exitSimulationLabSession() — that zeroes the
    // setup, and a re-run of 0 hands answers nothing.
    REQUIRE(game.simulationLabHandsForTest() == hands);
    REQUIRE(game.simulationLabDecksForTest() == decks);
    REQUIRE(game.simulationLabBankrollForTest() == bankroll);
    REQUIRE(game.simulationLabPolicyForTest() == policy);

    // The summary carries the run number OF THE RESULT SHOWN, never the next run's.
    const simlab::RunSummary& shown = game.simulationLabSummaryForTest();
    REQUIRE(shown.runIndex == 1u);
    const std::string line = simlab::seedLine(shown);
    REQUIRE(line.find("seed #2") != std::string::npos);
    REQUIRE(line.find(firstSeedText) == std::string::npos);
    REQUIRE(line.find(simlab::formatSeed(shown.seed)) != std::string::npos);
}

TEST_CASE("SimLab:seed: the results footer names the new-seed run and never promises a repeat of the same seed",
          "[SimLab][Seed]")
{
    const std::string f = simlab::resultsFooter();

    // The deleted promise must not survive anywhere the player can read.
    REQUIRE(f.find("same seed") == std::string::npos);
    REQUIRE(f.find("Enter") != std::string::npos);
    REQUIRE(f.find("new seed") != std::string::npos);
    // R is NOT bound in the Lab: with the same-seed path gone there is nothing
    // left for it to do, so the footer must not offer it.
    REQUIRE(f.find("R:") == std::string::npos);
    REQUIRE(PresentationLayout::isSfmlSafeAscii(f));
}

TEST_CASE("SimLab:seed: a re-run writes no profile",
          "[SimLab][Seed]")
{
    test_support::IsolatedHome home("simlab_seed_rerun_bytes");
    const std::filesystem::path profilePath = home.profilePath();

    Game game(true);
    InputHandler input(game);

    // Phase 1 — ordinary play, so a real career file exists with rounds in it.
    seat_persisting_human(game);
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    REQUIRE(game.testPlayer(0).saveWriteCount >= 1);
    REQUIRE(std::filesystem::exists(profilePath));
    const std::string before = readWholeFile(profilePath);
    REQUIRE_FALSE(before.empty());
    const int writesBefore = game.testPlayer(0).saveWriteCount;

    // Phase 2 — a run and TWO Enter re-runs. The gate is set by the ONE session
    // starter on every entry, so no write path runs while the Lab is open.
    game.startSimulationLabSession(120, 4, BetPolicyId::Flat, 250);
    CHECK_FALSE(game.persistsProgress());
    game.finishSimulationLabSession();
    input.processSimulationEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Running);
    CHECK_FALSE(game.persistsProgress());
    game.finishSimulationLabSession();
    input.processSimulationEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Running);
    CHECK_FALSE(game.persistsProgress());
    game.finishSimulationLabSession();
    CHECK_FALSE(game.persistsProgress());
    drive_rounds(game, 12);
    game.startNewShoeWithSeedForTest(0xC0FFEEULL);
    // B18/B20: a test that crosses a shoe boundary re-seeds the deck afterwards.
    test_support::seed_deck(game, neutral_shoe());
    game.persistOnExit();
    CHECK(game.testPlayer(0).saveWriteCount == writesBefore);
    CHECK(readWholeFile(profilePath) == before);
    CHECK(readWholeFile(profilePath).find("simulations") == std::string::npos);

    // Phase 3 — the gate is reversible: the next ordinary session writes again.
    game.setPersistsProgress(true);
    REQUIRE(game.persistsProgress());
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    CHECK(game.testPlayer(0).saveWriteCount > writesBefore);
    CHECK(readWholeFile(profilePath) != before);
}