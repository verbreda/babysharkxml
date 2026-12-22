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
#include "loglist.h"
#include "pkt_builder.h"
#include "pkt_parser.h"
#include "streamlist.h"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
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
    m_enableMouse(true)
{
    // Keep the legacy three-second bandwidth window used by the global stats
    // while the library still performs automatic updates.
    m_ifaceManager.start_stats_updates(1000, 3000);

    LoadInterfaces();

    const char *homeDir = std::getenv("HOME");

    std::string sysDir = "/usr/local/share/babyshark";
    std::error_code fsError;
    std::filesystem::create_directories(sysDir, fsError);
    if (!fsError && std::filesystem::is_directory(sysDir))
    {
        ConfigDirs.push_back(sysDir);
    }

    std::string usrDir =
        std::filesystem::current_path().string() + "/babyshark_cfgs";
    fsError.clear();
    std::filesystem::create_directories(usrDir, fsError);
    if (!fsError && std::filesystem::is_directory(usrDir))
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
}

Data::~Data()
{
    m_ifaceManager.close_all();
    m_isRunning = false;
}

Status_t Data::LoadInterfaces()
{
    // Query first so a failure leaves the previous interface list intact.
    // discover_interfaces() preserves libpcap's enumeration order for the UI,
    // while refresh() creates/updates the manager's sessions by name.
    std::string discoveryError;
    const std::vector<pcap_iface_mgr::InterfaceInfo> interfaces =
        pcap_iface_mgr::discover_interfaces(&discoveryError);
    if (!discoveryError.empty())
    {
        std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
        m_lastQueryError = discoveryError;
        fprintf(stderr, "Unable to query interfaces: %s\n",
            m_lastQueryError.c_str());
        return STATUS_ERROR;
    }

    const Status_t status = FromLibStatus(m_ifaceManager.refresh());
    if (status != STATUS_OK)
    {
        std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
        m_lastQueryError = m_ifaceManager.last_error();
        if (m_lastQueryError.empty())
        {
            m_lastQueryError = "interface discovery failed";
        }
        fprintf(stderr, "Unable to query interfaces: %s\n",
            m_lastQueryError.c_str());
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

    if (!pData->ProcessCapturedPacket(static_cast<uint32_t>(portId),
            packet.data,
            packet.length,
            packet.timestamp))
    {
        pData->AddParserRejectedPkt(static_cast<size_t>(portId));
    }
}

bool Data::ProcessCapturedPacket(uint32_t srcPort,
    const uint8_t *packet,
    uint32_t packetLen,
    struct timeval timestamp)
{
    std::lock_guard<std::mutex> parserLock(m_parserMutex);
    if (packetLen == 0)
    {
        return false;
    }
    Stats.AddToStats(packetLen);
    if (IsPaused())
    {
        return false;
    }

    std::unique_ptr<PktData> pktData =
        PktParser::ParsePkt(&ParserCfg, srcPort, packet, packetLen);
    if (pktData)
    {
        Log.AddEntry(*pktData, timestamp);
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

pcap_iface_mgr::InterfaceSession *Data::SessionAt(size_t idx)
{
    std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
    if (idx >= m_ifaceInfos.size())
    {
        return nullptr;
    }
    return m_ifaceManager.find(m_ifaceInfos[idx].name);
}

const pcap_iface_mgr::InterfaceSession *Data::SessionAt(size_t idx) const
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
    pcap_iface_mgr::InterfaceSession *session = SessionAt(idx);
    if ((session == nullptr) || info.name.empty())
    {
        return STATUS_ERROR;
    }
    if (session->is_open())
    {
        fprintf(stderr, "Port %s is already open\n", info.name.c_str());
        return STATUS_ERROR;
    }

    Status_t status = FromLibStatus(m_ifaceManager.open(info.name));
    if (status != STATUS_OK)
    {
        fprintf(stderr, "Failed to open port %s: %s\n",
            info.name.c_str(), m_ifaceManager.last_error().c_str());
        return status;
    }

    status = FromLibStatus(
        m_ifaceManager.start_capture(info.name, captureCallback, this));
    if (status != STATUS_OK)
    {
        fprintf(stderr, "Failed to start capture thread on %s: %s\n",
            info.name.c_str(), m_ifaceManager.last_error().c_str());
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
        fprintf(stderr, "Couldn't set capture filter on %s: %s\n",
            info.name.c_str(), m_ifaceManager.last_error().c_str());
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

uint32_t Data::CapturingCount() const
{
    std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
    uint32_t count = 0;
    for (const auto &info: m_ifaceInfos)
    {
        const pcap_iface_mgr::InterfaceSession *session =
            m_ifaceManager.find(info.name);
        if ((session != nullptr) && session->capture_active())
        {
            count++;
        }
    }
    return count;
}

uint32_t Data::TransmittingCount() const
{
    std::lock_guard<std::recursive_mutex> lock(m_ifaceMutex);
    uint32_t count = 0;
    for (const auto &info: m_ifaceInfos)
    {
        const pcap_iface_mgr::InterfaceSession *session =
            m_ifaceManager.find(info.name);
        if ((session != nullptr) && session->transmit_active())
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
    m_isRunning = false;
}

void Data::UpdateStats()
{
    if (!m_isPaused)
    {
        Stats.UpdateBandwidth(3000);
        TxStats.UpdateBandwidth(3000);
        m_ifaceManager.update_stats(3000);
        Streams.UpdateStats();
    }
}

namespace fs = std::filesystem;

Status_t Data::LoadConfig(void)
{
    std::vector<std::string> configFiles;
    for (const std::string &dir: ConfigDirs)
    {
        std::cout << "Searching directory " + dir + "..." << std::endl;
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
                    std::cout << "\tFound file " + filePath.string()
                              << std::endl;
                    configFiles.push_back(filePath.string());
                }
            }
        }
        catch (const fs::filesystem_error &error)
        {
            std::cerr << "ERROR: cannot read config directory " << dir
                      << ": " << error.what() << std::endl;
            return STATUS_ERROR;
        }
    }
    std::sort(configFiles.begin(), configFiles.end());

    // Build a complete replacement first. On failure, leave the live parser and
    // transmit definitions untouched rather than accumulating partial reloads.
    PktParserCfg parserCandidate;
    for (const std::string &filePath: configFiles)
    {
        if (parserCandidate.LoadFile(filePath) != 0)
        {
            return STATUS_ERROR;
        }
    }
    if (parserCandidate.ProcessConfig() != 0)
    {
        return STATUS_ERROR;
    }

    PktTransmitCfg transmitCandidate;
    for (const std::string &filePath: configFiles)
    {
        if (transmitCandidate.LoadFile(&parserCandidate, filePath) != 0)
        {
            return STATUS_ERROR;
        }
    }

    for (const std::string &filePath: configFiles)
    {
        if (m_loadedTableFiles.count(filePath) == 0)
        {
            if (Config.LoadTablesFromXmlFile(filePath) != STATUS_OK)
            {
                return STATUS_ERROR;
            }
            m_loadedTableFiles.insert(filePath);
        }
    }

    if (PktTransmitData *pPktData = transmitCandidate["tx_mpls"])
    {
        PktBuilder pktBuilder;
        try
        {
            pktBuilder.BuildPacket(&parserCandidate, pPktData);
        }
        catch (const std::exception &error)
        {
            std::cerr << "ERROR: invalid transmit packet configuration: "
                      << error.what() << std::endl;
            return STATUS_ERROR;
        }
        std::cout << *pPktData;
        std::cout << pktBuilder;
        parserCandidate.Start();
    }

    // Parsed values in streams/logs refer to parser schema nodes. Drop them
    // before replacing those nodes; packet bytes retained by log copies are
    // shared-owned and are released safely here.
    {
        std::lock_guard<std::mutex> parserLock(m_parserMutex);
        Streams.Clear();
        Log.Clear();
        ParserCfg.Swap(parserCandidate);
        TransmitCfg.Swap(transmitCandidate);
    }
    ConfigFiles = configFiles;

    return Config.LoadFromXmlFile(m_configFilePath);
}

Status_t Data::SaveConfig(void)
{
    return Config.SaveToXmlFile(m_configFilePath);
}
