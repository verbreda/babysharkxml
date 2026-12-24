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

#ifndef PAGE_LIST_H
#define PAGE_LIST_H

#include "common.h"
#include "data.h"
#include "draw_common.h"
#include "pktlist.h"
#include "page_base.h"

class PageList : public PageBase, TableDef
{
    uint32_t m_selectedIdx;
    uint32_t m_hexViewRowStartOffset;
    uint32_t m_pktDataRows;
    uint32_t m_dividerRow;
    uint32_t m_pktViewStartRow;
    uint32_t m_pktViewRowCount;

    PacketView m_pktView;

    void UpdateLayout(uint32_t rows, uint32_t cols);

  public:
    PageList(WINDOW *pWin, uint32_t rows, uint32_t cols, Data &data);

    PacketView GetPacketView()
    {
        return m_pktView;
    }

    void SetPacketView(PacketView pktView)
    {
        m_pktView = pktView;
    }

    void DrawHeaders() override;
    void DrawData() override;
    bool OnKeyPress(int ch) override;
    bool OnMouseEvent(MEVENT event) override;

    uint32_t GetColumnCount(void) override;
    uint32_t GetRowCount(void) override;
    std::string GetCellStringData(uint32_t entryIdx,
        uint32_t line,
        uint32_t col) override;
    ThemeColor GetCellForeColor(uint32_t entryIdx,
        uint32_t col) override;
    uint32_t GetColumnWidth(uint32_t colIdx) override;
    Align GetColumnAlignment(uint32_t colIdx) override;
    std::string GetColumnHeader1(uint32_t colIdx) override;
    int32_t GetSelectedIdx(void) override;

    void Resize(uint32_t rows, uint32_t cols) override;

    void Home();
    void End();
    void PageUp();
    void PageDown();
    void LineUp();
    void LineDown();

    void CtrlUp();
    void CtrlDown();
    void CtrlPageUp();
    void CtrlPageDown();
    void CtrlHome();
    void CtrlEnd();
};

#endif