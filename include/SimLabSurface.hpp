#pragma once

// B4c — the Simulation Lab's pure surface helper (IDEAS.md #2, the strategic bet).
//
// Rule 7: this header has NO SFML window type and NO `Game&`. It owns the results rows, the
// seed line, the real-time line, the plot series and the row geometry, so the test TU can
// reach every one of them and the renderer draws them — one source of truth for the screen
// and the test, which is the root cause of the whole 0.4 defect list.
//
// B4b is NOT in this tree (no Simulator.hpp / SimResult), so the surface owns the aggregate
// it draws from — RunSummary — and demoSummary() fills it. When B4b lands, the ONE seam that
// changes is simlab::fromResult(const SimResult&) in src/SimLabSurface.cpp; nothing else in
// this surface moves.
//
// The row geometry is in WORLD FRACTIONS of the draw size, and the same numbers are what
// LayoutDump.hpp emits, so the harness resolves the Lab's rows BY NAME rather than by a
// pixel in the script.

#include <string>
#include <vector>
#include <cstddef>

#include "BetPolicy.hpp"
#include "SimLabHistory.hpp" // D2c: the run record and the aggregate this surface draws (pure, no window type)

// D8b-4 needs chart::LegendEntry for the plot's legend strings. This header
// stays window-free (rule 7): ChartPrimitives.hpp is pure geometry and colour,
// no RenderWindow, and it is the SAME header the renderer includes -- one
// definition of a legend entry, not a second one here.
#include "ChartPrimitives.hpp"

namespace simlab
{

// The Lab's own state machine. The mode owns it; the surface only reports it.
enum class Phase
{
    Setup,     // configuring: hand count, bet policy, bankroll — nothing has run
    Running,   // the run is advancing; update() polls it and the progress bar moves
    Results,   // the run is over; the rows below are what the screen draws
    History    // D2c — the retained run log and its aggregate, reached from Results.
               // Appended, never inserted: the operator's answer 2 is a separate
               // screen in the Lab area, not a row block on the results screen, and
               // not a new AppMode (the AppMode enum's last value keys the
               // renderer's dispatch, so appending there is a bigger blast radius).
};

// ---------------------------------------------------------------------------
// The run's data. This is the ONE thing the renderer and the test read.
// ---------------------------------------------------------------------------
struct RunSummary
{
    // Identity: a run is its seed (rule 1/3 — a shoe is its seed, and a seed means the
    // same shoe on every machine). The seed is printed WITH the result.
    unsigned long long seed = 0;
    int decks = 0;
    BetPolicyId policy = BetPolicyId::Flat;

    // What ran.
    std::size_t hands = 0;
    std::size_t shoes = 0;
    long long startingBankroll = 0;
    long long bankroll = 0;
    long long net = 0;
    long long peak = 0;
    long long maxDrawdown = 0;
    std::size_t ruinCount = 0;

    // The four headline numbers the pitch asks for, each derived from the run above.
    double realisedEdge = 0.0;         // percent per hand, signed
    double riskOfRuin = 0.0;          // percent over the run's shoes
    double expectedHandsToDouble = 0.0;
    double varianceBandLow = 0.0;     // percent of the starting bankroll
    double varianceBandHigh = 0.0;

    // The plot's series. convergence is sampled every sampleStride hands; band is the
    // running peak of the same series, which is the base chart::drawdownBands uses.
    std::vector<double> convergence;
    std::vector<double> band;
    std::size_t sampleStride = 1;
    // The curve's endpoints, so a test can name the plot's first and last point.
    double convergenceFront = 0.0;
    double convergenceBack = 0.0;

    // The real-time estimate: how long this run would take at the table. It is an
    // estimate, and the row says "estimated".
    double realTimeEstimateSeconds = 0.0;

    // Honest labelling: the demo path fills this summary because B4b's run engine is not
    // in the tree; the results header says DEMO on screen rather than claiming otherwise.
    bool demo = true;

    // D2a — the run's position in its series. A session's runs are minted as
    // baseSeed + runIndex, so the screen can name WHICH run a result belongs to
    // ("seed #N") and a later item (D2c's capped run-history log) can read it.
    // Appended, never inserted: every construction site is simlab::RunSummary{}
    // or a demoSummary return, so no positional brace-init sees this field.
    std::size_t runIndex = 0;
};

// One results row: a stable key (the harness resolves a row BY NAME, never by a rendered
// label), the label the player reads, and the formatted value. All three are ASCII (U13).
struct Row
{
    std::string key;
    std::string label;
    std::string value;
};

// One screen slot: key + y as a fraction of the world height. The renderer multiplies by
// worldSizeOf(game).y; LayoutDump emits the same fraction, so the harness resolves it.
struct Slot
{
    std::string key;
    float yFrac = 0.f;
    // D2b — appended, never inserted: the column's x centre as a fraction of the WORLD
    // width. LayoutDump reads key + yFrac only, so it compiles untouched; the renderer
    // and the test read this so the drawn x and the model's x cannot separate.
    float xFrac = 0.f;
};

// The plot rectangle as fractions of the draw size — the same shape chart::frame() takes,
// so the plot is laid out on the world-units basis and survives every window size.
struct PlotFrame
{
    float leftFrac = 0.f;
    float rightFrac = 0.f;
    float topFrac = 0.f;
    float bottomFrac = 0.f;
};

// ---------------------------------------------------------------------------
// The surface. Every string here can reach sf::Text, so every string is ASCII.
// ---------------------------------------------------------------------------
std::vector<Row> resultRows(const RunSummary& summary);
std::string seedLine(const RunSummary& summary);
std::string realTimeLine(const RunSummary& summary);
std::string headerLine(const RunSummary& summary);

// D2a — the results screen's footer, in the surface rather than in the renderer:
// the string is what the keys DO, so changing what a key does is a one-line edit
// here and not a hunt through the draw code. ASCII only (U13).
std::string resultsFooter();

// The plot's ONLY sources: the renderer feeds these to chart::polyline / chart::drawdownBands.
std::vector<double> convergenceSeries(const RunSummary& summary);
std::vector<double> bandSeries(const RunSummary& summary);

// D2c — the retained-run log's rows and its aggregate rows (the operator's answer 2:
// a separate screen reached from Results, so these rows are drawn there and NEVER
// folded into resultRows(), whose 12 rows are byte-frozen by the SimLab:layout: cases).
// All ASCII (U13). The retained count is named on screen, which is what the cap test
// reads.
std::vector<Row> aggregateRows(const history::HistoryAggregate& aggregate);
std::vector<Row> historyRows(const std::vector<history::RunRecord>& retained, std::size_t cap);
std::string historyFooter(std::size_t retained, std::size_t cap);

// The row geometry — one table, so drawing, hit-testing and --print-layout index the same
// slots. Appended, never inserted: a new row is a one-line edit at the end.
const std::vector<Slot>& rowGeometry();
float slotYAt(const std::string& key, float worldH);
float slotXAt(const std::string& key, float worldW);
PlotFrame plotFrame();

// The setup screen's editable rows — the same table pattern, so the renderer draws them,
// InputHandler edits them, and --print-layout emits them at the same y. Appended, never
// inserted: a new setup row is a one-line edit at the end.
struct SetupRow
{
    std::string key;    // what InputHandler adjusts: "hands", "policy", "bankroll"
    std::string label;  // what the player reads
};

const std::vector<SetupRow>& setupRows();
float setupRowYAt(const std::string& key, float worldH);

// The hand counts the setup screen offers — a FIXED list, so the player asks a bounded
// question ("100 / 1,000 / 10,000 / 50,000 hands") rather than typing any number and
// waiting for a run that never finishes. The row selection indexes this list.
inline const std::vector<std::size_t>& handsOptions()
{
    static const std::vector<std::size_t> options = {100u, 1000u, 10000u, 50000u};
    return options;
}

// The bankroll the setup screen offers — a fixed list, same reason.
inline const std::vector<int>& bankrollOptions()
{
    static const std::vector<int> options = {500, 1000, 10000, 100000};
    return options;
}

// The formatters, exposed so the test can name a value's exact rendering.
std::string formatPercent(double percent);
std::string formatSeed(unsigned long long seed);
std::string formatSeconds(double seconds);

// The demo run: pure, deterministic, and seeded through Deck::create + Deck::shuffleWithSeed
// (rule 3 — no second RNG, no parallel engine). Fills RunSummary with demo = true.
// The three-argument form is the pitch's question ("run N hands with THIS policy"); the
// five-argument form is what the Lab's setup screen offers (bankroll and shoe size too).
RunSummary demoSummary(unsigned long long seed, std::size_t hands, BetPolicyId policy);
RunSummary demoSummary(unsigned long long seed, std::size_t hands, BetPolicyId policy,
                      long long bankroll, int decks);

// The cost of driving one headless hand, measured once, so the real-time row is an
// estimate of a real thing rather than a made-up number.
inline constexpr double kHeadlessHandSeconds = 0.0004;

// The results rows' font size and the height that glyph box occupies, both in DESIGN
// units (the 900-height basis every other screen scales from). The point size is a
// lower bound on the drawn height, so asserting a row pitch against it is the
// headless-safe form of the A5 overlap check: a pitch that clears font + 2 clears
// the real glyph box too. The renderer draws at this size SCALED by worldH /
// kDesignWorldHeight — the same basis the row pitch uses — so the test and the
// screen cannot disagree about what "no overlapping rows" means at any world size.
inline constexpr unsigned kResultRowFontPt = 14u;
inline constexpr float kResultRowFontHeight = 14.f;
inline constexpr float kResultRowClearance = 2.f;

// C2a — the results band is NOT a pair of typed fractions any more. A band that is
// a fraction of the world is a pitch that shrinks with the window while the 14 pt
// font does not: (0.90-0.60)/11 * worldH is 24.5 at 900, 19.6 at 720 and 14.0 at
// 640, i.e. overlapping rows at 1024x640. The shared geometry lives in
// PresentationLayout::simLabResultsLayout — one model of this screen that gives
// every row a band of MEASURED world units and solves the stack from the footer
// upward — and what this surface exposes is the count it is called with, so the
// renderer, --print-layout and the test index the same rows.
inline constexpr int kResultRowCount = 12;

// The shared geometry this surface exposes IS its row table: rowGeometry() (and
// therefore slotYAt()) and plotFrame() are built from PresentationLayout::simLabResultsLayout,
// so the renderer, --print-layout and the test index the same slots and the same
// plot rect. There is no second pair of typed band fractions to keep in step --
// a header declaration with no definition was a promise nothing could satisfy, so
// the two accessors that used to be declared here are gone and the table is the
// only thing the screen can read.

// D8b-4 -- the Lab plot's OWN strings, in one place: the draw site and the
// graph rubric both read this, so a label cannot move on the screen without
// the audit following it (rule 7). The plot draws TWO datasets -- the
// convergence curve and the running-peak drawdown band -- so the rubric's
// fifth point (a legend per series) is not optional here: an unkeyed band
// over an unlabelled curve is the same "what is even being conveyed" defect
// the Progress tab's audit names. The unit is CHIPS, the panel's currency
// (the same word the "Net" and "Max drawdown" rows print), and the x axis
// counts HANDS -- the row above the plot says how many ran, and the series
// is sampled every sampleStride hands. ASCII only (U13).
struct PlotLabels
{
    std::string title;
    std::string xText;
    std::string yText;
    std::string unit;
    std::vector<chart::LegendEntry> series; // one entry per dataset drawn
};
PlotLabels plotLabels();

// D8b-4 -- the Lab plot's rubric entry: the five points as data, reached
// through the ONE chart::axesLayout call the draw site makes. The frame is
// the layout's own inset plot, so the audit measures the geometry the screen
// draws rather than a copy of it.
struct RubricEntry
{
    std::string id;                  // "lab-plot"
    std::string title;               // point 1
    std::string xLabel;              // point 2, with its unit
    std::string yLabel;              // point 2, with its unit
    std::string unit;                // the unit word both labels carry
    std::vector<chart::LegendEntry> series; // point 5's keys
    chart::Frame frame{};            // the inset plot the series is drawn into
    std::vector<double> plotted;     // point 4 -- the series the renderer plots
    chart::AxisLayout axes{};        // points 1, 2, 3, 5 from the ONE call
};
RubricEntry plotRubricEntry(const RunSummary& summary, float worldW, float worldH);

} // namespace simlab