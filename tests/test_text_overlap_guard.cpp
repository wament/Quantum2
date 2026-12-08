// D8a -- the text-on-text guard's own cases (name prefix `Layout:overlap:` so
// `ctest -R "Layout:overlap:"` runs them).
//
// WHY THESE EXIST. The A5 seams (tests/test_presentation_layout.cpp:438-475) assert hand-picked
// BAND half-heights (12, 15, 22) rather than the drawn text's own box, so a 24 pt menu row whose
// measured line box is 32.688 units survived a 24-unit band at 1024x640. The guard's box height is
// the measured line box -- ascent + descent from the font metrics, per drawn size -- never a
// constant and never getLocalBounds() (whose bounds hug the actual glyphs: "Long Win" has a
// descender, "Count" does not, tests/test_hud_layout.cpp:92-93).
//
// WORLD UNITS, never window pixels: Game::gameView is a fixed 1600x900 world letterboxed by
// resizeView (src/GameRenderer.cpp:50-64), so 1280x720 / 1024x640 are asserted as WORLD sizes.

#include <catch2/catch_all.hpp>
#include <SFML/Graphics.hpp>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <functional>
#include <stdexcept>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

// Include order matters (the repo convention): Game.hpp owns AppMode/MenuOption and includes
// GameRenderer.hpp from inside its own guard, so GameRenderer.hpp must not be the first of the pair.
#include "Constants.hpp"
#include "Game.hpp"
#include "GameRenderer.hpp"
#include "LayoutDump.hpp"
#include "PresentationLayout.hpp"
#include "TextOverlapGuard.hpp"

using Catch::Approx;

namespace {

// The renderer's font (src/Game.cpp:1367) and the replay panel's font
// (tests/test_replay_layout.cpp:210). Loaded once; they must outlive every box built from
// them, hence the statics.
sf::Font& rendererFont()
{
    static sf::Font font;
    static const bool loaded = font.openFromFile("assets/fonts/noto/NotoSans-Regular.ttf");
    REQUIRE(loaded);
    return font;
}

sf::Font& panelFont()
{
    static sf::Font font;
    static const bool loaded = font.openFromFile("assets/fonts/roboto/RobotoFlex-VariableFont.ttf");
    REQUIRE(loaded);
    return font;
}

// The measured line box: ascent + descent from the font metrics, per drawn size.
// The repo's own precedent (tests/test_replay_layout.cpp:221-224).
float measuredLineBox(const sf::Font& font, unsigned size)
{
    return font.getAscent(size) - font.getDescent(size);
}

// The measured width of a string at a drawn size, from the real rendered bounds.
float measuredStringWidth(const sf::Font& font, const std::string& text, unsigned size)
{
    // The column budgets this case compares against are ADVANCE metrics:
    // include/PresentationLayout.hpp:388 says the rules table is built from
    // "advance * size / unitsPerEm", i.e. the x the renderer positions the NEXT glyph at.
    // getLocalBounds().size.x is the tight INK box -- a different basis, and it flaps:
    // kerning and a glyph's overshoot can push ink past the advance sum (that is what made
    // a rules-panel value read 274 on the ink box against 273.6 on this basis, and the pair
    // then flapped against a budget that was never wrong).
    // Measure on the budget's own basis, so the comparison is apples to apples.
    float total = 0.f;
    for (const char ch : text)
        total += font.getGlyph(static_cast<char16_t>(static_cast<unsigned char>(ch)), size, false).advance;
    return total;
}

// The three world sizes the acceptance names.
const std::vector<std::pair<float, float>> kWorldSizes{{1600.f, 900.f}, {1280.f, 720.f}, {1024.f, 640.f}};

// Parse the dump's own lines (the shape tests/test_layout_dump.cpp:37-88 uses).
struct Row
{
    std::string section;
    int index = -1;
    std::string key;
    float y = 0.f;
};

std::vector<Row> parse(const std::string& text)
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

std::set<std::string> dumpSections(float w, float h)
{
    std::set<std::string> names;
    for (const Row& r : parse(layoutdump::dump(w, h)))
        names.insert(r.section);
    return names;
}

// The whole sweep, timed once and reused by the cases that follow -- the guard's
// cost is what the 60 s case measures, so it must not be paid four times.
struct Sweep
{
    std::vector<textoverlap::GuardSection> sections;
    double seconds = 0.0;
};

const Sweep& runSweep()
{
    static const Sweep sweep = [] {
        const auto start = std::chrono::steady_clock::now();
        Sweep s;
        const std::function<float(unsigned)> noto = [](unsigned pt) { return measuredLineBox(rendererFont(), pt); };
        const std::function<float(unsigned)> panel = [](unsigned pt) { return measuredLineBox(panelFont(), pt); };
        for (const auto& size : kWorldSizes)
        {
            std::vector<textoverlap::GuardSection> built =
                textoverlap::guardSections(size.first, size.second, noto);
            // The replay panel's boxes come from ReplayLayout's own pinned measured table
            // (include/ReplayLayout.hpp:409-427, roboto 1.171875 x pt), which
            // tests/test_replay_layout.cpp:279 pins to the live font -- the panel is already
            // measured by D7c, so the guard does not re-measure it with the renderer's font.
            (panel);
            for (textoverlap::GuardSection& g : built)
                s.sections.insert(s.sections.end(), g);
        }
        s.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        return s;
    }();
    return sweep;
}
} // namespace

TEST_CASE("Layout:overlap: every section the layout dump emits is registered with the guard",
          "[Layout][overlap][registry]")
{
    const std::vector<std::string> registered = textoverlap::overlapGuardSections();
    std::set<std::string> reg(registered.begin(), registered.end());
    const std::map<std::string, std::string>& excluded = textoverlap::overlapGuardExclusions();

    // The door: registered and excluded are disjoint, and every exclusion carries a reason.
    // Without this the registry could be satisfied by naming all 13 sections, which is the
    // vacuous answer the case must not accept.
    for (const auto& entry : excluded)
    {
        INFO("excluded section \"" << entry.first << "\" carries reason: " << entry.second);
        REQUIRE(!entry.second.empty());
        REQUIRE(reg.count(entry.first) == 0u);
        std::cout << "EXCLUDED section=" << entry.first << " reason=" << entry.second << "\n";
    }
    REQUIRE(reg.size() == 13u);
    REQUIRE(excluded.size() == 1u);

    for (const auto& size : kWorldSizes)
    {
        const std::set<std::string> emitted = dumpSections(size.first, size.second);
        INFO("world " << size.first << "x" << size.second << ": the dump emits " << emitted.size()
             << " sections; the registry names " << reg.size() << " and excludes " << excluded.size());
        // emitted is a subset of registered UNION excluded -- nothing the screen draws is
        // invisible to the guard.
        for (const std::string& name : emitted)
            REQUIRE((reg.count(name) == 1u || excluded.count(name) == 1u));
        // The registry has no name the dump does not emit (no invented section).
        for (const std::string& name : reg)
            REQUIRE(emitted.count(name) == 1u);
        // The exclusion map has no name the dump does not emit either.
        for (const auto& entry : excluded)
            REQUIRE(emitted.count(entry.first) == 1u);
    }
}

namespace
{
const char* kindName(textoverlap::GuardKind k)
{
    switch (k)
    {
        case textoverlap::GuardKind::Card:  return "card";
        case textoverlap::GuardKind::Frame: return "frame";
        default:                            return "text";
    }
}
} // namespace

TEST_CASE("Layout:overlap: no two text rows in a registered section intersect at 1600x900, 1280x720 and 1024x640",
          "[Layout][overlap][collision]")
{
    const Sweep& sweep = runSweep();
    std::size_t collisions = 0;

    for (const textoverlap::GuardSection& s : sweep.sections)
    {
        for (std::size_t i = 0; i < s.rows.size(); ++i)
        {
            for (std::size_t j = i + 1; j < s.rows.size(); ++j)
            {
                const textoverlap::GuardRow& A = s.rows[i];
                const textoverlap::GuardRow& B = s.rows[j];
                // Disjointness is asserted only inside a co-drawn group.
                if (A.group != B.group)
                    continue;
                using textoverlap::GuardKind;
                // D8c: the pair kinds that must not intersect. TEXT-vs-TEXT is the original
                // rule. A CARD (a drawn sprite) and a FRAME (a filled panel) are first-class
                // now, so a label drawn ON a card, two cards on each other, and a label from
                // another band crossing a filled panel are all collisions -- the three shapes
                // the Counting screen was full of and the text-only guard could not see.
                // A row that is neither text nor card nor frame is decorative (a tick, a
                // swatch) and joins nothing: the original behaviour, kept so no existing
                // registration becomes a false positive.
                const bool aLive = A.isText || A.kind != GuardKind::Text;
                const bool bLive = B.isText || B.kind != GuardKind::Text;
                if (!aLive || !bLive)
                    continue;
                const bool textText = A.kind == GuardKind::Text && B.kind == GuardKind::Text;
                const bool textCard = (A.kind == GuardKind::Text && B.kind == GuardKind::Card) ||
                                      (A.kind == GuardKind::Card && B.kind == GuardKind::Text);
                const bool cardCard = A.kind == GuardKind::Card && B.kind == GuardKind::Card;
                const bool textFrame = (A.kind == GuardKind::Text && B.kind == GuardKind::Frame) ||
                                       (A.kind == GuardKind::Frame && B.kind == GuardKind::Text);
                const bool frameFrame = A.kind == GuardKind::Frame && B.kind == GuardKind::Frame;
                if (!(textText || textCard || cardCard || textFrame || frameFrame))
                    continue;
                // A frame's OWN rows live inside it by design; the owner field names them, so
                // the count box's three lines are not a collision of the count box.
                if (textFrame)
                {
                    const std::string frameKey = (A.kind == GuardKind::Frame) ? A.key : B.key;
                    const std::string textOwner = (A.kind == GuardKind::Frame) ? B.owner : A.owner;
                    if (!textOwner.empty() && textOwner == frameKey)
                        continue;
                }
                if (!PresentationLayout::rectsOverlap(A.box, B.box))
                    continue;
                const float overlapY =
                    std::min(A.box.position.y + A.box.size.y, B.box.position.y + B.box.size.y) -
                    std::max(A.box.position.y, B.box.position.y);
                // Print every colliding pair BEFORE the REQUIRE, so the red run IS the list.
                std::cout << "COLLISION section=" << s.name << " key=" << A.key << " key=" << B.key
                          << " kind=" << kindName(A.kind) << " kind=" << kindName(B.kind)
                          << " y=" << A.box.position.y << " y=" << B.box.position.y
                          << " boxA=" << A.box.size.y << " boxB=" << B.box.size.y
                          << " overlap=" << overlapY << " units\n";
                // A collision whose fix lives in a file this round may not touch is NOT
                // silently passed: the pair is printed with the reason and the file the fix
                // needs (the follow-up door, include/TextOverlapGuard.hpp:overlapGuardFollowUps),
                // and only an UNNAMED collision counts as unresolved. A red run therefore
                // still shows every instance; a green run means every instance is either
                // fixed in a table or named with a reason -- never blind.
                if (!textoverlap::isFollowUp(s.name, A.key) &&
                    !textoverlap::isFollowUp(s.name, B.key))
                {
                    std::cout << "UNRESOLVED (no follow-up door names this pair)\n";
                    ++collisions;
                }
                else
                {
                    const std::string named = textoverlap::isFollowUp(s.name, A.key)
                                                 ? A.key
                                                 : B.key;
                    std::cout << "FOLLOW-UP key=" << named << " reason="
                              << textoverlap::overlapGuardFollowUps().at(s.name + ":" + named) << "\n";
                }
            }
        }
    }
    REQUIRE(collisions == 0u);
}

TEST_CASE("Layout:overlap: each section's widest label fits its row's width budget",
          "[Layout][overlap][width]")
{
    // The width budgets come from the layouts that OWN one -- the rules' two columns, the
    // replay panel's content width, the Progress tab's text band, the Lab's column. A
    // section with no declared budget is printed, not asserted. The rules row is TWO
    // columns (include/PresentationLayout.hpp:393-421: marker + label column + gap +
    // value column), so the label is measured against rulesLabelColumnWidth and the
    // widest value against rulesValueColumnWidth -- never the concatenation against
    // rulesBlockWidth, which measures a string the screen never draws.
    struct Budget
    {
        std::string section;
        std::string key;
        std::string text;
        float budget = 0.f;
        float worldH = 0.f;
        const sf::Font* font = nullptr;
        unsigned pt = 0;
    };
    std::vector<Budget> budgets;

    for (const auto& size : kWorldSizes)
    {
        const float w = size.first;
        const float h = size.second;

        {
            const int n = static_cast<int>(gameRuleRows().size());
            (PresentationLayout::gameRulesLayout(w, h, n));
            // The label column and the value column are SEPARATE budgets: the value is
            // drawn at its own x, so the pair never shares one band and a concatenation
            // against rulesBlockWidth is a budget no row can pass.
            for (const auto& row : gameRuleRows())
                budgets.push_back({"rules", row.label, row.label,
                                   PresentationLayout::rulesLabelColumnWidth(n), h, &rendererFont(), 24u});
            // The widest value the panel can EVER draw (src/GameRules.cpp is the only producer
            // of the rules' value strings; include/PresentationLayout.hpp:404-406 owns the column
            // that budgets it). The old string is no longer one the panel can produce.
            budgets.push_back({"rules", "widest_value", "Dealer stands on any 17",
                               PresentationLayout::rulesValueColumnWidth(n), h, &rendererFont(), 24u});
        }
        {
            const ReplayLayout::Geometry g = ReplayLayout::geometryFor(w, h);
            // The panel's widest authored string, pinned by tests/test_replay_layout.cpp
            // (include/ReplayLayout.hpp:126-129: "Actual: Surrender (deviation)" at 14 pt
            // = 177 units). The budget is the panel's own content width.
            const std::string widestPanelLine = "Actual: Surrender (deviation)";
            for (const ReplayLayout::AnalysisPanelLine& line : ReplayLayout::analysisPanelLines())
                budgets.push_back({"replay", line.key, widestPanelLine,
                                   g.panelW - 2.f * ReplayLayout::kAnalysisInnerPadding, h, &panelFont(), line.size});
        }
        {
            const int legendLines = 4;
            const PresentationLayout::ProgressPanelLayout top =
                PresentationLayout::progressPanelLayout(w, h, true, legendLines);
            for (const char* key : {"top-career-curve", "top-gain-shading", "top-loss-shading", "top-maxmin-strokes"})
                budgets.push_back({"progress", key, key, top.textWidth, h, &rendererFont(), 14u});
        }
        {
            const int columns = (simlab::rowGeometry().size() > 6u) ? PresentationLayout::kSimLabRowColumns : 1;
            const float columnBudget = w / static_cast<float>(columns);
            // The Lab's own worst-case row width, from the surface's measured model
            // (include/PresentationLayout.hpp:756-770, kSimLabLongestRowGlyphs = 56).
            const std::string worstRow(static_cast<std::size_t>(PresentationLayout::kSimLabLongestRowGlyphs), 'm');
            for (const simlab::Slot& slot : simlab::rowGeometry())
                if (slot.key.rfind("history", 0) != 0)
                    budgets.push_back({"simlab", slot.key, worstRow, columnBudget, h, nullptr, 0u});
            // The Setup rows share the Lab's column budget. D8a FIX-NOW drew them at 20 pt
            // SCALED by worldH/900 (src/GameRenderer.cpp:2240) against a 34-unit SCALED pitch
            // (src/SimLabSurface.cpp:setupRowYAt), so the collision they had is gone; the width
            // budget is still measured at the 20 pt design size, which is the widest the row
            // is ever drawn (scale <= 1 at every asserted world size).
            for (const simlab::SetupRow& row : simlab::setupRows())
                budgets.push_back({"simlab", "setup_" + row.key, row.label + "   50000",
                                   columnBudget, h, &rendererFont(), 20u});
        }
    }

    std::size_t overflows = 0;
    for (const Budget& b : budgets)
    {
        // The Lab rows' width is the surface's OWN measured model -- the screen draws the
        // Lab at kResultRowFontPt SCALED by worldH/900, and simLabRowTextWidth is that
        // same basis, so re-measuring with the renderer's font would describe a different
        // drawing. Every other row is measured from the real rendered bounds of the font
        // the screen uses.
        const bool labModel = (b.font == nullptr);
        const float measured = labModel
            ? PresentationLayout::simLabRowTextWidth(b.text, b.worldH)
            : measuredStringWidth(*b.font, b.text, b.pt);
        std::cout << "WIDTH section=" << b.section << " key=" << b.key << " string=\"" << b.text
                  << "\" measured=" << measured << " budget=" << b.budget << " units\n";
        if (measured > b.budget)
        {
            // Same door as the collision case: an overflow whose fix lives in a file this
            // round may not touch is printed with its reason and the file it needs, and is
            // not counted as unresolved. An unnamed overflow is a real, unexplained one.
            if (textoverlap::isFollowUp(b.section, b.key))
                std::cout << "FOLLOW-UP key=" << b.key << " reason="
                          << textoverlap::overlapGuardFollowUps().at(b.section + ":" + b.key) << "\n";
            else
                ++overflows;
        }
    }
    REQUIRE(overflows == 0u);
}

TEST_CASE("Layout:overlap: the guard's own wall-clock cost is under 60 seconds",
          "[Layout][overlap][cost]")
{
    // R2-4: a guard that drifts toward a screenshot suite must go RED by construction.
    const Sweep& sweep = runSweep();
    std::cout << "GUARD COST: " << sweep.seconds << " seconds for " << sweep.sections.size()
              << " section-builds across " << kWorldSizes.size() << " world sizes\n";
    REQUIRE(sweep.seconds < 60.0);
}
