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

/* AI-assisted: portions of this file were generated or modified with AI
   assistance (OpenCode / Big Pickle) and reviewed by the maintainer. All such
   portions are licensed under the MIT License above. See AI_USAGE.md. */

#include "common.h"
#include "pktstats.h"

#include <algorithm>
#include <chrono>
#include <cstdio>

namespace {

uint64_t NowMS()
{
    using clock = std::chrono::steady_clock;
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            clock::now().time_since_epoch()).count());
}

} // namespace

PktStats::PktStats()
{
    ClearStats();
}

PktStats::PktStats(const PktStats &other)
    : m_stats(other.m_stats)
{
    std::lock_guard<std::mutex> lock(other.m_mutex);
    m_oversizePkts = other.m_oversizePkts;
    m_unsupportedPkts = other.m_unsupportedPkts;
    m_lastUpdateMS = other.m_lastUpdateMS;
}

void PktStats::ClearStats()
{
    m_stats.Clear();

    std::lock_guard<std::mutex> lock(m_mutex);
    m_oversizePkts = 0;
    m_unsupportedPkts = 0;
    m_lastUpdateMS = NowMS();
}

void PktStats::AddToStats(uint32_t pktLenB)
{
    m_stats.AddRxPacket(pktLenB);

    std::lock_guard<std::mutex> lock(m_mutex);
    m_lastUpdateMS = NowMS();
}

void PktStats::AddOversizePkt()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_oversizePkts++;
}

void PktStats::AddUnsupportedPkt()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_unsupportedPkts++;
}

void PktStats::SetOversizePkts(uint64_t count)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_oversizePkts = count;
}

void PktStats::GetWireMbps(double *pArrMbps, uint32_t cnt, uint64_t windowMS) const
{
    if ((pArrMbps == NULL) || (cnt == 0) || (windowMS == 0))
    {
        return;
    }

    // The shared library emits oldest-to-newest; the graphs expect
    // newest-to-oldest, so reverse the series in place after the call.
    m_stats.GetRxWireMbps(pArrMbps, cnt, windowMS);
    std::reverse(pArrMbps, pArrMbps + cnt);
}

void PktStats::GetDataMbps(double *pArrMbps, uint32_t cnt, uint64_t windowMS) const
{
    if ((pArrMbps == NULL) || (cnt == 0) || (windowMS == 0))
    {
        return;
    }

    m_stats.GetRxDataMbps(pArrMbps, cnt, windowMS);
    std::reverse(pArrMbps, pArrMbps + cnt);
}

void PktStats::UpdateBandwidth(uint32_t windowMS)
{
    m_stats.UpdateBandwidth(windowMS);

    std::lock_guard<std::mutex> lock(m_mutex);
    m_lastUpdateMS = NowMS();
}

void Base10ToSIStr(uint64_t cnt, char *siStr, size_t size)
{
    if ((siStr == NULL) || (size == 0))
    {
        return;
    }

    if (cnt >= 1000000000ull)
    {
        snprintf(siStr, size, "%3.2f G", (double)cnt / 1000000000.0);
    }
    else if (cnt >= 1000000ull)
    {
        snprintf(siStr, size, "%3.2f M", (double)cnt / 1000000.0);
    }
    else
    {
        snprintf(siStr, size, "%" PRIu64, cnt);
    }
}

bool PktStats::IsStatsField(const std::string &str)
{
    static const char *const names[] = {
        "stats.packet-count",
        "stats.age-ms",
        "stats.data-bw-bps",
        "stats.wire-bw-bps",
        "stats.peak-data-bw-bps",
        "stats.peak-wire-bw-bps",
        "stats.data-bytes",
        "stats.wire-bytes"
    };

    for (const char *name: names)
    {
        if (str == name)
        {
            return true;
        }
    }
    return false;
}

std::string PktStats::GetStatsByName(const std::string &str) const
{
    std::string result = "";
    char tmpStr[32];

    if (str == "stats.packet-count")
    {
        result = std::to_string(TotalPkts());
    }
    else if (str == "stats.age-ms")
    {
        result = std::to_string(AgeMS());
    }
    else if (str == "stats.data-bw-bps")
    {
        Base10ToSIStr(DataBandwidth(), tmpStr, sizeof(tmpStr));
        result = std::string(tmpStr);
    }
    else if (str == "stats.wire-bw-bps")
    {
        Base10ToSIStr(WireBandwidth(), tmpStr, sizeof(tmpStr));
        result = std::string(tmpStr);
    }
    else if (str == "stats.peak-data-bw-bps")
    {
        Base10ToSIStr(PeakDataBandwidth(), tmpStr, sizeof(tmpStr));
        result = std::string(tmpStr);
    }
    else if (str == "stats.peak-wire-bw-bps")
    {
        Base10ToSIStr(PeakWireBandwidth(), tmpStr, sizeof(tmpStr));
        result = std::string(tmpStr);
    }
    else if (str == "stats.data-bytes")
    {
        Base10ToSIStr(TotalDataBytes(), tmpStr, sizeof(tmpStr));
        result = std::string(tmpStr);
    }
    else if (str == "stats.wire-bytes")
    {
        Base10ToSIStr(TotalWireBytes(), tmpStr, sizeof(tmpStr));
        result = std::string(tmpStr);
    }

    return result;
}