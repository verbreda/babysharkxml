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

#include "data.h"

#include "common.h"
#include "config.h"
#include "logstore.h"
#include "pktlist.h"
#include "pkt_parser.h"
#include "streamlist.h"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <utility>

namespace {

Status_t FromLibStatus(pcap_iface_mgr::Status status)
{
    return (status == pcap_iface_mgr::Status::Ok) ? STATUS_OK : STATUS_ERROR;
}

} // namespace

static void captureCallback(pcap_iface_mgr::InterfaceSession &session,
    const pcap_iface_mgr::CapturedPacket &packet,
    void *user);

// static inline bool file_exists(const std::string& name)
// {
//     std::ifstream f(name.c_str());
//     return f.good();
// }

Data::Data() : Data(std::string())
{
}

Data::Data(const std::string &configFilePath) :
    m_isRunning(true),
    m_isPaused(false),
    m_showPortNames(true),
    m_enableMouse(true),
    m_parserCfg(std::make_shared<PktParserCfg>())
{
    // Keep the legacy three-second bandwidth window used by the global stats
    // while the library still performs automatic updates.
    m_ifaceManager.start_stats_updates(1000, 3000);

    LoadInterfaces();

    const char *homeDir = std::getenv("HOME");

    std::error_code fsError;
    const std::string sysDir = "/usr/share/babysharkxml/configs";
    if (std::filesystem::is_directory(sysDir, fsError) && !fsError)
    {
        ConfigDirs.push_back(sysDir);
    }

    fsError.clear();
    const std::string usrDir =
        std::filesystem::current_path().string() + "/configs";
    if (std::filesystem::is_directory(usrDir, fsError) && !fsError)
    {
        ConfigDirs.push_back(usrDir);
    }

    if (!configFilePath.empty())
    {
        m_configFilePath = configFilePath;
    }
    else
    {
        m_configFilePath = homeDir ?
            (std::filesystem::path(homeDir) / "babyshark.xml").string() :
            (std::filesystem::current_path() / "babyshark.xml").string();
    }

    LoadConfig();

    m_captureWorkerThread = std::thread(&Data::CaptureWorker, this);
}

Data::~Data()
{
    StopThreads();
}

Status_t Data::LoadInterfaces()
{
    // One discovery result drives both the UI list (preserving libpcap's
    // enumeration order) and the manager's sessions so they cannot diverge.
    std::string discoveryError;
    const std::vector<pcap_iface_mgr::InterfaceInfo> interfaces =
        pcap_iface_mgr::discover_interfaces(&discoveryError);
    if (!discoveryError.empty())
    {
        std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
        m_lastQueryError = discoveryError;
        LogError("data") << "Unable to query interfaces: "
                         << m_lastQueryError;
        return STATUS_ERROR;
    }

    const Status_t status = FromLibStatus(m_ifaceManager.refresh(interfaces));
    if (status != STATUS_OK)
    {
        std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
        m_lastQueryError = m_ifaceManager.last_error();
        if (m_lastQueryError.empty())
        {
            m_lastQueryError = "interface discovery failed";
        }
        LogError("data") << "Unable to query interfaces: "
                         << m_lastQueryError;
        return status;
    }

    // Reload has always stopped active capture/transmit while preserving the
    // per-interface app state for interfaces that still exist.
    m_ifaceManager.close_all();
    RebuildInterfaceState(interfaces);
    return STATUS_OK;
}

std::string Data::LastQueryError() const
{
    std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
    return m_lastQueryError;
}

void Data::RebuildInterfaceState(
    const std::vector<pcap_iface_mgr::InterfaceInfo> &interfaces)
{
    std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);

    std::map<std::string, std::unique_ptr<InterfaceUiState>> previous;
    for (auto &state: m_ifaceStates)
    {
        if (state != nullptr)
        {
            previous.emplace(state->name, std::move(state));
        }
    }

    m_ifaceInfos = interfaces;
    m_ifaceStates.clear();
    m_ifaceStates.reserve(m_ifaceInfos.size());

    for (size_t idx = 0; idx < m_ifaceInfos.size(); idx++)
    {
        const std::string &name = m_ifaceInfos[idx].name;
        std::unique_ptr<InterfaceUiState> state;

        auto it = previous.find(name);
        if (it != previous.end())
        {
            state = std::move(it->second);
            previous.erase(it);
        }
        else
        {
            state = std::make_unique<InterfaceUiState>();
        }

        state->name = name;
        state->id = static_cast<uint32_t>(idx);
        m_ifaceStates.push_back(std::move(state));
    }

    if (m_selectedIdx >= m_ifaceInfos.size())
    {
        m_selectedIdx = m_ifaceInfos.empty() ?
            0 :
            static_cast<uint32_t>(m_ifaceInfos.size() - 1);
    }
    m_lastQueryError.clear();
}

static void captureCallback(pcap_iface_mgr::InterfaceSession &session,
    const pcap_iface_mgr::CapturedPacket &packet,
    void *user)
{
    Data *pData = static_cast<Data *>(user);
    if ((pData == nullptr) || pData->IsPaused() ||
        (packet.data == nullptr) || (packet.length == 0))
    {
        return;
    }

    const int32_t portId = pData->InterfaceIndex(&session);
    if (portId < 0)
    {
        return;
    }

    // Count captured packets at ingress so UI counters reflect capture even
    // when the parse/aggregation queue applies backpressure.
    pData->Stats.AddToStats(packet.length);

    if (!pData->EnqueueCapturedPacket(static_cast<uint32_t>(portId),
            packet.data,
            packet.length,
            packet.timestamp))
    {
        pData->AddCaptureDroppedPkt(static_cast<size_t>(portId));
    }
}

bool Data::EnqueueCapturedPacket(uint32_t srcPort,
    const uint8_t *packet,
    uint32_t packetLen,
    struct timeval timestamp)
{
    if ((packet == nullptr) || (packetLen == 0) || !m_isRunning.load() || IsPaused())
    {
        return false;
    }

    CapturedPacketWork work;
    work.srcPort = srcPort;
    work.timestamp = timestamp;
    work.packet.assign(packet, packet + packetLen);

    {
        std::lock_guard<std::mutex> lock(m_captureQueueMutex);
        if (m_captureQueue.size() >= CAPTURE_QUEUE_MAX)
        {
            return false;
        }
        m_captureQueue.push_back(std::move(work));
    }
    m_captureQueueCv.notify_one();
    return true;
}

void Data::CaptureWorker()
{
    for (;;)
    {
        CapturedPacketWork work;
        {
            std::unique_lock<std::mutex> lock(m_captureQueueMutex);
            m_captureQueueCv.wait(lock,
                [this]()
                {
                    return !m_isRunning.load() || !m_captureQueue.empty();
                });
            if (m_captureQueue.empty())
            {
                return;
            }
            work = std::move(m_captureQueue.front());
            m_captureQueue.pop_front();
        }

        if (IsPaused())
        {
            continue;
        }

        if (!ProcessCapturedPacket(work.srcPort,
                work.packet.data(),
                static_cast<uint32_t>(work.packet.size()),
                work.timestamp))
        {
            AddParserRejectedPkt(work.srcPort);
        }
    }
}

void Data::StopCaptureWorker()
{
    m_isRunning.store(false);
    m_captureQueueCv.notify_all();
    if (m_captureWorkerThread.joinable())
    {
        m_captureWorkerThread.join();
    }
}

bool Data::ProcessCapturedPacket(uint32_t srcPort,
    const uint8_t *packet,
    uint32_t packetLen,
    struct timeval timestamp)
{
    if ((packet == nullptr) || (packetLen == 0))
    {
        return false;
    }

    std::shared_ptr<const PktParserCfg> parserCfg = m_parserCfg.load();
    std::unique_ptr<PktData> pktData =
        PktParser::ParsePkt(parserCfg.get(), srcPort, packet, packetLen);
    if (pktData)
    {
        Lst.AddEntry(*pktData, timestamp);
        Streams.AddOrUpdate(std::move(pktData));
        return true;
    }
    return false;
}

InterfaceUiState *Data::StateAt(size_t idx)
{
    std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
    return (idx < m_ifaceStates.size()) ? m_ifaceStates[idx].get() : nullptr;
}

const InterfaceUiState *Data::StateAt(size_t idx) const
{
    std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
    return (idx < m_ifaceStates.size()) ? m_ifaceStates[idx].get() : nullptr;
}

size_t Data::InterfaceCount() const
{
    std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
    return m_ifaceInfos.size();
}

pcap_iface_mgr::InterfaceInfo Data::InterfaceAt(size_t idx) const
{
    std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
    if (idx >= m_ifaceInfos.size())
    {
        return pcap_iface_mgr::InterfaceInfo();
    }
    return m_ifaceInfos[idx];
}

std::shared_ptr<pcap_iface_mgr::InterfaceSession> Data::SessionAt(size_t idx)
{
    std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
    if (idx >= m_ifaceInfos.size())
    {
        return nullptr;
    }
    return m_ifaceManager.find(m_ifaceInfos[idx].name);
}

std::shared_ptr<const pcap_iface_mgr::InterfaceSession> Data::SessionAt(size_t idx) const
{
    std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
    if (idx >= m_ifaceInfos.size())
    {
        return nullptr;
    }
    return m_ifaceManager.find(m_ifaceInfos[idx].name);
}

int32_t Data::InterfaceIndex(
    const pcap_iface_mgr::InterfaceSession *session) const
{
    if (session == nullptr)
    {
        return -1;
    }

    std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
    for (size_t idx = 0; idx < m_ifaceInfos.size(); idx++)
    {
        if (m_ifaceInfos[idx].name == session->name())
        {
            return static_cast<int32_t>(idx);
        }
    }
    return -1;
}

Status_t Data::OpenInterface(size_t idx)
{
    const pcap_iface_mgr::InterfaceInfo info = InterfaceAt(idx);
    const auto session = SessionAt(idx);
    if ((session == nullptr) || info.name.empty())
    {
        return STATUS_ERROR;
    }
    if (session->is_open())
    {
        LogError("data") << "Port " << info.name << " is already open";
        return STATUS_ERROR;
    }

    Status_t status = FromLibStatus(m_ifaceManager.open(info.name));
    if (status != STATUS_OK)
    {
        LogError("data") << "Failed to open port " << info.name << ": "
                         << m_ifaceManager.last_error();
        return status;
    }

    status = FromLibStatus(
        m_ifaceManager.start_capture(info.name, captureCallback, this));
    if (status != STATUS_OK)
    {
        LogError("data") << "Failed to start capture thread on " << info.name
                         << ": " << m_ifaceManager.last_error();
        m_ifaceManager.close(info.name);
    }
    return status;
}

Status_t Data::CloseInterface(size_t idx)
{
    const pcap_iface_mgr::InterfaceInfo info = InterfaceAt(idx);
    if (info.name.empty())
    {
        return STATUS_ERROR;
    }
    return FromLibStatus(m_ifaceManager.close(info.name));
}

Status_t Data::SetCaptureFilter(size_t idx, const std::string &filter)
{
    const pcap_iface_mgr::InterfaceInfo info = InterfaceAt(idx);
    if (info.name.empty())
    {
        return STATUS_ERROR;
    }

    const Status_t status = FromLibStatus(
        m_ifaceManager.set_filter(info.name, filter));
    if (status != STATUS_OK)
    {
        LogError("data") << "Couldn't set capture filter on " << info.name
                         << ": " << m_ifaceManager.last_error();
    }
    return status;
}

uint64_t Data::ParserRejectedPkts(size_t idx) const
{
    const InterfaceUiState *state = StateAt(idx);
    return (state != nullptr) ? state->parserRejectedPacketCount.load() : 0;
}

void Data::AddParserRejectedPkt(size_t idx)
{
    InterfaceUiState *state = StateAt(idx);
    if (state != nullptr)
    {
        state->parserRejectedPacketCount.fetch_add(1);
    }
}

uint64_t Data::CaptureDroppedPkts(size_t idx) const
{
    const InterfaceUiState *state = StateAt(idx);
    return (state != nullptr) ? state->captureDroppedPacketCount.load() : 0;
}

void Data::AddCaptureDroppedPkt(size_t idx)
{
    InterfaceUiState *state = StateAt(idx);
    if (state != nullptr)
    {
        state->captureDroppedPacketCount.fetch_add(1);
    }
}

size_t Data::CaptureQueueDepth() const
{
    std::lock_guard<std::mutex> lock(m_captureQueueMutex);
    return m_captureQueue.size();
}

uint32_t Data::CapturingCount() const
{
    std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
    uint32_t count = 0;
    for (const auto &info: m_ifaceInfos)
    {
        const auto session = m_ifaceManager.find(info.name);
        if ((session != nullptr) && session->capture_active())
        {
            count++;
        }
    }
    return count;
}

bool Data::IsMACMe(const MACAddress &mac) const
{
    std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
    for (const auto &info: m_ifaceInfos)
    {
        if (MACAddress(info.mac.bytes) == mac)
        {
            return true;
        }
    }
    return false;
}

bool Data::IsIPv4Me(const IPv4Address &ipv4) const
{
    std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
    for (const auto &info: m_ifaceInfos)
    {
        const IPv4Address ifAddr(info.ipv4.bytes[0],
            info.ipv4.bytes[1],
            info.ipv4.bytes[2],
            info.ipv4.bytes[3]);
        if (ifAddr == ipv4)
        {
            return true;
        }
    }
    return false;
}

void Data::StopThreads(void)
{
    m_ifaceManager.close_all();
    StopCaptureWorker();
}

void Data::UpdateStats()
{
    if (!m_isPaused)
    {
        // Interface session stats are maintained by the manager's background
        // stats thread (1000 ms period, 3000 ms window), so only update the
        // app-owned global and per-stream bandwidth here.
        Stats.UpdateBandwidth(3000);
        Streams.UpdateStats();
    }
}

namespace fs = std::filesystem;

Status_t Data::LoadConfig(void)
{
    std::vector<std::string> configFiles;
    for (const std::string &dir: ConfigDirs)
    {
        LogInfo("data") << "Searching directory " << dir << "...";
        try
        {
            if (!fs::exists(dir) || !fs::is_directory(dir))
            {
                continue;
            }
            for (const auto &entry: fs::directory_iterator(dir))
            {
                if (entry.is_regular_file() && entry.path().extension() == ".xml")
                {
                    fs::path filePath = entry.path();
                    LogDebug("data") << "Found file " << filePath.string();
                    configFiles.push_back(filePath.string());
                }
            }
        }
        catch (const fs::filesystem_error &error)
        {
            LogError("data") << "ERROR: cannot read config directory " << dir
                             << ": " << error.what();
            return STATUS_ERROR;
        }
    }
    std::sort(configFiles.begin(), configFiles.end());

    // Build complete parser and UI/theme replacements first. On any failure,
    // leave every live configuration untouched rather than accumulating
    // partial reloads.
    auto parserCandidate = std::make_shared<PktParserCfg>();
    for (const std::string &filePath: configFiles)
    {
        if (parserCandidate->LoadFile(filePath) != 0)
        {
            return STATUS_ERROR;
        }
    }
    if (parserCandidate->ProcessConfig() != 0)
    {
        return STATUS_ERROR;
    }

    ConfigData configCandidate;
    configCandidate.CopyAppearanceFrom(Config);
    for (const std::string &filePath: configFiles)
    {
        if (configCandidate.LoadTablesFromXmlFile(filePath) != STATUS_OK)
        {
            return STATUS_ERROR;
        }
    }
    // The user appearance file is optional; its absence must not prevent
    // parser and view definitions from loading, and runtime theme selections
    // should survive a reload when no file overrides them.
    std::error_code appearanceError;
    if (fs::exists(m_configFilePath, appearanceError) && !appearanceError &&
        configCandidate.LoadFromXmlFile(m_configFilePath) != STATUS_OK)
    {
        return STATUS_ERROR;
    }
    if (configCandidate.ValidateViewFields(parserCandidate.get()) != STATUS_OK)
    {
        return STATUS_ERROR;
    }

    // No failures past this point: publish both configurations atomically.
    // Parsed packet values own immutable field schema snapshots, so active
    // streams and packet-list entries remain valid across the swap.
    ConfigFiles = configFiles;
    m_parserCfg.store(std::static_pointer_cast<const PktParserCfg>(
        parserCandidate));
    Config.Swap(configCandidate);

    return STATUS_OK;
}

Status_t Data::SaveConfig(void)
{
    return Config.SaveToXmlFile(m_configFilePath);
}
