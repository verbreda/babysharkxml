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

#include "page_base.h"
#include "data.h"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <string>
#include <unistd.h>
#include <vector>

PageBase::PageBase(WINDOW *pWin,
    uint32_t rows,
    uint32_t cols,
    Data &data,
    const std::string &title) :
    m_pWin(pWin),
    m_pageRows(rows),
    m_pageCols(cols),
    m_data(data),
    m_title(title)
{
}

static std::string FormatMessage(const char *fmt, va_list args)
{
    if (fmt == nullptr)
    {
        return std::string();
    }

    va_list copy;
    va_copy(copy, args);
    const int needed = vsnprintf(nullptr, 0, fmt, copy);
    va_end(copy);
    if (needed < 0)
    {
        return std::string();
    }

    std::vector<char> buffer(static_cast<size_t>(needed) + 1, '\0');
    vsnprintf(buffer.data(), buffer.size(), fmt, args);
    return std::string(buffer.data(), static_cast<size_t>(needed));
}

void PageBase::ShowNotice(const std::string &text, bool isError)
{
    m_noticeText = text;
    m_noticeIsError = isError;
    m_noticeUntil = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    DrawNotice();
    wrefresh(m_pWin);
}

void PageBase::DrawNotice()
{
    if (m_noticeText.empty() ||
        (std::chrono::steady_clock::now() >= m_noticeUntil))
    {
        m_noticeText.clear();
        return;
    }

    const uint32_t row = GetInputRow();
    const uint32_t cols = m_pageCols;

    if (has_colors())
    {
        setcolor(m_pWin,
            m_noticeIsError ? COLOR_WHITE : COLOR_BLACK,
            m_noticeIsError ? COLOR_RED : COLOR_WHITE);
    }
    else
    {
        wattron(m_pWin, A_REVERSE);
    }

    // Clear the row first so a shorter notice cannot leave stale text behind.
    if (cols > 0)
    {
        mvwprintw(m_pWin, row, 0, "%-*s", static_cast<int>(cols), " ");
    }
    mvwaddnstr(m_pWin,
        row,
        0,
        m_noticeText.c_str(),
        static_cast<int>(std::min<uint32_t>(cols,
            static_cast<uint32_t>(m_noticeText.size()))));

    if (!has_colors())
    {
        wattroff(m_pWin, A_REVERSE);
    }
}

void PageBase::ErrorMsg(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    const std::string text = FormatMessage(fmt, args);
    va_end(args);
    ShowNotice(text, true);
}

void PageBase::NoticeMsg(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    const std::string text = FormatMessage(fmt, args);
    va_end(args);
    ShowNotice(text, false);
}

void PageBase::SetThemeColor(ThemeColor fg, ThemeColor bg)
{
    if (has_colors())
    {
        setcolor(m_pWin,
            GetConfig().GetThemeColor(fg),
            GetConfig().GetThemeColor(bg));
    }
    else
    {
        switch (fg)
        {
        case THEME_COLOR_MENU_SELECTED_FG:
        case THEME_COLOR_SELECTED_FG:
            wattron(m_pWin, A_STANDOUT);
            break;

        default:
            wattroff(m_pWin, A_STANDOUT);
            break;
        };
    }
}

void PageBase::DrawPacketHexView(const PktData &pkt,
    uint32_t startRow,
    uint32_t startCol,
    uint32_t rowCount,
    [[maybe_unused]]uint32_t colCount,
    uint32_t dataRowStartOffset,
    bool ascii)
{
    uint8_t hdrColors[128];
    memset(hdrColors, COLOR_BRIGHT_WHITE, 128);

    uint32_t row = startRow;
    uint32_t lastRow = startRow + rowCount;

    bool securePayload = false;

#ifdef COLOR_CODING_DISABLED
    uint32_t hdrOffset = 0;
    if (pkt.ethHdr.isValid)
    {
        if (pkt.ethHdr.isCTagged)
        {
            memset(&hdrColors[hdrOffset],
                COLOR_BRIGHT_CYAN,
                ETH_MIN_HDR_LEN_B + ETH_VLAN_TAG_LEN_B);
            hdrOffset += (ETH_MIN_HDR_LEN_B + ETH_VLAN_TAG_LEN_B);
        }
        else
        {
            memset(&hdrColors[hdrOffset], COLOR_BRIGHT_CYAN, ETH_MIN_HDR_LEN_B);
            hdrOffset += ETH_MIN_HDR_LEN_B;

            if (pkt.ethHdr.ethType == ETH_TYPE_MACSEC)
            {
                memset(&hdrColors[hdrOffset],
                    COLOR_BRIGHT_RED,
                    ETH_HDR_OFF_SECTAG);
                securePayload = true;
            }
        }
    }

    if (pkt.ipHdr.isValid)
    {
        memset(&hdrColors[hdrOffset], COLOR_BRIGHT_YELLOW, pkt.ipHdr.IHL * 4);
        hdrOffset += pkt.ipHdr.IHL * 4;
    }
    if (pkt.ipv6Hdr.isValid)
    {
        memset(&hdrColors[hdrOffset], COLOR_BRIGHT_YELLOW, 40);
        hdrOffset += 40;
    }

    if (pkt.udpHdr.isValid)
    {
        memset(&hdrColors[hdrOffset], COLOR_BRIGHT_GREEN, 8);
        hdrOffset += 8;
    }

    if (pkt.tcpHdr.isValid)
    {
        memset(&hdrColors[hdrOffset],
            COLOR_BRIGHT_MAGENTA,
            pkt.tcpHdr.dataOffset * 4);
        hdrOffset += pkt.tcpHdr.dataOffset * 4;
    }
#endif
    const uint8_t *pPtr = pkt.RawPkt();

    uint32_t copyLen = MIN(pkt.RawPktLengthB(), ETH_MAX_PKT_LEN_B);

    // for each row
    for (uint32_t b = dataRowStartOffset * 16; b < copyLen; b += 16)
    {
        // Print offset
        int col = startCol;
        wmove(m_pWin, row, col);
        SetThemeColor(THEME_COLOR_HEADER_FG, THEME_COLOR_PRIMARY_BG);
        mvwprintw(m_pWin, row, col, "%4u ", b);

        if (securePayload)
        {
            setcolor(m_pWin,
                COLOR_BRIGHT_RED,
                GetConfig().GetThemeColor(THEME_COLOR_PRIMARY_BG));
        }

        // Print hex data
        for (uint32_t i = 0; i < 16; i++)
        {
            if (b + i >= copyLen)
            {
                break;
            }

            if (!securePayload)
            {
                if (b + i < 128)
                {
                    setcolor(m_pWin,
                        hdrColors[b + i],
                        GetConfig().GetThemeColor(THEME_COLOR_PRIMARY_BG));
                }
                else
                {
                    SetThemeColor(THEME_COLOR_NORMAL_FG,
                        THEME_COLOR_PRIMARY_BG);
                }
            }

            wprintw(m_pWin, "%02x ", pPtr[b + i]);

            // Add gap
            if (i == 7)
            {
                wprintw(m_pWin, "  ");
            }
        }

        col = startCol + 56;
        wmove(m_pWin, row, col);

        setcolor(m_pWin,
            COLOR_WHITE,
            GetConfig().GetThemeColor(THEME_COLOR_PRIMARY_BG));

        if (ascii)
        {
            // Print ascii data
            for (uint32_t i = 0; i < 16; i++)
            {
                if (b + i >= copyLen)
                {
                    break;
                }

                char ch = (char)pPtr[b + i];
                if ((ch <= 31) || (ch == 127))
                {
                    ch = '.';
                }

                waddch(m_pWin, ch);

                // Add gap
                if (i == 7)
                {
                    wprintw(m_pWin, "  ");
                }
            }
        }

        row++;

        if (row > lastRow)
        {
            break;
        }
    }
}

void PageBase::DrawPacketDecodeView(const PktData &pkt,
    uint32_t startRow,
    uint32_t rowCount,
    uint32_t dataRowStartOffset)
{
    uint32_t col = 2;

    SetThemeColor(THEME_COLOR_NORMAL_FG, THEME_COLOR_PRIMARY_BG);

    std::size_t i = (std::size_t)dataRowStartOffset;

    for (uint32_t row = startRow; row < startRow + rowCount; row++)
    {
        if (i < pkt.size())
        {
            mvwprintw(m_pWin, row, col, "%s", pkt.key_at(i).c_str());

            mvwprintw(m_pWin, row, col + 24, "%s", pkt[i].ToString().c_str());

            i++;
        }
        else
        {
            break;
        };
    }
}

void PageBase::Resize(uint32_t rows, uint32_t cols)
{
    m_pageRows = rows;
    m_pageCols = cols;
}
