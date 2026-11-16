// ---------------------------------------------------------------------------
// Bug B9 (Phase 0.4 QA hardening): Logger::log() wrote to std::cout with NO
// flush, so under headless runs the output sat in the stream buffer and was lost
// if the process died or never reached a natural flush — an "unflushable" logger
// that hid exactly the diagnosability output it existed to emit (CONTEXT §6.7 /
// §6.8: stdout block-buffering truncates the log mid-line). The fix is one token
// in Logger::log(): flush per record.
//
// This proves the flush happens SYNCHRONOUSLY on each log call, not merely
// "eventually." std::cout has exactly one streambuf (its rdbuf()); we swap it for
// a sink that accepts inserted characters into its own buffer and only releases
// them to `sink` when sync() is called. Without a flush the record stays in the
// buffer and never reaches the sink (assertion fails); with the fix it does.
// ---------------------------------------------------------------------------

#include <catch2/catch_all.hpp>
#include "Logger.hpp"

#include <streambuf>
#include <string>
#include <vector>

namespace
{
    // A std::cout streambuf that buffers insertions and releases them to `sink`
    // only on sync() (i.e. only when the stream is flushed). This lets a test
    // distinguish "written but not flushed" from "written and flushed".
    class FlushCaptureBuf : public std::streambuf
    {
      public:
        explicit FlushCaptureBuf(std::vector<char>& sink) : sink_(sink) {}

      protected:
        int overflow(int c) override
        {
            if (c != traits_type::eof())
                buffer_.push_back(static_cast<char>(c));
            return 0; // accept the char into our own buffer
        }

        int sync() override
        {
            if (!buffer_.empty())
            {
                sink_.insert(sink_.end(), buffer_.begin(), buffer_.end());
                buffer_.clear();
            }
            return 0;
        }

      private:
        std::vector<char>& sink_;
        std::vector<char> buffer_;
    };

    // RAII: restore cout's original streambuf AND the Logger level on scope exit,
    // including when a REQUIRE throws — so this test never perturbs later ones.
    struct TestScope
    {
        std::streambuf* coutOrig;
        LogLevel levelOrig;

        TestScope() : coutOrig(std::cout.rdbuf()), levelOrig(Logger::getLevel()) {}

        ~TestScope()
        {
            std::cout.rdbuf(coutOrig);
            Logger::setLevel(levelOrig);
        }
    };
}

TEST_CASE("B9: Logger flushes each record to std::cout synchronously", "[Logger][B9]")
{
    TestScope scope; // level stays at the project default (DEBUG), so INFO fires

    std::vector<char> sink;
    FlushCaptureBuf buf(sink);
    scope.coutOrig = std::cout.rdbuf(&buf); // re-arm after construction saved it

    const char* marker = "B9_FLUSH_MARKER_XYZ";
    Logger::info(marker); // -> Logger::log(INFO, marker)

    // After the call returns, a synchronous flush means the record already reached
    // the sink. Before the fix (no flush) this is empty and the REQUIRE fails.
    std::string written(sink.begin(), sink.end());
    REQUIRE(written.find(marker) != std::string::npos);
}

TEST_CASE("B9: a below-threshold record writes nothing at all", "[Logger][B9]")
{
    TestScope scope;
    Logger::setLevel(LogLevel::WARN); // DEBUG is now suppressed

    std::vector<char> sink;
    FlushCaptureBuf buf(sink);
    scope.coutOrig = std::cout.rdbuf(&buf);

    Logger::debug("B9_SUPPRESSED"); // level < currentLevel -> early return, no write

    std::string written(sink.begin(), sink.end());
    REQUIRE(written.find("B9_SUPPRESSED") == std::string::npos);
}

TEST_CASE("B9: warn and error records flush", "[Logger][B9]")
{
    TestScope scope; // default DEBUG level, so WARN/ERROR fire

    std::vector<char> sink;
    FlushCaptureBuf buf(sink);
    scope.coutOrig = std::cout.rdbuf(&buf);

    Logger::warn("B9_WARN_MARKER_XYZ");
    Logger::error("B9_ERROR_MARKER_XYZ");

    std::string written(sink.begin(), sink.end());
    REQUIRE(written.find("B9_WARN_MARKER_XYZ") != std::string::npos);
    REQUIRE(written.find("B9_ERROR_MARKER_XYZ") != std::string::npos);
}

// ---------------------------------------------------------------------------
// B9, the STREAM half of the same contract: Logger::info() << "a" << 7; is what
// the production call sites use. The temporary StreamLog dies at the semicolon,
// its dtor hands the composed payload to Logger::log, and the flush-per-record
// in Logger::log is what makes the record land in the sink synchronously.
// Asserted through std::cout's streambuf only -- no production API change.
// ---------------------------------------------------------------------------

TEST_CASE("B9 stream: Logger::info() << ... flushes each record synchronously", "[Logger][B9]")
{
    TestScope scope; // default DEBUG level, so INFO fires

    std::vector<char> sink;
    FlushCaptureBuf buf(sink);
    scope.coutOrig = std::cout.rdbuf(&buf); // re-arm: TestScope must restore the ORIGINAL buffer

    Logger::info() << "B9_STREAM_MARKER_" << 7; // StreamLog dtor runs at the semicolon

    // The statement has returned: a synchronous flush means the record is already
    // in the sink. Without the flush in Logger::log the buffer never syncs.
    std::string written(sink.begin(), sink.end());
    REQUIRE(written.find("B9_STREAM_MARKER_7") != std::string::npos);
}

TEST_CASE("B9 stream: the level gate drops below-threshold and keeps at-threshold records", "[Logger][B9]")
{
    TestScope scope; // its dtor restores the level, so WARN never leaks out

    Logger::setLevel(LogLevel::WARN);

    std::vector<char> sink;
    FlushCaptureBuf buf(sink);
    scope.coutOrig = std::cout.rdbuf(&buf);

    Logger::debug() << "B9_STREAM_SUPPRESSED" << 1; // DEBUG is below WARN -> dropped

    std::string written(sink.begin(), sink.end());
    REQUIRE(written.find("B9_STREAM_SUPPRESSED") == std::string::npos);

    Logger::warn() << "B9_STREAM_AT_THRESHOLD" << 2; // WARN is AT WARN -> kept

    // The boundary lock: red if the dtor's gate becomes a strict '<'.
    written.assign(sink.begin(), sink.end());
    REQUIRE(written.find("B9_STREAM_AT_THRESHOLD2") != std::string::npos);
}

TEST_CASE("B9 stream: each statement is one flushed record with its composed payload", "[Logger][B9]")
{
    TestScope scope; // default DEBUG level, so INFO and WARN both fire

    std::vector<char> sink;
    FlushCaptureBuf buf(sink);
    scope.coutOrig = std::cout.rdbuf(&buf);

    auto count = [](const std::string& text, const std::string& needle)
    {
        std::string::size_type hits = 0;
        std::string::size_type pos = 0;
        while ((pos = text.find(needle, pos)) != std::string::npos)
        {
            ++hits;
            pos += needle.size();
        }
        return hits;
    };

    Logger::info() << "B9_STREAM_A " << 12 << " of " << 3;

    std::string written(sink.begin(), sink.end());
    // The chained payload arrives composed as ONE record, and it is already in the
    // sink before the next statement runs.
    REQUIRE(written.find("B9_STREAM_A 12 of 3") != std::string::npos);
    REQUIRE(count(written, "[INFO] ") == 1);

    Logger::warn() << "B9_STREAM_B";

    written.assign(sink.begin(), sink.end());
    REQUIRE(written.find("B9_STREAM_B") != std::string::npos);
    REQUIRE(count(written, "[WARN] ") == 1);
    REQUIRE(count(written, "[INFO] ") == 1); // the INFO record flushed exactly once
}
