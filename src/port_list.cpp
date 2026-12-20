/*
The MIT License (MIT)

Copyright (c) 2019 David Verbree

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

#include "port_list.h"
#include "port.h"
#include <cstring>
#include <net/if.h>
#include <pcap.h>
#include <stdio.h>
#include <stdlib.h>
#include <memory>

PortList::PortList()
{
    m_selectedIdx = 0;
}

void PortList::CloseAll()
{
    std::lock_guard<std::mutex> lifecycleLock(m_reloadMutex);
    std::vector<PortPCAP *> ports;
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        ports.assign(begin(), end());
    }
    for (PortPCAP *port: ports)
    {
        port->PortClose();
    }
}

void PortList::UpdateStats()
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    for (PortPCAP *port: *this)
    {
        port->RxStats.UpdateBandwidth(3000);
        port->TxStats.UpdateBandwidth(3000);
    }
}

Status_t PortList::QueryInterfaces()
{
    std::lock_guard<std::mutex> lifecycleLock(m_reloadMutex);
    char pcap_errbuf[PCAP_ERRBUF_SIZE];
    pcap_errbuf[0] = '\0';

    pcap_if_t *alldevsp = nullptr;

    if (pcap_findalldevs(&alldevsp, pcap_errbuf) < 0)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        m_lastQueryError = pcap_errbuf;
        if (m_lastQueryError.empty())
        {
            m_lastQueryError = "pcap_findalldevs failed";
        }
        fprintf(stderr, "Unable to query interfaces: %s\n",
            m_lastQueryError.c_str());
        return STATUS_ERROR;
    }

    // Construct the replacement independently. If discovery or allocation
    // fails, the current list remains usable.
    std::vector<std::unique_ptr<PortPCAP>> staged;
    uint32_t id = 0;
    try
    {
        for (pcap_if_t *pDev = alldevsp; pDev != nullptr; pDev = pDev->next)
        {
            struct pcap_addr *pcapaddr = pDev->addresses;
            MACAddress mac;
            IPv4Address ip;

            if (STATUS_OK != GetMacAddress(pDev->name, mac))
            {
                // Some pcap devices do not have a hardware address.
            }

            while (pcapaddr != nullptr)
            {
                if (pcapaddr->addr != nullptr &&
                    pcapaddr->addr->sa_family == AF_INET)
                {
                    auto *ipsaddr =
                        reinterpret_cast<sockaddr_in *>(pcapaddr->addr);
                    ip.FromUint32(htonl(ipsaddr->sin_addr.s_addr));
                    break;
                }
                pcapaddr = pcapaddr->next;
            }

            staged.push_back(std::make_unique<PortPCAP>(
                id++, pDev->name, mac, ip));
        }
    }
    catch (...)
    {
        pcap_freealldevs(alldevsp);
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        m_lastQueryError = "Unable to allocate the replacement interface list";
        return STATUS_ERROR;
    }

    pcap_freealldevs(alldevsp);

    std::vector<PortPCAP *> replacement;
    try
    {
        replacement.reserve(staged.size());
        for (const auto &port: staged)
        {
            replacement.push_back(port.get());
        }
    }
    catch (...)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        m_lastQueryError = "Unable to allocate the replacement interface list";
        return STATUS_ERROR;
    }

    for (auto &port: staged)
    {
        port.release();
    }

    std::vector<PortPCAP *> previous;
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        previous.swap(*this);
        this->swap(replacement);
        m_selectedIdx = 0;
        m_lastQueryError.clear();
    }

    // Do not hold the list mutex while joining capture threads: a callback
    // may be waiting for IsMACMe()/IsIPv4Me() to acquire that same mutex.
    for (PortPCAP *port: previous)
    {
        port->PortClose();
        delete port;
    }
    return STATUS_OK;
}

std::string PortList::LastQueryError() const
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    return m_lastQueryError;
}

PortList::~PortList()
{
    for (auto it = begin(); it != end(); it++)
    {
        (*it)->PortClose();
        delete *it;
    }
    clear();
}

void PortList::SetRxCallback(fPCAPRecvCallback rxCallback, void *pRef)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    for (auto it = begin(); it != end(); it++)
    {
        (*it)->SetRxCallback(rxCallback, pRef);
    }
}

void PortList::SetTxCallback(fPCAPTransmitCallback txCallback, void *pRef)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    for (auto it = begin(); it != end(); it++)
    {
        (*it)->SetTxCallback(txCallback, pRef);
    }
}

uint32_t PortList::SelectedIdx()
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    return m_selectedIdx;
}

void PortList::SetSelectedIdx(uint32_t selectedIdx)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    if (selectedIdx < size())
    {
        m_selectedIdx = selectedIdx;
    }
}

void PortList::LockPortList()
{
    m_mutex.lock();
}

void PortList::UnlockPortList()
{
    m_mutex.unlock();
}

void PortList::Home()
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_selectedIdx = 0;
}

void PortList::End()
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_selectedIdx = empty() ? 0 : static_cast<uint32_t>(size() - 1);
}

void PortList::LineUp()
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_selectedIdx = (m_selectedIdx > 0) ? m_selectedIdx - 1 : 0;
}

void PortList::LineDown()
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_selectedIdx = (!empty() && m_selectedIdx + 1 < size()) ?
        m_selectedIdx + 1 : (empty() ? 0 : static_cast<uint32_t>(size() - 1));
}

bool PortList::IsMACMe(const MACAddress &mac) const
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    for (auto it = begin(); it != end(); it++)
    {
        if ((*it)->macAddress == mac)
        {
            return true;
        }
    }
    return false;
}

bool PortList::IsIPv4Me(const IPv4Address &ip) const
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    for (auto it = begin(); it != end(); it++)
    {
        if ((*it)->ipAddress == ip)
        {
            return true;
        }
    }
    return false;
}

uint32_t PortList::CapturingCount()
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    uint32_t cnt = 0;
    for (auto it = begin(); it != end(); it++)
    {
        if ((*it)->isActive)
        {
            cnt++;
        }
    }
    return cnt;
}

uint32_t PortList::TransmittingCount()
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    uint32_t cnt = 0;
    for (auto it = begin(); it != end(); it++)
    {
        if ((*it)->isTxActive)
        {
            cnt++;
        }
    }
    return cnt;
}
