// B2c -- the Decision Fork strip: the pure marker / two-line / label layer.
//
// Rule 7 (the pure-helper rule) says anything that draws a new string, chart or layout goes
// through a helper with no window and no Game&, so a test TU can reach the drawn data without
// opening a window. This header is that helper: it owns the STRINGS and the marker walk, and
// both draw sites -- ReplayView::drawRoundSlider/drawForkStrip (the Replay PLAYING pane) and
// GameRenderer::drawReplayFork (the AppMode::ReplayFork pane) -- call it, so the on-screen
// text and the headless assertion are the same bytes.
//
// Deliberately SFML-free (no graphics-library type) and Game-free (no Game&): the study label
// is pinned against Game::replayForkStudyLabelForTest() by a TEST, not by reading Game here.
//
// The two operator strings are verbatim -- the model does not author them:
//   * kStudyLabel is the string that ALREADY ships at src/Game.cpp:155 and :1177. It is
//     rendered, never reworded; the test pins the two copies against each other.
//   * kDriftCaveat is the operator's honesty sentence (rule: card drift on long forks is
//     realistic but must be stated on screen, or players read the second line as fate). It
//     lives in the DRAWN data -- a tooltip is not in scope and does not count.

#pragma once

#include <string>
#include <vector>

#include "DecisionFork.hpp" // fork::ForkMarker / fork::forkMarkers -- the module's data
#include "GameRecord.hpp"   // ShoeRecord, the marker source

namespace ForkStrip {

// ---------------------------------------------------------------------------
// The marker (U13): ASCII only. A multi-byte literal reaching sf::Text is decoded as ANSI,
// so a typographic glyph renders as tofu. ">>" is the ASCII marker the idea names.
// ---------------------------------------------------------------------------
inline constexpr const char* kForkMarker = ">>";

// The study label (rule 8): a fork reveals the dealer's hole card, so it is a cheating lens
// and must say so, unmissably, on screen. This is the SHIPPED string -- byte-identical to
// src/Game.cpp:155 / :1177, which Game::replayForkStudyLabelForTest() exposes. The test
// CHECK(ForkStrip::kStudyLabel == game.replayForkStudyLabelForTest()) is the anti-drift
// contract; a comment would not be one.
inline constexpr const char* kStudyLabel = "STUDY - reveals the dealer's hole card";

// The card-drift caveat, verbatim. A different action consumes a different number of cards,
// so from the next round on everyone gets different cards -- realistic, not a bug, but it has
// to be on screen or the second line reads as fate.
inline constexpr const char* kDriftCaveat =
    "Exact for this hand. After it the shoe drifts, so the second line is a what-if, not a fate.";

// ---------------------------------------------------------------------------
// The action name for a decision token. The charset is the one Game.cpp pushes into
// HandOutcome::actions ("H"/"S"/"D"/"P"/"R", with "I"/"N" for the insurance decision) plus
// the insurance marker, whose ForkMarker::action is '\0' (DecisionFork.hpp:67).
// Never returns an empty string, so a drawn line never prints a NUL.
// ---------------------------------------------------------------------------
inline std::string actionName(char action)
{
    switch (action)
    {
    case 'H': return "Hit";
    case 'S': return "Stand";
    case 'D': return "Double";
    case 'P': return "Split";
    case 'R': return "Surrender";
    case 'I': return "Insurance";
    case 'N': return "Declined";
    case '\0': return "Insurance"; // the insurance marker, whose action token is NUL
    default: return std::string(1, action);
    }
}

// ---------------------------------------------------------------------------
// The two lines. Line 1 names the action the player actually took, with the 1-based
// (round N, hand M) the on-screen title bar uses; line 2 opens with the marker and names
// the action being forked. Both stay under ~60 characters so they fit the strip band
// (ReplayLayout::stripRight - stripLeft = 1240 world units at a 20pt face).
// ---------------------------------------------------------------------------
inline std::string takenLine(int roundIndex, int handIndex, char taken)
{
    return std::string("You took: ") + actionName(taken) + " (round " +
           std::to_string(roundIndex + 1) + ", hand " + std::to_string(handIndex + 1) + ")";
}

// The verdict comes from DecisionFork::verdict(); an unresolved fork (a refusal, or a
// branch not yet chosen) has none, so the line says so rather than inventing one (rule 2:
// a refusal never invents a RoundRecord).
inline std::string whatIfLine(char chosen, const std::string& verdict)
{
    const std::string head = std::string(kForkMarker) + " If you had: " + actionName(chosen);
    if (verdict.empty())
        return head + " (fork this decision to see it)";
    return head + " -- " + verdict;
}

// ---------------------------------------------------------------------------
// The divergence point: the fork's OWN (round, hand) key. The strip's two lines split
// at exactly this decision -- the shared spelling of the key is what lets the drawn
// marker, the drawn "You took:" line and the test name the same point rather than
// each inventing one. Game's store keys the triple with the shoeIndex half (Game.hpp:508);
// fork::ForkMarker carries only (roundIndex, handIndex), so this is the marker's half.
// ---------------------------------------------------------------------------
inline std::string divergenceKey(int roundIndex, int handIndex)
{
    return std::to_string(roundIndex) + ":" + std::to_string(handIndex);
}

// ---------------------------------------------------------------------------
// The row list the strip draws -- the ONE ordered list both draw sites and the test read.
// GameRenderer::forkStripRowsForTest() hands the live store's rows through this same
// function, so the on-screen text and the headless assertion are the same bytes in the
// same order. It takes plain fields, not a Game&, because this layer is Game-free.
// ---------------------------------------------------------------------------
inline std::vector<std::string> stripRows(const std::string& studyLabel,
                                          int roundIndex, int handIndex, char taken,
                                          char chosen, const std::string& verdict)
{
    return {studyLabel,
            std::string(kDriftCaveat),
            takenLine(roundIndex, handIndex, taken),
            whatIfLine(chosen, verdict)};
}

// ---------------------------------------------------------------------------
// The marker set the strip draws. This is a DELEGATION to fork::forkMarkers, not a second
// walk of the record: one source of truth, so the drawn markers and the module's markers
// cannot drift apart (the test asserts size AND membership).
// ---------------------------------------------------------------------------
inline std::vector<fork::ForkMarker> stripMarkers(const ShoeRecord& shoe)
{
    return fork::forkMarkers(shoe);
}

} // namespace ForkStrip