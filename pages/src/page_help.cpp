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

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

#define COL_1          COL_S
#define COL_1_WIDTH    16
#define COL_2          (COL_1 + COL_1_WIDTH + COL_GAP)
#define COL_2_WIDTH    40

#define DATA_ROW_START 3
#define DATA_ROWS      ClampSubtract(m_pageRows, 5)

namespace {

// The user guide is installed as documentation and read at runtime instead of
// being embedded into the binary. Search order: an explicit override, the
// installed location, then the current working directory (where CMake also
// places a copy so the Help page works from the build tree).
constexpr const char *DEFAULT_HELP_PATH = "/usr/share/doc/babysharkxml/help.txt";

std::string LoadHelpDoc()
{
    std::vector<std::string> candidates;

    if (const char *overridePath = std::getenv("BABYSHARK_HELP_FILE"))
    {
        if (*overridePath != '\0')
        {
            candidates.emplace_back(overridePath);
        }
    }

    candidates.emplace_back(DEFAULT_HELP_PATH);
    candidates.emplace_back("help.txt");

    for (const std::string &path : candidates)
    {
        std::ifstream in(path, std::ios::binary);
        if (in)
        {
            return std::string(std::istreambuf_iterator<char>(in),
                std::istreambuf_iterator<char>());
        }
    }

    return std::string();
}

} // namespace

PageHelp::PageHelp(WINDOW *pWin, uint32_t rows, uint32_t cols, Data &data) :
    PageBase(pWin, rows, cols, data, PAGE_NAME_HELP),
    m_scrollHelpStartRow(0),
    m_helpDocRows(1),
    m_helpDoc(LoadHelpDoc())
{
    for (char c : m_helpDoc)
    {
        if (c == '\n')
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
    for (char c : m_helpDoc)
    {
        if (docRow >= m_scrollHelpStartRow)
        {
            waddch(m_pWin, static_cast<unsigned char>(c));
        }

        if (c == '\n')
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
