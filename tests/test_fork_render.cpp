// B2c -- the Decision Fork strip: the markers, the two lines, the study label and the drift caveat.
//
// Five cases, all headless: the pure layer (include/ForkStrip.hpp) plus the geometry layer
// (ReplayLayout's strip band) plus the mode-table row. No window is opened -- that is the
// headless half of the contract; tools/visual_check/check_fork.py is the on-screen half.
//
// This TU is RED before the code exists: include/ForkStrip.hpp is not in the tree, so the
// compiler cannot name ForkStrip::kForkMarker / takenLine / whatIfLine, and
// GameRenderer::modeEntryForTest(AppMode::ReplayFork) answers with the no-op fallback because
// modeTable() has no ReplayFork row today.

#include <catch2/catch_all.hpp>

#include "test_support.hpp"

#include "ForkStrip.hpp"
#include "DecisionFork.hpp"
#include "GameRecord.hpp"
#include "Game.hpp"
#include "GameRenderer.hpp"
#include "ReplayLayout.hpp"
#include "PresentationLayout.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace
{
using PresentationLayout::isSfmlSafeAscii;
using test_support::make_card;


// ---------------------------------------------------------------------------
// The fixture shoe: the SAME shape tests/test_decision_fork.cpp pins -- a human hand with a
// real choice, a human blackjack hand (no choice), an NPC seat, and an ace-up round with
// insurance taken. forkMarkers() reads hand.actions with playerIndex == 0, so this shoe's
// marker set is exactly { (0,0,'H'), (0,0,'S'), (1,0,'R'), (3,0,insurance) }.
// ---------------------------------------------------------------------------

RoundRecord makeRound(std::vector<HandOutcome> hands, std::vector<Card> dealerCards)
{
    RoundRecord round;
    round.playerHands = std::move(hands);
    round.dealerCards = std::move(dealerCards);
    return round;
}

HandOutcome makeHand(std::vector<std::string> actions, int playerIndex, bool insuranceTaken = false,
                     int insuranceBet = 0, bool surrendered = false)
{
    HandOutcome hand;
    hand.actions = std::move(actions);
    hand.playerIndex = playerIndex;
    hand.insuranceTaken = insuranceTaken;
    hand.insuranceBet = insuranceBet;
    hand.surrendered = surrendered;
    hand.wager = 10;
    return hand;
}

ShoeRecord makeShoe(std::vector<RoundRecord> rounds)
{
    ShoeRecord shoe;
    shoe.rounds = std::move(rounds);
    shoe.shuffleSeed = 42ULL;
    shoe.shoeDecks = 6;
    shoe.shoeCardCount = 313;
    return shoe;
}

// The membership key: (roundIndex, handIndex, action) with the insurance marker spelled '-',
// exactly the spelling tests/test_decision_fork.cpp uses for the marker set.
std::string markerKey(const fork::ForkMarker& m)
{
    return std::to_string(m.roundIndex) + ":" + std::to_string(m.handIndex) + ":" +
           (m.insurance ? "-" : std::string(1, m.action));
}

// The strip's own view of the marker set -- what the DRAW reads. The assertion below is that
// this equals fork::forkMarkers(shoe) exactly: the strip hands the module's markers through
// unchanged rather than walking the record a second time, so draw and test cannot drift apart.
std::vector<std::string> stripMarkerKeys(const ShoeRecord& shoe)
{
    std::vector<std::string> keys;
    for (const fork::ForkMarker& m : ForkStrip::stripMarkers(shoe))
        keys.push_back(markerKey(m));
    return keys;
}

// The rows the FORK pane draws -- read through GameRenderer's own *ForTest() accessor, i.e.
// the very function drawReplayFork calls. The assertion is that the drawn list is the module's
// data (label, caveat, played line, forked line), never a second copy of the strings.
std::vector<std::string> drawnRows(Game& game)
{
    GameRenderer renderer;
    return renderer.forkStripRowsForTest(game);
}

} // namespace

// ---------------------------------------------------------------------------
// 1. fork strip rows come from the fork module's data, not a second copy -- one
// source of truth, asserted by size AND membership.
// ---------------------------------------------------------------------------
TEST_CASE("fork strip rows come from the fork module's data, not a second copy",
          "[ForkRender][Strip]")
{
    const ShoeRecord shoe = makeShoe({
        makeRound({makeHand({"H", "S"}, 0), makeHand({}, 0)}, {make_card(10, Suit::Hearts), make_card(9, Suit::Spades)}),
        makeRound({makeHand({"R"}, 0, false, 0, true)}, {make_card(7, Suit::Hearts), make_card(8, Suit::Spades)}),
        makeRound({makeHand({"H"}, 1)}, {make_card(6, Suit::Hearts), make_card(10, Suit::Clubs)}),
        makeRound({makeHand({}, 0, true, 5)}, {make_card(10, Suit::Hearts), make_card(1, Suit::Spades)}),
    });

    // Size AND membership: the strip's marker set IS fork::forkMarkers(shoe), not a second
    // walk of the record that happens to agree today.
    const std::vector<fork::ForkMarker> markers = fork::forkMarkers(shoe);
    std::vector<std::string> want;
    for (const fork::ForkMarker& m : markers)
        want.push_back(markerKey(m));
    std::sort(want.begin(), want.end());

    std::vector<std::string> got = stripMarkerKeys(shoe);
    std::sort(got.begin(), got.end());

    REQUIRE(got.size() == want.size());
    for (std::size_t i = 0; i < want.size(); ++i)
        REQUIRE(got[i] == want[i]);

    // Line 1 names the action taken with (round N, hand M) -- 1-based on screen.
    REQUIRE(ForkStrip::takenLine(2, 0, 'S') == "You took: Stand (round 3, hand 1)");
    REQUIRE(ForkStrip::takenLine(0, 0, 'H') == "You took: Hit (round 1, hand 1)");
    REQUIRE(ForkStrip::takenLine(1, 0, 'R') == "You took: Surrender (round 2, hand 1)");
    REQUIRE(ForkStrip::takenLine(3, 0, 'I') == "You took: Insurance (round 4, hand 1)");

    // Line 2 opens with the marker and names the chosen action.
    REQUIRE(ForkStrip::whatIfLine('H', "bust (-$50)") == ">> If you had: Hit -- bust (-$50)");
    REQUIRE(ForkStrip::whatIfLine('S', "") == ">> If you had: Stand (fork this decision to see it)");

    // Every action name the strip can print is the module's charset, and the insurance
    // marker (action '\0') names itself rather than printing a NUL.
    CHECK(ForkStrip::actionName('H') == "Hit");
    CHECK(ForkStrip::actionName('S') == "Stand");
    CHECK(ForkStrip::actionName('D') == "Double");
    CHECK(ForkStrip::actionName('P') == "Split");
    CHECK(ForkStrip::actionName('R') == "Surrender");
    CHECK(ForkStrip::actionName('I') == "Insurance");
    CHECK(ForkStrip::actionName('N') == "Declined");
    CHECK(ForkStrip::actionName('\0') == "Insurance");

    // The lines the strip AUTHORS (the label, the taken line, the what-if line) stay under
    // ~60 characters so they fit the band.
    for (const std::string& line : {std::string(ForkStrip::kStudyLabel),
                                    ForkStrip::takenLine(2, 0, 'S'),
                                    ForkStrip::whatIfLine('H', "bust (-$50)")})
        CHECK(line.size() < 60u);

    // The caveat is the operator's verbatim sentence -- it cannot be reworded to be shorter,
    // so what is asserted is that it FITS the band: at 14pt a glyph advances at most 12 world
    // units, and the band is stripRight - stripLeft wide (1240 at world 1600).
    const ReplayLayout::Geometry band = ReplayLayout::geometryFor(1600.f, 900.f);
    CHECK(std::string(ForkStrip::kDriftCaveat).size() * 12u <
          static_cast<std::size_t>(band.stripRight - band.stripLeft));
}

// ---------------------------------------------------------------------------
// 2. The marker is the ASCII literal ">>" and every drawn fork string is SFML-safe (U13).
// ---------------------------------------------------------------------------
TEST_CASE("the fork marker is the ASCII literal >> and every drawn fork string is SFML-safe",
          "[ForkRender][Ascii]")
{
    REQUIRE(std::string(ForkStrip::kForkMarker) == ">>");

    CHECK(isSfmlSafeAscii(ForkStrip::kForkMarker));
    CHECK(isSfmlSafeAscii(ForkStrip::kStudyLabel));
    CHECK(isSfmlSafeAscii(ForkStrip::kDriftCaveat));

    const std::string taken = ForkStrip::takenLine(2, 0, 'S');
    const std::string whatIf = ForkStrip::whatIfLine('H', "bust (-$50)");
    CHECK(isSfmlSafeAscii(taken));
    CHECK(isSfmlSafeAscii(whatIf));

    // The marker is what the what-if line opens with -- one marker, not a second spelling.
    CHECK(whatIf.rfind(ForkStrip::kForkMarker, 0u) == 0u);
}

// ---------------------------------------------------------------------------
// 3. The study label and the drift caveat are in the drawn data, not a tooltip (rule 8).
// The label is the SHIPPED string, pinned against Game's own copy -- the anti-drift contract.
// ---------------------------------------------------------------------------
TEST_CASE("the study label and the drift caveat are in the drawn data, not a tooltip",
          "[ForkRender][StudyLabel]")
{
    test_support::IsolatedHome home("fork_render");
    Game game(true);

    CHECK(!std::string(ForkStrip::kStudyLabel).empty());
    REQUIRE(std::string(ForkStrip::kStudyLabel) == game.replayForkStudyLabelForTest());
    REQUIRE(std::string(ForkStrip::kDriftCaveat) ==
            "Exact for this hand. After it the shoe drifts, so the second line is a what-if, not a fate.");
    CHECK(!std::string(ForkStrip::kDriftCaveat).empty());

    // The label is drawn, not reworded: the two copies are byte-identical.
    CHECK(std::string(ForkStrip::kStudyLabel) == std::string(game.replayForkStudyLabelForTest()));
}

// ---------------------------------------------------------------------------
// 4. AppMode::ReplayFork has a render entry in the mode table -- it had NONE, so the mode
// drew nothing. (Supplementary to the five named cases: the mode's render path is what makes
// the strip reachable at all.)
// ---------------------------------------------------------------------------
TEST_CASE("AppMode::ReplayFork has a render entry in the mode table",
          "[ForkRender][Mode]")
{
    GameRenderer r;

    const ModeEntry entry = r.modeEntryForTest(AppMode::ReplayFork);
    const ModeEntry fallback = r.modeEntryForTest(static_cast<AppMode>(99));

    REQUIRE(entry.render != nullptr); // a known mode routes to a render fn at all
    // Not the no-op fallback: std::function has no operator!=, so the callable's TYPE is the
    // identity here (target_type() is the C++17 spelling). Two distinct lambdas have distinct
    // type_info, so a mode with NO row -- which is what modeTable() had before this round --
    // answers with the fallback and this REQUIRE goes red.
    REQUIRE(entry.render.target_type() != fallback.render.target_type());
    // Same plain backdrop as the Replay pair (default clear + backgroundSprite felt).
    REQUIRE(!entry.backdrop.has_value());
}

// ---------------------------------------------------------------------------
// 5. The strip's band is world-unit geometry and clears the live controls (the A3 rule).
// ---------------------------------------------------------------------------
TEST_CASE("the strip geometry is world units and identical at 1600x900 / 1280x800 / 900x560",
          "[ForkRender][WorldUnits]")
{
    const ReplayLayout::Geometry a = ReplayLayout::geometryFor(1600.f, 900.f);
    const ReplayLayout::Geometry b = ReplayLayout::geometryFor(1280.f, 800.f);
    const ReplayLayout::Geometry c = ReplayLayout::geometryFor(900.f, 560.f);

    // World units, not window pixels: the same fields at every window size.
    REQUIRE(a.stripTop == b.stripTop);
    REQUIRE(a.stripLeft == b.stripLeft);
    REQUIRE(a.stripLineH == b.stripLineH);
    REQUIRE(a.stripRight == b.stripRight);
    REQUIRE(a.stripTop == c.stripTop);
    REQUIRE(a.stripLeft == c.stripLeft);
    REQUIRE(a.stripLineH == c.stripLineH);
    REQUIRE(a.stripRight == c.stripRight);
    REQUIRE(a.stripH == b.stripH);
    REQUIRE(a.stripH == c.stripH);
    REQUIRE(a.labelTop == b.labelTop);
    REQUIRE(a.labelTop == c.labelTop);
    REQUIRE(a.caveatTop == b.caveatTop);
    REQUIRE(a.caveatTop == c.caveatTop);

    // The band's own numbers, derived from the world rect only.
    REQUIRE(a.stripLeft == 60.f);
    REQUIRE(a.stripLineH == 24.f);
    REQUIRE(a.stripTop == a.worldH - 280.f);
    REQUIRE(a.stripRight == a.panelX - 20.f);
    REQUIRE(a.stripH == 4.f * a.stripLineH);
    REQUIRE(a.labelTop == a.stripTop);
    REQUIRE(a.caveatTop == a.stripTop + a.stripLineH);

    // Four lines at +0/+24/+48/+72 clear every live control and the panel edge.
    const float bottom = a.stripTop + 3.f * a.stripLineH + a.stripLineH; // text bottom ~708
    REQUIRE(bottom < a.summaryTop);
    REQUIRE(bottom < a.sliderTop);
    REQUIRE(bottom < a.controlsTop);
    REQUIRE(a.stripRight < a.panelX);
    REQUIRE(a.stripTop > a.summaryTop - 200.f); // the strip sits just above the summary band, not mid-table
}

// ---------------------------------------------------------------------------
// 6. The divergence point is the fork's own (round, hand) key -- the two lines split at
// exactly the decision the store names, and the marker set's keys agree with it.
// ---------------------------------------------------------------------------
TEST_CASE("the divergence point is the fork's own (round, hand) key",
          "[ForkRender][Divergence]")
{
    const ShoeRecord shoe = makeShoe({
        makeRound({makeHand({"H", "S"}, 0)}, {make_card(10, Suit::Hearts), make_card(9, Suit::Spades)}),
    });

    // The strip's divergence key is the fork's own (round, hand) -- the same spelling the
    // markers carry, so the drawn ">>" and the two lines name ONE decision.
    REQUIRE(ForkStrip::divergenceKey(0, 0) == "0:0");
    REQUIRE(ForkStrip::divergenceKey(2, 1) == "2:1");

    const std::vector<fork::ForkMarker> markers = fork::forkMarkers(shoe);
    REQUIRE(!markers.empty());
    for (const fork::ForkMarker& m : markers)
        REQUIRE(ForkStrip::divergenceKey(m.roundIndex, m.handIndex) ==
                markerKey(m).substr(0u, markerKey(m).rfind(':')));

    // The drawn rows name the same decision: row 2 (the played line) and row 3 (the forked
    // line) are built from the fork's own (round, hand), so they split at the divergence.
    Game game(true);
    game.setRecordedShoesForTest({shoe});
    game.enterReplayFork(0, 0, 0, 'S');
    REQUIRE(game.getAppModeForTest() == AppMode::ReplayFork);

    const std::vector<std::string> rows = drawnRows(game);
    REQUIRE(rows.size() == 4u);
    REQUIRE(rows[0] == game.replayForkStudyLabelForTest());
    REQUIRE(rows[1] == std::string(ForkStrip::kDriftCaveat));
    REQUIRE(rows[2] == ForkStrip::takenLine(0, 0, 'S'));
    // The resolved fork's verdict comes from the module -- DecisionFork::verdict() returns the
    // literal "fork" (DecisionFork.cpp:295), so the line is built from result() + the markers,
    // never from prose the model invents.
    REQUIRE(rows[3] == ForkStrip::whatIfLine('S', "fork"));
    REQUIRE(rows[3].rfind(ForkStrip::kForkMarker, 0u) == 0u); // ">>" at the divergence
}