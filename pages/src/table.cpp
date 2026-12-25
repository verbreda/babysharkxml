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

#include "table.h"
#include <array>

TableDef::TableDef(ConfigData &config,
    uint32_t startRow,
    uint32_t rows,
    uint32_t cols) :
    m_config(config)
{
    m_startRow = startRow;
    SetSize(rows, cols);

    m_scrollStartIdx = 0;
}

void TableDef::SetSize(uint32_t rows, uint32_t cols)
{
    m_viewRowCount = rows;
    m_viewColCount = cols;
}

uint32_t TableDef::GetColumnStartPos(uint32_t idx)
{
    uint32_t startPos = 0;

    for (uint32_t c = 0; c < idx; c++)
    {
        startPos += GetColumnWidth(c);
        startPos += COL_GAP;
    }

    return startPos;
}

uint32_t TableDef::GetTableWidth(void)
{
    uint32_t GetTableWidth = 0;
    for (uint32_t c = 0; c < GetColumnCount(); c++)
    {
        if (c > 0)
        {
            GetTableWidth += COL_GAP;
        }
        GetTableWidth += GetColumnWidth(c);
    }
    return GetTableWidth;
}

void TableDef::DrawHeaders(WINDOW *pWin)
{
    uint32_t row = m_startRow;
    wmove(pWin, row, COL_S);
    wclrtobot(pWin);

    setcolor(pWin,
        m_config.GetSelectedTheme().colors[THEME_COLOR_HEADER_FG],
        m_config.GetSelectedTheme().colors[THEME_COLOR_PRIMARY_BG]);

    if (COLS < (int)GetTableWidth())
    {
        mvwprintw(pWin, 2, 0, "Terminal too small to show table");
        return;
    }

    for (uint32_t colIdx = 0; colIdx < GetColumnCount(); colIdx++)
    {
        DrawTableText(pWin,
            row,
            GetColumnStartPos(colIdx),
            GetColumnWidth(colIdx),
            AlignCenter,
            GetColumnHeader1(colIdx));

        if (GetHeaderCount() == 2)
        {
            DrawTableText(pWin,
                row + 1,
                GetColumnStartPos(colIdx),
                GetColumnWidth(colIdx),
                AlignCenter,
                GetColumnHeader2(colIdx));

            mvwhline(pWin,
                row + 2,
                GetColumnStartPos(colIdx),
                0,
                GetColumnWidth(colIdx));
        }
        else
        {
            mvwhline(pWin,
                row + 1,
                GetColumnStartPos(colIdx),
                0,
                GetColumnWidth(colIdx));
        }
    }
}

void TableDef::DrawEntry(WINDOW *pWin, uint32_t entryIdx, uint32_t row)
{
    for (uint32_t line = 0; line < GetRowsPerEntry(); line++)
    {
        wattroff(pWin, A_STANDOUT);

        if (GetSelectedIdx() == (int32_t)entryIdx)
        {
            if (has_colors())
            {
                setcolor(pWin,
                    m_config.GetSelectedTheme().colors[THEME_COLOR_SELECTED_FG],
                    m_config.GetSelectedTheme()
                        .colors[THEME_COLOR_SELECTED_BG]);
            }
            else
            {
                wattron(pWin, A_STANDOUT);
            }
            mvwprintw(pWin, row, 0, "%*s", GetTableWidth(), " ");
        }

        for (uint32_t colIdx = 0; colIdx < GetColumnCount(); colIdx++)
        {
            wattroff(pWin, A_STANDOUT);

            if (GetSelectedIdx() == (int32_t)entryIdx)
            {
                if (has_colors())
                {
                    setcolor(pWin,
                        m_config.GetSelectedTheme()
                            .colors[THEME_COLOR_SELECTED_FG],
                        m_config.GetSelectedTheme()
                            .colors[THEME_COLOR_SELECTED_BG]);
                }
                else
                {
                    wattron(pWin, A_STANDOUT);
                }
            }
            else
            {
                setcolor(pWin,
                    m_config.GetSelectedTheme()
                        .colors[GetCellForeColor(entryIdx, colIdx)],
                    m_config.GetSelectedTheme()
                        .colors[GetCellBackColor(entryIdx, line, colIdx)]);
            }

            const std::string str = GetCellStringData(entryIdx, line, colIdx);
            DrawTableText(pWin,
                row,
                GetColumnStartPos(colIdx),
                GetColumnWidth(colIdx),
                GetColumnAlignment(colIdx),
                str);
        }
        row++;
    }
}

int32_t TableDef::GetEntryByRow(uint32_t r)
{
    uint32_t row = GetHeaderCount() + 1 + m_startRow;
    uint32_t entriesPerView = m_viewRowCount / GetRowsPerEntry();

    for (uint32_t entryIdx = m_scrollStartIdx;
        entryIdx < m_scrollStartIdx + entriesPerView;
        entryIdx++)
    {
        if (entryIdx < GetRowCount())
        {
            if ((r >= row) && (r <= row + (GetRowsPerEntry() - 1)))
            {
                return (int32_t)entryIdx;
            }
            row += GetRowsPerEntry();
        }
        else
        {
            break;
        }
    }

    return -1;
}

void TableDef::DrawData(WINDOW *pWin)
{
    uint32_t row = GetHeaderCount() + 1 + m_startRow;

    wmove(pWin, row, COL_S);
    wclrtobot(pWin);

    int32_t selectedIdx = GetSelectedIdx();

    uint32_t entriesPerView = m_viewRowCount / GetRowsPerEntry();

    if (selectedIdx < (int32_t)m_scrollStartIdx)
    {
        m_scrollStartIdx = selectedIdx;
    }
    else if (selectedIdx >= (int32_t)m_scrollStartIdx + (int32_t)entriesPerView)
    {
        m_scrollStartIdx = 1 + selectedIdx - entriesPerView;
    }

    if (COLS < (int)GetTableWidth())
    {
        mvwprintw(pWin, 2, 0, "Terminal too small to show table");
        return;
    }

    for (uint32_t entryIdx = m_scrollStartIdx;
        entryIdx < m_scrollStartIdx + entriesPerView;
        entryIdx++)
    {
        if (entryIdx < GetRowCount())
        {
            DrawEntry(pWin, entryIdx, row);
            row += GetRowsPerEntry();
        }
        else
        {
            break;
        }
    }
}

void TableRowDef::AddCol(const std::string &hdr1,
    const std::string &hdr2,
    uint32_t width,
    Align align)
{
    ColumnDef def;
    def.hdr1 = hdr1;
    def.hdr2 = hdr2;

    if (def.hdr2 != "")
    {
        m_hdrCnt = 2;
    }

    def.align = align;
    def.width = width;

    m_cols.push_back(def);
    m_data.push_back("");
}

void TableRowDef::SetData(uint32_t colIdx, const std::string &str)
{
    m_data[colIdx] = str;
}

void TableRowDef::ClrData(void)
{
    for (uint32_t colIdx = 0; colIdx < m_cols.size(); colIdx++)
    {
        m_data[colIdx] = "";
    }
}

void TableRowDef::DrawHeaderRow(WINDOW *pWin, uint32_t row)
{
    wmove(pWin, row, COL_S);
    wclrtoeol(pWin);

    uint32_t startColPos = 0;
    for (uint32_t colIdx = 0; colIdx < m_cols.size(); colIdx++)
    {
        DrawTableText(pWin,
            row,
            startColPos,
            m_cols[colIdx].width,
            AlignCenter,
            m_cols[colIdx].hdr1);

        if (m_hdrCnt == 2)
        {
            DrawTableText(pWin,
                row + 1,
                startColPos,
                m_cols[colIdx].width,
                AlignCenter,
                m_cols[colIdx].hdr2);

            mvwhline(pWin, row + 2, startColPos, 0, m_cols[colIdx].width);
        }
        else
        {
            mvwhline(pWin, row + 1, startColPos, 0, m_cols[colIdx].width);
        }

        startColPos += (m_cols[colIdx].width + COL_GAP);
    }
}

void TableRowDef::DrawDataRow(WINDOW *pWin, uint32_t row)
{
    uint32_t startColPos = 0;

    for (uint32_t colIdx = 0; colIdx < m_cols.size(); colIdx++)
    {
        DrawTableText(pWin,
            row,
            startColPos,
            m_cols[colIdx].width,
            m_cols[colIdx].align,
            m_data[colIdx]);

        startColPos += (m_cols[colIdx].width + COL_GAP);
    }
}
