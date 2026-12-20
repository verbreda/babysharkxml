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

void StreamItem::SetLastParsedPkt(std::unique_ptr<PktData> pLastPktData)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_pLastPktData = std::move(pLastPktData);
}


StreamItem::StreamItem()
{
    m_isLocked = false;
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

bool StreamItem::IsInUse()
{
    return m_isInUse;
}

bool StreamItem::IsLocked()
{
    return m_isLocked;
}

void StreamItem::SetInUse(bool inUse)
{
    if (!m_isLocked)
    {
        m_isInUse = inUse;
    }
}

void StreamItem::SetLocked(bool locked)
{
    if (m_isInUse)
    {
        m_isLocked = locked;
    }
}


PktData *StreamItem::LastPktData() const
{
    return m_pLastPktData.get();
}


int StreamItem::Compare(const std::string &fieldName, StreamItem &other)
{
    if (fieldName == "stats.data-bw-bps")
    {
        if (DataBandwidth() > other.DataBandwidth())
        {
            return 1;
        }
        else if (DataBandwidth() < other.DataBandwidth())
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

    PktData *pData1 = LastPktData();
    if (pData1 != nullptr)
    {
        if (pData1->count(fieldName) > 0)
        {
            val1 = pData1->at(fieldName);
        }
    }
    PktData *pData2 = other.LastPktData();
    if (pData2 != nullptr)
    {
        if (pData2->count(fieldName) > 0)
        {
            val2 = pData2->at(fieldName);
        }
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
