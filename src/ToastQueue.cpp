// B6b (IDEAS.md #7, B6 hard rule 8): the toast queue's implementation. Pure module -- no SFML, no
// `Game&`, no filesystem. The queue owns order and per-entry lifetimes; the caller owns what a toast
// is drawn as and for how long it is visible on which field.
#include "ToastQueue.hpp"

#include <algorithm>

// --- push ------------------------------------------------------------------
// FIFO at the back. Overflow drops the OLDEST QUEUED entry -- never the visible front, which is
// what a consumer is reading right now. A new entry's lifetime is NOT armed here: it is armed when
// the entry reaches the front (see startAtFront()), which is what keeps a queued toast from
// expiring while it waits.
void ToastQueue::push(const std::string& text, float lifetimeSeconds, Kind kind)
{
    if (entries_.size() >= kCapacity)
    {
        // The front is index 0 and is never the sacrifice: with a non-empty queue the oldest QUEUED
        // entry is index 1. An empty queue cannot be at capacity, so front() is always safe here.
        if (!entries_.empty())
            entries_.erase(entries_.begin() + 1);
    }

    ToastQueueEntry e;
    e.text = text;
    e.kind = kind;
    e.fullSeconds = lifetimeSeconds > 0.0f ? lifetimeSeconds : 0.0f;
    e.remainingSeconds = 0.0f; // armed at the front, not at the back
    entries_.push_back(e);

    // The first entry in an empty queue IS the visible one, so it starts immediately.
    if (entries_.size() == 1u)
        entries_.front().remainingSeconds = entries_.front().fullSeconds;
}

// --- tick ------------------------------------------------------------------
// Only the front ages. When its lifetime reaches 0 it is retired and the entry behind it -- if any
// -- starts its own FULL lifetime, so the second toast of a same-hand pair is readable for its own
// whole window after the first clears.
void ToastQueue::tick(float deltaSeconds)
{
    if (entries_.empty())
        return;

    ToastQueueEntry& visible = entries_.front();
    visible.remainingSeconds -= deltaSeconds;
    while (!entries_.empty() && entries_.front().remainingSeconds <= 0.0f)
    {
        entries_.erase(entries_.begin());
        if (!entries_.empty())
            entries_.front().remainingSeconds = entries_.front().fullSeconds;
    }
}

// --- front -----------------------------------------------------------------
// The visible entry, or nullptr when nothing is on screen. A consumer reads the text and the kind
// from here; the queue never decides what a consumer does with it.
const ToastQueueEntry* ToastQueue::front() const
{
    return entries_.empty() ? nullptr : &entries_.front();
}