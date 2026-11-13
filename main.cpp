#include "Game.hpp"
#include "LayoutDump.hpp"

#include <iostream>
#include <string>


// Parse "1600x900" into a world size. Returns false on anything malformed so the caller can fall back to
// the default rather than emit a layout at a garbage size.
static bool parseWorldSpec(const std::string &spec, float &w, float &h)
{
    const std::size_t x = spec.find('x');
    if (x == std::string::npos || x == 0 || x + 1 >= spec.size())
        return false;
    try
    {
        w = std::stof(spec.substr(0, x));
        h = std::stof(spec.substr(x + 1));
    }
    catch (const std::exception &)
    {
        return false;
    }
    return w > 0.f && h > 0.f;
}


int main(int argc, char* argv[])
{
    // Tooling seam: print the row geometry the renderer draws, then exit WITHOUT opening a window.
    // `--print-layout` (default 1600x900) or `--print-layout=900x560`.
    //
    // The on-screen harness needs this because it must click the row the renderer draws, and every
    // hard-coded row pixel in it went stale the day mainMenuItems() grew. See include/LayoutDump.hpp.
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg.rfind("--print-layout", 0) != 0)
            continue;

        std::string spec;
        const std::size_t eq = arg.find('=');
        if (eq != std::string::npos)
            spec = arg.substr(eq + 1);
        else if (i + 1 < argc)
            spec = argv[i + 1];

        float w = static_cast<float>(Constants::WINDOW_WIDTH);
        float h = static_cast<float>(Constants::WINDOW_HEIGHT);
        if (!spec.empty() && !parseWorldSpec(spec, w, h))
        {
            std::cerr << "Bad layout spec: '" << spec << "' (expected WxH, e.g. 900x560)\n";
            return 2;
        }

        std::cout << layoutdump::dump(w, h);
        return 0;
    }

    try
    {
        Game game;

        game.run();
    }
    catch(const std::exception& error)
    {
        std::cerr
            << "Fatal error: "
            << error.what()
            << '\n';

        return 1;
    }


    return 0;
}
