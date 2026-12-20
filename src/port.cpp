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

#include "port.h"
#include <arpa/inet.h>
#include <fcntl.h>
#include <linux/if.h>
#include <linux/if_ether.h>
#include <linux/if_packet.h>
#include <net/if.h>
#include <netinet/ether.h>
#include <netinet/ip.h>
#include <pcap.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>
#include <poll.h>
#include <string>
// #include "eth_parser.h"
#include <thread>

PortPCAP::PortPCAP(uint32_t _id,
    const char *_name,
    MACAddress _mac,
    IPv4Address _ip) :
    id(_id),
    macAddress(_mac),
    ipAddress(_ip)
{
    m_rxCallback = NULL;
    m_txCallback = NULL;
    m_pRef = NULL;
    snprintf(ifName, sizeof(ifName), "%s", _name != nullptr ? _name : "");
    m_pcap = NULL;
    m_pcapMask = PCAP_NETMASK_UNKNOWN;
    m_pcapNet = 0;
    m_pcap_errbuf[0] = 0;
}

void PortPCAP::SetRxCallback(fPCAPRecvCallback rxCallback, void *pRef)
{
    m_rxCallback = rxCallback;
    m_pRef = pRef;
}

void PortPCAP::SetTxCallback(fPCAPTransmitCallback txCallback, void *pRef)
{
    m_txCallback = txCallback;
    m_pRef = pRef;
}

Status_t GetMacAddress(const char *ifName, MACAddress &mac)
{
    struct ifreq ifr;
    size_t if_name_len = strlen(ifName);
    if (if_name_len < sizeof(ifr.ifr_name))
    {
        memcpy(ifr.ifr_name, ifName, if_name_len);
        ifr.ifr_name[if_name_len] = 0;

        int fd = socket(AF_UNIX, SOCK_DGRAM, 0);
        if (fd == -1)
        {
            return STATUS_ERROR;
        }
        else if (ioctl(fd, SIOCGIFHWADDR, &ifr) == -1)
        {
            close(fd);
            return STATUS_ERROR;
        }
        else if ((ifr.ifr_hwaddr.sa_family != ARPHRD_ETHER) &&
            (ifr.ifr_hwaddr.sa_family != ARPHRD_LOOPBACK))
        {
            close(fd);
            return STATUS_ERROR;
        }
        else
        {
            const unsigned char *macStr =
                (unsigned char *)ifr.ifr_hwaddr.sa_data;

            mac.FromByteArray(macStr);
            close(fd);
            return STATUS_OK;
        }
    }
    else
    {
        return STATUS_ERROR;
    }
}

Status_t PortPCAP::PortClose()
{
    std::lock_guard<std::mutex> lifecycleLock(m_lifecycleMutex);
    StopCapture();
    // StopTransmit();
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_pcap != NULL)
    {
        pcap_close(m_pcap);
        m_pcap = NULL;
    }
    isActive = false;
    return STATUS_OK;
}

Status_t PortPCAP::PortOpen()
{
    std::lock_guard<std::mutex> lifecycleLock(m_lifecycleMutex);
    {
        std::lock_guard<std::mutex> lock(m_mutex);

        if (m_pcap != nullptr)
        {
            fprintf(stderr, "Port %s is already open\n", ifName);
            return STATUS_ERROR;
        }

        m_pcap_errbuf[0] = '\0';
        if (pcap_lookupnet(ifName, &m_pcapNet, &m_pcapMask, m_pcap_errbuf) == -1)
        {
            fprintf(stderr,
                "Couldn't get netmask for device %s: %s\n",
                ifName,
                m_pcap_errbuf);
            m_pcapNet = 0;
            m_pcapMask = PCAP_NETMASK_UNKNOWN;
        }

        m_pcap_errbuf[0] = '\0';
        m_pcap = pcap_open_live(
            ifName, ETH_MAX_PKT_LEN_B, 1, 1, m_pcap_errbuf);
        if (!m_pcap)
        {
            printf("Failed to init pcap device %s: %s\r\n",
                ifName, m_pcap_errbuf);
            return STATUS_ERROR;
        }
        if (m_pcap_errbuf[0] != '\0')
        {
            fprintf(stderr, "pcap warning opening %s: %s\n",
                ifName, m_pcap_errbuf);
        }

        if (!m_filterStr.empty())
        {
            struct bpf_program filterProgram = {};
            if (pcap_compile(m_pcap, &filterProgram,
                    m_filterStr.c_str(), 1, m_pcapNet) != 0)
            {
                fprintf(stderr,
                    "Couldn't parse filter %s: %s\n", m_filterStr.c_str(),
                    pcap_geterr(m_pcap));
                pcap_freecode(&filterProgram);
                pcap_close(m_pcap);
                m_pcap = nullptr;
                return STATUS_ERROR;
            }
            if (pcap_setfilter(m_pcap, &filterProgram) == -1)
            {
                fprintf(stderr,
                    "Couldn't install filter %s: %s\n", m_filterStr.c_str(),
                    pcap_geterr(m_pcap));
                pcap_freecode(&filterProgram);
                pcap_close(m_pcap);
                m_pcap = nullptr;
                return STATUS_ERROR;
            }
            pcap_freecode(&filterProgram);
        }

        if (pcap_setnonblock(m_pcap, 1, m_pcap_errbuf) == -1)
        {
            fprintf(stderr, "Couldn't set nonblocking mode on %s: %s\n",
                ifName, m_pcap_errbuf);
            pcap_close(m_pcap);
            m_pcap = nullptr;
            return STATUS_ERROR;
        }
    }

    // Promiscuous mode is already requested by pcap_open_live(). Calling
    // pcap_set_promisc() after activation is invalid on libpcap backends.
    if (StartCapture() != STATUS_OK)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        pcap_close(m_pcap);
        m_pcap = nullptr;
        return STATUS_ERROR;
    }
    return STATUS_OK;
}

Status_t PortPCAP::SetCaptureFilter(const char *filter)
{
    if (filter == nullptr)
    {
        return STATUS_ERROR;
    }

    pcap_t *deadCapture = pcap_open_dead(DLT_EN10MB, ETH_MAX_PKT_LEN_B);
    if (deadCapture == nullptr)
    {
        return STATUS_ERROR;
    }

    struct bpf_program newFilter = {};
    const int compileStatus = pcap_compile(deadCapture,
        &newFilter,
        filter,
        1,
        PCAP_NETMASK_UNKNOWN);
    if (compileStatus != 0)
    {
        fprintf(stderr, "Couldn't parse filter %s: %s\n",
            filter, pcap_geterr(deadCapture));
        pcap_freecode(&newFilter);
        pcap_close(deadCapture);
        return STATUS_ERROR;
    }
    pcap_close(deadCapture);

    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_pcap != nullptr && pcap_setfilter(m_pcap, &newFilter) == -1)
    {
        fprintf(stderr, "Couldn't install filter %s: %s\n",
            filter, pcap_geterr(m_pcap));
        pcap_freecode(&newFilter);
        return STATUS_ERROR;
    }
    pcap_freecode(&newFilter);
    m_filterStr = filter;

    return STATUS_OK;
}

void PortPCAP::captureThread()
{
    uint8_t pPacket[ETH_MAX_PKT_LEN_B];
    while (isActive)
    {
        struct timeval ts;
        uint32_t packetLen = PortRecvRawPacket(pPacket, &ts);

        if (packetLen > 0)
        {
            RxStats.AddToStats(packetLen);
            if (m_rxCallback != NULL)
            {
                if (!m_rxCallback(this, m_pRef, pPacket, packetLen, ts))
                {
                    parserRejectedPacketCount++;
                }
            }
        }
        else
        {
            int selectableFd = -1;
            {
                std::lock_guard<std::mutex> lock(m_mutex);
                if (m_pcap != nullptr)
                {
                    selectableFd = pcap_get_selectable_fd(m_pcap);
                }
            }

            if (selectableFd >= 0)
            {
                struct pollfd pollFd = {};
                pollFd.fd = selectableFd;
                pollFd.events = POLLIN;
                (void)poll(&pollFd, 1, 50);
            }
            else
            {
                // Not all pcap backends expose a pollable descriptor.
                usleep(50000);
            }
        }
    }
}

// void PortPCAP::transmitThread()
// {
//     uint8_t payload[ETH_MAX_PKT_LEN_B];

//     uint8_t pPacket[ETH_MAX_PKT_LEN_B];

//     while(isTxActive)
//     {
//         m_mutex.lock();
//         uint16_t seqNo = m_txPktDef.def.ethHdr.seqNo;
//         m_txPktDef.def.ethHdr.seqNo++;

//         UNPACK_U32_ARR(payload, 0, (uint32_t)seqNo);

//         for(uint32_t i=4; i< m_txPktDef.def.payloadLen; i++)
//         {
//             seqNo++;
//             payload[i] = (uint8_t)(seqNo%255);
//         }

//         uint32_t pktLen = m_txPktDef.def.Build(pPacket, payload);

//         pcap_inject(m_pcap, pPacket, pktLen);
//         m_mutex.unlock();

//         if(m_txCallback != NULL)
//         {
//             m_txCallback(this, m_pRef, pPacket, pktLen);
//         }

//         usleep(m_txPktDef.periodUS);
//         seqNo ++;
//     }
// }

Status_t PortPCAP::StartCapture()
{
    std::lock_guard<std::mutex> lock(m_captureMutex);
    if (isActive.load())
    {
        return STATUS_OK;
    }
    if (m_captureThreadRef.joinable())
    {
        m_captureThreadRef.join();
    }

    isActive = true;
    try
    {
        m_captureThreadRef = std::thread(&PortPCAP::captureThread, this);
    }
    catch (...)
    {
        isActive = false;
        fprintf(stderr, "Failed to start capture thread on %s\n", ifName);
        return STATUS_ERROR;
    }
    return STATUS_OK;
}

void PortPCAP::StopCapture()
{
    std::lock_guard<std::mutex> lock(m_captureMutex);
    isActive = false;
    if (m_captureThreadRef.joinable())
    {
        m_captureThreadRef.join();
    }
}

uint32_t PortPCAP::PortRecvRawPacket(uint8_t *pBuffer, struct timeval *pTS)
{
    struct pcap_pkthdr header; /* The header that pcap gives us */

    uint32_t ret = 0;

    m_mutex.lock();

    if (m_pcap != NULL)
    {
        /* Grab a packet */
        const uint8_t *pBuf = pcap_next(m_pcap, &header);

        if (pBuf != NULL)
        {
            if (header.len > ETH_MAX_PKT_LEN_B ||
                header.caplen > ETH_MAX_PKT_LEN_B)
            {
                oversizedPacketCount++;
            }
            if (header.caplen < header.len)
            {
                truncatedPacketCount++;
            }
            if (header.caplen > 0 && header.caplen <= ETH_MAX_PKT_LEN_B &&
                header.caplen == header.len)
            {
                memcpy(pBuffer, pBuf, header.caplen);
                *pTS = header.ts;
                ret = header.caplen;
            }
        }
    }
    m_mutex.unlock();

    return ret;
}

// Status_t PortPCAP::StartTransmit()
// {
//     if(m_txPktDef.name != "undefined")
//     {
//         m_txPktDef.def.payloadLen = m_txPktDef.def.pktLenB;

//         if(m_txPktDef.def.ethHdr.isValid)
//         {
//             m_txPktDef.def.payloadLen -= 14;
//             if(m_txPktDef.def.ethHdr.isCTagged)
//             {
//                 m_txPktDef.def.payloadLen -= 4;
//             }

//             if(m_txPktDef.def.ipHdr.isValid)
//             {
//                 m_txPktDef.def.payloadLen -= 20;

//                 if(m_txPktDef.def.udpHdr.isValid)
//                 {
//                     m_txPktDef.def.payloadLen -= 8;
//                 }
//             }
//         }

//         isTxActive = true;

//         for(uint32_t i=0; i< m_txPktDef.noThreads; i++)
//         {
//             m_transmitThreadRef[i] = std::thread (&PortPCAP::transmitThread,
//             this);
//         }

//         for(uint32_t i=0; i< m_txPktDef.noThreads; i++)
//         {
//             if(!m_transmitThreadRef[i].joinable())
//             {
//                 return STATUS_ERROR;
//             }
//         }
//     }

//     return STATUS_OK;
// }

// void PortPCAP::StopTransmit()
// {
//     isTxActive = false;
//     for(uint32_t i=0; i< m_txPktDef.noThreads; i++)
//     {
//         if (m_transmitThreadRef[i].joinable())
//         {
//             m_transmitThreadRef[i].join();
//         }
//     }
// }

// void PortPCAP::SetTxPacket(const PktDef & txPktDef)
// {
//     m_txPktDef = txPktDef;
//     if(m_txPktDef.def.ethHdr.srcMac.IsZero())
//     {
//         m_txPktDef.def.ethHdr.srcMac = macAddress;
//     }
//     if(m_txPktDef.def.ipHdr.srcAddress.ToUint32() == 0)
//     {
//         m_txPktDef.def.ipHdr.srcAddress = ipAddress;
//     }
// }
