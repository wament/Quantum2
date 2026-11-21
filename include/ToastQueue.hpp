// B6b (IDEAS.md #7, B6 hard rule 8): a toast queue with a REAL lifetime.
//
// The pre-fix shape is a single slot -- `HUDState::pendingAchievementName` + `achievementToastTimer`,
// armed by AchievementFeeder and ticked in RoundEngine::tick. Two things completing on the SAME hand
// is the NORMAL case, not an edge case (an achievement and a challenge completing together), and the
// single slot makes the second one OVERWRITE the first: the earlier toast is simply lost. This module
// exists to kill exactly that defect -- queue, timer, order and lifetime in one change.
//
// Headless-first (rule 7): no SFML type, no `Game&`, no filesystem. The queue owns an ordered set of
// notifications with per-entry lifetimes; the presentation of one (which field it is mirrored into,
// which banner draws it) stays with the caller. `GameTiming::ACHIEVEMENT_TOAST_SECONDS` is the ONE
// lifetime both kinds use -- the caller passes it, this module never invents a second number.
#pragma once

#include <string>
#include <vector>
#include <cstddef>

// What kind of notification a toast is. Appended values only -- a new kind must not renumber the
// existing ones, exactly as Achievement::Id and ChallengeDef::id are append-only.
enum class ToastKind : int
{
    Achievement = 0, // an achievement just unlocked
    Challenge = 1,   // a challenge verdict: met, or a near-miss with its margin
};

// One notification. `remainingSeconds` is what is left of the VISIBLE lifetime; it is 0 while an
// entry is still queued, because a queued toast's lifetime has not started (the rule this module
// exists for: a toast's lifetime starts when it reaches the front). `fullSeconds` is the lifetime
// armed on entry, kept so a consumer can report what a toast's total readable window was.
struct ToastQueueEntry
{
    std::string text;
    ToastKind kind = ToastKind::Achievement;
    float remainingSeconds = 0.0f;
    float fullSeconds = 0.0f;
};

class ToastQueue
{
  public:
    // The kind space, spelled the way a consumer reads it (`ToastQueue::Kind::Achievement`) so the
    // enum cannot be confused with any other Kind in the tree (Challenge's Kind is a different thing).
    using Kind = ToastKind;

    // The bound. Four is enough for the realistic worst case (one hand unlocking several achievements
    // plus a challenge verdict) and small enough that an old toast can never pile up unbounded.
    static constexpr std::size_t kCapacity = 4u;

    // --- The queue ----------------------------------------------------------
    // Push at the back. If the queue is full, the OLDEST QUEUED entry is dropped -- never the
    // visible front, which is what a consumer is reading right now. A push that fits drops nothing,
    // so a same-hand pair is never sacrificed.
    void push(const std::string& text, float lifetimeSeconds, Kind kind);

    // Advance the VISIBLE toast's lifetime by `deltaSeconds`. Only the front ages: an entry behind
    // it has not started, so it cannot expire while queued. An entry whose lifetime reaches 0 is
    // retired, and the next entry (if any) starts its own full lifetime at that moment.
    void tick(float deltaSeconds);

    // What a consumer reads: the visible front, or nullptr when nothing is on screen.
    const ToastQueueEntry* front() const;

    std::size_t size() const { return entries_.size(); }
    bool empty() const { return entries_.empty(); }

    // Drop everything on screen (a session boundary, a quit). The queue never decides this itself.
    void clear() { entries_.clear(); }

  private:
    std::vector<ToastQueueEntry> entries_;
};