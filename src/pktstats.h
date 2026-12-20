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

#ifndef PKT_STATS_H
#define PKT_STATS_H

#include "common.h"
#include <mutex>

#define BIN_CNT 10000 // one sum per ms for 10 s

class PktStats
{
    std::mutex m_mutex;

    uint64_t m_sumsDataB[BIN_CNT];
    uint64_t m_sumsWireB[BIN_CNT];
    uint32_t m_lastBinIdx;
    uint64_t m_lastUpdateTimeMS;
    uint64_t m_lastRxTimeUS;
    uint64_t m_ageUS;
    uint64_t m_totalDataBytes;
    uint64_t m_totalWireBytes;
    uint64_t m_totalPkts;
    uint64_t m_bpsDataLast;
    uint64_t m_bpsDataPeak;
    uint64_t m_bpsWireLast;
    uint64_t m_bpsWirePeak;

    void updateTime(uint64_t currentTimeUS);

  public:
    PktStats();

    void AddToStats(uint32_t pktLenB);
    void ClearStats();
    void UpdateBandwidth(uint32_t windowMS);

    uint64_t GetLastUpdateTimeMS(void)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_lastUpdateTimeMS;
    }

    uint64_t TotalDataBytes()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_totalDataBytes;
    }

    void GetWireMbps(double *pArrMbps, uint32_t cnt, uint64_t windowMS);

    uint64_t TotalWireBytes()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_totalWireBytes;
    }

    uint64_t TotalPkts()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_totalPkts;
    }

    uint64_t AgeMS()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_ageUS / 1000;
    }

    uint64_t PeakDataBandwidth(void)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_bpsDataPeak;
    }

    uint64_t DataBandwidth(void)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_bpsDataLast;
    }

    uint64_t PeakWireBandwidth(void)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_bpsWirePeak;
    }

    uint64_t WireBandwidth(void)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_bpsWireLast;
    }

    std::string GetStatsByName(const std::string &);
};

void Base10ToSIStr(uint64_t cnt, char *siStr);

#endif
