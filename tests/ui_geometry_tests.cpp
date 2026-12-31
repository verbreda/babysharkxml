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

    // Live stream bandwidth Y scaling must grow immediately for bursts, hold
    // the peak for a dwell time, then decay gradually instead of snapping down.
    {
        ChartYAutoScaler scaler;
        const double small[] = {10.0};
        const double spike[] = {1000.0};

        const ChartYScale initial = scaler.Update(small, 1, 1000);
        ok &= Check(initial.yMaxVal >= 10 && initial.yMaxVal < 100,
            "initial live Y scale did not fit the baseline series");

        const ChartYScale burst = scaler.Update(spike, 1, 1100);
        ok &= Check(burst.yMaxVal >= 1000,
            "live Y scale did not grow immediately for a burst");

        // Quiet frames during the hold window must not contract the scale.
        bool held = true;
        for (uint64_t now = 1150; now <= 6000; now += 50)
        {
            const ChartYScale s = scaler.Update(small, 1, now);
            held = held && (s.yMaxVal == burst.yMaxVal);
        }
        ok &= Check(held,
            "live Y scale contracted during the post-burst hold window");

        // Even right after the hold expires it must stay well above baseline.
        const ChartYScale earlyDecay = scaler.Update(small, 1, 6050);
        ok &= Check(earlyDecay.yMaxVal > initial.yMaxVal * 2,
            "live Y scale snapped down right after hold expired");

        // Over subsequent frames it must contract monotonically (never grow
        // while input stays quiet) with ticks aligned to the ceiling.
        uint32_t prevYMax = earlyDecay.yMaxVal;
        bool monotonicDecay = true;
        for (uint64_t now = 6100; now <= 120000; now += 50)
        {
            const ChartYScale s = scaler.Update(small, 1, now);
            monotonicDecay = monotonicDecay && (s.yMaxVal <= prevYMax) &&
                (s.yIntervalVal > 0) && (s.yIntervalCnt > 0) &&
                (static_cast<uint64_t>(s.yIntervalVal) * s.yIntervalCnt ==
                    s.yMaxVal);
            prevYMax = s.yMaxVal;
        }
        ok &= Check(monotonicDecay,
            "live Y scale did not decay monotonically with aligned ticks");
        ok &= Check(prevYMax == initial.yMaxVal,
            "live Y scale did not eventually settle at the baseline scale");

        ok &= Check(scaler.Update(small, 1, 120050).yMaxVal == initial.yMaxVal,
            "settled live Y scale drifted at steady baseline");

        // A null/empty series leaves the current scale intact.
        ok &= Check(scaler.Update(nullptr, 0, 120060).yMaxVal ==
                initial.yMaxVal,
            "empty series changed the held live Y scale");

        // Reset() clears the held peak so a new context fits immediately.
        scaler.Reset();
        ok &= Check(scaler.Update(small, 1, 120100).yMaxVal == initial.yMaxVal,
            "Reset did not clear the held live Y scale");

        // SetYScale applies the computed scale and ticks to a Chart.
        Chart chart("title", "ms", "Mbps", 1, 0, 20, 80);
        chart.SetYScale(burst);
        ok &= Check(chart.GetYMinVal() == 0 &&
                chart.GetYMaxVal() == burst.yMaxVal &&
                chart.GetYIntervalVal() == burst.yIntervalVal,
            "Chart::SetYScale did not apply the damped scale");
    }

    if (!ok)
    {
        return 1;
    }
    std::printf("UI geometry tests passed\n");
    return 0;
}
