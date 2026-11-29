#pragma once

// D2c — the Simulation Lab's run-history log: a capped log of run SUMMARIES plus an
// AGGREGATE over the retained runs, behind ONE opt-in switch (default OFF).
//
// Rule 7: this module is PURE — no SFML window type, no `Game&`, no JSON reader. It owns
// the record, the aggregate, the serialization and the cap, so the screen, the file and
// the test read one source of truth.
//
// The record is a SUMMARY and nothing else. The action tree, the per-hand records and
// the convergence series are NOT serialized — that is the size the operator refused
// (DECISIONS_07.md D2c: "we do not need to save the action tree"), and the size bound
// in tests/test_lab_history.cpp is the proof of it.
//
// The file is a SECOND FILE, never a write inside the career profile: the Lab's write
// gate stays FALSE in both switch states, so the history cannot go through
// `Player::saveProfile()`. Its path comes from the ONE resolver — see
// `.summaries/0.7/RESULT_D2c.md`'s HISTORY-FILE: line.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace simlab
{
namespace history
{

// ---------------------------------------------------------------------------
// One run's summary. Every field is a summary field: nothing here is per-hand.
// Appended, never inserted — a new field is a one-line edit at the end.
// ---------------------------------------------------------------------------
struct RunRecord
{
    // Identity: a run IS its seed (rule 1/3), and a series mints seed = base + runIndex.
    unsigned long long seed = 0;
    std::size_t runIndex = 0;

    // What ran.
    int decks = 0;
    std::string policy;
    std::size_t hands = 0;
    std::size_t shoes = 0;

    // The money.
    long long bankroll = 0;
    long long net = 0;
    long long peak = 0;
    long long maxDrawdown = 0;
    std::size_t ruinCount = 0;

    // The headline numbers the run already computed.
    double realisedEdge = 0.0;
    double riskOfRuin = 0.0;

    // Honest labelling: the demo path fills a summary because the run engine is not in
    // the tree; the row says so rather than claiming otherwise.
    bool demo = true;
};

// The aggregate over the RETAINED runs — the five numbers the operator asked for.
struct HistoryAggregate
{
    std::size_t count = 0;
    double meanNet = 0.0;
    double spread = 0.0;   // max − min, the swing the player is being asked about
    long long minNet = 0;
    long long maxNet = 0;
};

// ---------------------------------------------------------------------------
// The serialization: hand-rolled compact ASCII, ONE record per line. No JSON
// reader is involved, and no array can appear — a line has no brackets, which is
// what makes "this is a summary" a checkable claim rather than a comment.
// ---------------------------------------------------------------------------
std::string serializeRecord(const RunRecord& record);
bool parseRecord(const std::string& line, RunRecord& record);

// The cap. The file is bounded: the profile is 1,936,532 B, and an unbounded log
// beside it is a file nobody can hand-reset.
inline constexpr std::size_t kHistoryCap = 200;

// Append one record and keep the newest `cap`. The oldest runs are the ones dropped,
// so the retained set is the newest `cap` and the aggregate is over THAT set.
std::vector<RunRecord> appendCapped(const std::vector<RunRecord>& existing,
                                    const RunRecord& record,
                                    std::size_t cap);

// The aggregate over whatever is retained. An empty log is degenerate, not a crash.
HistoryAggregate aggregateOf(const std::vector<RunRecord>& retained);

// ---------------------------------------------------------------------------
// The file itself. ONE `std::ofstream` in the whole app's second half — the
// atomic tmp-then-rename pattern mirrored from the career profile's writer.
// ---------------------------------------------------------------------------
std::vector<RunRecord> load(const std::string& path);
bool save(const std::string& path, const std::vector<RunRecord>& records);
bool append(const std::string& path, const RunRecord& record);

} // namespace history
} // namespace simlab