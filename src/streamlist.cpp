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

#include "streamlist.h"
#include "common.h"
#include "streamitem.h"
#include <cstring>
#include <list>

StreamList::StreamList()
{
    m_selectedIdx = 0;
    for (uint32_t i = 0; i < STREAM_MAX_COUNT; i++)
    {
        m_list[i] = new StreamItem();
    }
}

StreamList::~StreamList()
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    for (uint32_t i = 0; i < STREAM_MAX_COUNT; i++)
    {
        delete m_list[i];
    }
}

void StreamList::Clear()
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    for (uint32_t i = 0; i < STREAM_MAX_COUNT; i++)
    {
        m_list[i]->Clear();
    }
}

void StreamList::updateEntry(struct StreamItem *pItem,
    std::unique_ptr<PktData> pPktData)
{
    const uint32_t packetLength = pPktData->RawPktLengthB();
    pItem->SetLastParsedPkt(std::move(pPktData));
    pItem->AddToStats(packetLength);
}

void StreamList::addEntry(std::unique_ptr<PktData> pPktData)
{
    for (uint32_t i = 0; i < STREAM_MAX_COUNT; i++)
    {
        if (!m_list[i]->IsInUse())
        {
            m_list[i]->ClearStats();
            m_list[i]->SetInUse(true);

            updateEntry(m_list[i], std::move(pPktData));
            return;
        }
    }
}

void StreamList::AddOrUpdate(std::unique_ptr<PktData> pPktData)
{
    if (!pPktData)
    {
        return;
    }
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    for (uint32_t i = 0; i < STREAM_MAX_COUNT; i++)
    {
        if ((m_list[i]->IsInUse()) &&
            (m_list[i]->LastPktData()->hash() == pPktData->hash()))
        {
            updateEntry(m_list[i], std::move(pPktData));
            return;
        }
    }

    addEntry(std::move(pPktData));
}

void StreamList::RemoveOld(uint64_t ageMS)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    for (uint32_t i = 0; i < STREAM_MAX_COUNT; i++)
    {
        if ((m_list[i]->IsInUse()) && (m_list[i]->AgeMS() >= ageMS))
        {
            m_list[i]->SetInUse(false);
        }
    }
}

struct StreamItem *StreamList::GetItem(uint32_t idx)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    if (idx >= STREAM_MAX_COUNT)
    {
        return NULL;
    }
    return m_list[idx];
}

struct StreamItem *StreamList::GetSelectedItem(void)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    return m_list[m_selectedIdx];
}

void StreamList::Sort(const std::string &fieldName, bool desc)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    bool swap = false;
    do
    {
        swap = false;

        for (uint32_t i = 0; i < STREAM_MAX_COUNT - 1; i++)
        {
            if ((!m_list[i]->IsInUse()) && (m_list[i + 1]->IsInUse()))
            {
                StreamItem *pTmp = m_list[i];
                m_list[i] = m_list[i + 1];
                m_list[i + 1] = pTmp;
                swap = true;
            }
            else if ((m_list[i]->IsInUse()) && (m_list[i + 1]->IsInUse()))
            {
                if (desc)
                {
                    if (m_list[i]->Compare(fieldName, *(m_list[i + 1])) < 0)
                    {
                        StreamItem *pTmp = m_list[i];
                        m_list[i] = m_list[i + 1];
                        m_list[i + 1] = pTmp;
                        swap = true;
                    }
                }
                else
                {
                    if (m_list[i]->Compare(fieldName, *(m_list[i + 1])) > 0)
                    {
                        StreamItem *pTmp = m_list[i];
                        m_list[i] = m_list[i + 1];
                        m_list[i + 1] = pTmp;
                        swap = true;
                    }
                }
            }
        }
    } while (swap == true);
}

void StreamList::ClearStats()
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    for (uint32_t i = 0; i < STREAM_MAX_COUNT; i++)
    {
        m_list[i]->ClearStats();
    }
}

void StreamList::UpdateStats()
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    for (uint32_t i = 0; i < STREAM_MAX_COUNT; i++)
    {
        if (m_list[i]->IsInUse())
        {
            m_list[i]->UpdateBandwidth(3000);
        }
    }
}

void StreamList::LockList() const
{
    m_mutex.lock();
}

void StreamList::UnlockList() const
{
    m_mutex.unlock();
}

uint32_t StreamList::SelectedIdx()
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    return m_selectedIdx;
}

void StreamList::SetSelectedIdx(uint32_t selectedIdx)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    if (selectedIdx < STREAM_MAX_COUNT)
    {
        m_selectedIdx = selectedIdx;
    }
}

void StreamList::Home()
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_selectedIdx = 0;
}

void StreamList::End()
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_selectedIdx = STREAM_MAX_COUNT - 1;
}

void StreamList::PageUp()
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_selectedIdx = (m_selectedIdx >= PAGE_SCROLL_DEFAULT_COUNT) ?
        m_selectedIdx - PAGE_SCROLL_DEFAULT_COUNT :
        0;
}

void StreamList::PageDown()
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_selectedIdx =
        (m_selectedIdx + PAGE_SCROLL_DEFAULT_COUNT < STREAM_MAX_COUNT) ?
        m_selectedIdx + PAGE_SCROLL_DEFAULT_COUNT :
        STREAM_MAX_COUNT - 1;
}

void StreamList::LineUp()
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_selectedIdx = (m_selectedIdx > 0) ? m_selectedIdx - 1 : 0;
}

void StreamList::LineDown()
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_selectedIdx = (m_selectedIdx + 1 < STREAM_MAX_COUNT) ?
        m_selectedIdx + 1 :
        STREAM_MAX_COUNT - 1;
}
