#pragma once

#include <iostream>
#include <sstream>
#include <string>
#include <chrono>
#include <iomanip>
#include <memory>
#include <mutex>

enum class LogLevel {
    DEBUG = 0,
    INFO = 1,
    WARN = 2,
    ERROR = 3
};

// Declared before StreamLog so its constructor can consult the level without StreamLog
// depending on the (later) Logger class. Defined in Logger.cpp.
bool logLevelEnabled(LogLevel level);

// RAII stream wrapper that flushes to Logger on destruction.
//
// The buffer exists ONLY when the statement will actually be emitted. It used to be a
// std::ostringstream member: every suppressed `Logger::debug() << a << b << c` still
// constructed the stream and ran every `<<` into it, and only then did the destructor's
// level check throw the string away. Measured 2026-11-23: the headless Simulator emits
// ~7 log statements per hand, and a 20,000-hand run took >45 s wall with 256,646
// voluntary context switches — the sim was paying the formatting cost of output it had
// been told to suppress. That makes a 1,000,000-hand run (the size at which a blackjack
// edge is measurable at all: the standard error is 1.15/sqrt(N), so 0.81% at 20,000
// hands and 0.115% at 1,000,000) unaffordable.
class StreamLog {
public:
    StreamLog(LogLevel level) : level_(level), enabled_(logLevelEnabled(level)) {}
    ~StreamLog();

    template<typename T>
    StreamLog& operator<<(const T& value) {
        if (enabled_) {
            if (!stream_) stream_ = std::make_unique<std::ostringstream>();
            *stream_ << value;
        }
        return *this;
    }

private:
    LogLevel level_;
    bool enabled_;
    std::unique_ptr<std::ostringstream> stream_;
};

class Logger {
public:
    static void setLevel(LogLevel level);
    static LogLevel getLevel();

    // Stream-based logging: Logger::info() << "message" << value;
    // Internally uses ostringstream, flushes on semicolon.
    static StreamLog debug();
    static StreamLog info();
    static StreamLog warn();
    static StreamLog error();

    // Simple one-line logging
    static void debug(const std::string& msg);
    static void info(const std::string& msg);
    static void warn(const std::string& msg);
    static void error(const std::string& msg);

private:
    friend class StreamLog;
    static LogLevel currentLevel;
    static std::mutex logMutex;

    static void log(LogLevel level, const std::string& msg);
    static std::string getTimestamp();
    static std::string levelToString(LogLevel level);
};
