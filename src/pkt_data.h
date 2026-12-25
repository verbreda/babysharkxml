/*******************************************************************************
 * MIT License
 *
 * Copyright (c) 2025 David Verbree
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYpRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 ******************************************************************************/

#ifndef PKTDATA_H
#define PKTDATA_H

#include <orderedhashmap.h>
#include <memory>
#include <string>
#include <vector>

#include "pkt_data_value.h"
#include <iostream>


typedef std::ordered_hash_map<std::string, PktDataValue> PktDataMap;

class PktData : public PktDataMap
{
    uint32_t m_srcPort;

    std::size_t m_hash = 0;

    std::shared_ptr<std::vector<uint8_t>> m_rawPkt;
    uint32_t m_rawPktLenB = 0;

  public:
    PktData();
    PktData(uint32_t srcPortIdx, const uint8_t *pRawPkt, uint32_t rawPktLenB);
    PktData(const PktData &) = default;
    PktData(PktData &&) noexcept = default;
    PktData &operator=(const PktData &) = default;
    PktData &operator=(PktData &&) noexcept = default;
    ~PktData();

    uint32_t SrcPort(void) const
    {
        return m_srcPort;
    }

    void SetRawPktData(const uint8_t *pRawPkt, uint32_t rawPktLenB);

    const uint8_t *RawPkt(void) const;
    std::shared_ptr<const std::vector<uint8_t>> RawPktShared(void) const;
    uint32_t RawPktLengthB(void) const;

    void Clear(void);

    void insert(PktDataValue pktDataVal);

    bool HasField(const std::string &key) const;
    const PktDataValue &FieldAt(const std::string &key) const;

    std::string StringAt(const std::string &key) const;

    // Compile and cache a view-config regex once so StringAt() does not
    // recompile it for every table cell. Invalid patterns are remembered and
    // simply never match. Safe to call from any thread.
    static void PrecompileFieldPattern(const std::string &pattern);

    std::size_t hash() const
    {
        return m_hash;
    }

    std::string ToString(void);

    friend std::ostream &operator<<(std::ostream &os, const PktData &pktData);
};

#endif
