#pragma once

// include/ReplayView.hpp
// View layer for replay playback. Holds the visual resources (window / card texture / font)
// and a reference to the owning Replay so it can read the engine's step/state data. The
// rendering methods are defined in src/ReplayView.cpp; Replay grants friendship
// (`friend class ReplayView`) so this direct member access compiles identically.

#include <SFML/Graphics.hpp>

namespace ReplayInternals
{
    struct ReplayState;
}

class Replay;

class ReplayView
{
public:
    // Resources come straight from the owning Replay (which received them from Game).
    ReplayView(sf::RenderWindow &window, sf::Texture &cardTexture, sf::Font &font, Replay &replay);

    void drawHistoryList();
    void drawReplayView();
    void drawTable(const ReplayInternals::ReplayState &state);
    void drawControls(const ReplayInternals::ReplayState &state);
    void drawAnalysisOverlay(const ReplayInternals::ReplayState &state);
    void drawRoundSlider(const ReplayInternals::ReplayState &state);
    void drawStepSummary(const ReplayInternals::ReplayState &state);
    // B2c (the Decision Fork strip): the four-line study readout -- the label, the drift
    // caveat, the taken line and the what-if line -- drawn in ReplayLayout's strip band from
    // the ForkStrip strings. Called from drawReplayView, after the slider so the markers and
    // the strip are drawn from the same pass.
    void drawForkStrip(const ReplayInternals::ReplayState &state);

private:
    sf::RenderWindow &window;
    sf::Texture &cardTexture;
    sf::Font &font;
    Replay &replay;
};
