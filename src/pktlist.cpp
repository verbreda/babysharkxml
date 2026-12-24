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

#include "pktlist.h"
#include "common.h"
#include "streamitem.h"
#include <cstring>
#include <list>

PktList::PktList()
{
    m_nextIdx = 0;
    m_nextPktNo = 0;
}

PktList::~PktList()
{
}

void PktList::Clear()
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    for (auto &entry: m_list)
    {
        entry.pkt.Clear();
    }
    m_count = 0;
    m_nextIdx = 0;
    m_nextPktNo = 0;
}

void PktList::AddEntry(const PktData & pktData, struct timeval ts)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_list[m_nextIdx].pkt = pktData;
    m_list[m_nextIdx].pktNo = m_nextPktNo;
    m_list[m_nextIdx].ts = ts;
    m_nextIdx = (m_nextIdx + 1) % PKT_LIST_MAX_COUNT;

    m_nextPktNo++;
    if (m_count < PKT_LIST_MAX_COUNT)
    {
        m_count++;
    }
}

struct PktEntry *PktList::GetItemFromHead(uint32_t idx)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);

    if (idx >= m_count)
    {
        return NULL;
    }

    uint32_t retIdx = 0;

    // If we have not yet filled our buffer and wrapped around
    if (m_count < PKT_LIST_MAX_COUNT)
    {
        // Oldest entry must be at location zero
        retIdx = idx;
    }
    else
    {
        // We have filled our buffer and wrapped around so all entries are valid
        // so the oldest entry is at the next idx
        retIdx = (m_nextIdx + idx) % PKT_LIST_MAX_COUNT;
    }

    return &m_list[retIdx];
}

struct PktEntry *PktList::GetItemFromTail(uint32_t idx)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);

    if (idx >= m_count)
    {
        return NULL;
    }

    uint32_t retIdx = (m_nextIdx == 0) ? PKT_LIST_MAX_COUNT - 1 : m_nextIdx - 1;

    while (idx > 0)
    {
        retIdx = (retIdx == 0) ? PKT_LIST_MAX_COUNT - 1 : retIdx - 1;
        idx--;
    }

    return &m_list[retIdx];
}
