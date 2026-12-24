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

#ifndef PKT_STATS_H
#define PKT_STATS_H

#include "common.h"
#include <cstddef>
#include <mutex>

#include "packet_stats.hpp"

// Retained for callers that compute expected wire lengths directly.
#define STATS_FINE_BIN_MS 1u
#define STATS_FINE_BIN_CNT 1024u
#define STATS_COARSE_BIN_MS 10u
#define STATS_COARSE_BIN_CNT 1024u
#define STATS_FINE_WINDOW_MS \
    ((uint64_t)STATS_FINE_BIN_MS * STATS_FINE_BIN_CNT)
#define STATS_WIRE_OVERHEAD_B (8u + 4u + 12u)

inline uint32_t StatsWireLenFromFrameB(uint32_t frameLenB)
{
    return pcap_iface_mgr::PacketStats::WireBytesFromFrame(frameLenB);
}

// BabyShark-compatible view over the shared library's PacketStats.
//
// The library owns the wire-byte rings and rate calculation. This wrapper
// keeps the application-specific "unsupported packet" counter and the legacy
// method names used by the pages and stream list. A single PktStats instance
// represents one direction; RX and TX are tracked by separate instances.
class PktStats
{
    mutable std::mutex m_mutex;
    pcap_iface_mgr::PacketStats m_stats;
    uint64_t m_oversizePkts = 0;
    uint64_t m_unsupportedPkts = 0;
    uint64_t m_lastUpdateMS = 0;

  public:
    PktStats();
    PktStats(const PktStats &other);

    void AddToStats(uint32_t pktLenB);
    void AddOversizePkt();
    void AddUnsupportedPkt();
    void ClearStats();
    void UpdateBandwidth(uint32_t windowMS);

    // Copies the oversize count maintained by the shared library into this
    // application-facing view.
    void SetOversizePkts(uint64_t count);

    uint64_t GetLastUpdateTimeMS(void) const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_lastUpdateMS;
    }

    uint64_t TotalDataBytes() const
    {
        return m_stats.total_rx_bytes();
    }

    void GetWireMbps(double *pArrMbps, uint32_t cnt, uint64_t windowMS) const;

    uint64_t TotalWireBytes() const
    {
        return m_stats.total_rx_wire_bytes();
    }

    uint64_t TotalPkts() const
    {
        return m_stats.total_rx_packets();
    }

    uint64_t OversizePkts() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_oversizePkts;
    }

    uint64_t UnsupportedPkts() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_unsupportedPkts;
    }

    uint64_t AgeMS() const
    {
        return m_stats.age_ms();
    }

    uint64_t PeakDataBandwidth(void) const
    {
        // The shared PacketStats tracks wire rates; expose wire as "data"
        // for callers that still ask for data bandwidth.
        return m_stats.peak_rx_bits_per_second();
    }

    uint64_t DataBandwidth(void) const
    {
        return m_stats.rx_bits_per_second();
    }

    uint64_t PeakWireBandwidth(void) const
    {
        return m_stats.peak_rx_bits_per_second();
    }

    uint64_t WireBandwidth(void) const
    {
        return m_stats.rx_bits_per_second();
    }

    static bool IsStatsField(const std::string &name);
    std::string GetStatsByName(const std::string &);
};

void Base10ToSIStr(uint64_t cnt, char *siStr, size_t size);

#endif
