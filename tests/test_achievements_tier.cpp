// D4b -- the achievements tier: the seven simple feats the operator moved OUT of the challenge
// tier ("The challenges your proposed could be good additions to the achievments tab, but are
// two simple for a challenge", R2-2, 2026-11-28) land in the achievements table, which already
// carries twelve. This file is the tier's negative half: an achievement that fires on everything
// is a bug, so every one of the seven is asserted BOTH ways -- unlocked on a sequence that
// satisfies it and CHECK(!isUnlocked(...)) on the stated near miss. Headless, seeded, no window.
//
// The four new signals (doubled / surrendered / stoodSixteenVsTen / shoeDecks) are derived ONLY
// in AchievementFeeder::recordHandAchievements from the record's own cards, action tokens and
// the shoe's own construction -- the same record-derived shape Challenge::factsFromRecord uses.
// Cases 5 and 8 drive that seam through a real Game so the derivation itself is what is
// asserted; the rest feed a HandEvent straight to the manager, the shipped test style.

#include <catch2/catch_all.hpp>

#include "test_support.hpp"

#include "Achievement.hpp"
#include "Card.hpp"
#include "Constants.hpp"
#include "Game.hpp"
#include "GameRecord.hpp"
#include "PlayerProfile.hpp"
#include "PresentationLayout.hpp"
#include "Serialization.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace Constants; // NUM_DECKS is the near-miss deck count for Eight-Deck Debut

namespace {

inline bool anyOf(std::vector<Achievement::Id> ids, Achievement::Id want)
{
    return std::find(ids.begin(), ids.end(), want) != ids.end();
}

// A settled round built from the record's OWN data -- the shape Challenge::factsFromRecord
// reads. `upValue` is the dealer's up-card, `cards` the human's first two cards, `won` the
// HandOutcome's own result flag and `actions` the record's action tokens (the "D" token is
// the one src/Challenge.cpp's doubledHardTenVsTen read looks at).
RoundRecord make_round(int upValue, const std::vector<int>& cardValues, bool won,
                       const std::vector<std::string>& actions, bool surrendered)
{
    RoundRecord round;
    round.dealerCards.push_back(test_support::make_card(upValue, Suit::Clubs));
    round.trueCount = 1.0f;
    HandOutcome human;
    human.playerIndex = 0;
    for (int v : cardValues)
        human.cards.push_back(test_support::make_card(v, Suit::Spades));
    human.wager = 20;
    human.payout = won ? 40 : 0;
    human.won = won;
    human.surrendered = surrendered;
    human.actions = actions;
    round.playerHands.push_back(human);
    return round;
}

// A shoe whose human hand is always a hard 17 (never a pair, never a natural), so driving
// rounds cannot unlock anything by accident -- the shipped neutral-shoe shape.
std::vector<Card> neutral_shoe(int n = 240)
{
    const Suit suits[4] = {Suit::Spades, Suit::Hearts, Suit::Diamonds, Suit::Clubs};
    std::vector<Card> shoe;
    for (int i = 0; i < n; ++i)
        shoe.push_back(test_support::make_card((i % 2 == 0) ? 10 : 7, suits[i % 4]));
    return shoe;
}

// The seven ids this round appends, in table order.
const std::vector<Achievement::Id> newIds = {Achievement::Id::FirstWin, Achievement::Id::TwoInARow,
                                             Achievement::Id::FirstSplit, Achievement::Id::FirstDouble,
                                             Achievement::Id::NoFreeMoney, Achievement::Id::EightDeckDebut,
                                             Achievement::Id::PatiencePays};

} // namespace

// ---------------------------------------------------------------------------
// 1. The table: 19 defs, ids APPENDED above 11, nothing renumbered.
// ---------------------------------------------------------------------------
TEST_CASE("Achievements:tier: the table carries 19 defs with ids appended above 11",
          "[Achievements][tier]")
{
    AchievementManager m;
    CHECK(m.totalAchievements() == 19);
    CHECK(m.unlockedCount() == 0);

    // The twelve shipped ids keep their numbers -- the profile stores ints (toInt/fromInt), so
    // renumbering would silently re-key every saved unlock. The seven new ones sit above 11.
    int seen = 0;
    std::set<int> ids;
    for (const auto& def : m.all())
    {
        const int asInt = Achievement::toInt(def.id);
        CHECK(def.name[0] != '\0');
        CHECK(def.description[0] != '\0');
        CHECK(ids.insert(asInt).second); // every id unique
        if (asInt <= 11)
            CHECK(asInt == seen); // the shipped block is byte-for-byte in place, in order
        else
            CHECK(asInt > 11); // appended, never inserted
        ++seen;
    }
    CHECK(ids.size() == 19u);
    for (auto id : newIds)
        CHECK(!m.isUnlocked(id)); // a fresh manager has none of the seven
}

// ---------------------------------------------------------------------------
// 2. First Win (kFirstWin = 1): the near miss is a round the human did not win.
// ---------------------------------------------------------------------------
TEST_CASE("Achievements:tier: First Win unlocks on a won round and refuses a push or a loss",
          "[Achievements][tier]")
{
    AchievementManager m;
    CHECK(anyOf(m.recordHand({.wonAny = true}), Achievement::Id::FirstWin));
    CHECK(m.isUnlocked(Achievement::Id::FirstWin));

    AchievementManager push;
    CHECK(!anyOf(push.recordHand({.wonAny = false}), Achievement::Id::FirstWin));
    CHECK(!push.isUnlocked(Achievement::Id::FirstWin)); // a push is not a win

    AchievementManager lost;
    for (int i = 0; i < 5; ++i)
        lost.recordHand({.busted = true, .wonAny = false});
    CHECK(!lost.isUnlocked(Achievement::Id::FirstWin)); // five losses: still no first win
}

// ---------------------------------------------------------------------------
// 3. Two In A Row (kWinStreak = 2): the near miss is a broken streak.
// ---------------------------------------------------------------------------
TEST_CASE("Achievements:tier: Two In A Row needs two consecutive wins; win / non-win / win refuses",
          "[Achievements][tier]")
{
    AchievementManager m;
    m.recordHand({.wonAny = true});
    CHECK(anyOf(m.recordHand({.wonAny = true}), Achievement::Id::TwoInARow));
    CHECK(m.isUnlocked(Achievement::Id::TwoInARow));

    AchievementManager broken;
    broken.recordHand({.wonAny = true});
    broken.recordHand({.wonAny = false}); // the streak resets here
    CHECK(!anyOf(broken.recordHand({.wonAny = true}), Achievement::Id::TwoInARow));
    CHECK(!broken.isUnlocked(Achievement::Id::TwoInARow)); // two wins that are not consecutive

    AchievementManager one;
    CHECK(!anyOf(one.recordHand({.wonAny = true}), Achievement::Id::TwoInARow));
    CHECK(!one.isUnlocked(Achievement::Id::TwoInARow)); // one win is not two
}

// ---------------------------------------------------------------------------
// 4. First Split (kFirstSplit = 1): the feat is the ATTEMPT, so a losing split unlocks
//    FirstSplit and must NOT unlock SplitSuccess -- that is the pair-direction proof.
// ---------------------------------------------------------------------------
TEST_CASE("Achievements:tier: First Split unlocks on the attempt; a losing split never unlocks Split Success",
          "[Achievements][tier]")
{
    AchievementManager m;
    CHECK(anyOf(m.recordHand({.splitHand = true, .wonAny = true}), Achievement::Id::FirstSplit));
    CHECK(m.isUnlocked(Achievement::Id::FirstSplit));

    AchievementManager never;
    for (int i = 0; i < 4; ++i)
        never.recordHand({.splitHand = false, .wonAny = true});
    CHECK(!never.isUnlocked(Achievement::Id::FirstSplit)); // four wins, no split

    // The direction the two feats must not agree on: a split that LOST is still a first split.
    AchievementManager lost;
    CHECK(anyOf(lost.recordHand({.splitHand = true, .wonAny = false}), Achievement::Id::FirstSplit));
    CHECK(lost.isUnlocked(Achievement::Id::FirstSplit));
    CHECK(!lost.isUnlocked(Achievement::Id::SplitSuccess)); // the shipped feat still wants the win
}

// ---------------------------------------------------------------------------
// 5. First Double (kFirstDouble = 1): the signal is the record's own "D" action token, so
//    the near miss is a round whose actions carry none -- driven through the real feeder.
// ---------------------------------------------------------------------------
TEST_CASE("Achievements:tier: First Double unlocks from the record's D token and refuses a round without one",
          "[Achievements][tier]")
{
    // The manager-level half: the field itself.
    AchievementManager m;
    CHECK(anyOf(m.recordHand({.doubled = true}), Achievement::Id::FirstDouble));
    CHECK(m.isUnlocked(Achievement::Id::FirstDouble));

    AchievementManager plain;
    for (int i = 0; i < 3; ++i)
        plain.recordHand({.wonAny = true, .doubled = false});
    CHECK(!plain.isUnlocked(Achievement::Id::FirstDouble));

    // The feeder half: the token is what the seam reads, so a record with only "S" never sets it.
    Game game(true);
    test_support::seed_deck(game, neutral_shoe());
    game.startTestRound();
    game.recordHandAchievements(make_round(10, {10, 7}, true, {"S"}, false));
    CHECK(!game.achievementsForTest().isUnlocked(Achievement::Id::FirstDouble));
    game.recordHandAchievements(make_round(10, {10, 7}, true, {"S", "D"}, false));
    CHECK(game.achievementsForTest().isUnlocked(Achievement::Id::FirstDouble));
}

// ---------------------------------------------------------------------------
// 6. No Free Money (kSurrenderFreeShoeRounds = 1): a shoe with zero surrenders. The near
//    miss is a shoe that surrendered ONE hand, and an empty shoe must still resolve nothing.
// ---------------------------------------------------------------------------
TEST_CASE("Achievements:tier: No Free Money wants a played surrender-free shoe; one surrender or an empty shoe refuses",
          "[Achievements][tier]")
{
    AchievementManager m;
    for (int i = 0; i < 4; ++i)
        m.recordHand({.surrendered = false});
    CHECK(anyOf(m.onNewShoe(), Achievement::Id::NoFreeMoney));
    CHECK(m.isUnlocked(Achievement::Id::NoFreeMoney));

    AchievementManager gaveOneUp;
    for (int i = 0; i < 4; ++i)
        gaveOneUp.recordHand({.surrendered = (i == 2)}); // one free hand from the house
    CHECK(!anyOf(gaveOneUp.onNewShoe(), Achievement::Id::NoFreeMoney));
    CHECK(!gaveOneUp.isUnlocked(Achievement::Id::NoFreeMoney));

    // The empty shoe keeps resolving NOTHING -- the shipped gate this feat sits inside of.
    AchievementManager fresh;
    CHECK(fresh.onNewShoe().empty());
    CHECK(!fresh.isUnlocked(Achievement::Id::NoFreeMoney));

    // The counter is per-shoe: a surrender-free shoe must not carry into the next one.
    for (int i = 0; i < 3; ++i)
        m.recordHand({.surrendered = true});
    CHECK(!anyOf(m.onNewShoe(), Achievement::Id::NoFreeMoney)); // this shoe surrendered

    // It is NOT in the reLock list, so the badge stays unlocked after a later boundary.
    AchievementManager badge;
    for (int i = 0; i < 2; ++i)
        badge.recordHand({});
    badge.onNewShoe();
    CHECK(badge.isUnlocked(Achievement::Id::NoFreeMoney));
    for (int i = 0; i < 2; ++i)
        badge.recordHand({.surrendered = true});
    badge.onNewShoe();
    CHECK(badge.isUnlocked(Achievement::Id::NoFreeMoney)); // a permanent badge of honour
}

// ---------------------------------------------------------------------------
// 7. Eight-Deck Debut (kEightDeckShoe = 8): the deck count is the shoe's own construction.
//    Near misses: the Constants::NUM_DECKS default (6) and 0 (unknown).
// ---------------------------------------------------------------------------
TEST_CASE("Achievements:tier: Eight-Deck Debut wants an eight-deck shoe; six decks or an unknown count refuses",
          "[Achievements][tier]")
{
    AchievementManager m;
    for (int i = 0; i < 3; ++i)
        m.recordHand({.shoeDecks = 8});
    CHECK(anyOf(m.onNewShoe(), Achievement::Id::EightDeckDebut));
    CHECK(m.isUnlocked(Achievement::Id::EightDeckDebut));

    AchievementManager six;
    for (int i = 0; i < 3; ++i)
        six.recordHand({.shoeDecks = Constants::NUM_DECKS}); // the shipped default shoe
    CHECK(!anyOf(six.onNewShoe(), Achievement::Id::EightDeckDebut));
    CHECK(!six.isUnlocked(Achievement::Id::EightDeckDebut));

    AchievementManager unknown;
    for (int i = 0; i < 3; ++i)
        unknown.recordHand({.shoeDecks = 0}); // 0 means the feeder did not know
    CHECK(!anyOf(unknown.onNewShoe(), Achievement::Id::EightDeckDebut));
    CHECK(!unknown.isUnlocked(Achievement::Id::EightDeckDebut));

    // The real seam: the count comes from Deck::shoeDecks(), the same value ShoeRecord is
    // stamped from, so a shoe BUILT from eight decks is what unlocks it -- not a literal.
    Game game(true);
    GameRules eight{};
    eight.numDecks = 8;
    game.setGameRulesForTest(eight);
    game.startNewShoeWithSeedForTest(20261129ULL);
    // The shoe really was BUILT from eight decks -- the shipped deck-size read, since Game::deck
    // is private. Deck::shoeDecks() is what the feeder reads, and this is the same construction.
    CHECK(game.deckSizeForTest() == 8 * 52 + 1); // eight decks plus the cut card
    game.startTestRound();
    game.recordHandAchievements(make_round(10, {10, 7}, false, {"S"}, false));
    // Eight-Deck Debut is a shoe-END feat, so it resolves at the boundary (onNewShoe via
    // resetShoeAnalytics), not inline. The feeder set shoe_.shoeDecks from the eight-deck shoe.
    game.startNewShoe();
    CHECK(game.achievementsForTest().isUnlocked(Achievement::Id::EightDeckDebut));
}

// ---------------------------------------------------------------------------
// 8. Patience Pays (kPatienceStands = 1): stand on a hard 16 vs a dealer ten AND win.
//    Near misses: the same stand that LOSES, and a 16 vs a dealer NINE.
// ---------------------------------------------------------------------------
TEST_CASE("Achievements:tier: Patience Pays wants a won hard-16-vs-ten stand; a lost one or 16 vs 9 refuses",
          "[Achievements][tier]")
{
    AchievementManager m;
    CHECK(anyOf(m.recordHand({.wonAny = true, .stoodSixteenVsTen = true}), Achievement::Id::PatiencePays));
    CHECK(m.isUnlocked(Achievement::Id::PatiencePays));

    AchievementManager lost;
    CHECK(!anyOf(lost.recordHand({.wonAny = false, .stoodSixteenVsTen = true}), Achievement::Id::PatiencePays));
    CHECK(!lost.isUnlocked(Achievement::Id::PatiencePays)); // patience alone is not the feat

    AchievementManager neverStood;
    for (int i = 0; i < 3; ++i)
        neverStood.recordHand({.wonAny = true, .stoodSixteenVsTen = false});
    CHECK(!neverStood.isUnlocked(Achievement::Id::PatiencePays));

    // The feeder half: the predicate is the shipped Challenge::factsFromRecord read, so the
    // dealer's up-card is what separates 16 vs 10 from 16 vs 9 -- the record's own cards.
    Game game(true);
    test_support::seed_deck(game, neutral_shoe());
    game.startTestRound();
    game.recordHandAchievements(make_round(9, {10, 6}, true, {"S"}, false)); // 16 vs NINE
    CHECK(!game.achievementsForTest().isUnlocked(Achievement::Id::PatiencePays));
    game.recordHandAchievements(make_round(10, {10, 6}, true, {"S"}, false)); // 16 vs TEN, won
    CHECK(game.achievementsForTest().isUnlocked(Achievement::Id::PatiencePays));
}

// ---------------------------------------------------------------------------
// 9. A new unlock survives save/reload as an INT -- the profile stores no enum-name
//    dependency (toInt/fromInt), which is exactly why appending ids is safe.
// ---------------------------------------------------------------------------
TEST_CASE("Achievements:tier: a new unlock round-trips through the profile as an int",
          "[Achievements][tier][Persistence]")
{
    test_support::IsolatedHome home("tier_int");
    const std::filesystem::path path = home.profilePath();

    std::vector<int> ids; // declared outside the save block so the reload can compare against it
    {
        PlayerProfile p("William");
        p.setBankroll(2500);
        AchievementManager mgr;
        mgr.recordHand({.splitHand = true, .wonAny = true, .doubled = true}); // FirstWin + FirstDouble + FirstSplit
        mgr.persistUnlockedTo(ids);
        p.unlockedAchievementIds = ids;
        CHECK(!ids.empty());
        // The three new feats are among the saved ints -- the profile stores no enum-name
        // dependency, so a new id reaches disk as a plain int exactly like a shipped one does.
        for (auto id : {Achievement::Id::FirstWin, Achievement::Id::FirstSplit, Achievement::Id::FirstDouble})
            CHECK(ids.end() != std::find(ids.begin(), ids.end(), Achievement::toInt(id)));
        p.save(path.string());
    }

    const PlayerProfile loaded = PlayerProfile::load(path.string());
    CHECK(loaded.getBankroll() == 2500);
    // The saved set survives byte-for-byte through the JSON round-trip.
    CHECK(loaded.unlockedAchievementIds == ids);
    for (auto id : {Achievement::Id::FirstWin, Achievement::Id::FirstSplit, Achievement::Id::FirstDouble})
        CHECK(loaded.unlockedAchievementIds.end() !=
                  std::find(loaded.unlockedAchievementIds.begin(), loaded.unlockedAchievementIds.end(),
                            Achievement::toInt(id)));

    AchievementManager mgr;
    mgr.loadUnlockedFrom(loaded.unlockedAchievementIds);
    for (int v : loaded.unlockedAchievementIds)
        CHECK(mgr.isUnlocked(Achievement::fromInt(v))); // the int decodes back to the same id
    CHECK(mgr.unlockedCount() == loaded.unlockedAchievementIds.size());
    CHECK(mgr.totalAchievements() == 19); // the definitions are not touched by a load
    CHECK(mgr.isUnlocked(Achievement::Id::FirstWin)); // a new id survives save/reload
    CHECK(mgr.isUnlocked(Achievement::Id::FirstDouble));
    CHECK(mgr.isUnlocked(Achievement::Id::FirstSplit));
}

// ---------------------------------------------------------------------------
// 10. No new entry duplicates the shipped table. Two of the operator's candidates ARE
//     already shipped -- "Clean Hands / 0 leaks" IS Deviation Free and the "50 perfect
//     hands" tier IS Textbook Player -- so the check is a duplicate check, not an append.
// ---------------------------------------------------------------------------
TEST_CASE("Achievements:tier: no new entry duplicates Deviation Free or Textbook Player",
          "[Achievements][tier][Definitions]")
{
    AchievementManager m;
    const std::string deviationDesc = "Finish a shoe with zero strategy deviations (shoe)";
    const std::string textbookDesc = "Play 50 consecutive hands per basic strategy";
    const std::string deviationName = "Deviation Free";
    const std::string textbookName = "Textbook Player";

    for (auto id : newIds)
    {
        const Achievement& def = m.all()[static_cast<std::size_t>(Achievement::toInt(id))];
        CHECK(def.id == id); // the table order IS the id order -- nothing renumbered
        const std::string name(def.name);
        const std::string description(def.description);
        CHECK(name != deviationName);
        CHECK(name != textbookName);
        CHECK(description != deviationDesc);
        CHECK(description != textbookDesc);
        CHECK(PresentationLayout::isSfmlSafeAscii(name)); // U13: every new name reaches sf::Text as ASCII
        CHECK(PresentationLayout::isSfmlSafeAscii(description));
    }

    // The full 19-row table, printed for RESULT_D4b.md.
    std::printf("ACHIEVEMENT-TABLE (id | name | description)\n");
    for (const auto& def : m.all())
        std::printf("%d | %s | %s\n", Achievement::toInt(def.id), def.name, def.description);
}

// ---------------------------------------------------------------------------
// 11. A non-career session unlocks NOTHING: persistsProgress() is the ONE write
//     predicate, so a drill / Lab / fork / guest / replay session cannot gift a badge.
// ---------------------------------------------------------------------------
TEST_CASE("Achievements:tier: a non-persisting session unlocks none of the seven new feats",
          "[Achievements][tier][PersistsProgress]")
{
    Game game(true);
    test_support::seed_deck(game, neutral_shoe());
    game.startTestRound();

    game.setPersistsProgress(false);
    const std::size_t unlockedBefore = game.achievementsForTest().unlockedCount();
    game.recordHandAchievements(make_round(10, {10, 6}, true, {"S", "D"}, false)); // wins, doubles, never surrenders
    CHECK(game.achievementsForTest().unlockedCount() == unlockedBefore);
    for (auto id : newIds)
        CHECK_FALSE(game.achievementsForTest().isUnlocked(id));

    // Control: the same round through the same call, with the predicate on, does unlock.
    game.setPersistsProgress(true);
    game.recordHandAchievements(make_round(10, {10, 6}, true, {"S", "D"}, false));
    CHECK(game.achievementsForTest().isUnlocked(Achievement::Id::FirstWin));
    CHECK(game.achievementsForTest().isUnlocked(Achievement::Id::FirstDouble));
}

// ---------------------------------------------------------------------------
// 12. The list still fits at 19 rows. Measured, not assumed: 1280x720 gives pitch 30.74
//     and 1024x640 gives 26.53, both above the 26-world-unit floor -- the untouched
//     function is what is asserted, so this case is a proof, not a new layout.
// ---------------------------------------------------------------------------
TEST_CASE("Achievements:tier: the list layout fits all 19 rows at 1280x720 and 1024x640",
          "[Achievements][tier][Layout]")
{
    AchievementManager m;
    const int rows = m.totalAchievements();
    CHECK(rows == 19);

    for (const float w : {1280.f, 1024.f})
    {
        const float h = w >= 1200.f ? 720.f : 640.f;
        const PresentationLayout::AchievementsLayout L =
            PresentationLayout::achievementsLayout(w, h, rows, PresentationLayout::AchievementsSection::Achievements);
        CHECK(L.visibleRows >= rows);
        CHECK(L.fits);
        CHECK(L.rowHeight >= PresentationLayout::kAchievementsMinLineHeight); // the world-unit floor
        std::printf("layout %gx%g: rowHeight=%.6f visibleRows=%d fits=%d\n", w, h, L.rowHeight, L.visibleRows,
                    L.fits ? 1 : 0);
    }

    for (auto id : newIds)
    {
        const Achievement& def = m.all()[static_cast<std::size_t>(Achievement::toInt(id))];
        CHECK(def.name[0] != '\0');
        CHECK(PresentationLayout::isSfmlSafeAscii(std::string(def.name)));
    }
}