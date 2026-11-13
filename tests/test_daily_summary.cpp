// The Daily's ONE-AND-DONE screens: the summary data and its share text, the past-runs row model,
// the recorded shoe's date pairing, and the mode wiring on the live Game.
//
// Why this exists: a player finished today's Daily, clicked the Daily row again, and watched "another
// shoe" start. The cause was the gate routing a scored day into YESTERDAY's shoe as practice, and the
// absence of any end-of-run screen. The fix is a new GateAction (ShowSummary), a summary screen with
// a copy button, and a past-runs list whose rows carry a Replay action. Everything here is the pure
// layer of that: the gate's decision, the summary's data, the row model, the schema field.
//
// The screens themselves are checked on screen by tools/visual_check/check_daily_summary.py; the rows
// it clicks are resolved BY NAME from `--print-layout` (tools/visual_check/README.md).

#include <catch2/catch_all.hpp>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "Card.hpp"
#include "DailyChallenge.hpp"
#include "DailyHistoryRows.hpp"
#include "Game.hpp"
#include "GameRecord.hpp"
#include "GameRenderer.hpp"
#include "LayoutDump.hpp"
#include "Player.hpp"
#include "PlayerProfile.hpp"
#include "Serialization.hpp"
#include "test_support.hpp"

namespace fs = std::filesystem;
using dailyhistory::Row;
using Catch::Approx;

namespace {

// The alternating 10/7 shoe (tests/test_persists_progress.cpp): the human's hand is always a hard 17,
// so a driven round settles exactly one hand.
std::vector<Card> neutral_shoe(int n = 240)
{
    const Suit suits[4] = {Suit::Spades, Suit::Hearts, Suit::Diamonds, Suit::Clubs};
    std::vector<Card> shoe;
    for (int i = 0; i < n; ++i)
        shoe.push_back(test_support::make_card((i % 2 == 0) ? 10 : 7, suits[i % 4]));
    return shoe;
}

std::vector<std::string> split_lines(const std::string& text)
{
    std::vector<std::string> out;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line))
        out.push_back(line);
    return out;
}

} // namespace

TEST_CASE("The gate: a scored day opens the summary, never another shoe", "[Daily][Gate][Summary]")
{
    // The reported defect, as a decision: scored today must NOT deal anything.
    CHECK(Daily::gateFor("2026-11-12", false, "", "2026-11-12") == Daily::GateAction::ShowSummary);
    // An unfinished shoe still outranks a scored day (the midnight case).
    CHECK(Daily::gateFor("2026-11-12", true, "2026-11-11", "2026-11-12") == Daily::GateAction::ResumeActive);
    // An unscored day still starts today's shoe, scored.
    CHECK(Daily::gateFor("2026-11-12", false, "", "2026-11-11") == Daily::GateAction::StartToday);
    CHECK(Daily::gateFor("2026-11-12", false, "", "") == Daily::GateAction::StartToday);
}

TEST_CASE("summaryFor picks the newest run for a date and says so when there is none", "[Daily][Summary]")
{
    const std::vector<Daily::DailyResult> h = {
        Daily::DailyResult{"2026-11-12", 240, false, false},
        Daily::DailyResult{"2026-11-11", -60, false, true},
    };

    const Daily::SummaryData d = Daily::summaryFor(h, 5, 900, "2026-11-12", 84, 6);
    REQUIRE(d.found);
    CHECK(d.net == 240);
    CHECK(d.streak == 5);
    CHECK(d.best == 900);
    CHECK(d.hands == 84);
    CHECK(d.decks == 6);
    CHECK(d.runsPlayed == 2);
    CHECK_FALSE(d.practice);

    // A date with no run is reported as not found, not as a zeroed-out success.
    const Daily::SummaryData missing = Daily::summaryFor(h, 0, 0, "2026-11-09", 0, 0);
    CHECK_FALSE(missing.found);
    CHECK(missing.dateKey == "2026-11-09");
}

TEST_CASE("summaryText is the share text: signed net, streak, best, ASCII only", "[Daily][Summary]")
{
    const Daily::SummaryData d = Daily::summaryFor(
        {Daily::DailyResult{"2026-11-12", -60, true, false}}, 3, 240, "2026-11-12", 91, 6);
    const std::string t = Daily::summaryText(d);

    CHECK(t.find("2026-11-12") != std::string::npos);
    CHECK(t.find("Net -60") != std::string::npos);
    CHECK(t.find("Streak 3") != std::string::npos);
    CHECK(t.find("Best +240") != std::string::npos);
    CHECK(t.find("91 hands") != std::string::npos);
    CHECK(t.find("continued shoe") != std::string::npos);
    CHECK(t.find("1 daily played") != std::string::npos); // one result in the history: singular
    for (unsigned char c : t)
        CHECK(c < 128); // the font rule (U13): sf::String decodes std::string as ANSI

    // A practice run is labelled; one daily is singular; a date with no run says so, not zeros.
    const std::string practice = Daily::summaryText(
        Daily::summaryFor({Daily::DailyResult{"2026-11-11", 5, false, true}}, 0, 5, "2026-11-11", 1, 6));
    CHECK(practice.find("(practice)") != std::string::npos);
    CHECK(practice.find("1 daily played") != std::string::npos);
    CHECK(Daily::summaryText(Daily::summaryFor({}, 0, 0, "2026-11-12", 0, 0)).find("no run recorded") !=
          std::string::npos);
}

TEST_CASE("The past-runs list pairs each run with its recorded shoe BY DATE", "[Daily][Summary][Replay]")
{
    const std::vector<Daily::DailyResult> h = {
        Daily::DailyResult{"2026-11-12", 100, false, false},
        Daily::DailyResult{"2026-11-11", -50, false, true},
    };
    ShoeRecord newest;
    newest.dateKey = "2026-11-12";
    newest.mode = ShoeMode::DailyChallenge;

    const std::vector<Row> rows = dailyhistory::rowsFor(h, {newest});
    // The older run has NO recorded shoe (it rolled off the shoe cap while its result survived), so it
    // gets no Replay row. Offering a replay for a shoe that is not there is the defect this avoids.
    REQUIRE(rows.size() == 3);

    CHECK(rows[0].kind == Row::Kind::Run);
    CHECK(rows[0].key() == "2026-11-12");
    CHECK(rows[1].kind == Row::Kind::Replay);
    CHECK(rows[1].key() == "replay:2026-11-12");
    CHECK(rows[2].kind == Row::Kind::Run);
    CHECK(rows[2].key() == "2026-11-11");

    CHECK(rows[0].label().find("Net +100") != std::string::npos);
    CHECK(rows[1].label().find("Replay") != std::string::npos);
    CHECK(rows[2].label().find("practice") != std::string::npos);
    for (const Row& r : rows)
        for (unsigned char c : r.label())
            CHECK(c < 128);
}

TEST_CASE("A Daily shoe's dateKey round-trips through the profile; an old file loads with none",
          "[Daily][Schema][Persistence][Summary]")
{
    const fs::path path = test_support::temp_path("daily", "shoedate");

    PlayerProfile p("Tester");
    ShoeRecord s;
    s.dateKey = "2026-11-12";
    s.mode = ShoeMode::DailyChallenge;
    s.shoeDecks = 6;
    s.shuffleSeed = 7;
    s.shoeCardCount = 313;
    p.dailyShoes.push_back(s);
    p.save(path.string());

    const PlayerProfile back = PlayerProfile::load(path.string());
    REQUIRE(back.getDailyShoes().size() == 1);
    CHECK(back.getDailyShoes()[0].dateKey == "2026-11-12");
    CHECK(back.getDailyShoes()[0].mode == ShoeMode::DailyChallenge);

    // The additive-JSON rule: a file written before the field exists loads unchanged, with an empty
    // date. Rewrite the saved file with the key removed and read it back.
    nlohmann::json j;
    {
        std::ifstream in(path);
        in >> j;
    }
    REQUIRE(j.contains("dailyShoes"));
    j["dailyShoes"][0].erase("dateKey");
    {
        std::ofstream out(path, std::ios::binary);
        out << j.dump();
    }
    const PlayerProfile legacy = PlayerProfile::load(path.string());
    REQUIRE(legacy.getDailyShoes().size() == 1);
    CHECK(legacy.getDailyShoes()[0].dateKey.empty());
    CHECK(legacy.getDailyShoes()[0].shuffleSeed == 7); // everything else intact
}

TEST_CASE("A booked Daily lands on the summary screen, and its rows reach the past-runs list",
          "[Daily][Summary][Golden]")
{
    // The booking path on the live Game: the run must END ON THE SUMMARY, and the summary's numbers
    // must come from the career file and pair with the recorded shoe by date.
    test_support::IsolatedHome home("daily_summary_wiring");

    Game game(true);
    test_support::seed_deck(game, neutral_shoe());
    game.startTestRound(); // seats the human, so the booking has a player to read

    ShoeRecord finished;
    finished.mode = ShoeMode::DailyChallenge;
    finished.dateKey = "2026-11-12";
    finished.shoeDecks = 6;
    finished.shuffleSeed = 42;
    finished.shoeCardCount = 313;

    game.setDailyDateKeyForTest("2026-11-12");
    game.finishDailyShoeForTest(finished);

    CHECK(game.getAppModeForTest() == AppMode::DailySummary); // not the felt with a banner
    CHECK(game.dailyComplete());

    const Daily::SummaryData d = game.dailySummaryData();
    CHECK(d.found);
    CHECK(d.dateKey == "2026-11-12");
    CHECK(d.decks == 6);
    CHECK(d.runsPlayed == 1);
    CHECK_FALSE(Daily::summaryText(d).empty());

    game.openDailyHistory();
    CHECK(game.getAppModeForTest() == AppMode::DailyHistory);
    const std::vector<Row> rows = game.dailyHistoryRows();
    REQUIRE(rows.size() == 2); // the run, and its Replay row -- paired by dateKey, not by index
    CHECK(rows[0].key() == "2026-11-12");
    CHECK(rows[1].key() == "replay:2026-11-12");
}

// A hidden benchmark ([.bench]): ctest does NOT discover it (catch_discover_tests lists visible tests
// only), so it never runs in the suite and never makes a timing assertion. Run it by name to reproduce
// the B28 measurement:
//   ./out/build/'GCC 13.3.0 x86_64-linux-gnu'/Blackjack2Tests \
//       "BENCH: per-frame cost of the daily screens' data reads"
// It builds the worst case the caps allow (30 recorded Daily shoes x 300 rounds, a 3.55 MB profile) and
// prints BOTH sides of B28: the raw profile copy the pre-cache draw path paid twice per frame, and the
// cached path's rebuild-per-entry plus cache-hit-per-frame. Measured 2026-11-13: the copy is 4.0 ms, so
// the pre-cache path cost 8.0 ms per frame = 481 ms of CPU per second at 60 fps. Cached, the rebuild is
// one 4.1 ms hit per screen ENTRY and the frame costs 0.000005 ms -- 0.3 ms per second, ~1000x less.
TEST_CASE("BENCH: per-frame cost of the daily screens' data reads", "[.bench]")
{
    test_support::IsolatedHome home("daily_bench");
    Game game(true);
    test_support::seed_deck(game, neutral_shoe());
    game.startTestRound(); // seats the human, so there is a profile to read
    auto& seats = game.playersForTest();
    REQUIRE(!seats.empty());

    PlayerProfile p("Tester");
    for (int s = 0; s < 30; ++s)
    {
        ShoeRecord rec;
        rec.mode = ShoeMode::DailyChallenge;
        rec.dateKey = "2026-11-" + std::string(s < 9 ? "0" : "") + std::to_string(s + 1);
        rec.shoeDecks = 6;
        rec.shuffleSeed = 7;
        rec.shoeCardCount = 313;
        for (int r = 0; r < 300; ++r)
        {
            RoundRecord rr;
            rr.dealerCards = {test_support::make_card(10, Suit::Spades), test_support::make_card(7, Suit::Hearts)};
            HandOutcome h;
            h.cards = {test_support::make_card(10, Suit::Clubs), test_support::make_card(7, Suit::Diamonds)};
            h.actions = {"hit", "stand"};
            h.wager = 25;
            h.payout = 50;
            h.playerName = "Tester";
            rr.playerHands.push_back(h);
            rr.cardsRemaining = 300 - r;
            rec.rounds.push_back(rr);
        }
        p.dailyShoes.push_back(rec);
        p.dailyHistory.push_back(Daily::DailyResult{rec.dateKey, 100 - 7 * s, false, false});
    }
    seats[0].updateProfile(p);
    const fs::path benchPath = test_support::temp_path("daily", "bench_profile");
    p.save(benchPath.string());
    const std::size_t profileBytes = fs::file_size(benchPath);

    // (a) The raw profile copy -- what the pre-cache draw path paid TWICE PER FRAME (the draw, and the
    // hover hit-test sizing its bands from the same list). This is the B28 defect's size.
    const auto t0 = std::chrono::steady_clock::now();
    std::size_t shoeCount = 0;
    for (int i = 0; i < 100; ++i)
        shoeCount += seats[0].getProfile().getDailyShoes().size();
    const auto t1 = std::chrono::steady_clock::now();
    const double copyMs = std::chrono::duration<double, std::milli>(t1 - t0).count() / 100.0;

    // (b) The cached path: ONE rebuild per screen entry (openDailyHistory), then cache hits for every
    // frame after that. The per-frame cost is the hit; the per-entry cost is the rebuild.
    const auto t2 = std::chrono::steady_clock::now();
    game.openDailyHistory();
    const auto t3 = std::chrono::steady_clock::now();
    const std::size_t firstRows = game.dailyHistoryRows().size();
    const auto t4 = std::chrono::steady_clock::now();
    std::size_t rows = 0;
    for (int i = 0; i < 99; ++i)
        rows += game.dailyHistoryRows().size(); // cache hits
    const auto t5 = std::chrono::steady_clock::now();
    const double rebuildMs = std::chrono::duration<double, std::milli>(t3 - t2).count();
    const double hitMs = std::chrono::duration<double, std::milli>(t5 - t4).count() / 99.0;

    std::printf("BENCH profile_bytes=%zu dailyShoes=%zu rows=%zu\n", profileBytes, shoeCount, firstRows);
    std::printf("BENCH pre-cache profile copy = %.3f ms  -> x2 per frame = %.3f ms -> %.0f ms CPU per second at 60 fps\n",
                copyMs, copyMs * 2.0, copyMs * 2.0 * 60.0);
    std::printf("BENCH cached: rebuild = %.3f ms per screen entry, cache hit = %.6f ms per frame -> %.1f ms CPU per second\n",
                rebuildMs, hitMs * 2.0, hitMs * 2.0 * 60.0);
    CHECK(rows > 0);
}

TEST_CASE("The screens' caches rebuild at the entry points: book a run, see the new row",
          "[Daily][Summary][Cache]")
{
    // The risk a cache introduces is staleness, so this is the test the cache ships with. The ONLY
    // thing that changes these screens' data while they are up is a booked run, so the run boundary is
    // where the rebuild must happen -- a cache that survived finishDailyShoe() would show the player a
    // list missing the run they just played.
    test_support::IsolatedHome home("daily_summary_cache");

    Game game(true);
    test_support::seed_deck(game, neutral_shoe());
    game.startTestRound();

    ShoeRecord first;
    first.mode = ShoeMode::DailyChallenge;
    first.dateKey = "2026-11-11";
    first.shoeDecks = 6;
    first.shuffleSeed = 42;
    first.shoeCardCount = 313;
    game.setDailyDateKeyForTest("2026-11-11");
    game.finishDailyShoeForTest(first);

    CHECK(game.dailySummaryData().dateKey == "2026-11-11");
    CHECK(game.dailyHistoryRows().size() == 2); // the run, and its Replay row

    // The next day's run. A stale cache reports the OLD screen: dateKey 2026-11-11, two rows.
    ShoeRecord second;
    second.mode = ShoeMode::DailyChallenge;
    second.dateKey = "2026-11-12";
    second.shoeDecks = 8;
    second.shuffleSeed = 43;
    second.shoeCardCount = 417;
    game.setDailyDateKeyForTest("2026-11-12");
    game.finishDailyShoeForTest(second);

    const Daily::SummaryData d = game.dailySummaryData();
    CHECK(d.dateKey == "2026-11-12");
    CHECK(d.decks == 8); // paired with the SECOND shoe, not the first
    CHECK(d.runsPlayed == 2);
    const std::vector<Row>& rows = game.dailyHistoryRows();
    REQUIRE(rows.size() == 4); // newest first: the 12th's run, its Replay, then the 11th's pair
    CHECK(rows[0].key() == "2026-11-12");

    // Reopening the list rebuilds it from the career file, so the entry point is the guarantee, not a
    // lucky invalidation.
    game.openDailyHistory();
    CHECK(game.dailyHistoryRows().size() == 4);
    CHECK(game.dailyHistorySelection() == 0);
    CHECK(game.dailyHistoryScroll() == 0);
}

TEST_CASE("The summary and past-runs rows are in the layout dump, so a harness can resolve them",
          "[Daily][Summary][layout][dump]")
{
    const std::string text = layoutdump::dump(1600.f, 900.f);

    int summaryRows = 0;
    int historySlots = 0;
    for (const std::string& line : split_lines(text))
    {
        if (line.rfind("dailysummary\t", 0) == 0)
            ++summaryRows;
        if (line.rfind("dailyhistory\t", 0) == 0)
            ++historySlots;
    }

    CHECK(summaryRows == static_cast<int>(dailySummaryRows().size()));
    CHECK(historySlots == kDailyHistoryVisibleRows);

    // The keys the harness resolves by name. CopyShoe is the row milestone 4a added (IDEAS.md #4):
    // it puts this run's recorded shoe on the clipboard, so a friend can paste and replay it.
    CHECK(text.find("dailysummary\t0\tCopy\t") != std::string::npos);
    CHECK(text.find("dailysummary\t1\tCopyShoe\t") != std::string::npos);
    CHECK(text.find("dailysummary\t2\tHistory\t") != std::string::npos);
    CHECK(text.find("dailysummary\t3\tMenu\t") != std::string::npos);

    // And the y is exactly what the renderer draws, from the one function drawing and hit-testing use.
    for (int i = 0; i < static_cast<int>(dailySummaryRows().size()); ++i)
    {
        const std::string prefix = "dailysummary\t" + std::to_string(i) + "\t";
        const std::size_t at = text.find(prefix);
        REQUIRE(at != std::string::npos);
        const std::size_t tab = text.find('\t', at + prefix.size());
        const std::size_t eol = text.find('\n', tab);
        const float y = std::stof(text.substr(tab + 1, eol - tab - 1));
        CHECK(y == Approx(dailySummaryRowYAt(i, 900.f)).margin(0.005f));
    }
}