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

#include "streamitem.h"
#include <cstdlib>
#include <cstring>
#include <utility>

void StreamItem::SetLastParsedPkt(std::unique_ptr<PktData> pLastPktData)
{
    std::shared_ptr<const PktData> snapshot = std::move(pLastPktData);
    std::lock_guard<std::mutex> lock(m_mutex);
    m_pLastPktData = std::move(snapshot);
}

StreamItem::StreamItem()
{
    m_isLocked = false;
    m_isInUse = false;
    Clear();
}

StreamItem::~StreamItem()
{
    Clear();
}

void StreamItem::Clear()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_pLastPktData.reset();
    ClearStats();
    m_isInUse = false;
    m_isLocked = false;
}

bool StreamItem::IsInUse() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_isInUse;
}

bool StreamItem::IsLocked() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_isLocked;
}

void StreamItem::SetInUse(bool inUse)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_isLocked)
    {
        m_isInUse = inUse;
    }
}

void StreamItem::SetLocked(bool locked)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_isInUse)
    {
        m_isLocked = locked;
    }
}

std::shared_ptr<const PktData> StreamItem::LastPktData() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_pLastPktData;
}

int StreamItem::Compare(const std::string &fieldName, const StreamItem &other) const
{
    if (fieldName == "stats.data-bw-bps")
    {
        const uint64_t myBw = DataBandwidth();
        const uint64_t otherBw = other.DataBandwidth();
        if (myBw > otherBw)
        {
            return 1;
        }
        else if (myBw < otherBw)
        {
            return -1;
        }
        else
        {
            return 0;
        }
    }

    PktDataValue val1;
    PktDataValue val2;

    std::shared_ptr<const PktData> pData1 = LastPktData();
    if (pData1 && pData1->count(fieldName) > 0)
    {
        val1 = pData1->at(fieldName);
    }
    std::shared_ptr<const PktData> pData2 = other.LastPktData();
    if (pData2 && pData2->count(fieldName) > 0)
    {
        val2 = pData2->at(fieldName);
    }

    if ((val1.IsValid()) && (!val2.IsValid()))
    {
        return 1;
    }
    else if ((!val1.IsValid()) && (val2.IsValid()))
    {
        return -1;
    }
    else if (val1 > val2)
    {
        return 1;
    }
    else if (val1 < val2)
    {
        return -1;
    }
    else
    {
        return 0;
    }
}
