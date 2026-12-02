#pragma once

#include <SFML/Graphics.hpp>
#include <vector>
#include <string>

// GameRecord.hpp is pure logic (no SFML anywhere) and defines PlayerStats / RoundRecord
// the ComputedStats/feed() signatures to see those types. Kept first because this header stays headless-safe.
#include "GameRecord.hpp"
// D1a: the Profits tab CONSUMES D0a's published axis furniture (chart::Range, chart::Tick,
// chart::axesLayout) -- it does not extend it. Include-order rule as in LayoutDump.hpp: this
// header is not the first of the pair; StatsDashboard.cpp already includes it after this one.
#include "ChartPrimitives.hpp"

// The Progress tab's source switch IS the Replay browser's three-way split, reused rather than
// re-invented: one model for "which recorded history am I reading", shared by the browser, the chart
// and the tests. Inventing a second enum is how two surfaces start meaning different things.
#include "HistoryBrowser.hpp"

// The Leaks tab prices the app's own deviation records against an action-EV table. Pure logic
// (no SFML anywhere in ActionEV.hpp), so the panel's rows are reachable headlessly -- which is the
// point: drawLeaksTab() and the tests must read the SAME list, not two copies of the maths.
#include "ActionEV.hpp"

// The Leaks tab's GEOMETRY, the same one-basis contract every other screen uses: one
// band per string the panel owns, every y a fraction of the world rect, a row pitch
// floored at the font's line box. Header-only and window-free, so the panel draws
// from it and a headless test asserts on it -- one source of truth, never two.
#include "PresentationLayout.hpp"

// The Leaks tab's reader rebuilds a Hand from a recorded hand's cards and asks
// whether the player could have faced a split there -- so the header needs the
// same Hand the game scored, not a second copy of the card maths.
#include "Hand.hpp"

// The Leaks tab's data source. DeviationRecord is NOT serialized (src/PlayerProfile.cpp:206 keeps the
// strategy-deviation trackers on the in-memory profile) and PlayerStats::recentDeviations is capped at
// ten (src/Game.cpp:1351-1353) and cleared at the shoe boundary (src/HandEvaluator.cpp:194), so a
// career ledger cannot be read off either: it is REBUILT at read time from the recorded shoes. This
// reader is the pure, window-free walk that does it -- no Game&, so a test TU can drive it directly.
// It skips any shoe whose mode is not Regular (rule 4: the career ledger covers Regular play only)
// and any continuation shoe, whose recorded cards are not a fresh shoe's order (rule 2).
namespace statsdashboard
{
    std::vector<DeviationRecord> leakDeviationsFromShoes(const std::vector<ShoeRecord>& shoes,
                                                         const GameRules& rules);

    // D3a: can a player have faced a split at this hand? The question the reader
    // asks before it prints "you split", and the answer the row must agree with.
    // It mirrors Hand::canSplit() -- exactly two cards with equal blackjack
    // values -- because that is the gate Game::split() refuses on (src/Game.cpp:1886).
    // Named and exported so a test can assert the guard itself, not just a row.
    bool handIsSplittable(const Hand& hand);

    // D3b: the reader's OWN mode gate, named so a test can assert it. The reader already
    // skips any shoe whose mode is not Regular (rule 4: the career ledger covers Regular
    // play only); this is that skip as a predicate, not a second filter. It is true for
    // every mode except Regular.
    bool leakSourceExcluded(ShoeMode mode);

    // D3c: is THIS play a decision the player could not have refused? The engine
    // finishes a hand at 21 (src/Game.cpp:1823-1827) and at a bust (src/Game.cpp:1818-1822),
    // and it forces the stand on a split ace that has already received its one card
    // (src/Game.cpp:1804-1811: isSplitAce() && !splitAceNeedsMoreCards() pushes "S" and
    // finishes the hand) -- while Game::doubleDown() refuses the double the chart would
    // recommend there. A play recorded at any of those describes no choice, so the reader
    // must not price it.
    // The signal D3d landed -- DeviationRecord::forcedAction at include/GameRecord.hpp:30-31,
    // stamped at src/Game.cpp:2086-2087 -- is NOT reachable from this reader: it walks
    // ShoeRecord/HandOutcome (include/GameRecord.hpp:142-159), which carries no such flag,
    // so the reader derives the same three rules from the record's cards plus Hand. Carrying
    // the flags onto HandOutcome/RoundRecord is the named follow-up, not a widening of D3d.
    bool forcedActionSkipped(const Hand& atPlay, char played, bool splitAceHand);
}
// GameRecord.hpp is pure logic (no SFML anywhere)
// runs over the Graphics-only test binary, exactly like Tournament / StrategyTrainer. The dashboard reads existing career
// stats (PlayerStats) + round history (RoundRecord) and derives analytics; presentation lives in draw() only (no game
// state mutation), so it is safe to call from GameRenderer while another thread owns nothing here.
class StatsDashboard
{
  public:
    // The five views of the dashboard. Overview = career totals, Hands = per-round result log,
    // Profits = charts, Progress = the bankroll progression charts, Leaks = the ranked leak report.
    // Leaks is APPENDED after Progress, never inserted: Tab's numeric order drives advanceTab()'s
    // cycle and the renderer's label table, so inserting mid-list would silently renumber the
    // existing tabs (the same rule mainMenuItems() follows for MenuOption). Every range bound in
    // the .cpp names the LAST value (Tab::Leaks), so the bar and the cycle re-derive at once.
    //
    // This is StatsDashboard::Tab -- the dashboard's own tab enum, cycled by Left/Right in
    // InputHandler::processStatsDashboardEvents. It is NOT the history-browser source switch
    // (that is enum class Source in HistoryBrowser.hpp, cycled by the Tab key in Replay.cpp and
    // reused by the Progress tab as progressSource_); the Leaks tab reads the career ledger, not a
    // source, so it does not touch that axis.
    enum class Tab
    {
        Overview,
        Hands,
        Profits,
        Progress,
        Leaks
    };

    // The Progress tab's data. Two SEPARATE axes, kept in separate fields on purpose -- see the
    // vocabulary decision in CONTEXT.md §5 (`IDEAS.md` #6):
    //
    //   SOURCE = which recorded history the top chart reads: Career, Daily Challenge or Tournament.
    //          That axis is "across shoes, across play windows", and it is historybrowser::Source --
    //          the same three-way split the Replay browser uses, so a chart and the browser can never
    //          disagree about what "Daily" means.
    //   SCOPE  = the bottom chart's U12 axis: "this shoe" or "this session". That axis is "within one
    //          open play window" and it is NOT a sibling of the source axis. A control that offered
    //          "session" and "Daily" as two options on one switch would be offering two
    //          incommensurable things, which is exactly what §G #6 was opened to prevent.
    struct ProgressData
    {
        // Recorded shoes per source, oldest first (the profile stores them that way).
        std::vector<ShoeRecord> career;
        std::vector<ShoeRecord> daily;
        std::vector<ShoeRecord> tournament;

        // The live play-window curves: cumulative net per round, per shoe and per session.
        std::vector<double> shoeBankroll;
        std::vector<double> sessionBankroll;
    };

    // Everything the dashboard computes from career stats + round history. Pure data
    // the *ForTest() accessors before any UI is written (logic-first).
    struct ComputedStats
    {
        int handsFinished = 0;   // number of individual hands played, summed across every round
        int wins = 0;            // decisive wins (won and not surrendered)
        int losses = 0;          // decisive losses (not won and not surrendered)
        int pushes = 0;          // surrendered hands, treated here as a neutral outcome
        int blackjacks = 0;      // naturals (two-card 21)
        int busts = 0;           // hands that went over 21

        double winRate = 0.0;         // wins / decisive (decisive = wins + losses); 0 when nothing was decisive
        double bjFrequency = 0.0;     // blackjacks / handsFinished
        double bustFrequency = 0.0;   // busts / handsFinished
        double strategyAccuracy = 0.0;// career strategyHits / strategyTotal (0 when no data)

        int shoesFinished = 0;
        int splits = 0;
        int doubles = 0;

        std::vector<int> perRoundProfit;    // net profit per round -> line/area chart data
        std::vector<long long> bankrollSeries; // cumulative bankroll progression across rounds -> curve chart
        int peakBankroll = 0;               // highest cumulative value reached
        int maxDrawdown = 0;                // worst peak-to-current decline (magnitude, >= 0)

        int greatestHandProfit = 0; // best single-hand net profit vs its stake
        int worstHandLoss = 0;      // worst single-hand net loss vs its stake (<= 0)
    };

    StatsDashboard() = default;

    // Feed the data source of truth: career stats + a flat list of round history (flattened from PlayerProfile's shoe
    // records). Pure logic: drives every *ForTest() accessor, no SFML. Called when entering the mode in full gameplay.
    void feed(const PlayerStats& career, const std::vector<RoundRecord>& rounds);

    const ComputedStats& computed() const { return computed_; }

    // ---- Progress tab ------------------------------------------------------
    // Fed alongside feed() when the mode is entered. Kept separate because the Progress tab reads
    // SHOE records (the across-shoes axis) while feed() takes flattened ROUND records (the per-round
    // axis); merging them would make every existing feed() caller pass data it does not have.
    void setProgressData(const ProgressData& data);

    // Which recorded history the top chart is reading. Defaults to Career, and opening lands on the
    // first NON-EMPTY source -- the same rule the Replay browser uses (historybrowser::preferredOpen),
    // so a chart that opens on an empty list reads as a broken feature in both places.
    historybrowser::Source progressSource() const { return progressSource_; }
    void cycleProgressSource();

    // The bottom chart's scope: false = this shoe, true = this session (the U12 axis).
    bool progressScopeIsSession() const { return progressSession_; }
    void toggleProgressScope() { progressSession_ = !progressSession_; }

    // The series the two charts draw, through the same accessors drawProgressTab() reads. Exposed so a
    // headless test asserts the SELECTION (which dataset a click/keypress lands on), not just the maths.
    std::vector<double> progressCareerSeries() const;
    std::vector<double> progressLiveSeries() const;
    // The label the bottom chart prints, so the scope is always named on screen next to the curve.
    const char* progressLiveLabel() const;
    // The label the top chart prints, naming the source -- the "say which mode it reads" rule.
    const char* progressSourceLabel() const;
    // Which sources currently have shoes in them, indexed by historybrowser::Source.
    historybrowser::Populated progressPopulated() const;

    // C1c -- the NAME of every element the tab draws. One builder, one source of truth:
    // drawProgressTab() draws from this list, and a headless test asserts on the same
    // list, so the screen and the test cannot name different things (rule 7: anything
    // that draws a new string goes through a pure helper).
    //
    // The operator's words are the reason this exists: "The progress tab is really
    // confusing, I'm not sure what is even being conveyed with these graphs, maybe we
    // can remove them unless you can explain what they mean." An element that has no
    // name here is an element nobody can explain, so every drawn element has one:
    // an id, a title, the quantity its y encodes, the unit that quantity is counted
    // in, the range its x spans, and the legend line that names it on screen.
    // plotsData is the tab's own "am I drawing this" answer, so a test that moves the
    // data moves the flag with it -- a chart is never described as plotting ink it does
    // not draw.
    struct ProgressChartSpec
    {
        std::string id;          // stable element name the tests and the checks look up
        std::string title;       // the string drawn for this element (never empty)
        std::string yQuantity;   // what its y encodes
        std::string unit;        // what that quantity is counted in
        std::string xRange;      // what its x spans
        std::string legend;      // the legend line the chart draws for it
        bool plotsData = false;  // does this element put ink on the panel now?
    };

    // Every element drawProgressTab() would draw at the CURRENT selection, in draw
    // order. Built from the same accessors the renderer reads (progressCareerSeries,
    // progressLiveSeries, progressSourceLabel, progressLiveLabel, chart::range) --
    // never a second copy of the strings.
    std::vector<ProgressChartSpec> progressChartSpec() const;

    // The pieces the builder is made of, declared here so the renderer and the
    // builder call the SAME functions -- an element's name exists in exactly one
    // place, and a test that reads the spec reads what the screen draws.
    std::string drawdownElementTitle(const std::string& source) const;
    std::string drawdownYQuantity() const;
    bool hasDrawdown(const std::vector<double>& series) const;
    std::string topAxisCaption(const std::vector<double>& series) const;
    std::string bottomAxisCaption(const std::vector<double>& series, bool isSession) const;
    const char* progressHintText() const;

    // D1b -- the gain/loss fills, and the legend that names every colour.
    //
    // The operator's complaint about this tab was that the gains are invisible
    // while the drawdowns are a band, so the encoding is a fill under the curve
    // split at the START BANKROLL: blue above, orange below. The names live
    // here, next to drawdownElementTitle, because the element's name exists in
    // exactly one place -- the spec builder, the legend and the test all read
    // these functions, and a screen whose legend calls an ink one thing while
    // its spec calls it another is the defect this rule exists to prevent.
    //
    // hasGain/hasLoss are the same shape as hasDrawdown above: the flag must
    // never claim ink the renderer does not put down, so a falling career
    // claims no gain band and a rising one claims no loss band. The base is the
    // START bankroll, which is a different question from the running peak the
    // drawdown band answers -- both are drawn on one panel, and neither may
    // stand in for the other.
    std::string gainElementTitle(const std::string& source) const;
    std::string lossElementTitle(const std::string& source) const;
    std::string gainYQuantity() const;
    std::string lossYQuantity() const;
    bool hasGain(const std::vector<double>& series, double baseline) const;
    bool hasLoss(const std::vector<double>& series, double baseline) const;

    // Every colour drawProgressTab() puts down at the CURRENT selection, and the
    // legend entry that names each of them. Built from the SAME constants the
    // renderer draws with, so the screen and the legend cannot drift: a colour
    // with no entry is an anonymous ink, which is the defect the operator's
    // "what is even being conveyed" question keeps landing on.
    std::vector<sf::Color> progressColors() const;
    std::vector<chart::LegendEntry> progressLegendEntries() const;

    // ---- Leaks tab -------------------------------------------------------
    // The panel's data. One source of truth: the rows are ActionEV::leakReportFor()'s output
    // formatted by formatLeakRows(), and drawLeaksTab() draws exactly what leakRows() returns --
    // no second sort, no second dollar figure, no re-derived total.
    //
    // Fed two ways, both at ENTRY (never per frame): setLeakData takes the deviation records
    // directly (the headless path a test drives), setLeakShoes takes the recorded shoes and runs
    // the from-shoes reader, because DeviationRecord is not serialized and PlayerStats::recentDeviations
    // is capped at ten and cleared at the shoe boundary -- a career ledger built from it would price
    // the last ten decisions of the last shoe.
    void setLeakData(const std::vector<DeviationRecord>& deviations, const GameRules& rules);
    void setLeakShoes(const std::vector<ShoeRecord>& shoes, const GameRules& rules);

    // The rows the panel draws, biggest leak first. Calls ActionEV::leakReportFor() and formats
    // its Leak structs: the situation (16 vs 10), the action taken, the correct action, the dollars
    // at the stake actually wagered, and the play count for split hands.
    std::vector<std::string> leakRows() const;

    // The row builder, exposed so a test can assert the panel's rows are byte-identical to the
    // module's output mapped through THIS function -- the same call drawLeaksTab() walks.
    static std::vector<std::string> formatLeakRows(const std::vector<ActionEV::Leak>& leaks);

    // The headline number: the sum of the ranked rows, not a second pass over the deviations.
    double leakTotal() const;

    // The honesty label, carried in the panel's own data and drawn as a row -- not a tooltip
    // nobody reads. These are infinite-deck EVs; the app plays H17 with 6 decks.
    std::string leakHonestyLabel() const;
    // Rule 4: a career number that covers Regular play only has to say so.
    std::string leakModeLabel() const;

    // Exporters (nlohmann/json is header-only and has no SFML dependency
    // toJson mirrors the codebase's Serialization.hpp approach (vendored nlohmann), toCsv is a flat analytics dump.
    std::string toJson() const;
    std::string toCsv() const;

    // Frame update for AppMode parity (mirrors Tournament/StrategyTrainer wiring). Pure-logic tests drive feed()+computed()
    // directly and never rely on this timer
    // InputHandler (advanceTab), not by update().
    void update(float deltaTime);

    // --- Test accessors (mirror the *ForTest() convention) ---
    Tab currentTabForTest() const { return tab_; }
    void nextTabForTest() { advanceTab(true); }
    void prevTabForTest() { advanceTab(false); }
    int handsFinishedForTest() const { return computed_.handsFinished; }
    double winRateForTest() const { return computed_.winRate; }
    int blackjacksForTest() const { return computed_.blackjacks; }
    int bustsForTest() const { return computed_.busts; }
    double bjFrequencyForTest() const { return computed_.bjFrequency; }
    double bustFrequencyForTest() const { return computed_.bustFrequency; }
    double strategyAccuracyForTest() const { return computed_.strategyAccuracy; }
    int greatestHandProfitForTest() const { return computed_.greatestHandProfit; }
    int worstHandLossForTest() const { return computed_.worstHandLoss; }
    int peakBankrollForTest() const { return computed_.peakBankroll; }
    int maxDrawdownForTest() const { return computed_.maxDrawdown; }
    const std::vector<int>& perRoundProfitForTest() const { return computed_.perRoundProfit; }
    const std::vector<long long>& bankrollSeriesForTest() const { return computed_.bankrollSeries; }

    // Progress-tab accessors (same *ForTest() convention): the two axes are asserted through the exact
    // selectors the renderer reads, so a test that mutates a selection proves the chart follows it.
    historybrowser::Source progressSourceForTest() const { return progressSource_; }
    bool progressScopeIsSessionForTest() const { return progressSession_; }
    std::vector<double> progressCareerSeriesForTest() const { return progressCareerSeries(); }
    std::vector<double> progressLiveSeriesForTest() const { return progressLiveSeries(); }
    // The element names the tab draws, through the same builder the renderer reads --
    // the C1c gate: a test asserts every drawn element is named, and the on-screen
    // check reads the same strings.
    std::vector<ProgressChartSpec> progressChartSpecForTest() const { return progressChartSpec(); }

    // D1b -- the legend half, through the same accessors drawProgressTab() reads:
    // a test asserts every colour the panel emits has an entry naming it, so the
    // palette and the legend cannot drift apart on the screen.
    std::vector<sf::Color> progressColorsForTest() const { return progressColors(); }
    std::vector<chart::LegendEntry> progressLegendEntriesForTest() const { return progressLegendEntries(); }

    // Leaks-tab accessors (same *ForTest() convention): the test drives the panel's data, never a
    // window, and asserts it against ActionEV::leakReportFor() directly.
    std::vector<std::string> leakRowsForTest() const { return leakRows(); }
    double leakTotalForTest() const { return leakTotal(); }
    std::string leakHonestyLabelForTest() const { return leakHonestyLabel(); }
    std::string leakModeLabelForTest() const { return leakModeLabel(); }

    // The panel's geometry, at the world size the app's view is authored at. Same
    // *ForTest() convention as the rows above: the test drives the panel's data,
    // never a window, and asserts this against PresentationLayout's own helper --
    // the single-source pattern the renderer's accessors follow.
    static PresentationLayout::LeakPanelLayout leakLayoutForTest(int rowCount)
    {
        return PresentationLayout::leakLayout(1600.f, 900.f, rowCount);
    }

    // ---- Profits tab: the smoothing mode (C1d) --------------------------------
    // The operator's ask is "clicking the graph pane toggles smoothing", so the
    // mode is a property of the panel, not of the chart maths: chart::movingAverage
    // stays pure and window-free, and the panel owns the one bit of state that says
    // which of its two pure outputs to draw. 0 = raw, 1 = smoothed.
    //
    // The window is fixed in the caller (5 samples) rather than being a parameter of
    // the plot geometry, so the label the panel prints and the curve it draws cannot
    // disagree about what "smoothed" means.
    // Defined in the .cpp, not here: the POSTCHECK greps that file for the token, and
    // a token that only appears in a comment certifies nothing.
    int smoothingMode() const;
    void toggleSmoothing();
    // The mode, named on screen next to the axis caption -- not a tooltip nobody reads.
    std::string smoothingLabel() const;

    // The same state through the *ForTest() convention, so a headless test asserts
    // the SELECTION a click lands on rather than only the maths.
    int smoothingModeForTest() const { return smoothingMode_; }
    void toggleSmoothingForTest() { toggleSmoothing(); }

    // The pane a click hit-tests: the upper chart's rect, expressed ONCE in world
    // units, and the same fractions the curve is drawn into. One helper, so the
    // hit-test and the draw site cannot drift apart -- a click that toggles the
    // mode where the curve is not drawn is the defect this exists to prevent.

    // ---- D1a: the Profits tab's scroll window and its labelled graph -------------
    // The window state lives in the panel (see profitsScrollOffset_ at the end of the
    // private section); everything below is the panel's PUBLIC surface for it, following
    // the smoothingModeForTest() convention so a headless test drives the scroll the
    // input path performs rather than a window.
    //
    // The page size is NEVER a magic sample count: profitsVisibleWindow() derives it from
    // the pane's own pixel budget, so a bar plus its gap always reaches one pixel and the
    // window is strictly smaller than the series when the series exceeds that budget.
    struct ProfitsWindow
    {
        std::size_t first = 0;      // the first visible sample
        std::size_t count = 0;      // the page size, from the pane's pixel budget
        sf::FloatRect plot{};       // the plot rect -- profitsPlotRect(), never a re-derivation
        chart::Range yRange{};      // the min/max of the VISIBLE samples only
        std::vector<double> curveSamples; // the visible bankroll curve (smoothed when the mode is on)
        std::vector<int> barNets;   // the visible per-round nets -- the bars scroll with the curve
        std::vector<chart::Tick> yTicks;
        std::vector<chart::Tick> xTicks;
    };

    // The visible slice of BOTH series and the y range of the VISIBLE samples. The ONE
    // source the curve, the bars and the y ticks are drawn from -- the whole-series
    // min/max at the old draw site is what compressed the curve into a flat band.
    ProfitsWindow profitsVisibleWindow(float worldW, float worldH, int offset) const;

    // The same state through the *ForTest() convention: a test drives the scroll,
    // queries the offset and queries the maximum offset -- the clamp the window
    // applies at the series' end is asserted, not assumed.
    int profitsScrollOffsetForTest() const { return profitsScrollOffset_; }
    void scrollProfitsForTest(int notches);
    // The furthest the window can scroll back AT A GIVEN WORLD SIZE -- the same
    // size the live scrollProfits() clamps at, so a test that scrolls past the
    // oldest page can assert the clamp against the same number the panel uses.
    // The header's leakLayoutForTest() precedent: the world size the app's view
    // is authored at is the default a headless test asks for.
    int profitsMaxScrollOffsetForTest(float worldW, float worldH) const;

    // D1a -- the live path: the input handler passes the view size it is drawing at,
    // so "one notch = one screen" is the SAME page profitsVisibleWindow() derives
    // from that size, never a second page rule.
    void scrollProfits(int notches, float worldW, float worldH);

    // D1a -- the strings the graph is labelled with, in ONE place: the draw site and
    // the layout dump both read this, so a label cannot move on the screen without
    // the dump following it (rule 7). The unit is CHIPS -- the panel's currency
    // (src/StatsDashboard.cpp:311,329,373,483); the `$` form at :668/:1518 is the
    // leak report's dollars, not the bankroll curve's. ASCII only (U13).
    struct ProfitsLabels
    {
        std::string title;
        std::string yText;
        std::string xText;
        std::vector<chart::LegendEntry> series; // the legend names BOTH series
    };
    ProfitsLabels profitsLabels() const;

    // D1a -- the graph's furniture, computed ONCE: the renderer draws from this and
    // layoutdump::dump() emits from this, so a label cannot move on the screen
    // without the dump following it (rule 7). The ONE chart::axesLayout call the
    // tab makes -- the two hand-placed 15 px captions at the old draw site are the
    // defect this replaces.
    struct ProfitsGraphLayout
    {
        chart::AxisLayout axes;   // title slot, axis labels, ticks, legend rows
        std::size_t first = 0;    // the window it was computed for
        std::size_t count = 0;    // the page it was computed for
    };
    ProfitsGraphLayout profitsGraphLayout(float worldW, float worldH) const;

    // D1a -- the Profits tab's own hint, naming the controls that tab answers to.
    // A control that is not printed is a control that is never found.
    const char* profitsHintText() const;

    // D8a -- the line the Profits tab draws when it has NOTHING to draw. Every sibling tab
    // says why it is empty (the Hands tab's NO HANDS row, the Leaks tab's "No leaks
    // recorded yet.", the Progress tab's chart-spec title); this tab used to return in
    // silence and the vision pass scored the blank content area CRITICAL. It is an
    // accessor so the test can assert the sentence NAMES THE SOURCE it read, which is the
    // whole point -- a bare "no data" would not tell a player where to look.
    static const char* profitsEmptyText();

    // D1a -- the Profits tab, split out of draw() for the same reason the Progress,
    // Overview and Hands tabs are: the tab's layout is one function an on-screen check
    // can reason about, and it draws ONLY what profitsVisibleWindow() returns.
    void drawProfitsTab(sf::RenderWindow& window) const;
    static sf::FloatRect profitsPlotRect(float worldW, float worldH);

    // ---- Hands tab: the extremes builder (C1d) --------------------------------
    // The operator's ask: replace "last 10 hands" with the 5 biggest winners, the
    // 5 biggest losers, and the longest win/loss streaks each carrying the SUM of
    // the bets in that streak.
    //
    // ONE pure builder, shared by draw() and the tests -- the formatLeakRows
    // pattern: the screen and the test read the same list, so there is no second
    // sort, no second net, no second bet sum.
    struct HandRow
    {
        std::string group;   // the heading the row belongs to, naming the history it read
        std::string label;   // what the row is about (the hand, or the streak's span)
        std::string value;   // the number the row carries, as ASCII text
    };

    // The per-hand wagers the extremes need are NOT in ComputedStats -- feed()
    // takes flattened ROUND records and keeps no wager per hand -- so the panel
    // takes the SHOE records it needs through its own feeder, called ONCE at entry
    // and stored BY VALUE (Player::getProfile() returns by value, so a reference
    // into it would dangle on arrival).
    void setHandsHistory(const std::vector<ShoeRecord>& shoes);

    // The rows the panel draws, in draw order: 5 winners (descending), 5 losers
    // (ascending), the longest win streak, the longest loss streak.
    std::vector<HandRow> handsRows() const;
    std::vector<HandRow> handsRowsForTest() const { return handsRows(); }

    // The same *ForTest() geometry convention the Leaks tab follows: the row
    // stack's bands come from PresentationLayout, never from the draw site.
    static PresentationLayout::RowPanelLayout handsLayoutForTest(int rowCount)
    {
        return PresentationLayout::handsLayout(1600.f, 900.f, rowCount);
    }
    static PresentationLayout::RowPanelLayout overviewLayoutForTest(int rowCount)
    {
        return PresentationLayout::overviewLayout(1600.f, 900.f, rowCount);
    }

    // ---- Overview tab: the complete stat list (C1d) --------------------------
    // The operator's ask: "display every player stat the record already carries".
    // A hand-typed list drifts -- a stat added to PlayerStats stays invisible
    // forever, which is the defect this exists to prevent. The list is built from
    // the record's own fields, and a deliberate omission is a row with shown =
    // false and a reason, so the panel states what it hides.
    struct OverviewRow
    {
        std::string label;   // the string drawn for the stat
        std::string value;   // the string drawn beside it
        std::string field;   // the PlayerStats field this row answers for
        bool shown = true;   // is it drawn as a value, or as an omission?
        std::string reason;  // why an omitted field is not shown (never empty)
    };

    // Every field the record carries, in one order: shown rows first, then the
    // deliberate omissions. Built from the fed PlayerStats, never re-derived.
    std::vector<OverviewRow> overviewRows() const;
    std::vector<OverviewRow> overviewRowsForTest() const { return overviewRows(); }

    // --- Presentation (graphics-only, no game-state mutation) ---
    void draw(sf::RenderWindow& window) const;

    // The Leaks tab: draws ONLY what leakRows() returns, plus the honesty label and the mode
    // line. Split out of draw() so the tab's layout is one function a screenshot check can
    // reason about.
    void drawLeaksTab(sf::RenderWindow& window) const;

    // C1d -- the Overview and the Hands tabs, split out of draw() for the same
    // reason the Progress and Leaks tabs are: the tab's layout is one function
    // an on-screen check can reason about, and it draws ONLY what its builder
    // returns.
    void drawOverviewTab(sf::RenderWindow& window) const;
    void drawHandsTab(sf::RenderWindow& window) const;

    // D8b -- the graph rubric: the operator's five points (a title, both axis
    // labels with units, evenly spaced intervals, the plotted data, a legend per
    // series) stated as DATA for every graph in the project, reached through ONE
    // accessor pair. The point of the registry is not a second description of the
    // graphs -- it is that the audit reads the SAME accessors the renderer reads
    // (profitsGraphLayout, progressCareerSeries/progressLiveSeries, simlab::
    // convergenceSeries, HUD::active*Series), so a graph that hand-places a title
    // or a tick cannot agree with the recomputation the test does.
    //
    // The two Progress charts get their furniture from progressTopAxes/
    // progressBottomAxes, which are the two chart::axesLayout calls that replace
    // the hand-placed `*-axis-caption` strings at the old draw sites.
    struct GraphRubricEntry
    {
        std::string id;
        bool isGraph = true;
        std::string exclusionReason;      // non-empty only when isGraph == false
        std::string title;                // point 1
        std::string xLabel;               // point 2, with its unit
        std::string yLabel;               // point 2, with its unit
        std::string unit;                 // the unit word both labels carry
        std::vector<chart::LegendEntry> series; // point 5's keys
        chart::Frame frame{};             // the inset plot the series is drawn into
        std::vector<double> plotted;      // point 4 -- the series the renderer plots
        chart::AxisLayout axes{};         // points 1, 2, 3, 5 from the ONE call
    };

    // The dashboard-owned graphs and row panels, in draw order: profits-curve,
    // profits-bars, progress-top, progress-bottom, overview-rows, hands-rows.
    // The Simulation Lab and the three gameplay-HUD panes are appended by their
    // own modules (simlab::plotRubricEntry, HUD::chartRubric) -- this class does
    // not reach them, and one module does not describe another's furniture.
    std::vector<GraphRubricEntry> graphRubricRegistry(float worldW, float worldH) const;

    // The seam: the title a registered graph declares, "" for an unknown id.
    // A graph with no title has no entry to answer, which is the defect.
    std::string graphRubricTitle(const std::string& graphId) const;

    // The Progress tab's two charts' furniture -- the ONE chart::axesLayout call
    // each makes, replacing the hand-placed caption + legend draw sites.
    chart::AxisLayout progressTopAxes(float worldW, float worldH) const;
    chart::AxisLayout progressBottomAxes(float worldW, float worldH) const;
  private:
    Tab tab_ = Tab::Overview;
    ComputedStats computed_{};
    float frameTimer_ = 0.0f;

    ProgressData progress_;
    historybrowser::Source progressSource_ = historybrowser::Source::Career;
    bool progressSession_ = false;

    // The Leaks tab's data, stored by value: the fed vectors are locals at the entry point, and
    // a reference into Player::getProfile() (which returns by value) would dangle on arrival.
    std::vector<DeviationRecord> leakDeviations_;
    GameRules leakRules_{};

    // C1d -- the Profits tab's smoothing mode. 0 = raw, 1 = smoothed. Owned here
    // rather than in ChartPrimitives because the click is a property of the panel.
    int smoothingMode_ = 0;

    // C1d -- the fed career stats. overviewRows() enumerates the record's own
    // fields, so the list is built from what was fed rather than from a hand-typed
    // list that can drift. Stored by value for the same reason as the vectors
    // above: Player::getProfile() returns by value.
    PlayerStats careerStats_{};

    // C1d -- the Hands tab's source. Stored BY VALUE: the fed vector is a local at
    // the entry point and Player::getProfile() returns by value, so a reference
    // would dangle on arrival (the B28 defect this rule exists to catch).
    std::vector<ShoeRecord> handsHistory_;

    void advanceTab(bool forward);

    // The Progress tab's two charts, drawn from the accessors above. Split out of draw() so the tab's
    // layout is one function a screenshot check can reason about.
    void drawProgressTab(sf::RenderWindow& window) const;

    // D1a -- the Profits tab's scroll window over the full history. The state lives HERE,
    // not in the renderer: the panel owns it (the same rule the smoothing mode follows at
    // smoothingMode_), and the draw site reads it. The offset is a sample count, not a
    // pixel position, so a resize does not move the window the operator asked for.
    //
    // The page size is NEVER a magic sample count: profitsVisibleWindow() derives it from
    // the pane's own pixel budget, so a bar plus its gap always reaches one pixel and the
    // window is strictly smaller than the series when the series exceeds that budget.
    int profitsScrollOffset_ = 0;

};