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

#include "page_ifaces.h"
#include "draw_common.h"
#include "port.h"
#include <algorithm>
#include <cstdio>
#include <string>
#include <unistd.h>

#define COL_IDX_ID        0
#define COL_IDX_NAME      1
#define COL_IDX_MAC       2
#define COL_IDX_IP        3
#define COL_IDX_RX_STATUS 4
#define COL_IDX_TX_STATUS 5

static const std::string g_colHeaders[] = {"Id",
    "Interface",
    "MAC Address",
    "IPv4 Address",
    "RX Status",
    "TX Status"};

static const uint32_t g_colWidths[] =
    {2, IFNAMSIZ, MAC_ADDRESS_STR_LEN - 1, IPV4_MAX_STR_LEN - 1, 9, 9};

static const Align g_colAlign[] =
    {AlignRight, AlignLeft, AlignLeft, AlignLeft, AlignLeft, AlignLeft};

PageIfaces::PageIfaces(WINDOW *pWin, uint32_t rows, uint32_t cols, Data &data) :
    PageBase(pWin, rows, cols, data, PAGE_NAME_IFACES),
    TableDef(data.Config, HEADER_ROW_START, rows - 5, cols)
{
}

void PageIfaces::Resize(uint32_t rows, uint32_t cols)
{
    PageBase::Resize(rows, cols);
    TableDef::SetSize(rows - 5, cols);
}

uint32_t PageIfaces::GetColumnWidth(uint32_t colIdx)
{
    return g_colWidths[colIdx];
}

Align PageIfaces::GetColumnAlignment(uint32_t colIdx)
{
    return g_colAlign[colIdx];
}

std::string PageIfaces::GetColumnHeader1(uint32_t colIdx)
{
    return g_colHeaders[colIdx];
}

uint32_t PageIfaces::GetColumnCount(void)
{
    return 6;
}

uint32_t PageIfaces::GetRowCount(void)
{
    return GetData().Ports.size();
}

std::string PageIfaces::GetCellStringData(uint32_t entryIdx,
    [[maybe_unused]] uint32_t line,
    uint32_t col)
{
    std::string str = "";
    PortPCAP *pEntry = GetData().Ports[entryIdx];
    if (pEntry != NULL)
    {
        switch (col)
        {
        case COL_IDX_ID:
            str = std::to_string(entryIdx);
            break;

        case COL_IDX_NAME:
            str = std::string(pEntry->ifName);
            break;

        case COL_IDX_MAC:
            str = pEntry->macAddress.ToString();
            break;

        case COL_IDX_IP:
            str = pEntry->ipAddress.ToString();
            break;

        case COL_IDX_RX_STATUS:
            if (pEntry->isActive)
            {
                str = "Active";
            }
            else
            {
                str = "Inactive";
            }
            break;

        case COL_IDX_TX_STATUS:
            if (pEntry->isTxActive)
            {
                str = "Active";
            }
            else
            {
                str = "Inactive";
            }
            break;

        default:
            break;
        };
    }

    return str;
}

uint32_t PageIfaces::GetHeaderCount(void)
{
    return 1;
}

ThemeColor PageIfaces::GetCellForeColor(uint32_t entryIdx,
    uint32_t col)
{
    PortPCAP *pEntry = GetData().Ports[entryIdx];

    if (pEntry != NULL)
    {
        switch (col)
        {
        case COL_IDX_ID:
            return THEME_COLOR_HEADER_FG;
            break;

        case COL_IDX_RX_STATUS:
            if (pEntry->isActive)
            {
                return THEME_COLOR_ACTIVE_FG;
            }
            else
            {
                return THEME_COLOR_INACTIVE_FG;
            }
            break;

        case COL_IDX_TX_STATUS:
            if (pEntry->isTxActive)
            {
                return THEME_COLOR_ACTIVE_FG;
            }
            else
            {
                return THEME_COLOR_INACTIVE_FG;
            }
            break;

        default:
            break;
        };
    }

    return THEME_COLOR_NORMAL_FG;
}

void PageIfaces::DrawData()
{
    GetData().Ports.LockPortList();
    TableDef::DrawData(m_pWin);
    GetData().Ports.UnlockPortList();

    SetThemeColor(THEME_COLOR_HEADER_FG, THEME_COLOR_PRIMARY_BG);
    char status[256];
    const uint32_t selectedPort = GetData().Ports.SelectedIdx();
    bool hasSelection = false;
    uint64_t oversized = 0;
    uint64_t truncated = 0;
    uint64_t rejected = 0;
    uint64_t rxPackets = 0;
    uint64_t rxBytes = 0;
    uint64_t rxBitsPerSecond = 0;
    std::string interfaceName;
    GetData().Ports.LockPortList();
    if (selectedPort < GetData().Ports.size())
    {
        PortPCAP *port = GetData().Ports.at(selectedPort);
        if (port != nullptr)
        {
            hasSelection = true;
            interfaceName = port->ifName;
            oversized = port->oversizedPacketCount.load();
            truncated = port->truncatedPacketCount.load();
            rejected = port->parserRejectedPacketCount.load();
            rxPackets = port->RxStats.TotalPkts();
            rxBytes = port->RxStats.TotalDataBytes();
            rxBitsPerSecond = port->RxStats.DataBandwidth();
        }
    }
    GetData().Ports.UnlockPortList();

    if (hasSelection)
    {
        snprintf(status, sizeof(status),
            "[Space] RX [R]eload [F]ilter | %s rx=%llu pkts/%lluB %llubps over=%llu trunc=%llu reject=%llu",
            interfaceName.c_str(),
            static_cast<unsigned long long>(rxPackets),
            static_cast<unsigned long long>(rxBytes),
            static_cast<unsigned long long>(rxBitsPerSecond),
            static_cast<unsigned long long>(oversized),
            static_cast<unsigned long long>(truncated),
            static_cast<unsigned long long>(rejected));
    }
    else
    {
        const std::string queryError = GetData().Ports.LastQueryError();
        if (!queryError.empty())
        {
            snprintf(status, sizeof(status),
                "[R]eload interfaces; no interfaces: %s",
                queryError.c_str());
        }
        else
        {
            snprintf(status, sizeof(status),
                "[R]eload interfaces; no selected interface");
        }
    }
    if (m_pageCols > PAGE_INPUT_COL)
    {
        mvwaddnstr(m_pWin,
            GetInputRow(),
            PAGE_INPUT_COL,
            status,
            static_cast<int>(std::min<uint32_t>(
                m_pageCols - PAGE_INPUT_COL,
                static_cast<uint32_t>(sizeof(status) - 1))));
    }
}

void PageIfaces::DrawHeaders()
{
    TableDef::DrawHeaders(m_pWin);
}

bool PageIfaces::OnMouseEvent(MEVENT event)
{
    if (event.bstate == BUTTON1_CLICKED)
    {
        int32_t idx = GetEntryByRow((uint32_t)event.y);
        if (idx >= 0)
        {
            GetData().Ports.SetSelectedIdx((uint32_t)idx);
            return true;
        }
    }
    else if (event.bstate == BUTTON1_DOUBLE_CLICKED)
    {
        int32_t idx = GetEntryByRow((uint32_t)event.y);
        if (idx >= 0)
        {
            GetData().Ports.SetSelectedIdx((uint32_t)idx);
            return OnKeyPress(' ');
        }
    }
    return false;
}

bool PageIfaces::OnKeyPress(int ch)
{
    uint32_t selectedPort = GetData().Ports.SelectedIdx();

    char tmpStr[128];

    switch (ch)
    {
    case 'R':
        if (GetData().LoadInterfaces() == STATUS_OK)
        {
            NoticeMsg("Interfaces and addresses reloaded");
        }
        else
        {
            ErrorMsg("Unable to reload interfaces: %s",
                GetData().Ports.LastQueryError().c_str());
        }
        break;

    case ' ':
        if (selectedPort < GetData().Ports.size())
        {
            if (GetData().Ports.at(selectedPort)->isActive)
            {
                GetData().Ports.at(selectedPort)->PortClose();
            }
            else
            {
                GetData().Ports.at(selectedPort)->PortOpen();
            }
        }
        return true;
        break;

    case KEY_HOME:
        GetData().Ports.Home();
        return true;
        break;

    case KEY_END:
        GetData().Ports.End();
        return true;
        break;

    case KEY_UP:
        GetData().Ports.LineUp();
        return true;
        break;

    case KEY_DOWN:
        GetData().Ports.LineDown();
        return true;
        break;

    case 'F':
        if (selectedPort < GetData().Ports.size())
        {
            SetThemeColor(THEME_COLOR_NORMAL_FG, THEME_COLOR_PRIMARY_BG);
            if (STATUS_OK == InputStr("Set capture filter: ", tmpStr, 64))
            {

                if (GetData()
                        .Ports.at(selectedPort)
                        ->SetCaptureFilter(tmpStr) == STATUS_ERROR)
                {
                    ErrorMsg("ERROR: invalid filter.");
                }
                if (GetData().Ports.at(selectedPort)->isActive)
                {
                    GetData().Ports.at(selectedPort)->PortClose();
                    GetData().Ports.at(selectedPort)->PortOpen();
                }
            }
            else
            {
                ErrorMsg("ERROR: invalid filter.");
            }
        }
        else
        {
            ErrorMsg("ERROR: select inteface first.");
        }
        return true;
        break;

    default:
        break;
    };

    return false;
}

int32_t PageIfaces::GetSelectedIdx(void)
{
    return (int32_t)GetData().Ports.SelectedIdx();
}
