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
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <tgmath.h>

#define CHART_CHARS_PER_MARK 2
#define CHART_MIN_ROWS 6
#define CHART_MIN_COLS 12
#define CHART_MAX_X_INTERVALS 256

namespace
{
uint32_t ClampChartSize(uint32_t value, uint32_t minValue)
{
    return (value < minValue) ? minValue : value;
}

// Convert a data value to a clamped row inside the plot area. A signed result
// keeps values above the Y range from wrapping into a huge unsigned row and
// triggering enormous fill loops.
int32_t ValToChartRow(double val,
    double yScaleRowToVal,
    uint32_t plotBottomRow,
    uint32_t plotTopRow)
{
    if (!std::isfinite(val) || (yScaleRowToVal <= 0.0))
    {
        return static_cast<int32_t>(plotBottomRow);
    }

    int64_t row = static_cast<int64_t>(plotBottomRow) -
        static_cast<int64_t>(std::llround(val / yScaleRowToVal));

    if (row < static_cast<int64_t>(plotTopRow))
    {
        row = static_cast<int64_t>(plotTopRow);
    }
    if (row > static_cast<int64_t>(plotBottomRow))
    {
        row = static_cast<int64_t>(plotBottomRow);
    }

    return static_cast<int32_t>(row);
}
} // namespace

void Chart::DrawMark(WINDOW *pWin,
    int32_t rprev,
    int32_t r,
    int32_t rnext,
    int32_t c)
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
    chartRows = ClampChartSize(_rows, CHART_MIN_ROWS);
    chartLeftCol = _startCol;
    chartCols = ClampChartSize(_cols, CHART_MIN_COLS);
    xTitle = _xTitle;
    yTitle = _yTitle;

    yMinVal = 0;
    yMaxVal = 1000;
    yIntervalVal = 200;
    yIntervalCnt = 1 + (yMaxVal - yMinVal) / yIntervalVal;

    const uint32_t plotRowCount = chartRows - 4;
    const uint32_t rem = plotRowCount % yIntervalCnt;
    chartRows = ClampChartSize(chartRows - rem, CHART_MIN_ROWS);

    titleRow = chartTopRow;

    xTitleRow = chartTopRow + chartRows - 1;
    xLabelRow = xTitleRow - 1;
    xAxisRow = xLabelRow - 1;

    plotBottomRow = xAxisRow - 1;
    plotRows = (plotBottomRow > titleRow) ? plotBottomRow - titleRow : 1;

    yTitleCol = chartLeftCol;
    yLabelCols = 6;
    yLabelLeftCol = yTitleCol + 1;
    yAxisCol = yLabelLeftCol + 1 + yLabelCols;

    plotLeftCol = yAxisCol + 1;
    plotCols = (chartLeftCol + chartCols > plotLeftCol) ?
        chartLeftCol + chartCols - 1 - plotLeftCol :
        1;
    plotCenterCol = plotLeftCol + plotCols / 2;
    plotCenterRow = plotBottomRow - plotRows / 2;

    const double yRange =
        static_cast<double>(yIntervalCnt) * static_cast<double>(yIntervalVal);
    yScaleRowToVal = yRange / static_cast<double>(plotRows);
    if (yScaleRowToVal <= 0.0)
    {
        yScaleRowToVal = 1.0;
    }

    xIntervalCnt = plotCols / CHART_CHARS_PER_MARK;
    if (xIntervalCnt == 0)
    {
        xIntervalCnt = 1;
    }
    if (xIntervalCnt > CHART_MAX_X_INTERVALS)
    {
        xIntervalCnt = CHART_MAX_X_INTERVALS;
    }
}

ChartYScale Chart::ComputeNiceYScale(double headroomMaxVal)
{
    ChartYScale scale;

    if (!std::isfinite(headroomMaxVal) || (headroomMaxVal < 0.0))
    {
        headroomMaxVal = 0.0;
    }
    if (headroomMaxVal > 4.2e9)
    {
        headroomMaxVal = 4.2e9;
    }

    const uint32_t targetIntervals = 5;
    uint64_t maxRounded =
        static_cast<uint64_t>(std::ceil(headroomMaxVal));
    if (maxRounded < targetIntervals)
    {
        maxRounded = targetIntervals;
    }

    uint64_t rawStep =
        (maxRounded + targetIntervals - 1) / targetIntervals;
    if (rawStep < 1)
    {
        rawStep = 1;
    }

    // Round the step up to the next 1, 2, 5 or 10 times a power of ten.
    uint64_t magnitude = 1;
    while ((magnitude <= 1000000000ull) && ((magnitude * 10) <= rawStep))
    {
        magnitude *= 10;
    }

    const uint64_t norm = (rawStep + magnitude - 1) / magnitude;
    uint64_t niceNorm;

    if (norm <= 1)
    {
        niceNorm = 1;
    }
    else if (norm <= 2)
    {
        niceNorm = 2;
    }
    else if (norm <= 5)
    {
        niceNorm = 5;
    }
    else
    {
        niceNorm = 10;
    }

    const uint64_t step = niceNorm * magnitude;
    uint64_t intervals = (maxRounded + step - 1) / step;
    if (intervals < 1)
    {
        intervals = 1;
    }

    const uint64_t maxU32 = 0xFFFFFFFFull;
    const uint64_t yMax = step * intervals;

    scale.yIntervalVal = (step > maxU32) ? static_cast<uint32_t>(maxU32) :
        static_cast<uint32_t>(step);
    scale.yIntervalCnt = (intervals > maxU32) ? static_cast<uint32_t>(maxU32) :
        static_cast<uint32_t>(intervals);
    scale.yMaxVal = (yMax > maxU32) ? static_cast<uint32_t>(maxU32) :
        static_cast<uint32_t>(yMax);
    scale.yMinVal = 0;

    return scale;
}

void Chart::SetYScale(const ChartYScale &scale)
{
    yMinVal = scale.yMinVal;
    yMaxVal = scale.yMaxVal;
    yIntervalVal = (scale.yIntervalVal > 0) ? scale.yIntervalVal : 1;
    yIntervalCnt = (scale.yIntervalCnt > 0) ? scale.yIntervalCnt : 1;

    yScaleRowToVal = (plotRows > 0) ?
        static_cast<double>(yMaxVal) / static_cast<double>(plotRows) :
        1.0;
    if (yScaleRowToVal <= 0.0)
    {
        yScaleRowToVal = 1.0;
    }
}

void Chart::AutoScaleY(const double *pSeries, uint32_t seriesCnt)
{
    if ((pSeries == nullptr) || (seriesCnt == 0))
    {
        return;
    }

    double maxVal = 0.0;
    for (uint32_t i = 0; i < seriesCnt; i++)
    {
        if (std::isfinite(pSeries[i]) && (pSeries[i] > maxVal))
        {
            maxVal = pSeries[i];
        }
    }

    // Keep the scale bounded so the integer axis fields cannot overflow, and
    // add a little headroom so the highest sample sits just below the top line.
    if (maxVal > 4.0e9)
    {
        maxVal = 4.0e9;
    }
    maxVal *= 1.05;

    SetYScale(ComputeNiceYScale(maxVal));
}

void ChartYAutoScaler::Reset()
{
    m_level = 0.0;
    m_holdUntilMS = 0;
    m_lastUpdateMS = 0;
}

ChartYScale ChartYAutoScaler::Update(const double *pSeries,
    uint32_t seriesCnt,
    uint64_t nowMS)
{
    if ((pSeries == nullptr) || (seriesCnt == 0))
    {
        if (m_level > 0.0)
        {
            return Chart::ComputeNiceYScale(m_level);
        }
        return Chart::ComputeNiceYScale(5.0);
    }

    double maxVal = 0.0;
    for (uint32_t i = 0; i < seriesCnt; i++)
    {
        if (std::isfinite(pSeries[i]) && (pSeries[i] > maxVal))
        {
            maxVal = pSeries[i];
        }
    }
    if (maxVal > 4.0e9)
    {
        maxVal = 4.0e9;
    }

    // Keep an unquantized internal level so the nice-step rounding is only
    // applied to the output; otherwise quantization plateaus stall decay.
    const double headroomMax = maxVal * 1.05;
    const ChartYScale target = Chart::ComputeNiceYScale(headroomMax);

    if ((m_level <= 0.0) || (headroomMax > m_level))
    {
        // Grow immediately so bursts are never clipped and hold the new peak.
        m_level = headroomMax;
        m_holdUntilMS = nowMS + HOLD_TIME_MS;
    }
    else if (nowMS < m_holdUntilMS)
    {
        // Within the dwell window after the last peak: hold steady.
    }
    else
    {
        // Decay smoothly toward the target based on elapsed wall time, so
        // contraction is independent of UI refresh rate.
        const uint64_t elapsedMS =
            (nowMS > m_lastUpdateMS) ? (nowMS - m_lastUpdateMS) : 0;
        const double decay =
            std::exp(-static_cast<double>(elapsedMS) / DECAY_TIME_CONST_MS);
        m_level = headroomMax + (m_level - headroomMax) * decay;

        // Once the displayed nice band reaches the target band, settle exactly
        // on the target so steady traffic does not keep micro-decaying.
        if (Chart::ComputeNiceYScale(m_level).yMaxVal == target.yMaxVal)
        {
            m_level = headroomMax;
        }
    }

    m_lastUpdateMS = nowMS;
    return Chart::ComputeNiceYScale(m_level);
}

void Chart::Draw(WINDOW *pWin,
    const double *pSeries,
    uint32_t seriesCnt,
    bool autoScaleY)
{
    if (autoScaleY)
    {
        AutoScaleY(pSeries, seriesCnt);
    }

    int32_t plotTopRow = static_cast<int32_t>(plotBottomRow) -
        static_cast<int32_t>(plotRows);
    if (plotTopRow < 0)
    {
        plotTopRow = 0;
    }

    setcolor(pWin, titleColor, bgColor);

    // Draw graph title
    const int64_t titleCol =
        static_cast<int64_t>(plotCenterCol) -
        static_cast<int64_t>(title.size() / 2);
    if (titleCol >= 0)
    {
        mvwprintw(pWin, titleRow, static_cast<int>(titleCol), "%s",
            title.c_str());
    }

    setcolor(pWin, axisTitleColor, bgColor);

    // Draw X title
    const int64_t xTitleCol =
        static_cast<int64_t>(plotCenterCol) -
        static_cast<int64_t>(xTitle.size() / 2);
    if (xTitleCol >= 0)
    {
        mvwprintw(pWin, xTitleRow, static_cast<int>(xTitleCol), "%s",
            xTitle.c_str());
    }

    // Draw y title
    int64_t r = static_cast<int64_t>(plotCenterRow) -
        static_cast<int64_t>(yTitle.size() / 2);
    if (r < 0)
    {
        r = 0;
    }
    for (uint32_t i = 0; i < yTitle.size(); i++)
    {
        mvwaddch(pWin, static_cast<int>(r), yTitleCol, yTitle[i]);
        r++;
    }

    setcolor(pWin, axisColor, bgColor);

    // Draw y axis
    mvwvline(pWin, titleRow + 1, yAxisCol, 0, plotRows);

    // Draw x axis
    mvwhline(pWin, xAxisRow, yAxisCol, 0, chartCols);
    mvwaddch(pWin, xAxisRow, yAxisCol, ACS_PLUS);

    // Draw y labels
    if (yIntervalVal > 0)
    {
        for (int64_t yVal = static_cast<int64_t>(yMinVal);
            yVal <= static_cast<int64_t>(yMaxVal);
            yVal += static_cast<int64_t>(yIntervalVal))
        {
            const int32_t row = ValToChartRow(static_cast<double>(yVal),
                yScaleRowToVal,
                plotBottomRow,
                static_cast<uint32_t>(plotTopRow));
            mvwprintw(pWin, row, yLabelLeftCol, "%*lld", yLabelCols,
                static_cast<long long>(yVal));
            mvwaddch(pWin, row, yAxisCol, ACS_PLUS);
        }
    }

    // Draw x labels, spread across the configured relative range.
    int32_t c = static_cast<int32_t>(plotLeftCol);

    const int64_t xSpan = (xMaxVal > xMinVal) ?
        static_cast<int64_t>(xMaxVal - xMinVal) :
        0;
    const uint32_t xDiv = (xIntervalCnt > 1) ? (xIntervalCnt - 1) : 1;

    for (uint32_t i = 0; i < xIntervalCnt; i++)
    {
        if (i % 5 == 0)
        {
            int64_t labelCol = static_cast<int64_t>(c) - 2;
            const int64_t xVal = static_cast<int64_t>(xMinVal) +
                (xSpan * static_cast<int64_t>(i)) /
                    static_cast<int64_t>(xDiv);
            if (labelCol < 0)
            {
                labelCol = 0;
            }
            mvwaddch(pWin, xAxisRow, c, ACS_PLUS);
            mvwprintw(pWin, xLabelRow, static_cast<int>(labelCol), "%lld",
                static_cast<long long>(xVal));
        }
        c += CHART_CHARS_PER_MARK;

        if (c >= static_cast<int32_t>(plotLeftCol + plotCols))
        {
            break;
        }
    }

    // Draw series data
    setcolor(pWin, dataColor, bgColor);

    c = static_cast<int32_t>(plotLeftCol);

    const uint32_t drawCnt =
        (pSeries != nullptr) ? std::min(xIntervalCnt, seriesCnt) : 0;

    for (uint32_t i = 0; i < drawCnt; i++)
    {
        const int32_t dataRow = ValToChartRow(pSeries[i],
            yScaleRowToVal,
            plotBottomRow,
            static_cast<uint32_t>(plotTopRow));
        int32_t rnext = dataRow;
        int32_t rprev = dataRow;

        if (i + 1 < drawCnt)
        {
            rnext = ValToChartRow(pSeries[i + 1],
                yScaleRowToVal,
                plotBottomRow,
                static_cast<uint32_t>(plotTopRow));
        }
        if (i > 0)
        {
            rprev = ValToChartRow(pSeries[i - 1],
                yScaleRowToVal,
                plotBottomRow,
                static_cast<uint32_t>(plotTopRow));
        }

        // Values outside the Y range are clamped by ValToChartRow(), so spikes
        // are drawn at the top/bottom row instead of disappearing or wrapping.
        if (c + CHART_CHARS_PER_MARK <=
            static_cast<int32_t>(plotLeftCol + plotCols))
        {
            DrawMark(pWin, rprev, dataRow, rnext, c);

            if (c > static_cast<int32_t>(plotLeftCol))
            {
                for (int32_t r2 = rprev + 1; r2 < dataRow; r2++)
                {
                    if ((r2 >= plotTopRow) &&
                        (r2 <= static_cast<int32_t>(plotBottomRow)))
                    {
                        mvwaddch(pWin, r2, c - 1, ACS_VLINE);
                    }
                }
                for (int32_t r2 = rprev - 1; r2 > dataRow; r2--)
                {
                    if ((r2 >= plotTopRow) &&
                        (r2 <= static_cast<int32_t>(plotBottomRow)))
                    {
                        mvwaddch(pWin, r2, c, ACS_VLINE);
                    }
                }
            }
        }
        c += CHART_CHARS_PER_MARK;
    }
}
