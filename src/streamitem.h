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

#ifndef STREAM_ITEM_H
#define STREAM_ITEM_H

#include "common.h"
#include "pkt_data.h"
#include "pktstats.h"
#include <memory>
#include <mutex>
#include <string>

class StreamItem : public PktStats
{
    std::shared_ptr<const PktData> m_pLastPktData;
    bool m_isInUse;
    bool m_isLocked;
    mutable std::mutex m_mutex;

  public:
    StreamItem();
    StreamItem(const StreamItem &other) = delete;
    StreamItem &operator=(const StreamItem &other) = delete;

    ~StreamItem();

    void Clear();

    bool IsInUse() const;
    bool IsLocked() const;
    void SetInUse(bool inUse);
    void SetLocked(bool locked);
    void SetLastParsedPkt(std::unique_ptr<PktData> pPktData);

    // Returns a shared immutable snapshot; the packet remains valid even if
    // the stream is updated or cleared after this call.
    std::shared_ptr<const PktData> LastPktData() const;

    int Compare(const std::string &fieldName, const StreamItem &other) const;
};

#endif
