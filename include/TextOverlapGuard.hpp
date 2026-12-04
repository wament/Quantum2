// D8a -- the text-on-text guard. It walks every section `layoutdump::dump()` emits, builds each
// row's box from the SAME tables the renderer draws from (never a copied coordinate table), and
// asserts that no two TEXT rows inside one co-drawn group intersect.
//
// WHY THIS EXISTS. The A5 seams (`tests/test_presentation_layout.cpp:438-475`) assert hand-picked
// BAND half-heights (12, 15, 22) rather than the drawn text's own box, so a 24 pt menu row whose
// measured line box is 32.688 units survived a 24-unit band at 1024x640. The guard's box height is
// the measured line box -- ascent + descent from the font metrics, per drawn size -- supplied by the
// caller as `lineBox(pt)`; it is never a constant and never `getLocalBounds()` (whose bounds hug the
// actual glyphs, so "Long Win" has a descender and "Count" does not: `tests/test_hud_layout.cpp:92-93`).
//
// PROGRAMMATIC ONLY (operator D8a-3): no window, no render target, no screenshot, no pixel scan.
// The fast path is `layoutdump::dump()` plus font metrics, in-process, one source of truth.

#pragma once

#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <SFML/Graphics/Rect.hpp>

// Include order matters (the repo convention): Game.hpp owns AppMode/MenuOption and includes
// GameRenderer.hpp from inside its own guard, so GameRenderer.hpp must not be the first of the pair.
// LayoutDump.hpp is the ONE header that already pulls in every table the guard reads -- Game.hpp,
// GameRenderer.hpp, GameRules.hpp, Achievement.hpp, PresentationLayout.hpp, ReplayLayout.hpp,
// StatsDashboard.hpp, SimLabSurface.hpp, ValueControl.hpp, StrategyTrainer.hpp -- so the guard's TU
// can include almost nothing else, and it must not grow a second set of tables.
#include "LayoutDump.hpp"

namespace textoverlap
{

// ---------------------------------------------------------------------------
// The registry. The POSTCHECK target: this name appears here only as real code -- the definition
// below and the test's call sites -- never inside a comment.
inline std::vector<std::string> overlapGuardSections()
{
    // 13 sections: every section the dump emits EXCEPT tournament, which the exclusion door
    // below carries with a reason. Registering everything would make the registry case
    // satisfiable without the door, so the door is what makes it mean something.
    return {"ach",        "counting",      "dailyhistory", "dailysummary", "main",
            "pause",      "profits",       "progress",     "replay",       "rules",
            "simlab",     "statspanels",   "valuecontrol"};
}

// ---------------------------------------------------------------------------
// The exclusion door. A section the guard does NOT measure is not silently absent: it is
// named here with the reason, and the registry case asserts emitted is a subset of
// registered UNION excluded, that the two never intersect, and that every exclusion
// carries a non-empty reason. This map is the to-do list the next round works from.
inline const std::map<std::string, std::string>& overlapGuardExclusions()
{
    static const std::map<std::string, std::string> excluded = {
        {"tournament",
         "the banner/stage/nextstage/noautoplay fractions are pinned by "
         "tests/test_tournament_mode.cpp:1004 (nextstage == view.second * 0.0822f) and "
         ":1311 (noautoplay == view.second * 0.1044f), and the drawn sizes are unscaled "
         "(src/GameRenderer.cpp:1197, sizes {22,16,14,14}), so no table-only fix exists -- "
         "FOLLOW-UP: the real fix is a measured stack at the draw site"},
    };
    return excluded;
}

// ---------------------------------------------------------------------------
// One row as the guard sees it: its dump key, the box it owns in WORLD units, whether that box
// carries text at all, and which co-drawn group it belongs to.
// D8c: a row is TEXT (a drawn string), a CARD (a sprite text must not land on), or a FRAME (a
// filled panel -- the count box, a switch tile, a prompt tile -- whose own rows live inside it).
// The guard compared TEXT against TEXT only, which is exactly why the Counting screen was blind:
// the dealer card sat on four panel lines and the count box sat on the seat cards, and BOTH are
// text-over-card. Cards and frames are first-class now, so a label drawn on a card is a
// COLLISION the case prints.
enum class GuardKind
{
    Text,
    Card,
    Frame
};

struct GuardRow
{
    std::string key;
    sf::Rect<float> box{};
    bool isText = true;
    int group = 0;
    // A row with isText == false and kind == Text is decorative (a tick, a swatch) and
    // participates in NOTHING -- the original behaviour, kept so no existing registration turns
    // into a false positive.
    GuardKind kind = GuardKind::Text;
    // A text row drawn INSIDE a frame names that frame, so the frame's own rows are not a
    // collision of the frame. Any other text row must stay clear of it.
    std::string owner;
};

struct GuardSection
{
    std::string name;
    std::vector<GuardRow> rows;
};

// Why a key is NOT text, printed so the audit names the class rather than hiding it: tick /
// swatch / rect-edge / counter / alias / x-separated-tile. Keyed by "section:key".
// The index-suffixed families (ytickN, xtickN, legend_swatchN) are keyed by their PREFIX in
// nonTextFamilies(): the graph's tick count is data-driven (include/LayoutDump.hpp:263-269
// emits one line per g.axes.yTicks / xTicks entry), so a fixed per-index list would miss
// every index the fixture does not produce at this world size.
inline const std::map<std::string, std::string>& nonTextReasons()
{
    static const std::map<std::string, std::string> reasons = {
        {"progress:plot_top", "rect-edge -- the plot frame, not text (include/LayoutDump.hpp:287)"},
        {"progress:plot_bottom", "rect-edge -- the plot frame, not text (include/LayoutDump.hpp:288)"},
        {"progress:plot_bottom_panel_top", "rect-edge -- the plot frame, not text (include/LayoutDump.hpp:289)"},
        {"progress:plot_bottom_panel_bottom", "rect-edge -- the plot frame, not text (include/LayoutDump.hpp:290)"},
        {"progress:top-drawdown-shading", "alias -- named ON the curve's legend line by design (include/LayoutDump.hpp:307)"},
        {"replay:panel_left", "rect-edge -- the panel's own edge, not text (include/LayoutDump.hpp:386)"},
        {"replay:panel_right", "rect-edge -- the panel's own edge, not text (include/LayoutDump.hpp:387)"},
        {"replay:panel_top", "rect-edge -- the panel's own edge, not text (include/LayoutDump.hpp:388)"},
        {"replay:panel_bottom", "rect-edge -- the panel's own edge, not text (include/LayoutDump.hpp:389)"},
        {"replay:scrolled_past", "counter -- a line count, not text (include/LayoutDump.hpp:395)"},
        {"replay:overflow_units", "counter -- an overflow amount, not text (include/LayoutDump.hpp:396)"},
        {"counting:prompt_box_0", "x-separated-tile -- five tiles side by side (include/StrategyTrainer.hpp:357)"},
        {"counting:prompt_box_1", "x-separated-tile -- five tiles side by side (include/StrategyTrainer.hpp:357)"},
        {"counting:prompt_box_2", "x-separated-tile -- five tiles side by side (include/StrategyTrainer.hpp:357)"},
        {"counting:prompt_box_3", "x-separated-tile -- five tiles side by side (include/StrategyTrainer.hpp:357)"},
        {"counting:prompt_box_4", "x-separated-tile -- five tiles side by side (include/StrategyTrainer.hpp:357)"},
    };
    return reasons;
}

// The index-suffixed families. The graph's tick count is DATA, not a constant:
// include/LayoutDump.hpp:263-269 emits one profits line per g.axes.yTicks / xTicks entry and
// one legend_swatch per legend row, so the indices that exist depend on the fixture and the
// world size. A per-index list would silently miss an index -- the class is named ONCE, here,
// and matches every index of the family. Keyed by "section:prefix"; the remainder after the
// prefix must be digits only, so this never swallows a differently-named key.
inline const std::map<std::string, std::string>& nonTextFamilies()
{
    static const std::map<std::string, std::string> families = {
        {"profits:ytick", "tick -- an axis mark, not text (include/ChartPrimitives.hpp:190, Tick{value,pos})"},
        {"profits:xtick", "tick -- an axis mark, not text (include/ChartPrimitives.hpp:190, Tick{value,pos})"},
        {"profits:legend_swatch", "swatch -- a gutter rectangle at LegendRow::swatch, the text at LegendRow::text (include/ChartPrimitives.hpp:245-249)"},
    };
    return families;
}

// True when a key is named by the exact map or by one of the digit-suffixed families.
inline bool isNonText(const std::string& section, const std::string& key)
{
    if (nonTextReasons().count(section + ":" + key) != 0u)
        return true;
    for (const auto& entry : nonTextFamilies())
    {
        // entry.first is "section:prefix" -- require the section part to match exactly, so
        // a family can never reach into another section's keys.
        const std::string head = section + ":";
        if (entry.first.compare(0, head.size(), head) != 0)
            continue;
        const std::string prefix = entry.first.substr(head.size());
        if (prefix.empty() || key.compare(0, prefix.size(), prefix) != 0)
            continue;
        const std::string rest = key.substr(prefix.size());
        if (rest.empty())
            continue;
        bool allDigits = true;
        for (const char ch : rest)
            if (ch < '0' || ch > '9')
                allDigits = false;
        if (allDigits)
            return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// The follow-up door. A TEXT collision whose fix lives in a screen-drawing file this
// round may not touch is not silently skipped: it is named here with the reason and the
// file the fix needs, and the collision case prints it and refuses to call it resolved.
// Keyed by "section:key". This map is the to-do list the next round works from.
inline const std::map<std::string, std::string>& overlapGuardFollowUps()
{
    static const std::map<std::string, std::string> followUps = {
        // simlab:setup_hands / setup_policy / setup_bankroll were FIX-NOW, not follow-ups:
        // the Setup rows are now drawn at 20 pt SCALED by worldH/900 (src/GameRenderer.cpp:2240)
        // against a 34-unit SCALED pitch (src/SimLabSurface.cpp:setupRowYAt), so the drawn box
        // clears the pitch at every world size. The collision case proves it (they are no longer
        // named here, so an unnamed collision would be UNRESOLVED).
        // simlab:history_header / history_aggregate and rules:Double After Split /
        // rules:widest_value were FIX-NOW, not follow-ups, and landed in D8c:
        //  - the History header is drawn SCALED now (src/GameRenderer.cpp:2314), matching the
        //    rows below it, and the guard measures the scaled size (include/TextOverlapGuard.hpp);
        //  - the rules' two column widths are the measured noto advances plus a margin
        //    (include/PresentationLayout.hpp:398-416), not the stale hand measurements.
        // They are no longer named here, so an unnamed collision would be UNRESOLVED.
    };
    return followUps;
}

inline bool isFollowUp(const std::string& section, const std::string& key)
{
    return overlapGuardFollowUps().count(section + ":" + key) != 0u;
}

// ---------------------------------------------------------------------------
// The builders. Every y comes from the table the renderer draws from -- mainMenuRowYAt(),
// pauseMenuItems(), dailyHistoryRowYAt(), gameRulesLayout(), achievementListLayout(),
// simlab::slotYAt()/setupRowYAt(), tournamentSlotYAt(), valuecontrol::slotYAt(),
// StatsDashboard::profitsGraphLayout(), PresentationLayout::progressPanelLayout(),
// StrategyTrainer::countingLineYAt()/countingBoxYAt()/promptBoxes(),
// ReplayLayout::analysisStack(). No copied coordinates.

// The x convention: the shared draw helpers centre text on the world's centre line with
// setOrigin(size.x/2, size.y/2) (src/GameRenderer.cpp:722, src/StrategyTrainer.cpp:27), so a
// centred row's box is [cx - w/2, cx + w/2] and its vertical box is [y - h/2, y + h/2]. A
// left-aligned row (the rules / achievements lists, src/GameRenderer.cpp:1983 / :285) starts at
// the layout's own leftX and hangs below its y.
inline float centredWidth(const std::string& text, float pt)
{
    // The tree's own advance convention (include/ChartPrimitives.hpp:169, include/PresentationLayout.hpp:756):
    // 0.55 em per glyph. A width estimate, used only for the width-budget case -- the collision
    // case is vertical, and every row in a co-drawn group shares the same x band, so an
    // over-estimate cannot invent a collision the screen does not have.
    return static_cast<float>(text.size()) * 0.55f * pt;
}

inline sf::Rect<float> centredBox(float cx, float cy, float w, float h)
{
    return sf::Rect<float>{sf::Vector2f(cx - w / 2.f, cy - h / 2.f), sf::Vector2f{w, h}};
}

inline sf::Rect<float> leftBox(float left, float top, float w, float h)
{
    return sf::Rect<float>{sf::Vector2f(left, top), sf::Vector2f{w, h}};
}

// ---------------------------------------------------------------------------
// Build every registered section's rows at one world size. `lineBox(pt)` is the measured
// line box at drawn size pt (ascent + descent from the real font). The replay panel's boxes
// come from ReplayLayout's own pinned measured table (include/ReplayLayout.hpp:409-427,
// roboto 1.171875 x pt), which tests/test_replay_layout.cpp:279 pins to the live font --
// the panel is already measured by D7c, and the guard must not re-measure it with the
// renderer's font.
inline std::vector<GuardSection> guardSections(float worldW, float worldH,
                                               const std::function<float(unsigned)>& lineBox)
{
    std::vector<GuardSection> out;
    const float cx = worldW / 2.f;

    // ---- main: the 12 menu rows, drawn at 24 pt unscaled (src/GameRenderer.cpp:1370) ----
    {
        GuardSection s{"main", {}};
        const std::vector<MainMenuItem>& items = mainMenuItems();
        for (std::size_t i = 0; i < items.size(); ++i)
        {
            const std::string label = layoutdump::menuOptionName(items[i].option);
            const float y = mainMenuRowYAt(static_cast<int>(i), worldH);
            s.rows.push_back({label, centredBox(cx, y, centredWidth(label, 24u), lineBox(24u)), true, 0});
        }
        out.push_back(s);
    }

    // ---- pause: the pause rows, drawn at 24 pt (drawMenuItem, src/GameRenderer.cpp:1370) ----
    {
        GuardSection s{"pause", {}};
        for (std::size_t i = 0; i < pauseMenuItems().size(); ++i)
        {
            const std::string key = layoutdump::pauseOptionName(pauseMenuItems()[i].option);
            const float y = pauseMenuItems()[i].yFrac * worldH;
            s.rows.push_back({key, centredBox(cx, y, centredWidth(key, 24u), lineBox(24u)), true, 0});
        }
        out.push_back(s);
    }

    // ---- dailysummary ----
    {
        GuardSection s{"dailysummary", {}};
        for (std::size_t i = 0; i < dailySummaryRows().size(); ++i)
        {
            const std::string key = layoutdump::dailySummaryOptionName(dailySummaryRows()[i].option);
            const float y = dailySummaryRowYAt(static_cast<int>(i), worldH);
            s.rows.push_back({key, centredBox(cx, y, centredWidth(key, 24u), lineBox(24u)), true, 0});
        }
        out.push_back(s);
    }

    // ---- dailyhistory: the window's slots; the content is the pure row model's label ----
    {
        GuardSection s{"dailyhistory", {}};
        for (int i = 0; i < kDailyHistoryVisibleRows; ++i)
        {
            const std::string key = "slot" + std::to_string(i);
            const float y = dailyHistoryRowYAt(i, worldH);
            // A slot's widest possible content: a run row's label (include/DailyHistoryRows.hpp:45-56).
            s.rows.push_back({key, centredBox(cx, y, centredWidth("2026-11-13   Net -100   continued", 24u),
                              lineBox(24u)), true, 0});
        }
        out.push_back(s);
    }

    // ---- rules: the label column, drawn at 24 pt from the layout's own left edge ----
    {
        GuardSection s{"rules", {}};
        const PresentationLayout::ListLayout L =
            PresentationLayout::gameRulesLayout(worldW, worldH, static_cast<int>(gameRuleRows().size()));
        for (std::size_t i = 0; i < gameRuleRows().size(); ++i)
        {
            const std::string label = gameRuleRows()[i].label;
            const float y = L.startRowY + static_cast<float>(i) * L.rowHeight;
            s.rows.push_back({label, leftBox(L.leftX, y, centredWidth(label, 24u), lineBox(24u)), true, 0});
        }
        s.rows.push_back({"title", leftBox(cx - 130.f, L.titleY, 260.f, lineBox(36u)), true, 0});
        s.rows.push_back({"footer", leftBox(cx - 200.f, L.footerY, 400.f, lineBox(14u)), true, 0});
        out.push_back(s);
    }

    // ---- ach: the achievements list; each row draws a name line AND a description line ----
    {
        GuardSection s{"ach", {}};
        const AchievementManager manager;
        const int count = static_cast<int>(manager.all().size());
        const PresentationLayout::ListLayout A =
            PresentationLayout::achievementListLayout(worldW, worldH, count);
        const int drawn = std::min(count, A.visibleRows);
        for (int i = 0; i < drawn; ++i)
        {
            const float y = A.startRowY + static_cast<float>(i) * A.rowHeight;
            // The row's own box: the name line at y (src/GameRenderer.cpp:258, nameFont = rowH*0.33)
            // plus the description line at y + rowH*0.43 (src/GameRenderer.cpp:285). The guard
            // models the WHOLE row, so the row-to-row pitch is what it measures.
            const float namePt = std::max(12.f, A.rowHeight * 0.33f);
            const float descPt = std::max(10.f, A.rowHeight * 0.23f);
            const float rowBottom = y + A.rowHeight * 0.43f + lineBox(static_cast<unsigned>(descPt));
            s.rows.push_back({"row" + std::to_string(i),
                              leftBox(A.leftX, y, 600.f, rowBottom - y), true, 0});
            (namePt);   // the name line's size is cited in the audit; the row's box is the pair
        }
        s.rows.push_back({"title", leftBox(cx - 130.f, A.titleY, 260.f, lineBox(36u)), true, 0});
        s.rows.push_back({"footer", leftBox(cx - 200.f, A.footerY, 400.f, lineBox(14u)), true, 0});
        out.push_back(s);
    }

    // ---- simlab: three mutually exclusive screens, so three co-drawn groups ----
    {
        GuardSection s{"simlab", {}};
        for (const simlab::Slot& slot : simlab::rowGeometry())
        {
            const std::string key = slot.key;
            const float y = simlab::slotYAt(key, worldH);
            const float x = simlab::slotXAt(key, worldW);
            // The history_* rows belong to the History screen; everything else to Running/Results.
            const bool history = key.rfind("history", 0) == 0;
            const int group = history ? 1 : 0;
            // The drawn sizes: 30 pt header, 22 pt history header / seed, 14 pt result rows
            // The drawn sizes, read at the draw site: the header is a 30 pt literal
            // (src/GameRenderer.cpp:2219), the history header and the seed line are 22 pt
            // literals (:2305, :2353), and the result rows are kResultRowFontPt SCALED by
            // worldH/900 (:2313/:2323/:2359 -- `const auto pt = static_cast<unsigned>(
            // simlab::kResultRowFontPt * scale)`). The guard measures what the screen draws,
            // so the result rows' size follows the world height and the two literals do not.
            const float labScale = worldH / PresentationLayout::kDesignWorldHeight;
            unsigned pt = static_cast<unsigned>(simlab::kResultRowFontPt * labScale);
            if (key == "header")
                pt = 30u;
            // D8c: history_header is now drawn SCALED (src/GameRenderer.cpp:2309), so the guard
            // measures the scaled size -- the pair is no longer a follow-up.
            else if (key == "seed")
                pt = 22u;
            else if (key == "history_header")
                pt = static_cast<unsigned>(22u * labScale);
            const float w = PresentationLayout::simLabRowTextWidth(std::string(40u, 'x'), worldH);
            s.rows.push_back({key, centredBox(x, y, w, lineBox(pt)), true, group});
        }
        for (const simlab::SetupRow& row : simlab::setupRows())
        {
            const std::string key = "setup_" + row.key;
            const float y = simlab::setupRowYAt(row.key, worldH);
            // D8a FIX-NOW: the Setup rows are now drawn at 20 pt SCALED by worldH/900
            // (src/GameRenderer.cpp:2240) against a 34-unit SCALED pitch
            // (src/SimLabSurface.cpp:setupRowYAt), so the guard measures the SCALED size,
            // not the old 20 pt literal. The Setup screen is a different screen
            // (include/SimLabSurface.hpp Phase; src/GameRenderer.cpp:2219 / :2268 / :2298 / :2331).
            const unsigned setupPt =
                static_cast<unsigned>(20u * worldH / PresentationLayout::kDesignWorldHeight);
            s.rows.push_back({key, centredBox(cx, y, centredWidth(row.label + "   50000", setupPt),
                              lineBox(setupPt)), true, 2});
        }
        // D8a: the Lab's run-history switch is drawn ON the Setup screen (the draw site is
        // inside `if (phase == Setup)`, src/GameRenderer.cpp:2259-2268), so it is co-drawn
        // with the setup rows and belongs in their group -- the valuecontrol section models
        // it in ITS group, where it can never be compared against the setup band. It sat at
        // 0.33*worldH, inside the band, and drew on top of "Bet policy (Flat / Kelly /
        // RekoRamp)"; the Spec's rect now centres one pitch below the last setup row.
        for (const valuecontrol::Spec& spec : valuecontrol::authoredControls())
        {
            if (spec.name != "keep_run_history")
                continue;
            const float switchPt = spec.fontPx * worldH / PresentationLayout::kDesignWorldHeight;
            const std::string text = spec.label + "   " + spec.onText;   // the wider of On / Off
            s.rows.push_back({"keep_run_history",
                              centredBox(cx, valuecontrol::slotYAt(spec.name, worldH),
                                         centredWidth(text, switchPt), lineBox(switchPt)),
                              true, 2});
        }
        out.push_back(s);
    }

    // ---- tournament: in-play banner vs the complete leaderboard (src/GameRenderer.cpp:1173) ----

    {
        GuardSection s{"tournament", {}};
        const char* inPlay[] = {"banner", "stage", "nextstage", "noautoplay"};
        const unsigned inPlayPt[] = {22u, 16u, 14u, 14u};   // src/GameRenderer.cpp:1197
        for (std::size_t i = 0; i < 4u; ++i)
        {
            const std::string key = inPlay[i];
            const float y = layoutdump::tournamentSlotYAt(key, worldH);
            s.rows.push_back({key, centredBox(cx, y, centredWidth(std::string(40u, 'x'), inPlayPt[i]),
                              lineBox(inPlayPt[i])), true, 0});
        }
        s.rows.push_back({"leaderboard", centredBox(cx, layoutdump::tournamentSlotYAt("leaderboard", worldH),
                          centredWidth(std::string(40u, 'x'), 22u), lineBox(22u)), true, 1});
        out.push_back(s);
    }

    // ---- valuecontrol: the shared on-screen controls ----
    {
        GuardSection s{"valuecontrol", {}};
        for (const valuecontrol::Spec& spec : valuecontrol::authoredControls())
        {
            const float y = valuecontrol::slotYAt(spec.name, worldH);
            const float h = std::max(lineBox(static_cast<unsigned>(spec.fontPx)),
                                     valuecontrol::kValueControlMinHeightWorld);
            // The rows share ONE slot y (every Spec's rect is 0.70..0.90 of the world), so
            // a shared group would call them colliding. They are not: a Spec's `scope`
            // (include/ValueControl.hpp:44-50, the visibility rule at src/ValueControl.cpp:87-90)
            // is exactly the screen it is drawn on -- drill_decks on the drill HUD
            // (src/StrategyTrainer.cpp:91), tournament_tempo inside a live tournament
            // (src/GameRenderer.cpp:1208, which early-returns outside one), keep_run_history
            // on the Lab's Setup screen (src/GameRenderer.cpp:2253), drill_npc_prompt on the
            // drill's own HUD (src/StrategyTrainer.cpp:640). Those screens are mutually
            // exclusive, so the scope IS the co-drawing rule and it drives the group -- the
            // same mechanism simlab uses for its three screens. The dump's default context
            // (include/LayoutDump.hpp:213, valuecontrol::Context{}) emits only the Always
            // row, which is why the audit sees one valuecontrol line.
            s.rows.push_back({spec.name, centredBox(cx, y, centredWidth(spec.label, static_cast<unsigned>(spec.fontPx)), h),
                              true, static_cast<int>(spec.scope)});
        }
        out.push_back(s);
    }

    // ---- profits: the graph's own layout; ticks and swatches are not text ----
    {
        GuardSection s{"profits", {}};
        StatsDashboard dashboard;
        std::vector<RoundRecord> fixture;
        for (int i = 0; i < 600; ++i)
        {
            RoundRecord round;
            HandOutcome hand;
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
        // chart::Frame is {left, right, top, bottom} (include/ChartPrimitives.hpp:30-36) -- the
        // box's width is right - left, never a size field. The title and the two axis labels are
        // laid out at the axesLayout call's 24 pt (src/StatsDashboard.cpp:1753-1754); the legend
        // NAMES and the tick labels are DRAWN at 13 pt (src/StatsDashboard.cpp:1876, :1843/:1856),
        // so the guard measures the drawn size, not the layout's reservation.
        s.rows.push_back({"title", leftBox(g.axes.title.box.left, g.axes.title.box.top,
                                            g.axes.title.box.right - g.axes.title.box.left, lineBox(24u)), true, 0});
        s.rows.push_back({"ylabel", leftBox(g.axes.labels.y.box.left, g.axes.labels.y.box.top,
                                             g.axes.labels.y.box.right - g.axes.labels.y.box.left, lineBox(24u)), true, 0});
        s.rows.push_back({"xlabel", leftBox(g.axes.labels.x.box.left, g.axes.labels.x.box.top,
                                             g.axes.labels.x.box.right - g.axes.labels.x.box.left, lineBox(24u)), true, 0});
        for (std::size_t i = 0; i < g.axes.legend.size(); ++i)
        {
            const std::string key = "legend_row" + std::to_string(i);
            s.rows.push_back({key, leftBox(g.axes.legend[i].text.left, g.axes.legend[i].text.top,
                                            g.axes.legend[i].text.right - g.axes.legend[i].text.left, lineBox(13u)), true, 0});
            const std::string swatch = "legend_swatch" + std::to_string(i);
            s.rows.push_back({swatch, leftBox(g.axes.legend[i].swatch.left, g.axes.legend[i].swatch.top,
                                               g.axes.legend[i].swatch.right - g.axes.legend[i].swatch.left,
                                               g.axes.legend[i].swatch.bottom - g.axes.legend[i].swatch.top),
                               // GuardRow's third field is isText, so the flag is the NEGATION
                               // of the non-text door: a tick / swatch / edge / counter is not a
                               // text row and must never be measured as one.
                               !isNonText(s.name, swatch), 0});
        }
        for (std::size_t i = 0; i < g.axes.yTicks.size(); ++i)
        {
            const std::string key = "ytick" + std::to_string(i);
            s.rows.push_back({key, leftBox(0.f, g.axes.yTicks[i].pos, 1.f, 1.f), !isNonText(s.name, key), 0});
        }
        for (std::size_t i = 0; i < g.axes.xTicks.size(); ++i)
        {
            const std::string key = "xtick" + std::to_string(i);
            s.rows.push_back({key, leftBox(0.f, g.axes.xTicks[i].pos, 1.f, 1.f), !isNonText(s.name, key), 0});
        }
        out.push_back(s);
    }

    // ---- statspanels: the Leaks / Hands / Overview row panels + the dashboard's own title ----
    // The collision the operator saw: "STATISTICS DASHBOARD" drawn on top of "LEAK REPORT" /
    // "HAND EXTREMES" / "CAREER OVERVIEW". textdraw::centeredText(..., Anchor::Top) sets origin
    // (w/2, 0) and positions at (cx, y) -- the TOP-anchored convention, named by the function
    // and its anchor rule, not by a line range -- so a centred title's box is TOP-anchored:
    // [cx - w/2, cx + w/2] x [y, y + lineBox(pt)] -- NOT the centre-anchored box the menu rows
    // use, which set origin (w/2, h/2).
    {
        GuardSection s{"statspanels", {}};
        const PresentationLayout::LeakPanelLayout L =
            PresentationLayout::leakLayout(worldW, worldH, 12);
        const char* dashTitle = "STATISTICS DASHBOARD";
        const float dashPt = static_cast<float>(PresentationLayout::kStatsDashboardTitlePt);
        const float dashW = centredWidth(dashTitle, dashPt);
        s.rows.push_back({"dashboard_title",
                          leftBox(cx - dashW / 2.f, PresentationLayout::statsDashboardTitleY(worldH),
                                  dashW, lineBox(PresentationLayout::kStatsDashboardTitlePt)),
                          true, 0});
        // The widest section title the three row panels draw (30 pt, src/StatsDashboard.cpp:2272
        // / :2355 / :2429). "CAREER OVERVIEW" is the longest of the three.
        const char* sectionTitle = "CAREER OVERVIEW";
        const float sectionW = centredWidth(sectionTitle, 30u);
        s.rows.push_back({"section_title",
                          leftBox(cx - sectionW / 2.f, L.titleY, sectionW, lineBox(30u)), true, 0});
        s.rows.push_back({"mode_line", leftBox(L.rowBandLeft, L.modeLineY, L.rowBandWidth,
                                               lineBox(15u)), true, 0});
        s.rows.push_back({"honesty_line", leftBox(L.rowBandLeft, L.honestyY, L.rowBandWidth,
                                                  lineBox(15u)), true, 0});
        s.rows.push_back({"headline", leftBox(L.rowBandLeft, L.headlineY, L.rowBandWidth,
                                              lineBox(22u)), true, 0});
        for (int i = 0; i < L.visibleRows; ++i)
        {
            const std::string key = "row" + std::to_string(i);
            s.rows.push_back({key, leftBox(L.rowBandLeft,
                                           L.startRowY + L.rowPitch * static_cast<float>(i),
                                           L.rowBandWidth, lineBox(15u)), true, 0});
        }
        s.rows.push_back({"overflow", leftBox(L.rowBandLeft, L.overflowY, L.rowBandWidth,
                                              lineBox(13u)), true, 0});

        // D8c: the tab bar. Five labels and five underline bars, co-drawn with everything
        // above. The underline used to sit at `tabTop + getLocalBounds().height + 4`, which
        // is the CAP HEIGHT for a label with no descender -- the bar ran through the middle
        // of "Hands" / "Overview" / "Profits" and the tabs read as struck-through. The bars
        // are registered as Frames so no text may land on them, and every label is measured
        // at the ACTIVE size (24 pt, the larger of the two) so the row is conservative: the
        // guard sees the biggest box the label can ever have.
        const int tabCount = 5;  // Overview, Hands, Profits, Progress, Leaks
        const char* tabLabels[5] = {"Overview", "Hands", "Profits", "Progress", "Leaks"};
        const float tabTop = worldH * 0.16f;
        const float tabWidth = worldW / static_cast<float>(tabCount);
        for (int i = 0; i < tabCount; ++i)
        {
            const float labelCx = tabWidth * static_cast<float>(i) + tabWidth / 2.f;
            const float labelW = centredWidth(tabLabels[i], 24u);
            s.rows.push_back({"tab_" + std::to_string(i),
                              leftBox(labelCx - labelW / 2.f, tabTop, labelW, lineBox(24u)),
                              true, 0, GuardKind::Text, ""});
            s.rows.push_back({"tab_bar_" + std::to_string(i),
                              sf::Rect<float>(sf::Vector2f(tabWidth * static_cast<float>(i) + 6.f,
                                                           tabTop + PresentationLayout::kStatsTabLineBox24
                                                               + PresentationLayout::kStatsTabUnderlineGap),
                                              sf::Vector2f(tabWidth - 12.f, 3.f)),
                              false, 0, GuardKind::Frame, ""});
        }
        out.push_back(s);
    }

    // ---- progress: the legend rows; the plot edges and the alias are not text ----
    {
        GuardSection s{"progress", {}};
        const int legendLines = 4;
        const PresentationLayout::ProgressPanelLayout top =
            PresentationLayout::progressPanelLayout(worldW, worldH, true, legendLines);
        const PresentationLayout::ProgressPanelLayout bottom =
            PresentationLayout::progressPanelLayout(worldW, worldH, false, legendLines);
        s.rows.push_back({"plot_top", leftBox(top.plotTop, 0.f, 1.f, 1.f), !isNonText(s.name, "plot_top"), 0});
        s.rows.push_back({"plot_bottom", leftBox(top.plotBottom, 0.f, 1.f, 1.f), !isNonText(s.name, "plot_bottom"), 0});
        s.rows.push_back({"plot_bottom_panel_top", leftBox(bottom.plotTop, 0.f, 1.f, 1.f), !isNonText(s.name, "plot_bottom_panel_top"), 0});
        s.rows.push_back({"plot_bottom_panel_bottom", leftBox(bottom.plotBottom, 0.f, 1.f, 1.f), !isNonText(s.name, "plot_bottom_panel_bottom"), 0});
        const char* legendKeys[] = {"top-career-curve", "top-gain-shading", "top-loss-shading",
                                    "top-maxmin-strokes", "top-drawdown-shading"};
        const int legendRow[] = {0, 1, 2, 3, 0};   // include/LayoutDump.hpp:302-308
        for (std::size_t i = 0; i < 5u; ++i)
        {
            const float y = top.legendY + static_cast<float>(legendRow[i]) * PresentationLayout::kProgressLegendHeight;
            // The legend line is drawn at 14 pt (src/StatsDashboard.cpp:2084).
            s.rows.push_back({legendKeys[i], leftBox(top.textLeft, y, top.textWidth, lineBox(14u)),
                              !isNonText(s.name, legendKeys[i]), 0});
        }
        out.push_back(s);
    }

    // ---- counting: the drill's lines (24 pt heading, 15 pt body -- src/StrategyTrainer.cpp:532) ----
    {
        GuardSection s{"counting", {}};
        const StrategyTrainer trainer;
        const StrategyTrainer::CountingStack L = StrategyTrainer::countingStack(worldW, worldH);
        const std::vector<std::string> lines = StrategyTrainer::countingScreenLines();
        // D8c: the guard measures the SCALED sizes the stack authors, not the old pt literals.
        // The screen drew at fixed 24/15/16/14 while its bands scaled with the world, so at
        // 1024x640 and 900x560 the bands shrank and the measured boxes did not -- every collision
        // the vision pass scored at the squashed sizes was invisible to a guard measuring 15 pt
        // against a shrunken pitch.
        const unsigned bodyPt = static_cast<unsigned>(L.bodyPt);
        const unsigned boxPt = static_cast<unsigned>(L.boxPt);
        const unsigned labelPt = static_cast<unsigned>(L.labelPt);
        const unsigned namePt = static_cast<unsigned>(L.seatNamePt);
        const unsigned askPt = static_cast<unsigned>(L.askPt);
        // D8c: the screen CLIPS the panel to L.visibleLines, so the guard models the lines the
        // screen ACTUALLY draws. Registering a clipped line would assert a row that is not on
        // the screen; ignoring the clip is what let the panel run off the world before.
        const int drawn = std::max(1, L.visibleLines);
        if (lines.size() >= 2u && drawn >= 2)
        {
            const int countIndex = 1;
            const int revealIndex = std::min(static_cast<int>(lines.size()) - 1, drawn - 1);
            s.rows.push_back({"count", centredBox(cx, StrategyTrainer::countingLineYAt(countIndex, worldH),
                              centredWidth(lines[countIndex], bodyPt), lineBox(bodyPt)), true, 0});
            s.rows.push_back({"reveal", centredBox(cx, StrategyTrainer::countingLineYAt(revealIndex, worldH),
                              centredWidth(lines[revealIndex], bodyPt), lineBox(bodyPt)), true, 0});
        }
        // D8c: the box's rows come from quizLines() -- the accessor the DRAW SITE renders -- and
        // are registered UNCONDITIONALLY. They were read from countingScreenLines() at
        // size-4/-3/-2 (the panel's lines, not the box's) and gated on quizActive(), which is
        // FALSE in a headless test: the count box, the very "input box" the vision pass flagged,
        // was never in the guard at all. The geometry is state-independent, so the box and its
        // frame are modelled on every run.
        const std::vector<std::string> boxRows = StrategyTrainer::quizLines();
        for (std::size_t i = 0; i < boxRows.size() && i < 3u; ++i)
        {
            const std::string key = (i == 0u) ? "prompt" : (i == 1u) ? "box" : "border";
            s.rows.push_back({key, centredBox(cx, StrategyTrainer::countingBoxYAt(static_cast<int>(i), worldH),
                              centredWidth(boxRows[i], boxPt), lineBox(boxPt)), true, 0,
                              GuardKind::Text, "count_box"});
        }
        // D8c: the branch's own TITLE BLOCK, drawn by the chooser-level code above the counting
        // branch (src/StrategyTrainer.cpp:488-492), not by the branch itself -- so the guard
        // could not see it, and the vision pass scored "PRACTICE TOOL" colliding with the
        // panel's lines at 900x560. Registered now, so the panel can never climb into it again.
        s.rows.push_back({"tool_title", centredBox(cx, worldH * 0.09f,
                          centredWidth("PRACTICE TOOL", 34u), lineBox(34u)),
                          true, 0, GuardKind::Text, ""});
        s.rows.push_back({"branch_name", centredBox(cx, worldH * 0.09f + 40.f,
                           centredWidth("Counting", 18u), lineBox(18u)),
                           true, 0, GuardKind::Text, ""});

        const std::vector<sf::Rect<float>> targets = trainer.promptBoxes(worldW, worldH);
        for (std::size_t i = 0; i < targets.size(); ++i)
        {
            // D8c: the tiles are FRAMES, not decorative rects -- a label from another band
            // crossing one is the defect the vision pass scored on this screen.
            const std::string key = "prompt_box_" + std::to_string(i);
            s.rows.push_back({key, targets[i], false, 0, GuardKind::Frame, ""});
        }
        if (!targets.empty())
        {
            s.rows.push_back({"prompt_ask", centredBox(cx, L.askY, centredWidth(std::string(40u, 'x'), askPt),
                              lineBox(askPt)), true, 0, GuardKind::Text, ""});
        }

        // D8c: the CARDS, registered as first-class rows. This section modelled only TEXT
        // before, so the dealer card drawn on top of four panel lines and the count box drawn on
        // top of the seat cards both scored clean -- the blind spot the vision pass caught and
        // this round exists to close. The rects come from countingCardRects(), the same fan math
        // draw() renders with (rule 7).
        const std::vector<sf::Rect<float>> cards = trainer.countingCardRects(worldW, worldH);
        for (std::size_t i = 0; i < cards.size(); ++i)
            s.rows.push_back({"card_" + std::to_string(i), cards[i], false, 0, GuardKind::Card, ""});

        // The two labels the crop showed sitting on the panel's lines and on the cards.
        s.rows.push_back({"dealer_label", centredBox(cx, L.dealerLabelY,
                          centredWidth("Dealer shows - 10", labelPt), lineBox(labelPt)),
                          true, 0, GuardKind::Text, ""});
        const std::vector<sf::Rect<float>> bands = trainer.countingSeatRects(worldW, worldH);
        for (std::size_t b = 0; b < bands.size(); ++b)
        {
            const float seatCx = bands[b].position.x + bands[b].size.x / 2.f;
            s.rows.push_back({"seat_name_" + std::to_string(b),
                              centredBox(seatCx, L.seatNameY, centredWidth("Alice - 21", namePt), lineBox(namePt)),
                              true, 0, GuardKind::Text, ""});
        }

        // The count box's filled panel and the drill's authored switch are FRAMES: their own rows
        // live inside (the owner field names them), every other text row must stay clear of them.
        // D8c: registered UNCONDITIONALLY -- quizActive() is false headlessly, which is what made
        // the box invisible to the guard while the vision pass kept scoring it.
        {
            const float frameTop = L.boxFrameTop;
            s.rows.push_back({"count_box",
                              sf::Rect<float>(sf::Vector2f(cx - worldW * 0.22f, frameTop),
                                              sf::Vector2f(worldW * 0.44f, L.boxFrameBottom - frameTop)),
                              false, 0, GuardKind::Frame, ""});
        }
        for (const valuecontrol::Spec& spec : valuecontrol::authoredControls())
        {
            if (spec.name != "drill_npc_prompt")
                continue;
            const sf::FloatRect slot = valuecontrol::rect(spec, sf::Vector2f(worldW, worldH));
            s.rows.push_back({"npc_switch",
                              sf::Rect<float>(sf::Vector2f(slot.position.x, slot.position.y),
                                              sf::Vector2f(slot.size.x, slot.size.y)),
                              false, 0, GuardKind::Frame, ""});
        }
        out.push_back(s);
    }

    // ---- replay: the panel's measured stack (D7c), not a re-measurement ----
    {
        GuardSection s{"replay", {}};
        const ReplayLayout::Geometry g = ReplayLayout::geometryFor(worldW, worldH);
        s.rows.push_back({"panel_left", leftBox(g.panelX, 0.f, 1.f, 1.f), !isNonText(s.name, "panel_left"), 0});
        s.rows.push_back({"panel_right", leftBox(g.panelX + g.panelW, 0.f, 1.f, 1.f), !isNonText(s.name, "panel_right"), 0});
        s.rows.push_back({"panel_top", leftBox(g.panelTop, 0.f, 1.f, 1.f), !isNonText(s.name, "panel_top"), 0});
        s.rows.push_back({"panel_bottom", leftBox(g.panelTop + g.panelH, 0.f, 1.f, 1.f), !isNonText(s.name, "panel_bottom"), 0});
        const std::vector<ReplayLayout::AnalysisLineSpec> specs = ReplayLayout::analysisReferenceSpecs();
        const ReplayLayout::AnalysisStack stack =
            ReplayLayout::analysisStack(specs, g.panelTop, g.panelH, 0);
        for (std::size_t i = 0; i < stack.boxes.size(); ++i)
        {
            const float w = PresentationLayout::simLabRowTextWidth(std::string(30u, 'x'), worldH);
            s.rows.push_back({stack.boxes[i].key,
                              leftBox(g.panelX + ReplayLayout::kAnalysisInnerPadding, stack.boxes[i].top,
                                      ReplayLayout::kAnalysisWidestStringWidth, stack.boxes[i].height),
                              true, 0});
        }
        s.rows.push_back({"scrolled_past", leftBox(0.f, 0.f, 1.f, 1.f), !isNonText(s.name, "scrolled_past"), 0});
        s.rows.push_back({"overflow_units", leftBox(0.f, 0.f, 1.f, 1.f), !isNonText(s.name, "overflow_units"), 0});
        out.push_back(s);
    }

    // The exclusion door: a builder may describe a section the registry does not carry, but
    // the guard only ever MEASURES what it registers. A section that is not registered is
    // not silently skipped -- the registry case demands it appear in the exclusion map with
    // a printed reason, so an unmeasured screen is a named to-do item, never a blind spot.
    const std::vector<std::string>& names = overlapGuardSections();
    std::vector<GuardSection> measured;
    for (GuardSection& s : out)
    {
        const bool registered =
            std::find(names.begin(), names.end(), s.name) != names.end();
        if (registered)
            measured.push_back(s);
    }
    return measured;
}

// The shared predicates the guard MUST use (include/PresentationLayout.hpp:500-517).
inline bool guardRectsOverlap(const sf::Rect<float>& a, const sf::Rect<float>& b)
{
    return PresentationLayout::rectsOverlap(a, b);
}

} // namespace textoverlap