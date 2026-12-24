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
#include "draw_common.h"

enum Cols
{
    COL_IDX_NO = 0,
    COL_IDX_IF,
    COL_IDX_TIME,
    COL_IDX_SRC,
    COL_IDX_DST,
    COL_IDX_PROTO,
    COL_IDX_LEN
};

PageLog::PageLog(WINDOW *pWin, uint32_t rows, uint32_t cols, Data &data) :
    PageBase(pWin, rows, cols, data, PAGE_NAME_LOG),
    TableDef(data.Config, HEADER_ROW_START, (rows - 5) / 2, cols)
{
    m_selectedIdx = GetData().Log.Count();
    m_hexViewRowStartOffset = 0;
    m_pktDataRows = 0;
    UpdateLayout(rows, cols);

    m_pktView = PacketViewHex;
}

void PageLog::UpdateLayout(uint32_t rows, uint32_t cols)
{
    m_dividerRow = ((rows - 5) / 2 + 3);
    m_pktViewStartRow = m_dividerRow + 1;
    m_pktViewRowCount = GetInputRow() - m_pktViewStartRow - 1;

    TableDef::SetSize((rows - 5) / 2, cols);
}

void PageLog::Resize(uint32_t rows, uint32_t cols)
{
    assert((int)rows <= LINES);
    assert((int)cols <= COLS);

    PageBase::Resize(rows, cols);
    UpdateLayout(rows, cols);
}

static const std::string g_colHeaders[] =
    {"No", "IF", "Time", "Source", "Destination", "Proto", "LenB"};

static const uint32_t g_colWidths[] =
    {6, 2, 17, MAC_ADDRESS_STR_LEN - 1, MAC_ADDRESS_STR_LEN - 1, 5, 4};

static const Align g_colAlign[] = {AlignRight,
    AlignRight,
    AlignLeft,
    AlignLeft,
    AlignLeft,
    AlignLeft,
    AlignRight};

uint32_t PageLog::GetColumnWidth(uint32_t colIdx)
{
    return g_colWidths[colIdx];
}

Align PageLog::GetColumnAlignment(uint32_t colIdx)
{
    return g_colAlign[colIdx];
}

std::string PageLog::GetColumnHeader1(uint32_t colIdx)
{
    return g_colHeaders[colIdx];
}

void PageLog::DrawHeaders()
{
    GetData().Log.LockList();
    TableDef::DrawHeaders(m_pWin);
    GetData().Log.UnlockList();
}

uint32_t PageLog::GetColumnCount(void)
{
    return 7;
}

uint32_t PageLog::GetRowCount(void)
{
    return GetData().Log.Count();
}

std::string PageLog::GetCellStringData(uint32_t entryIdx,
    [[maybe_unused]]uint32_t line,
    uint32_t col)
{
    std::string str = "";
    char tmpStr[32];

    LogEntry *pEntry = GetData().Log.GetItemFromHead(entryIdx);
    if (pEntry != NULL)
    {
        switch (col)
        {
        case COL_IDX_NO:
            str = std::to_string(pEntry->pktNo);
            break;
        case COL_IDX_IF:
            str = std::to_string(pEntry->pkt.SrcPort());
            break;
        case COL_IDX_TIME:
            sprintf(tmpStr, "%ld.%06ld", pEntry->ts.tv_sec, pEntry->ts.tv_usec);
            str = std::string(tmpStr);
            break;
        case COL_IDX_SRC:
            str = pEntry->pkt.StringAt("eth.src-mac");
            break;
        case COL_IDX_DST:
            str = pEntry->pkt.StringAt("eth.dst-mac");
            break;
        case COL_IDX_PROTO:
            str = pEntry->pkt.StringAt("eth.typelen");
            break;
        case COL_IDX_LEN:
            str = std::to_string(pEntry->pkt.RawPktLengthB());
            break;
        default:
            break;
        };
    }

    return str;
}

ThemeColor PageLog::GetCellForeColor(uint32_t entryIdx,
    uint32_t col)
{
    if (col == 0)
    {
        return THEME_COLOR_HEADER_FG;
    }
    else
    {
        LogEntry *pEntry = GetData().Log.GetItemFromHead(entryIdx);
        if (pEntry == NULL)
        {
            return THEME_COLOR_HEADER_FG;
        }
        else
        {
            return THEME_COLOR_NORMAL_FG;
        }
    }
}

int32_t PageLog::GetSelectedIdx(void)
{
    return m_selectedIdx;
}

void PageLog::DrawData()
{
    GetData().Log.LockList();
    TableDef::DrawData(m_pWin);

    SetThemeColor(THEME_COLOR_HEADER_FG, THEME_COLOR_PRIMARY_BG);
    mvwhline(m_pWin, m_dividerRow, 0, 0, m_pageCols);

    LogEntry *pEntry = GetData().Log.GetItemFromHead(m_selectedIdx);

    if (pEntry != NULL)
    {
        if (GetPacketView() == PacketViewHex)
        {
            m_pktDataRows = HexViewRowCount(pEntry->pkt.RawPktLengthB());
        }
        else if (GetPacketView() == PacketViewDecode)
        {
            // m_pktDataRows = StrNewlineCount(pEntry->pkt.ToString());
        }

        if (m_hexViewRowStartOffset + m_pktViewRowCount > m_pktDataRows)
        {
            m_hexViewRowStartOffset = 0;
        }

        if (GetPacketView() == PacketViewHex)
        {
            DrawPacketHexView(pEntry->pkt,
                m_pktViewStartRow,
                0,
                m_pktViewRowCount,
                m_pageCols,
                m_hexViewRowStartOffset,
                true);
        }
        else if (GetPacketView() == PacketViewDecode)
        {
            DrawPacketDecodeView(pEntry->pkt,
                m_pktViewStartRow,
                m_pktViewRowCount,
                m_hexViewRowStartOffset);
        }
    }
    else
    {
        m_pktDataRows = 0;
    }

    GetData().Log.UnlockList();

    SetThemeColor(THEME_COLOR_HEADER_FG, THEME_COLOR_PRIMARY_BG);
    mvwprintw(m_pWin,
        GetInputRow(),
        PAGE_INPUT_COL,
        "[C]lear; Ctrl+up/down to scroll; [TAB] toggle hex/decode view");
}

bool PageLog::OnKeyPress(int ch)
{
    switch (ch)
    {
    case '\t':
        if (m_pktView == PacketViewHex)
        {
            m_pktView = PacketViewDecode;
        }
        else if (m_pktView == PacketViewDecode)
        {
            m_pktView = PacketViewHex;
        }
        return true;
        break;
    case KEY_HOME:
        Home();
        return true;
        break;
    case KEY_END:
        End();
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
    case KEY_UP:
        LineUp();
        return true;
        break;
    case KEY_DOWN:
        LineDown();
        return true;
        break;

    case KEY_CTRL_UP:
    case KEY_CTRL_UP_2:
        CtrlUp();
        return true;
        break;
    case KEY_CTRL_DN:
    case KEY_CTRL_DN_2:
        CtrlDown();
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
    case KEY_CTRL_PGUP:
    case KEY_CTRL_PGUP_2:
        CtrlPageUp();
        return true;
        break;
    case KEY_CTRL_PGDN:
    case KEY_CTRL_PGDN_2:
        CtrlPageDown();
        return true;
        break;

    case 'C':
        GetData().Log.Clear();
        return true;
        break;

    default:
        break;
    };

    return false;
}

void PageLog::Home()
{
    m_selectedIdx = 0;
}

void PageLog::End()
{
    uint32_t cnt = GetData().Log.Count();
    if (cnt > 0)
    {
        m_selectedIdx = cnt - 1;
    }
    else
    {
        m_selectedIdx = 0;
    }
}

void PageLog::PageUp()
{
    m_selectedIdx = (m_selectedIdx >= PAGE_SCROLL_DEFAULT_COUNT) ?
        m_selectedIdx - PAGE_SCROLL_DEFAULT_COUNT :
        0;
}

void PageLog::PageDown()
{
    uint32_t cnt = GetData().Log.Count();
    if (cnt == 0)
    {
        m_selectedIdx = 0;
    }
    else
    {
        m_selectedIdx = (m_selectedIdx + PAGE_SCROLL_DEFAULT_COUNT < cnt) ?
            m_selectedIdx + PAGE_SCROLL_DEFAULT_COUNT :
            cnt - 1;
    }
}

void PageLog::LineUp()
{
    m_selectedIdx = (m_selectedIdx > 0) ? m_selectedIdx - 1 : 0;
}

void PageLog::LineDown()
{
    uint32_t cnt = GetData().Log.Count();
    if (cnt > 0)
    {
        m_selectedIdx = (m_selectedIdx + 1 < cnt) ? m_selectedIdx + 1 : cnt - 1;
    }
    else
    {
        m_selectedIdx = 0;
    }
}

void PageLog::CtrlUp()
{
    if (m_hexViewRowStartOffset > 0)
    {
        m_hexViewRowStartOffset--;
    }
}

void PageLog::CtrlDown()
{
    if (m_hexViewRowStartOffset + m_pktViewRowCount < m_pktDataRows)
    {
        m_hexViewRowStartOffset++;
    }
}

void PageLog::CtrlPageUp()
{
    if (m_hexViewRowStartOffset > m_pktViewRowCount)
    {
        m_hexViewRowStartOffset -= m_pktViewRowCount;
    }
    else
    {
        m_hexViewRowStartOffset = 0;
    }
}

void PageLog::CtrlPageDown()
{
    if (m_hexViewRowStartOffset + m_pktViewRowCount < m_pktDataRows)
    {
        m_hexViewRowStartOffset += m_pktViewRowCount;
    }
}

void PageLog::CtrlHome()
{
    m_hexViewRowStartOffset = 0;
}

void PageLog::CtrlEnd()
{
    if (m_pktDataRows >= m_pktViewRowCount)
    {
        m_hexViewRowStartOffset = m_pktDataRows - m_pktViewRowCount;
    }
    else
    {
        m_hexViewRowStartOffset = 0;
    }
}

bool PageLog::OnMouseEvent(MEVENT event)
{
    if (event.bstate == BUTTON1_CLICKED)
    {
        int32_t idx = GetEntryByRow((uint32_t)event.y);
        if (idx >= 0)
        {
            m_selectedIdx = (uint32_t)idx;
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