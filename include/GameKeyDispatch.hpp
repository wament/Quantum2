// The felt's key block, half of it as data.
//
// WHY THIS EXISTS (refactor1 R5, FINDINGS.md F5): src/InputHandler.cpp's processGameEvents
// carries a long chain of `if (key->code == ...)` / `switch (key->code)` branches, and the
// branches are NOT uniform -- many carry a nested state guard (`game.gameState ==
// GameState::GameOver`, `game.dailyComplete()`, `roundState == PlayerTurn`) or a multi-statement
// body (optimal-bet compute, the side-bet kind cycle, the bankroll clamp, the advice write). A
// table only fits the branches that are a pure (key -> single action) map with no nested guard,
// so this is a PARTIAL table: the pure subset is data, every guarded branch stays code, and the
// public handler reads as "table lookup first, then the retained guarded code". Forcing the
// guarded ones into the table would mean widening Entry with a predicate per row -- an
// abstraction that buys nothing for seven keys and hides the guard the code states plainly.
//
// The two rules this file obeys, both copied from the house style of include/ValueControl.hpp
// (the nearest pure table header in the tree):
//   * DATA ONLY. No behaviour lives here. `run` is a function POINTER, and the bodies it points
//     at are file-local in src/InputHandler.cpp -- the header declares the shape, the .cpp acts,
//     so the table's actions stay next to the engine calls they were always written against and
//     include/InputHandler.hpp gains no member.
//   * NO SFML, NO GAME STATE. The key and the round state are stored as `int` (the SFML enum's
//     value / the RoundState enum's value), so this header pulls in no <SFML/Window/Keyboard.hpp>
//     and no <SFML/Window/Event.hpp>, and it reads no Game& -- the test binary keeps linking
//     Graphics/Audio only, and a consumer compares
//     `key->code == static_cast<sf::Keyboard::Key>(entry.key)`, exactly as ValueControl's Specs
//     are consumed. `Game` is forward-declared, never included: this header stays headless-testable.
//
// ORDER IS THE CONTRACT, NOT AN IMPLEMENT DETAIL. Every key's observable behaviour must be
// identical, including the order in which two keys sharing a guard are evaluated. The table
// therefore mirrors the source order it replaces -- Escape before G, both above the auto-play
// gate -- and the .cpp resolves it in that same position. A key the table handles must not also
// reach the retained switch; a key the table refuses must behave exactly as it did.

#pragma once
// Forward declaration only: the table names the engine's type, it never reads a member of it, so
// this header pulls in no Game.hpp and no SFML header.
class Game;

#include <vector>

namespace gamekey
{
// The round-state sentinel for the entries that live ABOVE the round-state branches -- the two
// keys the felt handles before the auto-play gate and before the non-human-seat return, because
// neither is an action you take with the hand (pausing, and viewing a graph). RoundState's own
// values are 0..4, so -1 cannot collide with any of them; the .cpp passes
// `static_cast<int>(game.roundState)` for the guarded ones and this for the pre-gate ones.
inline constexpr int kNoRoundState = -1;

// One key, one action, entirely as data. `key` is the int value of an sf::Keyboard::Key;
// `state` is the int value of a RoundState, or kNoRoundState for the pre-gate entries.
// `name` is a log/record string, so it obeys the 7-bit text rule stated at PresentationLayout's
// isSfmlSafeAscii guard: it reaches the logger and any future layout dump. `run` is the single
// engine call the key makes today; it is null only if a row is mis-authored, and the tests
// assert no row is.
struct Entry
{
    int key;
    int state;
    const char* name;
    void (*run)(Game&);
};

// The ordered table. Authored in src/InputHandler.cpp, where the actions and the engine live
// (the same declare-here / define-there shape as valuecontrol::authoredControls(): a header
// that states the shape, a .cpp that owns the behaviour). Order is the source order the
// branches were written in.
const std::vector<Entry>& kTable();

// The one lookup the public handler and the tests share. Linear: the table is a dozen rows, so
// a hash would be a second structure to keep in sync and a second place for the order to drift.
// Returns null for every key the table does not own -- which is exactly what makes the guarded
// branches reachable: the handler calls the entry when this is non-null and falls through to the
// retained code when it is null.
inline const Entry* lookup(int state, int key)
{
    for (const Entry& e : kTable())
    {
        if (e.state == state && e.key == key)
            return &e;
    }
    return nullptr;
}

// The question the tests ask without wanting a pointer: is this (state, key) pair tabled?
inline bool isTabled(int state, int key)
{
    return lookup(state, key) != nullptr;
}
} // namespace gamekey