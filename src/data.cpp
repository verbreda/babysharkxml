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
#include "loglist.h"
#include "pkt_parser.h"
#include "port_list.h"
#include "streamlist.h"
// #include "pkt_defs.h"
#include "config.h"
#include "pkt_builder.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <utility>

static bool captureCallback(PortPCAP *pPort,
    void *pRef,
    uint8_t *pPacket,
    uint32_t packetLen,
    struct timeval ts);

static void transmitCallback(PortPCAP *pPort,
    void *pRef,
    uint8_t *pPacket,
    uint32_t packetLen);

// static inline bool file_exists(const std::string& name)
// {
//     std::ifstream f(name.c_str());
//     return f.good();
// }

Data::Data() :
    m_isRunning(true),
    m_isPaused(false),
    m_showPortNames(true),
    m_enableMouse(true)
{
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

    m_configFilePath = homeDir ?
        (std::filesystem::path(homeDir) / "babyshark.xml").string() :
        (std::filesystem::current_path() / "babyshark.xml").string();

    LoadConfig();
}

Data::~Data()
{
    Ports.CloseAll();
    m_isRunning = false;
}

Status_t Data::LoadInterfaces()
{
    Status_t status = Ports.QueryInterfaces();
    if (status != STATUS_OK)
    {
        return status;
    }
    Ports.SetRxCallback(captureCallback, this);
    Ports.SetTxCallback(transmitCallback, this);
    return status;
}

void transmitCallback(PortPCAP *pPort,
    void *pRef,
    [[maybe_unused]] uint8_t *pPacket,
    uint32_t packetLen)
{
    Data *pData = (Data *)pRef;
    pPort->TxStats.AddToStats(packetLen);
    pData->TxStats.AddToStats(packetLen);
}

bool captureCallback([[maybe_unused]] PortPCAP *pPort,
    void *pRef,
    uint8_t *pPacket,
    uint32_t packetLen,
    struct timeval ts)
{
    Data *pData = (Data *)pRef;
    if (pData->IsPaused())
    {
        return true;
    }
    return pData->ProcessCapturedPacket(pPort->id, pPacket, packetLen, ts);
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

bool Data::IsMACMe(const MACAddress &mac) const
{
    return Ports.IsMACMe(mac);
}

bool Data::IsIPv4Me(const IPv4Address &ipv4) const
{
    return Ports.IsIPv4Me(ipv4);
}

void Data::StopThreads(void)
{
    Ports.CloseAll();
    m_isRunning = false;
}

void Data::UpdateStats()
{
    if (!m_isPaused)
    {
        Stats.UpdateBandwidth(3000);
        TxStats.UpdateBandwidth(3000);
        Ports.UpdateStats();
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
