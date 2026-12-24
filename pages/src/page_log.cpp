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

#include "page_log.h"
#include "data.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <string>

namespace {

enum Cols
{
    COL_IDX_TIME = 0,
    COL_IDX_SEVERITY,
    COL_IDX_MODULE,
    COL_IDX_MESSAGE,
    COL_COUNT
};

constexpr uint32_t TIME_WIDTH = 12;
constexpr uint32_t SEVERITY_WIDTH = 8;
constexpr uint32_t MODULE_WIDTH = 12;
constexpr uint32_t MESSAGE_MIN_WIDTH = 20;
constexpr uint32_t MIN_ROWS_FOR_FOOTER = 3;

const char *g_colHeaders[COL_COUNT] = {
    "Time",
    "Severity",
    "Module",
    "Message"
};

const Align g_colAlign[COL_COUNT] = {
    AlignLeft,
    AlignLeft,
    AlignLeft,
    AlignLeft
};

std::string TruncateToWidth(const std::string &value, uint32_t width)
{
    if (value.size() <= width)
    {
        return value;
    }
    if (width <= 3)
    {
        return value.substr(0, width);
    }
    return value.substr(0, width - 3) + "...";
}

std::string FormatTime(const LogRecord &record)
{
    const auto timePoint = record.timestamp;
    const std::time_t seconds =
        std::chrono::system_clock::to_time_t(timePoint);
    const auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(
        timePoint.time_since_epoch())
                            .count() %
        1000;

    struct tm localTime = {};
    localtime_r(&seconds, &localTime);

    char buffer[32];
    snprintf(buffer,
        sizeof(buffer),
        "%02d:%02d:%02d.%03d",
        localTime.tm_hour,
        localTime.tm_min,
        localTime.tm_sec,
        static_cast<int>(millis));
    return std::string(buffer);
}

} // namespace

PageLog::PageLog(WINDOW *pWin, uint32_t rows, uint32_t cols, Data &data) :
    PageBase(pWin, rows, cols, data, PAGE_NAME_LOG),
    TableDef(data.Config, HEADER_ROW_START, rows > 5 ? rows - 5 : 0, cols)
{
    UpdateLayout(rows, cols);
}

void PageLog::UpdateLayout(uint32_t rows, [[maybe_unused]] uint32_t cols)
{
    const uint32_t dataRows = (rows > 5) ? (rows - 5) : 0;
    TableDef::SetSize(dataRows, cols);

    const uint32_t fixedWidth =
        TIME_WIDTH + SEVERITY_WIDTH + MODULE_WIDTH + 3 * COL_GAP;
    m_messageWidth = (cols > fixedWidth + 1) ?
        (cols - fixedWidth - 1) :
        MESSAGE_MIN_WIDTH;
}

void PageLog::Resize(uint32_t rows, uint32_t cols)
{
    assert((int)rows <= LINES);
    assert((int)cols <= COLS);

    PageBase::Resize(rows, cols);
    UpdateLayout(rows, cols);
}

void PageLog::RefreshRecords()
{
    const LogStore &store = GetLogStore();
    const uint64_t revision = store.Revision();
    if (revision == m_loadedRevision)
    {
        return;
    }
    m_loadedRevision = revision;
    m_records = store.Snapshot();

    if (m_records.empty())
    {
        m_selectedIdx = 0;
        m_followTail = true;
        return;
    }

    if (m_followTail || m_selectedIdx >= m_records.size())
    {
        m_selectedIdx = static_cast<uint32_t>(m_records.size() - 1);
    }
}

uint32_t PageLog::GetColumnWidth(uint32_t colIdx)
{
    switch (colIdx)
    {
    case COL_IDX_TIME:
        return TIME_WIDTH;
    case COL_IDX_SEVERITY:
        return SEVERITY_WIDTH;
    case COL_IDX_MODULE:
        return MODULE_WIDTH;
    case COL_IDX_MESSAGE:
        return m_messageWidth;
    default:
        return 0;
    }
}

Align PageLog::GetColumnAlignment(uint32_t colIdx)
{
    return (colIdx < COL_COUNT) ? g_colAlign[colIdx] : AlignLeft;
}

std::string PageLog::GetColumnHeader1(uint32_t colIdx)
{
    return (colIdx < COL_COUNT) ? g_colHeaders[colIdx] : std::string();
}

void PageLog::DrawHeaders()
{
    TableDef::DrawHeaders(m_pWin);
}

uint32_t PageLog::GetColumnCount(void)
{
    return COL_COUNT;
}

uint32_t PageLog::GetRowCount(void)
{
    return static_cast<uint32_t>(m_records.size());
}

std::string PageLog::GetCellStringData(uint32_t entryIdx,
    [[maybe_unused]] uint32_t line,
    uint32_t col)
{
    if (entryIdx >= m_records.size())
    {
        return "";
    }

    const LogRecord &record = m_records[entryIdx];
    std::string value;
    switch (col)
    {
    case COL_IDX_TIME:
        value = FormatTime(record);
        break;
    case COL_IDX_SEVERITY:
        value = LogStore::SeverityName(record.severity);
        break;
    case COL_IDX_MODULE:
        value = record.module;
        break;
    case COL_IDX_MESSAGE:
        value = record.message;
        break;
    default:
        return "";
    }
    return TruncateToWidth(value, GetColumnWidth(col));
}

ThemeColor PageLog::GetCellForeColor(uint32_t entryIdx,
    [[maybe_unused]] uint32_t col)
{
    if (entryIdx >= m_records.size())
    {
        return THEME_COLOR_NORMAL_FG;
    }

    switch (m_records[entryIdx].severity)
    {
    case LogSeverity::Error:
        return THEME_COLOR_ERROR_FG;
    case LogSeverity::Warning:
        return THEME_COLOR_HIGHLIGHTED_FG;
    case LogSeverity::Debug:
        return THEME_COLOR_OLD_FG;
    case LogSeverity::Info:
        return THEME_COLOR_NORMAL_FG;
    };
    return THEME_COLOR_NORMAL_FG;
}

int32_t PageLog::GetSelectedIdx(void)
{
    return static_cast<int32_t>(m_selectedIdx);
}

void PageLog::DrawData()
{
    RefreshRecords();
    TableDef::DrawData(m_pWin);

    if (m_pageRows > MIN_ROWS_FOR_FOOTER && m_pageCols > PAGE_INPUT_COL)
    {
        SetThemeColor(THEME_COLOR_HEADER_FG, THEME_COLOR_PRIMARY_BG);
        const std::string footer =
            "[C]lear; Up/Down/PgUp/PgDn/Home/End to scroll";
        mvwaddnstr(m_pWin,
            GetInputRow(),
            PAGE_INPUT_COL,
            footer.c_str(),
            static_cast<int>(
                std::min<uint32_t>(m_pageCols - PAGE_INPUT_COL,
                    static_cast<uint32_t>(footer.size()))));
    }
}

bool PageLog::OnKeyPress(int ch)
{
    RefreshRecords();

    switch (ch)
    {
    case KEY_HOME:
        Home();
        return true;
    case KEY_END:
        End();
        return true;
    case KEY_PPAGE:
        PageUp();
        return true;
    case KEY_NPAGE:
        PageDown();
        return true;
    case KEY_UP:
        LineUp();
        return true;
    case KEY_DOWN:
        LineDown();
        return true;
    case 'C':
        GetLogStore().Clear();
        m_followTail = true;
        RefreshRecords();
        return true;
    default:
        break;
    }

    return false;
}

void PageLog::Home()
{
    RefreshRecords();
    m_selectedIdx = 0;
    m_followTail = m_records.empty();
}

void PageLog::End()
{
    RefreshRecords();
    if (!m_records.empty())
    {
        m_selectedIdx = static_cast<uint32_t>(m_records.size() - 1);
    }
    else
    {
        m_selectedIdx = 0;
    }
    m_followTail = true;
}

void PageLog::PageUp()
{
    RefreshRecords();
    m_selectedIdx = (m_selectedIdx >= PAGE_SCROLL_DEFAULT_COUNT) ?
        m_selectedIdx - PAGE_SCROLL_DEFAULT_COUNT :
        0;
    m_followTail = m_records.empty();
}

void PageLog::PageDown()
{
    RefreshRecords();
    if (m_records.empty())
    {
        m_selectedIdx = 0;
        m_followTail = true;
        return;
    }
    const uint32_t lastIdx = static_cast<uint32_t>(m_records.size() - 1);
    m_selectedIdx = (m_selectedIdx + PAGE_SCROLL_DEFAULT_COUNT < lastIdx) ?
        m_selectedIdx + PAGE_SCROLL_DEFAULT_COUNT :
        lastIdx;
    m_followTail = (m_selectedIdx == lastIdx);
}

void PageLog::LineUp()
{
    RefreshRecords();
    m_selectedIdx = (m_selectedIdx > 0) ? m_selectedIdx - 1 : 0;
    m_followTail = m_records.empty();
}

void PageLog::LineDown()
{
    RefreshRecords();
    if (m_records.empty())
    {
        m_selectedIdx = 0;
        m_followTail = true;
        return;
    }
    const uint32_t lastIdx = static_cast<uint32_t>(m_records.size() - 1);
    m_selectedIdx = (m_selectedIdx < lastIdx) ? m_selectedIdx + 1 : lastIdx;
    m_followTail = (m_selectedIdx == lastIdx);
}

bool PageLog::OnMouseEvent(MEVENT event)
{
    RefreshRecords();
    if (event.bstate == BUTTON1_CLICKED)
    {
        int32_t idx = GetEntryByRow(static_cast<uint32_t>(event.y));
        if (idx >= 0)
        {
            m_selectedIdx = static_cast<uint32_t>(idx);
            m_followTail =
                (m_selectedIdx + 1 >= static_cast<uint32_t>(m_records.size()));
            return true;
        }
    }
    else if (event.bstate == MOUSE_SCROLL_UP)
    {
        LineUp();
        return true;
    }
    else if (event.bstate == MOUSE_SCROLL_DOWN)
    {
        LineDown();
        return true;
    }
    return false;
}
