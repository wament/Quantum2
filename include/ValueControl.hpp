// The ONE shared on-screen editable-value control: a number on the HUD the player changes by
// CLICKING a rect or PRESSING a key, bounded by a range and stepping by a stated amount, with a
// label, a value string and a `--print-layout` name so the visual-check harness resolves it.
//
// WHY THIS EXISTS (D5a-2 "easily modified on the hud by clicking or pressing a key", D6a-3
// "easy to change, just like the tournament-specific speed"). Four queued items need the SAME
// mechanism -- D5b the tournament speed, D6e the drill's deck count, D2c the Lab's "keep run
// history" switch, D6d the drill's modifier switch. A control hand-rolled in each of them is
// four controls that drift apart the first time one of them is tweaked; this header is the
// single surface they quote instead.
//
// The two rules the whole file obeys, both from defects this project already shipped:
//   * WORLD UNITS, never window pixels. The rect is built from the Spec's fractions times the
//     draw size the CALLER passes -- the view rect, never `window.getSize()` (PresentationLayout
//     header rule: Game::gameView is a fixed 1600x900 letterboxed into the OS window, so the
//     two are the same numbers only at exactly 1600x900). The app's own click convention is
//     `mapPixelToCoords` -> world, then `pane.contains(world)` (src/InputHandler.cpp:976,
//     :1541, :1551), so the hit test here is `sf::FloatRect::contains(world)` -- the same
//     value type the app already uses, never a hand-rolled bounds compare.
//   * Text is MEASURED BY CONVENTION (kValueControlGlyphAdvance), not by a font read: there is
//     no sf::Text in this TU, which is what makes the fit assertion headless. A visual check
//     that needs real ink measures with sf::Text.
//
// Pure: no global, no singleton, no static state, no RNG, no sf::RenderWindow, no sf::Text,
// no Game&, no game state read. Every function takes what it needs and returns geometry or
// a string. The key is stored as an int (the SFML enum's value) so this header stays off
// <SFML/Window/Keyboard.hpp> and the test binary keeps linking only Graphics/Audio; a
// consumer compares `key->code == static_cast<sf::Keyboard::Key>(spec.key)`.

#pragma once

#include <SFML/Graphics/Rect.hpp>
#include <SFML/System/Vector2.hpp>

#include <string>
#include <vector>

namespace valuecontrol
{
// Which screen a control belongs to. A valuecontrol-local enum: no existing
// enum (GameSpeed, AppMode, MenuOption, Tab, ShoeMode, Branch) gains a value
// and nothing is inserted anywhere. Declared before the Spec because the Spec
// names it.
enum class Scope
{
    Always,
    Tournament,
    Drill,
    Lab
};

// ---------------------------------------------------------------------------
// The Spec -- one control, described entirely by data. The range, the step, the
// key, the label, the on/off strings and the rect's fractions all live HERE,
// never in the control's logic: D6e is 2-8, D2c and D6d are 0-1 default 0, D5b
// is its own value set. The control is not widened for any of them.
// ---------------------------------------------------------------------------
struct Spec
{
    std::string name;              // the `--print-layout` key; never derived from rendered text
    std::string label;             // what the player reads (ASCII only, U13)
    double min = 0.0;              // the range's low end
    double max = 0.0;              // the range's high end (min > max is a guarded degenerate)
    double step = 1.0;             // the amount one click or one keypress moves by
    double value = 0.0;            // the starting value
    int key = 0;                   // the SFML Keyboard enum's value; a consumer casts
    Scope scope = Scope::Always;   // which screen the control is visible on
    std::string onText = "On";     // the 2-value Spec's value string, ON
    std::string offText = "Off";   // the 2-value Spec's value string, OFF
    float leftFrac = 0.f;          // the click rect as fractions of the draw size
    float rightFrac = 0.f;
    float topFrac = 0.f;
    float bottomFrac = 0.f;
    float fontPx = 14.f;           // the size the label is drawn at, in world units
};

// The honest result of one step: the new value AND whether a bound stopped it,
// so a consumer can flash the control at the end. CLAMP, never wrap -- a deck
// count that wraps 8->1 mid-shoe is a defect.
struct StepResult
{
    double value = 0.0;
    bool clamped = false;
};

StepResult stepUp(const Spec& spec, double value);
StepResult stepDown(const Spec& spec, double value);

bool atMin(const Spec& spec, double value);
bool atMax(const Spec& spec, double value);

// Where the app currently is. A value, not a mode: the control reads no game
// state, so a consumer passes this in.
struct Context
{
    bool inTournament = false;
    bool inDrill = false;
    bool inLab = false;
};

// The visibility rule (D5b answer 5: "shown only during the tournament, never
// otherwise"). A scoped control is ABSENT -- not greyed, not off-screen --
// outside its screen, and the dump emits only the visible ones.
bool visibleIn(const Spec& spec, const Context& context);

// The click rect, in world units, from the Spec's fractions times the draw size
// the caller passes. An sf::FloatRect so `.contains()` IS the app's own hit test.
sf::FloatRect rect(const Spec& spec, sf::Vector2f drawSize);

// The app's convention verbatim: rect(...).contains(world), world from
// mapPixelToCoords -- never window pixels.
bool hit(const Spec& spec, sf::Vector2f world, sf::Vector2f drawSize);

// What a click at `world` does. Open decision (b), answered: the left half of
// the rect steps DOWN, the right half steps UP, outside steps nothing. A click
// that only steps UP cannot express a 2-value switch that starts OFF.
enum class ClickAction
{
    None,
    Up,
    Down
};

ClickAction clickAction(const Spec& spec, sf::Vector2f world, sf::Vector2f drawSize);

// The string the control prints for a value. ASCII only (U13). A 2-value Spec
// prints its own onText/offText; a range Spec prints the number -- integers
// without a decimal point, negatives with '-'.
std::string valueString(const Spec& spec, double value);

// ---------------------------------------------------------------------------
// The table pattern from include/SimLabSurface.hpp:93-124 -- ONE table, so the
// dump, the rect and the test index the same control. Appended, never inserted.
// ---------------------------------------------------------------------------
const std::vector<Spec>& authoredControls();
float slotYAt(const std::string& name, float worldH);

// The `--print-layout` section: `valuecontrol\t-1\t<name>\t<y>` lines, the exact
// 4-tab format tools/visual_check/harness.py:layout() parses, for the authored
// controls visible in that context. y is the rect's centre.
std::string dumpSection(float worldW, float worldH, const Context& context);

// The tree's line-box floor (kSimLabRowMinPitch / kLeakRowMinPitch are both 22)
// and the D0a measurement convention.
inline constexpr float kValueControlMinHeightWorld = 22.f;
inline constexpr float kValueControlGlyphAdvance = 0.55f;

} // namespace valuecontrol