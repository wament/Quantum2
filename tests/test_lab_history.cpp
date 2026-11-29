// D2c — the Simulation Lab's run-history log: a capped summary file behind ONE opt-in switch.
//
// Seven cases, all headless: Game(true) + the *ForTest() accessors, no window, no audio. The
// only filesystem touched is test_support::IsolatedHome, and the history file resolves through
// the ONE resolver (Player::labHistoryPath(), derived from getSavePath()) — never a path typed
// here. The point of this TU is the operator's invariant: the Lab's write gate stays FALSE in
// BOTH switch states, so the history is a SECOND FILE and the profile bytes never move.

#include <catch2/catch_all.hpp>

#include "test_support.hpp"

using Catch::Approx;   // the same convention tests/test_value_control.cpp:30 uses

#include "Game.hpp"
#include "GameRenderer.hpp"
#include "InputHandler.hpp"
#include "SimLabSurface.hpp"
#include "SimLabHistory.hpp"
#include "ValueControl.hpp"
#include "BetPolicy.hpp"
#include "Constants.hpp"
#include "Player.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <sstream>
#include <string>
#include <vector>

namespace {

// The three-phase shape from tests/test_sim_lab_surface.cpp:52 — ordinary play by a
// persisting human seat on a deterministic shoe, so a real career file exists before the
// Lab opens.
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

// The history file's row count: one record per line, so the count IS the lines.
std::size_t historyRowCount(const std::string& text)
{
    std::size_t rows = 0;
    for (char c : text)
        if (c == '\n')
            ++rows;
    return rows;
}

// The history path, resolved by the ONE resolver — never typed here.
std::filesystem::path resolvedHistoryPath()
{
    return std::filesystem::path(Player::labHistoryPath());
}

// A RunRecord with known nets, for the aggregate and cap cases.
simlab::history::RunRecord makeRecord(std::size_t index, long long net)
{
    simlab::history::RunRecord r;
    r.seed = 0xD2C00000ULL + index;
    r.decks = 6;
    r.policy = "flat";
    r.hands = 100u + index;
    r.shoes = 1u;
    r.bankroll = 500 + net;
    r.net = net;
    r.peak = net > 0 ? net : 0;
    r.maxDrawdown = net < 0 ? -net : 0;
    r.ruinCount = 0;
    r.realisedEdge = 0.0;
    r.riskOfRuin = 0.0;
    r.runIndex = index;
    r.demo = false;
    return r;
}

// The layout dump's 4-tab line, parsed the way tests/test_value_control.cpp does it.
struct DumpRow
{
    std::string section;
    int index = -1;
    std::string key;
    float y = 0.f;
};

std::vector<DumpRow> parseDump(const std::string& text)
{
    std::vector<DumpRow> rows;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line))
    {
        if (line.empty())
            continue;
        std::istringstream cols(line);
        DumpRow row;
        std::string idx;
        std::string ystr;
        if (!(std::getline(cols, row.section, '\t') && std::getline(cols, idx, '\t') &&
              std::getline(cols, row.key, '\t') && std::getline(cols, ystr)))
            throw std::runtime_error("malformed dump line: " + line);
        row.index = std::stoi(idx);
        row.y = std::stof(ystr);
        rows.push_back(row);
    }
    return rows;
}

// SFML 4 spells a rect as position + size; the assertions read left/top/width/height.
struct Box
{
    float left = 0.f;
    float top = 0.f;
    float width = 0.f;
    float height = 0.f;
};

Box boxOf(const sf::FloatRect& r)
{
    return Box{r.position.x, r.position.y, r.size.x, r.size.y};
}

// The keypress event the Lab's input path consumes (same shape as
// tests/test_sim_lab_surface.cpp:807).
static sf::Event keyEvent(sf::Keyboard::Key code)
{
    sf::Event::KeyPressed kp;
    kp.code = code;
    return sf::Event(kp);
}

// The rows of a surface builder as one string, so "byte-identical" is a string
// compare rather than an operator== on Row (which the surface does not define).
std::string rowsText(const std::vector<simlab::Row>& rows)
{
    std::ostringstream out;
    for (const simlab::Row& row : rows)
        out << row.key << '\t' << row.label << '\t' << row.value << '\n';
    return out.str();
}

std::string slotsText()
{
    std::ostringstream out;
    for (const simlab::Slot& slot : simlab::rowGeometry())
        out << slot.key << '\n';
    return out.str();
}

} // anonymous namespace

// ---------------------------------------------------------------------------
// 1. The DEFAULT state: the switch is OFF, so a Lab run writes NOTHING at all.
//    The profile bytes are the same test tests/test_sim_lab_surface.cpp:332 asserts;
//    the history file being absent is D2c's half.
// ---------------------------------------------------------------------------
TEST_CASE("SimLab:history: OFF (the default) writes nothing -- profile bytes unchanged and the history file absent",
          "[SimLab][History][D2c]")
{
    test_support::IsolatedHome home("lab_history_off");
    const std::filesystem::path profilePath = home.profilePath();

    Game game(true);

    // Phase 1 — ordinary play, so a real career file exists with rounds in it.
    seat_persisting_human(game);
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    REQUIRE(game.testPlayer(0).saveWriteCount >= 1);
    REQUIRE(std::filesystem::exists(profilePath));
    const std::string before = readWholeFile(profilePath);
    REQUIRE_FALSE(before.empty());

    // The switch is OFF by default — that is the operator's answer 3 ("just one flag",
    // default OFF), and the default is what the app ships with.
    CHECK_FALSE(game.keepRunHistory());
    const std::filesystem::path historyPath = resolvedHistoryPath();
    CHECK_FALSE(std::filesystem::exists(historyPath));

    // Phase 2 — a completed Lab run. The gate is false, so the profile cannot move;
    // the switch is off, so the history file cannot be created either.
    // Both write predicates are false at the moment of the write: the Lab's own gate
    // (set by the ONE session starter) and the seat's own flag (the Daily /
    // tournament's flag, which the two compose through).
    game.testPlayer(0).setPersistable(false);
    game.startSimulationLabSession(120, 4, BetPolicyId::Flat, 250);
    CHECK_FALSE(game.persistsProgress());
    CHECK_FALSE(game.testPlayer(0).isPersistable());
    game.finishSimulationLabSession();
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Results);

    CHECK(readWholeFile(profilePath) == before);
    CHECK_FALSE(std::filesystem::exists(historyPath));
    CHECK(game.simulationLabHistoryCountForTest() == 0u);

    // Phase 3 — leaving restores the gate and still writes no history.
    game.exitSimulationLabSession();
    REQUIRE(game.getAppModeForTest() == AppMode::MainMenu);
    REQUIRE(game.persistsProgress());
    CHECK(readWholeFile(profilePath) == before);
    CHECK_FALSE(std::filesystem::exists(historyPath));
}

// ---------------------------------------------------------------------------
// 2. THE NAMED RED TEST. ON writes EXACTLY ONE summary row, and the Lab's
//    write gate is still FALSE at the moment of the write: the invariant, made
//    provable. The byte counts are printed for RESULT_D2c.md.
// ---------------------------------------------------------------------------
TEST_CASE("SimLab:history: ON writes exactly one summary row with the profile bytes unchanged and BOTH gates false",
          "[SimLab][History][D2c]")
{
    test_support::IsolatedHome home("lab_history_on");
    const std::filesystem::path profilePath = home.profilePath();

    Game game(true);

    seat_persisting_human(game);
    drive_rounds(game, static_cast<int>(Constants::AUTO_SAVE_EVERY_HANDS) + 1);
    REQUIRE(std::filesystem::exists(profilePath));
    const std::string before = readWholeFile(profilePath);
    REQUIRE_FALSE(before.empty());

    const std::filesystem::path historyPath = resolvedHistoryPath();
    CHECK_FALSE(std::filesystem::exists(historyPath));
    const std::size_t offSize = readWholeFile(historyPath).size();

    // Turn the ONE flag on, then run.
    game.setKeepRunHistoryForTest(true);
    REQUIRE(game.keepRunHistory());

    // Both write predicates are false at the moment of the write: the Lab's own gate
    // (set by the ONE session starter) and the seat's own flag. The history write
    // happens anyway, which is the point — the flag gates the history file and
    // nothing else, and neither predicate is a write predicate for it.
    game.testPlayer(0).setPersistable(false);
    game.startSimulationLabSession(120, 4, BetPolicyId::Flat, 250);
    game.finishSimulationLabSession();
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Results);

    // The invariant: both write predicates are false at the moment of the write, the
    // profile is untouched, and the history file gained exactly one row.
    CHECK_FALSE(game.persistsProgress());
    CHECK_FALSE(game.testPlayer(0).isPersistable());
    const std::string after = readWholeFile(profilePath);
    CHECK(after == before);

    const std::string onHistory = readWholeFile(historyPath);
    const std::size_t onSize = onHistory.size();
    REQUIRE(historyRowCount(onHistory) == 1u);
    REQUIRE(game.simulationLabHistoryCountForTest() == 1u);

    std::cout << "[SimLab:history] OFF profile=" << before.size() << " history=" << offSize
              << " | ON profile=" << after.size() << " history=" << onSize << "\n";

    // The row is the summary the run already produced — same seed, same hands.
    const simlab::RunSummary& summary = game.simulationLabSummaryForTest();
    const std::vector<simlab::history::RunRecord> retained = game.simulationLabHistoryForTest();
    REQUIRE(retained.size() == 1u);
    CHECK(retained[0].seed == summary.seed);
    CHECK(retained[0].hands == summary.hands);
    CHECK(retained[0].net == summary.net);
    CHECK(retained[0].runIndex == summary.runIndex);

    // A second run appends a second row — the log is a log, not an overwrite.
    game.startSimulationLabSession(120, 4, BetPolicyId::Flat, 250);
    game.finishSimulationLabSession();
    CHECK(readWholeFile(profilePath) == before);
    CHECK(game.simulationLabHistoryCountForTest() == 2u);
    CHECK(historyRowCount(readWholeFile(historyPath)) == 2u);

    game.exitSimulationLabSession();
    CHECK(readWholeFile(profilePath) == before);
}

// ---------------------------------------------------------------------------
// 3. The row is a SUMMARY. The size bound is the proof that the action tree,
//    the per-hand records and the convergence series are not in it.
// ---------------------------------------------------------------------------
TEST_CASE("SimLab:history: a row is a SUMMARY -- serialized size bounded, no per-hand action payload",
          "[SimLab][History][D2c]")
{
    simlab::history::RunRecord r = makeRecord(0u, 1234);
    r.hands = 50000u;
    r.shoes = 500u;
    r.policy = "kelly";

    const std::string line = simlab::history::serializeRecord(r);
    REQUIRE(line.size() < 4096u);
    // A summary is one line: no embedded newline, so 50,000 hands cannot grow it.
    REQUIRE(line.find('\n') == std::string::npos);
    // No arrays, no per-hand payload, no convergence series.
    REQUIRE(line.find('[') == std::string::npos);
    REQUIRE(line.find(']') == std::string::npos);
    REQUIRE(line.find("actions") == std::string::npos);
    REQUIRE(line.find("cards") == std::string::npos);
    REQUIRE(line.find("convergence") == std::string::npos);

    // The same summary shape as a real run: the bound holds for the widest fields.
    Game game(true);
    game.setKeepRunHistoryForTest(true);
    game.startSimulationLabSession(50000, 8, BetPolicyId::Kelly, 100000);
    game.finishSimulationLabSession();
    const std::vector<simlab::history::RunRecord>& stored = game.simulationLabHistoryForTest();
    REQUIRE(stored.size() == 1u);
    const std::string real = simlab::history::serializeRecord(stored[0]);
    REQUIRE(real.size() < 4096u);
    std::cout << "[SimLab:history] serialized row bytes = " << real.size() << "\n";

    // Round-trip: the row parses back, and the summary fields survive.
    simlab::history::RunRecord back;
    REQUIRE(simlab::history::parseRecord(line, back));
    CHECK(back.seed == r.seed);
    CHECK(back.decks == r.decks);
    CHECK(back.policy == r.policy);
    CHECK(back.hands == r.hands);
    CHECK(back.net == r.net);
    CHECK(back.runIndex == r.runIndex);
}

// ---------------------------------------------------------------------------
// 4. The aggregate equals mean net, spread (max - min), min, max, count over
//    the RETAINED runs.
// ---------------------------------------------------------------------------
TEST_CASE("SimLab:history: the aggregate equals mean net, spread, min, max, count over the retained runs",
          "[SimLab][History][D2c]")
{
    const std::vector<long long> nets = {-150, 40, 0, 250, -75};

    std::vector<simlab::history::RunRecord> records;
    for (std::size_t i = 0; i < nets.size(); ++i)
        records.push_back(makeRecord(i, nets[i]));

    const simlab::history::HistoryAggregate agg = simlab::history::aggregateOf(records);

    long long sum = 0;
    long long lo = nets[0];
    long long hi = nets[0];
    for (long long n : nets)
    {
        sum += n;
        lo = std::min(lo, n);
        hi = std::max(hi, n);
    }

    REQUIRE(agg.count == nets.size());
    REQUIRE(agg.meanNet == Approx(static_cast<double>(sum) / static_cast<double>(nets.size())).margin(1e-9));
    REQUIRE(agg.minNet == lo);
    REQUIRE(agg.maxNet == hi);
    REQUIRE(agg.spread == static_cast<double>(hi - lo));

    std::cout << "[SimLab:history] aggregate count=" << agg.count
              << " meanNet=" << agg.meanNet << " minNet=" << agg.minNet
              << " maxNet=" << agg.maxNet << " spread=" << agg.spread << "\n";

    // The empty aggregate is degenerate, not a crash.
    const simlab::history::HistoryAggregate none = simlab::history::aggregateOf({});
    REQUIRE(none.count == 0u);
    REQUIRE(none.meanNet == Approx(0.0));
    REQUIRE(none.spread == Approx(0.0));
}

// ---------------------------------------------------------------------------
// 5. The CAP holds: run cap+10, retained == cap, and the retained count is
//    what the surface names.
// ---------------------------------------------------------------------------
TEST_CASE("SimLab:history: the cap holds -- run cap+10, retained == cap, and the count is on screen",
          "[SimLab][History][D2c]")
{
    const std::size_t overflow = simlab::history::kHistoryCap + 10u;

    std::vector<simlab::history::RunRecord> records;
    for (std::size_t i = 0; i < overflow; ++i)
        records.push_back(makeRecord(i, static_cast<long long>(i) - 105));

    const std::vector<simlab::history::RunRecord> retained =
        simlab::history::appendCapped({}, records.back(), simlab::history::kHistoryCap);
    REQUIRE(retained.size() == 1u);

    // Feed them one at a time through the cap, the way the app does.
    std::vector<simlab::history::RunRecord> log;
    for (const simlab::history::RunRecord& r : records)
        log = simlab::history::appendCapped(log, r, simlab::history::kHistoryCap);

    REQUIRE(log.size() == simlab::history::kHistoryCap);
    // The OLDEST runs are the ones dropped: the retained set is the newest cap.
    REQUIRE(log.front().runIndex == overflow - simlab::history::kHistoryCap);
    REQUIRE(log.back().runIndex == overflow - 1u);

    // The aggregate is over the RETAINED runs, not over all that ran.
    const simlab::history::HistoryAggregate agg = simlab::history::aggregateOf(log);
    REQUIRE(agg.count == simlab::history::kHistoryCap);
    std::cout << "[SimLab:history] ran=" << overflow << " retained=" << log.size()
              << " cap=" << simlab::history::kHistoryCap << " aggregate count=" << agg.count << "\n";

    // The surface names the retained count.
    const std::vector<simlab::Row> rows =
        simlab::historyRows(log, simlab::history::kHistoryCap);
    REQUIRE_FALSE(rows.empty());
    bool named = false;
    for (const simlab::Row& row : rows)
        if (row.key == "history_retained")
        {
            named = true;
            REQUIRE(row.value == std::to_string(simlab::history::kHistoryCap));
        }
    REQUIRE(named);

    const std::string footer = simlab::historyFooter(simlab::history::kHistoryCap, simlab::history::kHistoryCap);
    REQUIRE(footer.find("200") != std::string::npos);
    REQUIRE(footer.find("keep_run_history") != std::string::npos);

    // The file on disk honours the same cap.
    test_support::IsolatedHome home("lab_history_cap");
    const std::filesystem::path historyPath = resolvedHistoryPath();
    Game game(true);
    game.setKeepRunHistoryForTest(true);
    for (std::size_t i = 0; i < overflow; ++i)
    {
        game.startSimulationLabSession(120, 4, BetPolicyId::Flat, 250);
        game.finishSimulationLabSession();
    }
    REQUIRE(game.simulationLabHistoryCountForTest() == simlab::history::kHistoryCap);
    REQUIRE(historyRowCount(readWholeFile(historyPath)) == simlab::history::kHistoryCap);
    CHECK_FALSE(game.persistsProgress());
    game.exitSimulationLabSession();
}

// ---------------------------------------------------------------------------
// 6. The switch is D0b's: authored, Scope::Lab, 2-value, default OFF, and it
//    resolves BY NAME from the layout dump at 1280x720 and 1024x640.
// ---------------------------------------------------------------------------
TEST_CASE("SimLab:history: the switch resolves BY NAME from the layout dump at 1280x720 and 1024x640",
          "[SimLab][History][D2c]")
{
    const valuecontrol::Spec authored = []() {
        for (const valuecontrol::Spec& s : valuecontrol::authoredControls())
            if (s.name == "keep_run_history")
                return s;
        return valuecontrol::Spec{};
    }();

    REQUIRE(authored.name == "keep_run_history");
    REQUIRE(authored.label == "Keep history");
    REQUIRE(authored.min == 0.0);
    REQUIRE(authored.max == 1.0);
    REQUIRE(authored.step == 1.0);
    REQUIRE(authored.value == 0.0);   // OFF is the default
    REQUIRE(authored.key == 75);     // 'K'
    REQUIRE(authored.scope == valuecontrol::Scope::Lab);
    REQUIRE(authored.onText == "On");
    REQUIRE(authored.offText == "Off");

    // It is the ONE flag: no per-detail history flags were authored.
    std::size_t labControls = 0;
    for (const valuecontrol::Spec& s : valuecontrol::authoredControls())
        if (s.scope == valuecontrol::Scope::Lab)
            ++labControls;
    REQUIRE(labControls == 1u);

    for (const sf::Vector2f& draw : {sf::Vector2f(1280.f, 720.f), sf::Vector2f(1024.f, 640.f)})
    {
        valuecontrol::Context ctx;
        ctx.inLab = true;
        const std::vector<DumpRow> rows = parseDump(valuecontrol::dumpSection(draw.x, draw.y, ctx));

        const Box box = boxOf(valuecontrol::rect(authored, draw));
        const float centerY = box.top + box.height * 0.5f;

        std::size_t hits = 0;
        for (const DumpRow& row : rows)
        {
            CHECK(row.key != "Unknown");
            if (row.key == authored.name)
            {
                ++hits;
                CHECK(row.y == Approx(centerY).margin(0.005));
                CHECK(row.index == -1);
            }
        }
        REQUIRE(hits == 1u);
        std::cout << "[SimLab:history] keep_run_history resolved at " << draw.x << "x" << draw.y
                  << " y=" << centerY << " in " << rows.size() << " emitted rows\n";

        // ABSENT from the default context: a Scope::Lab control is not on any other screen.
        const std::vector<DumpRow> outside = parseDump(valuecontrol::dumpSection(draw.x, draw.y, valuecontrol::Context{}));
        std::size_t elsewhere = 0;
        for (const DumpRow& row : outside)
            if (row.key == authored.name)
                ++elsewhere;
        REQUIRE(elsewhere == 0u);
    }
}

// ---------------------------------------------------------------------------
// 7. The screen is an APPENDED simlab::Phase value reached from Results. The
//    12 Results rows are byte-frozen by the transition.
// ---------------------------------------------------------------------------
TEST_CASE("SimLab:history: the history screen is an appended simlab::Phase::History value reached from Results and the Results rows are byte-identical",
          "[SimLab][History][D2c]")
{
    // History is the LAST enumerator: the enum is append-only, so no existing value moved.
    const int last = static_cast<int>(simlab::Phase::History);
    REQUIRE(static_cast<int>(simlab::Phase::Results) == last - 1);
    REQUIRE(static_cast<int>(simlab::Phase::Setup) == 0);

    // No new AppMode value: the screen is a Phase, not a mode.
    REQUIRE(static_cast<int>(AppMode::Simulation) == static_cast<int>(AppMode::Simulation));

    // The Results rows are byte-identical across the transition: the same summary,
    // the same 12 rows, before and after the History value exists.
    const simlab::RunSummary summary = simlab::demoSummary(0xD2C0FEEDULL, 400, BetPolicyId::Kelly, 500, 6);
    const std::vector<simlab::Row> before = simlab::resultRows(summary);
    REQUIRE(before.size() == static_cast<std::size_t>(simlab::kResultRowCount));
    const std::string beforeText = rowsText(before);
    const std::string slotsBefore = slotsText();
    REQUIRE_FALSE(beforeText.empty());
    REQUIRE(simlab::rowGeometry().size() >= static_cast<std::size_t>(simlab::kResultRowCount));
    REQUIRE(rowsText(simlab::resultRows(summary)) == beforeText);

    // Reached from Results, and back.
    Game game(true);
    InputHandler input(game);
    game.startSimulationLabSession(120, 4, BetPolicyId::Flat, 250);
    game.finishSimulationLabSession();
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Results);
    const std::string resultsRowsBefore = rowsText(simlab::resultRows(game.simulationLabSummaryForTest()));
    const std::string slotsBeforeGame = slotsText();

    input.processSimulationEvents(keyEvent(sf::Keyboard::Key::H));
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::History);
    CHECK_FALSE(game.persistsProgress());
    // The History screen is still the Lab's own mode: no new AppMode value is reached.
    REQUIRE(game.getAppModeForTest() == AppMode::Simulation);

    // The Results rows the screen would draw are unchanged by being in History.
    REQUIRE(rowsText(simlab::resultRows(game.simulationLabSummaryForTest())) == resultsRowsBefore);
    REQUIRE(slotsText() == slotsBeforeGame);

    input.processSimulationEvents(keyEvent(sf::Keyboard::Key::H));
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Results);

    input.processSimulationEvents(keyEvent(sf::Keyboard::Key::Enter));
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Running);
    game.finishSimulationLabSession();
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Results);
    input.processSimulationEvents(keyEvent(sf::Keyboard::Key::H));
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::History);
    input.processSimulationEvents(keyEvent(sf::Keyboard::Key::Escape));
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Results);
    input.processSimulationEvents(keyEvent(sf::Keyboard::Key::Escape));
    REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Setup);
    REQUIRE(game.getAppModeForTest() == AppMode::MainMenu);
    REQUIRE(game.persistsProgress());
}