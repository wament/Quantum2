// Pure pixel-geometry helpers for the menu / pause / list / hand presentation, shared by GameRenderer (drawing)
// and its hover hit-tests. Header-only and free of any SFML *runtime* type (only Vector2/Rect value types), so it is
// fully headless-testable exactly like ReplayLayout.hpp -- no window, no font, no render target.
//
// WHY THIS EXISTS (Phase 0.4 U1, U2, U3, U6, U11). Those five defects were all the same root cause wearing
// different clothes: the renderer drew rows in one coordinate space and hit-tested them in another, and the
// list screens mixed window pixels with world units inside a single screen. Concretely:
//
//   Game owns `gameView`, a FIXED 1600x900 world rect (Game.cpp:100-111) whose *viewport* is letterboxed into
//   the OS window by GameRenderer::resizeView(). So "window pixels" and "world units" are the same numbers only
//   at exactly 1600x900. Every site below that read `window.getSize()` while drawing into that view was drawing
//   at the wrong place as soon as the window was resized, and every hit-test that used raw
//   `sf::Mouse::getPosition` (window pixels) against a world-space row was pointing at a row that was not there.
//
// The rule this file enforces: **one basis -- the world (view) rect.** Every row position is computed from the
// world size passed in, and every cursor is converted with `window.mapPixelToCoords(...)` before it is compared.
// Callers must pass `game.gameView.getSize()`, never `game.window.getSize()`.
//
// The layout functions are resolution-parameterised (they take the world w/h as arguments) so a test can assert
// the no-overlap invariant at 1600x900 AND at a squashed 900x560 world, which is what "it reflows" means here.

#pragma once

#include <SFML/Graphics/Rect.hpp>
#include <SFML/System/Vector2.hpp>

#include <algorithm>
#include <cstddef>
#include <string> // std::string / std::to_string -- this header must compile standalone (see below)
#include <vector>

#include "Constants.hpp"

namespace PresentationLayout
{

// The world height the hand-placed menu positions were authored against (Game::gameView is a fixed 1600x900).
// Scaling an authored y by worldH / kDesignWorldHeight leaves it pixel-identical at the default size and reflows
// it proportionally at any other, which is what lets the menu clear its hint line at a squashed world (U3/U11).
inline constexpr float kDesignWorldHeight = 900.f;

// ---------------------------------------------------------------------------
// R3 -- the ONE "read the view size, guard >0, fall back" rule (FINDINGS.md F3).
// The view's size IS the world rect; a view that has not been created yet
// reports 0x0, and each caller names its OWN fallback -- StatsDashboard uses
// the window size, GameRenderer uses Constants::WINDOW_WIDTH/HEIGHT. The
// fallbacks stay distinct on purpose: unifying them changes behavior at the
// not-yet-created-view edge.
// ---------------------------------------------------------------------------
inline sf::Vector2f worldSizeFrom(const sf::Vector2f viewSize, const sf::Vector2f fallback)
{
    return (viewSize.x > 0.f && viewSize.y > 0.f) ? viewSize : fallback;
}

// ---------------------------------------------------------------------------
// U11 -- one unified row hit-test
// ---------------------------------------------------------------------------

// The clickable band of one menu row: its vertical centre, how far above/below the centre the row still
// answers, and how far left/right of the shared horizontal centre the band extends.
struct RowBand
{
    float centreY = 0.f;
    float halfHeight = 0.f;
    float halfWidth = 0.f;
};

// Index of the row band containing `worldCursor` (already in WORLD units), or -1 for none. Rows are
// horizontally centred on `worldCx`, so the band is symmetric about it. When the cursor is inside two
// overlapping bands the one whose centre is nearest wins, so a point exactly between two rows resolves
// unambiguously. This one function replaces the three divergent hit-tests that used three different
// coordinate bases (U11); main menu, pause menu and rules rows all route through it.
inline int hitTestRowBand(const sf::Vector2f &worldCursor, float worldCx, const std::vector<RowBand> &bands)
{
    int best = -1;
    float bestDistance = 1e9f;

    for (std::size_t i = 0; i < bands.size(); ++i)
    {
        const float dy = std::abs(worldCursor.y - bands[i].centreY);
        const float dx = std::abs(worldCursor.x - worldCx);
        if (dy <= bands[i].halfHeight && dx <= bands[i].halfWidth && dy < bestDistance)
        {
            bestDistance = dy;
            best = static_cast<int>(i);
        }
    }
    return best;
}

// ---------------------------------------------------------------------------
// U1 -- hover and selection must not look the same
// ---------------------------------------------------------------------------

// What a menu row should look like. Gold is RESERVED for the keyboard-selected row: a row the mouse is merely
// hovering gets a background pill + a leading marker instead, so "the row under the cursor" and "the row Enter
// will activate" can never be the same colour and the player can tell what a click will do.
enum class MenuRowVisual
{
    Normal,
    Hovered,
    Selected
};

// Selection wins a tie: when the cursor is over the row the keyboard has already selected, it is the selected
// row (gold) -- the pill is drawn underneath it as a "you can click this too" affordance, not a second highlight.
inline MenuRowVisual menuRowVisualFor(bool hovered, bool selected)
{
    if (selected)
        return MenuRowVisual::Selected;
    if (hovered)
        return MenuRowVisual::Hovered;
    return MenuRowVisual::Normal;
}

// Leading marker drawn in front of a hovered row. Deliberately ASCII. The first version used a typographic
// chevron "›" (U+203A) and it rendered as tofu boxes on screen -- NOT because the glyph is missing
// (assets/fonts/noto/NotoSans-Regular.ttf has it: cmap U+203A -> "guilsinglright", verified with fontTools).
// The cause is SFML 3's string decoding: sf::String(const std::string&) is documented as an *ANSI* string
// converted through std::locale (SFML/include/SFML/System/String.hpp:173), so a UTF-8 literal in the source
// decodes to three code points -- 0xE2, 0x80, 0xBA -- and the U+0080 control character has no glyph.
// Non-ASCII text must be passed as sf::String(U"...") / std::u32string, never as a UTF-8 const char*.
// ">" is the ASCII marker the rules panel already uses for its selected row, so it is proven to render.
inline const char *menuHoverMarker() { return "> "; }

// Every string drawn with sf::Text must be ASCII-only unless it is built as a UTF-32 sf::String, for the
// decoding reason above. This predicate is what a headless test asserts on the hint helpers.
inline bool isSfmlSafeAscii(const std::string &s)
{
    for (const unsigned char c : s)
        if (c > 0x7Fu)
            return false;
    return true;
}

// Name-entry hint line (U7 screen). Extracted from drawNameEntry so the ASCII rule is testable; the inline
// literal used to carry two U+2022 bullets, which decoded to "â<control>¢" on screen.
inline std::string nameEntryHintText(unsigned remainingChars)
{
    return "Enter = confirm   |   Esc = skip   |   " + std::to_string(remainingChars) + " left";
}

// Background pill behind a hovered row, centred on (worldCx, rowY) and sized from the row's own text bounds so
// it hugs the label at any string length.
inline sf::Rect<float> menuRowPill(float worldCx, float rowY, float textWidth, float textHeight)
{
    constexpr float kPadX = 20.f;
    constexpr float kPadY = 9.f;
    const float w = textWidth + 2.f * kPadX;
    const float h = textHeight + 2.f * kPadY;
    return sf::Rect<float>(sf::Vector2f(worldCx - w / 2.f, rowY - h / 2.f), sf::Vector2f(w, h));
}


// ---------------------------------------------------------------------------
// U2 -- the pause menu needs a panel
// ---------------------------------------------------------------------------

// Everything drawPauseMenu places, in world units, plus the rounded panel that must sit behind it. Bare text
// over the alpha-dimmed felt used to leave "Quit to Menu" colliding with the seat-name labels drawn under it.
struct PausePanelLayout
{
    sf::Rect<float> panel{};  // rounded rect with padding, centred horizontally
    float titleY = 0.f;
    float firstRowY = 0.f;
    float rowSpacing = 0.f;
    float rowHalfHeight = 0.f;
    float instrY = 0.f;
    float instrHeight = 0.f;
    int rowCount = 0;
};

// Row centre of pause row `i`, derived from the same fractions the panel rect is computed from, so drawing,
// hit-testing and the panel can never disagree about where a row sits.
inline float pauseRowYAt(float worldH, int index, float firstFrac = 0.40f, float spacingFrac = 0.08f)
{
    return worldH * (firstFrac + static_cast<float>(index) * spacingFrac);
}

inline PausePanelLayout pausePanelLayout(float worldW, float worldH, int rowCount,
                                         float firstFrac = 0.40f, float spacingFrac = 0.08f)
{
    constexpr float kTitleFrac = 0.25f;
    constexpr float kInstrFrac = 0.68f;
    constexpr float kInstrFont = 14.f;
    constexpr float kRowHalf = 20.f;      // covers a size-24 line with room to spare
    constexpr float kPadY = 30.f;
    constexpr float kPanelW = 380.f;

    PausePanelLayout L;
    L.rowCount = rowCount;
    L.titleY = worldH * kTitleFrac;
    L.firstRowY = worldH * firstFrac;
    L.rowSpacing = worldH * spacingFrac;
    L.rowHalfHeight = kRowHalf;
    L.instrY = worldH * kInstrFrac;
    L.instrHeight = kInstrFont;

    // Panel spans title top -> instruction bottom, plus padding, and is wide enough for the longest row.
    const float top = L.titleY - kPadY;
    const float bottom = L.instrY + L.instrHeight + kPadY;
    L.panel = sf::Rect<float>(sf::Vector2f(worldW / 2.f - kPanelW / 2.f, top),
                              sf::Vector2f(kPanelW, bottom - top));
    return L;
}

// ---------------------------------------------------------------------------
// U3 -- the two screens that did not reflow
// ---------------------------------------------------------------------------

// A vertical list that must fit between its header and its footer hint at ANY world size.
struct ListLayout
{
    float titleY = 0.f;
    float startRowY = 0.f;
    float rowHeight = 0.f;
    float footerY = 0.f;
    int visibleRows = 0;  // rows that fit above the footer; the renderer draws at most this many
    bool fits = true;     // rowCount <= visibleRows

    // C2c -- the horizontal block the list draws into. Both default to 0 so every existing consumer
    // (achievementListLayout and its callers) keeps compiling and keeps its values; a layout that owns
    // its x sets them from the widest row, never from a hard-coded pixel offset.
    float leftX = 0.f;      // the ONE left x every row's text starts at (left-aligned, not per-row centred)
    float blockWidth = 0.f; // the widest row's total width: marker + label column + gap + value column
};

// The breathing room both list layouts promise between the LAST drawn row and their footer line.
// Namespace-scope so the on-screen harness can assert the MEASURED gap honours the promise, rather than
// only that it is non-negative (U3's defect was the footer landing *inside* the list).
inline constexpr float kListFooterGap = 12.f;

// Achievements list. Previously: y = 96 fixed, rowH = 60 fixed, footer at window-pixel h-28 -- the same screen
// reading two different spaces, so at a squashed world the footer landed in the middle of the list (12 rows of
// 60px from y=96 run to 816 while the footer sat at 532). Row height is now derived from the space between
// header and footer, clamped to a readable band, and the renderer clips to visibleRows so overlap is
// impossible by construction.
inline ListLayout achievementListLayout(float worldW, float worldH, int rowCount)
{
    constexpr float kTitleY = 40.f;
    constexpr float kHeaderBottom = 96.f;  // top of the first row
    constexpr float kFooterFromBottom = 28.f;
    constexpr float kMaxRowH = 60.f;       // the original spacing, kept as the upper bound
    constexpr float kMinRowH = 26.f;       // below this a name + description line stops being readable

    ListLayout L;
    L.titleY = kTitleY;
    L.footerY = worldH - kFooterFromBottom;
    L.startRowY = kHeaderBottom;

    const float available = L.footerY - kListFooterGap - kHeaderBottom;
    const int n = std::max(0, rowCount);

    float rowH = (n > 0) ? available / static_cast<float>(n) : kMaxRowH;
    rowH = std::min(kMaxRowH, std::max(kMinRowH, rowH));
    L.rowHeight = rowH;

    L.visibleRows = (rowH > 0.f) ? static_cast<int>(available / rowH) : 0;
    L.fits = (n <= L.visibleRows);
    return L;
}

// ---------------------------------------------------------------------------
// C2b (critiques.MD:9) -- the Achievements screen's two SECTIONS.
//
// The challenges block used to be squeezed into whatever sliver remained between
// the last achievement row and the footer, at a 13 window-pixel floor -- a number
// on a 1600x900 world, so it was neither roomy nor legible once the window was
// resized. The fix is structural: BOTH sections get the WHOLE list band, and the
// row pitch is derived from that band with a floor stated in WORLD units (26),
// not pixels. The two sections are STATE inside AppMode::Achievements -- one
// screen, two views, no new AppMode value (AppMode is append-only and untouched
// here).
//
// This is the pure half: no SFML runtime type, no window, no font, so a test
// asserts the no-overlap invariant at 1280x720 AND 1024x640 -- never at 1600x900,
// where window pixels and world units coincide and a pixel bug hides.
//
// Hard rule: the Achievements view's geometry MUST equal the list above verbatim
// at EVERY size, so the function below CALLS it rather than re-deriving from a
// design-size fraction -- the `ach` dump rows, tests/test_layout_dump.cpp and
// check_u3_u11.py read that geometry at 900x560 and 420x300.
// ---------------------------------------------------------------------------

// The two views of the one Achievements screen.
enum class AchievementsSection
{
    Achievements = 0,
    Challenges = 1
};

// The readable floor and the ceiling, in WORLD units. The floor replaces the
// renderer's `constexpr float kMinChallengeLine = 13.f`, which was a window-pixel
// number on a 1600x900 world -- half of this floor, and meaningless at any other
// size. The ceiling is the pitch the list above already caps itself at.
inline constexpr float kAchievementsMinLineHeight = 26.f;
inline constexpr float kAchievementsMaxLineHeight = 60.f;

// The two-value cycle the switcher drives: Left/Right (and Tab, for keyboard
// users) moves between the sections. Kept as two named steps rather than one
// shared helper so a future three-value section list does not silently alias
// prev into next.
inline AchievementsSection nextAchievementsSection(AchievementsSection section)
{
    return (section == AchievementsSection::Achievements) ? AchievementsSection::Challenges
                                                          : AchievementsSection::Achievements;
}

inline AchievementsSection prevAchievementsSection(AchievementsSection section)
{
    // Two values only, so prev and next are the same step today -- kept separate
    // so widening the enum cannot make a backwards step mean forwards.
    return (section == AchievementsSection::Achievements) ? AchievementsSection::Challenges
                                                          : AchievementsSection::Achievements;
}

// The section's on-screen label. ASCII only -- it goes straight into sf::Text,
// and the label test asserts isSfmlSafeAscii() on both halves.
inline const char *achievementsSectionLabel(AchievementsSection section)
{
    return (section == AchievementsSection::Achievements) ? "Achievements" : "Challenges";
}

// The band one section is drawn into, plus the row grid inside it. Every y is
// whatever the list above says, every x a fraction of worldW -- never a window
// pixel, never a `cx - 224.f` literal.
struct AchievementsLayout
{
    float titleY = 0.f;
    float startRowY = 0.f;
    float footerY = 0.f;
    float rowHeight = 0.f;
    float bandTop = 0.f;    // the section owns the WHOLE list band
    float bandBottom = 0.f; // footerY - kListFooterGap
    float listHeight = 0.f; // bandBottom - bandTop
    float leftX = 0.f;      // the marker column
    float nameX = 0.f;      // the name / description column
    int visibleRows = 0;    // the clip the renderer obeys
    bool fits = true;       // rowCount <= visibleRows
};

// The one layout BOTH the draw code and the tests read (milestone 3: one source
// of truth). The section argument decides what is drawn into the band, never how
// big the band is -- both views own the whole of it, which is the room the
// operator asked for.
inline AchievementsLayout achievementsLayout(float worldW, float worldH, int rowCount,
                                             AchievementsSection section)
{
    // The Achievements view IS the list above -- call it, do not re-derive it,
    // or the `ach` dump, tests/test_layout_dump.cpp and check_u3_u11.py start
    // lying at 900x560 / 420x300.
    const ListLayout base = achievementListLayout(worldW, worldH, rowCount);

    AchievementsLayout L;
    L.titleY = base.titleY;
    L.startRowY = base.startRowY;
    L.footerY = base.footerY;
    L.rowHeight = base.rowHeight;
    L.visibleRows = base.visibleRows;
    L.fits = base.fits;

    // The marker and name columns as fractions of the world. At the 1600-wide
    // design size these are exactly the columns the screen has always drawn at
    // (cx - 224 and cx - 184), which is why no window-pixel literal survives in
    // the renderer.
    constexpr float kDesignWorldWidth = 1600.f;
    L.leftX = 576.f * worldW / kDesignWorldWidth;
    L.nameX = 616.f * worldW / kDesignWorldWidth;

    // Both sections own the whole band -- that IS the room. The section argument
    // does not shrink it; it decides what is drawn into it.
    L.bandTop = L.startRowY;
    L.bandBottom = L.footerY - kListFooterGap;
    L.listHeight = L.bandBottom - L.bandTop;

    const float available = L.listHeight > 0.f ? L.listHeight : 0.f;
    const int n = std::max(0, rowCount);

    // The Challenges view re-derives its pitch from the WHOLE band with the
    // world-unit floor above -- four rows no longer sit at the list's pitch
    // because the list happens to be twelve deep. The Achievements view keeps
    // the list's own pitch, which is the same clamp over the same band, so the
    // two views agree by construction rather than by coincidence.
    if (section == AchievementsSection::Challenges)
    {
        float rowH = (n > 0) ? available / static_cast<float>(n) : kAchievementsMaxLineHeight;
        rowH = std::min(kAchievementsMaxLineHeight, std::max(kAchievementsMinLineHeight, rowH));
        L.rowHeight = rowH;
        L.visibleRows = (rowH > 0.f) ? static_cast<int>(available / rowH) : 0;
        L.fits = (n <= L.visibleRows);
    }
    return L;
}

// ---------------------------------------------------------------------------
// C2c -- the rules block's width table
// ---------------------------------------------------------------------------
//
// The rules rows are drawn as ONE string, "  <label>   <value>", at 24 pt, so the block's width is the
// widest row's width. These numbers are MEASURED from assets/fonts/noto/NotoSans-Regular.ttf at 24 pt
// (advance * size / unitsPerEm), NOT estimated from a character count (that is off by ~10%). They are a
// table keyed to the 7 shipped labels/values: if a future round adds a longer label or value, re-measure
// it from the font -- the centring will drift otherwise.

// The two-space marker column ("  " unselected, "> " selected) at 24 pt.
inline constexpr float kRulesMarkerWidth = 12.5f;
// The three-space gap between the label column and the value column at 24 pt.
inline constexpr float kRulesLabelValueGap = 18.7f;

// The widest shipped label is "Double After Split" (18 glyphs) at 24 pt.
// D8c: the literal was 198.5, a hand measurement that went stale -- the shipped noto font's
// advance sum for that string at 24 pt is 200, so the widest label overflowed its own column
// by 1.5 units at every world size. The value is now the measured advance plus a 0.5 margin;
// the guard's width case (tests/test_text_overlap_guard.cpp, [Layout][overlap][width]) is what
// measures it, so the number cannot silently drift again.
inline float rulesLabelColumnWidth(int rowCount)
{
    (rowCount);
    return 200.5f;
}

// The widest value the panel can EVER draw is the flipped form "Dealer stands on soft 17" (26 glyphs) at 24
// pt; the unflipped "Dealer hits soft 17 (H17)" is narrower, so the honest column width is the flipped one --
// centring on the narrower value would leave the block visibly off-centre when the rule is toggled.
// D8c: 273.6 was the same stale hand measurement (the advance sum is 277); measured plus margin.
inline float rulesValueColumnWidth(int rowCount)
{
    (rowCount);
    return 277.5f;
}

// One row's full width: marker + label column + gap + value column (503.3 world units for the shipped table).
inline float rulesBlockWidth(int rowCount)
{
    const int n = std::max(0, rowCount);
    if (n == 0)
        return 0.f;
    return kRulesMarkerWidth + rulesLabelColumnWidth(n) + kRulesLabelValueGap + rulesValueColumnWidth(n);
}

// Custom Game Rules panel. Previously: startY = h*0.30 (fractional) with spacing = 46 fixed and the instruction
// line at h*0.78 -- at a squashed world the instruction line landed inside the last rule row (rows ran to 444
// while the instruction sat at 436.8). Spacing is now derived from the space between the first row and footer.
// C2c: the block's x is derived from the WIDEST ROW (widest label + widest value, measured from the shipped
// font at 24 pt), never a fixed fraction of the world, so the block's centre lands on worldW/2 while every
// row's text stays left-aligned at one shared x.
inline ListLayout gameRulesLayout(float worldW, float worldH, int rowCount)
{
    constexpr float kTitleFrac = 0.12f;
    constexpr float kStartFrac = 0.22f;
    constexpr float kFooterFrac = 0.86f;
    constexpr float kMaxSpacing = 46.f;  // the original spacing, kept as the upper bound
    constexpr float kMinSpacing = 22.f;

    ListLayout L;
    L.titleY = worldH * kTitleFrac;
    L.startRowY = worldH * kStartFrac;
    L.footerY = worldH * kFooterFrac;

    const float available = L.footerY - kListFooterGap - L.startRowY;
    const int n = std::max(0, rowCount);

    // C2c -- the block's width comes from the widest row and its left edge is derived from that width, so
    // the block's centre is the world's centre. No hard-coded pixel offset: this is a function of worldW.
    L.blockWidth = rulesBlockWidth(n);
    L.leftX = worldW * 0.5f - 0.5f * L.blockWidth;

    float spacing = (n > 0) ? available / static_cast<float>(n) : kMaxSpacing;
    spacing = std::min(kMaxSpacing, std::max(kMinSpacing, spacing));
    L.rowHeight = spacing;

    L.visibleRows = (spacing > 0.f) ? static_cast<int>(available / spacing) : 0;
    L.fits = (n <= L.visibleRows);
    return L;
}

// ---------------------------------------------------------------------------
// U6 -- card fan overlap and hand-total legibility
// ---------------------------------------------------------------------------

// Horizontal/vertical step between successive cards of one hand. It used to be 16px on a 64px card, so a third
// card showed only a quarter of itself and a fourth less; 34px leaves just over half of every card visible.
inline constexpr float kCardFanStep = 34.f;

// Full width of an n-card fan (left edge of card 0 to right edge of the last card).
inline float cardFanWidth(int cardCount)
{
    if (cardCount <= 0)
        return 0.f;
    return static_cast<float>(cardCount - 1) * kCardFanStep + static_cast<float>(Constants::CARD_WIDTH);
}

// Left-edge shift that keeps an n-card fan centred on the seat's anchor, so a long fan grows symmetrically
// instead of fanning right into the neighbour. Exactly -(n-1)*step/2, which lands the fan's centre on the
// anchor's centre.
inline float cardFanCenterShift(int cardCount)
{
    if (cardCount <= 1)
        return 0.f;
    return -0.5f * kCardFanStep * static_cast<float>(cardCount - 1);
}

// Dark backing pill behind a hand total, centred on (cx, cy) and sized from the number's own text bounds.
// Totals used to be bare white 16pt straight on the green felt arc, which is the lowest-contrast placement
// in the game.
inline sf::Rect<float> totalPillRect(float cx, float cy, float textWidth, float textHeight)
{
    constexpr float kPadX = 8.f;
    constexpr float kPadY = 4.f;
    const float w = textWidth + 2.f * kPadX;
    const float h = textHeight + 2.f * kPadY;
    return sf::Rect<float>(sf::Vector2f(cx - w / 2.f, cy - h / 2.f), sf::Vector2f(w, h));
}

// ---------------------------------------------------------------------------
// Shared rect predicates, used by the layout tests to assert "no overlap" / "stays inside".
// ---------------------------------------------------------------------------
inline bool rectsOverlap(const sf::Rect<float> &a, const sf::Rect<float> &b)
{
    const float aR = a.position.x + a.size.x;
    const float aB = a.position.y + a.size.y;
    const float bR = b.position.x + b.size.x;
    const float bB = b.position.y + b.size.y;
    return a.position.x < bR && b.position.x < aR && a.position.y < bB && b.position.y < aB;
}

// True when `inner` lies completely inside `outer` (with `tolerance` of slack).
inline bool rectInside(const sf::Rect<float> &inner, const sf::Rect<float> &outer, float tolerance = 0.5f)
{
    const float iR = inner.position.x + inner.size.x;
    const float iB = inner.position.y + inner.size.y;
    const float oR = outer.position.x + outer.size.x;
    const float oB = outer.position.y + outer.size.y;
    return inner.position.x >= outer.position.x - tolerance &&
           inner.position.y >= outer.position.y - tolerance &&
           iR <= oR + tolerance && iB <= oB + tolerance;
}

// A row's drawn rect, for overlap assertions: centred on (worldCx, centreY), `width` wide, `halfHeight` tall
// above and below the centre.
inline sf::Rect<float> rowRect(float worldCx, float centreY, float width, float halfHeight)
{
    return sf::Rect<float>(sf::Vector2f(worldCx - width / 2.f, centreY - halfHeight),
                           sf::Vector2f(width, 2.f * halfHeight));
}

// ---------------------------------------------------------------------------
// C1a -- the Leaks tab's panel geometry
// ---------------------------------------------------------------------------

// The line box of the panel's 15 pt row font: the floor every ranked row's pitch
// must clear, so a row can never be drawn over its neighbour. The old draw site
// used h*0.045, which at 1024x640 is 28.8 world units and SHRINKS with the row
// count -- a pitch that is a fraction of the window is a pitch that eventually
// touches the row below it.
inline constexpr float kLeakRowMinPitch = 22.f;

// The line boxes of the panel's other strings, in the same world units. These are
// MEASURED, not guessed: the app's own font (assets/fonts/noto/NotoSans-Regular.ttf)
// has ascent 1069 / descent -293 on a 1000-unit em, so its line box is 1.362 * pt --
// 40.9 at the 30 pt title, 30.0 at the 22 pt headline, 20.5 at the 15 pt rows. Each
// constant is that line box rounded UP, so a band always contains the glyphs it owns.
inline constexpr float kLeakTitleHeight = 41.f;
inline constexpr float kLeakHeadlineHeight = 30.f;
inline constexpr float kLeakLineHeight = 21.f;

// The one line the panel adds when it has to cut the list: "+ N smaller leaks
// not shown". It owns a band of its own, so it cannot land on the last row.
inline constexpr float kLeakOverflowHeight = 18.f;

// The breathing room the panel promises between its last drawn ink and the
// footer hint -- the same promise the list screens make with kListFooterGap.
inline constexpr float kLeakFooterGap = 12.f;

// ---- D8a: the dashboard's own title, derived from the section title -----------------
//
// The Statistics dashboard draws TWO centred strings in the top band: its own
// "STATISTICS DASHBOARD" and the active tab's section title ("LEAK REPORT" /
// "HAND EXTREMES" / "CAREER OVERVIEW"). The dashboard title used to be a 34 pt literal
// at 0.08*worldH, which put its measured box (72..118 at 900) ON TOP of the section
// title's box (91..132) -- the text-on-text the operator saw. A fraction cannot fix
// that: at 900x560 the section title's top is 0.16*560 - 41 - 12 = 36.6, so NOTHING
// 34 pt tall (line box 46.3) fits above it. The size and the y are therefore derived
// from the section title, from one function, so the two can never drift into each other.
//
// 22 pt is the largest size whose measured line box (22 * 1.362 = 29.96, rounded up)
// clears the section title at every asserted world size, including 900x560.
inline constexpr unsigned kStatsDashboardTitlePt = 22u;
inline constexpr float kStatsDashboardTitleLineBox = 30.f;

// The row panels' (Leaks / Hands / Overview) centred section title, ABOVE the tab bar at
// every size. ONE function so leakLayout / handsLayout / overviewLayout, the layout dump
// and the overlap guard all resolve the same top -- the value is byte-identical to the
// formula those three layouts used before (max(0.06*h, 0.16*h - kLeakTitleHeight -
// kLeakFooterGap)), so the Hands tab's visibleRows and the asserted invariants are
// untouched; only the dashboard title moves.
inline float statsSectionTitleY(float worldH)
{
    return std::max(worldH * 0.06f,
                    worldH * 0.16f - kLeakTitleHeight - kLeakFooterGap);
}

// D8c: the Statistics tab bar's underline sat at `tabTop + getLocalBounds().height + 4`,
// and getLocalBounds() HUGS THE GLYPHS -- for a label with no descender ("Hands",
// "Overview", "Profits") the height is the cap height (~14 at 20 pt) while the real line
// box is 1.362 * pt = 27.24. The bar therefore landed INSIDE the text and the inactive
// tabs read as struck-through; the vision pass scored the same defect three times, once
// per tab it happened to look at. The bar goes below the MEASURED line box -- the same
// basis the overlap guard measures with (include/TextOverlapGuard.hpp:8, and the ascent
// 1069 / descent -293 em at :545-548), rounded UP so the band contains the glyphs it owns.
inline constexpr float kStatsTabLineBox20 = 28.f;  // 1.362 * 20 = 27.24
inline constexpr float kStatsTabLineBox24 = 33.f;  // 1.362 * 24 = 32.69 (the active tab)
inline constexpr float kStatsTabUnderlineGap = 6.f;

// The dashboard title's top: the section title's top minus one gap minus its own line
// box, floored at the world's top edge. At 900x560 the floor binds (the title sits at
// y=0 with 6.6 units of clearance to the section title); at every larger size the
// derivation binds and the gap is the full kLeakFooterGap.
inline float statsDashboardTitleY(float worldH)
{
    return std::max(0.f, statsSectionTitleY(worldH) - kLeakFooterGap - kStatsDashboardTitleLineBox);
}

// The panel's fractions. Every one is a fraction of the WORLD rect, and the
// header stack starts BELOW the tab bar (tabTop = h*0.16 plus a 0.035*h
// underline), which is the collision the hand-placed 0.155 / 0.185 / 0.225
// stack had at every size.
struct LeakPanelLayout
{
    float titleY = 0.f;         // top of the centred panel title
    float titleHeight = 0.f;    // its line box
    float modeLineY = 0.f;      // the "Regular shoes only" line
    float honestyY = 0.f;       // the "EVs are infinite-deck" line
    float headlineY = 0.f;      // the "You donated $N" line
    float headlineHeight = 0.f;
    float rowBandTop = 0.f;     // top of the ranked-row band
    float rowBandBottom = 0.f;  // bottom of it -- the last row may not pass this
    float startRowY = 0.f;      // top of the first ranked row
    float rowPitch = 0.f;       // >= kLeakRowMinPitch at every size
    int visibleRows = 0;        // rows that fit; the renderer draws at most this many
    bool fits = true;           // rowCount <= visibleRows
    float overflowY = 0.f;      // the "+ N smaller leaks not shown" line
    float rowBandLeft = 0.f;    // the panel's left text column
    float rowBandWidth = 0.f;   // the band a row may draw into -- truncation bound
};

// One band per string the panel owns, at ANY world size. The shape is exactly
// ListLayout's (:199-242): the pitch is derived from the space between the
// header stack and the overflow line, clamped to a readable floor, and the
// renderer clips to visibleRows so overlap is impossible by construction.
inline LeakPanelLayout leakLayout(float worldW, float worldH, int rowCount)
{
    constexpr float kHeaderTopFrac = 0.215f;   // below the tab bar at every size
    constexpr float kHeaderLinePitch = 26.f;   // the 15 pt header lines' own pitch
    constexpr float kRowsTopFrac = 0.32f;
    constexpr float kRowsBottomFrac = 0.88f;
    constexpr float kTextLeftFrac = 0.16f;     // the draw site's cx - w*0.34
    constexpr float kTextWidthFrac = 0.68f;

    LeakPanelLayout L;
    L.titleHeight = kLeakTitleHeight;

    const float tabBarTop = worldH * 0.16f;
    const float tabBarBottom = tabBarTop + worldH * 0.035f;
    // The title sits ABOVE the tab bar at every size, so its y is derived from the
    // bar rather than authored as a fraction: a fraction clears the bar at 900 and
    // lands inside it at 640, which is the same defect class as the header stack.
    // The title sits ABOVE the tab bar at every size, so its y is derived from the
    // bar rather than authored as a fraction: a fraction clears the bar at 900 and
    // lands inside it at 640, which is the same defect class as the header stack.
    // D8a: the collision with the dashboard title is fixed at the dashboard title
    // (src/StatsDashboard.cpp:1615, derived from statsSectionTitleY), NOT here -- moving
    // this title below the bar over-consumes the top region at 900x560 and drops
    // visibleRows below 12 (tests/test_stats_batching.cpp:467).
    L.titleY = statsSectionTitleY(worldH);

    L.modeLineY = std::max(worldH * kHeaderTopFrac, tabBarBottom + kLeakLineHeight);
    L.honestyY = L.modeLineY + kHeaderLinePitch;
    L.headlineY = L.honestyY + kHeaderLinePitch;
    L.headlineHeight = kLeakHeadlineHeight;

    L.rowBandTop = worldH * kRowsTopFrac;
    L.rowBandBottom = std::min(worldH * kRowsBottomFrac,
                               worldH - 24.f - kLeakFooterGap - kLeakOverflowHeight);

    L.rowBandLeft = worldW * kTextLeftFrac;
    L.rowBandWidth = worldW * kTextWidthFrac;

    const float available = std::max(0.f, L.rowBandBottom - L.rowBandTop);
    const int n = std::max(0, rowCount);

    L.startRowY = std::max(L.rowBandTop, L.headlineY + L.headlineHeight + kLeakLineHeight);

    if (n == 0 || available <= 0.f || L.startRowY >= L.rowBandBottom)
    {
        L.rowPitch = kLeakRowMinPitch;
        L.visibleRows = 0;
        L.fits = (n == 0);
    }
    else
    {
        const float space = L.rowBandBottom - L.startRowY;
        float pitch = std::max(kLeakRowMinPitch, space / static_cast<float>(n));
        pitch = std::min(pitch, space);
        L.rowPitch = pitch;
        L.visibleRows = std::max(1, static_cast<int>(space / pitch + 0.0001f));
        L.fits = (n <= L.visibleRows);
    }

    L.overflowY = L.rowBandBottom + kLeakFooterGap;
    return L;
}

// The visible cut marker. Three ASCII periods: a typographic ellipsis decodes to
// tofu (see isSfmlSafeAscii above), and a row that is silently cut with no marker
// reads as a complete row that happens to be wrong.
inline const char *leakTruncationMarker() { return "..."; }

// Cut a row to the band it is drawn into, appending the marker when it is cut.
// The bound is a per-glyph ADVANCE in world units for the panel's 15 pt font:
// The WORST-CASE per-glyph advance of the app's own font (assets/fonts/noto/
// NotoSans-Regular.ttf) at the panel's 15 pt: measured with fontTools over the
// whole ASCII range -- the widest advance is 'm' at 14.03 world units -- so a
// row this says fits really does fit, at ANY ASCII content, and a row it cuts
// is one that would otherwise be drawn over its neighbour. A worst-case bound
// is what keeps the guarantee honest; the marker is what makes the cut visible.
inline constexpr float kLeakGlyphAdvance = 15.0f;

inline std::string truncateLeakRow(const std::string& row, float bandWidthWorld)
{
    const std::string marker = leakTruncationMarker();

    if (bandWidthWorld <= 0.f)
        return marker;

    const float perGlyph = kLeakGlyphAdvance;
    const std::size_t capacity = static_cast<std::size_t>(bandWidthWorld / perGlyph);
    if (row.size() <= capacity)
        return row;

    const std::size_t keep = (capacity > marker.size()) ? capacity - marker.size() : 0u;
    return row.substr(0, keep) + marker;
}

// ---------------------------------------------------------------------------
// C2a -- the Simulation Lab's results-screen geometry, in WORLD UNITS
// ---------------------------------------------------------------------------

// The Lab's results rows are drawn at simlab::kResultRowFontPt (14 pt) and the
// renderer draws them at that size SCALED by worldH / kDesignWorldHeight -- a
// font that does NOT shrink with the world. The shipped table spread the rows
// across a band that IS a fraction of the world (0.60-0.90), so the pitch is
// (0.90-0.60)/11 * worldH: 24.5 at 900, 19.6 at 720, 14.0 at 640. A pitch that
// is a fraction of the window is a pitch that eventually touches the row below
// it -- the same defect class as the Leaks panel's h*0.045 row. The floor below
// is the measured line box of the font the rows are drawn at, so the strings
// stay readable at 1280x720 and 1024x640, not only at 1600x900.

// The line box of the Lab's 14 pt result rows: the app's own font (assets/fonts/
// noto/NotoSans-Regular.ttf) has ascent 1069 / descent -293 on a 1000-unit em,
// so its line box is 1.362 * pt -- 19.07 at 14 pt, rounded UP so a band always
// contains the glyphs it owns.
inline constexpr float kSimLabRowLineHeight = 20.f;

// The line box of the Lab's 22 pt seed line (29.96 rounded up).
inline constexpr float kSimLabSeedLineHeight = 30.f;

// The line box of the Lab's 30 pt results header (40.86 rounded up).
inline constexpr float kSimLabHeaderLineHeight = 41.f;

// The line box of the Lab's 14 pt footer hint -- the same 20 as a row's.
inline constexpr float kSimLabFooterLineHeight = 20.f;

// The pitch floor every result row's spacing must clear: the row's line box plus
// the surface's own clearance (simlab::kResultRowClearance), in world units.
inline constexpr float kSimLabRowMinPitch = 22.f;

// The surface's own clearance between two rows' line boxes, mirrored here so the
// model can derive a pair's pitch from the two boxes rather than from the floor
// above: the pitch is 0.5 * (own + next) + this, so 22 between two 14 pt rows
// (boxes of 20) and 28 across a seed pair (a box of 32). A smaller window cannot
// outrun it because it is a world-unit box, not a fraction.
inline constexpr float kSimLabRowClearance = 2.f;

// The breathing room the screen promises between its last drawn row and the
// footer hint -- the same promise the list screens make with kListFooterGap.
inline constexpr float kSimLabFooterGap = 12.f;

// The gap the plot frame keeps from the header stack above it and from the row
// block below it. The frame gets whatever space is left between the two, so a
// row can never walk into the curve and the curve cannot be squeezed to zero.
inline constexpr float kSimLabPlotGap = 12.f;

// The plot frame's floor, in world units. The row block's cost is a fixed number
// of world units, so the frame is what is left over between the header stack and
// the block -- and at 1024x640 the leftover is 27 units once the 12 rows keep
// their floor. The frame is never allowed below this, because a squeezed plot is
// not a result either: the rows are what the operator asked to be readable, so
// they get their room and the frame takes the rest.
inline constexpr float kSimLabPlotMinHeight = 24.f;

// D2b -- the plot's minimum is a NAMED rule the layout must honour, not the row
// block's leftover. The defect: the frame is what remains after a 12-row stack
// costs rowCount * kSimLabRowMinPitch world units, so at every window size the
// leftover lands on the 24-unit floor -- 0.027 of the world height at 1600x900,
// 0.033 at 1280x720, 0.038 at 1024x640, i.e. a band ~1:53 against its width.
// The operator asked for "more space", so the plot gets its minimum FIRST and the
// row block gets the rest.
//
// The fraction is of the WORLD height, never of a window pixel (the world-units
// rule this header enforces). The ratio floor below is what protects a wide /
// short view: at 16:9 the height fraction wins and the ratio lands ~0.21, so the
// ratio only binds on a letterboxed or non-16:9 window.
inline constexpr float kSimLabPlotMinHeightFrac = 0.30f;

// The plot's height:width floor -- 1:6.
inline constexpr float kSimLabPlotMinRatio = 1.f / 6.f;

// D2b -- the results rows are laid out in TWO COLUMNS. The Lab emits 12 rows and
// the row table is append-only, so the answer to "12 rows plus a real plot cannot
// both fit" is neither a scroll (no scroll state to own), nor a font shrink (the
// font is what makes them readable), nor a dropped row: a column split is layout,
// not data, so the keys and their order stay exactly as they are.
inline constexpr int kSimLabRowColumns = 2;

// The per-glyph ADVANCE for the Lab's 14 pt result rows, in design units: derived
// from the measured worst-case advance above -- that constant is 0.625 em per
// glyph, so the Lab's 14 pt row is 8.75 design units per glyph. This is what
// makes a row's measured text box real rather than guessed.
inline constexpr float kSimLabGlyphAdvance = 8.75f;

// The longest shipped result string -- the `variance` row's label plus the
// separator plus a percent-to-percent value. The 3-argument form of the model
// bounds EVERY row by this authored length, so a band that clears the worst case
// clears any string the screen can draw.
inline constexpr int kSimLabLongestRowGlyphs = 56;

// A row's measured text width in world units at a given world height: the font is
// drawn at kResultRowFontPt SCALED by worldH / kDesignWorldHeight, so the advance
// scales on the same basis and the box the test asserts is the box the screen draws.
inline float simLabRowTextWidth(const std::string& text, float worldH)
{
    return static_cast<float>(text.size()) * kSimLabGlyphAdvance * worldH / kDesignWorldHeight;
}

// The Lab's own fractions -- every one a fraction of the WORLD rect.
struct SimLabResultsLayout
{
    float headerY = 0.f;          // centre of the 30 pt results header
    float headerHeight = 0.f;
    float setupTopY = 0.f;        // centre of the first setup row (the Setup screen's block)
    float setupRowPitch = 0.f;    // the Setup screen's own row pitch
    float seedY = 0.f;            // centre of the 22 pt seed line
    float plotTop = 0.f;          // top of the plot frame
    float plotBottom = 0.f;       // bottom of it -- the first row may not pass this
    float rowBandTop = 0.f;       // top of the first row's band
    float rowBandBottom = 0.f;    // bottom of the last row's band
    float rowPitch = 0.f;         // the floor: >= kSimLabRowMinPitch at every size
    std::vector<float> rowHeights;// the measured line box each row owns (the seed line is 22 pt)
    std::vector<float> rowTops;   // per-row band tops, in draw order
    std::vector<float> rowCentres;// per-row centres, in draw order -- what the screen draws at
    std::vector<float> rowGaps;   // the gap to the NEXT row's top; every one >= rowPitch
    int visibleRows = 0;          // rows that fit; the renderer draws at most this many
    bool fits = true;             // rowCount <= visibleRows
    float footerY = 0.f;          // centre of the footer hint
    float textLeft = 0.f;
    float textWidth = 0.f;
    // D2b -- appended, never inserted: what the layout honoured rather than what is
    // left over. A row that cannot fit is REPORTED here, never dropped.
    float setupBandBottom = 0.f;  // bottom of the Setup screen's band (a different screen)
    float plotMinHeightFrac = 0.f;   // the fraction of the world height the plot honoured
    float plotHeight = 0.f;          // the plot's own height in world units
    float plotHeightRatio = 0.f;     // its height:width ratio
    int columns = 1;                 // the row block's column count (layout, not data)
    int rowsPerColumn = 0;
    std::vector<int> rowColumns;     // per-row column index, in the model's draw order
    std::vector<float> rowLefts;
    std::vector<float> rowRights;
    std::vector<float> rowCentresX;  // per-row x centre -- what the screen draws at
    int firstOverflowingRow = -1;    // a row whose measured width exceeds its column
    int collidingA = -1, collidingB = -1; // first per-column y collision, else first cross-column x collision
};

// One band per string the results screen owns, at ANY world size. The shape is
// leakLayout()'s (:397-451): the stack is solved from the footer hint UPWARD and
// nothing here reads a window pixel -- every position is a fraction of the world
// rect or a fixed world-unit line box.
//
// D2b changes the ORDER of the solve, not its basis: the plot asks for its NAMED
// minimum first and the row block gets what remains, because the old order gave
// the rows their cost and handed the plot the leftovers -- which is a 24-unit
// band at every window size. The rows are then laid out in columns so the block
// costs six rows' height rather than twelve, and each pair's pitch is the two
// measured line boxes plus the surface's clearance rather than a constant floor.
inline SimLabResultsLayout simLabResultsLayout(float worldW, float worldH, int rowCount,
                                               std::size_t worstCaseGlyphs);

inline SimLabResultsLayout simLabResultsLayout(float worldW, float worldH, int rowCount)
{
    return simLabResultsLayout(worldW, worldH, rowCount,
                               static_cast<std::size_t>(kSimLabLongestRowGlyphs));
}

inline SimLabResultsLayout simLabResultsLayout(float worldW, float worldH, int rowCount,
                                               std::size_t worstCaseGlyphs)
{
    constexpr float kFooterFrac = 0.92f;      // where the hint line is drawn
    constexpr float kHeaderFrac = 0.14f;      // the results header's own slot
    constexpr float kSetupFrac = 0.30f;       // the Setup screen's first row
    constexpr float kSetupRowPitch = 28.f;    // the Setup screen's authored pitch
    constexpr float kTextLeftFrac = 0.10f;
    constexpr float kTextWidthFrac = 0.80f;

    SimLabResultsLayout L;
    L.headerHeight = kSimLabHeaderLineHeight;
    L.textLeft = worldW * kTextLeftFrac;
    L.textWidth = worldW * kTextWidthFrac;

    L.headerY = worldH * kHeaderFrac;
    L.setupTopY = worldH * kSetupFrac;
    L.footerY = worldH * kFooterFrac;
    L.setupRowPitch = kSetupRowPitch * worldH / kDesignWorldHeight;

    const int n = std::max(0, rowCount);

    // The Setup screen's own band. It is a DIFFERENT screen, so the results stack
    // no longer reserves it -- but the model still reports where it ends, and the
    // surface's case still asserts a results row may not walk into it.
    L.setupBandBottom = L.setupTopY + 2.f * L.setupRowPitch + 0.5f * kSimLabRowLineHeight;

    // Each row's own band, in the order the screen draws them -- the measured LINE
    // BOX, not a pitch floor: a 14 pt row owns 20 units, the 22 pt seed line owns
    // 32. The gap between two neighbours is the surface's clearance (2), so a pair's
    // pitch is 0.5 * (own + next) + clearance -- 22 for two rows, 28 across a seed
    // pair -- and a smaller window cannot outrun a constant.
    L.rowHeights.reserve(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
        L.rowHeights.push_back((i == 1) ? kSimLabSeedLineHeight + 2.f : kSimLabRowLineHeight);

    // The stack is solved from the FOOTER upward: the hint line owns its band, the
    // rows keep a footer gap below it, and the block costs its measured world
    // units. The plot is placed FIRST (below), so a row can never walk into the
    // curve because the curve owns a named minimum rather than the leftovers.
    const float footerTop = L.footerY - 0.5f * kSimLabFooterLineHeight;
    L.rowBandBottom = footerTop - kSimLabFooterGap;

    // The results stack is bounded by the header's own bottom only -- the Setup
    // screen's rows are a different screen and must not be paid for twice.
    const float stackBottom = L.headerY + 0.5f * L.headerHeight;
    const float plotTop = std::max(worldH * 0.16f, stackBottom + kSimLabPlotGap);

    // THE NAMED MINIMUM. The plot asks for 0.30 of the world height, for enough
    // height to clear its 1:6 ratio floor against the width it is drawn across,
    // and never for less than the absolute 24-unit floor. It gets that much, and
    // the row block is what remains -- the opposite of the shipped model, where
    // the rows cost a fixed number of units and the plot was the remainder.
    const float plotMin = std::max({worldH * kSimLabPlotMinHeightFrac,
                                    (worldW * kTextWidthFrac) * kSimLabPlotMinRatio,
                                    kSimLabPlotMinHeight});
    L.plotTop = plotTop;
    L.plotBottom = L.plotTop + plotMin;
    L.plotMinHeightFrac = plotMin / worldH;
    L.plotHeight = plotMin;
    L.plotHeightRatio = plotMin / (worldW * kTextWidthFrac);
    L.rowBandTop = L.plotBottom + kSimLabPlotGap;
    const float room = std::max(0.f, L.rowBandBottom - L.rowBandTop);

    // The column split: the keys and their order never move, so the column index
    // is layout. A short list stays one column; the Lab's 12 rows become two.
    L.columns = (n > 6) ? kSimLabRowColumns : 1;
    L.rowsPerColumn = (n + L.columns - 1) / L.columns;
    L.rowColumns.reserve(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
        L.rowColumns.push_back((L.rowsPerColumn > 0) ? (i / L.rowsPerColumn) : 0);

    // The x: each column owns a slice of the text band, and a row is centred in
    // its column. The 3-argument form bounds every row by the authored worst-case
    // length, so a band that clears the worst case clears any string.
    const float colW = L.textWidth / static_cast<float>(L.columns);
    const std::string worstCase(worstCaseGlyphs, 'm');
    const float worstWidth = simLabRowTextWidth(worstCase, worldH);
    L.rowLefts.reserve(static_cast<std::size_t>(n));
    L.rowRights.reserve(static_cast<std::size_t>(n));
    L.rowCentresX.reserve(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
    {
        const float centre = L.textLeft + (static_cast<float>(L.rowColumns[i]) + 0.5f) * colW;
        const float half = 0.5f * std::min(worstWidth, colW);
        L.rowCentresX.push_back(centre);
        L.rowLefts.push_back(centre - half);
        L.rowRights.push_back(centre + half);
    }

    // Spread the leftover room over the rows of a column -- the cost of a column
    // is its own rows' boxes plus the clearances between them, so the widest
    // column decides how much room is left over.
    float minCost = 0.f;
    for (int c = 0; c < L.columns; ++c)
    {
        float columnCost = 0.f;
        int rows = 0;
        for (int i = 0; i < n; ++i)
        {
            if (L.rowColumns[i] != c)
                continue;
            columnCost += L.rowHeights[static_cast<std::size_t>(i)];
            if (rows > 0)
                columnCost += kSimLabRowClearance;
            ++rows;
        }
        minCost = std::max(minCost, columnCost);
    }
    float extra = 0.f;
    if (n > 0 && room > minCost)
        extra = (room - minCost) / static_cast<float>(L.rowsPerColumn);
    for (int i = 0; i < n; ++i)
        L.rowHeights[static_cast<std::size_t>(i)] += extra;

    L.rowTops.reserve(static_cast<std::size_t>(n));
    L.rowCentres.reserve(static_cast<std::size_t>(n));
    L.rowGaps.assign(static_cast<std::size_t>(n), 0.f);
    L.rowTops.assign(static_cast<std::size_t>(n), 0.f);
    L.rowCentres.assign(static_cast<std::size_t>(n), 0.f);

    // Each column is solved down from the top of the block, so adjacency is PER
    // COLUMN: the pair's pitch is the two measured boxes plus the clearance, and
    // a row in column 1 never sits under a row in column 2's y band by accident.
    float pitch = 0.f;
    float deepest = L.rowBandTop;
    for (int c = 0; c < L.columns; ++c)
    {
        float cursor = L.rowBandTop;
        int prev = -1;
        for (int i = 0; i < n; ++i)
        {
            if (L.rowColumns[i] != c)
                continue;
            if (prev >= 0)
            {
                const float own = L.rowHeights[static_cast<std::size_t>(prev)];
                const float next = L.rowHeights[static_cast<std::size_t>(i)];
                const float gap = kSimLabRowClearance;
                const float step = 0.5f * (own + gap + next);
                L.rowGaps[static_cast<std::size_t>(prev)] = gap;
                pitch = (pitch > 0.f) ? std::min(pitch, step) : step;
                cursor += gap;
            }
            L.rowTops[static_cast<std::size_t>(i)] = cursor;
            L.rowCentres[static_cast<std::size_t>(i)] =
                cursor + 0.5f * L.rowHeights[static_cast<std::size_t>(i)];
            cursor += L.rowHeights[static_cast<std::size_t>(i)];
            prev = i;
        }
        deepest = std::max(deepest, cursor);
    }
    L.rowPitch = (n > 1) ? pitch : kSimLabRowMinPitch;

    // The fit test: how many rows the room holds at the pitch the stack uses, and
    // whether the plot still has a band of its own -- a squeezed plot is not a
    // result either.
    const float used = deepest - L.rowBandTop;
    L.visibleRows = (L.rowPitch > 0.f)
                        ? std::max(0, static_cast<int>(room / L.rowPitch + 0.0001f))
                        : 0;
    L.fits = (L.rowsPerColumn <= L.visibleRows) && (used <= room + 0.5f) && (L.plotBottom > L.plotTop);

    // A row that cannot fit is REPORTED, never dropped: the first whose measured
    // width is wider than the column it was given.
    for (int i = 0; i < n; ++i)
    {
        if (L.rowRights[static_cast<std::size_t>(i)] -
                L.rowLefts[static_cast<std::size_t>(i)] > colW + 0.01f)
        {
            L.firstOverflowingRow = i;
            break;
        }
    }

    // The seed line's own centre -- the row block owns it, so the screen and the
    // test read the same y rather than a second one.
    L.seedY = (n > 1) ? L.rowCentres[1] : L.plotBottom + kSimLabPlotGap;
    return L;
}

// The text-aware form: the SAME model, then each band refined to the width of the
// string the screen actually draws at that row. The 3-argument form above bounds
// every row by the authored worst case, so the two forms agree on the geometry and
// differ only in how tight a band is. The collisions are REPORTED -- first a
// within-column y collision, then a cross-column x collision -- because a row that
// cannot fit is named, never dropped.
inline SimLabResultsLayout simLabResultsLayout(float worldW, float worldH,
                                               const std::vector<std::string>& rowTexts)
{
    SimLabResultsLayout L = simLabResultsLayout(worldW, worldH,
                                                static_cast<int>(rowTexts.size()));
    const int n = static_cast<int>(rowTexts.size());
    const float colW = (L.columns > 0) ? L.textWidth / static_cast<float>(L.columns) : L.textWidth;

    for (int i = 0; i < n && static_cast<std::size_t>(i) < L.rowCentresX.size(); ++i)
    {
        const float measured = simLabRowTextWidth(rowTexts[static_cast<std::size_t>(i)], worldH);
        const float half = 0.5f * std::min(measured, colW);
        L.rowLefts[static_cast<std::size_t>(i)] = L.rowCentresX[i] - half;
        L.rowRights[static_cast<std::size_t>(i)] = L.rowCentresX[i] + half;
        if (measured > colW + 0.01f && L.firstOverflowingRow < 0)
            L.firstOverflowingRow = i;
    }

    // First: two rows in the SAME column whose y bands intersect.
    for (int a = 0; a < n && L.collidingA < 0; ++a)
        for (int b = a + 1; b < n; ++b)
        {
            if (L.rowColumns[a] != L.rowColumns[b])
                continue;
            const float aTop = L.rowTops[static_cast<std::size_t>(a)];
            const float aBottom = aTop + L.rowHeights[static_cast<std::size_t>(a)];
            const float bTop = L.rowTops[static_cast<std::size_t>(b)];
            const float bBottom = bTop + L.rowHeights[static_cast<std::size_t>(b)];
            if (aTop < bBottom && bTop < aBottom)
            {
                L.collidingA = a;
                L.collidingB = b;
                break;
            }
        }

    // Then: a row in one column running under another column's label -- the y bands
    // intersect, so the x bands must not.
    if (L.collidingA < 0)
        for (int a = 0; a < n && L.collidingA < 0; ++a)
            for (int b = 0; b < n; ++b)
            {
                if (L.rowColumns[a] == L.rowColumns[b])
                    continue;
                const float aTop = L.rowTops[static_cast<std::size_t>(a)];
                const float aBottom = aTop + L.rowHeights[static_cast<std::size_t>(a)];
                const float bTop = L.rowTops[static_cast<std::size_t>(b)];
                const float bBottom = bTop + L.rowHeights[static_cast<std::size_t>(b)];
                if (!(aTop < bBottom && bTop < aBottom))
                    continue;
                if (L.rowRights[static_cast<std::size_t>(a)] > L.rowLefts[static_cast<std::size_t>(b)] &&
                    L.rowRights[static_cast<std::size_t>(b)] > L.rowLefts[static_cast<std::size_t>(a)])
                {
                    L.collidingA = a;
                    L.collidingB = b;
                    break;
                }
            }
    return L;
}

// ---------------------------------------------------------------------------
// C1c -- the Progress tab's panel geometry: one band per string the tab owns
// ---------------------------------------------------------------------------

// The line boxes of the Progress tab's own fonts, measured exactly as the Leaks
// panel's were: the app's font (assets/fonts/noto/NotoSans-Regular.ttf) has
// ascent 1069 / descent -293 on a 1000-unit em, so its line box is 1.362 * pt,
// rounded UP. 17 pt titles -> 24, 13 pt axis captions -> 18, 14 pt legend lines
// -> 20. A band that does not contain the glyphs it owns is the overlap the
// operator reported on the Leaks screen, one defect class.
inline constexpr float kProgressTitleHeight = 24.f;
inline constexpr float kProgressCaptionHeight = 18.f;
inline constexpr float kProgressLegendHeight = 20.f;

// The breathing room the panel promises between its last drawn ink and the
// footer hint -- the same promise the list screens make with kListFooterGap
// and the Leaks panel with kLeakFooterGap.
inline constexpr float kProgressFooterGap = 12.f;

// The tab bar's OWN height in world units, measured at the draw site
// (src/StatsDashboard.cpp): the active label is a 24 pt sf::Text, its underline
// sits at `tabTop + bounds.size.y + 4` and is 3 tall, so the bar's bottom is
// tabTop + ~47. The old model reserved worldH*0.035 -- 31.5 at 900, 19.6 at 560
// -- a FRACTION of a bar whose font size is FIXED. That is the same defect class
// this file names: a band that does not contain the glyphs it owns. The
// Progress title band started above the underline's real bottom, and the on-screen
// check measured gold from the bar inside the title band at 900x560.
inline constexpr float kProgressTabBarHeight = 48.f;

// The vertical whitespace each band keeps from its neighbour. A band that
// touches another reads as one block of text; the operator's complaint is that
// the tab's strings "overlap", so the gap is part of the contract, not a
// courtesy.
inline constexpr float kProgressBandGap = 6.f;

// The gap between the two charts' stacks. The two charts have different x
// axes (shoes vs rounds), so a reader must be able to tell where one ends and
// the other begins -- IDEAS #6's own note, "label them, or the pair reads as
// one continuous story".
inline constexpr float kProgressPanelGap = 14.f;

// The tab's pixel budget for the across-shoes chart. The layout needs the SAME
// constant the renderer buckets by (src/StatsDashboard.cpp's kPixelBudget) so
// the legend's line count -- one line for the strokes when the buckets are one
// shoe wide, two when they are not -- is derived, never guessed twice.
inline constexpr std::size_t kProgressPixelBudget = 240u;

// One chart's bands, at ANY world size. The stack is derived from the tab bar
// downward and from the footer hint upward, and the two plots are given the
// space left over -- so the bands cannot collide at any size, which is exactly
// what the hand-placed 0.28/0.55 and 0.66/0.90 fractions did at 900x560.
struct ProgressPanelLayout
{
    float titleY = 0.f;          // top of the chart's title line
    float titleHeight = 0.f;     // its line box
    float plotTop = 0.f;         // top of the plot rect the chart draws into
    float plotBottom = 0.f;      // bottom of it
    float captionY = 0.f;        // the "x: ... y: ..." axis line
    float captionHeight = 0.f;
    float legendY = 0.f;         // top of the legend block
    float legendHeight = 0.f;    // sized for the lines the tab actually draws
    int legendLines = 0;         // how many the tab draws at this selection
    float textLeft = 0.f;        // the tab's left text column
    float textWidth = 0.f;       // the band a string may draw into
    bool fits = true;            // every band is inside the world and disjoint
};

// The bands for ONE chart of the Progress tab: upperPanel = true is the
// across-shoes chart, false is the within-window one. Both calls see the same
// world rect, so the two stacks are consistent by construction -- the headless
// case asserts one against the other at 1280x800 and 900x560, and the on-screen
// check reads the same bands.
inline ProgressPanelLayout progressPanelLayout(float worldW, float worldH, bool upperPanel,
                                               int legendLines = 2)
{
    ProgressPanelLayout L;
    L.titleHeight = kProgressTitleHeight;
    L.captionHeight = kProgressCaptionHeight;
    L.legendLines = std::max(0, legendLines);

    // Below the tab bar at every size -- the same derivation leakLayout() uses,
    // because a fraction clears the bar at 900 and lands inside it at 640.
    const float tabBarTop = worldH * 0.16f;
    // The bar's height is the font's line box, NOT a fraction of the world: the
    // underline sits at tabTop + bounds.size.y + 4 and is 3 tall, so a fraction
    // reserves 19.6 world units at 560 for a bar that is ~47 tall -- the title
    // band then starts INSIDE the bar and the on-screen check reads the bar's
    // gold inside it. kProgressTabBarHeight is that measured height.
    const float tabBarBottom = tabBarTop + kProgressTabBarHeight;
    const float stackTop = tabBarBottom + kProgressBandGap;
    const float stackBottom = worldH - 24.f - kProgressFooterGap;   // above the hint line

    // The stack is solved for the WHOLE panel, both charts at once, so the two
    // calls can never disagree about where the other one sits. One panel's fixed
    // cost is its title line box + its caption line box + its legend lines + the
    // three gaps inside it (title->plot, plot->caption, caption->legend); the
    // space left over is split between the two plots. The previous version
    // reserved a trailing gap after the lower panel's legend, which is a gap
    // that belongs to nothing -- it made the lower stack 6 world units too tall
    // at every size, i.e. `fits` false at 1280x800 and 900x560.
    const float legendBudget = static_cast<float>(L.legendLines) * kProgressLegendHeight;
    const float panelFixed = kProgressTitleHeight + kProgressCaptionHeight + legendBudget +
                             3.0f * kProgressBandGap;
    const float span = stackBottom - stackTop;
    const float plotEach = (span - 2.0f * panelFixed - kProgressPanelGap) / 2.0f;

    // Both panels' bands, derived from the same span, in draw order.
    const float upperTitleY = stackTop;
    const float upperPlotTop = upperTitleY + kProgressTitleHeight + kProgressBandGap;
    const float upperPlotBottom = upperPlotTop + std::max(0.f, plotEach);
    const float upperCaptionY = upperPlotBottom + kProgressBandGap;
    const float upperLegendY = upperCaptionY + kProgressCaptionHeight + kProgressBandGap;
    const float upperLegendEnd = upperLegendY + legendBudget;
    const float lowerTitleY = upperLegendEnd + kProgressPanelGap;
    const float lowerPlotTop = lowerTitleY + kProgressTitleHeight + kProgressBandGap;
    const float lowerPlotBottom = lowerPlotTop + std::max(0.f, plotEach);
    const float lowerCaptionY = lowerPlotBottom + kProgressBandGap;
    const float lowerLegendY = lowerCaptionY + kProgressCaptionHeight + kProgressBandGap;

    L.titleY = upperPanel ? upperTitleY : lowerTitleY;
    L.plotTop = upperPanel ? upperPlotTop : lowerPlotTop;
    L.plotBottom = upperPanel ? upperPlotBottom : lowerPlotBottom;
    L.captionY = upperPanel ? upperCaptionY : lowerCaptionY;
    L.legendY = upperPanel ? upperLegendY : lowerLegendY;
    L.legendHeight = legendBudget;

    L.textLeft = worldW * 0.12f;
    L.textWidth = worldW * 0.76f;

    // The stack is solved so the lower panel's legend ends exactly AT stackBottom,
    // so the fit test is an equality in float arithmetic. The tolerance is the
    // accumulation error of that chain, not slack the panel may grow into -- the
    // real slack the lower panel has is the footer gap, asserted separately by the
    // headless case against worldH - 24.
    constexpr float kProgressFitTolerance = 0.5f;
    const float myLegendEnd = L.legendY + L.legendHeight;
    L.fits = plotEach > 0.f && myLegendEnd <= stackBottom + kProgressFitTolerance &&
             L.titleY >= 0.f && (upperPanel ? myLegendEnd <= lowerTitleY : true);
    return L;
}

// C1d -- the Hands and Overview tabs' row stacks. Same model as leakLayout()
// (:397), same reason: one band per string the panel owns, every y a fraction of
// the WORLD rect, a row pitch floored at the font's line box. The Overview list
// is now ~30 rows, so the old hand-placed `y += 34.f` cannot fit at 900x560 --
// a pitch that is a constant is a pitch that eventually touches the row below it.
//
// The tab bar's bottom is derived from kProgressTabBarHeight, the measured bar
// height, rather than a fraction of the world: the bar's font size is fixed, so a
// fraction reserves 19.6 world units at 560 for a bar that is ~47 tall, and the
// first row then lands inside the bar (the C1c defect class).
struct RowPanelLayout
{
    float titleY = 0.f;         // top of the centred panel title
    float titleHeight = 0.f;    // its line box
    float modeLineY = 0.f;      // the "which history this panel read" line
    float rowBandTop = 0.f;     // top of the ranked-row band
    float rowBandBottom = 0.f;  // bottom of it -- the last row may not pass this
    float startRowY = 0.f;      // top of the first row
    float rowPitch = 0.f;       // >= kLeakRowMinPitch at every size
    float rowHeight = 0.f;      // the line box a row owns
    int visibleRows = 0;        // rows that fit; the renderer draws at most this many
    bool fits = true;           // rowCount <= visibleRows
    float overflowY = 0.f;      // the "N rows not shown" line, in a band of its own
    float rowBandLeft = 0.f;    // the panel's left text column
    float rowBandWidth = 0.f;   // the band a row may draw into -- truncation bound
};

// The Hands tab's stack. rowCount is the number of rows handsRows() returned.
inline RowPanelLayout handsLayout(float worldW, float worldH, int rowCount)
{
    constexpr float kHeaderTopFrac = 0.215f;   // below the tab bar at every size
    constexpr float kRowsTopFrac = 0.32f;
    constexpr float kRowsBottomFrac = 0.88f;
    constexpr float kTextLeftFrac = 0.16f;
    constexpr float kTextWidthFrac = 0.68f;
    constexpr float kRowGap = 6.f;             // breathing room under the mode line

    RowPanelLayout L;
    L.titleHeight = kLeakTitleHeight;
    L.rowHeight = kLeakLineHeight;

    const float tabBarTop = worldH * 0.16f;
    const float tabBarBottom = tabBarTop + kProgressTabBarHeight;
    // D8a: the "HAND EXTREMES" / dashboard-title collision is fixed at the dashboard
    // title (src/StatsDashboard.cpp:1615), NOT here -- moving this title below the bar
    // over-consumes the top region at 900x560 and drops visibleRows below 12.
    L.titleY = statsSectionTitleY(worldH);
    L.modeLineY = std::max(worldH * kHeaderTopFrac, tabBarBottom + kLeakLineHeight);

    L.rowBandTop = worldH * kRowsTopFrac;
    L.rowBandBottom = std::min(worldH * kRowsBottomFrac,
                               worldH - 24.f - kLeakFooterGap - kLeakOverflowHeight);
    L.rowBandLeft = worldW * kTextLeftFrac;
    L.rowBandWidth = worldW * kTextWidthFrac;

    L.startRowY = std::max(L.rowBandTop, L.modeLineY + L.rowHeight + kRowGap);

    const int n = std::max(0, rowCount);
    if (n == 0 || L.startRowY >= L.rowBandBottom)
    {
        L.rowPitch = kLeakRowMinPitch;
        L.visibleRows = 0;
        L.fits = (n == 0);
    }
    else
    {
        const float space = L.rowBandBottom - L.startRowY;
        float pitch = std::max(kLeakRowMinPitch, space / static_cast<float>(n));
        pitch = std::min(pitch, space);
        L.rowPitch = pitch;
        L.visibleRows = std::max(1, static_cast<int>(space / pitch + 0.0001f));
        L.fits = (n <= L.visibleRows);
    }

    L.overflowY = L.rowBandBottom + kLeakFooterGap;
    return L;
}

// The Overview tab's stack. Same shape as handsLayout(): the list is long, so
// `fits` is the honest answer and the renderer clips to visibleRows and draws the
// overflow line -- an omitted row is a row the panel says it omitted, never a row
// that quietly vanished.
inline RowPanelLayout overviewLayout(float worldW, float worldH, int rowCount)
{
    constexpr float kHeaderTopFrac = 0.215f;
    constexpr float kRowsTopFrac = 0.32f;
    constexpr float kRowsBottomFrac = 0.88f;
    constexpr float kTextLeftFrac = 0.16f;
    constexpr float kTextWidthFrac = 0.68f;
    constexpr float kRowGap = 6.f;

    RowPanelLayout L;
    L.titleHeight = kLeakTitleHeight;
    L.rowHeight = kLeakLineHeight;

    const float tabBarTop = worldH * 0.16f;
    const float tabBarBottom = tabBarTop + kProgressTabBarHeight;
    // D8a: the "CAREER OVERVIEW" / dashboard-title collision is fixed at the dashboard
    // title (src/StatsDashboard.cpp:1615), NOT here -- moving this title below the bar
    // over-consumes the top region at 900x560 and drops visibleRows below 12.
    L.titleY = statsSectionTitleY(worldH);
    L.modeLineY = std::max(worldH * kHeaderTopFrac, tabBarBottom + kLeakLineHeight);

    L.rowBandTop = worldH * kRowsTopFrac;
    L.rowBandBottom = std::min(worldH * kRowsBottomFrac,
                               worldH - 24.f - kLeakFooterGap - kLeakOverflowHeight);
    L.rowBandLeft = worldW * kTextLeftFrac;
    L.rowBandWidth = worldW * kTextWidthFrac;

    L.startRowY = std::max(L.rowBandTop, L.modeLineY + L.rowHeight + kRowGap);

    const int n = std::max(0, rowCount);
    if (n == 0 || L.startRowY >= L.rowBandBottom)
    {
        L.rowPitch = kLeakRowMinPitch;
        L.visibleRows = 0;
        L.fits = (n == 0);
    }
    else
    {
        const float space = L.rowBandBottom - L.startRowY;
        float pitch = std::max(kLeakRowMinPitch, space / static_cast<float>(n));
        pitch = std::min(pitch, space);
        L.rowPitch = pitch;
        L.visibleRows = std::max(1, static_cast<int>(space / pitch + 0.0001f));
        L.fits = (n <= L.visibleRows);
    }

    L.overflowY = L.rowBandBottom + kLeakFooterGap;
    return L;
}

} // namespace PresentationLayout

