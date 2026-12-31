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

#include "page_raw.h"
#include "chart.h"
#include "data.h"
#include "draw_common.h"
#include <chrono>
#include <cstdint>
#include <tgmath.h>
#include <vector>

#define COL_START_ID      1
#define COL_WIDTH_ID      2

#define COL_START_IF      (COL_START_ID + COL_WIDTH_ID + COL_GAP)
#define COL_WIDTH_IF      2

#define COL_START_DST_MAC (COL_START_IF + COL_WIDTH_IF + COL_GAP)
#define COL_WIDTH_DST_MAC (MAC_ADDRESS_STR_LEN - 1)

#define COL_START_SRC_MAC (COL_START_DST_MAC + COL_WIDTH_DST_MAC + COL_GAP)
#define COL_WIDTH_SRC_MAC (MAC_ADDRESS_STR_LEN - 1)

#define COL_START_LEN     (COL_START_SRC_MAC + COL_WIDTH_SRC_MAC + COL_GAP)
#define COL_WIDTH_LEN     9

#define DATA_ROW_START    3
#define PKT_VIEW_START    (DATA_ROW_START + 2)
#define PKT_VIEW_ROWS     ClampSubtract(GetInputRow(), PKT_VIEW_START + 1)

namespace
{
uint64_t SteadyNowMS()
{
    using clock = std::chrono::steady_clock;
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            clock::now().time_since_epoch()).count());
}
} // namespace

PageRaw::PageRaw(WINDOW *pWin, uint32_t rows, uint32_t cols, Data &data) :
    PageBase(pWin, rows, cols, data, PAGE_NAME_RAW)
{
    m_hexViewRowStartOffset = 0;

    m_pktView = PacketViewHex;
    m_windowMS = 1000;
}

void PageRaw::DrawHeaders()
{
    uint32_t row = HEADER_ROW_START;

    SetThemeColor(THEME_COLOR_HEADER_FG, THEME_COLOR_PRIMARY_BG);

    mvwprintw(m_pWin, row, COL_START_ID, "%s", "Id");
    mvwhline(m_pWin, row + 1, COL_START_ID, 0, COL_WIDTH_ID);

    mvwprintw(m_pWin, row, COL_START_IF, "%s", "IF");
    mvwhline(m_pWin, row + 1, COL_START_IF, 0, COL_WIDTH_IF);

    mvwprintw(m_pWin, row, COL_START_DST_MAC, "%s", "Dst MAC");
    mvwhline(m_pWin, row + 1, COL_START_DST_MAC, 0, COL_WIDTH_DST_MAC);

    mvwprintw(m_pWin, row, COL_START_SRC_MAC, "%s", "Src MAC");
    mvwhline(m_pWin, row + 1, COL_START_SRC_MAC, 0, COL_WIDTH_SRC_MAC);

    mvwprintw(m_pWin, row, COL_START_LEN, "%s", "PktLen (B)");
    mvwhline(m_pWin, row + 1, COL_START_LEN, 0, COL_WIDTH_LEN);
}

void PageRaw::DrawData()
{
    uint32_t row = DATA_ROW_START;

    wmove(m_pWin, row, 0);
    wclrtobot(m_pWin);

    row = HEADER_ROW_START;
    uint32_t col = (m_pageCols > 21) ? m_pageCols - 21 : 0;

    wmove(m_pWin, row, col);

    if ((has_colors()) && (GetPacketView() == PacketViewHex))
    {
        setcolor(m_pWin,
            COLOR_BRIGHT_WHITE,
            GetConfig().GetThemeColor(THEME_COLOR_PRIMARY_BG));
        wprintw(m_pWin, "Key: ");

        setcolor(m_pWin,
            COLOR_BRIGHT_CYAN,
            GetConfig().GetThemeColor(THEME_COLOR_PRIMARY_BG));
        wprintw(m_pWin, "Ether ");
        setcolor(m_pWin,
            COLOR_BRIGHT_YELLOW,
            GetConfig().GetThemeColor(THEME_COLOR_PRIMARY_BG));
        wprintw(m_pWin, "IP ");
        setcolor(m_pWin,
            COLOR_BRIGHT_GREEN,
            GetConfig().GetThemeColor(THEME_COLOR_PRIMARY_BG));
        wprintw(m_pWin, "UDP ");
        setcolor(m_pWin,
            COLOR_BRIGHT_MAGENTA,
            GetConfig().GetThemeColor(THEME_COLOR_PRIMARY_BG));
        wprintw(m_pWin, "TCP ");

        setcolor(m_pWin,
            COLOR_BRIGHT_WHITE,
            GetConfig().GetThemeColor(THEME_COLOR_PRIMARY_BG));
    }
    else
    {
        wclrtoeol(m_pWin);
    }

    row = DATA_ROW_START;

    const uint32_t selectedIdx = GetData().Streams.SelectedIdx();
    bool drewGraph = false;

    const bool visited = GetData().Streams.VisitItem(selectedIdx,
        [&](const StreamItem &item)
        {
            SetThemeColor(THEME_COLOR_HEADER_FG, THEME_COLOR_PRIMARY_BG);
            if (item.IsInUse() && item.IsLocked())
            {
                mvwprintw(m_pWin, row, COL_START_ID, "*%u", selectedIdx);
            }
            else
            {
                mvwprintw(m_pWin, row, COL_START_ID, " %u", selectedIdx);
            }

            if (!item.IsInUse())
            {
                mvwprintw(m_pWin, row, COL_START_DST_MAC, "(slot empty)");
                m_pktDataRows = 0;
                return;
            }

            std::shared_ptr<const PktData> pPkt = item.LastPktData();
            if (!pPkt)
            {
                mvwprintw(m_pWin, row, COL_START_DST_MAC, "(slot empty)");
                m_pktDataRows = 0;
                return;
            }

            // If new entry, make brighter
            if (item.AgeMS() <= ENTRY_EXPIRE_MS / 2)
            {
                SetThemeColor(THEME_COLOR_NORMAL_FG, THEME_COLOR_PRIMARY_BG);
            }
            else
            {
                SetThemeColor(THEME_COLOR_OLD_FG, THEME_COLOR_PRIMARY_BG);
            }

            mvwprintw(m_pWin,
                row,
                COL_START_IF,
                "%*u",
                COL_WIDTH_IF,
                pPkt->SrcPort());
            mvwprintw(m_pWin,
                row,
                COL_START_DST_MAC,
                "%*s",
                COL_WIDTH_DST_MAC,
                pPkt->StringAt("eth.dst-mac").c_str());
            mvwprintw(m_pWin,
                row,
                COL_START_SRC_MAC,
                "%*s",
                COL_WIDTH_SRC_MAC,
                pPkt->StringAt("eth.src-mac").c_str());
            mvwprintw(m_pWin,
                row,
                COL_START_LEN,
                "%*u",
                COL_WIDTH_LEN,
                pPkt->RawPktLengthB());

            uint32_t contentRow = row + 1;
            mvwhline(m_pWin,
                contentRow,
                COL_START_ID,
                0,
                ClampSubtract(m_pageCols, COL_START_ID));

            if ((GetPacketView() == PacketViewHex))
            {
                m_pktDataRows = HexViewRowCount(pPkt->RawPktLengthB());
                DrawPacketHexView(*pPkt,
                    PKT_VIEW_START,
                    0,
                    PKT_VIEW_ROWS,
                    m_pageCols,
                    m_hexViewRowStartOffset,
                    true);
            }
            else if ((GetPacketView() == PacketViewDecode))
            {
                // One decode line per parsed field.
                m_pktDataRows = static_cast<uint32_t>(pPkt->size());
                DrawPacketDecodeView(*pPkt,
                    PKT_VIEW_START,
                    PKT_VIEW_ROWS,
                    m_hexViewRowStartOffset);
            }
            else
            {
                // Keep the Y scale across frames so it contracts gradually
                // instead of collapsing whenever a burst leaves the window.
                if (!m_graphScaleValid ||
                    m_graphScaleStreamIdx != selectedIdx ||
                    m_graphScaleWindowMS != m_windowMS)
                {
                    m_graphYScale.Reset();
                    m_graphScaleStreamIdx = selectedIdx;
                    m_graphScaleWindowMS = m_windowMS;
                    m_graphScaleValid = true;
                }

                Chart ch("Stream bandwidth over time",
                    "ms",
                    "Mbps",
                    PKT_VIEW_START,
                    0,
                    PKT_VIEW_ROWS,
                    m_pageCols);

                ch.SetBgColor(GetConfig().GetThemeColor(THEME_COLOR_PRIMARY_BG));
                ch.SetTitleColor(
                    GetConfig().GetThemeColor(THEME_COLOR_NORMAL_FG));
                ch.SetAxisTitleColor(
                    GetConfig().GetThemeColor(THEME_COLOR_NORMAL_FG));
                ch.SetAxisColor(
                    GetConfig().GetThemeColor(THEME_COLOR_HEADER_FG));
                ch.SetDataColor(
                    GetConfig().GetThemeColor(THEME_COLOR_HIGHLIGHTED_FG));

                // Draw graph
                const uint32_t intervalCount = ch.GetXIntervalCnt();
                std::vector<double> wireMbps(intervalCount, 0.0);
                item.GetWireMbps(wireMbps.data(),
                    intervalCount,
                    m_windowMS);

                const ChartYScale yScale = m_graphYScale.Update(
                    wireMbps.data(), intervalCount, SteadyNowMS());
                ch.SetYScale(yScale);

                ch.SetXMaxVal(item.GetLastUpdateTimeMS() & 0xffff);
                ch.SetXMinVal(ClampSubtract(ch.GetXMaxVal(), m_windowMS));
                ch.SetXIntervalVal(m_windowMS / 10);
                ch.Draw(m_pWin, wireMbps.data(), intervalCount, false);
                drewGraph = true;
            }
        });

    if (!drewGraph)
    {
        m_graphScaleValid = false;
    }

    if (!visited)
    {
        mvwprintw(m_pWin, row, COL_START_DST_MAC, "(slot empty)");
        m_pktDataRows = 0;
    }

    if (GetPacketView() == PacketViewGraph)
    {
        SetThemeColor(THEME_COLOR_HEADER_FG, THEME_COLOR_PRIMARY_BG);
        mvwprintw(m_pWin,
            GetInputRow(),
            PAGE_INPUT_COL,
            "[TAB] cycle pkt view; +/- to zoom (%u ms window)",
            m_windowMS);
    }
    else
    {
        SetThemeColor(THEME_COLOR_HEADER_FG, THEME_COLOR_PRIMARY_BG);
        mvwprintw(m_pWin,
            GetInputRow(),
            PAGE_INPUT_COL,
            "[TAB] cycle pkt view; Page+up/down to scroll");
    }
}

void PageRaw::ZoomIn(void)
{
    if (m_windowMS >= 200)
    {
        m_windowMS -= 100;
    }
}

void PageRaw::ZoomOut(void)
{
    if (m_windowMS < 10000)
    {
        m_windowMS += 100;
    }
}

bool PageRaw::OnKeyPress(int ch)
{
    switch (ch)
    {
    case 'F':
        GetData().Streams.ToggleSelectedLock();
        return true;

        break;

    case '\t':
        if (m_pktView == PacketViewHex)
        {
            m_pktView = PacketViewDecode;
        }
        else if (m_pktView == PacketViewDecode)
        {
            m_pktView = PacketViewGraph;
        }
        else if (m_pktView == PacketViewGraph)
        {
            m_pktView = PacketViewHex;
        }
        return true;
        break;

    case KEY_UP:
        GetData().Streams.LineUp();
        return true;
        break;

    case KEY_DOWN:
        GetData().Streams.LineDown();
        return true;
        break;

    case KEY_PPAGE:
        PageUp();
        return true;
        break;
    case KEY_NPAGE:
        PageDown();
        return true;
        break;
    case KEY_CTRL_HOME:
    case KEY_CTRL_HOME_2:
        CtrlHome();
        return true;
        break;
    case KEY_CTRL_END:
    case KEY_CTRL_END_2:
        CtrlEnd();
        return true;
        break;

    case '-':
        ZoomOut();
        return true;
        break;

    case '+':
    case '=':
        ZoomIn();
        return true;
        break;

    default:
        // NoticeMsg("Unknown command: 0x%x", ch);
        break;
    }

    return false;
}

void PageRaw::PageUp()
{
    if (m_hexViewRowStartOffset > 0)
    {
        m_hexViewRowStartOffset--;
    }
}

void PageRaw::PageDown()
{
    if (m_hexViewRowStartOffset + PKT_VIEW_ROWS < m_pktDataRows)
    {
        m_hexViewRowStartOffset++;
    }
}

void PageRaw::CtrlHome()
{
    m_hexViewRowStartOffset = 0;
}

void PageRaw::CtrlEnd()
{
    if ((PKT_VIEW_ROWS > 0) && (m_pktDataRows >= PKT_VIEW_ROWS))
    {
        m_hexViewRowStartOffset = m_pktDataRows - PKT_VIEW_ROWS;
    }
    else
    {
        m_hexViewRowStartOffset = 0;
    }
}

bool PageRaw::OnMouseEvent(MEVENT event)
{
    if (event.bstate == MOUSE_SCROLL_UP)
    {
        GetData().Streams.LineUp();
        return true;
    }
    else if (event.bstate == MOUSE_SCROLL_DOWN)
    {
        GetData().Streams.LineDown();
        return true;
    }
    return false;
}
