// B4c — the Simulation Lab's pure surface helper (IDEAS.md #2, the strategic bet).
//
// Rule 7: this TU has NO SFML window type and NO `Game&`. It owns the results rows, the seed
// line, the real-time line, the plot series and the row geometry, so the test TU can reach
// every one of them and the renderer draws them — one source of truth for the screen and the
// test, which is the root cause of the whole 0.4 defect list.
//
// B4b is NOT in this tree (no Simulator.hpp / SimResult), so demoSummary() fills the aggregate
// the surface owns. It is deterministic and seeded through Deck::create + Deck::shuffleWithSeed
// (rule 3: every shuffle goes through that seam — no second RNG, no parallel engine), and the
// header it produces says DEMO on screen.

#include "SimLabSurface.hpp"

// The bet sizing is B4a's seam, and the plot's running peak is ChartPrimitives' — a read-only
// consumer, so the band the screen shades and the "Max drawdown" number cannot disagree.
#include "BetPolicy.hpp"
#include "ChartPrimitives.hpp"
#include "Constants.hpp"
#include "Deck.hpp"
#include "Card.hpp"
#include "SimLabHistory.hpp" // D2c: the run record and the aggregate the history screen draws (pure, no window type)

// The design-world height the menu rows are authored against — the same scaling constant
// every other screen uses, so the Lab's setup pitch is not a magic number.
#include "PresentationLayout.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <sstream>
// The demo run holds one of the four B4a policies behind an owning pointer, so the sizing
// code below reads a BetPolicy& rather than a switch of four near-duplicate blocks.
#include <memory>

namespace simlab
{

// ---------------------------------------------------------------------------
// Formatting — one place, so the drawn value and the asserted value agree.
// Percentages are signed and fixed-width: a realised edge of -0.42% must read -0.42%, and
// every string here reaches sf::Text, so it is ASCII by construction (U13).
// ---------------------------------------------------------------------------

std::string formatPercent(double percent)
{
    std::ostringstream out;
    out.setf(std::ios::fixed);
    out.precision(2);
    if (percent >= 0.0)
        out << '+';
    out << percent << '%';
    return out.str();
}

std::string formatSeed(unsigned long long seed)
{
    std::ostringstream out;
    out << "0x" << std::hex << seed;
    return out.str();
}

std::string formatSeconds(double seconds)
{
    std::ostringstream out;
    out.setf(std::ios::fixed);
    out.precision(1);
    out << seconds << "s";
    return out.str();
}

// ---------------------------------------------------------------------------
// The rows. key = the harness name (never a rendered label), label = what the player
// reads, value = the formatted number. The renderer draws these in order; the test
// asserts them by key. The seed rides WITH the result, and the hands count and the
// real-time estimate are SEPARATE rows so the player can ask either question alone.
// ---------------------------------------------------------------------------

std::vector<Row> resultRows(const RunSummary& summary)
{
    std::vector<Row> rows;
    rows.push_back({"policy", "Betting policy",
                    std::string(betPolicyName(summary.policy))});
    rows.push_back({"seed", "Seed of run #" + std::to_string(summary.runIndex + 1u),
                    formatSeed(summary.seed)});
    rows.push_back({"hands", "Hands run", std::to_string(summary.hands)});
    rows.push_back({"shoes", "Shoes", std::to_string(summary.shoes)});
    rows.push_back({"net", "Net chips", std::to_string(summary.net)});
    rows.push_back({"peak", "Peak bankroll", std::to_string(summary.peak)});
    rows.push_back({"drawdown", "Max drawdown", std::to_string(summary.maxDrawdown)});
    rows.push_back({"edge", "Realised edge per hand",
                    formatPercent(summary.realisedEdge)});
    rows.push_back({"riskofruin", "Risk of ruin over " + std::to_string(summary.shoes) +
                                      " shoes",
                    formatPercent(summary.riskOfRuin)});
    rows.push_back({"timetodouble", "Expected hands to double",
                    std::to_string(static_cast<long long>(summary.expectedHandsToDouble))});
    rows.push_back({"variance", "Variance band you should live inside",
                    formatPercent(summary.varianceBandLow) + " to " +
                    formatPercent(summary.varianceBandHigh)});
    rows.push_back({"realtime", "Real-time estimate", realTimeLine(summary)});
    return rows;
}

std::string seedLine(const RunSummary& summary)
{
    // D2a — the seed rides WITH the result AND the run number of the result shown
    // (never the next run's: Game::completeSimulationLabRun stamps the summary, not
    // the live counter). The "0x..." substring stays so the seed-display case keeps
    // passing, and the word "simlab" stays so the on-screen check can grep for it.
    return "seed #" + std::to_string(summary.runIndex + 1u) + " " +
           formatSeed(summary.seed) + "  simlab  " +
           std::to_string(summary.decks) + "-deck shoe";
}

std::string realTimeLine(const RunSummary& summary)
{
    return "estimated real time " + formatSeconds(summary.realTimeEstimateSeconds);
}

std::string headerLine(const RunSummary& summary)
{
    // Honest labelling: the demo path fills this summary because B4b's run engine is not
    // in the tree, so the screen says so rather than claiming a number the app did not
    // compute. When B4b lands, fromResult() sets demo = false and this line loses the label.
    if (summary.demo)
        return "SIMULATION LAB - DEMO (run engine B4b pending)";
    return "SIMULATION LAB";
}


// D2a — the results footer. It must say what the keys DO: Enter starts the SAME
// settings with the NEXT seed of the series, so the string never promises a repeat
// of the seed on screen. R is NOT bound in the Lab (with the same-seed path gone
// there is nothing left for it to do), so it is not offered here. ASCII only (U13).
std::string resultsFooter()
{
    return "Enter: new seed (run #N)   Esc: main menu   results are not saved";
}

// D2c — the history screen's rows. The operator's answer 2 put the aggregate on its
// OWN screen reached from Results, so these rows are NOT part of resultRows(): the
// 12 Results rows stay byte-frozen. Every string is ASCII (U13), and every value is
// formatted by the formatters above so the drawn text and the asserted text agree.
std::vector<Row> aggregateRows(const history::HistoryAggregate& aggregate)
{
    std::ostringstream mean;
    mean.precision(2);
    mean << std::showpos << aggregate.meanNet;
    std::ostringstream spread;
    spread.precision(2);
    spread << aggregate.spread;

    return {
        Row{"history_aggregate", "Aggregate over retained runs", "count " + std::to_string(aggregate.count)},
        Row{"history_retained", "Retained runs", std::to_string(aggregate.count)},
        Row{"history_mean", "Mean net per run", mean.str()},
        Row{"history_spread", "Spread (max - min)", spread.str()},
        Row{"history_min", "Min net", std::to_string(aggregate.minNet)},
        Row{"history_max", "Max net", std::to_string(aggregate.maxNet)},
    };
}

// The last few summaries, newest last, so the player can point at a run and argue
// about it. A row is a SUMMARY: the action tree and the per-hand records are not
// here, and the size bound in the test is the proof.
std::vector<Row> historyRows(const std::vector<history::RunRecord>& retained, std::size_t cap)
{
    std::vector<Row> rows;
    rows.push_back(Row{"history_header", "Run history", ""});
    // The retained count is the number the cap test reads; the cap itself is named
    // in the label and the footer, so the value stays a bare count.
    rows.push_back(Row{"history_retained",
                       "Retained runs (cap " + std::to_string(cap) + ")",
                       std::to_string(retained.size())});

    const std::size_t shown = retained.size() < 4u ? retained.size() : 4u;
    const std::size_t first = retained.size() - shown;
    for (std::size_t i = 0; i < shown; ++i)
    {
        const history::RunRecord& r = retained[first + i];
        const std::string label = "run #" + std::to_string(r.runIndex) +
                                  " seed " + formatSeed(r.seed) +
                                  " hands " + std::to_string(r.hands) +
                                  " net " + std::to_string(r.net);
        rows.push_back(Row{"history_row" + std::to_string(i), label, ""});
    }
    return rows;
}

// The footer names the cap and the switch, because that is what the keys DO here:
// the log is bounded, and the only way to grow it is the switch. ASCII only (U13).
std::string historyFooter(std::size_t retained, std::size_t cap)
{
    return "H/Enter: back to results   Esc: results   log holds the last " +
           std::to_string(cap) + " runs (" + std::to_string(retained) +
           " retained)   keep_run_history switch: on";
}
// The plot's ONLY sources. The renderer feeds these to chart::polyline and chart::drawdownBands;
// nothing else reaches the plot, so the curve on screen and the series under test cannot drift.
std::vector<double> convergenceSeries(const RunSummary& summary)
{
    return summary.convergence;
}

std::vector<double> bandSeries(const RunSummary& summary)
{
    return summary.band;
}

// ---------------------------------------------------------------------------
// The row geometry, in WORLD FRACTIONS of the draw size. The renderer multiplies by
    // C2a — the results rows come from PresentationLayout::simLabResultsLayout, the
    // ONE model of this screen. The old table spread them across a band that was a
    // FRACTION of the world (0.60–0.90), so the pitch was (0.90-0.60)/11 * worldH:
    // 24.5 at 900, 19.6 at 720, 14.0 at 640 — a pitch that shrinks with the window
    // while the 14 pt font does not, i.e. overlapping rows at 1024x640 (the A5
    // defect class). The model gives every row a band of MEASURED world units and
    // solves the stack from the footer upward, so the strings stay readable at
    // 1280x720 and 1024x640. The positions are converted back to fractions of
    // kDesignWorldHeight because that is what this table stores and what the
    // renderer, --print-layout and the test all read — one source of truth.
const std::vector<Slot>& rowGeometry()
{
    static const std::vector<Slot> slots = []
    {
        std::vector<Slot> fixed = {
            // The hand-placed slots are centred on the world, so their x fraction is
            // the middle of the draw -- the same cx the renderer's `center` lambda uses.
            {"header",   0.14f,   0.5f},
            {"setup",    0.30f,   0.5f},
            {"progress", 0.42f,   0.5f},
            {"plot",     0.49f,   0.5f},   // the frame's centre; the frame itself is plotFrame()
        };
        // The result rows, in the order resultRows() emits them. Appending a row
        // here is the one-line edit the rule asks for: the model re-solves the
        // stack from the footer upward, so a new row never narrows the gaps.
        const char* resultKeys[] = {"policy", "seed", "hands",  "shoes", "net",
                                    "peak",   "drawdown", "edge", "riskofruin", "timetodouble",
                                    "variance", "realtime"};
        const int count = static_cast<int>(sizeof(resultKeys) / sizeof(resultKeys[0]));
        const PresentationLayout::SimLabResultsLayout L =
            PresentationLayout::simLabResultsLayout(
                1600.f, PresentationLayout::kDesignWorldHeight, count);
        // D2b — the SAME keys in the SAME order; the column index is layout, so the
        // x comes from the model's per-row centre and is appended to the slot, never
        // a reordering of the table.
        for (int i = 0; i < count &&
                    static_cast<std::size_t>(i) < L.rowCentres.size(); ++i)
            fixed.push_back({resultKeys[i],
                             L.rowCentres[static_cast<std::size_t>(i)] /
                                 PresentationLayout::kDesignWorldHeight,
                             (static_cast<std::size_t>(i) < L.rowCentresX.size())
                                 ? L.rowCentresX[static_cast<std::size_t>(i)] / 1600.f
                                 : 0.5f});
        // D2c — the history screen's slots, APPENDED after the 12 result keys. The
        // result keys and their order are unchanged, so slotYAt()/slotXAt() resolve
        // them exactly as before and the Results rows stay byte-frozen. The history
        // rows hang off their own band at the SAME world-scaled pitch the setup rows
        // use, so the pitch is measured world units and not a fraction of the window
        // (the A5 defect class), and the screen reflows at 1280x720 and 1024x640.
        const char* historyKeys[] = {"history_header", "history_aggregate",
                                     "history_retained", "history_mean",
                                     "history_spread",   "history_min",
                                     "history_max",      "history_row0",
                                     "history_row1",     "history_row2",
                                     "history_row3",     "history_footer"};
        const int historyCount = static_cast<int>(sizeof(historyKeys) / sizeof(historyKeys[0]));
        // The pitch is the setup band's convention: a MEASURED world-unit line box
        // (28 design units, the same floor the menu and setup rows use) scaled by
        // the world height, so the pitch never shrinks with the window.
        const float bandTop = 0.18f;
        const float pitch = static_cast<float>(historyCount + 1) *
                            (28.f / PresentationLayout::kDesignWorldHeight);
        (bandTop + pitch);   // the band's extent, kept here so the block reads as one layout step
        for (int i = 0; i < historyCount; ++i)
            fixed.push_back({historyKeys[i],
                             bandTop + (28.f / PresentationLayout::kDesignWorldHeight) * static_cast<float>(i),
                             0.5f});
        return fixed;
    }();
    return slots;
}

float slotYAt(const std::string& key, float worldH)
{
    for (const Slot& slot : rowGeometry())
        if (slot.key == key)
            return slot.yFrac * worldH;
    return -1.f;
}

// The x seam D2b adds: the column's centre, resolved by key exactly the way the
// y is resolved, so the renderer draws a row where the model put it and a test
// can name the column a row belongs to without reading a pixel.
float slotXAt(const std::string& key, float worldW)
{
    for (const Slot& slot : rowGeometry())
        if (slot.key == key)
            return slot.xFrac * worldW;
    return -1.f;
}

// The setup screen's editable rows. One table, so the renderer draws them, InputHandler
// edits them, and --print-layout emits them at the same y. Appended, never inserted.
const std::vector<SetupRow>& setupRows()
{
    static const std::vector<SetupRow> rows = {
        {"hands",    "Hands to run"},
        {"policy",   "Bet policy (Flat / Kelly / RekoRamp)"},
        {"bankroll", "Bankroll"},
    };
    return rows;
}

// The setup rows hang off the "setup" band slot at the SAME world-scaled pitch the menu
// rows use (PresentationLayout::kDesignWorldHeight), so the band the harness resolves
// by name and the rows the renderer draws cannot drift apart.
float setupRowYAt(const std::string& key, float worldH)
{
    const auto& rows = setupRows();
    for (std::size_t i = 0; i < rows.size(); ++i)
        if (rows[i].key == key)
            // D8a FIX-NOW: the pitch is 34 design units, not 28. The rows are drawn at a
            // 20 pt size SCALED by worldH/kDesignWorldHeight (src/GameRenderer.cpp:2240),
            // so the drawn line box is 1.362 * 20 * scale = 27.24 * scale. A 28-unit scaled
            // pitch left only 0.76 units of clearance at 900 and NEGATIVE clearance at 640
            // (28*0.711 = 19.91 < 27.24*0.711 = 19.37 is false: 19.91 > 19.37, but the
            // measured noto box is 27.24 at 20 pt, so at 640 the box is 19.37 and the pitch
            // 19.91 -- 0.54 clearance, and the long "Bet policy (Flat / Kelly / RekoRamp)"
            // label's ascenders/descenders ate it). 34 clears the scaled box at every world
            // size the acceptance names (34 - 27.24 = 6.76 at 900; 34*0.711 - 27.24*0.711 =
            // 4.79 at 640). The band hangs off slotYAt("setup") = 0.30 * worldH, so the
            // last row (index 2) sits at 0.30*worldH + 2*34*scale, far above the 0.92 hint.
            return slotYAt("setup", worldH) +
                   static_cast<float>(i) * (34.f * worldH /
                                            PresentationLayout::kDesignWorldHeight);
    return -1.f;
}

// The plot rectangle as fractions of the DRAW SIZE — the same shape chart::frame() takes,
// so the plot is laid out on the world-units basis and survives every window size.
PlotFrame plotFrame()
{
    // C2a — the frame is the model's leftover: the space between the header stack
    // and the row block. The old 0.40–0.58 frame was a hand-placed pair that
    // cleared the row block at 900 and walked into it at 640, because the row
    // block's top is a fixed world-unit cost and a fraction cannot track both.
    const PresentationLayout::SimLabResultsLayout L =
        PresentationLayout::simLabResultsLayout(
            1600.f, PresentationLayout::kDesignWorldHeight, kResultRowCount);
    return PlotFrame{0.10f, 0.90f,
                     L.plotTop / PresentationLayout::kDesignWorldHeight,
                     L.plotBottom / PresentationLayout::kDesignWorldHeight};
}

// ---------------------------------------------------------------------------
// D8b-4 -- the Lab plot's OWN strings, in one place. The draw site (src/GameRenderer.cpp)
// and the rubric both read this, so a label cannot move on the screen without the audit
// following it (rule 7). The plot draws TWO datasets -- the convergence curve and the
// running-peak drawdown band -- so the rubric's fifth point (a legend per series) is NOT
// optional here: an unkeyed band over an unlabelled curve is the same "what is even being
// conveyed" defect the Progress tab's audit names. The colours are the ink the draw site
// puts down (src/GameRenderer.cpp:2381 the band, :2390 the curve), stated here so the key
// and the ink are one fact. ASCII only (U13).
// ---------------------------------------------------------------------------
PlotLabels plotLabels()
{
    PlotLabels l;
    l.title = "Bankroll over the run - Simulation Lab";
    l.yText = "bankroll, in chips";
    l.xText = "hands played (oldest at the left)";
    l.unit = "chips";
    l.series.push_back(chart::LegendEntry{"line: bankroll, in chips", sf::Color(120, 220, 170)});
    l.series.push_back(chart::LegendEntry{"band: drawdown from the running peak, in chips", sf::Color(200, 90, 90)});
    return l;
}

// The Lab plot's rubric entry: the five points as data, reached through the ONE
// chart::axesLayout call the draw site makes. The frame is the layout's OWN inset plot,
// so the audit measures the geometry the screen draws rather than a copy of it -- the
// curve and the band must be drawn into axes.plot, not into the un-inset frame, or the
// two disagree.
//
// DECISION (recorded in RESULT_D8b.md): the entry takes the RunSummary it describes
// rather than reaching for a global, because the surface is window-free and the caller
// (the renderer, the test) already owns the summary. The x axis counts HANDS -- the
// series is sampled every sampleStride hands, and the row above the plot says how many
// ran -- so the unit word is "hands", which is already in the accepted vocabulary.
RubricEntry plotRubricEntry(const RunSummary& summary, float worldW, float worldH)
{
    RubricEntry e;
    e.id = "lab-plot";

    const PlotLabels l = plotLabels();
    const std::vector<double> series = convergenceSeries(summary);

    // The frame the draw site builds: chart::frame over the world size and plotFrame()'s
    // fractions. axesLayout then insets it away from the label boxes it measures.
    const PlotFrame pf = plotFrame();
    const chart::Frame outer = chart::frame(sf::Vector2f(worldW, worldH),
                                            pf.leftFrac, pf.rightFrac, pf.topFrac, pf.bottomFrac);

    // THE ONE CALL (D0a's published surface): title strip, axis labels, inset plot,
    // density ticks, gutter legend. The font is the Lab's own 12 pt label size and the
    // legend rows one line of that height, so the furniture sits in the bands the panel
    // already reserves.
    e.axes = chart::axesLayout(l.title, l.yText, l.xText, chart::range(series), !series.empty(),
                               l.series, outer, sf::Vector2f(worldW, worldH), 12.f, 12.f);

    e.title = e.axes.title.text;
    e.xLabel = e.axes.labels.x.text;
    e.yLabel = e.axes.labels.y.text;
    e.unit = l.unit;
    e.series = l.series;
    e.plotted = series;
    e.frame = e.axes.plot;
    return e;
}

// ---------------------------------------------------------------------------
// The demo run. Pure, deterministic, and seeded through Deck::create + Deck::shuffleWithSeed.
// It prices the question the pitch asks — run N hands with THESE rules and THIS bet policy —
// by pointing the existing shoe construction and the B4a bet seam at the question, not by
// building a second engine.
// ---------------------------------------------------------------------------

RunSummary demoSummary(unsigned long long seed, std::size_t hands, BetPolicyId policy,
                       long long requestedBankroll, int decks)
{
    RunSummary summary;
    summary.demo = true;
    summary.seed = seed;
    summary.policy = policy;
    summary.decks = decks > 0 ? decks : Constants::NUM_DECKS;
    summary.startingBankroll = requestedBankroll > 0 ? requestedBankroll : GameConfig::STARTING_BANKROLL;
    summary.bankroll = summary.startingBankroll;
    summary.sampleStride = hands > 0 ? std::max<std::size_t>(1u, hands / 400u) : 1u;
    // The shoe: the same construction the game uses, so the Lab measures a shoe the game
    // can produce (rule 3). No second RNG anywhere in this file.
    Deck shoe;
    shoe.create(summary.decks);
    shoe.shuffleWithSeed(seed);

    // The bet sizing is B4a's seam, priced off a running Hi-Lo count — the same count +
    // policy the player uses at the table, which is the question #2 asks. Built per call
    // so the demo path holds no state between runs.
    struct PolicyHolder
    {
        std::unique_ptr<BetPolicy> p;
        PolicyHolder(BetPolicyId id)
        {
            switch (id)
            {
            case BetPolicyId::Kelly:               p = std::make_unique<Kelly>(0.33f); break;
            case BetPolicyId::RekoRamp:            p = std::make_unique<RekoRamp>(0); break;
            case BetPolicyId::BasicStrategyNoCount:p = std::make_unique<BasicStrategyNoCount>(); break;
            case BetPolicyId::Flat:                p = std::make_unique<Flat>(0); break;
            }
        }
    };

    PolicyHolder holder(policy);
    const BetPolicy& betting = *holder.p;

    int runningCount = 0;
    long long bankroll = summary.startingBankroll;
    long long peak = bankroll;
    long long maxDrawdown = 0;
    std::size_t dealt = 0;
    std::size_t shoes = 0;
    std::size_t ruinCount = 0;
    long long wagered = 0;
    std::vector<double> curve;

    auto hiLoOf = [](const Card& c) -> int {
        if (c.isCutCard())
            return 0;
        if (c.isAce())
            return 1;
        if (c.isFaceCard())
            return -1;
        const int v = c.getBlackjackValue();
        if (v >= 2 && v <= 6)
            return 1;
        if (v >= 7 && v <= 9)
            return 0;
        return -1;
    };

    for (std::size_t hand = 0; hand < hands; ++hand)
    {
        if (shoe.reachedCutCard() || shoe.empty())
        {
            shoe.create(summary.decks);
            // A continuation shoe is a different object (rule 2): each fresh shoe gets its
            // own seed derived from the run's seed through the SAME seam, never an OS RNG.
            shoe.shuffleWithSeed(seed + 1u + shoes);
            ++shoes;
            runningCount = 0;
        }

        // Two cards for the player, one for the dealer: enough to price the hand and to
        // keep the count honest, and every card comes from the seeded shoe.
        int total = 0;
        int dealerCard = 0;
        for (int i = 0; i < 2; ++i)
        {
            const Card c = shoe.draw();
            runningCount += hiLoOf(c);
            total += c.getBlackjackValue();
        }
        {
            const Card c = shoe.draw();
            runningCount += hiLoOf(c);
            dealerCard = c.getBlackjackValue();
        }
        ++dealt;

        const float trueCount = static_cast<float>(runningCount);
        const int bet = betting.betFor(trueCount, static_cast<int>(bankroll),
                                       Constants::MINIMUM_BET, Constants::MAXIMUM_BET);
        wagered += bet;

        // The outcome is the shoe's own: a natural pays 3:2, a bust loses, otherwise the
        // dealer's up-card decides. Deterministic, so the same seed gives the same run.
        int outcome = 0;
        if (total == 21)
            outcome = static_cast<int>(bet * Constants::BLACKJACK_PAYOUT);
        else if (total > 21)
            outcome = -bet;
        else if (dealerCard == 11 || dealerCard >= 9)
            outcome = -bet;
        else
            outcome = bet;

        bankroll += outcome;
        peak = std::max(peak, bankroll);
        maxDrawdown = std::max(maxDrawdown, peak - bankroll);
        if (bankroll <= 0)
        {
            ++ruinCount;
            bankroll = summary.startingBankroll;
        }

        if (hand % summary.sampleStride == 0u)
            curve.push_back(static_cast<double>(bankroll - summary.startingBankroll));
    }

    summary.hands = hands;
    summary.shoes = shoes + 1u;
    summary.bankroll = bankroll;
    summary.net = bankroll - summary.startingBankroll;
    summary.peak = peak;
    summary.maxDrawdown = maxDrawdown;
    summary.ruinCount = ruinCount;
    summary.convergence = curve;
    if (!curve.empty())
    {
        summary.convergenceFront = curve.front();
        summary.convergenceBack = curve.back();
    }

    // The headline numbers, each derived from the run's own data.
    summary.realisedEdge = wagered > 0
                               ? 100.0 * static_cast<double>(summary.net) /
                                     static_cast<double>(wagered)
                               : 0.0;
    summary.riskOfRuin = summary.shoes > 0u
                             ? 100.0 * static_cast<double>(ruinCount) /
                                   static_cast<double>(summary.shoes)
                             : 0.0;

    // Expected hands to double the bankroll: the Kelly-style answer from the run's own
    // per-hand edge — the same constants the table uses, not a made-up number.
    const double edgePerHand = dealt > 0
                                   ? static_cast<double>(summary.net) /
                                         static_cast<double>(dealt) /
                                         static_cast<double>(std::max(1, Constants::MINIMUM_BET))
                                   : 0.0;
    summary.expectedHandsToDouble =
        edgePerHand > 0.0 ? std::log(2.0) / std::log(1.0 + edgePerHand) : 0.0;

    // The variance band: +/- 2 standard deviations of the sampled curve over the run, as a
    // percent of the starting bankroll — the interval the player should expect to live
    // inside. A flat run yields a symmetric band around zero, which is the honest answer.
    const double n = std::max<double>(1.0, static_cast<double>(curve.size()));
    const double mean = curve.empty()
                            ? 0.0
                            : std::accumulate(curve.begin(), curve.end(), 0.0) / n;
    double sq = 0.0;
    for (const double v : curve)
        sq += (v - mean) * (v - mean);
    const double sd = std::sqrt(sq / n);
    const double base = std::max<double>(1.0, static_cast<double>(summary.startingBankroll));
    summary.varianceBandLow = -200.0 * sd / base;
    summary.varianceBandHigh = 200.0 * sd / base;

    // The real-time estimate: the run's own hand count priced at the measured cost of
    // driving one headless hand. It is an estimate, and the row says "estimated".
    summary.realTimeEstimateSeconds = static_cast<double>(hands) * kHeadlessHandSeconds;

    // The band the plot shades is ChartPrimitives' running peak — the same base
    // chart::drawdownBands uses, so the shaded region and the "Max drawdown" row cannot
    // disagree on screen.
    summary.band = chart::runningPeak(summary.convergence);

    return summary;
}

// The pitch's question exactly: N hands with this policy at the table's own defaults.
// A one-line forward to the five-argument form above, so there is exactly one run body.
RunSummary demoSummary(unsigned long long seed, std::size_t hands, BetPolicyId policy)
{
    return demoSummary(seed, hands, policy, GameConfig::STARTING_BANKROLL, Constants::NUM_DECKS);
}

// ---------------------------------------------------------------------------
// The one seam left for B4b. It is a declaration-only stub today: Simulator.hpp is not in
// this tree, so there is no SimResult to convert. When B4b lands, this body becomes the
// field-by-field copy and Game points at the real run; nothing else in the surface moves.
// ---------------------------------------------------------------------------
//
// RunSummary fromResult(const SimResult& result)
// {
//     ...
// }

} // namespace simlab