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

#ifndef PAGE_VIEW_H
#define PAGE_VIEW_H

#include "common.h"
#include "data.h"
#include "draw_common.h"
#include "page_base.h"
#include "table_cfg.h"

class PageView : public PageBase, TableData
{
    uint32_t m_viewRowCount;
    TableConfig *m_pTableCfg;
    uint32_t m_viewColCount;
    uint32_t m_scrollStartIdx;

  public:
    PageView(WINDOW *pWin,
        uint32_t rows,
        uint32_t cols,
        Data &data,
        TableConfig *pTableCfg);

    void DrawHeaders() override;
    void DrawData() override;

    bool OnKeyPress(int ch) override;
    bool OnMouseEvent(MEVENT event) override;

    void Resize(uint32_t rows, uint32_t cols) override;

    int32_t GetSelectedIdx(void);

  private:
    void DrawEntry(uint32_t entryIdx,
        uint32_t row,
        int32_t selectedIdx,
        const Theme &theme);
    std::string GetEntryAsString(uint32_t entryIdx,
        const std::string &fieldName);
};

#endif