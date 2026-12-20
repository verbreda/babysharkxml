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
#include "loglist.h"
#include "mac_address.h"
#include "pkt_parser_cfg.h"
#include "pkt_transmit_cfg.h"
#include "pktstats.h"
#include "port_list.h"
#include "streamlist.h"
#include <string>
#include <set>
#include <atomic>
#include <mutex>
#include <vector>

class Data
{
  private:
    std::atomic<bool> m_isRunning;
    std::atomic<bool> m_isPaused;
    bool m_showPortNames;
    bool m_enableMouse;
    std::string m_configFilePath;
    std::set<std::string> m_loadedTableFiles;
    std::mutex m_parserMutex;

  public:
    Data();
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
    PortList Ports;
    StreamList Streams;
    LogList Log;
    PktStats Stats;
    PktStats TxStats;

    // Configuration objects
    PktParserCfg ParserCfg;
    PktTransmitCfg TransmitCfg;

    ConfigData Config;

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
