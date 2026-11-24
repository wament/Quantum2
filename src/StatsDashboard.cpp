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
// The Leaks tab's GEOMETRY: one band per string the panel owns, every y a fraction
// of the world rect, a row pitch floored at the font's line box. Pure and window-
// free, so the same helper a headless test asserts on is the one drawLeaksTab()
// reads -- the panel cannot keep a second copy of the maths.
#include "PresentationLayout.hpp"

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

    // Centered title text with its origin at the top edge
    sf::Text centeredTitle(sf::RenderWindow& window, const std::string& label, unsigned int size, float y, const sf::Color& color)
    {
        sf::Text t(FontManager::get(), label, size);
        t.setFillColor(color);
        const auto bounds = t.getLocalBounds();
        t.setOrigin(sf::Vector2f(bounds.size.x / 2.0f, 0.f));
        t.setPosition(sf::Vector2f(worldDrawSize(window).x / 2.0f, y));
        return t;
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
        if (shoe.mode != ShoeMode::Regular)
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
                    const Hand hand = handFromCards(atDecision);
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
static void appendSituationLabel(std::ostringstream& os, const ActionEV::Leak& leak)
{
    if (leak.wasPair)
        os << "pair " << leak.pairValue << "," << leak.pairValue;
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

    window.draw(centeredTitle(window, "STATISTICS DASHBOARD", 34u, h * 0.08f, sf::Color(255, 215, 0)));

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
        sf::Text t(FontManager::get(), tabLabels[i], active ? 24u : 20u);
        t.setFillColor(active ? sf::Color(255, 255, 255) : sf::Color(150, 160, 170));
        const auto bounds = t.getLocalBounds();
        t.setOrigin(sf::Vector2f(bounds.size.x / 2.0f, 0.f));
        t.setPosition(sf::Vector2f(tabWidth * i + tabWidth / 2.0f, tabTop));
        window.draw(t);

        sf::RectangleShape bar(sf::Vector2f(tabWidth - 12.f, 3.f));
        bar.setFillColor(active ? sf::Color(255, 215, 0) : sf::Color(70, 80, 90));
        bar.setPosition(sf::Vector2f(tabWidth * i + 6.f, tabTop + bounds.size.y + 4.f));
        window.draw(bar);
    }

    switch (tab_)
    {
    case StatsDashboard::Tab::Overview:
    {
        const ComputedStats& c = computed_;
        struct Row { std::string label; std::string value; };
        const std::vector<Row> rows = {
            {"Shoes finished", std::to_string(c.shoesFinished)},
            {"Hands played", std::to_string(c.handsFinished)},
            {"Wins / Losses / Pushes", std::to_string(c.wins) + " / " + std::to_string(c.losses) + " / " + std::to_string(c.pushes)},
            {"Win rate", (std::to_string(static_cast<int>(c.winRate * 100.0f)) + "%")},
            {"Blackjacks", std::to_string(c.blackjacks)},
            {"BJ frequency", (std::to_string(static_cast<int>(c.bjFrequency * 100.0f)) + "%")},
            {"Busts", std::to_string(c.busts)},
            {"Bust frequency", (std::to_string(static_cast<int>(c.bustFrequency * 100.0f)) + "%")},
            {"Strategy accuracy", (std::to_string(static_cast<int>(c.strategyAccuracy * 100.0f)) + "%")},
            {"Splits / Doubles", std::to_string(c.splits) + " / " + std::to_string(c.doubles)},
            {"Best hand net", std::to_string(c.greatestHandProfit)},
            {"Worst hand net", std::to_string(c.worstHandLoss)},
            {"Peak bankroll", std::to_string(c.peakBankroll)},
            {"Max drawdown", std::to_string(c.maxDrawdown)}
        };
        float y = h * 0.28f;
        for (const auto& r : rows)
        {
            sf::Text l(FontManager::get(), r.label, 18);
            l.setFillColor(sf::Color(190, 200, 210));
            l.setPosition(sf::Vector2f(cx - w * 0.34f, y));
            window.draw(l);

            sf::Text v(FontManager::get(), r.value, 18);
            v.setFillColor(sf::Color(255, 255, 255));
            v.setPosition(sf::Vector2f(cx + w * 0.10f, y));
            window.draw(v);
            y += 34.f;
        }
        break;
    }
    case StatsDashboard::Tab::Hands:
    {
        const ComputedStats& c = computed_;
        const std::size_t visible = 16u;
        const std::size_t start = c.perRoundProfit.size() > visible ? c.perRoundProfit.size() - visible : 0u;
        sf::Text head(FontManager::get(), "ROUND   RESULT            NET", 16);
        head.setFillColor(sf::Color(255, 215, 0));
        head.setPosition(sf::Vector2f(cx - w * 0.30f, h * 0.24f));
        window.draw(head);

        float y = h * 0.30f;
        for (std::size_t i = start; i < c.perRoundProfit.size() && i < start + 13; ++i)
        {
            int net = c.perRoundProfit[i];
            std::string result = net > 0 ? "WIN" : (net < 0 ? "LOSS" : "PUSH");
            int r0 = 200, r1 = 200, r2 = 200;
            if (net > 0) { r0 = 103; r1 = 255; r2 = 103; }
            else if (net < 0) { r0 = 255; r1 = 120; r2 = 120; }
            sf::Text line(FontManager::get(), std::to_string(i) + "   " + result + "          (" + std::to_string(net) + ")", 16);
            line.setFillColor(sf::Color(r0, r1, r2));
            line.setPosition(sf::Vector2f(cx - w * 0.30f, y));
            window.draw(line);
            y += 26.f;
        }
        if (c.perRoundProfit.size() > visible)
        {
            sf::Text more(FontManager::get(), "showing last " + std::to_string(visible) + " of " + std::to_string(c.perRoundProfit.size()) + " rounds", 13);
            more.setFillColor(sf::Color(140, 150, 160));
            more.setPosition(sf::Vector2f(cx, h * 0.90f));
            window.draw(more);
        }
        break;
    }
    case StatsDashboard::Tab::Profits:
    {
        const ComputedStats& c = computed_;

        // Bankroll curve (polyline) in the upper chart region, scaled to its own min/max
        std::vector<long long> series(c.bankrollSeries);
        if (!series.empty())
        {
            long long lo = series[0], hi = series[0];
            for (long long v : series) { lo = std::min(lo, v); hi = std::max(hi, v); }
            const float plotLeft = w * 0.12f;
            const float plotRight = w * 0.88f;
            const float plotTop = h * 0.26f;
            const float plotBottom = h * 0.55f;
            const float span = (hi - lo) > 0 ? static_cast<float>(hi - lo) : 1.0f;

            sf::VertexArray curve(sf::PrimitiveType::Lines, series.size());
            for (std::size_t i = 0; i < series.size(); ++i)
            {
                const float x = series.size() > 1 ? plotLeft + (static_cast<float>(i) / (series.size() - 1)) * (plotRight - plotLeft) : (plotLeft + plotRight) / 2.0f;
                const float yv = plotBottom - (static_cast<float>(series[i] - lo) / span) * (plotBottom - plotTop);
                curve[i].position = sf::Vector2f(x, yv);
                curve[i].color = sf::Color(255, 215, 0);
            }
            window.draw(curve);

            sf::Text axis(FontManager::get(), "Bankroll progression over rounds", 15);
            axis.setFillColor(sf::Color(170, 180, 190));
            axis.setPosition(sf::Vector2f(cx, plotTop - 14.f));
            window.draw(axis);
        }

        // Per-round profit bars in the lower chart region (green for gains, red for losses).
        if (!c.perRoundProfit.empty())
        {
            float maxAbs = 1.0f;
            for (int v : c.perRoundProfit)
                maxAbs = std::max(maxAbs, static_cast<float>(std::abs(v)));
            const float midLine = h * 0.85f;
            const float plotTop = h * 0.62f;
            const float barW = (w * 0.76f) / std::max<std::size_t>(1, c.perRoundProfit.size());
            for (std::size_t i = 0; i < c.perRoundProfit.size(); ++i)
            {
                float barH = static_cast<float>(c.perRoundProfit[i]) / maxAbs * (midLine - plotTop);
                sf::RectangleShape bar(sf::Vector2f(std::max(1.f, barW - 1.f), std::abs(barH)));
                bar.setFillColor(c.perRoundProfit[i] >= 0 ? sf::Color(103, 255, 103) : sf::Color(255, 120, 120));
                float top = c.perRoundProfit[i] >= 0 ? midLine - barH : midLine;
                bar.setPosition(sf::Vector2f(w * 0.12f + i * barW, top));
                window.draw(bar);
            }

            sf::Text axis(FontManager::get(), "Per-round net profit", 15);
            axis.setFillColor(sf::Color(170, 180, 190));
            axis.setPosition(sf::Vector2f(cx, plotTop - 14.f));
            window.draw(axis);
        }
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
    const char* hintText = (tab_ == Tab::Progress)
                               ? progressHintText()
                               : "Left/Right: tab   Esc: back";
    sf::Text hint(FontManager::get(), hintText, 14);
    hint.setFillColor(sf::Color(140, 150, 160));
    {
        const auto bounds = hint.getLocalBounds();
        hint.setOrigin(sf::Vector2f(bounds.size.x / 2.0f, 0.f));
    }
    hint.setPosition(sf::Vector2f(cx, h - 24.f));
    window.draw(hint);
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
    auto drawLine = [this, &window](const std::string& text, unsigned int size, float x, float y,
                                    const sf::Color& color) {
        if (text.empty())
            return;
        sf::Text t(FontManager::get(), text, size);
        t.setFillColor(color);
        t.setPosition(sf::Vector2f(x, y));
        window.draw(t);
    };

    // The band model reserves room for the lines the tab can draw at ANY selection --
    // the curve legend + the strokes legend on the top, the live legend + the empty-state
    // line on the bottom. Both panels ask for the same count so the two stacks agree.
    const int legendLines = 2;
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
        drawLine(s->title, 17, top.textLeft, top.titleY, sf::Color(255, 215, 0));

    if (career.empty())
    {
        // "Nothing here" only counts as honest if it says where here is: the history it
        // looked for and the range it looked over, both in the element's own string.
        if (const ProgressChartSpec* s = findSpec("top-empty-line"))
            drawLine(s->title, 16, w * 0.20f, (topFrame.top + topFrame.bottom) * 0.5f,
                     sf::Color(150, 160, 170));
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
        if (findSpec("top-drawdown-shading") != nullptr)
        {
            const std::vector<sf::Vertex> bands =
                chart::drawdownBands(career, topFrame, sf::Color(120, 40, 40, 120));
            if (!bands.empty())
                window.draw(bands.data(), bands.size(), sf::PrimitiveType::Triangles);
        }

        const std::vector<sf::Vertex> curve = chart::polyline(career, topFrame, sf::Color(255, 215, 0));
        if (curve.size() >= 2)
            window.draw(curve.data(), curve.size(), sf::PrimitiveType::Lines);
        else
            window.draw(curve.data(), 1, sf::PrimitiveType::Points);

        const std::vector<sf::Vertex> hi = chart::polyline(maxima, topFrame, sf::Color(255, 215, 0));
        const std::vector<sf::Vertex> lo = chart::polyline(minima, topFrame, sf::Color(255, 150, 90, 150));
        if (hi.size() >= 2)
            window.draw(hi.data(), hi.size(), sf::PrimitiveType::Lines);
        else if (hi.size() == 1)
            window.draw(hi.data(), 1, sf::PrimitiveType::Points);
        if (lo.size() >= 2)
            window.draw(lo.data(), lo.size(), sf::PrimitiveType::Lines);

        // The x axis and the y range the curve is scaled to, in the words the controls use.
        if (const ProgressChartSpec* s = findSpec("top-axis-caption"))
            drawLine(s->title, 13, top.textLeft, top.captionY, sf::Color(150, 160, 170));

        // The legend names the ink that sits over the curve: the shading, and the strokes
        // as a downsampling device that says whether it is one series or two.
        if (const ProgressChartSpec* s = findSpec("top-career-curve"))
            drawLine(s->legend, 14, top.textLeft, top.legendY, sf::Color(170, 180, 190));
        if (const ProgressChartSpec* s = findSpec("top-maxmin-strokes"))
            drawLine(s->legend, 14, top.textLeft, top.legendY + PresentationLayout::kProgressLegendHeight,
                     sf::Color(170, 180, 190));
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
            drawLine(s->title, 17, bottom.textLeft, bottom.titleY, sf::Color(180, 220, 255));
    }

    if (live.empty())
    {
        // The empty line names the window it looked over, so the two states of the S
        // control never print the same sentence.
        if (const ProgressChartSpec* s = findSpec("bottom-empty-line"))
            drawLine(s->title, 16, w * 0.20f, (bottomFrame.top + bottomFrame.bottom) * 0.5f,
                     sf::Color(150, 160, 170));
    }
    else
    {
        const std::vector<sf::Vertex> curve = chart::polyline(live, bottomFrame, sf::Color(120, 220, 255));
        if (curve.size() >= 2)
            window.draw(curve.data(), curve.size(), sf::PrimitiveType::Lines);
        else
            window.draw(curve.data(), 1, sf::PrimitiveType::Points);   // a one-point curve renders as a dot

        // The x axis and the y range, in the words the controls use -- the only thing
        // that separates a shoes-axis chart from a rounds-axis chart.
        if (const ProgressChartSpec* s = findSpec("bottom-axis-caption"))
            drawLine(s->title, 13, bottom.textLeft, bottom.captionY, sf::Color(150, 160, 170));

        // The legend names the live curve and the window it is drawn over.
        if (const ProgressChartSpec* s = findSpec("bottom-live-curve"))
            drawLine(s->legend, 14, bottom.textLeft, bottom.legendY, sf::Color(170, 180, 190));
        if (const ProgressChartSpec* s = findSpec("bottom-empty-line"))
            drawLine(s->legend, 14, bottom.textLeft,
                     bottom.legendY + PresentationLayout::kProgressLegendHeight,
                     sf::Color(170, 180, 190));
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

    window.draw(centeredTitle(window, "LEAK REPORT", 30u, L.titleY, sf::Color(255, 150, 90)));

    // The mode line and the honesty label: bands of their own, below the tab bar.
    {
        sf::Text mode(FontManager::get(), leakModeLabel(), 15);
        mode.setFillColor(sf::Color(255, 215, 0));
        mode.setPosition(sf::Vector2f(L.rowBandLeft, L.modeLineY));
        window.draw(mode);

        sf::Text honest(FontManager::get(), leakHonestyLabel(), 15);
        honest.setFillColor(sf::Color(170, 180, 190));
        honest.setPosition(sf::Vector2f(L.rowBandLeft, L.honestyY));
        window.draw(honest);
    }

    // The headline total, summed from the same ranked list.
    const double total = leakTotal();
    {
        std::string headline = "You donated ";
        std::ostringstream os;
        os << "$" << std::fixed << std::setprecision(2) << total;
        headline += os.str();
        sf::Text sumText(FontManager::get(), headline, 22);
        sumText.setFillColor(sf::Color(255, 120, 120));
        sumText.setPosition(sf::Vector2f(L.rowBandLeft, L.headlineY));
        window.draw(sumText);
    }

    if (rows.empty())
    {
        // Mirrors drawProgressTab()'s "no data" line: an empty panel must say why it is empty.
        sf::Text empty(FontManager::get(), "No leaks recorded yet.", 15);
        empty.setFillColor(sf::Color(150, 160, 170));
        empty.setPosition(sf::Vector2f(L.rowBandLeft, L.startRowY));
        window.draw(empty);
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
        sf::Text row(FontManager::get(), text, 15);
        row.setFillColor(i == 0 ? sf::Color(255, 120, 120) : sf::Color(220, 200, 190));
        row.setPosition(sf::Vector2f(L.rowBandLeft, L.startRowY + L.rowPitch * static_cast<float>(i)));
        window.draw(row);
    }

    if (rows.size() > shown)
    {
        sf::Text more(FontManager::get(),
                      std::string("+ ") + std::to_string(rows.size() - shown) +
                          " smaller leaks not shown", 13);
        more.setFillColor(sf::Color(140, 150, 160));
        more.setPosition(sf::Vector2f(L.rowBandLeft, L.overflowY));
        window.draw(more);
    }
}
