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

#ifndef PAGE_BASE_H
#define PAGE_BASE_H

#include "config.h"
#include "common.h"
#include "data.h"
#include "table.h"
#include <chrono>
#include <ncurses.h>
#include <string>

#define PAGE_NAME_IFACES  "IF"
#define PAGE_NAME_LIST    "Lst"
#define PAGE_NAME_LOG     "Log"
#define PAGE_NAME_RAW     "Raw"
#define PAGE_NAME_STATS   "Stat"
#define PAGE_NAME_OPTIONS "Opts"
#define PAGE_NAME_HELP    "Help"

enum PacketView
{
    PacketViewHex,
    PacketViewDecode,
    PacketViewGraph
};

class PageBase
{
  protected:
    WINDOW *m_pWin;
    uint32_t m_pageRows;
    uint32_t m_pageCols;

    Data &m_data;
    std::string m_title;

    uint32_t m_maxItems = 0;

    // Timed status-line notice shown in the input row instead of a blocking
    // modal dialog.
    std::string m_noticeText;
    bool m_noticeIsError = false;
    std::chrono::steady_clock::time_point m_noticeUntil {};

    void ShowNotice(const std::string &text, bool isError);

  public:
    PageBase(WINDOW *pWin,
        uint32_t rows,
        uint32_t cols,
        Data &data,
        const std::string &title);

    virtual ~PageBase()
    {
    }

    uint32_t GetInputRow()
    {
        return ClampSubtract(m_pageRows, 2);
    }

    uint32_t GetStatusRow()
    {
        return ClampSubtract(m_pageRows, 1);
    }

    virtual void Resize(uint32_t rows, uint32_t cols);

    const std::string & Title()
    {
        return m_title;
    }

    virtual void DrawHeaders() {};
    virtual void DrawData() = 0;

    virtual bool OnKeyPress([[maybe_unused]] int ch)
    {
        return false;
    }

    virtual bool OnMouseEvent([[maybe_unused]] MEVENT event)
    {
        return false;
    }

    Data &GetData()
    {
        return m_data;
    }

    ConfigData &GetConfig()
    {
        return m_data.Config;
    }

    void ErrorMsg(const char *fmt, ...);
    void NoticeMsg(const char *fmt, ...);

    // Redraw the active notice (if any). The page loop calls this after
    // DrawData()/DrawStatusBar(); it clears itself once its lifetime expires.
    void DrawNotice();

    void SetThemeColor(ThemeColor fg, ThemeColor bg);

    void DrawPacketHexView(const PktData &pkt,
        uint32_t startRow,
        uint32_t startCol,
        uint32_t rowCount,
        uint32_t colCount,
        uint32_t dataRowStartOffset,
        bool ascii);
    void DrawPacketDecodeView(const PktData &pkt,
        uint32_t startRow,
        uint32_t rowCount,
        uint32_t dataRowStartOffset);
};

#endif