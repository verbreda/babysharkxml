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

#include "page_help.h"
#include "draw_common.h"

#define COL_1          COL_S
#define COL_1_WIDTH    16
#define COL_2          (COL_1 + COL_1_WIDTH + COL_GAP)
#define COL_2_WIDTH    40

#define DATA_ROW_START 3
#define DATA_ROWS      ClampSubtract(m_pageRows, 5)

extern unsigned int help_len;
extern unsigned char help[];

PageHelp::PageHelp(WINDOW *pWin, uint32_t rows, uint32_t cols, Data &data) :
    PageBase(pWin, rows, cols, data, PAGE_NAME_HELP)
{
    m_scrollHelpStartRow = 0;

    m_helpDocRows = 1;
    for (unsigned int i = 0; i < help_len; i++)
    {
        if (help[i] == '\n')
        {
            m_helpDocRows++;
        }
    }
}

void PageHelp::DrawHeaders()
{
    SetThemeColor(THEME_COLOR_HEADER_FG, THEME_COLOR_PRIMARY_BG);

    mvwprintw(m_pWin,
        HEADER_ROW_START,
        COL_1,
        "Baby Shark Network Sniffer v. %s        Config: %s",
        VERSION, GetData().GetConfigFilePath().c_str());
}

void PageHelp::DrawData()
{
    uint32_t row = DATA_ROW_START;

    SetThemeColor(THEME_COLOR_HEADER_FG, THEME_COLOR_PRIMARY_BG);

    wmove(m_pWin, row, 0);

    uint32_t docRow = 0;
    for (unsigned int i = 0; i < help_len; i++)
    {
        if (docRow >= m_scrollHelpStartRow)
        {
            waddch(m_pWin, help[i]);
        }

        if (help[i] == '\n')
        {
            docRow++;
            if (docRow > m_scrollHelpStartRow + DATA_ROWS)
            {
                break;
            }
        }
    }

    SetThemeColor(THEME_COLOR_SELECTED_FG, THEME_COLOR_SELECTED_BG);
    mvwprintw(m_pWin,
        ClampSubtract(GetStatusRow(), 1),
        0,
        "Lines %u through %u of %u (Up/Dn/PgUp/PgDn/Home/End to scroll)",
        m_scrollHelpStartRow + 1,
        m_scrollHelpStartRow + DATA_ROWS,
        m_helpDocRows);
}

bool PageHelp::OnKeyPress(int ch)
{
    switch (ch)
    {
    case KEY_PPAGE:
        m_scrollHelpStartRow = (m_scrollHelpStartRow > DATA_ROWS) ?
            m_scrollHelpStartRow - DATA_ROWS :
            0;
        return true;
        break;

    case KEY_NPAGE:
        m_scrollHelpStartRow =
            (m_scrollHelpStartRow + DATA_ROWS + DATA_ROWS <= m_helpDocRows) ?
            m_scrollHelpStartRow + DATA_ROWS :
            ((m_helpDocRows > DATA_ROWS) ? m_helpDocRows - DATA_ROWS : 0);
        return true;
        break;

    case KEY_UP:
        if (m_scrollHelpStartRow > 0)
        {
            m_scrollHelpStartRow--;
        }
        return true;
        break;

    case KEY_DOWN:
        if (m_scrollHelpStartRow + DATA_ROWS < m_helpDocRows)
        {
            m_scrollHelpStartRow++;
        }
        return true;
        break;

    case KEY_HOME:
        m_scrollHelpStartRow = 0;
        return true;
        break;

    case KEY_END:
        m_scrollHelpStartRow =
            (m_helpDocRows > DATA_ROWS) ? m_helpDocRows - DATA_ROWS : 0;
        return true;
        break;
    };
    return false;
}
