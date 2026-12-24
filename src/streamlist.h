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

#ifndef STREAM_LIST_H
#define STREAM_LIST_H

#include "constants.h"
#include "pkt_parser.h"
#include "streamitem.h"
#include <list>
#include <mutex>
#include <memory>

class StreamList
{
    StreamItem *m_list[STREAM_MAX_COUNT];
    // UI pages lock the list externally and then call accessors, so the
    // internal locks must be recursive.
    mutable std::recursive_mutex m_mutex;
    uint32_t m_selectedIdx;

  public:
    StreamList();
    ~StreamList();

    void LockList() const;
    void UnlockList() const;

    uint32_t SelectedIdx();

    void SetSelectedIdx(uint32_t selectedIdx);

    void Home();
    void End();
    void PageUp();
    void PageDown();
    void LineUp();
    void LineDown();

    void ClearStats();
    void UpdateStats();

    void Clear();

    void AddOrUpdate(std::unique_ptr<PktData> pPktData);
    void RemoveOld(uint64_t ageMS);

  private:
    static void updateEntry(struct StreamItem *pItem,
        std::unique_ptr<PktData> pPktData);
    void addEntry(std::unique_ptr<PktData> pPktData);

  public:
    struct StreamItem *GetItem(uint32_t idx);
    struct StreamItem *GetSelectedItem(void);

    void Sort(const std::string &fieldName, bool desc);
};

#endif
