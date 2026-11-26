// B6b (IDEAS.md #7): the challenge SCREEN's wiring -- the arm/disarm control, the constraint
// reaching the next shoe, the record carrying the tag, the Daily never being offered a challenge,
// the streak readout coming from the manager, and the saved profile being untouched by a visit.
//
// RED BEFORE THE CODE: `Game::armChallengeForTest` / `Game::disarmChallengeForTest` /
// `Game::activeChallengeForTest` / `Game::challengesForTest` / `Game::currentShoeRecordForTest`
// do not exist at the start of this round, and `Game` has no `ChallengeManager` member -- so this
// TU does not compile. That compile failure is the red (named in RESULT.md).
//
// Everything here runs headless (`Game game(true)`) inside an `IsolatedHome`, so the profile the
// app writes is a temp file, never the developer's.
#include <catch2/catch_all.hpp>

#include "Game.hpp"
#include "Challenge.hpp"
#include "ChallengeManager.hpp"
#include "Constants.hpp"
#include "GameRecord.hpp"
#include "DailyChallenge.hpp"    // Daily::dailyRules -- the fixed set the Daily owns
#include "PresentationLayout.hpp" // isSfmlSafeAscii: the U13 guard on every new label

#include "PlayerProfile.hpp"     // the profile's challenge fields (rides on PlayerProfile's own json include)

#include <cstdint>
#include <algorithm>            // C2b: std::min over the visible-row clip
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include "test_support.hpp"

namespace fs = std::filesystem;

// C2b: the layout cases compare world-unit geometry, so they need Catch's tolerant
// comparator -- the same using-directive tests/test_layout_dump.cpp:29 uses.
using Catch::Approx;

// C2b -- a synthetic KeyPressed(<key>) event, built from an SFML 3 tagged subtype
// exactly like tests/test_input_return_to_main_menu.cpp does for Escape, so the
// switcher cases deliver one real event to the real handler.
static sf::Event keyEvent(sf::Keyboard::Key key)
{
    sf::Event::KeyPressed kp;
    kp.code = key;
    return sf::Event(kp);
}

// A TextEntered event -- the "a key that is not a switch key" control: it must
// reach the handler and change nothing.
static sf::Event textEvent(char16_t ch)
{
    sf::Event::TextEntered te;
    te.unicode = ch;
    return sf::Event(te);
}

// All seven fields a Constraint may overlay, compared field by field (GameRules has no operator==,
// and adding one to a read-only header is not this round's to do).
static bool sameRules(const GameRules& a, const GameRules& b)
{
    return a.numDecks == b.numDecks && a.dealerStandsOnSoft17 == b.dealerStandsOnSoft17 &&
        a.doublesAfterSplitAllowed == b.doublesAfterSplitAllowed && a.resplitAcesAllowed == b.resplitAcesAllowed &&
        a.resplitTensAllowed == b.resplitTensAllowed && a.surrenderType == b.surrenderType &&
        a.maxSplitHands == b.maxSplitHands;
}

// ---------------------------------------------------------------------------
// The seven fields a Constraint may overlay (Challenge's Constraint::FieldMask), as a per-field
// comparison so "differs from the player's rules on EXACTLY the flagged fields" is a real
// assertion. A constraint that is only a label -- the feature's most likely failure mode -- fails
// here rather than passing a whole-struct equality.
// ---------------------------------------------------------------------------
static bool rulesMatchOutsideFlags(const GameRules& got, const GameRules& base, std::uint32_t mask)
{
    using C = Constraint; // the FieldMask enum lives on Challenge's Constraint
    if (mask & C::kNumDecks)
    {
        if (got.numDecks == base.numDecks)
            return false; // the flagged field MUST reach the table
    }
    else if (got.numDecks != base.numDecks)
        return false;

    if (mask & C::kDealerStandsOnSoft17)
    {
        if (got.dealerStandsOnSoft17 == base.dealerStandsOnSoft17)
            return false;
    }
    else if (got.dealerStandsOnSoft17 != base.dealerStandsOnSoft17)
        return false;

    if (mask & C::kDoublesAfterSplit)
    {
        if (got.doublesAfterSplitAllowed == base.doublesAfterSplitAllowed)
            return false;
    }
    else if (got.doublesAfterSplitAllowed != base.doublesAfterSplitAllowed)
        return false;

    if (mask & C::kResplitAces)
    {
        if (got.resplitAcesAllowed == base.resplitAcesAllowed)
            return false;
    }
    else if (got.resplitAcesAllowed != base.resplitAcesAllowed)
        return false;

    if (mask & C::kResplitTens)
    {
        if (got.resplitTensAllowed == base.resplitTensAllowed)
            return false;
    }
    else if (got.resplitTensAllowed != base.resplitTensAllowed)
        return false;

    if (mask & C::kSurrenderType)
    {
        if (got.surrenderType == base.surrenderType)
            return false;
    }
    else if (got.surrenderType != base.surrenderType)
        return false;

    if (mask & C::kMaxSplitHands)
    {
        if (got.maxSplitHands == base.maxSplitHands)
            return false;
    }
    else if (got.maxSplitHands != base.maxSplitHands)
        return false;

    return true;
}

// ---------------------------------------------------------------------------
// The app's own save path under an IsolatedHome -- what a real visit would write.
// ---------------------------------------------------------------------------
static fs::path appProfilePath(const fs::path& home)
{
    return home / ".local/share/blackjack/saves/player_profile.json";
}

// The profile's CHALLENGE state as a canonical string -- the part a challenge is allowed to write.
// The Daily's one-attempt gate legitimately rewrites the career file's Daily keys (SessionLifecycle
// line 435-438), so a whole-file md5 across a Daily run is false by construction; the rule-5 claim
// at stake is that a challenge armed before a Daily writes NO challenge state. (Decision recorded in
// RESULT.md.)
static std::string challengeStateOf(const fs::path& path)
{
    std::ifstream in(path);
    nlohmann::json j;
    if (!(in >> j))
        return "<no profile>";
    std::ostringstream out;
    out << (j.contains("challengesMetIds") ? j["challengesMetIds"].dump() : std::string("null"))
        << (j.contains("challengeProgress") ? j["challengeProgress"].dump() : std::string("null"));
    return out.str();
}

// A whole file as a string -- the byte-identity check.
static std::string readFile(const fs::path& path)
{
    std::ifstream in(path);
    if (!in)
        return {};
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// ---------------------------------------------------------------------------
// Arming applies the constraint to the NEXT shoe and tags its record. The constraint reaching the
// table is the feature's most likely failure mode (a label that changes nothing), so the rules are
// compared field by field against the player's own.
// ---------------------------------------------------------------------------
TEST_CASE("[ChallengeScreen] arming applies the constraint to the next shoe and tags its record", "[ChallengeScreen][Arm]")
{
    test_support::IsolatedHome home("challenge_screen_arm");
    Game game(true);

    const GameRules playerRules = game.getGameRulesForTest();
    REQUIRE(game.armChallengeForTest(0)); // id 0: two decks + surrender off
    const ChallengeDef* def = Challenge::find(0);
    REQUIRE(def != nullptr);
    CHECK(game.activeChallengeForTest() == 0);

    game.startNewShoeWithSeedForTest(1234ULL);

    // The constraint reached the table: the played rules differ from the player's on EXACTLY the
    // flagged fields -- a constraint that is only a label fails here.
    CHECK(rulesMatchOutsideFlags(game.getGameRulesForTest(), playerRules, def->constraint.applies));

    // The record carries the tag (B6a's field, stamped at shoe creation by B6b).
    const ShoeRecord played = game.currentShoeRecordForTest();
    CHECK(played.underConstraint == true);
    CHECK(played.constraintId == 0);
}

// ---------------------------------------------------------------------------
// Disarming leaves the NEXT shoe under the player's own rules and clears the tag.
// ---------------------------------------------------------------------------
TEST_CASE("[ChallengeScreen] disarming leaves the shoe under the player's own rules and clears the tag", "[ChallengeScreen][Disarm]")
{
    test_support::IsolatedHome home("challenge_screen_disarm");
    Game game(true);

    const GameRules playerRules = game.getGameRulesForTest();
    REQUIRE(game.armChallengeForTest(0));
    game.startNewShoeWithSeedForTest(1234ULL);
    CHECK(game.currentShoeRecordForTest().underConstraint == true);

    game.disarmChallengeForTest();
    CHECK(game.activeChallengeForTest() == -1);

    game.startNewShoeWithSeedForTest(4321ULL);
    const GameRules plain = game.getGameRulesForTest();
    CHECK(plain.numDecks == playerRules.numDecks);
    CHECK(plain.surrenderType == playerRules.surrenderType);
    CHECK(plain.maxSplitHands == playerRules.maxSplitHands);
    CHECK(plain.dealerStandsOnSoft17 == playerRules.dealerStandsOnSoft17);
    CHECK(plain.doublesAfterSplitAllowed == playerRules.doublesAfterSplitAllowed);
    CHECK(plain.resplitAcesAllowed == playerRules.resplitAcesAllowed);
    CHECK(plain.resplitTensAllowed == playerRules.resplitTensAllowed);
    CHECK(game.currentShoeRecordForTest().underConstraint == false);
    CHECK(game.currentShoeRecordForTest().constraintId == -1);
}

// ---------------------------------------------------------------------------
// The Daily is never offered a challenge (B6 hard rule 4 -- a rule, not a v1 shortcut, and it is
// said in the UI in the exact locked phrase). armChallenge() refuses while dailyActive_, and a
// Daily's rules are its own fixed set, never an overlay.
// ---------------------------------------------------------------------------
TEST_CASE("[ChallengeScreen] the Daily is never offered a challenge", "[ChallengeScreen][Daily]")
{
    test_support::IsolatedHome home("challenge_screen_daily");
    Game game(true);

    game.startDailySession("2026-11-21", false);
    CHECK(game.dailyActive() == true);
    CHECK(game.activeChallengeForTest() == -1);
    CHECK(game.armChallengeForTest(0) == false); // arm refuses while a Daily is running
    CHECK(game.activeChallengeForTest() == -1);

    // The Daily's rules are its own fixed set -- an armed constraint never reaches them.
    const GameRules daily = game.getGameRulesForTest();
    CHECK(sameRules(daily, Daily::dailyRules()));
}

// ---------------------------------------------------------------------------
// The streak readout comes from the manager's currentStreak/bestStreak -- one source of truth, no
// second counter. The screen's numbers are asserted to BE the manager's, and the streak moves only
// at the shoe boundary (a continuation moves nothing, which test_challenge_streak.cpp already locks
// for the manager itself).
// ---------------------------------------------------------------------------
TEST_CASE("[ChallengeScreen] the streak readout comes from currentStreak/bestStreak", "[ChallengeScreen][Streak]")
{
    test_support::IsolatedHome home("challenge_screen_streak");
    Game game(true);
    REQUIRE(game.armChallengeForTest(0));

    // The screen's numbers ARE the manager's -- the accessors below are the manager's own readouts,
    // not a second counter kept for the screen.
    CHECK(game.challengeCurrentStreakForTest(0) == game.challengeManagerForTest().currentStreak(0));
    CHECK(game.challengeBestStreakForTest(0) == game.challengeManagerForTest().bestStreak(0));
    CHECK(game.challengeCurrentStreakForTest(0) == 0);

    // Drive a real shoe through the round machine so the boundary resolves the predicate.
    game.startNewShoeWithSeedForTest(77ULL);
    game.startTestRound();
    game.testPlayer(0).setPersistable(true);
    for (int r = 0; r < 12; ++r)
    {
        if (r > 0)
            game.nextRoundForTest();
        game.confirmBet();
        game.stand();
        test_support::settleRound(game);
    }

    // The boundary is the ONE place a streak moves: the finished shoe is booked, the verdict is
    // surfaced, and the readout follows the manager.
    const ShoeRecord finished = game.currentShoeRecordForTest();
    CHECK(game.challengeCurrentStreakForTest(0) == game.challengeManagerForTest().currentStreak(0));
    CHECK(game.challengeBestStreakForTest(0) >= game.challengeCurrentStreakForTest(0));
    CHECK(finished.underConstraint == true); // the booked shoe carries the tag into the history
}

// ---------------------------------------------------------------------------
// Rule 5 (a session that opts out leaves the file untouched byte for byte) + the B25 rule (a
// session-scoped preference set on one entry is cleared on EVERY other entry).
//
// DECISION (recorded in RESULT.md): "byte-identical" is asserted over the profile's CHALLENGE
// state, not over the whole file, for the Daily half. The Daily's one-attempt gate rewrites the
// career file's Daily keys on every entry (SessionLifecycle.cpp:435-438 -- beginDailyShoe writes
// dailyStartedOn/dailyActiveSeed/dailyActiveDateKey), so a whole-file md5 across a Daily run is
// false BY CONSTRUCTION, before any challenge code exists. The claim at stake -- the one a
// challenge could break -- is that a challenge armed before a Daily writes NO challenge state.
// The visit half IS asserted over the whole file: a screen is a view and writes nothing.
// ---------------------------------------------------------------------------
TEST_CASE("[ChallengeScreen] a Daily run with a challenge armed leaves the saved profile byte-identical", "[ChallengeScreen][Rule5]")
{
    test_support::IsolatedHome home("challenge_screen_rule5");
    // IsolatedHome is an RAII HOME guard, not a path: the accessor is path(), the convention every
    // other profile test in the suite already uses (test_challenge.cpp:296, test_challenge_streak.cpp:121).
    const fs::path path = appProfilePath(home.path());

    // Seed a profile that HAS challenge state, so "unchanged" cannot pass vacuously.
    PlayerProfile seeded("Ada");
    seeded.challengesMetIds = std::vector<int>(1, 0);
    seeded.challengeProgress.push_back(ChallengeProgress{0, 2, 2});
    seeded.save(path.string());

    const std::string beforeBytes = readFile(path);
    const std::string beforeChallenge = challengeStateOf(path);

    // The visit: arm, move the cursor, disarm. A screen is a view; it writes nothing.
    Game game(true);
    REQUIRE(game.armChallengeForTest(0));
    game.setChallengeCursorForTest(2);
    CHECK(game.challengeCursorForTest() == 2);
    game.disarmChallengeForTest();
    game.saveProgress(); // an ordinary save on the way out -- the ONE write path

    const std::string afterBytes = readFile(path);
    CHECK(afterBytes == beforeBytes); // byte-identical across the visit

    // The Daily: a challenge armed before the entry is cleared BY the entry (B25), and the Daily
    // writes no challenge state.
    Game daily(true);
    REQUIRE(daily.armChallengeForTest(0));
    daily.startDailySession("2026-11-21", false);
    CHECK(daily.activeChallengeForTest() == -1); // cleared on the other entry, not leaked
    CHECK(challengeStateOf(path) == beforeChallenge); // the challenge wrote nothing
}

// ===========================================================================
// C2b (critiques.MD:9) -- the Achievements screen's CHALLENGES section has no
// room: it lived in the leftover sliver between the last achievement row and the
// footer, at a 13 window-pixel floor. And there is no way to reach one section
// without the other. Two tagged groups, both red before this round's code:
//
//   `Achievements:room:`      -- a PURE PresentationLayout::achievementsLayout
//                                (worldW, worldH, rowCount, section) gives BOTH
//                                sections the whole list band: a pitch at or
//                                above the new 26-unit WORLD-UNIT floor (not the
//                                13 px one), no overlap between the two sections'
//                                bands and the footer, and a band at least half
//                                the list height. Asserted at 1280x720 AND
//                                1024x640 -- never at 1600x900, where window
//                                pixels and world units coincide and a pixel bug
//                                hides.
//
//   `Achievements:switcher:`  -- the section is STATE INSIDE AppMode::Achievements:
//                                a pure two-value state on InputHandler that Left/Right
//                                (Tab also accepted) cycles, that is remembered
//                                while inside the screen, that resets on menu entry,
//                                and that never becomes a new AppMode value.
//
// RED BEFORE THE CODE: PresentationLayout::achievementsLayout,
// PresentationLayout::AchievementsSection and InputHandler::achievementsSection
// do not exist, so this TU does not compile -- the compile failure naming the
// missing layout symbol IS the red, and `ctest -R "Achievements:room:"` /
// `-R "Achievements:switcher:"` match nothing.
// ===========================================================================

// The two bands of one screen as rects, for the overlap predicates.
static sf::Rect<float> bandRect(const PresentationLayout::AchievementsLayout &L)
{
    return sf::Rect<float>(sf::Vector2f(0.f, L.bandTop),
                           sf::Vector2f(L.nameX + 600.f, L.bandBottom - L.bandTop));
}

TEST_CASE("Achievements:room: the challenges band owns the whole list band at 1280x720",
          "[C2b][Achievements][room][layout]")
{
    // World units, never window pixels: 1280x720 is a size OTHER than the 1600x900
    // default, so a fixed-pitch bug cannot hide behind a letterbox.
    const float w = 1280.f, h = 720.f;
    const int chCount = static_cast<int>(Challenge::table().size());

    const PresentationLayout::AchievementsLayout ach =
        PresentationLayout::achievementsLayout(w, h, 12, PresentationLayout::AchievementsSection::Achievements);
    const PresentationLayout::AchievementsLayout ch =
        PresentationLayout::achievementsLayout(w, h, chCount, PresentationLayout::AchievementsSection::Challenges);

    // The band is the WHOLE list band -- the challenges are no longer the leftover
    // sliver under the achievement rows -- and it ends above the footer line by the
    // gap the layout promises.
    CHECK(ch.bandTop == Approx(ach.bandTop).margin(0.01f));
    CHECK(ch.bandBottom == Approx(ach.bandBottom).margin(0.01f));
    CHECK(ch.bandBottom < ch.footerY);
    CHECK(ch.footerY - ch.bandBottom >= PresentationLayout::kListFooterGap);

    // Every row the renderer would draw clears the footer by the promised gap.
    const int drawn = std::min(chCount, ch.visibleRows);
    REQUIRE(drawn >= 2);
    const float lastRowY = ch.startRowY + static_cast<float>(drawn - 1) * ch.rowHeight;
    CHECK(ch.footerY - lastRowY >= PresentationLayout::kListFooterGap);

    // The band stays inside the world.
    CHECK(PresentationLayout::rectInside(bandRect(ch), sf::Rect<float>(sf::Vector2f(0.f, 0.f), sf::Vector2f(w, h))));
}

TEST_CASE("Achievements:room: the challenges pitch clears the 26-unit floor at 1024x640",
          "[C2b][Achievements][room][layout]")
{
    const float w = 1024.f, h = 640.f;
    const int chCount = static_cast<int>(Challenge::table().size());

    const PresentationLayout::AchievementsLayout ch =
        PresentationLayout::achievementsLayout(w, h, chCount, PresentationLayout::AchievementsSection::Challenges);

    // The new floor, in WORLD units, replaces the renderer's 13 px kMinChallengeLine.
    CHECK(ch.rowHeight >= PresentationLayout::kAchievementsMinLineHeight);
    CHECK(ch.rowHeight <= PresentationLayout::kAchievementsMaxLineHeight);
    CHECK(ch.rowHeight > 13.f); // the old floor, stated as a number so the claim cannot pass vacuously

    // The same promise on the achievements section, and the pitch is DERIVED: a
    // taller world gives a taller row until the ceiling is reached.
    const PresentationLayout::AchievementsLayout tall =
        PresentationLayout::achievementsLayout(w, 1200.f, chCount, PresentationLayout::AchievementsSection::Challenges);
    CHECK(tall.rowHeight >= ch.rowHeight);

    const PresentationLayout::AchievementsLayout ach =
        PresentationLayout::achievementsLayout(w, h, 12, PresentationLayout::AchievementsSection::Achievements);
    CHECK(ach.rowHeight >= PresentationLayout::kAchievementsMinLineHeight);
    CHECK(ach.visibleRows >= 1);
    CHECK(ach.fits);
}

TEST_CASE("Achievements:room: the challenges band is at least half the list height and overlaps no band",
          "[C2b][Achievements][room][layout]")
{
    // Both sizes the acceptance names; the room must hold at each.
    const float sizes[][2] = {{1280.f, 720.f}, {1024.f, 640.f}};
    const int chCount = static_cast<int>(Challenge::table().size());

    for (const float *s : sizes)
    {
        const float w = s[0], h = s[1];
        const PresentationLayout::AchievementsLayout ach =
            PresentationLayout::achievementsLayout(w, h, 12, PresentationLayout::AchievementsSection::Achievements);
        const PresentationLayout::AchievementsLayout ch =
            PresentationLayout::achievementsLayout(w, h, chCount, PresentationLayout::AchievementsSection::Challenges);

        // The challenges band is the whole list band, so it is never a minority of
        // it -- the old leftover sliver was, which is exactly what this catches.
        CHECK(ch.bandBottom - ch.bandTop >= 0.5f * ach.listHeight);
        CHECK(ch.listHeight >= PresentationLayout::kAchievementsMinLineHeight * 2.f);

        // One screen, two sections: the bands are the SAME band, so neither can
        // collide with the other or with the footer line.
        CHECK(!PresentationLayout::rectsOverlap(bandRect(ach), sf::Rect<float>(sf::Vector2f(0.f, ch.footerY), sf::Vector2f(w, 24.f))));
        CHECK(!PresentationLayout::rectsOverlap(bandRect(ch), sf::Rect<float>(sf::Vector2f(0.f, ch.footerY), sf::Vector2f(w, 24.f))));
        CHECK(ch.bandBottom <= ach.bandBottom + 0.01f);
    }
}

TEST_CASE("Achievements:switcher: Left/Right cycles Achievements -> Challenges -> Achievements",
          "[C2b][Achievements][switcher]")
{
    test_support::IsolatedHome home("c2b_switcher_cycle");
    Game game(true); // headless
    InputHandler input(game);

    CHECK(input.achievementsSection() == PresentationLayout::AchievementsSection::Achievements);

    // The key the on-screen harness can actually press (its KEY table has Left/Right,
    // not Tab) moves the section, and the label the screen draws follows it.
    input.processAchievementEvents(keyEvent(sf::Keyboard::Key::Right));
    CHECK(input.achievementsSection() == PresentationLayout::AchievementsSection::Challenges);
    CHECK(std::string(PresentationLayout::achievementsSectionLabel(input.achievementsSection())) == "Challenges");

    input.processAchievementEvents(keyEvent(sf::Keyboard::Key::Left));
    CHECK(input.achievementsSection() == PresentationLayout::AchievementsSection::Achievements);
    CHECK(std::string(PresentationLayout::achievementsSectionLabel(input.achievementsSection())) == "Achievements");

    // Tab is accepted too, for keyboard users whose layout has no Left/Right habit
    // here -- the same two-value cycle, so it cannot drift from the arrow keys.
    input.processAchievementEvents(keyEvent(sf::Keyboard::Key::Tab));
    CHECK(input.achievementsSection() == PresentationLayout::AchievementsSection::Challenges);
    input.processAchievementEvents(keyEvent(sf::Keyboard::Key::Tab));
    CHECK(input.achievementsSection() == PresentationLayout::AchievementsSection::Achievements);

    // The pure cycle itself, with no Game involved.
    const auto a = PresentationLayout::AchievementsSection::Achievements;
    const auto c = PresentationLayout::AchievementsSection::Challenges;
    CHECK(PresentationLayout::nextAchievementsSection(a) == c);
    CHECK(PresentationLayout::nextAchievementsSection(c) == a);
    CHECK(PresentationLayout::prevAchievementsSection(a) == c);
    CHECK(PresentationLayout::prevAchievementsSection(c) == a);
}

TEST_CASE("Achievements:switcher: the section is sticky inside the screen and resets on entry",
          "[C2b][Achievements][switcher]")
{
    test_support::IsolatedHome home("c2b_switcher_sticky");
    Game game(true);
    InputHandler input(game);

    input.processAchievementEvents(keyEvent(sf::Keyboard::Key::Right));
    CHECK(input.achievementsSection() == PresentationLayout::AchievementsSection::Challenges);

    // A key that is not a switch key must not disturb the section -- the state is
    // sticky inside the screen, not recomputed per frame.
    input.processAchievementEvents(keyEvent(sf::Keyboard::Key::Up));
    input.processAchievementEvents(keyEvent(sf::Keyboard::Key::Down));
    input.processAchievementEvents(keyEvent(sf::Keyboard::Key::Enter));
    input.processAchievementEvents(textEvent('x'));
    CHECK(input.achievementsSection() == PresentationLayout::AchievementsSection::Challenges);

    // Escape still leaves the screen the shared way.
    input.processAchievementEvents(keyEvent(sf::Keyboard::Key::Escape));
    CHECK(game.getAppModeForTest() == AppMode::MainMenu);
    CHECK(game.menuSelectionForTest() == MenuOption::PlayGame);

    // Re-entering the screen from the main menu starts on Achievements, so the
    // section is a per-visit state and never leaks across visits.
    input.setAchievementsSectionForTest(PresentationLayout::AchievementsSection::Challenges);
    CHECK(input.achievementsSectionForTest() == PresentationLayout::AchievementsSection::Challenges);
    game.setAppModeForTest(AppMode::MainMenu);
    game.setMenuSelectionForTest(MenuOption::Achievements);
    input.openAchievementsForTest();
    CHECK(game.getAppModeForTest() == AppMode::Achievements);
    CHECK(input.achievementsSection() == PresentationLayout::AchievementsSection::Achievements);
}

TEST_CASE("Achievements:switcher: both sections live on ONE screen and AppMode gains no value",
          "[C2b][Achievements][switcher]")
{
    // Appended, never inserted: Simulation stays the LAST AppMode, so the switcher
    // added no mode -- the two sections are STATE inside AppMode::Achievements.
    CHECK(static_cast<int>(AppMode::Simulation) == static_cast<int>(AppMode::ReplayFork) + 1);
    CHECK(static_cast<int>(AppMode::Achievements) < static_cast<int>(AppMode::Simulation));

    // The label table the switcher draws from is ASCII, and names the two sections
    // that already exist -- it does not invent a third screen.
    CHECK(PresentationLayout::isSfmlSafeAscii(PresentationLayout::achievementsSectionLabel(
        PresentationLayout::AchievementsSection::Achievements)));
    CHECK(PresentationLayout::isSfmlSafeAscii(PresentationLayout::achievementsSectionLabel(
        PresentationLayout::AchievementsSection::Challenges)));
    CHECK(std::string(PresentationLayout::achievementsSectionLabel(PresentationLayout::AchievementsSection::Achievements)) !=
          std::string(PresentationLayout::achievementsSectionLabel(PresentationLayout::AchievementsSection::Challenges)));

    // One screen: entering it is the existing main-menu row, and switching inside
    // it never changes appMode.
    test_support::IsolatedHome home("c2b_one_screen");
    Game game(true);
    InputHandler input(game);
    game.setAppModeForTest(AppMode::MainMenu);
    game.setMenuSelectionForTest(MenuOption::Achievements);
    input.openAchievementsForTest();
    CHECK(game.getAppModeForTest() == AppMode::Achievements);
    input.processAchievementEvents(keyEvent(sf::Keyboard::Key::Right));
    CHECK(game.getAppModeForTest() == AppMode::Achievements);
    input.processAchievementEvents(keyEvent(sf::Keyboard::Key::Left));
    CHECK(game.getAppModeForTest() == AppMode::Achievements);
    CHECK(input.achievementsSection() == PresentationLayout::AchievementsSection::Achievements);
}