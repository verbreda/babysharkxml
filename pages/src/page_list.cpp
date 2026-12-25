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

#include "page_list.h"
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

PageList::PageList(WINDOW *pWin, uint32_t rows, uint32_t cols, Data &data) :
    PageBase(pWin, rows, cols, data, PAGE_NAME_LIST),
    TableDef(data.Config, HEADER_ROW_START, ClampSubtract(rows, 5) / 2, cols)
{
    m_selectedIdx = GetData().Lst.Count();
    m_hexViewRowStartOffset = 0;
    m_pktDataRows = 0;
    UpdateLayout(rows, cols);

    m_pktView = PacketViewHex;
}

void PageList::UpdateLayout(uint32_t rows, uint32_t cols)
{
    const uint32_t tableRows = ClampSubtract(rows, 5) / 2;
    m_dividerRow = tableRows + 3;
    m_pktViewStartRow = m_dividerRow + 1;
    m_pktViewRowCount = ClampSubtract(GetInputRow(),
        m_pktViewStartRow + 1);

    TableDef::SetSize(tableRows, cols);
}

void PageList::Resize(uint32_t rows, uint32_t cols)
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

uint32_t PageList::GetColumnWidth(uint32_t colIdx)
{
    return g_colWidths[colIdx];
}

Align PageList::GetColumnAlignment(uint32_t colIdx)
{
    return g_colAlign[colIdx];
}

std::string PageList::GetColumnHeader1(uint32_t colIdx)
{
    return g_colHeaders[colIdx];
}

void PageList::DrawHeaders()
{
    TableDef::DrawHeaders(m_pWin);
}

uint32_t PageList::GetColumnCount(void)
{
    return 7;
}

uint32_t PageList::GetRowCount(void)
{
    return GetData().Lst.Count();
}

std::string PageList::GetCellStringData(uint32_t entryIdx,
    [[maybe_unused]]uint32_t line,
    uint32_t col)
{
    std::string str = "";
    char tmpStr[32];

    GetData().Lst.VisitEntryFromHead(entryIdx,
        [&](const PktEntry &entry)
        {
            switch (col)
            {
            case COL_IDX_NO:
                str = std::to_string(entry.pktNo);
                break;
            case COL_IDX_IF:
                str = std::to_string(entry.pkt.SrcPort());
                break;
            case COL_IDX_TIME:
                sprintf(tmpStr,
                    "%ld.%06ld",
                    entry.ts.tv_sec,
                    entry.ts.tv_usec);
                str = std::string(tmpStr);
                break;
            case COL_IDX_SRC:
                str = entry.pkt.StringAt("eth.src-mac");
                break;
            case COL_IDX_DST:
                str = entry.pkt.StringAt("eth.dst-mac");
                break;
            case COL_IDX_PROTO:
                str = entry.pkt.StringAt("eth.typelen");
                break;
            case COL_IDX_LEN:
                str = std::to_string(entry.pkt.RawPktLengthB());
                break;
            default:
                break;
            }
        });

    return str;
}

ThemeColor PageList::GetCellForeColor(uint32_t entryIdx,
    uint32_t col)
{
    if (col == 0)
    {
        return THEME_COLOR_HEADER_FG;
    }

    bool exists = false;
    GetData().Lst.VisitEntryFromHead(entryIdx,
        [&exists](const PktEntry &)
        {
            exists = true;
        });
    return exists ? THEME_COLOR_NORMAL_FG : THEME_COLOR_HEADER_FG;
}

int32_t PageList::GetSelectedIdx(void)
{
    return m_selectedIdx;
}

void PageList::DrawData()
{
    TableDef::DrawData(m_pWin);

    SetThemeColor(THEME_COLOR_HEADER_FG, THEME_COLOR_PRIMARY_BG);
    mvwhline(m_pWin, m_dividerRow, 0, 0, m_pageCols);

    std::optional<PktEntry> pEntry =
        GetData().Lst.GetEntryFromHead(m_selectedIdx);

    if (pEntry.has_value())
    {
        if (GetPacketView() == PacketViewHex)
        {
            m_pktDataRows = HexViewRowCount(pEntry->pkt.RawPktLengthB());
        }
        else if (GetPacketView() == PacketViewDecode)
        {
            // One decode line per parsed field.
            m_pktDataRows = static_cast<uint32_t>(pEntry->pkt.size());
        }

        if ((m_hexViewRowStartOffset > m_pktDataRows) ||
            (m_pktViewRowCount > m_pktDataRows - m_hexViewRowStartOffset))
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

    SetThemeColor(THEME_COLOR_HEADER_FG, THEME_COLOR_PRIMARY_BG);
    mvwprintw(m_pWin,
        GetInputRow(),
        PAGE_INPUT_COL,
        "[C]lear; Ctrl+up/down to scroll; [TAB] toggle hex/decode view");
}

bool PageList::OnKeyPress(int ch)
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
        GetData().Lst.Clear();
        return true;
        break;

    default:
        break;
    };

    return false;
}

void PageList::Home()
{
    m_selectedIdx = 0;
}

void PageList::End()
{
    uint32_t cnt = GetData().Lst.Count();
    if (cnt > 0)
    {
        m_selectedIdx = cnt - 1;
    }
    else
    {
        m_selectedIdx = 0;
    }
}

void PageList::PageUp()
{
    m_selectedIdx = (m_selectedIdx >= PAGE_SCROLL_DEFAULT_COUNT) ?
        m_selectedIdx - PAGE_SCROLL_DEFAULT_COUNT :
        0;
}

void PageList::PageDown()
{
    uint32_t cnt = GetData().Lst.Count();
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

void PageList::LineUp()
{
    m_selectedIdx = (m_selectedIdx > 0) ? m_selectedIdx - 1 : 0;
}

void PageList::LineDown()
{
    uint32_t cnt = GetData().Lst.Count();
    if (cnt > 0)
    {
        m_selectedIdx = (m_selectedIdx + 1 < cnt) ? m_selectedIdx + 1 : cnt - 1;
    }
    else
    {
        m_selectedIdx = 0;
    }
}

void PageList::CtrlUp()
{
    if (m_hexViewRowStartOffset > 0)
    {
        m_hexViewRowStartOffset--;
    }
}

void PageList::CtrlDown()
{
    if (m_hexViewRowStartOffset + m_pktViewRowCount < m_pktDataRows)
    {
        m_hexViewRowStartOffset++;
    }
}

void PageList::CtrlPageUp()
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

void PageList::CtrlPageDown()
{
    if ((m_pktViewRowCount > 0) &&
        (m_hexViewRowStartOffset + m_pktViewRowCount < m_pktDataRows))
    {
        m_hexViewRowStartOffset += m_pktViewRowCount;
    }
}

void PageList::CtrlHome()
{
    m_hexViewRowStartOffset = 0;
}

void PageList::CtrlEnd()
{
    if ((m_pktViewRowCount > 0) && (m_pktDataRows >= m_pktViewRowCount))
    {
        m_hexViewRowStartOffset = m_pktDataRows - m_pktViewRowCount;
    }
    else
    {
        m_hexViewRowStartOffset = 0;
    }
}

bool PageList::OnMouseEvent(MEVENT event)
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