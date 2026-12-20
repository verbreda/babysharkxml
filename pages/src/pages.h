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

#ifndef PAGES_H
#define PAGES_H

#include "common.h"
#include "data.h"
#include <ncurses.h>
#include <string>
#include <vector>

bool InstallTerminationSignalHandlers();
int ConsumeTerminationSignal();
int TerminationSignal();
void ShutdownTerminationSignalHandlers();

// Forward declaration to avoid circular dependencies
class PageBase;

class Pages
{
  private:
    WINDOW *m_pWin;
    uint32_t m_pageRows;
    uint32_t m_pageCols;
    Data &m_data;
    uint32_t m_pageIdx;

    std::vector<PageBase *> m_pages;
    PageBase *m_pCurrentPage;

    bool m_refreshPage;

  public:
    explicit Pages(Data &data);
    ~Pages();

    // Getters for screen dimensions
    uint32_t GetInputRow() const
    {
        return m_pageRows - 2;
    }

    uint32_t GetStatusRow() const
    {
        return m_pageRows - 1;
    }

    // Drawing functions
    void ShowSplash();
    void DrawModeBar();
    void DrawStatusBar();

    // Page navigation
    void ChangePage(uint32_t newpage);
    void ChangePage(const std::string &name);

    // Event handling
    bool OnModeBarClicked(int c);
    void GuiThread();

    // Input handling
    bool OnMouseEvent(const MEVENT &event);
    bool OnKeyPress(int key);

    // Window management
    void Resize(uint32_t rows, uint32_t cols);
    void SetThemeColor(ThemeColor fg, ThemeColor bg);

    // Getters for data access
    Data &GetData()
    {
        return m_data;
    }

    ConfigData &GetConfig()
    {
        return m_data.Config;
    }

    // Utility functions
    bool IsRefreshRequired() const
    {
        return m_refreshPage;
    }

    void SetRefreshRequired(bool refresh)
    {
        m_refreshPage = refresh;
    }

    PageBase *GetCurrentPage() const
    {
        return m_pCurrentPage;
    }
};

#endif // PAGES_H
