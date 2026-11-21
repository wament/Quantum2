#include "Game.hpp"
#include "LayoutDump.hpp"
#include "ShoeImport.hpp" // --print-shoe-code: the same codec the app uses, no window, no profile

// B2c: the Decision Fork study lens has no in-app entry binding yet -- the human-facing key
// binding into AppMode::ReplayFork lives in src/InputHandler.cpp, which is off-limits this
// round -- so the on-screen route the visual check takes is this seam: it seeds ONE recorded
// shoe, enters the fork at one of its decisions, and lets game.run() draw the strip.
#include "GameRecord.hpp" // ShoeRecord, the fixture the fork indexes

#include <iostream>
#include <optional>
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

    // Tooling seam for the shoe-code harness (IDEAS.md #4 milestone 2b): print the code for a FRESH
    // shoe, then exit WITHOUT opening a window. `--print-shoe-code=6x1234` -- decks, 'x', seed.
    //
    // The harness needs a real token from the app itself. A Python re-implementation of the codec
    // would be a second codec to keep in step -- the same mistake as a second row table, which is
    // what U15 just retired. No profile is read or written: this builds a Deck, encodes it, prints.
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg.rfind("--print-shoe-code", 0) != 0)
            continue;

        std::string spec;
        const std::size_t eq = arg.find('=');
        if (eq != std::string::npos)
            spec = arg.substr(eq + 1);
        else if (i + 1 < argc)
            spec = argv[i + 1];

        const std::size_t sep = spec.find('x');
        int decks = 0;
        unsigned long long seed = 0;
        try
        {
            decks = std::stoi(spec.substr(0, sep));
            seed = std::stoull(spec.substr(sep + 1));
        }
        catch (const std::exception &)
        {
            std::cerr << "Bad shoe-code spec: '" << spec << "' (expected DECKSxSEED, e.g. 6x1234)\n";
            return 2;
        }
        if (sep == std::string::npos || decks < 1 || decks > shoecode::kMaxDecks)
        {
            std::cerr << "Bad shoe-code spec: '" << spec << "' (expected DECKSxSEED, 1.."
                      << shoecode::kMaxDecks << " decks)\n";
            return 2;
        }

        Deck deck;
        deck.create(decks);
        deck.shuffleWithSeed(seed);
        const std::string code =
            shoeimport::codeFor(deck, static_cast<int>(deck.size()), ShoeMode::Regular, GameRules{}, 1,
                                1, GameConfig::STARTING_BANKROLL, /*isContinuation=*/false);
        if (code.empty())
        {
            std::cerr << "The shoe refused to encode -- it should not be possible from here.\n";
            return 2;
        }
        std::cout << code << '\n';
        return 0;
    }

    // `--load-shoe-code=TOKEN` -- start the guest shoe the code describes as soon as the window is up.
    //
    // The seam exists so the on-screen check can drive the IMPORT path at all: SFML under Xvfb cannot
    // create an X input context, so TextEntered never carries unicode and the entry screen's typing
    // cannot be driven synthetically (harness.seed_profile()'s docstring records exactly this for the
    // name entry). A refused code exits 2 with the decoder's reason and opens NO window -- the decoder
    // rejects, it never repairs.
    std::optional<shoeimport::Setup> startupCode;
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg.rfind("--load-shoe-code", 0) != 0)
            continue;

        const std::size_t eq = arg.find('=');
        const std::string token = (eq == std::string::npos) ? std::string{} : arg.substr(eq + 1);
        const shoeimport::ImportResult result = shoeimport::prepare(token);
        if (!result.ok)
        {
            std::cerr << "Shoe code refused: " << result.error << '\n';
            return 2;
        }
        startupCode = result.setup;
        break;
    }

    // `--fork-fixture` -- open the Decision Fork study lens on a fixture shoe as soon as the
    // window is up, so the on-screen check can measure the strip (the study label, the drift
    // caveat, the two lines and the ">>" markers) at a real window size.
    //
    // The seam exists because nothing in the app enters the mode yet: the human-facing key
    // binding into AppMode::ReplayFork belongs to src/InputHandler.cpp, which is off-limits
    // this round, so this seam IS the on-screen route and the binding is the named follow-up.
    // The fixture is one REGULAR, non-continuation shoe whose human hands carry real actions
    // (forkMarkers() reads hand.actions with playerIndex == 0) -- a continuation shoe or a
    // Daily would be refused by name (rule 2 / rule 8). It writes nothing: a fork is a study
    // lens, never authoritative, so no PlayerStats, no longHistory, no bankroll, no profile.
    bool forkFixture = false;
    for (int i = 1; i < argc; ++i)
    {
        if (argv[i] == std::string{"--fork-fixture"})
        {
            forkFixture = true;
            break;
        }
    }

    try
    {
        Game game;
        if (startupCode)
            game.queueStartupShoeCode(*startupCode);

        if (forkFixture)
        {
            // The fixture shoe: regular, non-continuation, with the human's actions recorded
            // (forkMarkers()/enterReplayFork read hand.actions at playerIndex == 0).
            ShoeRecord shoe;
            shoe.mode = ShoeMode::Regular;
            shoe.isContinuation = false;
            shoe.shuffleSeed = 0xBEEFULL;
            shoe.shoeDecks = 6;
            shoe.shoeCardCount = 6 * 52 + 1;
            for (int r = 0; r < 4; ++r)
            {
                RoundRecord round;
                round.dealerCards = {Card{10, Suit::Spades}, Card{7, Suit::Hearts}};
                HandOutcome human;
                human.cards = {Card{10, Suit::Clubs}, Card{7, Suit::Diamonds}};
                human.actions = {"H", "S"};
                human.playerIndex = 0;
                human.wager = 10;
                round.playerHands.push_back(human);
                shoe.rounds.push_back(round);
            }
            // The headless seam the store indexes: in the app this is the seat's recorded
            // history. Here it is the fixture, so the fork resolves without a profile write.
            game.setRecordedShoesForTest({shoe});
            game.enterReplayFork(0, 0, 0, 'S');
            // A refusal is named, never invented (rule 2) -- and it is visible here, so the
            // on-screen check's red is never a silent no-op.
            const std::string why = game.replayForkRefusalForTest();
            if (!why.empty())
                std::cerr << "fork-fixture refused: " << why << '\n';
        }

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
