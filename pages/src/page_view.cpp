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

#include "page_view.h"
#include "data.h"
#include "draw_common.h"
#include "streamlist.h"
#include <string>

#include "table_cfg.h"
#include <ncurses.h>

PageView::PageView(WINDOW *pWin,
    uint32_t rows,
    uint32_t cols,
    Data &data,
    TableConfig *pTableCfg) :
    PageBase(pWin, rows, cols, data, pTableCfg->GetName()),
    m_scrollStartIdx(0)
{
    m_pTableCfg = pTableCfg;
    m_viewColCount = cols;
    m_viewRowCount = rows - 5;
}

void PageView::Resize(uint32_t rows, uint32_t cols)
{
    PageBase::Resize(rows, cols);
    m_viewColCount = cols;
    m_viewRowCount = rows - 5;
}

void PageView::DrawHeaders()
{
    ConfigData cfg = GetConfig();

    uint32_t row = HEADER_ROW_START;

    wmove(m_pWin, row, COL_S);
    wclrtobot(m_pWin);

    setcolor(m_pWin,
        cfg.GetSelectedTheme().colors[THEME_COLOR_HEADER_FG],
        cfg.GetSelectedTheme().colors[THEME_COLOR_PRIMARY_BG]);

    if (m_viewColCount < m_pTableCfg->CalcTableWidth())
    {
        mvwprintw(m_pWin, 2, 0, "Terminal too small to show table");
        return;
    }

    for (uint32_t colIdx = 0; colIdx < m_pTableCfg->size(); colIdx++)
    {
        uint32_t indent =
            (m_pTableCfg->at(colIdx).fieldWidth -
                m_pTableCfg->at(colIdx).header1.label.length()) /
            2;

        uint8_t fg = m_pTableCfg->at(colIdx).header1.fgColor;
        uint8_t bg = m_pTableCfg->at(colIdx).header1.bgColor;
        if (fg == ColorDefault)
        {
            fg = cfg.GetSelectedTheme().colors[THEME_COLOR_HEADER_FG];
        }
        if (bg == ColorDefault)
        {
            bg = cfg.GetSelectedTheme().colors[THEME_COLOR_PRIMARY_BG];
        }
        setcolor(m_pWin, fg, bg);

        mvwprintw(m_pWin,
            row,
            m_pTableCfg->CalcFieldStartPos(colIdx) + indent,
            "%s",
            m_pTableCfg->at(colIdx).header1.label.c_str());

        if (m_pTableCfg->GetRowsPerRecord() == 2)
        {
            fg = m_pTableCfg->at(colIdx).header2.fgColor;
            bg = m_pTableCfg->at(colIdx).header2.bgColor;
            if (fg == ColorDefault)
            {
                fg = cfg.GetSelectedTheme().colors[THEME_COLOR_HEADER_FG];
            }
            if (bg == ColorDefault)
            {
                bg = cfg.GetSelectedTheme().colors[THEME_COLOR_PRIMARY_BG];
            }
            setcolor(m_pWin, fg, bg);

            indent =
                (m_pTableCfg->at(colIdx).fieldWidth -
                    m_pTableCfg->at(colIdx).header2.label.length()) /
                2;

            mvwprintw(m_pWin,
                row + 1,
                m_pTableCfg->CalcFieldStartPos(colIdx) + indent,
                "%s",
                m_pTableCfg->at(colIdx).header2.label.c_str());

            mvwhline(m_pWin,
                row + 2,
                m_pTableCfg->CalcFieldStartPos(colIdx),
                0,
                m_pTableCfg->at(colIdx).fieldWidth);
        }
        else
        {
            mvwhline(m_pWin,
                row + 1,
                m_pTableCfg->CalcFieldStartPos(colIdx),
                0,
                m_pTableCfg->at(colIdx).fieldWidth);
        }
    }
}

std::string PageView::GetEntryAsString(uint32_t entryIdx, std::string fieldName)
{
    if (fieldName == "index")
    {
        return std::to_string(entryIdx);
    }
    else if (fieldName == "")
    {
        return "";
    }

    StreamItem *pStreamItem = GetData().Streams.GetItem(entryIdx);

    if (pStreamItem == NULL)
    {
        return "";
    }

    if (!pStreamItem->IsInUse())
    {
        if (fieldName == "src-port-idx")
        {
            return "ND";
        }
    }

    std::string statsStr = pStreamItem->GetStatsByName(fieldName);
    if (statsStr != "")
    {
        return statsStr;
    }

    PktData *pData = pStreamItem->LastPktData();
    if (pData)
    {
        if (fieldName == "src-port-idx")
        {
            return std::to_string(pStreamItem->LastPktData()->SrcPort());
        }
        else
        {
            return pData->StringAt(fieldName);
        }
    }
    else
    {
        return "";
    }
}

void PageView::DrawEntry(uint32_t entryIdx, uint32_t row)
{
    ConfigData cfg = GetConfig();

    if (entryIdx >= STREAM_MAX_COUNT)
    {
        return;
    }

    for (uint32_t line = 0; line < m_pTableCfg->GetRowsPerRecord(); line++)
    {
        wattroff(m_pWin, A_STANDOUT);

        if (GetSelectedIdx() == (int32_t)entryIdx)
        {
            setcolor(m_pWin,
                cfg.GetSelectedTheme().colors[THEME_COLOR_SELECTED_FG],
                cfg.GetSelectedTheme().colors[THEME_COLOR_SELECTED_BG]);
            mvwprintw(m_pWin,
                row,
                0,
                "%*s",
                m_pTableCfg->CalcTableWidth(),
                " ");
        }

        for (uint32_t colIdx = 0; colIdx < m_pTableCfg->size(); colIdx++)
        {
            std::string dataField = "";
            Align align = AlignLeft;

            if (line == 0)
            {
                dataField = m_pTableCfg->at(colIdx).recordRow1.dataField;
                align = m_pTableCfg->at(colIdx).recordRow1.align;
            }
            else
            {
                dataField = m_pTableCfg->at(colIdx).recordRow2.dataField;
                align = m_pTableCfg->at(colIdx).recordRow2.align;
            }

            std::string str = GetEntryAsString(entryIdx, dataField);

            wattroff(m_pWin, A_STANDOUT);

            if (GetSelectedIdx() == (int32_t)entryIdx)
            {
                setcolor(m_pWin,
                    cfg.GetSelectedTheme().colors[THEME_COLOR_SELECTED_FG],
                    cfg.GetSelectedTheme().colors[THEME_COLOR_SELECTED_BG]);
            }
            else
            {
                uint8_t fg;
                uint8_t bg;
                if (line == 0)
                {
                    fg = m_pTableCfg->at(colIdx).recordRow1.fgColor;
                    bg = m_pTableCfg->at(colIdx).recordRow1.bgColor;
                }
                else
                {
                    fg = m_pTableCfg->at(colIdx).recordRow2.fgColor;
                    bg = m_pTableCfg->at(colIdx).recordRow2.bgColor;
                }
                if (fg == ColorDefault)
                {
                    fg = cfg.GetSelectedTheme().colors[THEME_COLOR_NORMAL_FG];
                }
                if (bg == ColorDefault)
                {
                    bg = cfg.GetSelectedTheme().colors[THEME_COLOR_PRIMARY_BG];
                }
                setcolor(m_pWin, fg, bg);
            }

            if (align == AlignLeft)
            {
                mvwprintw(m_pWin,
                    row,
                    m_pTableCfg->CalcFieldStartPos(colIdx),
                    "%-*s",
                    m_pTableCfg->at(colIdx).fieldWidth,
                    str.c_str());
            }
            else if (align == AlignRight)
            {
                mvwprintw(m_pWin,
                    row,
                    m_pTableCfg->CalcFieldStartPos(colIdx),
                    "%*s",
                    m_pTableCfg->at(colIdx).fieldWidth,
                    str.c_str());
            }
            else
            {
                uint32_t leftPad =
                    (m_pTableCfg->at(colIdx).fieldWidth - str.size()) / 2;
                mvwprintw(m_pWin,
                    row,
                    m_pTableCfg->CalcFieldStartPos(colIdx) + leftPad,
                    "%-s",
                    str.c_str());
            }
        }
        row++;
    }
}

void PageView::DrawData()
{
    ConfigData cfg = GetConfig();

    if (m_viewColCount < m_pTableCfg->CalcTableWidth())
    {
        mvwprintw(m_pWin, 2, 0, "Terminal too small to show table");
        return;
    }

    GetData().Streams.LockList();

    uint32_t row = m_pTableCfg->GetRowsPerRecord() + 1 + HEADER_ROW_START;

    wmove(m_pWin, row, COL_S);
    wclrtobot(m_pWin);

    int32_t selectedIdx = GetSelectedIdx();

    uint32_t entriesPerView = m_viewRowCount / m_pTableCfg->GetRowsPerRecord();

    if (selectedIdx < (int32_t)m_scrollStartIdx)
    {
        m_scrollStartIdx = selectedIdx;
    }
    else if (selectedIdx >= (int32_t)m_scrollStartIdx + (int32_t)entriesPerView)
    {
        m_scrollStartIdx = 1 + selectedIdx - entriesPerView;
    }

    for (uint32_t entryIdx = m_scrollStartIdx;
        entryIdx < m_scrollStartIdx + entriesPerView;
        entryIdx++)
    {
        DrawEntry(entryIdx, row);
        row += m_pTableCfg->GetRowsPerRecord();
    }

    GetData().Streams.UnlockList();

    SetThemeColor(THEME_COLOR_HEADER_FG, THEME_COLOR_PRIMARY_BG);
    mvwprintw(m_pWin,
        GetInputRow(),
        PAGE_INPUT_COL,
        "[C]lear all; Clear [S]tats; Sort [B]W, dst [M]AC; Toggle [W]ire "
        "stats");
}

bool PageView::OnKeyPress(int ch)
{
    struct StreamItem *pItem;

    switch (ch)
    {
    case KEY_HOME:
        GetData().Streams.Home();
        return true;
        break;

    case KEY_END:
        GetData().Streams.End();
        return true;
        break;

    case KEY_PPAGE:
        GetData().Streams.PageUp();
        return true;
        break;

    case KEY_NPAGE:
        GetData().Streams.PageDown();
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

    case 'B':
        GetData().Streams.Sort("stats.data-bw-bps", true);
        return true;
        break;

    case 'M':
        GetData().Streams.Sort("eth.dst-mac", false);
        return true;
        break;

    case 'S':
        GetData().Streams.ClearStats();
        return true;
        break;

    case 'C':
        GetData().Streams.Clear();
        return true;
        break;

    case 'F':
        GetData().Streams.LockList();
        pItem = GetData().Streams.GetSelectedItem();
        if (pItem != nullptr)
        {
            pItem->SetLocked(!pItem->IsLocked());
        }
        GetData().Streams.UnlockList();
        return true;
        break;

    default:
        break;
    }

    return false;
}

int32_t PageView::GetSelectedIdx(void)
{
    return (int32_t)GetData().Streams.SelectedIdx();
}

bool PageView::OnMouseEvent(MEVENT event)
{
    if (event.bstate == BUTTON1_CLICKED)
    {
        // int32_t idx = GetEntryByRow((uint32_t)event.y);
        // if(idx >= 0)
        // {
        //     GetData().Streams.SetSelectedIdx((uint32_t)idx);
        //     return true;
        // }
    }
    else if (event.bstate == MOUSE_SCROLL_UP)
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
