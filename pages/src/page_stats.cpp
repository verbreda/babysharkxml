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

#include "page_stats.h"
#include "data.h"
#include "draw_common.h"
#include "pktstats.h"
#include <net/if.h>
#include <cstdio>
#include <string>

#define COL_IDX_ID 0
#define COL_IDX_NAME 1
#define COL_IDX_DIR 2
#define COL_IDX_BYTES 3
#define COL_IDX_PKTS 4
#define COL_IDX_BW 5
#define COL_IDX_OVERSIZE 6
#define COL_IDX_ERRORS 7

#define COL_WIDTH_ID 2
#define COL_WIDTH_NAME IFNAMSIZ
#define COL_WIDTH_DIR 3
#define COL_WIDTH_BYTES 9
#define COL_WIDTH_PKTS 9
#define COL_WIDTH_BW 9
#define COL_WIDTH_OVERSIZE 9
#define COL_WIDTH_ERRORS 9

static const std::string g_colWireHeaders1[] =
{
    "", "", "", "Wire", "Packets", "BW", "Oversz", "Reject"
};

static const std::string g_colDataHeaders1[] =
{
    "", "", "", "Data", "Packets", "BW", "Oversz", "Reject"
};

static const std::string g_colHeaders2[] =
{
    "Id", "IF", "Dir", "Bytes", "no.", "bps", "no.", "no."
};

static const uint32_t g_colWidths[] =
{
    COL_WIDTH_ID,
    COL_WIDTH_NAME,
    COL_WIDTH_DIR,
    COL_WIDTH_BYTES,
    COL_WIDTH_PKTS,
    COL_WIDTH_BW,
    COL_WIDTH_OVERSIZE,
    COL_WIDTH_ERRORS
};

static const Align g_colAlign[] =
{
    AlignRight,
    AlignLeft,
    AlignLeft,
    AlignRight,
    AlignRight,
    AlignRight,
    AlignRight,
    AlignRight
};

PageStats::PageStats(WINDOW *pWin, uint32_t rows, uint32_t cols, Data &data) :
    PageBase(pWin, rows, cols, data, PAGE_NAME_STATS),
    TableDef(data.Config, HEADER_ROW_START, rows - 5, cols)
{
}

void PageStats::Resize(uint32_t rows, uint32_t cols)
{
    PageBase::Resize(rows, cols);
    TableDef::SetSize(rows - 5, cols);
}

uint32_t PageStats::GetColumnWidth(uint32_t colIdx)
{
    return g_colWidths[colIdx];
}

Align PageStats::GetColumnAlignment(uint32_t colIdx)
{
    return g_colAlign[colIdx];
}

std::string PageStats::GetColumnHeader1(uint32_t colIdx)
{
    if (GetData().IsWireStats())
    {
        return g_colWireHeaders1[colIdx];
    }
    return g_colDataHeaders1[colIdx];
}

std::string PageStats::GetColumnHeader2(uint32_t colIdx)
{
    return g_colHeaders2[colIdx];
}

uint32_t PageStats::GetColumnCount(void)
{
    return 8;
}

uint32_t PageStats::GetRowCount(void)
{
    return static_cast<uint32_t>(GetData().InterfaceCount());
}

uint32_t PageStats::GetRowsPerEntry(void)
{
    return 2;
}

std::string PageStats::GetCellStringData(uint32_t entryIdx, uint32_t line, uint32_t col)
{
    if (entryIdx >= GetData().InterfaceCount())
    {
        return "";
    }

    const pcap_iface_mgr::InterfaceInfo info = GetData().InterfaceAt(entryIdx);
    const pcap_iface_mgr::InterfaceSession *pSession = GetData().SessionAt(entryIdx);
    if (pSession == nullptr || info.name.empty())
    {
        return "";
    }

    char tmpStr[32];
    const pcap_iface_mgr::PacketStats &sessionStats = pSession->stats();

    if (line == 0)
    {
        switch (col)
        {
        case COL_IDX_ID:
            return std::to_string(entryIdx);
        case COL_IDX_NAME:
            return info.name;
        case COL_IDX_DIR:
            return "RX";
        case COL_IDX_BYTES:
            Base10ToSIStr(GetData().IsWireStats() ?
                sessionStats.total_rx_wire_bytes() :
                sessionStats.total_rx_bytes(),
                tmpStr, sizeof(tmpStr));
            return std::string(tmpStr);
        case COL_IDX_PKTS:
            Base10ToSIStr(sessionStats.total_rx_packets(), tmpStr, sizeof(tmpStr));
            return std::string(tmpStr);
        case COL_IDX_BW:
            Base10ToSIStr(sessionStats.rx_bits_per_second(), tmpStr, sizeof(tmpStr));
            return std::string(tmpStr);
        case COL_IDX_OVERSIZE:
            Base10ToSIStr(sessionStats.rx_oversize_packets(), tmpStr, sizeof(tmpStr));
            return std::string(tmpStr);
        case COL_IDX_ERRORS:
            Base10ToSIStr(GetData().ParserRejectedPkts(entryIdx), tmpStr, sizeof(tmpStr));
            return std::string(tmpStr);
        default:
            return "";
        }
    }

    switch (col)
    {
    case COL_IDX_DIR:
        return "TX";
    case COL_IDX_BYTES:
        Base10ToSIStr(GetData().IsWireStats() ?
            sessionStats.total_tx_wire_bytes() :
            sessionStats.total_tx_bytes(),
            tmpStr, sizeof(tmpStr));
        return std::string(tmpStr);
    case COL_IDX_PKTS:
        Base10ToSIStr(sessionStats.total_tx_packets(), tmpStr, sizeof(tmpStr));
        return std::string(tmpStr);
    case COL_IDX_BW:
        Base10ToSIStr(sessionStats.tx_bits_per_second(), tmpStr, sizeof(tmpStr));
        return std::string(tmpStr);
    case COL_IDX_OVERSIZE:
    case COL_IDX_ERRORS:
    case COL_IDX_ID:
    case COL_IDX_NAME:
    default:
        return "";
    }
}

uint32_t PageStats::GetHeaderCount(void)
{
    return 2;
}

ThemeColor PageStats::GetCellForeColor(uint32_t entryIdx, uint32_t colIdx)
{
    if (entryIdx >= GetData().InterfaceCount())
    {
        return THEME_COLOR_NORMAL_FG;
    }
    const pcap_iface_mgr::InterfaceSession *pSession = GetData().SessionAt(entryIdx);
    if (pSession != nullptr && colIdx == COL_IDX_ID)
    {
        return THEME_COLOR_HEADER_FG;
    }
    return THEME_COLOR_NORMAL_FG;
}

void PageStats::DrawData()
{
    GetData().LockInterfaces();
    TableDef::DrawData(m_pWin);
    GetData().UnlockInterfaces();
}

void PageStats::DrawHeaders()
{
    TableDef::DrawHeaders(m_pWin);
}

bool PageStats::OnKeyPress(int ch)
{
    switch (ch)
    {
    case KEY_HOME:
        GetData().Home();
        return true;
    case KEY_END:
        GetData().End();
        return true;
    case KEY_PPAGE:
        GetData().PageUp();
        return true;
    case KEY_NPAGE:
        GetData().PageDown();
        return true;
    case KEY_UP:
        GetData().LineUp();
        return true;
    case KEY_DOWN:
        GetData().LineDown();
        return true;
    case 'W':
        if (GetData().IsWireStats())
        {
            GetData().SetDataStats();
        }
        else
        {
            GetData().SetWireStats();
        }
        return true;
    default:
        break;
    }
    return false;
}

int32_t PageStats::GetSelectedIdx(void)
{
    return static_cast<int32_t>(GetData().SelectedIdx());
}

bool PageStats::OnMouseEvent(MEVENT event)
{
    if (event.bstate == BUTTON1_CLICKED)
    {
        int32_t idx = GetEntryByRow((uint32_t)event.y);
        if (idx >= 0)
        {
            GetData().SetSelectedIdx((uint32_t)idx);
            return true;
        }
    }
    return false;
}
