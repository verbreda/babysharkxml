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

#include "logstore.h"

#include <algorithm>
#include <utility>

void LogStore::Add(LogSeverity severity,
    const std::string &module,
    const std::string &message)
{
    std::string singleLine = message;
    std::replace(singleLine.begin(), singleLine.end(), '\n', ' ');
    std::replace(singleLine.begin(), singleLine.end(), '\r', ' ');
    std::replace(singleLine.begin(), singleLine.end(), '\t', ' ');

    std::lock_guard<std::mutex> lock(m_mutex);
    LogRecord &record = m_records[m_nextIdx];
    record.timestamp = std::chrono::system_clock::now();
    record.severity = severity;
    record.module = module;
    record.message = std::move(singleLine);

    m_nextIdx = (m_nextIdx + 1) % LOG_MESSAGE_MAX_COUNT;
    if (m_count < LOG_MESSAGE_MAX_COUNT)
    {
        m_count++;
    }
    m_revision.fetch_add(1);
}

void LogStore::Clear()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    for (uint32_t idx = 0; idx < LOG_MESSAGE_MAX_COUNT; idx++)
    {
        m_records[idx] = LogRecord();
    }
    m_nextIdx = 0;
    m_count = 0;
    m_revision.fetch_add(1);
}

uint32_t LogStore::Count() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_count;
}

uint64_t LogStore::Revision() const
{
    return m_revision.load();
}

std::vector<LogRecord> LogStore::Snapshot() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<LogRecord> result;
    result.reserve(m_count);

    const uint32_t startIdx =
        (m_count < LOG_MESSAGE_MAX_COUNT) ? 0 : m_nextIdx;
    for (uint32_t idx = 0; idx < m_count; idx++)
    {
        result.push_back(m_records[(startIdx + idx) % LOG_MESSAGE_MAX_COUNT]);
    }
    return result;
}

const char *LogStore::SeverityName(LogSeverity severity)
{
    switch (severity)
    {
    case LogSeverity::Debug:
        return "DEBUG";
    case LogSeverity::Info:
        return "INFO";
    case LogSeverity::Warning:
        return "WARNING";
    case LogSeverity::Error:
        return "ERROR";
    };
    return "INFO";
}

LogStore &GetLogStore()
{
    static LogStore store;
    return store;
}
