// The ONE shared on-screen editable-value control, tested as pure maths with no window.
//
// WHY THIS MATTERS. Four queued items need the same mechanism -- a number on the HUD the
// player changes by clicking a rect or pressing a key (D5b the tournament speed, D6e the
// drill's deck count, D2c the Lab's "keep run history" switch, D6d the drill's modifier
// switch). Every one of those defects is arithmetic plus a rectangle, so all of it is
// locked here rather than eyeballed: the step, the clamp, the switch, the click rect, the
// world-space hit test, the ASCII value string and the name the harness resolves.
//
// The two sizes are the rubric's -- 1280x720 and 1024x640 -- NOT 1600x900, which is the
// size the old hand-placed fractions happened to fit at.

#include <catch2/catch_all.hpp>

// Include order matters: Game.hpp owns AppMode/MenuOption and includes GameRenderer.hpp
// from inside its own guard, so GameRenderer.hpp must not be the first of the pair.
#include "Game.hpp"
#include "LayoutDump.hpp"
#include "ValueControl.hpp"

#include <SFML/Graphics/Rect.hpp>
#include <SFML/System/Vector2.hpp>

#include <algorithm>
#include <cmath>
#include <sstream>
#include <string>
#include <vector>

using Catch::Approx;

namespace {

// The two sizes the rubric is asserted at.
const sf::Vector2f kDrawLarge{1280.f, 720.f};
const sf::Vector2f kDrawSmall{1024.f, 640.f};

// A range Spec: the drill's deck count shape (D6e is 2-8).
valuecontrol::Spec rangeSpec()
{
    valuecontrol::Spec s;
    s.name = "drill_decks";
    s.label = "Decks";
    s.min = 2.0;
    s.max = 8.0;
    s.step = 1.0;
    s.value = 6.0;
    s.key = 84; // 'D'
    s.scope = valuecontrol::Scope::Always;
    s.leftFrac = 0.70f;
    s.rightFrac = 0.90f;
    s.topFrac = 0.30f;
    s.bottomFrac = 0.36f;
    s.fontPx = 14.f;
    return s;
}

// A 2-value Spec: the switch shape D2c and D6d need, default OFF.
valuecontrol::Spec switchSpec()
{
    valuecontrol::Spec s = rangeSpec();
    s.name = "keep_run_history";
    s.label = "Keep history";
    s.min = 0.0;
    s.max = 1.0;
    s.step = 1.0;
    s.value = 0.0;
    s.key = 75; // 'K'
    s.onText = "On";
    s.offText = "Off";
    return s;
}

// A tournament-scoped Spec: D5b answer 5, visible ONLY during a tournament.
valuecontrol::Spec tournamentSpec()
{
    valuecontrol::Spec s = rangeSpec();
    s.name = "tournament_tempo";
    s.label = "Tempo";
    s.min = 0.0;
    s.max = 3.0;
    s.value = 1.0;
    s.key = 84; // 'T'
    s.scope = valuecontrol::Scope::Tournament;
    return s;
}

// The authored table, indexed BY NAME -- the same table the dump emits.
valuecontrol::Spec authored(const std::string& name)
{
    for (const valuecontrol::Spec& s : valuecontrol::authoredControls())
        if (s.name == name)
            return s;
    return valuecontrol::Spec{};
}

// The dump's 4-tab line format, parsed the way tests/test_layout_dump.cpp does it.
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

std::vector<Row> section(const std::string& name, float w, float h)
{
    std::vector<Row> out;
    for (const Row& r : parse(layoutdump::dump(w, h)))
        if (r.section == name)
            out.push_back(r);
    return out;
}

// SFML 4 spells a rect as position + size; the assertions below read in the
// left/top/width/height terms the rubric uses, so convert once, here.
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

// sf::Vector2f has no brace constructor in SFML 4; a named helper keeps the
// world-space points below readable.
sf::Vector2f pt(float x, float y)
{
    return sf::Vector2f(x, y);
}

// The tree's text-measurement convention (kValueControlGlyphAdvance), not a font read.
float measuredWidth(const std::string& text, float fontPx)
{
    return static_cast<float>(text.size()) * fontPx * valuecontrol::kValueControlGlyphAdvance;
}

bool asciiOnly(const std::string& text)
{
    for (const char c : text)
        if (c < ' ' || c > '~')
            return false;
    return true;
}

} // namespace

TEST_CASE("Stepper:basic: a control steps UP and DOWN by its own step", "[ValueControl][Stepper]")
{
    const valuecontrol::Spec s = rangeSpec();

    const valuecontrol::StepResult up = valuecontrol::stepUp(s, 6.0);
    CHECK(up.value == 7.0);
    CHECK_FALSE(up.clamped);

    const valuecontrol::StepResult down = valuecontrol::stepDown(s, 6.0);
    CHECK(down.value == 5.0);
    CHECK_FALSE(down.clamped);

    // Three steps UP from 5 reach the max EXACTLY -- no drift, no float residue.
    double v = 5.0;
    for (int i = 0; i < 3; ++i)
    {
        const valuecontrol::StepResult r = valuecontrol::stepUp(s, v);
        v = r.value;
    }
    CHECK(v == 8.0);
    INFO("stepping UP three times from 5 landed on " << v);
}

TEST_CASE("Stepper:basic: a control CLAMPS at min and max and reports the clamp", "[ValueControl][Stepper]")
{
    const valuecontrol::Spec s = rangeSpec();

    // The operator's answer: a deck count that wraps 8->1 mid-shoe is a defect.
    const valuecontrol::StepResult atMax = valuecontrol::stepUp(s, 8.0);
    CHECK(atMax.value == 8.0);
    CHECK(atMax.clamped);
    CHECK(atMax.value != 1.0);
    INFO("stepUp from the max gave " << atMax.value << ", clamped=" << atMax.clamped);

    const valuecontrol::StepResult atMin = valuecontrol::stepDown(s, 2.0);
    CHECK(atMin.value == 2.0);
    CHECK(atMin.clamped);
    CHECK(atMin.value != 1.0);

    CHECK(valuecontrol::atMax(s, 8.0));
    CHECK(valuecontrol::atMin(s, 2.0));
    CHECK_FALSE(valuecontrol::atMax(s, 6.0));
    CHECK_FALSE(valuecontrol::atMin(s, 6.0));
}

TEST_CASE("Stepper:basic: a 2-value spec behaves as a switch", "[ValueControl][Stepper]")
{
    const valuecontrol::Spec s = switchSpec();

    const valuecontrol::StepResult on = valuecontrol::stepUp(s, 0.0);
    CHECK(on.value == 1.0);
    CHECK_FALSE(on.clamped);

    const valuecontrol::StepResult again = valuecontrol::stepUp(s, 1.0);
    CHECK(again.value == 1.0);
    CHECK(again.clamped);

    const valuecontrol::StepResult off = valuecontrol::stepDown(s, 1.0);
    CHECK(off.value == 0.0);
    CHECK_FALSE(off.clamped);

    // The value string is the Spec's OWN on/off text, not a number.
    CHECK(valuecontrol::valueString(s, 1.0) == s.onText);
    CHECK(valuecontrol::valueString(s, 0.0) == s.offText);
    INFO("the switch prints \"" << valuecontrol::valueString(s, 1.0) << "\" / \""
         << valuecontrol::valueString(s, 0.0) << "\"");
}

TEST_CASE("Stepper:basic: the click rect is a function of the draw size only, non-empty, finite and inside it at 1280x720 and 1024x640",
          "[ValueControl][Stepper][rect]")
{
    const valuecontrol::Spec s = rangeSpec();

    const sf::FloatRect largeR = valuecontrol::rect(s, kDrawLarge);
    const sf::FloatRect smallR = valuecontrol::rect(s, kDrawSmall);
    const Box large = boxOf(largeR);
    const Box small = boxOf(smallR);

    INFO("rect at 1280x720: left=" << large.left << " top=" << large.top
         << " width=" << large.width << " height=" << large.height);
    INFO("rect at 1024x640: left=" << small.left << " top=" << small.top
         << " width=" << small.width << " height=" << small.height);

    for (const Box& r : {large, small})
    {
        CHECK(r.width > 0.f);
        CHECK(r.height >= valuecontrol::kValueControlMinHeightWorld);
        CHECK(std::isfinite(r.left));
        CHECK(std::isfinite(r.top));
        CHECK(std::isfinite(r.width));
        CHECK(std::isfinite(r.height));
    }

    CHECK(large.left >= 0.f);
    CHECK(large.top >= 0.f);
    CHECK(large.left + large.width <= kDrawLarge.x);
    CHECK(large.top + large.height <= kDrawLarge.y);
    CHECK(small.left >= 0.f);
    CHECK(small.top >= 0.f);
    CHECK(small.left + small.width <= kDrawSmall.x);
    CHECK(small.top + small.height <= kDrawSmall.y);

    // The rect SCALES -- it is not a pixel literal. Same fractions at both sizes.
    // The rect SCALES -- it is not a pixel literal. The fractions the small draw
    // yields ARE the fractions the large draw yields.
    const float largeLeft = large.left / kDrawLarge.x;
    const float largeWidth = large.width / kDrawLarge.x;
    const float largeTop = large.top / kDrawLarge.y;
    const float largeHeight = large.height / kDrawLarge.y;
    CHECK(small.left / kDrawSmall.x == Approx(largeLeft).margin(0.0001));
    CHECK(small.width / kDrawSmall.x == Approx(largeWidth).margin(0.0001));
    CHECK(small.top / kDrawSmall.y == Approx(largeTop).margin(0.0001));
    CHECK(small.height / kDrawSmall.y == Approx(largeHeight).margin(0.0001));
    // And the fractions ARE the Spec's -- the rect is authored, not solved.
    CHECK(s.leftFrac == Approx(largeLeft).margin(0.0001));
    CHECK((s.rightFrac - s.leftFrac) == Approx(largeWidth).margin(0.0001));
    CHECK(s.topFrac == Approx(largeTop).margin(0.0001));
    CHECK((s.bottomFrac - s.topFrac) == Approx(largeHeight).margin(0.0001));
}

TEST_CASE("Stepper:basic: a point inside the rect hits and a point outside does not, in WORLD units, and the click resolves to an action",
          "[ValueControl][Stepper][hit]")
{
    const valuecontrol::Spec s = rangeSpec();

    for (const sf::Vector2f& draw : {kDrawLarge, kDrawSmall})
    {
        const Box r = boxOf(valuecontrol::rect(s, draw));
        const sf::Vector2f c = pt(r.left + r.width * 0.5f, r.top + r.height * 0.5f);

        CHECK(valuecontrol::hit(s, c, draw));

        // One world unit outside each edge misses.
        CHECK_FALSE(valuecontrol::hit(s, pt(r.left - 1.f, c.y), draw));
        CHECK_FALSE(valuecontrol::hit(s, pt(r.left + r.width + 1.f, c.y), draw));
        CHECK_FALSE(valuecontrol::hit(s, pt(c.x, r.top - 1.f), draw));
        CHECK_FALSE(valuecontrol::hit(s, pt(c.x, r.top + r.height + 1.f), draw));

        // Open decision (b): the left half steps DOWN, the right half steps UP.
        const sf::Vector2f leftOfCentre = pt(r.left + r.width * 0.25f, c.y);
        const sf::Vector2f rightOfCentre = pt(r.left + r.width * 0.75f, c.y);
        CHECK(valuecontrol::clickAction(s, leftOfCentre, draw) == valuecontrol::ClickAction::Down);
        CHECK(valuecontrol::clickAction(s, rightOfCentre, draw) == valuecontrol::ClickAction::Up);
        CHECK(valuecontrol::clickAction(s, pt(0.f, 0.f), draw) == valuecontrol::ClickAction::None);
    }
}

TEST_CASE("Stepper:basic: the control resolves BY NAME from the layout dump at 1280x720 and 1024x640 and its key is never \"Unknown\"",
          "[ValueControl][Stepper][dump]")
{
    const valuecontrol::Spec s = authored("drill_decks");
    REQUIRE(s.name == "drill_decks");

    for (const sf::Vector2f& draw : {kDrawLarge, kDrawSmall})
    {
        const std::vector<Row> rows = section("valuecontrol", draw.x, draw.y);
        REQUIRE_FALSE(rows.empty());

        const Box r = boxOf(valuecontrol::rect(s, draw));
        const float centerY = r.top + r.height * 0.5f;

        std::size_t hits = 0;
        for (const Row& row : rows)
        {
            CHECK(row.key != "Unknown");
            if (row.key == s.name)
            {
                ++hits;
                // The dump's y IS the rect's centre -- the harness resolves by name.
                CHECK(row.y == Approx(centerY).margin(0.005));
                CHECK(row.index == -1);
            }
        }
        CHECK(hits == 1);
        INFO("resolved \"" << s.name << "\" at y=" << centerY << " in " << rows.size() << " emitted rows");
    }
}

TEST_CASE("Stepper:basic: the label and value string are ASCII and fit the rect's width at 1280x720 and 1024x640",
          "[ValueControl][Stepper][text]")
{
    const valuecontrol::Spec s = authored("drill_decks");
    REQUIRE(s.name == "drill_decks");

    CHECK(asciiOnly(s.label));
    for (double v = s.min; v <= s.max; v += s.step)
    {
        const std::string text = valuecontrol::valueString(s, v);
        CHECK(asciiOnly(text));
        INFO("value " << v << " prints \"" << text << "\"");
        for (const sf::Vector2f& draw : {kDrawLarge, kDrawSmall})
        {
            const Box r = boxOf(valuecontrol::rect(s, draw));
            CHECK(measuredWidth(s.label, s.fontPx) <= r.width);
            CHECK(measuredWidth(text, s.fontPx) <= r.width);
        }
    }
}

TEST_CASE("Stepper:basic: a tournament-scoped control is ABSENT from the dump outside a tournament and present inside one",
          "[ValueControl][Stepper][visibility]")
{
    const valuecontrol::Spec s = tournamentSpec();

    const valuecontrol::Context nowhere;
    CHECK_FALSE(valuecontrol::visibleIn(s, nowhere));

    valuecontrol::Context during;
    during.inTournament = true;
    CHECK(valuecontrol::visibleIn(s, during));

    // Absent, not greyed: the default dump carries no such key at either size.
    for (const sf::Vector2f& draw : {kDrawLarge, kDrawSmall})
    {
        const std::vector<Row> rows = section("valuecontrol", draw.x, draw.y);
        std::size_t hits = 0;
        for (const Row& row : rows)
            if (row.key == s.name)
                ++hits;
        CHECK(hits == 0);

        // Present in the tournament context.
        const std::string scoped = valuecontrol::dumpSection(draw.x, draw.y, during);
        INFO("scoped section at " << draw.x << "x" << draw.y << ": [" << scoped << "]");
        std::size_t scopedHits = 0;
        for (const Row& row : parse(scoped))
            if (row.section == "valuecontrol" && row.key == s.name)
                ++scopedHits;
        CHECK(scopedHits == 1);
    }
}