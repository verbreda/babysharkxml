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

#ifndef PKTDATA_VALUE_H
#define PKTDATA_VALUE_H

#include <string>
#include <memory>
#include <vector>

#include <iostream>
#include <ostream>

#include "colors.h"
#include "common.h"
#include "ipv4_address.h"
#include "ipv6_address.h"
#include "mac_address.h"

#define MAC_ADDR_LEN_BITS  (6 * 8)
#define IPV4_ADDR_LEN_BITS (4 * 8)
#define IPV6_ADDR_LEN_BITS (128)

enum DataType_t
{
    DataTypeUnknown,
    DataTypeInteger,
    DataTypeUnsigned,
    DataTypeMacAddr,
    DataTypeIpv4Addr,
    DataTypeIpv6Addr,
    DataTypeByteArray
};

enum DataFormat_t
{
    DataFormatUnknown,
    DataFormatHidden,
    DataFormatDec,
    DataFormatMacAddr,
    DataFormatIpv4Addr,
    DataFormatIpv6Addr,
    DataFormatHex,
    DataFormatMplsLabel,
    DataFormatPtpCorrection,
    DataFormatIgmpV3Records
};

class PktParserCfgField;

// Immutable, self-contained description of the parser field that produced a
// value. Storing a copy (instead of a pointer into a parser schema graph)
// lets parsed packets outlive a configuration reload and keeps the schema
// read-only during parsing.
struct PktFieldSchema
{
    std::string fullName;
    DataType_t dataType = DataTypeUnknown;
    DataFormat_t dataFormat = DataFormatUnknown;
    uint32_t bitCount = 0;
    bool isHashed = false;

    bool operator==(const PktFieldSchema &other) const
    {
        return fullName == other.fullName &&
            dataType == other.dataType &&
            dataFormat == other.dataFormat &&
            bitCount == other.bitCount &&
            isHashed == other.isHashed;
    }

    bool operator!=(const PktFieldSchema &other) const
    {
        return !(*this == other);
    }
};

class PktDataValue
{
    PktFieldSchema m_schema;
    std::shared_ptr<const std::vector<uint8_t>> m_sharedBuffer;
    std::vector<uint8_t> m_internalBuffer;
    uint32_t m_bitOffset;
    uint32_t m_bitCount;
    bool m_isValid = false;

    int CompareBits(const PktDataValue &other) const;


  public:
    PktDataValue();
    explicit PktDataValue(const PktFieldSchema &schema);

    PktDataValue(const PktDataValue & other);

    PktDataValue(const PktFieldSchema &schema,
        std::shared_ptr<const std::vector<uint8_t>> pBuffer,
        uint32_t bitOffset,
        uint32_t bitCount);

    PktDataValue(const PktFieldSchema &schema, uint32_t valUnsigned);

    const uint8_t *GetBuffer() const
    {
        if (m_sharedBuffer)
        {
            return m_sharedBuffer->data();
        }
        return m_internalBuffer.empty() ? nullptr : m_internalBuffer.data();
    }

    bool IsValid(void) const;
    uint32_t BitOffset(void) const;
    uint32_t BitCount(void) const;
    size_t BufferLength(void) const
    {
        return m_sharedBuffer ? m_sharedBuffer->size() : m_internalBuffer.size();
    }

    const PktFieldSchema &Schema(void) const
    {
        return m_schema;
    }

    bool operator==(const PktDataValue &) const;
    bool operator!=(const PktDataValue &other) const;
    bool operator<(const PktDataValue &other) const;
    bool operator>(const PktDataValue &other) const;
    bool operator>=(const PktDataValue &other) const;
    bool operator<=(const PktDataValue &other) const;

    std::string ToString(void) const;
    int FromString(std::string str);
    uint32_t ToU32(void) const;
    uint64_t ToU64(void) const;
    int32_t ToS32(void) const;
    MACAddress ToMacAddress(void) const;
    IPv4Address ToIPv4Address(void) const;
    IPv6Address ToIPv6Address(void) const;
    uint32_t ToByteArray(uint8_t *pBuffer, uint32_t bitOffset) const;

    friend std::ostream &operator<<(std::ostream &os, const PktDataValue &val);
    PktDataValue &operator=(const PktDataValue &other) = default;
};

constexpr std::string_view DataTypeToString(DataType_t dataType);
DataType_t DataTypeFromString(const std::string &str);

constexpr std::string_view DataFormatToString(DataFormat_t dataFormat);
DataFormat_t DataFormatFromString(const std::string &str);

DataFormat_t DataTypeDefaultFormat(DataType_t dataType);

#endif
