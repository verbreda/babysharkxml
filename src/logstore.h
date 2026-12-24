/*
The MIT License (MIT)

Copyright (c) 2023 David Verbree

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
the Software, and to permit persons to whom the Software is furnished to do so,
subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

#ifndef LOG_STORE_H
#define LOG_STORE_H

#include "constants.h"
#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <ostream>
#include <sstream>
#include <string>
#include <vector>

enum class LogSeverity
{
    Debug,
    Info,
    Warning,
    Error
};

struct LogRecord
{
    std::chrono::system_clock::time_point timestamp;
    LogSeverity severity = LogSeverity::Info;
    std::string module;
    std::string message;
};

// Process-wide bounded log buffer. It is safe to append from capture and
// configuration threads while the GUI reads snapshots.
class LogStore
{
    mutable std::mutex m_mutex;
    LogRecord m_records[LOG_MESSAGE_MAX_COUNT];
    uint32_t m_nextIdx = 0;
    uint32_t m_count = 0;
    std::atomic<uint64_t> m_revision{0};

  public:
    void Add(LogSeverity severity,
        const std::string &module,
        const std::string &message);
    void Clear();
    uint32_t Count() const;
    uint64_t Revision() const;
    std::vector<LogRecord> Snapshot() const;

    static const char *SeverityName(LogSeverity severity);
};

LogStore &GetLogStore();

// Accumulates a single formatted log message and commits it when the
// temporary ends at the end of the full expression.
class LogStream
{
    LogSeverity m_severity;
    const char *m_module;
    std::ostringstream m_stream;

  public:
    LogStream(LogSeverity severity, const char *module) :
        m_severity(severity),
        m_module(module != nullptr ? module : "")
    {
    }

    ~LogStream()
    {
        GetLogStore().Add(m_severity, m_module, m_stream.str());
    }

    LogStream(const LogStream &) = delete;
    LogStream &operator=(const LogStream &) = delete;

    template<typename T>
    LogStream &operator<<(const T &value)
    {
        m_stream << value;
        return *this;
    }

    LogStream &operator<<(std::ostream &(*manipulator)(std::ostream &))
    {
        m_stream << manipulator;
        return *this;
    }
};

inline LogStream LogDebug(const char *module)
{
    return LogStream(LogSeverity::Debug, module);
}

inline LogStream LogInfo(const char *module)
{
    return LogStream(LogSeverity::Info, module);
}

inline LogStream LogWarning(const char *module)
{
    return LogStream(LogSeverity::Warning, module);
}

inline LogStream LogError(const char *module)
{
    return LogStream(LogSeverity::Error, module);
}

#endif
