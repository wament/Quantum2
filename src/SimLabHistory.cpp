// D2c — the Simulation Lab's run-history log: the file's own TU.
//
// This is the app's SECOND file. The career profile is written by PlayerProfile::save();
// the Lab's write gate stays FALSE in both switch states, so a run's summary cannot go
// through that path — it is written here, under the ONE resolver's sibling path.
// The atomic tmp-then-rename is the pattern mirrored from the profile's writer.

#include "SimLabHistory.hpp"

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace simlab
{
namespace history
{

// ---------------------------------------------------------------------------
// The line format: `key=value` pairs, one record per line, compact ASCII.
// A field is added by appending to the writer and the reader; nothing is
// positional, so an older line still parses after a field is added.
// ---------------------------------------------------------------------------

static void putField(std::ostringstream& out, const std::string& key, const std::string& value)
{
    out << key << '=' << value << ';';
}

static std::string escapeValue(const std::string& value)
{
    std::string out;
    out.reserve(value.size());
    for (char c : value)
        if (c == ';' || c == '=' || c == '\\' || c == '\n' || c == '\r')
        {
            out.push_back('\\');
            out.push_back(c);
        }
        else
            out.push_back(c);
    return out;
}

static std::string unescapeValue(const std::string& value)
{
    std::string out;
    out.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i)
    {
        if (value[i] == '\\' && i + 1 < value.size())
        {
            ++i;
            out.push_back(value[i]);
            continue;
        }
        out.push_back(value[i]);
    }
    return out;
}

std::string serializeRecord(const RunRecord& record)
{
    std::ostringstream out;
    putField(out, "seed", std::to_string(record.seed));
    putField(out, "run", std::to_string(record.runIndex));
    putField(out, "decks", std::to_string(record.decks));
    putField(out, "policy", escapeValue(record.policy));
    putField(out, "hands", std::to_string(record.hands));
    putField(out, "shoes", std::to_string(record.shoes));
    putField(out, "bankroll", std::to_string(record.bankroll));
    putField(out, "net", std::to_string(record.net));
    putField(out, "peak", std::to_string(record.peak));
    putField(out, "dd", std::to_string(record.maxDrawdown));
    putField(out, "ruin", std::to_string(record.ruinCount));
    putField(out, "edge", std::to_string(record.realisedEdge));
    putField(out, "ruinrisk", std::to_string(record.riskOfRuin));
    putField(out, "demo", record.demo ? "1" : "0");
    return out.str();
}

static bool readField(const std::string& line, const std::string& key, std::string& value)
{
    const std::string needle = key + "=";
    const std::size_t at = line.find(needle);
    if (at == std::string::npos)
        return false;
    std::size_t start = at + needle.size();
    std::size_t end = start;
    while (end < line.size())
    {
        if (line[end] == '\\' && end + 1 < line.size())
        {
            end += 2;
            continue;
        }
        if (line[end] == ';')
            break;
        ++end;
    }
    value = unescapeValue(line.substr(start, end - start));
    return true;
}

static long long toLong(const std::string& text)
{
    std::istringstream in(text);
    long long v = 0;
    in >> v;
    return v;
}

static double toDouble(const std::string& text)
{
    std::istringstream in(text);
    double v = 0.0;
    in >> v;
    return v;
}

static std::size_t toCount(const std::string& text)
{
    const long long v = toLong(text);
    return v < 0 ? 0u : static_cast<std::size_t>(v);
}

bool parseRecord(const std::string& line, RunRecord& record)
{
    if (line.empty())
        return false;

    std::string field;
    RunRecord parsed;
    if (!readField(line, "seed", field))
        return false;
    parsed.seed = static_cast<unsigned long long>(toLong(field));
    if (!readField(line, "run", field))
        return false;
    parsed.runIndex = toCount(field);
    if (!readField(line, "hands", field))
        return false;
    parsed.hands = toCount(field);

    if (readField(line, "decks", field))
        parsed.decks = static_cast<int>(toLong(field));
    if (readField(line, "policy", field))
        parsed.policy = field;
    if (readField(line, "shoes", field))
        parsed.shoes = toCount(field);
    if (readField(line, "bankroll", field))
        parsed.bankroll = toLong(field);
    if (readField(line, "net", field))
        parsed.net = toLong(field);
    if (readField(line, "peak", field))
        parsed.peak = toLong(field);
    if (readField(line, "dd", field))
        parsed.maxDrawdown = toLong(field);
    if (readField(line, "ruin", field))
        parsed.ruinCount = toCount(field);
    if (readField(line, "edge", field))
        parsed.realisedEdge = toDouble(field);
    if (readField(line, "ruinrisk", field))
        parsed.riskOfRuin = toDouble(field);
    if (readField(line, "demo", field))
        parsed.demo = field == "1";

    record = parsed;
    return true;
}

std::vector<RunRecord> appendCapped(const std::vector<RunRecord>& existing,
                                    const RunRecord& record,
                                    std::size_t cap)
{
    std::vector<RunRecord> merged = existing;
    merged.push_back(record);
    if (cap == 0)
        return {};
    // The OLDEST runs are the ones dropped, so the retained set is the newest cap.
    if (merged.size() > cap)
        merged.erase(merged.begin(), merged.begin() + static_cast<std::ptrdiff_t>(merged.size() - cap));
    return merged;
}

HistoryAggregate aggregateOf(const std::vector<RunRecord>& retained)
{
    HistoryAggregate agg;
    agg.count = retained.size();
    if (retained.empty())
        return agg;

    long long sum = 0;
    agg.minNet = retained.front().net;
    agg.maxNet = retained.front().net;
    for (const RunRecord& r : retained)
    {
        sum += r.net;
        agg.minNet = std::min(agg.minNet, r.net);
        agg.maxNet = std::max(agg.maxNet, r.net);
    }
    agg.meanNet = static_cast<double>(sum) / static_cast<double>(retained.size());
    agg.spread = static_cast<double>(agg.maxNet - agg.minNet);
    return agg;
}

// ---------------------------------------------------------------------------
// The file. The atomic write is the profile writer's pattern: stream to a
// sibling .tmp, then rename over the target, so an interrupted write can never
// leave a truncated log where a future load() would read it.
// ---------------------------------------------------------------------------
bool save(const std::string& path, const std::vector<RunRecord>& records)
{
    std::error_code ec;
    const fs::path target(path);
    if (target.parent_path().string() != ".")
        fs::create_directories(target.parent_path(), ec);

    const std::string tmp = path + ".tmp";
    {
        std::ofstream out(tmp);
        if (!out.is_open())
            return false;
        for (const RunRecord& r : records)
            out << serializeRecord(r) << "\n";
    }

    fs::rename(tmp, target, ec);
    if (ec)
    {
        fs::remove(tmp, ec);
        return false;
    }
    return true;
}

std::vector<RunRecord> load(const std::string& path)
{
    std::vector<RunRecord> records;
    std::ifstream in(path);
    if (!in.is_open())
        return records;

    std::string line;
    while (std::getline(in, line))
    {
        RunRecord record;
        if (parseRecord(line, record))
            records.push_back(record);
    }
    return records;
}

bool append(const std::string& path, const RunRecord& record)
{
    const std::vector<RunRecord> existing = load(path);
    const std::vector<RunRecord> retained = appendCapped(existing, record, kHistoryCap);
    return save(path, retained);
}

} // namespace history
} // namespace simlab