#include "chart.h"

#include <cmath>
#include <cstdio>
#include <limits>

namespace
{
bool Check(bool condition, const char *message)
{
    if (!condition)
    {
        std::fprintf(stderr, "FAIL: %s\n", message);
        return false;
    }
    return true;
}
} // namespace

int main()
{
    bool ok = true;

    // Geometry must stay valid for tiny terminals: no unsigned underflow and
    // no division by zero when rows/columns are below the layout minimums.
    const uint32_t rowSizes[] = {0, 1, 4, 10, 24};
    const uint32_t colSizes[] = {0, 1, 10, 80};

    for (uint32_t rows: rowSizes)
    {
        for (uint32_t cols: colSizes)
        {
            Chart chart("title", "x", "Mbps", 0, 0, rows, cols);
            ok &= Check(chart.GetXIntervalCnt() >= 1,
                "chart interval count underflowed on a small terminal");

            double series[] = {0.0, 10.0, 1000.0};
            chart.AutoScaleY(series, 3);
            ok &= Check(chart.GetYMaxVal() >= 1000,
                "chart Y maximum did not cover the series");
            ok &= Check(chart.GetYIntervalVal() > 0,
                "chart Y interval became zero");
            ok &= Check(chart.GetYMaxVal() < 4000000000u,
                "chart Y maximum is unbounded");
        }
    }

    // A 10G link exceeds the old fixed 1000 Mbps ceiling; auto-scaling must
    // expand the axis instead of wrapping the plot rows.
    {
        Chart chart("title", "x", "Mbps", 1, 0, 20, 80);
        double fast[] = {0.0, 500.0, 4000.0, 10000.0};
        chart.AutoScaleY(fast, 4);
        ok &= Check(chart.GetYMaxVal() >= 10000,
            "chart did not auto-scale above 1000 Mbps");
        ok &= Check(chart.GetYIntervalVal() > 0,
            "auto-scaled chart has a zero Y interval");
    }

    // Non-finite and negative samples must not poison the scale.
    {
        Chart chart("title", "x", "Mbps", 1, 0, 20, 80);
        double bad[] = {std::nan(""), -5.0, std::numeric_limits<double>::infinity()};
        chart.AutoScaleY(bad, 3);
        ok &= Check(chart.GetYIntervalVal() > 0,
            "non-finite samples broke the Y interval");
        ok &= Check(chart.GetYMaxVal() > 0,
            "non-finite samples broke the Y maximum");
    }

    if (!ok)
    {
        return 1;
    }
    std::printf("UI geometry tests passed\n");
    return 0;
}
