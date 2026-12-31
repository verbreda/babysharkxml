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

#ifndef PAGE_RAW_H
#define PAGE_RAW_H

#include "chart.h"
#include "common.h"
#include "data.h"
#include "draw_common.h"
#include "page_base.h"

class PageRaw : public PageBase
{
    uint32_t m_hexViewRowStartOffset;
    uint32_t m_pktDataRows = 0;
    PacketView m_pktView;
    uint32_t m_windowMS;
    ChartYAutoScaler m_graphYScale;
    uint32_t m_graphScaleStreamIdx = 0;
    uint32_t m_graphScaleWindowMS = 0;
    bool m_graphScaleValid = false;

  public:
    PageRaw(WINDOW *pWin, uint32_t rows, uint32_t cols, Data &data);
    void DrawHeaders() override;
    void DrawData() override;
    bool OnKeyPress(int ch) override;
    bool OnMouseEvent(MEVENT event) override;

    void PageUp();
    void PageDown();
    void CtrlHome();
    void CtrlEnd();
    void ZoomIn(void);
    void ZoomOut(void);

    PacketView GetPacketView()
    {
        return m_pktView;
    }

    void SetPacketView(PacketView pktView)
    {
        m_pktView = pktView;
    }
};

#endif