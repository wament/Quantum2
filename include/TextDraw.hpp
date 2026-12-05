// The ONE text-drawing layer every renderer calls. The file-local helpers the renderers
// used to re-invent -- StatsDashboard's centeredTitle, StrategyTrainer's centeredText, and
// StatsDashboard's drawLabel/drawLine/drawSwatch lambdas -- are gone: every call site now
// names these functions. Header-only: no new translation unit, no CMakeLists change.
//
// Behavior is the contract: each function reproduces the EXACT origin/position math of the
// block it replaces, and the two anchor conventions are kept DISTINCT on pain of moving a
// glyph. Anchor::Top is the top-edge convention (StatsDashboard's titles: origin (w/2, 0));
// Anchor::Center is the centre convention (StrategyTrainer's lines: origin (w/2, h/2)).
// Sites whose anchor is neither (top-right, right-center, bottom-center) or that measure the
// text to size a backing plate are NOT part of this contract and stay as they are.
#pragma once

#include <SFML/Graphics.hpp>
#include "FontManager.hpp"

namespace textdraw
{
    // The two anchor conventions the renderers use. Two values, never merged: see above.
    enum class Anchor { Top, Center };

    // The plain block: default origin (0, 0), so `pos` is the text's TOP-LEFT corner.
    // No getLocalBounds, no setOrigin -- that is the plain block's contract.
    inline void drawText(sf::RenderWindow& window, const std::string& text,
                         unsigned int px, sf::Vector2f pos,
                         const sf::Color& color, bool bold = false)
    {
        sf::Text t(FontManager::get(), text, px);
        if (bold)
            t.setStyle(sf::Text::Bold);
        t.setFillColor(color);
        t.setPosition(pos);
        window.draw(t);
    }

    // Centred horizontally at (cx, y). `anchor` picks the vertical convention:
    // Anchor::Top    -> origin (w/2, 0):   (cx, y) is the TOP-CENTRE of the text,
    //                                 the math the deleted StatsDashboard::centeredTitle used.
    // Anchor::Center -> origin (w/2, h/2): (cx, y) is the CENTRE of the text,
    //                                 the math the deleted StrategyTrainer::centeredText used.
    inline void centeredText(sf::RenderWindow& window, const std::string& text,
                             unsigned int px, float cx, float y,
                             const sf::Color& color, Anchor anchor)
    {
        sf::Text t(FontManager::get(), text, px);
        t.setFillColor(color);
        const sf::FloatRect b = t.getLocalBounds();
        if (anchor == Anchor::Top)
            t.setOrigin({b.size.x / 2.0f, 0.0f});
        else
            t.setOrigin({b.size.x / 2.0f, b.size.y / 2.0f});
        t.setPosition({cx, y});
        window.draw(t);
    }

    // The colour-key bar. The alpha guard is the one the Progress tab's legend lambda
    // carries today: no entry, no key, and no ink claimed.
    inline void drawSwatch(sf::RenderWindow& window, float x, float y,
                           float w, float h, const sf::Color& color)
    {
        if (color.a == 0)
            return;
        sf::RectangleShape bar(sf::Vector2f(w, h));
        bar.setFillColor(color);
        bar.setPosition(sf::Vector2f(x, y));
        window.draw(bar);
    }
}