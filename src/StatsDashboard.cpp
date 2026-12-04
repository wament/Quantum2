#include "StatsDashboard.hpp"

#include <nlohmann/json.hpp>
#include <sstream>
#include <algorithm>
#include <cstdlib>
#include <array>
#include <functional>
#include <iomanip>

#include "Hand.hpp"
#include "GameRecord.hpp"   // computeCareerStats: single record-derived source of truth for dashboard career totals
#include "ChartPrimitives.hpp"   // the Progress tab's geometry: pure, window-free, headless-testable
#include "BasicStrategy.hpp"   // the Leaks tab's reader: the advisor's own recommendation, so the panel and the advisor cannot name two different correct plays
#include "FontManager.hpp"
#include "TextDraw.hpp"   // R1: the ONE text-drawing layer (drawText / centeredText / drawSwatch)
// The Leaks tab's GEOMETRY: one band per string the panel owns, every y a fraction
// of the world rect, a row pitch floored at the font's line box. Pure and window-
// free, so the same helper a headless test asserts on is the one drawLeaksTab()
// reads -- the panel cannot keep a second copy of the maths.
#include "PresentationLayout.hpp"
#include <cmath>   // C1d: std::sqrt for the std dev the record's own accumulators imply

using json = nlohmann::json;

namespace
{
    // Stream any arithmetic value to its canonical textual form. Lets heterogeneous CSV metric fields (ints + floats) share one
    // formatting path so each row can be a plain {name, string} pair; the bytes match streaming the field directly into os.
    template <typename T>
    std::string csvValue(const T& v)
    {
        std::ostringstream os;
        os << v;
        return os.str();
    }

    // Reconstruct a Hand from its recorded cards
    // game scores it), rather than re-implementing card-value logic. addCard() only pushes back
    Hand handFromCards(const std::vector<Card>& cards)
    {
        Hand h;
        for (const auto& c : cards)
            h.addCard(c);
        return h;
    }

    // The rect this dashboard draws INTO, in WORLD units.
    //
    // Game::gameView is a FIXED 1600x900 world rect whose viewport is letterboxed into the OS window
    // (resizeView), so window pixels and world units coincide at exactly ONE size, 1600x900. The
    // renderer's own rule (GameRenderer.cpp, U11) is "draw in WORLD units ... every layout call site
    // must use [the view], never window.getSize()". This file did not follow it: at 900x560 the whole
    // panel drew at 56% scale into the top-left of the window, with the right 394px and bottom 222px
    // showing backdrop -- U3's defect class, which the menu/achievements/rules screens were moved off
    // and the dashboard never was. The view the window is currently drawing with IS the world, so its
    // size is the layout basis; the guard mirrors worldSizeOf's for a not-yet-created view.
    sf::Vector2f worldDrawSize(const sf::RenderWindow& window)
    {
        const sf::Vector2f view = window.getView().getSize();
        return (view.x > 0.0f && view.y > 0.0f)
                   ? view
                   : sf::Vector2f(static_cast<float>(window.getSize().x),
                                  static_cast<float>(window.getSize().y));
    }

    // The recorded-shoe vector for one Progress-tab source. One function, so the chart, the populated
    // probe and any future reader cannot disagree about which vector a source names.
    const std::vector<ShoeRecord>& shoesForSource(const StatsDashboard::ProgressData& d, historybrowser::Source source)
    {
        switch (source)
        {
        case historybrowser::Source::Daily:
            return d.daily;
        case historybrowser::Source::Tournament:
            return d.tournament;
        case historybrowser::Source::Career:
            break;
        }
        return d.career;
    }
}

void StatsDashboard::feed(const PlayerStats& career, const std::vector<RoundRecord>& rounds)
{
    computed_ = ComputedStats{};
    // C1d: the Overview tab enumerates the record's own fields, so it needs what
    // was fed. Stored by value -- Player::getProfile() returns by value.
    careerStats_ = career;
    // Career-context numbers that aren't record-derived still come straight from the saved profile (splits/doubles/shoesFinished).
    computed_.shoesFinished = career.shoesFinished;
    computed_.splits = career.splits;
    computed_.doubles = career.doubles;

    long long cumulative = 0;   // running bankroll proxy built from successive round net profits
    int peak = 0;               // highest cumulative value reached (baseline is 0)
    int worstDrawdown = 0;      // magnitude of the deepest peak-to-current decline (>= 0)

    for (const auto& round : rounds)
    {
        const int roundProfit = round.netProfit();   // sum of every playerHand's net across the round
        computed_.perRoundProfit.push_back(roundProfit);
        cumulative += roundProfit;
        computed_.bankrollSeries.push_back(cumulative);

        if (cumulative > peak)
            peak = static_cast<int>(cumulative);
        const int drawdown = peak - static_cast<int>(cumulative);
        if (drawdown > worstDrawdown)
            worstDrawdown = drawdown;
    }

    // Career totals come from the single record-derived source of truth: computeCareerStats. This removes the duplicate
    // win/loss/push/blackjack/handsFinished/greatest-hand recompute that used to live here and makes the dashboard match the
    // profile's human-seat accounting exactly
    // flag surrender, so a pushed hand with won=true was counted as a win). busts is chart-level card detection kept out of
    // PlayerStats; per-round bankroll/profit stay here because they're round-over-seat chart data, not career totals.
    ShoeRecord shoe;
    shoe.rounds = rounds;
    const PlayerStats cs = computeCareerStats(shoe);
    computed_.wins = cs.wins;
    computed_.losses = cs.losses;
    computed_.pushes = cs.pushes;
    computed_.blackjacks = cs.blackjacks;
    computed_.handsFinished = cs.handsFinished;
    computed_.greatestHandProfit = cs.greatestHand;
    computed_.worstHandLoss = cs.greatestHandLoss;

    for (const auto& round : rounds)
        for (const auto& hand : round.playerHands)
            if (handFromCards(hand.cards).isBust())
                computed_.busts++;

    const int decisive = computed_.wins + computed_.losses;
    computed_.winRate = decisive > 0 ? static_cast<double>(computed_.wins) / decisive : 0.0;
    computed_.bjFrequency = cs.handsFinished > 0 ? static_cast<double>(cs.blackjacks) / cs.handsFinished : 0.0;
    computed_.bustFrequency = cs.handsFinished > 0 ? static_cast<double>(computed_.busts) / cs.handsFinished : 0.0;
    if (career.strategyTotal > 0)
        computed_.strategyAccuracy = static_cast<double>(career.strategyHits) / career.strategyTotal;

    computed_.peakBankroll = peak;
    computed_.maxDrawdown = worstDrawdown;
}

std::string StatsDashboard::toJson() const
{
    json j = {
        {"handsFinished", computed_.handsFinished},
        {"wins", computed_.wins},
        {"losses", computed_.losses},
        {"pushes", computed_.pushes},
        {"blackjacks", computed_.blackjacks},
        {"busts", computed_.busts},
        {"winRate", computed_.winRate},
        {"bjFrequency", computed_.bjFrequency},
        {"bustFrequency", computed_.bustFrequency},
        {"strategyAccuracy", computed_.strategyAccuracy},
        {"shoesFinished", computed_.shoesFinished},
        {"splits", computed_.splits},
        {"doubles", computed_.doubles},
        {"greatestHandProfit", computed_.greatestHandProfit},
        {"worstHandLoss", computed_.worstHandLoss},
        {"peakBankroll", computed_.peakBankroll},
        {"maxDrawdown", computed_.maxDrawdown},
        {"perRoundProfit", computed_.perRoundProfit},
        {"bankrollSeries", computed_.bankrollSeries}
    };
    return j.dump(2);
}

std::string StatsDashboard::toCsv() const
{
    std::ostringstream os;
    os << "metric,value\n";
    // One pre-formatted line per metric, mirroring toJson()'s data-driven table instead of 17 near-identical `os << name,value`
    // lines. Each string is the row already assembled ("name," + streamed value)
    // path; output is byte-for-byte identical to streaming the field directly into os.
    const std::array<std::string, 17> rows = {
        "hands_finished," + csvValue(computed_.handsFinished),
        "wins," + csvValue(computed_.wins),
        "losses," + csvValue(computed_.losses),
        "pushes," + csvValue(computed_.pushes),
        "blackjacks," + csvValue(computed_.blackjacks),
        "busts," + csvValue(computed_.busts),
        "win_rate," + csvValue(computed_.winRate),
        "bj_frequency," + csvValue(computed_.bjFrequency),
        "bust_frequency," + csvValue(computed_.bustFrequency),
        "strategy_accuracy," + csvValue(computed_.strategyAccuracy),
        "shoes_finished," + csvValue(computed_.shoesFinished),
        "splits," + csvValue(computed_.splits),
        "doubles," + csvValue(computed_.doubles),
        "greatest_hand_profit," + csvValue(computed_.greatestHandProfit),
        "worst_hand_loss," + csvValue(computed_.worstHandLoss),
        "peak_bankroll," + csvValue(computed_.peakBankroll),
        "max_drawdown," + csvValue(computed_.maxDrawdown)
    };
    for (const auto& line : rows)
        os << line << '\n';

    os << "\nround_index,net_profit,cumulative_bankroll\n";
    for (std::size_t i = 0; i < computed_.perRoundProfit.size(); ++i)
        os << i << ',' << computed_.perRoundProfit[i] << ',' << computed_.bankrollSeries[i] << "\n";
    return os.str();
}

// ---------------------------------------------------------------------------
// Progress tab: the two axes, kept apart.
//
// The top chart is the ACROSS-SHOES axis and always names the source it reads (Career / Daily
// Challenge / Tournament) -- the rule MS1 created: career longHistory is Regular-only, so a chart that
// reads "the history" without saying which one silently omits Daily and tournament play.
// The bottom chart is the WITHIN-WINDOW axis (U12's per-shoe vs per-session) and always names its
// scope. The two axes are on separate controls; neither is ever offered as an option of the other.
// ---------------------------------------------------------------------------
void StatsDashboard::setProgressData(const ProgressData& data)
{
    progress_ = data;
    // Opening lands on the first NON-EMPTY source, exactly like the Replay browser: a chart that opens
    // on an empty list reads as a broken feature. Career is preferred when it has shoes.
    progressSource_ = historybrowser::preferredOpen(historybrowser::Source::Career, progressPopulated());
    progressSession_ = false;
}

historybrowser::Populated StatsDashboard::progressPopulated() const
{
    historybrowser::Populated populated{};
    populated[static_cast<int>(historybrowser::Source::Career)] = !progress_.career.empty();
    populated[static_cast<int>(historybrowser::Source::Daily)] = !progress_.daily.empty();
    populated[static_cast<int>(historybrowser::Source::Tournament)] = !progress_.tournament.empty();
    return populated;
}

void StatsDashboard::cycleProgressSource()
{
    // Skipping empty sources is the point: the three histories are populated by three different session
    // kinds, so "exactly one is non-empty" is the common case. When nothing else has shoes this returns
    // the current source unchanged, which makes the keypress a no-op rather than a flicker.
    progressSource_ = historybrowser::nextNonEmpty(progressSource_, progressPopulated());
}

std::vector<double> StatsDashboard::progressCareerSeries() const
{
    // The one function that maps a source to a vector, shared with the populated probe.
    return chart::careerSeries(shoesForSource(progress_, progressSource_));
}

std::vector<double> StatsDashboard::progressLiveSeries() const
{
    return progressSession_ ? progress_.sessionBankroll : progress_.shoeBankroll;
}

const char* StatsDashboard::progressLiveLabel() const
{
    // ASCII only: this reaches sf::Text (U13 -- SFML 3 decodes std::string as ANSI).
    return progressSession_ ? "Bankroll this session (one open play window)"
                            : "Bankroll this shoe (resets at the shoe boundary)";
}

const char* StatsDashboard::progressSourceLabel() const
{
    return historybrowser::label(progressSource_);
}

// ---------------------------------------------------------------------------
// D1b -- the Progress tab's PALETTE, in one place.
//
// Every Progress ink is routed through these constants, so the screen and the
// legend cannot drift: progressColors()/progressLegendEntries() are built from
// the SAME values drawProgressTab() draws with, and a colour that exists only
// at a draw site is an anonymous ink nobody can name.
//
// The two directions of the SAME quantity get two hues that differ in HUE, not
// only in luminance -- Okabe-Ito blue and orange, which deuteranopes and
// protanopes tell apart (red/green is the pair they cannot). The old drawdown
// fill was red (120,40,40,120); the panel now carries no red at all, and the
// drawdown band -- whose GEOMETRY is unchanged, peak-to-trough -- takes the
// loss orange, because a drawdown is a loss.
namespace
{
    const sf::Color kProgressGainFill(33, 102, 172, 90);   // blue: above the start bankroll
    const sf::Color kProgressLossFill(217, 119, 6, 120);   // orange: below the start bankroll
    const sf::Color kProgressDrawdownFill(217, 119, 6, 120); // the same orange: a drawdown is a loss
    const sf::Color kProgressCurve(255, 215, 0);            // the bankroll curve
    const sf::Color kProgressStrokeHigh(255, 215, 0);       // the bucket's highest point
    const sf::Color kProgressStrokeLow(255, 150, 90, 150);  // the bucket's lowest point
    const sf::Color kProgressLiveCurve(120, 220, 255);      // the live curve, in the lower chart
    // The tab's TEXT ink, in the same list for the same reason: a caption whose
    // colour exists only at a draw site is an ink the legend cannot name. The
    // The footer hint is in the list too: draw() prints it for every tab, but
    // the string it prints at this selection is progressHintText(), the
    // Progress tab's own element, so naming it is naming the tab's ink -- and
    // the colour is the one constant below, never a second grey at a draw site.
    const sf::Color kProgressTitleText(255, 215, 0);        // the top chart's title
    const sf::Color kProgressEmptyText(150, 160, 170);      // the two empty-state lines
    const sf::Color kProgressLiveTitleText(180, 220, 255);  // the bottom chart's title
    const sf::Color kProgressCaptionText(150, 160, 170);    // the two axis captions
    const sf::Color kProgressLegendText(170, 180, 190);     // the legend lines
    const sf::Color kProgressHintText(140, 150, 160);       // the footer hint draw() prints


    // The colour each element draws, keyed by its spec id. One table, read by
    // progressColors() and progressLegendEntries() below, so the two halves of
    // the contract -- the ink on the panel and the name in the legend -- are
    // built from the same bytes. An element with no row here is an ink nobody
    // can name, which is the defect the operator's question keeps landing on.
    struct NamedInk
    {
        const char* id;
        sf::Color color;
    };
    const NamedInk progressInk[] = {
        {"top-career-curve", kProgressCurve},
        {"top-gain-shading", kProgressGainFill},
        {"top-loss-shading", kProgressLossFill},
        {"top-drawdown-shading", kProgressDrawdownFill},
        {"hint-line", kProgressHintText},
        {"top-maxmin-strokes", kProgressStrokeLow},
        {"bottom-live-curve", kProgressLiveCurve},
        {"top-empty-line", kProgressEmptyText},
        {"bottom-empty-line", kProgressEmptyText},
        {"top-axis-caption", kProgressCaptionText},
        {"bottom-axis-caption", kProgressCaptionText},
    };
}

// ---------------------------------------------------------------------------
// C1c -- the NAME of every element drawProgressTab() draws.
//
// One builder, one source of truth: the renderer reads this list, a headless test
// asserts on it, and the on-screen check reads the same strings. An element with
// no entry here is an element nobody can explain, which is exactly what the
// operator asked about ("I'm not sure what is even being conveyed with these
// graphs"). Nothing here re-derives a value: the titles come from
// progressSourceLabel()/progressLiveLabel(), the ranges from chart::range(), the
// bucket count from chart::bucketExtremes() -- the same calls the renderer makes.
//
// The strings are ASCII-only (U13: SFML 3 decodes std::string as ANSI), and
// every one carries a y quantity, a unit and an x range, because a chart that
// says what it plots over what is a chart the operator can judge.
std::vector<StatsDashboard::ProgressChartSpec> StatsDashboard::progressChartSpec() const
{
    std::vector<ProgressChartSpec> out;

    const std::string source = progressSourceLabel();
    const std::vector<double> career = progressCareerSeries();
    const std::vector<double> live = progressLiveSeries();
    const bool isSession = progressSession_;

    // The x ranges are stated in the words the controls use (src/InputHandler.cpp:
    // Up/Down cycles the SOURCE, S toggles the SCOPE), so the sentence on the
    // panel and the sentence in the hint describe the same thing.
    const std::string topXRange = "x: recorded shoes of " + source + " history, oldest at the left";
    const std::string bottomXRange = isSession
                                         ? std::string("x: rounds played in this session, oldest at the left")
                                         : std::string("x: rounds played in this shoe, oldest at the left");

    // ---- top-career-curve ----
    {
        ProgressChartSpec s;
        s.id = "top-career-curve";
        s.title = "Bankroll at shoe end - " + source;
        s.yQuantity = "bankroll at each shoe end";
        s.unit = "chips";
        s.xRange = topXRange;
        s.plotsData = !career.empty();
        // The legend names the ink that sits ON TOP of this curve, so the shading
        // and the strokes are not anonymous decoration over a line nobody named.
        // The substring test in the test file is exactly this: the curve's legend
        // must contain the shading element's title.
        s.legend = "gold line: bankroll at each shoe end, in chips   |   " +
                   drawdownElementTitle(source) + ": " + drawdownYQuantity();
        out.push_back(s);
    }

    // ---- top-drawdown-shading ----
    {
        ProgressChartSpec s;
        s.id = "top-drawdown-shading";
        s.title = drawdownElementTitle(source);
        s.yQuantity = drawdownYQuantity();
        s.unit = "chips";
        s.xRange = topXRange;
        // The shading only puts ink on the panel where the series actually declines,
        // so a rising career must not claim a drawdown it does not draw.
        s.plotsData = hasDrawdown(career);
        s.legend = s.title + ": " + s.yQuantity + ", in " + s.unit;
        out.push_back(s);
    }

    // ---- top-gain-shading ----
    // The gains are the other half of the same curve, and they had no ink at all:
    // the operator could see the losses and had to infer the wins. The fill is
    // measured from the START BANKROLL, not from the running peak -- a different
    // question from the drawdown band above, drawn on the same panel, so neither
    // can stand in for the other.
    {
        ProgressChartSpec s;
        s.id = "top-gain-shading";
        s.title = gainElementTitle(source);
        s.yQuantity = gainYQuantity();
        s.unit = "chips";
        s.xRange = topXRange;
        // The guard, same shape as hasDrawdown's: the fill only puts ink where a
        // sample is actually above the start bankroll, so a falling career must
        // not claim a gain band it does not draw.
        s.plotsData = !career.empty() && hasGain(career, career.front());
        s.legend = s.title + ": " + s.yQuantity + ", in " + s.unit;
        out.push_back(s);
    }

    // ---- top-loss-shading ----
    {
        ProgressChartSpec s;
        s.id = "top-loss-shading";
        s.title = lossElementTitle(source);
        s.yQuantity = lossYQuantity();
        s.unit = "chips";
        s.xRange = topXRange;
        s.plotsData = !career.empty() && hasLoss(career, career.front());
        s.legend = s.title + ": " + s.yQuantity + ", in " + s.unit;
        out.push_back(s);
    }

    // ---- top-maxmin-strokes ----
    {
        ProgressChartSpec s;
        s.id = "top-maxmin-strokes";
        s.title = "Downsampling strokes - highest and lowest point of each bucket";
        s.yQuantity = "highest and lowest bankroll inside each bucket";
        s.unit = "chips";
        s.xRange = topXRange;
        s.plotsData = !career.empty();
        // The strokes are a rendering device, not two data series: chart::bucketExtremes
        // keeps the true max AND min of every bucket, so when a bucket holds one shoe
        // max == min and the pair is ONE line coincident with the curve. The legend
        // says which of the two this selection is drawing -- derived from the same
        // bucketing the renderer does, never guessed.
        const std::vector<chart::Extreme> buckets = chart::bucketExtremes(career, PresentationLayout::kProgressPixelBudget);
        // A bucket that holds one shoe has max == min, so the two strokes are ONE
        // line coincident with the curve. The question is therefore about the
        // buckets' contents, never about their count: three shoes in three buckets
        // is three one-shoe buckets, i.e. one series.
        bool collapsed = !buckets.empty();
        for (const auto& b : buckets)
            if (b.max != b.min)
                collapsed = false;
        s.legend = "the strokes are a downsampling device, not extra data: " +
                   std::string(collapsed ? "one series (every bucket holds one shoe, so max == min)"
                                         : "two series (highest and lowest of each bucket)");
        out.push_back(s);
    }

    // ---- bottom-live-curve ----
    {
        ProgressChartSpec s;
        s.id = "bottom-live-curve";
        s.title = progressLiveLabel();
        s.yQuantity = "net bankroll at each round of the open play window";
        s.unit = "chips";
        s.xRange = bottomXRange;
        s.plotsData = !live.empty();
        s.legend = "blue line: " + std::string(progressLiveLabel()) + ", in " + s.unit;
        out.push_back(s);
    }

    // ---- the two empty-state lines ----
    // "Nothing here" is only honest if it says where "here" is: the history it looked
    // for, and the window it looked over. The range is part of the sentence, so the
    // two states of the S control never print the same line.
    {
        ProgressChartSpec s;
        s.id = "top-empty-line";
        s.title = "No " + source + " shoes recorded yet - this chart reads " + topXRange;
        s.yQuantity = "nothing - no data to plot";
        s.unit = "chips";
        s.xRange = topXRange;
        s.plotsData = career.empty();
        s.legend = s.title;
        out.push_back(s);
    }
    {
        ProgressChartSpec s;
        s.id = "bottom-empty-line";
        s.title = isSession ? "Nothing played in this session yet." : "Nothing played in this shoe yet.";
        s.yQuantity = "nothing - no data to plot";
        s.unit = "chips";
        s.xRange = bottomXRange;
        s.plotsData = live.empty();
        s.legend = s.title;
        out.push_back(s);
    }

    // ---- the two axis captions ----
    // The only place the y numbers appear, and the only thing that separates a
    // shoes-axis chart from a rounds-axis chart. IDEAS #6's own note: "label them,
    // or the pair reads as one continuous story".
    {
        ProgressChartSpec s;
        s.id = "top-axis-caption";
        s.title = topAxisCaption(career);
        s.yQuantity = "bankroll min to max, in the unit the title names";
        s.unit = "chips";
        s.xRange = topXRange;
        s.plotsData = !career.empty();
        s.legend = s.title;
        out.push_back(s);
    }
    {
        ProgressChartSpec s;
        s.id = "bottom-axis-caption";
        s.title = bottomAxisCaption(live, isSession);
        s.yQuantity = "net bankroll min to max, in the unit the title names";
        s.unit = "chips";
        s.xRange = bottomXRange;
        s.plotsData = !live.empty();
        s.legend = s.title;
        out.push_back(s);
    }

    // ---- hint-line ----
    // The controls in plain words: a control that is not printed is a control that
    // is never found, and shorthand for an axis is not a description of it.
    {
        ProgressChartSpec s;
        s.id = "hint-line";
        s.title = progressHintText();
        s.yQuantity = "n/a - a footer line, not a chart";
        s.unit = "n/a";
        s.xRange = "n/a - a footer line, not a chart";
        s.plotsData = true;
        s.legend = s.title;
        out.push_back(s);
    }

    return out;
}

// The shading's own name, in one place: the element's title, the legend line that
// names it, and the test that looks the element up all read this function.
std::string StatsDashboard::drawdownElementTitle(const std::string& source) const
{
    // Lower-case "drawdown" mid-sentence: the element's own name is the word a
    // reader looks for, and a test that greps for it must not care where in the
    // sentence it sits.
    return "Shaded drawdown - bankroll below its running peak (" + source + " history)";
}

std::string StatsDashboard::drawdownYQuantity() const
{
    return "bankroll below the running peak of the same series";
}

bool StatsDashboard::hasDrawdown(const std::vector<double>& series) const
{
    // The renderer draws the shading through chart::drawdownBands, which emits a
    // band only where the value is below the running peak. Same question, same
    // answer: the flag must never claim ink the renderer does not put down.
    const std::vector<double> peak = chart::runningPeak(series);
    for (std::size_t i = 0; i < series.size(); ++i)
        if (peak[i] > series[i])
            return true;
    return false;
}

// D1b -- the gain/loss fills' own names and guards. Same rule as the three
// functions above: an element's name exists in exactly one place, and the
// plotsData flag answers the renderer's own question -- does chart::gainBands
// / chart::lossBands put ink down -- so a test that moves the data moves the
// flag with it, and a falling career never claims a gain band.
std::string StatsDashboard::gainElementTitle(const std::string& source) const
{
    // Lower-case "gain" mid-sentence, as drawdownElementTitle does: the element's
    // own name is the word a reader looks for, wherever in the sentence it sits.
    return "Shaded gain - bankroll above where it started (" + source + " history)";
}

std::string StatsDashboard::lossElementTitle(const std::string& source) const
{
    return "Shaded loss - bankroll below where it started (" + source + " history)";
}

std::string StatsDashboard::gainYQuantity() const
{
    // The base is NAMED in the quantity, because "above what" is the question a
    // reader of a bankroll curve asks, and the running peak is a different answer.
    return "bankroll above the start bankroll of the same series";
}

std::string StatsDashboard::lossYQuantity() const
{
    return "bankroll below the start bankroll of the same series";
}

bool StatsDashboard::hasGain(const std::vector<double>& series, double baseline) const
{
    // chart::gainBands clips a segment at the baseline by interpolation, so a
    // segment reaches above the base only when one of its samples does: the
    // endpoint test is the same question, and it needs no second pass.
    for (const double v : series)
        if (v > baseline)
            return true;
    return false;
}

bool StatsDashboard::hasLoss(const std::vector<double>& series, double baseline) const
{
    for (const double v : series)
        if (v < baseline)
            return true;
    return false;
}

std::string StatsDashboard::topAxisCaption(const std::vector<double>& series) const
{
    const chart::Range r = chart::range(series);
    return "x: recorded shoes (oldest left)   y: bankroll " + std::to_string(static_cast<long long>(r.lo)) +
           " to " + std::to_string(static_cast<long long>(r.hi)) + " chips";
}

std::string StatsDashboard::bottomAxisCaption(const std::vector<double>& series, bool isSession) const
{
    const chart::Range r = chart::range(series);
    return "x: rounds this " + std::string(isSession ? "session" : "shoe") +
           "   y: net " + std::to_string(static_cast<long long>(r.lo)) + " to " +
           std::to_string(static_cast<long long>(r.hi)) + " chips";
}

const char* StatsDashboard::progressHintText() const
{
    // The two axes named in the words the controls use, matching
    // src/InputHandler.cpp:825-840 (Up/Down = cycleProgressSource, S = toggleProgressScope).
    return "Left/Right: change tab   Up/Down: which recorded history (Career / Daily Challenge / Tournament)   "
           "S: this shoe or this session   Esc: back";
}

// ---------------------------------------------------------------------------
// D1b -- the palette and the legend, from ONE list.
//
// The rule this file states: every Progress ink is routed through the constants
// above, and the legend is built from the SAME values, so the screen and the
// legend cannot drift. progressColors() is the colour half of that contract and
// progressLegendEntries() the name half -- a colour the panel puts down that no
// entry names is an anonymous ink, which is what the operator's "what is even
// being conveyed with these graphs" keeps landing on.
//
// The list is derived from the SAME guards the spec builder uses (hasGain /
// hasLoss / hasDrawdown / the two emptiness tests), never from a second copy of
// the data: an entry for ink the renderer does not draw is as much a lie as an
// element with no name.
std::vector<sf::Color> StatsDashboard::progressColors() const
{
    std::vector<sf::Color> out;
    // The same element list the legend is built from, walked for its colours:
    // one walk, two halves, so the panel's ink and the legend's names are the
    // same bytes. The fills are gated by their own guards -- a falling career
    // has no gain band, a rising one no loss band, a rising one no drawdown --
    // exactly as drawProgressTab() gates the ink it draws.
    const std::vector<ProgressChartSpec> spec = progressChartSpec();
    for (const NamedInk& n : progressInk)
        for (const auto& e : spec)
            if (e.plotsData && e.id == n.id)
                out.push_back(n.color);

    // The bucket's HIGH stroke is gold, the same colour as the curve, so the
    // walk above already emits it through the curve's row; the LOW stroke's
    // amber is unique and comes through top-maxmin-strokes. Every colour the
    // panel puts down is therefore in this list exactly once per row that draws
    // it -- a colour with no row is an anonymous ink, and that is the defect.

    return out;
}

std::vector<chart::LegendEntry> StatsDashboard::progressLegendEntries() const
{
    std::vector<chart::LegendEntry> out;
    const std::vector<ProgressChartSpec> spec = progressChartSpec();

    // The names come from the spec builder, so an entry and the element it
    // describes are the same string in the same place -- the legend and the
    // chart cannot call one ink two things. The colours come from the palette
    // the renderer draws with. Both halves are read from ONE list, which is the
    // reason the entry count can never fall below the colour count.
    // Every element the tab draws is in the palette's table: an element with no
    // entry is an anonymous ink, which is the defect.
    for (const auto& e : spec)
    {
        if (!e.plotsData)
            continue;   // no ink: no entry, and no colour
        for (const NamedInk& n : progressInk)
            if (e.id == n.id)
                out.push_back(chart::LegendEntry{e.title, n.color});
    }
    return out;
}

// ---------------------------------------------------------------------------
// The Leaks tab's data source (pure, window-free).
//
// Why the ledger is REBUILT from recorded shoes rather than read off the profile: DeviationRecord is
// not serialized (src/PlayerProfile.cpp:206 keeps the strategy-deviation trackers on the in-memory
// profile only), and PlayerStats::recentDeviations is capped at ten (src/Game.cpp:1351-1353) and
// cleared at the shoe boundary (src/HandEvaluator.cpp:194). A career number built from either would
// price the last ten decisions of the last shoe and call that a career. The record is the source of
// truth, so the ledger is derived at read time from it.
//
// Two exclusions, both structural rather than cosmetic:
//   * mode != Regular -- rule 4. The career history is Regular-only; Daily and tournament shoes live
//     in their own capped vectors and must not be silently folded into a career number.
//   * isContinuation -- rule 2. A continuation shoe's cards span a reshuffle, so its recorded hands
//     belong to a shoe that no seed describes. Refusing it is necessity, not tidiness.
//
// The situation is rebuilt with Hand (the same object the game scored) rather than re-implementing
// card-value logic, and the correct action comes from BasicStrategy's rules-aware overload -- the
// advisor's own call -- so the panel and the advisor can never name two different correct plays.
namespace statsdashboard
{
std::vector<DeviationRecord> leakDeviationsFromShoes(const std::vector<ShoeRecord>& shoes,
                                                     const GameRules& rules)
{
    std::vector<DeviationRecord> deviations;

    for (const auto& shoe : shoes)
    {
        // D3b: the reader's mode gate, named (see the declaration's note) -- the same
        // skip the reader has always made, now assertable by a test. No second filter.
        if (statsdashboard::leakSourceExcluded(shoe.mode))
            continue;
        if (shoe.isContinuation)
            continue;

        for (const auto& round : shoe.rounds)
        {
            if (round.dealerCards.empty())
                continue;
            const Card upCard = round.dealerCards[0];
            const int dealerUp = upCard.isAce() ? 11 : upCard.getBlackjackValue();
            if (dealerUp < 2)
                continue;

            for (const auto& outcome : round.playerHands)
            {
                // The seat the profile owns; NPCs are not the player's mistakes.
                if (outcome.playerIndex != 0)
                    continue;
                if (outcome.actions.empty() || outcome.cards.size() < 2)
                    continue;
                // Insurance and side bets are priced by their own rule-dependent EVs, not by the
                // main-action table (the idea's "only price decisions you could actually make").
                if (outcome.insuranceTaken || outcome.surrendered)
                    continue;

                // A recorded split is not a decision about THIS hand's cards.
                // Game::split() (src/Game.cpp:1869-1935) pushes "P" into the
                // ORIGINAL hand's action vector and moves the pair's second card
                // into a NEW hand that starts empty (:1904 takeLastCard, :1923
                // push_back), so the hand that carries the 'P' never holds the
                // pair again: a 7,7 split that drew an 8 to each half records as
                // cards [7,8] actions ["P","S"], and a split pair of aces that
                // drew a ten records as cards [1,10] actions ["P","S"]. Pricing
                // that 'P' at those cards describes a decision nobody was facing
                // -- "15 vs 2, you split" and "soft 21 vs 4, you split".
                //
                // The pair the player DID face is in the record: for an initial
                // split it is this hand's first card plus the sibling hand's
                // first card of the same round and seat; for a re-split it is
                // this hand's own first two cards. When neither reconstructs a
                // splittable pair, no player could have faced that split, so the
                // row is refused rather than printed at a bare total.
                const Card* splitPartner = nullptr;
                for (const auto& sibling : round.playerHands)
                {
                    if (sibling.playerIndex != outcome.playerIndex || &sibling == &outcome)
                        continue;
                    if (sibling.cards.empty() || sibling.cards[0].getBlackjackValue() != outcome.cards[0].getBlackjackValue())
                        continue;
                    splitPartner = &sibling.cards[0];
                    break;
                }

                // D3c: was the pair the player split A,A? The engine forces the stand
                // on the ace half it dealt a card to, so a stand recorded there is not
                // a decision. The pair is in the record -- this hand's first card plus
                // the reconstructed splitPartner above -- and the pair that forces the
                // rule is A,A specifically (Game::split() splits any pair, but only a
                // split ACE gets the one-card-then-forced-stand treatment at
                // src/Game.cpp:1804-1811). Derived here rather than read off a field:
                // D3d's signal DOES exist (DeviationRecord::isSplit and forcedAction at
                // include/GameRecord.hpp:30-31, stamped at src/Game.cpp:2086-2087), but
                // this reader walks ShoeRecord/HandOutcome (include/GameRecord.hpp:142-159),
                // which carries no such flag -- carrying it onto HandOutcome is the
                // follow-up named in the report, not a widening of D3d.
                const bool splitAceHand = !outcome.cards.empty() && outcome.cards[0].isAce() &&
                                          splitPartner != nullptr && splitPartner->isAce();

                // The situation the player was looking at, not the finished hand.
                // HandEvaluator::evaluateHands (src/HandEvaluator.cpp:50) stamps
                // outcome.cards from the FINISHED hand, and Game::logStrategyDeviation
                // (src/Game.cpp:1852) fires BEFORE dealCardToPlayer -- so a hand
                // recorded as H then S finished at 21 while the player chose at 20.
                // Walk the recorded plays instead of reading the end of the hand:
                // the deal is the first two cards, and every later card belongs to
                // the play before it (hit and double deal one card; stand, split
                // and surrender do not). Each play is a decision the live path
                // would have seen at the total the cards in hand add up to.
                std::vector<Card> atDecision;
                for (std::size_t c = 0; c < 2 && c < outcome.cards.size(); ++c)
                    atDecision.push_back(outcome.cards[c]);

                // Walk the recorded plays and price each one at the total the
                // cards in hand add up to at that moment.
                for (std::size_t p = 0; p < outcome.actions.size(); ++p)
                {
                    // The cards the player was holding at this play. A split is
                    // the exception: it is priced at the pair that was split,
                    // never at the post-split hand's first two cards.
                    std::vector<Card> atPlay = atDecision;
                    if (outcome.actions[p][0] == 'P' && !handIsSplittable(handFromCards(atDecision)))
                    {
                        if (splitPartner == nullptr)
                            break;
                        atPlay = {outcome.cards[0], *splitPartner};
                    }
                    const Hand hand = handFromCards(atPlay);
                    const int value = hand.getValue();
                    const bool soft = hand.isSoft();
                    bool isPair = false;
                    int pairValue = 0;
                    if (hand.size() == 2)
                    {
                        const Card a = hand.getCard(0);
                        const Card b = hand.getCard(1);
                        const int av = a.isAce() ? 11 : a.getBlackjackValue();
                        const int bv = b.isAce() ? 11 : b.getBlackjackValue();
                        if (av == bv)
                        {
                            isPair = true;
                            pairValue = av;
                        }
                    }

                    const char played = outcome.actions[p][0];
                    // A row may only name a split where the engine would have
                    // allowed one: the guard is the same question Game::split()
                    // asks (src/Game.cpp:1886), so an unreconstructable pair is
                    // refused rather than priced as a bare total.
                    if (played == 'P' && !handIsSplittable(hand))
                        break;
                    // D3c: the forced-play filter, per PLAY rather than per hand --
                    // a hand whose first play is a real choice and whose second sits
                    // at 21 books exactly one row. See forcedActionSkipped below for
                    // the three signals and the engine line each one cites.
                    if (forcedActionSkipped(hand, played, splitAceHand))
                        continue;
                    const char correct = BasicStrategy::getRecommendedAction(rules, value, dealerUp, soft,
                                                                            isPair, pairValue);
                    if (value >= 4 && played != '\0' && correct != '\0' && played != correct)
                    {
                        DeviationRecord rec;
                        rec.playerValue = value;
                        rec.dealerUpValue = dealerUp;
                        rec.wasSoft = soft;
                        rec.wasPair = isPair;
                        rec.pairValue = pairValue;
                        rec.actionTaken = played;
                        rec.correctAction = correct;
                        rec.bet = outcome.wager;
                        rec.won = outcome.won;
                        deviations.push_back(rec);
                    }

                    // A hit and a double receive a card; every other play ends the hand.
                    if (played != 'H' && played != 'D')
                        break;
                    if (atDecision.size() >= outcome.cards.size())
                        break;
                    atDecision.push_back(outcome.cards[atDecision.size()]);
                }
            }
        }
    }

    return deviations;
}
// The splittability guard: the question the reader asks before it prints "you
// split", and the answer the printed row must agree with. It mirrors Hand::canSplit()
// (src/Hand.cpp:67-70) -- exactly two cards with equal blackjack values -- because
// that is the gate Game::split() refuses on (src/Game.cpp:1886): a row may only
// name a split where the engine would have allowed one. Named and exported so a
// test can assert the guard itself rather than infer it from a row.
bool handIsSplittable(const Hand& hand)
{
    return hand.canSplit();
}

// D3b: the reader's mode gate, named. It is the skip the walk above already makes --
// the career ledger prices Regular career play only (rule 4) -- stated as a predicate so
// a test can assert the gate itself instead of inferring it from the absence of a row.
bool leakSourceExcluded(ShoeMode mode)
{
    return mode != ShoeMode::Regular;
}

// D3c: the forced-play guard, the sibling of the splittability guard above.
// A row may only name a decision the player could actually have refused, and
// three of the recorded plays the reader walks are not decisions at all. Each
// rule names the signal it reads:
//   (i)  atPlay.getValue() == 21 -- Game::hit finishes the hand the moment it
//        reaches 21 (src/Game.cpp:1823-1827), so a play recorded at 21 was
//        never offered;
//  (ii)  splitAceHand && played == 'S' -- Game::hit forces the stand on a
//        split ace that has already received its one card (src/Game.cpp:1804-1811
//        pushes "S" and finishes the hand when isSplitAce() && !splitAceNeedsMoreCards(),
//        the signals at include/Hand.hpp:22,24), and Game::doubleDown refuses the
//        double the chart would want there, so the recorded "S" describes no choice
//        and the recommended "D" describes no option;
//  (iii) atPlay.isBust() -- the engine already finished the hand (src/Game.cpp:1818-1822).
// Rules (i) and (iii) are guards the chart already agrees with; rule (ii) is the
// one that removes a row. splitAceHand is derived by the caller from the record
// because the reader walks ShoeRecord/HandOutcome (include/GameRecord.hpp:142-159),
// which carries no forced/split flag -- D3d's signal exists (DeviationRecord::isSplit
// and forcedAction at include/GameRecord.hpp:30-31, stamped at src/Game.cpp:2086-2087)
// but is not reachable from a recorded shoe; carrying it onto HandOutcome is the
// follow-up named in the report, not a widening of D3d.
bool forcedActionSkipped(const Hand& atPlay, char played, bool splitAceHand)
{
    if (atPlay.isBust())
        return true;
    if (atPlay.getValue() == 21)
        return true;
    return splitAceHand && played == 'S';
}
} // namespace statsdashboard

void StatsDashboard::setLeakData(const std::vector<DeviationRecord>& deviations, const GameRules& rules)
{
    leakDeviations_ = deviations;
    leakRules_ = rules;
}

void StatsDashboard::setLeakShoes(const std::vector<ShoeRecord>& shoes, const GameRules& rules)
{
    leakDeviations_ = statsdashboard::leakDeviationsFromShoes(shoes, rules);
    leakRules_ = rules;
}

// The one row builder. drawLeaksTab() and the tests both go through here, so the bytes on screen
// ARE the bytes the module's ranked list maps to -- a second formatter is how a screen starts
// disagreeing with the number that priced the mistake.
// D3c: the tiny ASCII pair label. A pair of aces must read "A,A", not "11,11";
// every other pair is its own blackjack value (10,10 / 9,9 / 2,2).
static std::string pairLabel(int pairValue)
{
    if (pairValue == 11)
        return "A";
    return std::to_string(pairValue);
}

static void appendSituationLabel(std::ostringstream& os, const ActionEV::Leak& leak)
{
    // D3c: a row whose action IS a split must say so, because the total it shows
    // is the total of the PAIR the player split -- not of the hand the record
    // holds, whose cards are the post-split ones (Game::split() moved the pair's
    // second card, src/Game.cpp:1904,1923). "pair 10,10 (20) vs 6" reads as a
    // hand of two tens that was stood on; "split 10,10 -> 20 vs 6" names the
    // decision and the total the chart graded it at. The parent clause is rendered
    // ONLY for actionTaken == 'P': a pair-flagged play that is not a split (the
    // 'H' at a 20 made of two tens) is a plain hand, and its existing "pair N,N
    // (T) vs D" bytes are correct -- other tests read them. ASCII only, and the
    // pair label maps 11 to 'A' so a split of aces reads "split A,A".
    // The operator's full "split 7,7 -> hand 1: 15 vs 2, stood" parent+child form
    // needs a hand index on ActionEV::Leak, which is out of scope this round --
    // that half is the follow-up named in the report.
    if (leak.actionTaken == 'P')
    {
        const int pairValue = leak.wasPair ? leak.pairValue : 0;
        const std::string label = pairValue >= 2 ? pairLabel(pairValue) : std::string("?");
        os << "split " << label << "," << label << " -> " << leak.playerValue;
    }
    else if (leak.wasPair)
    {
        // The operator's answer D3a-1 = (c): the pair is named AND the total is kept.
        // The chart that grades the row is keyed on the TOTAL, so hiding it would make
        // the row unverifiable against the book. The existing "pair N,N" bytes stay the
        // prefix; the total follows in parentheses. ASCII only.
        os << "pair " << leak.pairValue << "," << leak.pairValue << " (" << leak.playerValue << ")";
    }
    else if (leak.wasSoft)
        os << "soft " << leak.playerValue;
    else
        os << leak.playerValue;
    os << " vs " << leak.dealerUpValue;
}

static const char* actionWord(char action)
{
    switch (action)
    {
    case 'H': return "hit";
    case 'S': return "stood";
    case 'D': return "doubled";
    case 'P': return "split";
    case 'R': return "surrendered";
    default: return "played";
    }
}

// Two decimals: the suppression floor is one cent, so anything that survives has cents to show.
static std::string dollarsLabel(float dollars)
{
    std::ostringstream os;
    os << "$" << std::fixed << std::setprecision(2) << dollars;
    return os.str();
}

std::vector<std::string> StatsDashboard::formatLeakRows(const std::vector<ActionEV::Leak>& leaks)
{
    std::vector<std::string> rows;
    rows.reserve(leaks.size());
    for (const auto& leak : leaks)
    {
        std::ostringstream os;
        appendSituationLabel(os, leak);
        os << "   you " << actionWord(leak.actionTaken) << ", "
           << actionWord(leak.correctAction) << " was right   "
           << dollarsLabel(leak.dollars) << " at $ " << leak.stake;
        // A split hand is several plays of one hand; the idea's grouping note says a leak that
        // hides its play count reads as one mistake.
        if (leak.plays > 1)
            os << "   " << leak.plays << " plays";
        rows.push_back(os.str());
    }
    return rows;
}

std::vector<std::string> StatsDashboard::leakRows() const
{
    // The module's ranked list, formatted by the panel's own builder. Nothing here sorts, groups or
    // re-prices: leakReportFor() owns the ranking and the suppression floor.
    return formatLeakRows(ActionEV::leakReportFor(leakDeviations_, leakRules_));
}

double StatsDashboard::leakTotal() const
{
    // The headline number is the sum of the ranked rows -- the same list leakRows() returns -- so
    // the total and the rows can never disagree. Accumulated in double to match the test's sum.
    const std::vector<ActionEV::Leak> ranked = ActionEV::leakReportFor(leakDeviations_, leakRules_);
    double total = 0.0;
    for (const auto& leak : ranked)
        total += static_cast<double>(leak.dollars);
    return total;
}

// The honesty label lives in the panel's own data and is drawn as a row. These are infinite-deck
// EVs from the published table (S17 with DAS); the app defaults to H17 and 6 decks, so every figure
// is an approximation, and the approximation is what the label says -- not a tooltip nobody reads.
std::string StatsDashboard::leakHonestyLabel() const
{
    return "EVs are infinite-deck: approximate, count ignored";
}

// ---------------------------------------------------------------------------
// C1d -- the Hands tab's ONE builder.
//
// The operator's ask: replace "last 10 hands" with the 5 biggest winners, the 5
// biggest losers, and the longest win/loss streaks each carrying the SUM of the
// bets in that streak. draw() walks the list returned here and nothing else, so
// there is no second sort, no second net, no second bet sum -- the same
// formatLeakRows pattern the Leaks tab follows.
//
// The streak definition is byte-for-byte computeCareerStatsHistory's
// (GameRecord.hpp:368-374): win = won && net > 0, loss = !won, a push breaks
// BOTH, and a run never crosses a shoe boundary. The walk is re-derived here
// rather than read off the record's longest-streak fields: those keep the
// LENGTH of the longest run but not the hands in it, and the row has to
// name the span and sum the wagers, which only the walk can do.
//
// Rule 4: every row's group names the history it read -- the career ledger is
// Regular shoes only, and the human seat is the only seat the profile records.
// ---------------------------------------------------------------------------
void StatsDashboard::setHandsHistory(const std::vector<ShoeRecord>& shoes)
{
    // Stored BY VALUE: the fed vector is a local at the entry point and
    // Player::getProfile() returns by value, so a reference would dangle on
    // arrival (the B28 defect this rule exists to catch).
    handsHistory_ = shoes;
}

std::vector<StatsDashboard::HandRow> StatsDashboard::handsRows() const
{
    struct Hand
    {
        int shoe = 0;
        int round = 0;
        int handIndex = 0;
        int wager = 0;
        long long net = 0;
        bool won = false;
    };

    // Read the history ONCE, in the record's own order -- the order is what the
    // streak walk needs, and the extremes are then picked out of the same list.
    std::vector<Hand> hands;
    for (std::size_t s = 0; s < handsHistory_.size(); ++s)
    {
        const ShoeRecord& shoe = handsHistory_[s];
        if (shoe.mode != ShoeMode::Regular)
            continue;   // rule 4: the career ledger covers Regular play only
        for (std::size_t r = 0; r < shoe.rounds.size(); ++r)
            for (std::size_t h = 0; h < shoe.rounds[r].playerHands.size(); ++h)
            {
                const HandOutcome& rec = shoe.rounds[r].playerHands[h];
                if (rec.playerIndex != 0)
                    continue;   // the human seat only, matching the record's own gating
                hands.push_back(Hand{static_cast<int>(s), static_cast<int>(r),
                                     static_cast<int>(h), rec.wager,
                                     static_cast<long long>(rec.payout) - rec.wager,
                                     rec.won});
            }
    }

    // The history every row names. A row that does not name its source is a
    // number nobody can check against the record.
    const std::string history = " (career, Regular shoes, human seat)";

    if (hands.empty())
    {
        // An empty panel must say what it looked at, not be silent.
        return {HandRow{"NO HANDS" + history, "the panel read the career history",
                        "no hands recorded"}};
    }

    // The two strings a row carries. A row is never a bare number: an extreme
    // names the hand it came from, a streak names its own span.
    auto describe = [](const Hand& h)
    {
        std::ostringstream os;
        os << "shoe " << h.shoe << ", round " << h.round << ", hand " << h.handIndex
           << ", wager " << h.wager;
        return os.str();
    };
    auto signedNet = [](long long net)
    {
        std::ostringstream os;
        if (net > 0)
            os << '+';
        os << net;
        return os.str();
    };

    // The extremes. std::stable_sort over the record's own order IS the
    // deterministic tie-break: equal nets keep the earlier round/hand index, so
    // the row order is fixed rather than a sort-order lottery.
    std::vector<Hand> winners = hands;
    std::stable_sort(winners.begin(), winners.end(), [](const Hand& a, const Hand& b)
                     { return a.net > b.net; });
    std::vector<Hand> losers = hands;
    std::stable_sort(losers.begin(), losers.end(), [](const Hand& a, const Hand& b)
                     { return a.net < b.net; });

    std::vector<HandRow> rows;

    // A group named WINNERS cannot carry a non-positive net, so a hand that did
    // not win something contributes no winner row -- and fewer than 5 hands
    // simply emits what exists.
    for (std::size_t i = 0; i < winners.size() && i < 5; ++i)
    {
        if (winners[i].net <= 0)
            break;
        rows.push_back(HandRow{"TOP 5 WINNERS" + history, describe(winners[i]),
                               signedNet(winners[i].net)});
    }
    for (std::size_t i = 0; i < losers.size() && i < 5; ++i)
    {
        if (losers[i].net >= 0)
            break;
        rows.push_back(HandRow{"TOP 5 LOSERS" + history, describe(losers[i]),
                               signedNet(losers[i].net)});
    }

    // The longest runs, walked with the record's own semantics. The running pair
    // resets at every shoe boundary (a run never crosses one) while the longest
    // run stays career-long -- exactly computeCareerStatsHistory's shape.
    struct Run
    {
        int length = 0;
        int shoe = 0;
        int firstRound = 0;
        int lastRound = 0;
        long long wagered = 0;   // the SUM of the recorded wagers in the run
    };
    Run bestWin{};
    Run bestLoss{};
    Run curWin{};
    Run curLoss{};

    int currentShoe = -1;
    for (const auto& h : hands)
    {
        if (h.shoe != currentShoe)
        {
            currentShoe = h.shoe;
            curWin = Run{};
            curLoss = Run{};
        }

        const bool isWin = h.won && h.net > 0;
        const bool isLoss = !h.won;   // Lose OR Surrender both count as a loss

        if (isWin)
        {
            if (curWin.length == 0)
                curWin.firstRound = h.round;
            ++curWin.length;
            curWin.shoe = h.shoe;
            curWin.lastRound = h.round;
            curWin.wagered += h.wager;
            curLoss = Run{};
        }
        else if (isLoss)
        {
            if (curLoss.length == 0)
                curLoss.firstRound = h.round;
            ++curLoss.length;
            curLoss.shoe = h.shoe;
            curLoss.lastRound = h.round;
            curLoss.wagered += h.wager;
            curWin = Run{};
        }
        else
        {
            curWin = Run{};   // a push breaks BOTH
            curLoss = Run{};
        }

        // Ties in length keep the EARLIER run: strictly greater, so the first
        // run of that length wins, which is the same deterministic rule the
        // extremes use.
        if (curWin.length > bestWin.length)
            bestWin = curWin;
        if (curLoss.length > bestLoss.length)
            bestLoss = curLoss;
    }

    auto streakLabel = [](const Run& r)
    {
        std::ostringstream os;
        os << r.length << " hands, shoe " << r.shoe << " rounds " << r.firstRound << "-"
           << r.lastRound << ", wagered";
        return os.str();
    };

    if (bestWin.length > 0)
        rows.push_back(HandRow{"LONGEST WIN STREAK" + history, streakLabel(bestWin),
                               std::to_string(bestWin.wagered)});
    if (bestLoss.length > 0)
        rows.push_back(HandRow{"LONGEST LOSS STREAK" + history, streakLabel(bestLoss),
                               std::to_string(bestLoss.wagered)});

    return rows;
}

// ---------------------------------------------------------------------------
// C1d -- the Overview tab's ONE builder.
//
// The operator's ask: "display every player stat the record already carries".
// A hand-typed list drifts -- a stat added to the record stays invisible
// forever, which is the defect this exists to prevent. So the list is built
// from the record's own fields, one row per field, and a deliberate omission
// is a row with shown = false and a reason rather than a missing row: the
// panel states what it hides instead of quietly dropping a field.
//
// The values come from the fed PlayerStats, never from a re-derivation the
// panel keeps -- the record is the source of truth for its own numbers.
// ---------------------------------------------------------------------------
// The two derived strings the Overview's variance rows carry. Fixed precision so
// the value is stable across runs and locales -- a row whose text changes with
// the machine is a row nobody can compare against the record.
static std::string meanLabel(double mean)
{
    std::ostringstream os;
    os << std::fixed << std::setprecision(6) << mean << " per hand";
    return os.str();
}

static std::string stdDevLabel(const PlayerStats& s)
{
    // var = E[x^2] - (E[x])^2 over the record's own accumulators, floored at 0
    // because rounding can make a constant series' variance read as -1e-12.
    if (s.handProfitCount <= 0)
        return "std dev 0.000000";
    const double mean = static_cast<double>(s.handProfitSum) / static_cast<double>(s.handProfitCount);
    const double var = static_cast<double>(s.handProfitSumSq) / static_cast<double>(s.handProfitCount) - mean * mean;
    std::ostringstream os;
    os << "std dev " << std::fixed << std::setprecision(6) << std::sqrt(var > 0.0 ? var : 0.0);
    return os.str();
}

std::vector<StatsDashboard::OverviewRow> StatsDashboard::overviewRows() const
{
    const PlayerStats& s = careerStats_;
    std::vector<OverviewRow> rows;

    // A shown row: the string drawn for the stat, and the string drawn beside it.
    auto show = [&rows](const std::string& label, const std::string& value,
                        const std::string& field)
    {
        rows.push_back(OverviewRow{label, value, field, true, ""});
    };
    // A deliberate omission: the field is still a row, so a test that enumerates
    // the record's fields finds it, and the reason is what the panel prints.
    auto omit = [&rows](const std::string& label, const std::string& field,
                        const std::string& reason)
    {
        rows.push_back(OverviewRow{label, "", field, false, reason});
    };
    auto integer = [](long long v) { return std::to_string(v); };
    auto percent = [](double fraction)
    {
        std::ostringstream os;
        os << std::fixed << std::setprecision(1) << fraction * 100.0 << "%";
        return os.str();
    };

    show("Shoes finished", integer(s.shoesFinished), "shoesFinished");
    show("Hands played", integer(s.handsFinished), "handsFinished");
    // One row per field, never a composite "a / b / c" row: the completeness test
    // enumerates the record's fields, so a field that shares a row with two others
    // would be silently absent from the list it walks.
    show("Wins", integer(s.wins), "wins");
    show("Losses", integer(s.losses), "losses");
    show("Pushes", integer(s.pushes), "pushes");
    {
        // The rate is derived from the record's own counts, so the row and the
        // counts cannot disagree -- the same rule the Progress chart follows when
        // it shares a source of truth with a number on another tab.
        const long long decisive = static_cast<long long>(s.wins) + s.losses;
        const double rate = decisive > 0 ? static_cast<double>(s.wins) / static_cast<double>(decisive) : 0.0;
        show("Win rate", percent(rate), "winRate");
    }
    show("Blackjacks", integer(s.blackjacks), "blackjacks");
    show("BJ frequency", s.handsFinished > 0
                            ? percent(static_cast<double>(s.blackjacks) / s.handsFinished)
                            : percent(0.0),
         "bjFrequency");
    {
        // Busts are chart-level card detection (feed() scores the recorded hands);
        // the record has no bust field, so this row answers for that count.
        show("Busts", integer(computed_.busts), "busts");
        show("Bust frequency", computed_.handsFinished > 0
                                  ? percent(static_cast<double>(computed_.busts) / computed_.handsFinished)
                                  : percent(0.0),
             "bustFrequency");
    }
    show("Strategy accuracy", percent(computed_.strategyAccuracy), "strategyAccuracy");
    show("Splits", integer(s.splits), "splits");
    show("Doubles", integer(s.doubles), "doubles");
    show("Bets placed", integer(s.betsPlaced), "betsPlaced");
    show("Total staked", integer(s.betSum), "betSum");
    show("Best hand net", integer(s.greatestHand), "greatestHand");
    show("Worst hand net", integer(s.greatestHandLoss), "greatestHandLoss");
    show("Greatest shoe win", integer(s.greatestWin), "greatestWin");
    show("Greatest shoe loss", integer(s.greatestLoss), "greatestLoss");
    show("Greatest session win", integer(s.greatestSessionWin), "greatestSessionWin");
    show("Greatest session loss", integer(s.greatestSessionLoss), "greatestSessionLoss");
    show("Longest win streak", integer(s.longestWinningStreak), "longestWinningStreak");
    show("Longest loss streak", integer(s.longestLosingStreak), "longestLosingStreak");
    show("Wins after deviating", integer(s.winsAfterDeviation), "winsAfterDeviation");
    show("Side-bet wins", integer(s.sideBetWins), "sideBetWins");
    show("Side-bet losses", integer(s.sideBetLosses), "sideBetLosses");
    show("Side-bet net", integer(s.sideBetProfitSum), "sideBetProfitSum");
    show("Hands settled for variance", integer(s.handProfitCount), "handProfitCount");
    {
        // The record keeps the SUM of per-hand nets; the panel shows the mean
        // net/hand, which is what a per-hand figure means to a reader.
        const double mean = s.handProfitCount > 0
                              ? static_cast<double>(s.handProfitSum) / static_cast<double>(s.handProfitCount)
                              : 0.0;
        show("Mean net per hand", meanLabel(mean), "handProfitSum");
    }
    {
        // The record keeps the sum of squared nets; the panel shows the std dev
        // those same accumulators imply, so the number on screen is the record's
        // own variance rather than a second calculation.
        show("Std dev per hand", stdDevLabel(s), "handProfitSumSq");
    }

    // The deliberate omissions, each named with a reason.
    omit("Recent deviations", "recentDeviations",
         "the Leaks tab owns this list; it is capped at 10 and cleared at the shoe boundary");
    omit("Strategy hits", "strategyHits",
         "shown as the strategy accuracy percentage, not as a raw count");
    omit("Strategy deviations", "strategyDeviations",
         "shown as the strategy accuracy percentage, not as a raw count");
    omit("Strategy decisions", "strategyTotal",
         "the denominator of the strategy accuracy percentage");
    omit("Bet distribution", "betDistribution",
         "a histogram, not a scalar row; the bet-distribution chart owns it");

    return rows;
}

// Rule 4: a career number that covers Regular play only has to say which mode it read.
std::string StatsDashboard::leakModeLabel() const
{
    return "Career ledger: Regular shoes only (Daily and tournament shoes are not priced)";
}

void StatsDashboard::update(float deltaTime)
{
    // Frame pacing for AppMode parity (mirrors Tournament / StrategyTrainer). Pure-logic tests never call this on the
    // deterministic path, so it only accumulates a timer here; tab switching is driven by InputHandler instead.
    frameTimer_ += deltaTime;
}

// ---------------------------------------------------------------------------
// C1d -- the Profits tab's smoothing mode.
//
// The mode is a property of the PANEL, not of the chart maths: chart::movingAverage
// stays pure and window-free, and the panel owns the one bit of state that says
// which of its two pure outputs to draw. The window (5 samples) is fixed in the
// caller, so the label printed below the axis and the curve drawn above it cannot
// disagree about what "smoothed" means.
// ---------------------------------------------------------------------------
int StatsDashboard::smoothingMode() const
{
    return smoothingMode_;
}

void StatsDashboard::toggleSmoothing()
{
    // A flip, never a ratchet: two clicks is the identity, which is what a toggle
    // has to be. The mode has exactly two states, so the accessor and the flip
    // share the same pair of literals rather than a modulo nobody can read.
    smoothingMode_ = (smoothingMode_ == 0) ? 1 : 0;
}

std::string StatsDashboard::smoothingLabel() const
{
    // ASCII only (U13), and the window is IN the string, so the panel states the
    // algorithm it used rather than leaving "smoothed" to be guessed.
    return smoothingMode_ == 0 ? "line: raw" : "line: 5-round moving average";
}

// The pane the curve is drawn into, expressed ONCE. The same fractions the draw
// site uses, so the click and the curve cannot drift apart: a click that toggles
// the mode where no curve is drawn is the defect this exists to prevent. World
// units, never window pixels -- the caller passes the view size.
sf::FloatRect StatsDashboard::profitsPlotRect(float worldW, float worldH)
{
    // The size is expressed as the fraction of the world it occupies rather than as a
    // difference of two scaled edges: 0.88 - 0.12 and 0.55 - 0.26 are the same spans, but
    // subtracting two rounded products is not the same float as scaling the span once, and
    // the hit-test, the drawn curve and the test must agree bit for bit at 900x560.
    return sf::FloatRect(sf::Vector2f(worldW * 0.12f, worldH * 0.26f),
                         sf::Vector2f(worldW * 0.76f, worldH * 0.29f));
}

// ---------------------------------------------------------------------------
// D1a -- the Profits tab's scroll window. The state is the panel's (see
// profitsScrollOffset_ in the header), and this is the ONE accessor the curve, the
// bars and the y ticks are drawn from. The old draw site scaled the curve to the
// min/max of the ENTIRE bankrollSeries and sized every bar at
// `(w * 0.76f) / perRoundProfit.size()` -- at 600 rounds that is a 1.6 px slot
// whose bar is a 1 px hairline, and a 607-chip span squeezed into 209 world
// units. Both are asserted against this accessor by
// tests/test_dashboard_profits_scroll.cpp (`Profits:scroll:`).
//
// The page size is derived from the PANE'S PIXEL BUDGET, never a magic sample
// count: the per-round bars are the binding constraint, so a page never holds
// more samples than the pane's width can carry at one world unit per bar plus
// its gap. That is what keeps every bar at or above one pixel at any window
// size, and what makes the window strictly smaller than a long series.
//
// The offset is a SAMPLE count, not a pixel position, so a window resize does
// not move the page the operator asked for.
// ---------------------------------------------------------------------------
StatsDashboard::ProfitsWindow StatsDashboard::profitsVisibleWindow(float worldW, float worldH,
                                                                  int offset) const
{
    ProfitsWindow win;
    const std::size_t series = computed_.bankrollSeries.size();
    if (series == 0u)
        return win;

    // The pane the curve is drawn into -- profitsPlotRect(), the ONE rect the
    // smoothing click hit-tests. The window's plot rect is DERIVED from it, never
    // re-derived from fresh fractions, so the click and the curve cannot drift.
    const sf::FloatRect pane = profitsPlotRect(worldW, worldH);
    win.plot = pane;

    // The page size from the pane's own pixel budget: one world unit per bar plus
    // one world unit of gap, so a bar is never under one pixel at any size.
    const std::size_t pixelBudget = static_cast<std::size_t>(pane.size.x / 2.0f);
    win.count = std::min(series, std::max<std::size_t>(1u, pixelBudget));

    // The offset is a signed displacement from the NEWEST page (0 = the newest
    // samples, negative = older). It clamps at both ends of the series: never
    // past the last sample, never below the first.
    const int maxBack = static_cast<int>(series - win.count);
    const int shifted = std::max(-maxBack, std::min(0, offset));
    win.first = static_cast<std::size_t>(maxBack + shifted);

    // The curve's samples: the raw series, or the pure helper over the WHOLE
    // series and then sliced. Smoothing the whole series rather than the page is
    // what keeps a page boundary from changing the curve: the moving average's
    // window must see the samples just before the page, which exist.
    std::vector<double> whole;
    whole.reserve(series);
    for (const long long v : computed_.bankrollSeries)
        whole.push_back(static_cast<double>(v));
    if (smoothingMode_ == 1)
        whole = chart::movingAverage(whole, 5);
    win.curveSamples.assign(whole.begin() + win.first,
                            whole.begin() + win.first + win.count);

    // The bars scroll with the curve (D1a-2 = (a)).
    win.barNets.assign(computed_.perRoundProfit.begin() + win.first,
                       computed_.perRoundProfit.begin() + win.first + win.count);

    // The y range is the min/max of the VISIBLE samples only -- the whole-series
    // range is what compressed the curve into a flat band.
    win.yRange = chart::range(win.curveSamples);

    // The ticks come from the same furniture the graph is labelled with, at the
    // density the frame's own world size implies (D0a-1 = (c)).
    const chart::Frame plot{pane.position.x, pane.position.x + pane.size.x,
                            pane.position.y, pane.position.y + pane.size.y};
    win.yTicks = chart::axisTicks(win.yRange, true,
                                  chart::autoTickCount(plot.bottom - plot.top), plot,
                                  chart::Axis::Y);
    win.xTicks = chart::axisTicks(chart::Range{static_cast<double>(win.first),
                                               static_cast<double>(win.first + win.count - 1u)},
                                  true, chart::autoTickCount(plot.right - plot.left), plot,
                                  chart::Axis::X);
    return win;
}

// The scroll the input path performs, reached headlessly (the *ForTest()
// convention): it is the LIVE path at the world size the app's view is authored
// at -- the same precedent the header's leakLayoutForTest() follows -- so a
// notch and a page cannot disagree about what "one screen" means, and there is
// no second page rule to keep in step.
void StatsDashboard::scrollProfitsForTest(int notches)
{
    scrollProfits(notches, 1600.f, 900.f);
}

// The furthest the window can scroll back AT A GIVEN WORLD SIZE: 0 when the
// series fits in one page, so a short series cannot be scrolled at all. The
// page comes from the accessor at that size -- the ONE page rule.
int StatsDashboard::profitsMaxScrollOffsetForTest(float worldW, float worldH) const
{
    const std::size_t series = computed_.bankrollSeries.size();
    if (series == 0u)
        return 0;
    const ProfitsWindow page = profitsVisibleWindow(worldW, worldH, 0);
    return static_cast<int>(series - std::min(series, page.count));
}

// The Profits tab's own hint: the controls that tab answers to. A control that
// is not printed is a control that is never found.
const char* StatsDashboard::profitsHintText() const
{
    return "Left/Right: tab   Wheel / PageUp-PageDown: scroll rounds   Esc: back";
}

const char* StatsDashboard::profitsEmptyText()
{
    return "No rounds recorded yet - this graph reads the career history, oldest round at the left";
}

// D1a -- the LIVE scroll: the input handler passes the view size it is drawing at,
// so "one notch = one screen" is the SAME page profitsVisibleWindow() derives from
// that size -- never a second page rule. Positive notches are NEWER (D1a-1 = (b)).
void StatsDashboard::scrollProfits(int notches, float worldW, float worldH)
{
    const ProfitsWindow page = profitsVisibleWindow(worldW, worldH, 0);
    const std::size_t series = computed_.bankrollSeries.size();
    if (series == 0u || page.count == 0u)
        return;
    const int maxBack = static_cast<int>(series - page.count);
    const long long moved = static_cast<long long>(profitsScrollOffset_) +
                            static_cast<long long>(notches) * static_cast<long long>(page.count);
    profitsScrollOffset_ = static_cast<int>(std::max(-maxBack, std::min(0, static_cast<int>(moved))));
}
void StatsDashboard::advanceTab(bool forward)
{
    // The range bound names the LAST enum value, so appending Leaks moves the cycle and nothing else:
    // Overview=0, Hands=1, Profits=2, Progress=3, Leaks=4.
    const int count = static_cast<int>(Tab::Leaks) + 1;
    int idx = (static_cast<int>(tab_) + (forward ? 1 : -1) + count) % count;
    tab_ = static_cast<Tab>(idx);
}

// ---------------------------------------------------------------------------
// Presentation only. Reads computed_ (set by feed()); mutates nothing in the game.
// Tabbed interface: Overview lists career totals, Hands lists recent rounds, Profits draws
// the bankroll curve + per-round profit bars from the chart data arrays.
// ---------------------------------------------------------------------------
void StatsDashboard::draw(sf::RenderWindow& window) const
{
    // World units, not window pixels -- see worldDrawSize(). Every tab below lays out against this.
    const sf::Vector2f world = worldDrawSize(window);
    const float w = world.x;
    const float h = world.y;
    const float cx = w / 2.0f;

    window.clear(sf::Color(15, 22, 30));   // deep-teal backdrop distinct from every other mode

    // D8a FIX-NOW: the dashboard title's size and y are DERIVED from the row panels'
    // section title (PresentationLayout::statsSectionTitleY), not authored as a fraction.
    // The old 34 pt literal at h*0.08 put its measured box (72..118 at 900) on top of
    // "LEAK REPORT" / "HAND EXTREMES" / "CAREER OVERVIEW" (91..132) -- the text-on-text
    // the operator saw. 22 pt is the largest size that clears the section title at the
    // smallest asserted world size (900x560), where the section title's top is 36.6.
    textdraw::centeredText(window, "STATISTICS DASHBOARD",
                           PresentationLayout::kStatsDashboardTitlePt,
                           worldDrawSize(window).x / 2.0f,
                           PresentationLayout::statsDashboardTitleY(h),
                           sf::Color(255, 215, 0), textdraw::Anchor::Top);

    // Tab bar: equally-spaced labels with the active one highlighted (navigation lives in InputHandler).
    // The width is DERIVED from the tab count, not a fixed fraction: adding a tab to a hard-coded
    // spacing would push the last label off the right edge at every resolution (the U3 class of
    // defect -- layout that only fits one size). Both bounds name the LAST enum value, so the bar
    // reflows at every size and every existing index stays put.
    const int tabCount = static_cast<int>(Tab::Leaks) + 1;
    const char* tabLabels[static_cast<int>(Tab::Leaks) + 1] = {"Overview", "Hands", "Profits",
                                                               "Progress", "Leaks"};
    const float tabTop = h * 0.16f;
    const float tabWidth = w / static_cast<float>(tabCount);
    for (int i = 0; i < tabCount; ++i)
    {
        bool active = (tab_ == static_cast<Tab>(i));
        textdraw::centeredText(window, tabLabels[i], active ? 24u : 20u,
                               tabWidth * i + tabWidth / 2.0f, tabTop,
                               active ? sf::Color(255, 255, 255) : sf::Color(150, 160, 170),
                               textdraw::Anchor::Top);

        sf::RectangleShape bar(sf::Vector2f(tabWidth - 12.f, 3.f));
        bar.setFillColor(active ? sf::Color(255, 215, 0) : sf::Color(70, 80, 90));
        // D8c: below the MEASURED line box, not below getLocalBounds().height. The old
        // `bounds.size.y + 4` put the bar through the MIDDLE of every label with no
        // descender ("Hands", "Overview", "Profits") -- the height that formula returns
        // is the cap height, ~14 at 20 pt, while the glyphs' line box is 27.24. The tabs
        // read as struck-through. The bar now clears the box at every size, and the
        // guard registers it as a Frame so no text can land on it.
        const float tabLineBox = active ? PresentationLayout::kStatsTabLineBox24
                                        : PresentationLayout::kStatsTabLineBox20;
        bar.setPosition(sf::Vector2f(tabWidth * i + 6.f,
                                     tabTop + tabLineBox + PresentationLayout::kStatsTabUnderlineGap));
        window.draw(bar);
    }

    switch (tab_)
    {
    case StatsDashboard::Tab::Overview:
    {
        // C1d: the list is no longer hand-typed here -- overviewRows() enumerates
        // every field the record carries, and the bands come from
        // PresentationLayout::overviewLayout. A hand-typed list is a list that
        // drifts, and `y += 34.f` is a pitch that eventually touches the row
        // below it. One builder, one layout, one draw.
        drawOverviewTab(window);
        break;
    }
    case StatsDashboard::Tab::Hands:
    {
        // C1d: the last-10 list is gone. The rows come from handsRows(), the ONE
        // builder the tests call too -- no second sort, no second net, no
        // `visible = 16u` presentation cap that hides the rest silently.
        drawHandsTab(window);
        break;
    }
    case StatsDashboard::Tab::Profits:
    {
        // D1a -- the whole draw site moves into drawProfitsTab(): the curve, the
        // bars and the y ticks come from profitsVisibleWindow(), not from the
        // whole series, and the two hand-placed 15 px captions are replaced by
        // ONE chart::axesLayout call. The pane stays profitsPlotRect() -- the
        // ONE rect the smoothing click hit-tests -- and the smoothing toggle
        // still works inside the window.
        drawProfitsTab(window);
        break;
    }
    case StatsDashboard::Tab::Progress:
        drawProgressTab(window);
        break;
    case StatsDashboard::Tab::Leaks:
        drawLeaksTab(window);
        break;
    }

    // The hint names every control the CURRENT tab responds to. The Progress tab has two extra keys,
    // and a control that is not printed is a control that is never found.
    // The Progress tab's hint comes from the same builder the tab draws from, so the
    // two axes are stated in plain words that match the controls -- shorthand like
    // "S: shoe / session" is not a description of an axis.
    // D1a -- the Profits tab gained a scroll control (the wheel and PageUp/PageDown),
    // so it names its own controls too: a control that is not printed is a control
    // that is never found.
    const char* hintText = (tab_ == Tab::Progress)
                               ? progressHintText()
                               : (tab_ == Tab::Profits)
                                     ? profitsHintText()
                                     : "Left/Right: tab   Esc: back";
    textdraw::centeredText(window, hintText, 14, cx, h - 24.f,
                           sf::Color(140, 150, 160), textdraw::Anchor::Top);
}

// ---------------------------------------------------------------------------
// D1a -- the Profits tab: a scrollable window over the full history, a y axis
// scaled to the VISIBLE window, and a graph that states what it shows.
//
// The old draw site hand-placed two 15 px captions at a fixed -14 px offset and
// scaled everything to the WHOLE series: at 600 rounds the bars were 1.6 px wide
// (drawn as 1 px hairlines) and a 607-chip span squeezed into 209 world units.
// Both are gone: the curve, the bars and the ticks come from
// profitsVisibleWindow(), and the graph's furniture comes from ONE
// chart::axesLayout call -- titleSlot, axisLabels (with their units), axisTicks
// at the density the frame's own world size implies, and legendRows in the
// right gutter. The strings live in profitsLabels() so the renderer and
// layoutdump::dump() name the same graph (rule 7).
// ---------------------------------------------------------------------------
StatsDashboard::ProfitsLabels StatsDashboard::profitsLabels() const
{
    ProfitsLabels l;
    // The title states what the graph shows AND the window it is drawn over --
    // a scrolled chart that does not say which rounds it shows is a chart that
    // lies about the history.
    l.title = "Bankroll and per-round net profit - Profits tab";
    // The unit is CHIPS, the panel's currency (src/StatsDashboard.cpp:311,329,373,483).
    l.yText = "bankroll, in chips";
    l.xText = "rounds (oldest at the left)";
    // The legend names BOTH series, in the ink each is drawn in.
    l.series.push_back(chart::LegendEntry{"gold line: bankroll, in chips", sf::Color(255, 215, 0)});
    l.series.push_back(chart::LegendEntry{"bars: per-round net, in chips", sf::Color(103, 255, 103)});
    return l;
}

// The graph's furniture, computed ONCE. The renderer draws from this and the
// layout dump emits from this, so the screen and the dump cannot name
// different things.
StatsDashboard::ProfitsGraphLayout StatsDashboard::profitsGraphLayout(float worldW, float worldH) const
{
    ProfitsGraphLayout g;
    const ProfitsWindow win = profitsVisibleWindow(worldW, worldH, profitsScrollOffset_);
    g.first = win.first;
    g.count = win.count;

    const sf::Vector2f drawSize(worldW, worldH);
    const chart::Frame plot{win.plot.position.x, win.plot.position.x + win.plot.size.x,
                            win.plot.position.y, win.plot.position.y + win.plot.size.y};
    const ProfitsLabels l = profitsLabels();

    // The ONE call a self-describing chart makes (D0a's published surface). The
    // title is 24 world units (D1a-3 = (b)); the legend rows are one line of
    // that height apart, so the named text line and the swatch share a row.
    g.axes = chart::axesLayout(l.title, l.yText, l.xText, win.yRange, !win.curveSamples.empty(),
                               l.series, plot, drawSize, 24.f, 24.f);
    return g;
}

// The Profits tab, split out of draw() for the same reason the Progress,
// Overview and Hands tabs are: the tab's layout is one function an on-screen
// check can reason about, and it draws ONLY what profitsVisibleWindow() and
// profitsGraphLayout() return.
void StatsDashboard::drawProfitsTab(sf::RenderWindow& window) const
{
    const sf::Vector2f world = worldDrawSize(window);
    const ProfitsGraphLayout g = profitsGraphLayout(world.x, world.y);
    const ProfitsWindow win = profitsVisibleWindow(world.x, world.y, profitsScrollOffset_);
    if (win.count == 0u)
    {
        // D8a FIX-NOW: an empty panel must say what it looked at, not be silent. That is
        // the rule the Hands tab states at :1136 ("An empty panel must say what it looked
        // at, not be silent"), the Leaks tab mirrors at :2312 ("No leaks recorded yet."),
        // and the Progress tab encodes as a chart-spec title at :483. The Profits tab used
        // to `return` here with NO line at all, so a player with no history saw a BLANK
        // content area under the tab bar -- the vision pass scored it CRITICAL (empty
        // screen), and it was right: every sibling tab says why it is empty and this one
        // said nothing. The line sits in the graph's OWN title slot (titleSlot is
        // data-independent -- only axisTicks() reads hasData, src/ChartPrimitives.cpp:495-520),
        // at the body size the Leaks tab's empty line uses, and names the source the graph
        // reads -- the Progress tab's shape.
        // The position is profitsPlotRect -- the ONE rect the click and the curve read --
        // NOT the graph's axes: with no data profitsVisibleWindow() returns a DEFAULT
        // window whose plot is (0,0,0,0) (src/StatsDashboard.cpp:1584), so axesLayout's
        // titleSlot computes plot.top - height = -32.7 and clamps it to y 0
        // (src/ChartPrimitives.cpp:301-320). Drawing at the axes' title slot would put
        // this line on top of "STATISTICS DASHBOARD" -- the collision class this round
        // exists to eliminate. profitsPlotRect is data-independent by construction
        // (fractions of the world only), so it is the honest band for the sentence.
        const sf::FloatRect band = profitsPlotRect(world.x, world.y);
        textdraw::drawText(window, profitsEmptyText(), 15u,
                           sf::Vector2f(band.position.x, band.position.y),
                           sf::Color(150, 160, 170));
        return;
    }

    const chart::Frame plot = g.axes.plot;

    // ---- the bankroll curve, scaled to the VISIBLE window's range ----
    // The old site scaled to the min/max of the ENTIRE series; this scales to
    // win.yRange, which is the min/max of the samples ON SCREEN.
    if (!win.curveSamples.empty())
    {
        sf::VertexArray curve(sf::PrimitiveType::Lines, win.curveSamples.size());
        for (std::size_t i = 0; i < win.curveSamples.size(); ++i)
        {
            const float x = win.curveSamples.size() > 1
                                ? chart::scaleX(i, win.curveSamples.size(), plot)
                                : (plot.left + plot.right) * 0.5f;
            curve[i].position = sf::Vector2f(x, chart::scaleY(win.curveSamples[i], win.yRange, plot));
            curve[i].color = sf::Color(255, 215, 0);
        }
        window.draw(curve);
    }

    // ---- the per-round bars: they SCROLL with the window (D1a-2 = (a)) ----
    // The bar width is computed from the VISIBLE count, so a bar plus its gap
    // always reaches one world unit and no bar is a sub-pixel hairline.
    if (!win.barNets.empty())
    {
        float maxAbs = 1.0f;
        for (int v : win.barNets)
            maxAbs = std::max(maxAbs, static_cast<float>(std::abs(v)));
        const float barSlot = (plot.right - plot.left) / static_cast<float>(win.barNets.size());
        const float zeroLine = (plot.top + plot.bottom) * 0.5f;
        const float halfSpan = (plot.bottom - plot.top) * 0.5f;
        for (std::size_t i = 0; i < win.barNets.size(); ++i)
        {
            const float barH = static_cast<float>(win.barNets[i]) / maxAbs * halfSpan;
            sf::RectangleShape bar(sf::Vector2f(std::max(1.f, barSlot - 1.f), std::abs(barH)));
            bar.setFillColor(win.barNets[i] >= 0 ? sf::Color(103, 255, 103) : sf::Color(255, 120, 120));
            const float top = win.barNets[i] >= 0 ? zeroLine - barH : zeroLine;
            bar.setPosition(sf::Vector2f(plot.left + static_cast<float>(i) * barSlot, top));
            window.draw(bar);
        }
    }

    // ---- the graph's furniture: ONE axesLayout call, not two hand-placed captions ----
    // The title is bold on the variable face (D1a-3 = (b)): no second font asset.
    if (!g.axes.title.text.empty())
    {
        textdraw::drawText(window, g.axes.title.text, 24u,
                           sf::Vector2f(g.axes.title.box.left, g.axes.title.box.top),
                           sf::Color(255, 215, 0), true);
    }

    // The axis labels, drawn into the boxes the layout measured. The y label is
    // right-aligned to the gutter it owns; the x label starts the strip below.
    // (R1) the file-local drawLabel lambda is gone: its empty-text / degenerate-box guard
    // stays at the call site, its body is textdraw::drawText.
    if (!g.axes.labels.y.text.empty() && g.axes.labels.y.box.right > g.axes.labels.y.box.left &&
        g.axes.labels.y.box.bottom > g.axes.labels.y.box.top)
        textdraw::drawText(window, g.axes.labels.y.text, 14u,
                           sf::Vector2f(g.axes.labels.y.box.left, g.axes.labels.y.box.top),
                           sf::Color(170, 180, 190));
    if (!g.axes.labels.x.text.empty() && g.axes.labels.x.box.right > g.axes.labels.x.box.left &&
        g.axes.labels.x.box.bottom > g.axes.labels.x.box.top)
        textdraw::drawText(window, g.axes.labels.x.text, 14u,
                           sf::Vector2f(g.axes.labels.x.box.left, g.axes.labels.x.box.top),
                           sf::Color(170, 180, 190));

    // The evenly spaced ticks and their values -- the axis the operator asked for.
    for (const chart::Tick& tick : g.axes.yTicks)
    {
        sf::RectangleShape mark(sf::Vector2f(6.f, 1.f));
        mark.setFillColor(sf::Color(170, 180, 190));
        mark.setPosition(sf::Vector2f(plot.left - 6.f, tick.pos));
        window.draw(mark);
        const std::string value = std::to_string(static_cast<long long>(tick.value));
        textdraw::drawText(window, value, 13u,
                           sf::Vector2f(plot.left - 6.f - 4.f - static_cast<float>(value.size()) * 8.f,
                                        tick.pos - 7.f),
                           sf::Color(170, 180, 190));
    }
    for (const chart::Tick& tick : g.axes.xTicks)
    {
        sf::RectangleShape mark(sf::Vector2f(1.f, 6.f));
        mark.setFillColor(sf::Color(170, 180, 190));
        mark.setPosition(sf::Vector2f(tick.pos, plot.bottom));
        window.draw(mark);
        const std::string value = std::to_string(static_cast<long long>(tick.value));
        textdraw::drawText(window, value, 13u, sf::Vector2f(tick.pos, plot.bottom + 2.f),
                           sf::Color(170, 180, 190));
    }

    // The legend: the gutter swatch is the colour key, and the named text line
    // stays the naming mechanism (R2-3(a)) -- the row's text box is where that
    // line draws.
    const ProfitsLabels l = profitsLabels();
    for (std::size_t i = 0; i < g.axes.legend.size() && i < l.series.size(); ++i)
    {
        const chart::LegendRow& row = g.axes.legend[i];
        if (!(row.swatch.right > row.swatch.left))
            continue; // no room in the gutter: the key is not drawn, and nothing overlaps
        textdraw::drawSwatch(window, row.swatch.left, row.swatch.top,
                             row.swatch.right - row.swatch.left,
                             row.swatch.bottom - row.swatch.top, l.series[i].color);
        textdraw::drawText(window, l.series[i].name, 13u,
                           sf::Vector2f(row.text.left, row.text.top), l.series[i].color);
    }

    // The mode is named on the panel next to the curve (C1d's contract survives
    // the scroll: the toggle still works inside the window and says which it did).
    textdraw::drawText(window, smoothingLabel(), 14u, sf::Vector2f(plot.left, plot.top - 18.f),
                       sf::Color(170, 180, 190));
}

// ---------------------------------------------------------------------------
// The Progress tab. Two charts, two axes, every string named.
//
// Nothing here uses a hard-coded pixel offset, and nothing here writes a string of its
// own: every title, caption, legend line and empty-state line comes from the element
// list built below, and every y comes from PresentationLayout's band helper.
// That is the C1c contract -- the headless cases and the on-screen check read the SAME
// list the renderer draws from, so the screen and the test cannot name different things.
// U3 was exactly the defect this replaces: absolute-pixel footers overlapping the rows
// at 900x560 while the table reflowed fine.
// ---------------------------------------------------------------------------
void StatsDashboard::drawProgressTab(sf::RenderWindow& window) const
{
    // World units, like the rest of draw(). The bands come from the pure helper in
    // PresentationLayout.hpp -- the same one the headless case asserts at 1280x800 and
    // 900x560 -- so the strings the renderer draws and the strings the test names sit in
    // the same boxes at every size, letterboxed included.
    const sf::Vector2f world = worldDrawSize(window);
    const float w = world.x;
    const float h = world.y;

    // The element list this renderer draws. Every string below is looked up in it by id;
    // an element with no entry draws nothing, which is the point of the contract.
    const std::vector<ProgressChartSpec> spec = progressChartSpec();
    auto findSpec = [&spec](const char* id) -> const ProgressChartSpec* {
        for (const auto& s : spec)
            if (s.id == id)
                return &s;
        return nullptr;
    };
    // One text drawer, so every string on this tab is placed the same way and sized from
    // the band it belongs to.
    // (R1) the file-local drawLine lambda is gone: its empty-text guard stays at each call
    // site and its body is textdraw::drawText.

    // D1b -- the colour KEY. A legend line that only names an ink in words is
    // half a key: the reader still has to guess which of the panel's fills it
    // points at. So every line gets the swatch of the colour its own element
    // draws, read from progressLegendEntries() -- the same list the fills, the
    // curve and the strokes are drawn from -- which is what makes the key and
    // the ink one contract rather than two that can drift. The bar sits in the
    // left gutter, LEFT of the text column, so it never overlaps the string.
    const std::vector<chart::LegendEntry> entries = progressLegendEntries();
    auto keyColor = [&entries](const std::string& title) -> sf::Color {
        for (const chart::LegendEntry& e : entries)
            if (e.name == title)
                return e.color;
        return sf::Color(0, 0, 0, 0);   // no entry: no key, and no ink claimed
    };
    // (R1) the file-local drawSwatch lambda is gone -- textdraw::drawSwatch carries the
    // same 12x8 bar and the same color.a == 0 guard.
    // The band model reserves room for the lines the tab can draw at ANY selection --
    // the curve legend + the strokes legend on the top, the live legend + the empty-state
    // line on the bottom. Both panels ask for the same count so the two stacks agree.
    // D1b -- the count moves from 2 to 4: the top chart now names its own fills
    // (the gain band and the loss band) on their own lines, and the bottom chart
    // names the live curve and the empty-state line it already drew. The stack is
    // solved for BOTH panels from ONE value (PresentationLayout::progressPanelLayout
    // :947-959), so passing 4 upper / 2 lower would make the two calls disagree
    // about where the lower panel sits and re-create the overlap defect -- the
    // count is passed to both. Measured: plotEach 43.2 world units at 900x560 and
    // 144.0 at 1280x800, `fits` true at both; the band case in
    // tests/test_progress_tab.cpp is the check, and it is not weakened.
    const int legendLines = 4;
    const PresentationLayout::ProgressPanelLayout top =
        PresentationLayout::progressPanelLayout(w, h, true, legendLines);
    const PresentationLayout::ProgressPanelLayout bottom =
        PresentationLayout::progressPanelLayout(w, h, false, legendLines);

    // ---- Top chart: bankroll at shoe end, across shoes, for the SELECTED source ----
    const std::vector<double> career = progressCareerSeries();
    const chart::Frame topFrame{w * 0.12f, w * 0.88f, top.plotTop, top.plotBottom};

    // The title names the source: career longHistory is Regular-only, so a chart that
    // reads "the history" without saying which silently omits the other shoes.
    if (const ProgressChartSpec* s = findSpec("top-career-curve"))
        if (!s->title.empty())
            textdraw::drawText(window, s->title, 17, sf::Vector2f(top.textLeft, top.titleY),
                               kProgressTitleText);

    if (career.empty())
    {
        // "Nothing here" only counts as honest if it says where here is: the history it
        // looked for and the range it looked over, both in the element's own string.
        if (const ProgressChartSpec* s = findSpec("top-empty-line"))
            if (!s->title.empty())
                textdraw::drawText(window, s->title, 16,
                                   sf::Vector2f(w * 0.20f, (topFrame.top + topFrame.bottom) * 0.5f),
                                   kProgressEmptyText);
    }
    else
    {
        const std::vector<chart::Extreme> buckets =
            chart::bucketExtremes(career, PresentationLayout::kProgressPixelBudget);
        std::vector<double> maxima, minima;
        maxima.reserve(buckets.size());
        minima.reserve(buckets.size());
        for (const auto& b : buckets)
        {
            maxima.push_back(b.max);
            minima.push_back(b.min);
        }

        // One scale for the curve, the strokes and the shading, taken from the FULL series,
        // so downsampling cannot move the axis.
        const chart::Range r = chart::range(career);

        // The shading is an element of its own -- the largest ink on the panel and the one
        // that had no string at all. It is named on the curve's legend line.
        // D1b -- the fills are drawn FIRST, under the lines, so the curve and the
        // strokes stay readable on top of them. Each fill is gated by its own
        // spec element: an element the builder says draws no ink (a falling
        // career has no gain band, a rising one no loss band) puts no ink here,
        // exactly as the drawdown gate below stops a rising career claiming a
        // drawdown. The base is the START bankroll -- career.front() -- which is
        // a different question from the running peak the band below answers.
        if (const ProgressChartSpec* s = findSpec("top-gain-shading"))
        {
            if (s->plotsData)
            {
                const std::vector<sf::Vertex> gains =
                    chart::gainBands(career, topFrame, kProgressGainFill, career.front());
                if (!gains.empty())
                    window.draw(gains.data(), gains.size(), sf::PrimitiveType::Triangles);
            }
        }
        if (const ProgressChartSpec* s = findSpec("top-loss-shading"))
        {
            if (s->plotsData)
            {
                const std::vector<sf::Vertex> losses =
                    chart::lossBands(career, topFrame, kProgressLossFill, career.front());
                if (!losses.empty())
                    window.draw(losses.data(), losses.size(), sf::PrimitiveType::Triangles);
            }
        }

        // The drawdown band keeps its meaning -- peak-to-trough, the same
        // geometry as before -- and only its colour: the panel carries no red,
        // and a drawdown is a loss, so it takes the loss orange. Its gate is
        // unchanged.
        if (findSpec("top-drawdown-shading") != nullptr)
        {
            const std::vector<sf::Vertex> bands =
                chart::drawdownBands(career, topFrame, kProgressDrawdownFill);
            if (!bands.empty())
                window.draw(bands.data(), bands.size(), sf::PrimitiveType::Triangles);
        }

        const std::vector<sf::Vertex> curve = chart::polyline(career, topFrame, kProgressCurve);
        if (curve.size() >= 2)
            window.draw(curve.data(), curve.size(), sf::PrimitiveType::Lines);
        else
            window.draw(curve.data(), 1, sf::PrimitiveType::Points);

        const std::vector<sf::Vertex> hi = chart::polyline(maxima, topFrame, kProgressStrokeHigh);
        const std::vector<sf::Vertex> lo = chart::polyline(minima, topFrame, kProgressStrokeLow);
        if (hi.size() >= 2)
            window.draw(hi.data(), hi.size(), sf::PrimitiveType::Lines);
        else if (hi.size() == 1)
            window.draw(hi.data(), 1, sf::PrimitiveType::Points);
        if (lo.size() >= 2)
            window.draw(lo.data(), lo.size(), sf::PrimitiveType::Lines);

        // The x axis and the y range the curve is scaled to, in the words the controls use.
        // D8b -- the hand-placed `top-axis-caption` string is gone: the axis
        // words come from the ONE chart::axesLayout call the tab makes
        // (progressTopAxes), and so do the ticks. The x label is drawn in the
        // tab's existing caption grey at the caption band -- the on-screen
        // check P3/P4 reads neutral ink there and no gold, so the colour and
        // the band are the tab's, not a new one.
        const chart::AxisLayout topAxes = progressTopAxes(w, h);
        if (!topAxes.labels.x.text.empty())
            textdraw::drawText(window, topAxes.labels.x.text, 13,
                               sf::Vector2f(topAxes.labels.x.box.left, top.captionY),
                               kProgressCaptionText); // the tab's caption band
        if (!topAxes.labels.y.text.empty())
        {
            sf::Text yLabel(FontManager::get(), topAxes.labels.y.text, 13);
            yLabel.setFillColor(kProgressCaptionText);
            const sf::FloatRect measured = yLabel.getLocalBounds();
            // The layout right-aligns the y label to the plot's left edge, in
            // the gutter it owns -- the tree's convention (Constants.hpp:192).
            yLabel.setOrigin(sf::Vector2f(measured.size.x, measured.position.y + measured.size.y * 0.5f));
            yLabel.setPosition(sf::Vector2f(topAxes.labels.y.box.right,
                                            (topAxes.labels.y.box.top + topAxes.labels.y.box.bottom) * 0.5f));
            window.draw(yLabel);
        }
        for (const chart::Tick& t : topAxes.yTicks)
        {
            sf::VertexArray mark(sf::PrimitiveType::Lines, 2);
            mark[0].position = sf::Vector2f(topAxes.plot.left, t.pos);
            mark[1].position = sf::Vector2f(topAxes.plot.left + 6.f, t.pos);
            mark[0].color = mark[1].color = kProgressCurve;
            window.draw(mark);
        }
        for (const chart::Tick& t : topAxes.xTicks)
        {
            sf::VertexArray mark(sf::PrimitiveType::Lines, 2);
            mark[0].position = sf::Vector2f(t.pos, topAxes.plot.bottom - 6.f);
            mark[1].position = sf::Vector2f(t.pos, topAxes.plot.bottom);
            mark[0].color = mark[1].color = kProgressCurve;
            window.draw(mark);
        }

        // The legend names EVERY colour the panel puts down, one element per line,
        // and each line carries the colour KEY of the ink its own element draws.
        // The count matches the band model's legendLines -- a colour with no line
        // is an anonymous ink, which is the defect. Each line is gated by its own
        // element's plotsData, so a rising career never prints a gain line.
        //
        // The curve's line is the one that carries the DRAWDOWN's key: the draw-
        // down band is named ON that line (its title is a substring of the curve's
        // legend, which the existing case at tests/test_progress_tab.cpp:315
        // asserts), so it has no line of its own -- and the curve's own colour is
        // named in words ("gold line"), so no gold swatch is drawn here. A gold
        // key in the legend band would be ink in a band that must carry only the
        // legend's own grey.
        if (const ProgressChartSpec* s = findSpec("top-career-curve"))
        {
            if (const ProgressChartSpec* d = findSpec("top-drawdown-shading"))
                textdraw::drawSwatch(window, top.textLeft - 18.f, top.legendY + 6.f, 12.f, 8.f,
                                     keyColor(d->title));
            if (!s->legend.empty())
                textdraw::drawText(window, s->legend, 14, sf::Vector2f(top.textLeft, top.legendY),
                                   kProgressLegendText);
        }
        if (const ProgressChartSpec* s = findSpec("top-gain-shading"))
        {
            if (s->plotsData)
            {
                textdraw::drawSwatch(window, top.textLeft - 18.f,
                                     top.legendY + PresentationLayout::kProgressLegendHeight + 6.f,
                                     12.f, 8.f, keyColor(s->title));
                if (!s->legend.empty())
                    textdraw::drawText(window, s->legend, 14,
                                       sf::Vector2f(top.textLeft,
                                                    top.legendY + PresentationLayout::kProgressLegendHeight),
                                       kProgressLegendText);
            }
        }
        if (const ProgressChartSpec* s = findSpec("top-loss-shading"))
        {
            if (s->plotsData)
            {
                textdraw::drawSwatch(window, top.textLeft - 18.f,
                                     top.legendY + 2 * PresentationLayout::kProgressLegendHeight + 6.f,
                                     12.f, 8.f, keyColor(s->title));
                if (!s->legend.empty())
                    textdraw::drawText(window, s->legend, 14,
                                       sf::Vector2f(top.textLeft,
                                                    top.legendY + 2 * PresentationLayout::kProgressLegendHeight),
                                       kProgressLegendText);
            }
        }
        if (const ProgressChartSpec* s = findSpec("top-maxmin-strokes"))
        {
            textdraw::drawSwatch(window, top.textLeft - 18.f,
                                 top.legendY + 3 * PresentationLayout::kProgressLegendHeight + 6.f,
                                 12.f, 8.f, keyColor(s->title));
            if (!s->legend.empty())
                textdraw::drawText(window, s->legend, 14,
                                   sf::Vector2f(top.textLeft,
                                                top.legendY + 3 * PresentationLayout::kProgressLegendHeight),
                                   kProgressLegendText);
        }
    }


    // ---- Bottom chart: the live curve, within ONE open play window ----
    // This is the U12 SCOPE axis, and it is on its own control. It is never presented as an option
    // alongside Career / Daily / Tournament, because those name a recorded history and this names a
    // play window -- the two are different axes (CONTEXT §5, the §G #6 decision).
    const std::vector<double> live = progressLiveSeries();
    const chart::Frame bottomFrame{w * 0.12f, w * 0.88f, bottom.plotTop, bottom.plotBottom};
    {
        // The title names the SCOPE -- this shoe or this session -- in the same words the
        // S control uses. The old string never said which window, so both states of the
        // control printed the same sentence.
        if (const ProgressChartSpec* s = findSpec("bottom-live-curve"))
            if (!s->title.empty())
                textdraw::drawText(window, s->title, 17, sf::Vector2f(bottom.textLeft, bottom.titleY),
                                   kProgressLiveTitleText);
    }

    if (live.empty())
    {
        // The empty line names the window it looked over, so the two states of the S
        // control never print the same sentence.
        if (const ProgressChartSpec* s = findSpec("bottom-empty-line"))
            if (!s->title.empty())
                textdraw::drawText(window, s->title, 16,
                                   sf::Vector2f(w * 0.20f, (bottomFrame.top + bottomFrame.bottom) * 0.5f),
                                   kProgressEmptyText);
    }
    else
    {
        const std::vector<sf::Vertex> curve = chart::polyline(live, bottomFrame, kProgressLiveCurve);
        if (curve.size() >= 2)
            window.draw(curve.data(), curve.size(), sf::PrimitiveType::Lines);
        else
            window.draw(curve.data(), 1, sf::PrimitiveType::Points);   // a one-point curve renders as a dot

        // The x axis and the y range, in the words the controls use -- the only thing
        // that separates a shoes-axis chart from a rounds-axis chart.
        // D8b -- the hand-placed `bottom-axis-caption` string is gone: the axis
        // words and the ticks come from the ONE chart::axesLayout call this
        // chart makes (progressBottomAxes), in the tab's caption grey at the
        // tab's caption band.
        const chart::AxisLayout bottomAxes = progressBottomAxes(w, h);
        if (!bottomAxes.labels.x.text.empty())
            textdraw::drawText(window, bottomAxes.labels.x.text, 13,
                               sf::Vector2f(bottomAxes.labels.x.box.left, bottom.captionY),
                               kProgressCaptionText);
        if (!bottomAxes.labels.y.text.empty())
        {
            sf::Text yLabel(FontManager::get(), bottomAxes.labels.y.text, 13);
            yLabel.setFillColor(kProgressCaptionText);
            const sf::FloatRect measured = yLabel.getLocalBounds();
            yLabel.setOrigin(sf::Vector2f(measured.position.x + measured.size.x,
                                         measured.position.y + measured.size.y * 0.5f));
            yLabel.setPosition(sf::Vector2f(bottomAxes.labels.y.box.right,
                                            (bottomAxes.labels.y.box.top + bottomAxes.labels.y.box.bottom) * 0.5f));
            window.draw(yLabel);
        }
        for (const chart::Tick& t : bottomAxes.yTicks)
        {
            sf::VertexArray mark(sf::PrimitiveType::Lines, 2);
            mark[0].position = sf::Vector2f(bottomAxes.plot.left, t.pos);
            mark[1].position = sf::Vector2f(bottomAxes.plot.left + 6.f, t.pos);
            mark[0].color = mark[1].color = kProgressLiveCurve;
            window.draw(mark);
        }
        for (const chart::Tick& t : bottomAxes.xTicks)
        {
            sf::VertexArray mark(sf::PrimitiveType::Lines, 2);
            mark[0].position = sf::Vector2f(t.pos, bottomAxes.plot.bottom - 6.f);
            mark[1].position = sf::Vector2f(t.pos, bottomAxes.plot.bottom);
            mark[0].color = mark[1].color = kProgressLiveCurve;
            window.draw(mark);
        }

        // The legend names the live curve and the window it is drawn over.
        if (const ProgressChartSpec* s = findSpec("bottom-live-curve"))
        {
            textdraw::drawSwatch(window, bottom.textLeft - 18.f, bottom.legendY + 6.f, 12.f, 8.f,
                                 keyColor(s->title));
            if (!s->legend.empty())
                textdraw::drawText(window, s->legend, 14, sf::Vector2f(bottom.textLeft, bottom.legendY),
                                   kProgressLegendText);
        }
        if (const ProgressChartSpec* s = findSpec("bottom-empty-line"))
        {
            textdraw::drawSwatch(window, bottom.textLeft - 18.f,
                                 bottom.legendY + PresentationLayout::kProgressLegendHeight + 6.f,
                                 12.f, 8.f, keyColor(s->title));
            if (!s->legend.empty())
                textdraw::drawText(window, s->legend, 14,
                                   sf::Vector2f(bottom.textLeft,
                                                bottom.legendY + PresentationLayout::kProgressLegendHeight),
                                   kProgressLegendText);
        }
    }
}


// ---------------------------------------------------------------------------
// The Leaks tab. The ranked list, the honesty label and the mode line.
//
// Nothing here computes a leak. The rows come from leakRows(), which is formatLeakRows() over
// ActionEV::leakReportFor() -- the same call the headless tests assert -- so the screen and the
// module cannot disagree about the ranking, the suppression floor or the dollar figure. A second
// sort or a second dollar figure is exactly how a panel starts telling a different story than the
// number that priced the mistake.
//
// World units throughout, and now ONE SOURCE for them: the bands come from the
// pure helper in PresentationLayout.hpp, the same one tests/test_leak_report.cpp
// asserts on at 1280x720 and 1024x640. The hand-placed 0.155 / 0.185 / 0.225
// header stack and the h*0.045 row pitch are gone -- that stack sat INSIDE the
// tab bar (h*0.16 .. h*0.16 + 0.035*h) and on top of itself at every size, and
// a pitch that is a fraction of the window shrinks until rows touch. The helper
// puts the header stack below the tab bar, floors the pitch at the 15 pt line
// box, gives the "+ N smaller leaks not shown" line its own band, and bounds
// every row to the band it draws into.
// ---------------------------------------------------------------------------
void StatsDashboard::drawLeaksTab(sf::RenderWindow& window) const
{
    const sf::Vector2f world = worldDrawSize(window);
    const float w = world.x;
    const float h = world.y;

    // The panel's bands, derived from the world rect the window is drawing with.
    const std::vector<std::string> rows = leakRows();
    const PresentationLayout::LeakPanelLayout L =
        PresentationLayout::leakLayout(w, h, static_cast<int>(rows.size()));

    textdraw::centeredText(window, "LEAK REPORT", 30u, w / 2.0f, L.titleY,
                           sf::Color(255, 150, 90), textdraw::Anchor::Top);

    // The mode line and the honesty label: bands of their own, below the tab bar.
    {
        textdraw::drawText(window, leakModeLabel(), 15, sf::Vector2f(L.rowBandLeft, L.modeLineY),
                           sf::Color(255, 215, 0));

        textdraw::drawText(window, leakHonestyLabel(), 15, sf::Vector2f(L.rowBandLeft, L.honestyY),
                           sf::Color(170, 180, 190));
    }

    // The headline total, summed from the same ranked list.
    const double total = leakTotal();
    {
        std::string headline = "You donated ";
        std::ostringstream os;
        os << "$" << std::fixed << std::setprecision(2) << total;
        headline += os.str();
        textdraw::drawText(window, headline, 22, sf::Vector2f(L.rowBandLeft, L.headlineY),
                           sf::Color(255, 120, 120));
    }

    if (rows.empty())
    {
        // Mirrors drawProgressTab()'s "no data" line: an empty panel must say why it is empty.
        textdraw::drawText(window, "No leaks recorded yet.", 15,
                           sf::Vector2f(L.rowBandLeft, L.startRowY), sf::Color(150, 160, 170));
        return;
    }

    // The band the rows live in and the pitch are the helper's, not the draw site's.
    // The cap is a presentation limit, not a data limit: the ranking is already
    // biggest-first, so the rows that are cut are the smallest leaks -- and the
    // overflow line says so, from its own band below the last row's.
    const std::size_t shown = std::min(rows.size(), static_cast<std::size_t>(L.visibleRows));

    for (std::size_t i = 0; i < shown; ++i)
    {
        // Truncation, not overdraw: a row wider than its band is cut with the
        // visible marker rather than drawn over its neighbour.
        const std::string text = PresentationLayout::truncateLeakRow(rows[i], L.rowBandWidth);
        textdraw::drawText(window, text, 15,
                           sf::Vector2f(L.rowBandLeft,
                                        L.startRowY + L.rowPitch * static_cast<float>(i)),
                           i == 0 ? sf::Color(255, 120, 120) : sf::Color(220, 200, 190));
    }

    if (rows.size() > shown)
    {
        textdraw::drawText(window,
                           std::string("+ ") + std::to_string(rows.size() - shown) +
                               " smaller leaks not shown",
                           13, sf::Vector2f(L.rowBandLeft, L.overflowY),
                           sf::Color(140, 150, 160));
    }
}

// ---------------------------------------------------------------------------
// C1d -- the Overview tab. Draws ONLY what overviewRows() returns: the shown
// rows as label + value, then the deliberate omissions as a short "not shown"
// block, so the panel states what it hides instead of quietly dropping a field.
// The bands and the pitch come from PresentationLayout::overviewLayout -- the
// same helper a headless test asserts on at 1280x800 and 900x560.
// ---------------------------------------------------------------------------
void StatsDashboard::drawOverviewTab(sf::RenderWindow& window) const
{
    const sf::Vector2f world = worldDrawSize(window);
    const float w = world.x;
    const float h = world.y;

    const std::vector<OverviewRow> rows = overviewRows();
    const PresentationLayout::RowPanelLayout L =
        PresentationLayout::overviewLayout(w, h, static_cast<int>(rows.size()));

    textdraw::centeredText(window, "CAREER OVERVIEW", 30u, w / 2.0f, L.titleY,
                           sf::Color(255, 215, 0), textdraw::Anchor::Top);

    // Rule 4: the panel names the history it read, in a band of its own above the
    // rows -- the same rule the Leaks tab's mode line follows.
    {
        textdraw::drawText(window, "Career totals: the saved profile's own record", 15,
                           sf::Vector2f(L.rowBandLeft, L.modeLineY), sf::Color(255, 215, 0));
    }

    if (rows.empty())
    {
        // An empty panel must say why it is empty (the drawLeaksTab rule).
        textdraw::drawText(window, "No career stats recorded yet.", 15,
                           sf::Vector2f(L.rowBandLeft, L.startRowY), sf::Color(150, 160, 170));
        return;
    }

    // The band and the pitch are the helper's, not the draw site's. The cap is a
    // presentation limit, not a data limit: the rows that are cut are named by
    // the overflow line below them.
    const std::size_t shown = std::min(rows.size(), static_cast<std::size_t>(L.visibleRows));

    for (std::size_t i = 0; i < shown; ++i)
    {
        const OverviewRow& r = rows[i];
        // A row is one line: the label, then the value or the reason it is hidden.
        const std::string text = r.shown
                                   ? r.label + ":   " + r.value
                                   : r.label + ":   not shown -- " + r.reason;
        textdraw::drawText(window, PresentationLayout::truncateLeakRow(text, L.rowBandWidth), 15,
                           sf::Vector2f(L.rowBandLeft,
                                        L.startRowY + L.rowPitch * static_cast<float>(i)),
                           r.shown ? sf::Color(220, 200, 190) : sf::Color(150, 160, 170));
    }

    if (rows.size() > shown)
    {
        textdraw::drawText(window,
                           std::string("+ ") + std::to_string(rows.size() - shown) +
                               " rows not shown",
                           13, sf::Vector2f(L.rowBandLeft, L.overflowY),
                           sf::Color(140, 150, 160));
    }
}

// ---------------------------------------------------------------------------
// C1d -- the Hands tab. Draws ONLY what handsRows() returns: the 5 biggest
// winners, the 5 biggest losers, and the two longest streaks, each streak row
// carrying the SUM of the recorded bets in that streak. A group heading is its
// own row, so the layout is asked for the number of lines actually drawn --
// a heading that shares a row with data is a heading that overlaps.
// ---------------------------------------------------------------------------
void StatsDashboard::drawHandsTab(sf::RenderWindow& window) const
{
    const sf::Vector2f world = worldDrawSize(window);
    const float w = world.x;
    const float h = world.y;

    const std::vector<HandRow> rows = handsRows();

    // The lines the panel will draw: one per row, plus one heading per group.
    std::size_t lines = rows.size();
    for (std::size_t i = 0; i < rows.size(); ++i)
        if (i == 0 || rows[i].group != rows[i - 1].group)
            ++lines;

    const PresentationLayout::RowPanelLayout L =
        PresentationLayout::handsLayout(w, h, static_cast<int>(lines));

    textdraw::centeredText(window, "HAND EXTREMES", 30u, w / 2.0f, L.titleY,
                           sf::Color(255, 150, 90), textdraw::Anchor::Top);

    // Rule 4: the panel names the history it read, in a band of its own.
    {
        textdraw::drawText(window, "Career hands: Regular shoes only, human seat", 15,
                           sf::Vector2f(L.rowBandLeft, L.modeLineY), sf::Color(255, 215, 0));
    }

    if (rows.empty())
    {
        textdraw::drawText(window, "No hands recorded yet.", 15,
                           sf::Vector2f(L.rowBandLeft, L.startRowY), sf::Color(150, 160, 170));
        return;
    }

    const std::size_t shown = std::min(lines, static_cast<std::size_t>(L.visibleRows));
    std::size_t line = 0;
    std::string drawnGroup;
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        const bool newGroup = (rows[i].group != drawnGroup);
        if (newGroup)
        {
            ++line;
            if (line > shown)
                break;
            // The heading is the group string itself, which already names the
            // history the row builder read -- one string, one source of truth.
            textdraw::drawText(window,
                               PresentationLayout::truncateLeakRow(rows[i].group, L.rowBandWidth),
                               15,
                               sf::Vector2f(L.rowBandLeft,
                                            L.startRowY + L.rowPitch * static_cast<float>(line - 1)),
                               sf::Color(255, 215, 0));
            drawnGroup = rows[i].group;
        }

        ++line;
        if (line > shown)
            break;
        const bool streak = (rows[i].group.find("STREAK") != std::string::npos);
        const std::string text = rows[i].label + "   " + rows[i].value;
        // The streak rows carry a bet SUM rather than a net, so they are drawn in
        // their own ink: the on-screen check can find that line's ink in its own
        // band and cannot be reading a winner row instead.
        textdraw::drawText(window,
                           PresentationLayout::truncateLeakRow(text, L.rowBandWidth), 15,
                           sf::Vector2f(L.rowBandLeft,
                                        L.startRowY + L.rowPitch * static_cast<float>(line - 1)),
                           streak ? sf::Color(255, 240, 150)
                                  : (rows[i].value[0] == '-'
                                         ? sf::Color(255, 120, 120)
                                         : sf::Color(103, 255, 103)));
    }

    if (lines > shown)
    {
        textdraw::drawText(window,
                           std::string("+ ") + std::to_string(lines - shown) +
                               " rows not shown",
                           13, sf::Vector2f(L.rowBandLeft, L.overflowY),
                           sf::Color(140, 150, 160));
    }
}

// ---------------------------------------------------------------------------
// D8b -- the graph rubric. The operator's five points (a title, both axis
// labels with units, evenly spaced intervals, the plotted data, a legend per
// series) stated as DATA for every graph this class owns. The registry is not
// a second description of the graphs: it reads the SAME accessors the renderer
// reads -- profitsGraphLayout()/profitsLabels() for the Profits pair,
// progressTopAxes()/progressBottomAxes() for the Progress pair, overviewRows()
// and handsRows() for the two row panels -- so a graph that hand-placed a
// title, a label or a tick cannot agree with the recomputation the audit does.
//
// The Simulation Lab and the three gameplay-HUD panes are NOT described here:
// each module names its own furniture (simlab::plotRubricEntry,
// HUD::chartRubric), and the test composes the ten. One module describing
// another's graph is how two surfaces start meaning different things.
// ---------------------------------------------------------------------------
// The Progress tab's two charts' furniture -- the ONE chart::axesLayout call
// each makes. The strings come from progressChartSpec() (the top chart's title
// is the top-career-curve row's title, its x label that row's xRange), so the
// element list, the screen and the audit name one string. The y labels name the
// quantity each chart encodes and its unit -- the spec rows carry the unit
// ("chips", src/StatsDashboard.cpp:373) but not a label sentence, and the
// hand-placed `*-axis-caption` strings that used to carry the axis words are
// what this replaces.
chart::AxisLayout StatsDashboard::progressTopAxes(float worldW, float worldH) const
{
    std::string title, xText;
    for (const ProgressChartSpec& s : progressChartSpec())
        if (s.id == "top-career-curve")
        {
            title = s.title;
            xText = s.xRange;
        }

    const PresentationLayout::ProgressPanelLayout L =
        PresentationLayout::progressPanelLayout(worldW, worldH, true, 4);
    const chart::Frame plot{worldW * 0.12f, worldW * 0.88f, L.plotTop, L.plotBottom};
    const std::vector<double> series = progressCareerSeries();

    // The ONE call (D0a's published surface): title strip, axis labels, inset
    // plot, density ticks, gutter legend. The font is the title band's own
    // 17 pt and the legend rows the band model's 20 world units, so the
    // furniture sits in the bands the tab already reserves.
    return chart::axesLayout(title, "bankroll at shoe end, in chips", xText,
                             chart::range(series), !series.empty(),
                             progressLegendEntries(), plot,
                             sf::Vector2f(worldW, worldH), 17.f, 20.f);
}

chart::AxisLayout StatsDashboard::progressBottomAxes(float worldW, float worldH) const
{
    std::string xText;
    for (const ProgressChartSpec& s : progressChartSpec())
        if (s.id == "bottom-live-curve")
            xText = s.xRange;

    const PresentationLayout::ProgressPanelLayout L =
        PresentationLayout::progressPanelLayout(worldW, worldH, false, 4);
    const chart::Frame plot{worldW * 0.12f, worldW * 0.88f, L.plotTop, L.plotBottom};
    const std::vector<double> series = progressLiveSeries();

    return chart::axesLayout("Net bankroll - this play window", "net bankroll, in chips", xText,
                             chart::range(series), !series.empty(),
                             progressLegendEntries(), plot,
                             sf::Vector2f(worldW, worldH), 17.f, 20.f);
}

// The seam: the title a registered graph declares. "" for an unknown id --
// a graph with no entry has no title to answer, which is the defect rather
// than a pass.
std::string StatsDashboard::graphRubricTitle(const std::string& graphId) const
{
    for (const GraphRubricEntry& e : graphRubricRegistry(1280.f, 720.f))
        if (e.id == graphId)
            return e.title;
    return std::string();
}

std::vector<StatsDashboard::GraphRubricEntry>
StatsDashboard::graphRubricRegistry(float worldW, float worldH) const
{
    std::vector<GraphRubricEntry> out;

    // ---- profits-curve / profits-bars: the ONE layout the Profits tab makes.
    // The entry's series is the legend row that names each of the two datasets
    // the tab draws, its plotted series the visible window the curve and the
    // bars are drawn from, and its frame the layout's own inset plot.
    const StatsDashboard::ProfitsGraphLayout g = profitsGraphLayout(worldW, worldH);
    const ProfitsLabels l = profitsLabels();
    const ProfitsWindow win = profitsVisibleWindow(worldW, worldH, profitsScrollOffset_);

    for (std::size_t d = 0; d < 2u; ++d)
    {
        GraphRubricEntry e;
        e.id = (d == 0u) ? "profits-curve" : "profits-bars";
        e.title = g.axes.title.text;
        e.xLabel = g.axes.labels.x.text;
        e.yLabel = g.axes.labels.y.text;
        e.unit = "chips";
        // The Profits tab draws BOTH datasets in the one plot -- the gold
        // bankroll curve and the per-round bars -- and the ONE axesLayout call
        // keys both. So each entry's series is the pair the graph puts down,
        // not the one row it names: point 5 is "a legend row per series drawn",
        // and a single-row entry over a two-series graph is the defect.
        e.series = l.series;
        e.axes = g.axes;
        e.frame = g.axes.plot;
        if (d == 0u)
            e.plotted = win.curveSamples;
        else
            for (const int net : win.barNets)
                e.plotted.push_back(static_cast<double>(net));
        out.push_back(e);
    }

    // ---- progress-top / progress-bottom: the two new accessors, each ONE
    // chart::axesLayout call. The strings are the layout's own, so the entry
    // and the layout cannot name two things.
    const char* progressIds[] = {"progress-top", "progress-bottom"};
    for (const char* id : progressIds)
    {
        GraphRubricEntry e;
        e.id = id;
        const bool top = (std::string(id) == "progress-top");
        e.axes = top ? progressTopAxes(worldW, worldH)
                     : progressBottomAxes(worldW, worldH);
        e.title = e.axes.title.text;
        e.xLabel = e.axes.labels.x.text;
        e.yLabel = e.axes.labels.y.text;
        e.unit = "chips";
        e.series = progressLegendEntries();
        e.plotted = top ? progressCareerSeries() : progressLiveSeries();
        e.frame = e.axes.plot;
        out.push_back(e);
    }

    // ---- overview-rows / hands-rows: declared NOT graphs, with the reason
    // stated as data. Both are row panels -- text rows from overviewRows() /
    // handsRows(), no plotted series, no frame, no axes -- so the rubric's
    // points 2, 3, 4 and 5 have nothing to answer.
    const struct { const char* id; const char* reason; } excluded[] =
        {{"overview-rows", "row panel: text rows from overviewRows(), no plotted series, no frame, no axes"},
         {"hands-rows", "row panel: text rows from handsRows(), no plotted series, no frame, no axes"}};
    for (const auto& row : excluded)
    {
        GraphRubricEntry e;
        e.id = row.id;
        e.isGraph = false;
        e.exclusionReason = row.reason;
        out.push_back(e);
    }

    return out;
}
