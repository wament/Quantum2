// =============================================================================
// D0b -- the ONE shared on-screen editable-value control.
//
// Same two rules the rest of the tree obeys: every box is derived from the draw
// size the caller passes (world units) and the Spec's fractions -- never a hard-
// coded pixel offset, never window pixels -- and nothing here divides by an
// unguarded span. Text is MEASURED BY CONVENTION (kValueControlGlyphAdvance),
// not by a font read: there is no sf::Text in this TU, which is what makes the
// boxes assertable headlessly. A visual check that needs real ink measures with
// sf::Text.

#include "ValueControl.hpp"

#include <algorithm>
#include <cstddef>
#include <cmath> // std::round / std::fabs for the step grid
#include <sstream> // the value string and the dump section
#include <string>
#include <vector>

namespace valuecontrol
{

// A degenerate Spec: no step, or an inverted range. The value is returned
// unchanged and the clamp is reported honestly -- never a divide, never a loop
// that runs forever.
static bool degenerate(const Spec& spec)
{
    return !(spec.step > 0.0) || spec.max < spec.min;
}

// The grid index of a value: how many whole steps above the low bound. Snapping
// through this is what keeps the steps exact -- stepping UP three times from 5

static double gridIndex(const Spec& spec, double value)
{
    return std::round((value - spec.min) / spec.step);
}

StepResult stepUp(const Spec& spec, double value)
{
    if (degenerate(spec))
        return StepResult{value, true};

    const double next = spec.min + (gridIndex(spec, value) + 1.0) * spec.step;
    if (!(next <= spec.max))
        return StepResult{spec.max, true}; // CLAMP, never wrap
    if (next < spec.min)
        return StepResult{spec.min, true};
    return StepResult{next, false};
}

StepResult stepDown(const Spec& spec, double value)
{
    if (degenerate(spec))
        return StepResult{value, true};

    const double next = spec.min + (gridIndex(spec, value) - 1.0) * spec.step;
    if (next < spec.min)
        return StepResult{spec.min, true}; // CLAMP, never wrap
    if (!(next <= spec.max))
        return StepResult{spec.max, true};
    return StepResult{next, false};
}

bool atMin(const Spec& spec, double value)
{
    if (degenerate(spec))
        return false;
    return value <= spec.min + 1e-9;
}

bool atMax(const Spec& spec, double value)
{
    if (degenerate(spec))
        return false;
    return value >= spec.max - 1e-9;
}

// The visibility rule (D5b answer 5: "shown only during the tournament, never
// otherwise"). Always is visible everywhere; a scoped control is ABSENT -- not
// greyed, not off-screen -- outside its screen.
bool visibleIn(const Spec& spec, const Context& context)
{
    switch (spec.scope)
    {
    case Scope::Always:     return true;
    case Scope::Tournament: return context.inTournament;
    case Scope::Drill:      return context.inDrill;
    case Scope::Lab:        return context.inLab;
    }
    return false;
}

// The click rect: the Spec's fractions times the draw size the caller passes.
// An sf::FloatRect so `.contains()` IS the app's own hit test.
sf::FloatRect rect(const Spec& spec, sf::Vector2f drawSize)
{
    const float left = drawSize.x * spec.leftFrac;
    const float top = drawSize.y * spec.topFrac;
    const float width = drawSize.x * (spec.rightFrac - spec.leftFrac);
    const float height = drawSize.y * (spec.bottomFrac - spec.topFrac);
    return sf::FloatRect(sf::Vector2f(left, top), sf::Vector2f(width, height));
}

bool hit(const Spec& spec, sf::Vector2f world, sf::Vector2f drawSize)
{
    return rect(spec, drawSize).contains(world);
}

// Open decision (b), as implemented: the left half steps DOWN, the right half
// steps UP, outside steps nothing. A click that only stepped UP could never turn
// OFF a 2-value switch that starts OFF.
ClickAction clickAction(const Spec& spec, sf::Vector2f world, sf::Vector2f drawSize)
{
    const sf::FloatRect r = rect(spec, drawSize);
    if (!r.contains(world))
        return ClickAction::None;
    const float centreX = r.position.x + r.size.x * 0.5f;
    return world.x < centreX ? ClickAction::Down : ClickAction::Up;
}

// A 2-value Spec -- one step spans the whole range -- is a switch, and its
// value string is the Spec's OWN on/off text (D2c's and D6d's switch starts OFF).
static bool isSwitch(const Spec& spec)
{
    return !degenerate(spec) && spec.max > spec.min &&
           spec.max - spec.min <= spec.step;
}

std::string valueString(const Spec& spec, double value)
{
    if (isSwitch(spec))
        return value >= (spec.min + spec.max) * 0.5 ? spec.onText : spec.offText;

    // Integers print without a decimal point; a fractional step keeps only the
    // digits it needs. ASCII only (U13): no locale, no thousands separator.
    const double rounded = std::round(value);
    if (std::fabs(value - rounded) < 1e-9)
        return std::to_string(static_cast<long long>(rounded));

    std::ostringstream out;
    out.precision(2);
    out << value;
    std::string s = out.str();
    while (!s.empty() && s.back() == '0')
        s.pop_back();
    if (!s.empty() && s.back() == '.')
        s.pop_back();
    return s;
}

// The ONE table -- the dump, the rect and the test index the same control.
// Appended, never inserted: a new control is a one-line edit at the end. The
// table is immutable authored data (the same pattern as simlab::rowGeometry());
// nothing here is mutable state, and nothing reads the game.
const std::vector<Spec>& authoredControls()
{
    static const std::vector<Spec> controls = {
        // D6e: the drill's deck count, 2-8, key 'D'.
        Spec{"drill_decks",
             "Decks",
             2.0,
             8.0,
             1.0,
             6.0,
             68, // 'D'
             Scope::Always,
             "On",
             "Off",
             0.70f,
             0.90f,
             0.30f,
             0.36f,
             14.f},
        // D5b: the tournament's own tempo, key 'T', visible ONLY during a
        // tournament (D5b answer 5) -- so it is ABSENT from the default dump,
        // not greyed, and the absence is asserted rather than eyeballed.
        Spec{"tournament_tempo",
             "Tempo",
             0.0,
             3.0,
             1.0,
             1.0,
             84, // 'T'
             Scope::Tournament,
             "On",
             "Off",
             0.70f,
             0.90f,
             0.30f,
             0.36f,
             14.f},
        // D2c: the Lab's run-history switch, key 'K', visible ONLY in the Lab (the
        // operator's answer 3 is "just one flag", default OFF) -- so it is ABSENT
        // from the default dump, not greyed, and the absence is asserted rather
        // than eyeballed. A switch is a 2-value stepper (DECISIONS_07.md:525), so
        // this is D0b's fourth consumer and the ONLY Lab control: no per-detail
        // history flags.
        Spec{"keep_run_history",
             "Keep history",
             0.0,
             1.0,
             1.0,
             0.0,
             75, // 'K'
             Scope::Lab,
             "On",
             "Off",
             // D8a FIX-NOW: the rect sat at topFrac 0.30 / bottomFrac 0.36, so slotYAt's
             // centre was 0.33*worldH -- INSIDE the Lab's 3-row setup band, whose rows hang
             // off slotYAt("setup") = 0.30*worldH at a 34-unit scaled pitch (270/304/338 at
             // 900, 168/189/210 at 560). "Keep history   Off" therefore drew on top of the
             // "Bet policy (Flat / Kelly / RekoRamp)" row at every size -- the text-on-text
             // the vision pass caught on the Sim Lab shot. The centre is now the setup band's
             // FOURTH slot: 0.30 + 3*34/900 = 0.41333, i.e. one pitch below the last row, so
             // the switch clears the band at 1600x900, 1280x720, 1024x640 and 900x560. The
             // rect keeps its 0.06*worldH height, so the click target moves with the line.
             0.70f,
             0.90f,
             0.3833f,
             0.4433f,
             14.f},
        // D6d: the Counting drill's own "what should I do?" modifier -- a D0b switch on the
        // drill's HUD (the operator's answer 9), NOT a chooser row. Scope::Drill and default 0.0
        // mean it is OFF and ABSENT from every other screen's dump. Key 'M' (77): 'D' is taken by
        // the deck-count row and by submitAction('D'), and C/F are the drill's other two.
        Spec{"drill_npc_prompt",
             "NPC prompt",
             0.0,
             1.0,
             1.0,
             0.0,
             77, // 'M'
             Scope::Drill,
             "On",
             "Off",
             // D8c: the switch's rect was x 0.80..0.86 by y 0.70..0.90, which put it ON TOP of
             // the fifth prompt tile (the tiles ran 744..793 at 900, the switch 630..810). The
             // Counting stack fills the world from the top down and at 900x560 it fills it to
             // 0.99 -- no band is left under the tiles at the readability floor. So the switch
             // moves to the TOP-RIGHT corner, which the centred panel and the centred title
             // never reach: the panel is 0.44*w wide centred on cx (right edge 0.72*w), so
             // x 0.80..0.86 at y 0.10..0.135 is clear at every asserted size.
             0.80f,
             0.86f,
             0.100f,
             0.135f,
             14.f},
    };
    return controls;
}

// The centre y of a named control's rect -- the y the dump emits and the
// harness resolves BY NAME. Same arithmetic as rect(), so the two cannot drift.
float slotYAt(const std::string& name, float worldH)
{
    for (const Spec& s : authoredControls())
    {
        if (s.name != name)
            continue;
        const float top = worldH * s.topFrac;
        const float height = worldH * (s.bottomFrac - s.topFrac);
        return top + height * 0.5f;
    }
    return 0.0f;
}

// The `--print-layout` section: the exact 4-tab format
// tools/visual_check/harness.py:layout() parses. Only the controls VISIBLE in
// this context are emitted, so a tournament-scoped control is ABSENT from the
// default dump (D5b answer 5) rather than greyed.
std::string dumpSection(float worldW, float worldH, const Context& context)
{
    std::ostringstream out;
    out.setf(std::ios::fixed);
    out.precision(2);
    for (const Spec& s : authoredControls())
    {
        if (!visibleIn(s, context))
            continue;
        out << "valuecontrol\t-1\t" << s.name << "\t" << slotYAt(s.name, worldH) << "\n";
    }
    return out.str();
}

} // namespace valuecontrol