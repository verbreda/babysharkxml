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

#ifndef PORT_H
#define PORT_H

#include "common.h"
#include "ipv4_address.h"
#include "mac_address.h"
#include "pkt_parser.h"
#include "pktstats.h"
#include <mutex>
#include <atomic>
#include <net/if.h>
#include <pcap.h>
#include <thread>

#define TX_MAX_THREADS 32

class PortPCAP;

typedef bool (*fPCAPRecvCallback)(PortPCAP *,
    void *pRef,
    uint8_t *,
    uint32_t,
    struct timeval ts);
typedef void (
    *fPCAPTransmitCallback)(PortPCAP *, void *pRef, uint8_t *, uint32_t);

class PortPCAP
{
    std::mutex m_mutex;
    std::mutex m_lifecycleMutex;
    std::mutex m_captureMutex;
    pcap_t *m_pcap;
    bpf_u_int32 m_pcapMask;
    bpf_u_int32 m_pcapNet;

    std::string m_filterStr;

    char m_pcap_errbuf[PCAP_ERRBUF_SIZE];
    // PktDef m_txPktDef;

    std::thread m_captureThreadRef;
    std::thread m_transmitThreadRef[TX_MAX_THREADS];

    void captureThread();
    void transmitThread();

  public:
    uint32_t id;
    char ifName[256];
    MACAddress macAddress;
    IPv4Address ipAddress;
    fPCAPRecvCallback m_rxCallback;
    fPCAPTransmitCallback m_txCallback;
    void *m_pRef;

    std::atomic<bool> isActive{false};
    std::atomic<bool> isTxActive{false};
    std::atomic<uint64_t> oversizedPacketCount{0};
    std::atomic<uint64_t> truncatedPacketCount{0};
    std::atomic<uint64_t> parserRejectedPacketCount{0};
    PktStats RxStats;
    PktStats TxStats;

  public:
    PortPCAP(uint32_t _id, const char *_name, MACAddress _mac, IPv4Address _ip);

    void SetRxCallback(fPCAPRecvCallback rxCallback, void *pRef);
    void SetTxCallback(fPCAPTransmitCallback txCallback, void *pRef);

    // PktDef & TxPacket() { return m_txPktDef; }
    // void SetTxPacket(const PktDef &txPktDef);
    Status_t PortOpen();
    Status_t PortClose();
    uint32_t PortRecvRawPacket(uint8_t *pBuffer, struct timeval *pTS);
    Status_t StartCapture();
    void StopCapture();
    Status_t StartTransmit();
    void StopTransmit();

    Status_t SetCaptureFilter(const char *filter);
};

Status_t GetMacAddress(const char *ifName, MACAddress &mac);

#endif
