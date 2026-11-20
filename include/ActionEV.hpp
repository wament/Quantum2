#pragma once

// ActionEV -- the pure "price your mistakes in dollars" seam.
//
// Rule 7 (the eight rules every idea inherits): anything that draws a new
// string, chart or layout goes through a pure helper with no window and no
// game-object dependency, and that helper is what the test locks. This header
// is that helper: it reads a DeviationRecord and the narrow table rules, and
// returns dollars. It owns no screen, no profile field, no schema, and no
// serialization -- DeviationRecord stays exactly 9 fields.
//
// The data below is transcribed, never derived: *Expected Returns in
// Infinite-Deck Blackjack*, Wizard of Odds Appendix 1 (M. Shackleford),
// page wizardofodds.com/games/blackjack/appendix/1/, last updated 2026-08-03,
// conditions as printed: dealer stands on soft 17, infinite deck, double after
// split allowed, split up to three times except aces, one card to split aces,
// player EV -0.511734 percent. Every figure this module produces is therefore
// approximate for the app's own table (6 decks, dealer HITS soft 17) -- which
// is exactly what B1b's honesty label, "approximate, count ignored", says.
//
// Indexing matches BasicStrategy exactly: dealer column = dealerUpValue - 2,
// valid 2..11 with 11 = Ace. Soft rows are 13..20 with row = playerValue - 13,
// the same row map as BasicStrategy::SOFT. Split rows are pairValue 2..10 ->
// row pairValue-2 and pairValue 11 (aces) -> row 9. The hard grid is wider than
// BasicStrategy's because it must answer for every total, not just the ones the
// advisor reaches: rows are hard totals 4..21 with row = total - 4.
//
// The source publishes one "0-16" stand row; it is used for every hard total
// 4..16. It publishes hit and double rows only for 4..20, so row 21 is
// derived here: HARD_HIT_EV[17] = -1.0f (any card busts 21) and
// HARD_DOUBLE_EV[17] = -2.0f (two units staked, lost).
//
// SURRENDER_EV = -0.5f is a rule constant (forfeit half the wager), not a
// number from Appendix 1; a future round wanting exact surrender EVs should
// read Appendix 6 of the same source.

#include "GameRules.hpp"
#include "GameRecord.hpp"

#include <vector>
#include <limits>
#include <cmath>
#include <string>

namespace ActionEV
{
    struct HandSituation
    {
        // The decision inputs, mirroring DeviationRecord's situation fields.
        int playerValue = 0;
        int dealerUpValue = 0;
        bool wasSoft = false;
        bool wasPair = false;
        int pairValue = 0;
    };

    struct Leak
    {
        // One hand-level price. positive = money lost.
        float dollars = 0.f;
        int playerValue = 0;
        int dealerUpValue = 0;
        bool wasSoft = false;
        bool wasPair = false;
        int pairValue = 0;
        char actionTaken = 0;
        char correctAction = 0;
        int stake = 0;
        int plays = 1;
    };

    // Suppression floor, one cent. The table minimum is Constants::MINIMUM_BET
    // = 10 and the published EVs resolve to 1e-6 per unit, so a cent floor at
    // the minimum bet suppresses per-unit deltas below 0.001 -- the cases where
    // the book is indifferent -- while the smallest real basic-strategy leak
    // (hard 11 vs Ace, stand instead of double: 0.776 per unit) survives.
    constexpr float kLeakEpsilonDollars = 0.01f;

    // Forfeit half the wager, per unit staked.
    constexpr float kSurrenderEV = -0.5f;

    // ------------------------------------------------------------------
    // The published table. Columns are dealer 2 3 4 5 6 7 8 9 10 A.
    // ------------------------------------------------------------------

    // Hard totals 4..21, row = total - 4.
    inline constexpr float HARD_STAND_EV[18][10] = {
        {-0.292784f, -0.252250f, -0.211063f, -0.167193f, -0.153699f, -0.475375f, -0.510518f, -0.543150f, -0.540430f, -0.666951f},
        {-0.292784f, -0.252250f, -0.211063f, -0.167193f, -0.153699f, -0.475375f, -0.510518f, -0.543150f, -0.540430f, -0.666951f},
        {-0.292784f, -0.252250f, -0.211063f, -0.167193f, -0.153699f, -0.475375f, -0.510518f, -0.543150f, -0.540430f, -0.666951f},
        {-0.292784f, -0.252250f, -0.211063f, -0.167193f, -0.153699f, -0.475375f, -0.510518f, -0.543150f, -0.540430f, -0.666951f},
        {-0.292784f, -0.252250f, -0.211063f, -0.167193f, -0.153699f, -0.475375f, -0.510518f, -0.543150f, -0.540430f, -0.666951f},
        {-0.292784f, -0.252250f, -0.211063f, -0.167193f, -0.153699f, -0.475375f, -0.510518f, -0.543150f, -0.540430f, -0.666951f},
        {-0.292784f, -0.252250f, -0.211063f, -0.167193f, -0.153699f, -0.475375f, -0.510518f, -0.543150f, -0.540430f, -0.666951f},
        {-0.292784f, -0.252250f, -0.211063f, -0.167193f, -0.153699f, -0.475375f, -0.510518f, -0.543150f, -0.540430f, -0.666951f},
        {-0.292784f, -0.252250f, -0.211063f, -0.167193f, -0.153699f, -0.475375f, -0.510518f, -0.543150f, -0.540430f, -0.666951f},
        {-0.292784f, -0.252250f, -0.211063f, -0.167193f, -0.153699f, -0.475375f, -0.510518f, -0.543150f, -0.540430f, -0.666951f},
        {-0.292784f, -0.252250f, -0.211063f, -0.167193f, -0.153699f, -0.475375f, -0.510518f, -0.543150f, -0.540430f, -0.666951f},
        {-0.292784f, -0.252250f, -0.211063f, -0.167193f, -0.153699f, -0.475375f, -0.510518f, -0.543150f, -0.540430f, -0.666951f},
        {-0.292784f, -0.252250f, -0.211063f, -0.167193f, -0.153699f, -0.475375f, -0.510518f, -0.543150f, -0.540430f, -0.666951f},
        {-0.152975f, -0.117216f, -0.080573f, -0.044941f,  0.011739f, -0.106809f, -0.381951f, -0.423154f, -0.419721f, -0.478033f},
        { 0.121742f,  0.148300f,  0.175854f,  0.199561f,  0.283444f,  0.399554f,  0.105951f, -0.183163f, -0.178301f, -0.100199f},
        { 0.386305f,  0.404363f,  0.423179f,  0.439512f,  0.495977f,  0.615976f,  0.593854f,  0.287597f,  0.063118f,  0.277636f},
        { 0.639987f,  0.650272f,  0.661050f,  0.670360f,  0.703959f,  0.773227f,  0.791815f,  0.758357f,  0.554538f,  0.655470f},
        { 0.882007f,  0.885300f,  0.888767f,  0.891754f,  0.902837f,  0.925926f,  0.930605f,  0.939176f,  0.962624f,  0.922194f},
    };

    inline constexpr float HARD_HIT_EV[18][10] = {
        {-0.114913f, -0.082613f, -0.049367f, -0.012380f,  0.011130f, -0.088279f, -0.159334f, -0.240666f, -0.289198f, -0.253077f},
        {-0.128216f, -0.095310f, -0.061479f, -0.023979f, -0.001186f, -0.119447f, -0.188093f, -0.266615f, -0.313412f, -0.278575f},
        {-0.140759f, -0.107291f, -0.072917f, -0.034916f, -0.013006f, -0.151933f, -0.217242f, -0.292641f, -0.337749f, -0.304147f},
        {-0.109183f, -0.076583f, -0.043022f, -0.007271f,  0.029185f, -0.068808f, -0.210605f, -0.285365f, -0.319055f, -0.310072f},
        {-0.021798f,  0.008005f,  0.038784f,  0.070805f,  0.114960f,  0.082207f, -0.059898f, -0.210186f, -0.249375f, -0.197029f},
        { 0.074446f,  0.101265f,  0.128981f,  0.158032f,  0.196019f,  0.171868f,  0.098376f, -0.052178f, -0.152953f, -0.065681f},
        { 0.182500f,  0.206088f,  0.230470f,  0.256259f,  0.287795f,  0.256909f,  0.197954f,  0.116530f,  0.025309f,  0.081450f},
        { 0.238351f,  0.260325f,  0.283020f,  0.307350f,  0.333690f,  0.292147f,  0.229982f,  0.158257f,  0.119482f,  0.143001f},
        {-0.253390f, -0.233691f, -0.213537f, -0.193271f, -0.170526f, -0.212848f, -0.271575f, -0.340013f, -0.381043f, -0.350540f},
        {-0.307791f, -0.291210f, -0.274224f, -0.257333f, -0.235626f, -0.269073f, -0.323605f, -0.387155f, -0.425254f, -0.396930f},
        {-0.362192f, -0.348729f, -0.334911f, -0.321395f, -0.300726f, -0.321282f, -0.371919f, -0.430930f, -0.466307f, -0.440007f},
        {-0.416594f, -0.406249f, -0.395599f, -0.385457f, -0.365826f, -0.369762f, -0.416782f, -0.471578f, -0.504428f, -0.480006f},
        {-0.470995f, -0.463768f, -0.456286f, -0.449520f, -0.430927f, -0.414779f, -0.458440f, -0.509322f, -0.539826f, -0.517149f},
        {-0.536151f, -0.531674f, -0.527011f, -0.522986f, -0.508753f, -0.483486f, -0.505983f, -0.553695f, -0.584463f, -0.557300f},
        {-0.622439f, -0.620005f, -0.617462f, -0.615260f, -0.607479f, -0.591144f, -0.591056f, -0.616528f, -0.647671f, -0.626515f},
        {-0.729077f, -0.728033f, -0.726937f, -0.725991f, -0.722554f, -0.715450f, -0.713660f, -0.715574f, -0.729449f, -0.724795f},
        {-0.855230f, -0.854977f, -0.854710f, -0.854480f, -0.853628f, -0.851852f, -0.851492f, -0.850833f, -0.849029f, -0.852139f},
        {-1.000000f, -1.000000f, -1.000000f, -1.000000f, -1.000000f, -1.000000f, -1.000000f, -1.000000f, -1.000000f, -1.000000f},
    };

    inline constexpr float HARD_DOUBLE_EV[18][10] = {
        {-0.585567f, -0.504500f, -0.422126f, -0.334385f, -0.307398f, -0.950750f, -1.021035f, -1.086299f, -1.080861f, -1.333902f},
        {-0.585567f, -0.504500f, -0.422126f, -0.334385f, -0.307398f, -0.950750f, -1.021035f, -1.086299f, -1.080861f, -1.333902f},
        {-0.564058f, -0.483726f, -0.402051f, -0.315577f, -0.281946f, -0.894048f, -1.001256f, -1.067839f, -1.062290f, -1.304837f},
        {-0.435758f, -0.359779f, -0.282299f, -0.202730f, -0.138337f, -0.589336f, -0.847076f, -0.957074f, -0.950866f, -1.130452f},
        {-0.204491f, -0.136216f, -0.066372f,  0.003456f,  0.087015f, -0.187730f, -0.451987f, -0.718501f, -0.746588f, -0.810746f},
        { 0.061119f,  0.120816f,  0.181949f,  0.243057f,  0.317055f,  0.104250f, -0.026442f, -0.300996f, -0.466707f, -0.432911f},
        { 0.358939f,  0.409321f,  0.460940f,  0.512517f,  0.575590f,  0.392412f,  0.286636f,  0.144328f, -0.008659f, -0.014042f},
        { 0.470641f,  0.517795f,  0.566041f,  0.614699f,  0.667380f,  0.462889f,  0.350693f,  0.227783f,  0.179689f,  0.109061f},
        {-0.506780f, -0.467382f, -0.427073f, -0.386542f, -0.341052f, -0.506712f, -0.615661f, -0.737506f, -0.796841f, -0.829344f},
        {-0.615582f, -0.582420f, -0.548448f, -0.514667f, -0.471253f, -0.587423f, -0.690966f, -0.807790f, -0.867544f, -0.880582f},
        {-0.724385f, -0.697459f, -0.669823f, -0.642791f, -0.601453f, -0.668135f, -0.766271f, -0.878075f, -0.938247f, -0.931821f},
        {-0.833187f, -0.812497f, -0.791198f, -0.770915f, -0.731653f, -0.748846f, -0.841576f, -0.948360f, -1.008950f, -0.983059f},
        {-0.941990f, -0.927536f, -0.912573f, -0.899039f, -0.861853f, -0.829558f, -0.916881f, -1.018644f, -1.079653f, -1.034297f},
        {-1.072302f, -1.063348f, -1.054023f, -1.045971f, -1.017505f, -0.966972f, -1.011965f, -1.107390f, -1.168926f, -1.114600f},
        {-1.244877f, -1.240010f, -1.234924f, -1.230519f, -1.214958f, -1.182288f, -1.182112f, -1.233057f, -1.295342f, -1.253031f},
        {-1.458155f, -1.456066f, -1.453874f, -1.451983f, -1.445108f, -1.430899f, -1.427320f, -1.431149f, -1.458898f, -1.449590f},
        {-1.710461f, -1.709954f, -1.709420f, -1.708961f, -1.707256f, -1.703704f, -1.702984f, -1.701665f, -1.698058f, -1.704278f},
        {-2.000000f, -2.000000f, -2.000000f, -2.000000f, -2.000000f, -2.000000f, -2.000000f, -2.000000f, -2.000000f, -2.000000f},
    };

    // Soft 13..20, row = playerValue - 13 (same row map as BasicStrategy::SOFT).
    inline constexpr float SOFT_HIT_EV[8][10] = {
        { 0.046636f,  0.074119f,  0.102477f,  0.133363f,  0.161693f,  0.122386f,  0.054057f, -0.037695f, -0.104851f, -0.057308f},
        { 0.022392f,  0.050807f,  0.080081f,  0.111894f,  0.139165f,  0.079507f,  0.013277f, -0.075163f, -0.139467f, -0.093874f},
        {-0.000121f,  0.029160f,  0.059285f,  0.091960f,  0.118246f,  0.037028f, -0.027055f, -0.112189f, -0.173704f, -0.130027f},
        {-0.021025f,  0.009059f,  0.039975f,  0.073449f,  0.098821f, -0.004890f, -0.066795f, -0.148644f, -0.207441f, -0.165637f},
        {-0.000491f,  0.028975f,  0.059326f,  0.091189f,  0.128052f,  0.053823f, -0.072915f, -0.149787f, -0.196867f, -0.179569f},
        { 0.062905f,  0.090248f,  0.118502f,  0.147613f,  0.190753f,  0.170676f,  0.039677f, -0.100744f, -0.143808f, -0.092935f},
        { 0.123958f,  0.149340f,  0.175577f,  0.202986f,  0.239799f,  0.220620f,  0.152270f,  0.007893f, -0.088096f, -0.005743f},
        { 0.182500f,  0.206088f,  0.230470f,  0.256259f,  0.287795f,  0.256909f,  0.197954f,  0.116530f,  0.025309f,  0.081450f},
    };

    inline constexpr float SOFT_STAND_EV[8][10] = {
        {-0.292784f, -0.252250f, -0.211063f, -0.167193f, -0.153699f, -0.475375f, -0.510518f, -0.543150f, -0.540430f, -0.666951f},
        {-0.292784f, -0.252250f, -0.211063f, -0.167193f, -0.153699f, -0.475375f, -0.510518f, -0.543150f, -0.540430f, -0.666951f},
        {-0.292784f, -0.252250f, -0.211063f, -0.167193f, -0.153699f, -0.475375f, -0.510518f, -0.543150f, -0.540430f, -0.666951f},
        {-0.292784f, -0.252250f, -0.211063f, -0.167193f, -0.153699f, -0.475375f, -0.510518f, -0.543150f, -0.540430f, -0.666951f},
        {-0.152975f, -0.117216f, -0.080573f, -0.044941f,  0.011739f, -0.106809f, -0.381951f, -0.423154f, -0.419721f, -0.478033f},
        { 0.121742f,  0.148300f,  0.175854f,  0.199561f,  0.283444f,  0.399554f,  0.105951f, -0.183163f, -0.178301f, -0.100199f},
        { 0.386305f,  0.404363f,  0.423179f,  0.439512f,  0.495977f,  0.615976f,  0.593854f,  0.287597f,  0.063118f,  0.277636f},
        { 0.639987f,  0.650272f,  0.661050f,  0.670360f,  0.703959f,  0.773227f,  0.791815f,  0.758357f,  0.554538f,  0.655470f},
    };

    inline constexpr float SOFT_DOUBLE_EV[8][10] = {
        {-0.071570f, -0.007228f,  0.058427f,  0.125954f,  0.179748f, -0.183866f, -0.314441f, -0.456367f, -0.514028f, -0.624391f},
        {-0.071570f, -0.007228f,  0.058427f,  0.125954f,  0.179748f, -0.183866f, -0.314441f, -0.456367f, -0.514028f, -0.624391f},
        {-0.071570f, -0.007228f,  0.058427f,  0.125954f,  0.179748f, -0.183866f, -0.314441f, -0.456367f, -0.514028f, -0.624391f},
        {-0.071570f, -0.007228f,  0.058427f,  0.125954f,  0.179748f, -0.183866f, -0.314441f, -0.456367f, -0.514028f, -0.624391f},
        {-0.007043f,  0.055095f,  0.118653f,  0.182378f,  0.256104f, -0.013758f, -0.255102f, -0.400984f, -0.458316f, -0.537198f},
        { 0.119750f,  0.177641f,  0.237004f,  0.295225f,  0.381506f,  0.219948f, -0.029917f, -0.290219f, -0.346892f, -0.362813f},
        { 0.241855f,  0.295824f,  0.351154f,  0.405972f,  0.479599f,  0.319835f,  0.195269f, -0.072946f, -0.235468f, -0.188428f},
        { 0.358939f,  0.409321f,  0.460940f,  0.512517f,  0.575590f,  0.392412f,  0.286636f,  0.144328f, -0.008659f, -0.014042f},
    };

    // pairValue 2..10 -> row pairValue-2; pairValue 11 (aces) -> row 9.
    inline constexpr float SPLIT_EV[10][10] = {
        {-0.084336f, -0.015650f,  0.059088f,  0.151665f,  0.226890f,  0.006743f, -0.176693f, -0.386883f, -0.507175f, -0.433570f},
        {-0.137710f, -0.056273f,  0.029932f,  0.126284f,  0.201318f, -0.053043f, -0.231843f, -0.436607f, -0.553507f, -0.482405f},
        {-0.192325f, -0.108712f, -0.020395f,  0.081913f,  0.151377f, -0.166452f, -0.326068f, -0.511152f, -0.625044f, -0.560206f},
        {-0.290154f, -0.208718f, -0.119335f, -0.019231f,  0.045404f, -0.293928f, -0.454237f, -0.634113f, -0.729969f, -0.668811f},
        {-0.212560f, -0.119715f, -0.021320f,  0.080912f,  0.153668f, -0.264427f, -0.425122f, -0.610576f, -0.716103f, -0.653362f},
        {-0.131478f, -0.043733f,  0.049255f,  0.146678f,  0.247385f, -0.050148f, -0.391981f, -0.577584f, -0.657268f, -0.651641f},
        { 0.073852f,  0.146187f,  0.220849f,  0.297475f,  0.409329f,  0.321042f, -0.022736f, -0.387228f, -0.480686f, -0.372535f},
        { 0.195625f,  0.258548f,  0.323474f,  0.391987f,  0.471339f,  0.364837f,  0.234447f, -0.078010f, -0.317336f, -0.136810f},
        { 0.134774f,  0.212836f,  0.293403f,  0.380367f,  0.468117f,  0.296633f,  0.064443f, -0.206733f, -0.371278f, -0.249494f},
        { 0.470641f,  0.517795f,  0.566041f,  0.614699f,  0.667380f,  0.462889f,  0.350693f,  0.227783f,  0.179689f,  0.109061f},
    };

    // Expected value per unit staked, before the bet is applied. Returns
    // std::numeric_limits<float>::quiet_NaN() for an out-of-range dealer up-card
    // (< 2 or > 11), for an unmapped player value, and for 'R' when the table
    // does not offer surrender. 'P' on a hand that is not a pair is a caller
    // error: it falls back to the 'H' EV, which is what the advisor does when it
    // refuses a split.
    float actionEV(const HandSituation& s, char action, const GameRules& rules);

    // The price of one deviation: (actionEV(correct) - actionEV(taken)) * stake,
    // positive = money lost. The stake is rec.bet, doubled when the action taken
    // was a double, because a double changes what was wagered. If either EV is
    // NaN the price is 0.0f -- an unpriced deviation is not a leak. This never
    // reads rec.won: the price is the EV delta, never the outcome.
    float leakDollars(const DeviationRecord& rec, const GameRules& rules);

    // Group consecutive records into one hand-level leak (a new group starts when
    // wasPair is false, or when the dealer up-card or pairValue differs from the
    // open group's), drop anything under kLeakEpsilonDollars, then rank by
    // dollars descending with std::stable_sort on a.dollars > b.dollars --
    // stability is the tie-break, there is no secondary key.
    std::vector<Leak> leakReportFor(const std::vector<DeviationRecord>& deviations, const GameRules& rules);
}