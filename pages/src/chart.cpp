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

#include "chart.h"
#include "draw_common.h"
#include <tgmath.h>

#define CHART_CHARS_PER_MARK 2

void Chart::DrawMark(WINDOW *pWin,
    uint32_t rprev,
    uint32_t r,
    uint32_t rnext,
    uint32_t c)
{
    if (rprev < r)
    {
        if (r < rnext)
        {
            // down down
            mvwaddch(pWin, r, c++, '\\');
        }
        else if (r > rnext)
        {
            // down up
            mvwaddch(pWin, r, c++, '\\');
            mvwaddch(pWin, r, c++, '/');
        }
        else
        {
            // down straight
            mvwaddch(pWin, r, c++, '\\');
            mvwaddch(pWin, r, c++, ACS_HLINE);
        }
    }
    else if (rprev > r)
    {
        if (r < rnext)
        {
            // up down
            mvwaddch(pWin, r, c++, '/');
            mvwaddch(pWin, r, c++, '\\');
        }
        else if (r > rnext)
        {
            // up up
            mvwaddch(pWin, r, c++, '/');
        }
        else
        {
            // up straight
            mvwaddch(pWin, r, c++, '/');
            mvwaddch(pWin, r, c++, ACS_HLINE);
        }
    }
    else
    {
        if (r < rnext)
        {
            // straight down
            mvwaddch(pWin, r, c++, ACS_HLINE);
            mvwaddch(pWin, r, c++, '\\');
        }
        else if (r > rnext)
        {
            // straight up
            mvwaddch(pWin, r, c++, ACS_HLINE);
            mvwaddch(pWin, r, c++, '/');
        }
        else
        {
            // straight straight
            mvwaddch(pWin, r, c++, ACS_HLINE);
            mvwaddch(pWin, r, c++, ACS_HLINE);
        }
    }
}

Chart::Chart(const std::string &_title,
    const std::string &_xTitle,
    const std::string &_yTitle,
    uint32_t _startRow,
    uint32_t _startCol,
    uint32_t _rows,
    uint32_t _cols)
{
    title = _title;
    chartTopRow = _startRow;
    chartRows = _rows;
    chartLeftCol = _startCol;
    chartCols = _cols;
    xTitle = _xTitle;
    yTitle = _yTitle;

    yMinVal = 0;
    yMaxVal = 1000;
    yIntervalVal = 200;
    yIntervalCnt = 1 + (yMaxVal - yMinVal) / yIntervalVal;

    uint32_t rem = (chartRows - 4) % yIntervalCnt;
    chartRows -= rem;

    titleRow = chartTopRow;

    xTitleRow = chartTopRow + chartRows - 1;
    xLabelRow = xTitleRow - 1;
    xAxisRow = xLabelRow - 1;

    plotBottomRow = xAxisRow - 1;
    plotRows = plotBottomRow - titleRow;

    yTitleCol = chartLeftCol;
    yLabelCols = 6;
    yLabelLeftCol = yTitleCol + 1;
    yAxisCol = yLabelLeftCol + 1 + yLabelCols;

    plotLeftCol = yAxisCol + 1;
    plotCols = chartLeftCol + chartCols - 1 - plotLeftCol;
    plotCenterCol = plotLeftCol + plotCols / 2;
    plotCenterRow = plotBottomRow - plotRows / 2;

    yScaleRowToVal = (yIntervalCnt * yIntervalVal) / plotRows;

    xIntervalCnt = plotCols / CHART_CHARS_PER_MARK;
}

void Chart::Draw(WINDOW *pWin,
    double *pSeries,
    uint32_t seriesCnt)
{

    setcolor(pWin, titleColor, bgColor);

    // Draw graph title
    mvwprintw(pWin,
        titleRow,
        plotCenterCol - title.size() / 2,
        "%s",
        title.c_str());

    setcolor(pWin, axisTitleColor, bgColor);

    // Draw X title
    mvwprintw(pWin,
        xTitleRow,
        plotCenterCol - xTitle.size() / 2,
        "%s",
        xTitle.c_str());

    // Draw y title
    uint32_t r = plotCenterRow - yTitle.size() / 2;
    for (uint32_t i = 0; i < yTitle.size(); i++)
    {
        mvwaddch(pWin, r, yTitleCol, yTitle[i]);
        r++;
    }

    setcolor(pWin, axisColor, bgColor);

    // Draw y axis
    mvwvline(pWin, titleRow + 1, yAxisCol, 0, plotRows);

    // Draw x axis
    mvwhline(pWin, xAxisRow, yAxisCol, 0, chartCols);
    mvwaddch(pWin, xAxisRow, yAxisCol, ACS_PLUS);

    // Draw y labels
    for (uint32_t yVal = yMinVal; yVal <= yMaxVal; yVal += yIntervalVal)
    {
        uint32_t row =
            plotBottomRow - round((double)yVal / (double)yScaleRowToVal);
        mvwprintw(pWin, row, yLabelLeftCol, "%*u", yLabelCols, yVal);
        mvwaddch(pWin, row, yAxisCol, ACS_PLUS);
    }

    // Draw x labels

    uint32_t c = plotLeftCol;

    uint32_t xVal = xMinVal;

    for (uint32_t i = 0; i < xIntervalCnt; i++)
    {
        if (i % 5 == 0)
        {
            mvwaddch(pWin, xAxisRow, c, ACS_PLUS);
            mvwprintw(pWin, xLabelRow, c - 2, "%u", xVal);
        }
        c += CHART_CHARS_PER_MARK;

        xVal += xIntervalVal;
    }

    // Draw series data

    setcolor(pWin, dataColor, bgColor);

    c = plotLeftCol;

    for (uint32_t i = 0; i < seriesCnt; i++)
    {
        uint32_t dataRow =
            plotBottomRow - round(pSeries[i] / (double)yScaleRowToVal);
        int rnext = dataRow;
        int rprev = dataRow;

        if (i < seriesCnt - 1)
        {
            rnext =
                plotBottomRow - round(pSeries[i + 1] / (double)yScaleRowToVal);
        }
        if (i > 0)
        {
            rprev =
                plotBottomRow - round(pSeries[i - 1] / (double)yScaleRowToVal);
        }

        if (dataRow >= plotBottomRow - plotRows)
        {
            DrawMark(pWin, rprev, dataRow, rnext, c);
        }

        if (c > plotLeftCol)
        {
            for (uint32_t r2 = rprev + 1; (r2 < dataRow); r2++)
            {
                if (r2 >= plotBottomRow - plotRows)
                {
                    mvwaddch(pWin, r2, c - 1, ACS_VLINE);
                }
            }
            for (uint32_t r2 = rprev - 1; (r2 > dataRow); r2--)
            {
                if (r2 >= plotBottomRow - plotRows)
                {
                    mvwaddch(pWin, r2, c, ACS_VLINE);
                }
            }
        }
        c += CHART_CHARS_PER_MARK;
    }
}
