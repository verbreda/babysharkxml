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

#ifndef CHART_H
#define CHART_H

#include "common.h"
#include "page_base.h"
#include <ncurses.h>
#include <string>

class Chart
{
    std::string title;
    uint32_t chartLeftCol;
    uint32_t chartCols;
    uint32_t chartTopRow;
    uint32_t chartRows;

    uint32_t titleRow;

    uint32_t plotLeftCol;
    uint32_t plotBottomRow;
    uint32_t plotCols;
    uint32_t plotRows;
    uint32_t plotCenterCol;
    uint32_t plotCenterRow;

    std::string xTitle;
    uint32_t xTitleRow;
    uint32_t xLabelRow;
    uint32_t xAxisRow;
    uint32_t xIntervalCnt = 0;
    uint32_t xMinVal = 0;
    uint32_t xMaxVal = 0;
    uint32_t xIntervalVal = 0;

    std::string yTitle;
    uint32_t yTitleCol;
    uint32_t yLabelCols;
    uint32_t yLabelLeftCol;
    uint32_t yAxisCol;

    uint32_t yMinVal;
    uint32_t yMaxVal;
    uint32_t yIntervalVal;
    uint32_t yIntervalCnt;

    double yScaleRowToVal;

    int bgColor = 0;
    int titleColor = 0;
    int axisTitleColor = 0;
    int axisColor = 0;
    int dataColor = 0;

    static void DrawMark(WINDOW *pWin,
        int32_t rprev,
        int32_t r,
        int32_t rnext,
        int32_t c);

  public:
    // Choose a "nice" Y-axis range from the series so values above the old
    // fixed 1000 Mbps ceiling (for example a 10G link) still fit.
    void AutoScaleY(const double *pSeries, uint32_t seriesCnt);
    Chart(const std::string &title,
        const std::string &xTitle,
        const std::string &yTitle,
        uint32_t startRow,
        uint32_t startCol,
        uint32_t rows,
        uint32_t cols);

    // Getters
    int GetBgColor() const
    {
        return bgColor;
    }

    int GetTitleColor() const
    {
        return titleColor;
    }

    int GetAxisTitleColor() const
    {
        return axisTitleColor;
    }

    int GetAxisColor() const
    {
        return axisColor;
    }

    int GetDataColor() const
    {
        return dataColor;
    }

    uint32_t GetXIntervalVal() const
    {
        return xIntervalVal;
    }

    uint32_t GetXIntervalCnt() const
    {
        return xIntervalCnt;
    }

    uint32_t GetXMinVal() const
    {
        return xMinVal;
    }

    uint32_t GetXMaxVal() const
    {
        return xMaxVal;
    }

    uint32_t GetYMinVal() const
    {
        return yMinVal;
    }

    uint32_t GetYMaxVal() const
    {
        return yMaxVal;
    }

    uint32_t GetYIntervalVal() const
    {
        return yIntervalVal;
    }

    // Setters
    void SetBgColor(int color)
    {
        bgColor = color;
    }

    void SetTitleColor(int color)
    {
        titleColor = color;
    }

    void SetAxisTitleColor(int color)
    {
        axisTitleColor = color;
    }

    void SetAxisColor(int color)
    {
        axisColor = color;
    }

    void SetDataColor(int color)
    {
        dataColor = color;
    }

    void SetXIntervalVal(uint32_t intervalVal)
    {
        xIntervalVal = intervalVal;
    }

    void SetXIntervalCnt(uint32_t intervalCnt)
    {
        xIntervalCnt = intervalCnt;
    }

    void SetXMinVal(uint32_t minVal)
    {
        xMinVal = minVal;
    }

    void SetXMaxVal(uint32_t maxVal)
    {
        xMaxVal = maxVal;
    }

    void SetYMinVal(uint32_t minVal)
    {
        yMinVal = minVal;
    }

    void SetYMaxVal(uint32_t maxVal)
    {
        yMaxVal = maxVal;
    }

    void Draw(WINDOW *pWin,
        const double *pSeries,
        uint32_t seriesCnt);
};

#endif
