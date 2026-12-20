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

#ifndef PORT_LIST_H
#define PORT_LIST_H

#include "common.h"
#include "port.h"
#include <mutex>
#include <net/if.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

class PortList : public std::vector<PortPCAP *>
{
    mutable std::recursive_mutex m_mutex;
    std::mutex m_reloadMutex;
    uint32_t m_selectedIdx;
    std::string m_lastQueryError;

  public:
    explicit PortList();
    virtual ~PortList();

    Status_t QueryInterfaces();
    std::string LastQueryError() const;

    void SetRxCallback(fPCAPRecvCallback rxCallback, void *pRef);
    void SetTxCallback(fPCAPTransmitCallback txCallback, void *pRef);

    void CloseAll();
    void UpdateStats();

    uint32_t SelectedIdx();
    void SetSelectedIdx(uint32_t selectedIdx);

    void LockPortList();
    void UnlockPortList();
    void Home();
    void End();
    void LineUp();
    void LineDown();
    bool IsMACMe(const MACAddress &mac) const;
    bool IsIPv4Me(const IPv4Address &ip) const;
    uint32_t CapturingCount();
    uint32_t TransmittingCount();
};

#endif
