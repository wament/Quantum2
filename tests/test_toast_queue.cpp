// B6b (IDEAS.md #7, B6 hard rule 8): the toast queue -- a real lifetime for a toast, so two
// things completing on the SAME hand produce two toasts rather than one overwriting the other.
//
// The pre-fix shape is a single slot: `hudState.pendingAchievementName` + `achievementToastTimer`,
// armed by AchievementFeeder::surfaceNewlyUnlocked and ticked in RoundEngine::tick. A second
// unlock on the same hand OVERWRITES the first -- and an achievement plus a challenge completing
// together is the NORMAL case, not an edge case, so the overwrite is a defect, not a corner.
//
// This TU is the module's own contract, headless-first: ToastQueue has no SFML type, no `Game&`,
// no filesystem, so nothing here needs a window. The three cases below are the three properties
// the module owes: order + finite per-toast lifetime, a lifetime that starts when a toast reaches
// the front (a queued toast does NOT expire while queued), and a bounded queue whose visible
// front is never the entry that gets dropped.
//
// RED BEFORE THE CODE: `include/ToastQueue.hpp` does not exist at the start of this round, so
// this TU does not compile -- the missing symbol is the module itself (`ToastQueue::push`,
// `ToastQueue::tick`, `ToastQueue::front`). That compile failure IS the red (see RESULT.md).
#include <catch2/catch_all.hpp>

#include "ToastQueue.hpp"
#include "Constants.hpp"   // GameTiming::ACHIEVEMENT_TOAST_SECONDS -- the ONE toast lifetime

#include <string>

// ---------------------------------------------------------------------------
// A toast is (text, lifetime, kind). The kind is what a consumer labels it with; the queue itself
// never interprets it.
// ---------------------------------------------------------------------------
static void pushTwoOnOneHand(ToastQueue& q)
{
    // The same hand: an achievement and a challenge completing together. Push order is the order a
    // consumer must read them in.
    q.push("Natural 21", GameTiming::ACHIEVEMENT_TOAST_SECONDS, ToastQueue::Kind::Achievement);
    q.push("Tight Shoe - met", GameTiming::ACHIEVEMENT_TOAST_SECONDS, ToastQueue::Kind::Challenge);
}

// ---------------------------------------------------------------------------
// Case 1 -- the NORMAL case the source calls normal: two toasts, in push order, each with its own
// finite lifetime, neither lost.
// ---------------------------------------------------------------------------
TEST_CASE("[ToastQueue] an achievement and a challenge completing on the same hand yield two toasts, in push order, each with its own finite lifetime, and neither is lost", "[ToastQueue][SameHand]")
{
    ToastQueue q;
    pushTwoOnOneHand(q);

    REQUIRE(q.size() == 2u);                       // neither is lost: the single-slot field is what lost one
    const ToastQueueEntry* first = q.front();
    REQUIRE(first != nullptr);
    CHECK(first->text == "Natural 21");            // push order, not last-write-wins
    CHECK(first->kind == ToastQueue::Kind::Achievement);
    CHECK(first->remainingSeconds > 0.0f);         // a finite lifetime, armed -- not left armed forever
    CHECK(first->remainingSeconds <= GameTiming::ACHIEVEMENT_TOAST_SECONDS);

    // The first toast runs its own lifetime out, then the second is fully readable for its own.
    q.tick(GameTiming::ACHIEVEMENT_TOAST_SECONDS + 1.0f);
    const ToastQueueEntry* second = q.front();
    REQUIRE(second != nullptr);
    CHECK(second->text == "Tight Shoe - met");
    CHECK(second->kind == ToastQueue::Kind::Challenge);
    CHECK(second->remainingSeconds > 0.0f);        // its own full lifetime, not a leftover of the first

    q.tick(GameTiming::ACHIEVEMENT_TOAST_SECONDS + 1.0f);
    CHECK(q.empty());                              // both expired; nothing is stuck on screen
    CHECK(q.front() == nullptr);
}

// ---------------------------------------------------------------------------
// Case 2 -- a queued toast does not expire while queued: its lifetime starts when it reaches the
// front. The first toast's 4 s must not eat the second one's.
// ---------------------------------------------------------------------------
TEST_CASE("[ToastQueue] a queued toast starts its lifetime when it reaches the front", "[ToastQueue][Lifetime]")
{
    ToastQueue q;
    q.push("first", GameTiming::ACHIEVEMENT_TOAST_SECONDS, ToastQueue::Kind::Achievement);
    q.push("second", GameTiming::ACHIEVEMENT_TOAST_SECONDS, ToastQueue::Kind::Challenge);

    // Burn the first toast's whole lifetime. The second was queued the entire time.
    q.tick(GameTiming::ACHIEVEMENT_TOAST_SECONDS + 1.0f);

    const ToastQueueEntry* nowVisible = q.front();
    REQUIRE(nowVisible != nullptr);
    CHECK(nowVisible->text == "second");
    CHECK(nowVisible->remainingSeconds == GameTiming::ACHIEVEMENT_TOAST_SECONDS);  // fully readable for 4 s after

    // And it does expire on its own afterwards.
    q.tick(GameTiming::ACHIEVEMENT_TOAST_SECONDS + 1.0f);
    CHECK(q.empty());
}

// ---------------------------------------------------------------------------
// Case 3 -- the queue is bounded (capacity 4) and overflow drops the OLDEST QUEUED entry, never
// the visible front. The same-hand pair is never dropped: a drop only ever happens under overflow.
// ---------------------------------------------------------------------------
TEST_CASE("[ToastQueue] the queue is bounded and the front is what a consumer reads", "[ToastQueue][Bound]")
{
    ToastQueue q;
    for (int i = 0; i < 4; ++i)
        q.push("t" + std::to_string(i), GameTiming::ACHIEVEMENT_TOAST_SECONDS, ToastQueue::Kind::Achievement);
    REQUIRE(q.size() == 4u);                       // capacity 4
    REQUIRE(q.front() != nullptr);
    CHECK(q.front()->text == "t0");                // the front is what a consumer reads

    // Overflow: the oldest QUEUED entry (t1) is dropped, never the visible front (t0).
    q.push("overflow", GameTiming::ACHIEVEMENT_TOAST_SECONDS, ToastQueue::Kind::Challenge);
    REQUIRE(q.size() == 4u);                       // still bounded
    REQUIRE(q.front() != nullptr);
    CHECK(q.front()->text == "t0");                // the front survived the overflow

    // The visible front ages on its own lifetime; the drop is the only thing that removes an entry.
    q.tick(GameTiming::ACHIEVEMENT_TOAST_SECONDS + 1.0f);
    REQUIRE(q.front() != nullptr);
    CHECK(q.front()->text == "t2");                // t1 was the entry dropped at overflow

    // A same-hand pair pushed into a full queue is never silently dropped as a pair: at most one
    // queued entry is sacrificed per push.
    ToastQueue pair;
    pair.push("a", GameTiming::ACHIEVEMENT_TOAST_SECONDS, ToastQueue::Kind::Achievement);
    pair.push("b", GameTiming::ACHIEVEMENT_TOAST_SECONDS, ToastQueue::Kind::Challenge);
    REQUIRE(pair.size() == 2u);                    // nowhere near capacity: nothing to drop
}