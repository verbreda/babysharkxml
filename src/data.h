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

#ifndef DATA_H
#define DATA_H

#include "common.h"
#include "config.h"
#include "ipv4_address.h"
#include "pktlist.h"
#include "mac_address.h"
#include "pkt_parser_cfg.h"
#include "pktstats.h"
#include "streamlist.h"

#include "interface_manager.hpp"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

// BabyShark-specific interface state that does not belong in the generic pcap
// library. pcap handles, capture threads, filters and wire statistics live in
// pcap_iface_mgr::InterfaceManager/InterfaceSession.
struct InterfaceUiState
{
    std::string name;
    uint32_t id = 0;
    std::atomic<uint64_t> parserRejectedPacketCount{0};
    std::atomic<uint64_t> captureDroppedPacketCount{0};

    InterfaceUiState() = default;
    InterfaceUiState(const InterfaceUiState &) = delete;
    InterfaceUiState &operator=(const InterfaceUiState &) = delete;
};

struct CapturedPacketWork
{
    uint32_t srcPort = 0;
    std::vector<uint8_t> packet;
    struct timeval timestamp{};
};

class Data
{
  private:
    std::atomic<bool> m_isRunning;
    std::atomic<bool> m_isPaused;
    bool m_showWireStats = true;
    bool m_showPortNames;
    bool m_enableMouse;
    std::string m_configFilePath;
    // Immutable schema published atomically on reload so capture threads can
    // parse concurrently without a global lock.
    std::atomic<std::shared_ptr<const PktParserCfg>> m_parserCfg;

    // Direct library dependency: all pcap/interface work goes through here.
    pcap_iface_mgr::InterfaceManager m_ifaceManager;

    // Recursive so a page can hold LockInterfaces() across a table draw while
    // the table's helper calls take the same lock.
    mutable std::recursive_mutex m_ifaceMutex;
    std::vector<pcap_iface_mgr::InterfaceInfo> m_ifaceInfos;
    std::vector<std::unique_ptr<InterfaceUiState>> m_ifaceStates;
    uint32_t m_selectedIdx = 0;
    std::string m_lastQueryError;

    // Bounded handoff from capture callbacks to the parsing/aggregation
    // worker. Capture only copies and enqueues; parsing and flow updates run on
    // the worker so backpressure is explicit.
    static constexpr size_t CAPTURE_QUEUE_MAX = 1024;
    mutable std::mutex m_captureQueueMutex;
    std::condition_variable m_captureQueueCv;
    std::deque<CapturedPacketWork> m_captureQueue;
    std::thread m_captureWorkerThread;

    InterfaceUiState *StateAt(size_t idx);
    const InterfaceUiState *StateAt(size_t idx) const;
    void RebuildInterfaceState(
        const std::vector<pcap_iface_mgr::InterfaceInfo> &interfaces);
    void CaptureWorker();
    void StopCaptureWorker();

  public:
    Data();
    explicit Data(const std::string &configFilePath);
    ~Data();

    // Configuration access
    const std::string & GetConfigFilePath() const
    {
        return m_configFilePath;
    }

    void SetConfigFilePath(const std::string &path)
    {
        m_configFilePath = path;
    }

    // Interface management
    Status_t LoadInterfaces();
    std::string LastQueryError() const;

    // Library-facing interface access. Callers use the returned
    // InterfaceSession/InterfaceInfo directly for status and packet actions.
    size_t InterfaceCount() const;
    pcap_iface_mgr::InterfaceInfo InterfaceAt(size_t idx) const;
    std::shared_ptr<pcap_iface_mgr::InterfaceSession> SessionAt(size_t idx);
    std::shared_ptr<const pcap_iface_mgr::InterfaceSession> SessionAt(size_t idx) const;
    int32_t InterfaceIndex(
        const pcap_iface_mgr::InterfaceSession *session) const;

    Status_t OpenInterface(size_t idx);
    Status_t CloseInterface(size_t idx);
    Status_t SetCaptureFilter(size_t idx, const std::string &filter);

    // App-owned parser-rejected and capture-queue drop counts for an interface.
    uint64_t ParserRejectedPkts(size_t idx) const;
    void AddParserRejectedPkt(size_t idx);
    uint64_t CaptureDroppedPkts(size_t idx) const;
    void AddCaptureDroppedPkt(size_t idx);
    size_t CaptureQueueDepth() const;

    void LockInterfaces()
    {
        m_ifaceMutex.lock();
    }

    void UnlockInterfaces()
    {
        m_ifaceMutex.unlock();
    }

    uint32_t SelectedIdx() const
    {
        std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
        return m_selectedIdx;
    }

    void SetSelectedIdx(uint32_t selectedIdx)
    {
        std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
        if (selectedIdx < m_ifaceInfos.size())
        {
            m_selectedIdx = selectedIdx;
        }
    }

    void Home()
    {
        std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
        m_selectedIdx = 0;
    }

    void End()
    {
        std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
        m_selectedIdx = m_ifaceInfos.empty() ?
            0 :
            static_cast<uint32_t>(m_ifaceInfos.size() - 1);
    }

    void LineUp()
    {
        std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
        m_selectedIdx = (m_selectedIdx > 0) ? m_selectedIdx - 1 : 0;
    }

    void LineDown()
    {
        std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
        if (m_ifaceInfos.empty())
        {
            m_selectedIdx = 0;
            return;
        }
        m_selectedIdx = (m_selectedIdx + 1 < m_ifaceInfos.size()) ?
            m_selectedIdx + 1 :
            static_cast<uint32_t>(m_ifaceInfos.size() - 1);
    }

    void PageUp()
    {
        std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
        m_selectedIdx = (m_selectedIdx >= 10) ? m_selectedIdx - 10 : 0;
    }

    void PageDown()
    {
        std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
        if (m_ifaceInfos.empty())
        {
            m_selectedIdx = 0;
            return;
        }
        m_selectedIdx = (m_selectedIdx + 10 < m_ifaceInfos.size()) ?
            m_selectedIdx + 10 :
            static_cast<uint32_t>(m_ifaceInfos.size() - 1);
    }

    void SetWireStats() { m_showWireStats = true; }
    void SetDataStats() { m_showWireStats = false; }
    bool IsWireStats() const { return m_showWireStats; }

    uint32_t CapturingCount() const;

    // Port names display
    void SetPortNames(bool enabled)
    {
        m_showPortNames = enabled;
    }

    bool IsPortNamesEnabled() const
    {
        return m_showPortNames;
    }

    // Application state
    bool IsRunning() const
    {
        return m_isRunning;
    }

    bool IsPaused() const
    {
        return m_isPaused;
    }

    void Pause()
    {
        m_isPaused = true;
    }

    void Resume()
    {
        m_isPaused = false;
    }

    // Mouse interaction
    bool IsMouseEnabled() const
    {
        return m_enableMouse;
    }

    void SetMouseEnabled()
    {
        m_enableMouse = true;
    }

    void SetMouseDisabled()
    {
        m_enableMouse = false;
    }

    // Network address checking
    bool IsMACMe(const MACAddress &mac) const;
    bool IsIPv4Me(const IPv4Address &ipv4) const;

    // Thread management
    void StopThreads();

    // Configuration containers (should be private or protected)
    std::vector<std::string> ConfigDirs;
    std::vector<std::string> ConfigFiles;

    // Network objects
    StreamList Streams;
    PktList Lst;
    PktStats Stats;

    bool EnqueueCapturedPacket(uint32_t srcPort,
        const uint8_t *packet,
        uint32_t packetLen,
        struct timeval timestamp);

    // Configuration objects
    ConfigData Config;

    std::shared_ptr<const PktParserCfg> GetParserCfg() const
    {
        return m_parserCfg.load();
    }

    // Configuration management
    Status_t LoadConfig();
    Status_t SaveConfig();

    void UpdateStats();
    bool ProcessCapturedPacket(uint32_t srcPort,
        const uint8_t *packet,
        uint32_t packetLen,
        struct timeval timestamp);
};

#endif
