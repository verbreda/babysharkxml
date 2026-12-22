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
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 ******************************************************************************/

#include "pkt_data_value.h"
#include "pkt_parser_cfg_field.h"
#include "pkt_parser_cfg_node.h"
#include <algorithm>
#include <bit>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <utility>

#include "mpls_label.h"

PktDataValue::PktDataValue() :
    m_pSchemaNode(nullptr),
    m_bitOffset(0),
    m_bitCount(0),
    m_isValid(false)
{
}

PktDataValue::PktDataValue(const PktParserCfgField *pSchemaNode) :
    m_pSchemaNode(pSchemaNode),
    m_bitOffset(0),
    m_bitCount(pSchemaNode ? pSchemaNode->BitCount() : 0),
    m_isValid(false)
{
}

PktDataValue::PktDataValue(const PktDataValue &other) = default;

PktDataValue::PktDataValue(const PktParserCfgField *pSchemaNode,
    std::shared_ptr<const std::vector<uint8_t>> pBuffer,
    uint32_t bitOffset,
    uint32_t bitCount) :
    m_pSchemaNode(pSchemaNode),
    m_sharedBuffer(std::move(pBuffer)),
    m_bitOffset(bitOffset),
    m_bitCount(bitCount),
    m_isValid(true)
{
}

PktDataValue::PktDataValue(const PktParserCfgField *pSchemaNode,
    uint32_t valUnsigned) :
    m_pSchemaNode(pSchemaNode),
    m_bitOffset(0),
    m_isValid(true)
{
    m_bitCount = pSchemaNode->BitCount();
    m_internalBuffer.assign((m_bitCount + 7) / 8, 0);

    for (uint32_t i = 0; i < m_bitCount; i++)
    {
        const uint32_t valueBit = m_bitCount - 1 - i;
        if (valueBit < 32 && (valUnsigned & (uint32_t{1} << valueBit)))
        {
            BitSet(m_internalBuffer.data(), i);
        }
    }
}

bool PktDataValue::operator==(const PktDataValue &other) const
{
    if (Schema() != other.Schema() || m_bitCount != other.m_bitCount)
    {
        return false;
    }
    return CompareBits(other) == 0;
}

bool PktDataValue::operator!=(const PktDataValue &other) const
{
    return !(*this == other);
}

bool PktDataValue::operator<=(const PktDataValue &other) const
{
    return CompareBits(other) <= 0;
}

bool PktDataValue::operator>=(const PktDataValue &other) const
{
    return CompareBits(other) >= 0;
}

bool PktDataValue::operator<(const PktDataValue &other) const
{
    return CompareBits(other) < 0;
}

bool PktDataValue::operator>(const PktDataValue &other) const
{
    return CompareBits(other) > 0;
}

int PktDataValue::CompareBits(const PktDataValue &other) const
{
    if (!IsValid() || !other.IsValid())
    {
        if (IsValid() == other.IsValid())
        {
            return 0;
        }
        return IsValid() ? 1 : -1;
    }

    const uint32_t commonBits = std::min(m_bitCount, other.m_bitCount);
    if (commonBits > 0)
    {
        const int result = BitCompare(GetBuffer(),
            BitOffset(),
            other.GetBuffer(),
            other.BitOffset(),
            commonBits);
        if (result != 0)
        {
            return result;
        }
    }
    if (m_bitCount < other.m_bitCount)
    {
        return -1;
    }
    if (m_bitCount > other.m_bitCount)
    {
        return 1;
    }
    return 0;
}

// Copy bitCount bits from src[srcBitOffset] to dst[dstBitOffset]; both offsets
// are in bits. This uses big-endian bit ordering within bytes (bit 0 is MSB).
static void BitCopy(const uint8_t *src,
    uint32_t srcBitOffset,
    uint8_t *dst,
    uint32_t dstBitOffset,
    uint32_t bitCount)
{
    for (uint32_t i = 0; i < bitCount; ++i)
    {
        uint32_t sBit = srcBitOffset + i;
        uint32_t dBit = dstBitOffset + i;

        bool bit = false;
        if (src)
        {
            uint32_t sByte = sBit / 8;
            uint32_t sBitInByte = sBit % 8;
            bit = ((src[sByte] >> (7 - sBitInByte)) & 0x1) != 0;
        }

        uint32_t dByte = dBit / 8;
        uint32_t dBitInByte = dBit % 8;
        if (bit)
        {
            dst[dByte] |= (1 << (7 - dBitInByte));
        }
        else
        {
            dst[dByte] &= static_cast<uint8_t>(~(1 << (7 - dBitInByte)));
        }
    }
}

uint32_t PktDataValue::ToU32(void) const
{
    if (!IsValid() || m_bitCount > 32)
    {
        throw std::out_of_range("PktDataValue cannot be converted to uint32_t");
    }

    const uint8_t *pBuffer = GetBuffer();
    if ((m_bitCount > 0) &&
        ((pBuffer == nullptr) ||
            (static_cast<uint64_t>(m_bitOffset) + m_bitCount >
                static_cast<uint64_t>(BufferLength()) * 8)))
    {
        throw std::out_of_range("PktDataValue buffer is too small");
    }

    uint32_t bitPos = m_bitOffset;
    uint32_t noBits = m_bitCount;
    uint32_t result = 0;

    while (noBits)
    {
        result <<= 1;
        if (BitIsSet(pBuffer, bitPos))
        {
            result |= 0x1;
        }

        bitPos++;
        noBits--;
    }
    return result;
}

uint64_t PktDataValue::ToU64(void) const
{
    if (!IsValid() || m_bitCount > 64)
    {
        throw std::out_of_range("PktDataValue cannot be converted to uint64_t");
    }

    const uint8_t *pBuffer = GetBuffer();
    if ((m_bitCount > 0) &&
        ((pBuffer == nullptr) ||
            (static_cast<uint64_t>(m_bitOffset) + m_bitCount >
                static_cast<uint64_t>(BufferLength()) * 8)))
    {
        throw std::out_of_range("PktDataValue buffer is too small");
    }

    uint32_t bitPos = m_bitOffset;
    uint32_t noBits = m_bitCount;
    uint64_t result = 0;
    while (noBits)
    {
        result <<= 1;
        if (BitIsSet(pBuffer, bitPos))
        {
            result |= 1;
        }
        ++bitPos;
        --noBits;
    }
    return result;
}

int32_t PktDataValue::ToS32(void) const
{
    if (!IsValid() || m_bitCount == 0 || m_bitCount > 32)
    {
        throw std::out_of_range("PktDataValue cannot be converted to int32_t");
    }

    uint32_t value = ToU32();
    if (m_bitCount < 32 && (value & (uint32_t{1} << (m_bitCount - 1))))
    {
        value |= (~uint32_t{0}) << m_bitCount;
    }
    return static_cast<int32_t>(value);
}

uint32_t PktDataValue::ToByteArray(uint8_t *pBuffer, uint32_t offsetBits) const
{
    if (static_cast<uint64_t>(m_bitCount) + offsetBits >
        static_cast<uint64_t>(ETH_MAX_PKT_LEN_B) * 8)
    {
        throw std::length_error("Packet field exceeds maximum packet size");
    }

    if (m_bitCount == 0)
    {
        return offsetBits;
    }

    const uint8_t *pBuf = GetBuffer();
    if (!pBuf || !pBuffer)
    {
        throw std::invalid_argument("PktDataValue has no buffer");
    }
    if (static_cast<uint64_t>(m_bitOffset) + m_bitCount >
        static_cast<uint64_t>(BufferLength()) * 8)
    {
        throw std::out_of_range("PktDataValue buffer is too small");
    }

    if ((offsetBits % 8 == 0) && (m_bitOffset % 8 == 0) &&
        (m_bitCount % 8 == 0))
    {
        // Byte aligned copy
        uint32_t byteOffsetSrc = m_bitOffset / 8;
        uint32_t byteOffsetDst = offsetBits / 8;
        uint32_t byteCount = m_bitCount / 8;
        memcpy(&pBuffer[byteOffsetDst], &pBuf[byteOffsetSrc], byteCount);
        return offsetBits + m_bitCount;
    }
    else
    {
        BitCopy(pBuf,
            m_bitOffset,
            pBuffer,
            offsetBits,
            m_bitCount);
    }

    return offsetBits + m_bitCount;
}

static std::string FormatIgmpV3Records(const PktDataValue &value)
{
    std::stringstream out;
    const uint8_t *packet = value.GetBuffer();
    if (packet == nullptr || value.BitOffset() < 8 * 8 ||
        value.BitOffset() % 8 != 0 || value.BitCount() % 8 != 0)
    {
        return "<invalid IGMPv3 report payload>";
    }

    const uint32_t payloadOffset = value.BitOffset() / 8;
    const uint32_t payloadLength = value.BitCount() / 8;
    const uint32_t packetLength = static_cast<uint32_t>(value.BufferLength());
    if (payloadOffset < 8 || payloadOffset > packetLength ||
        payloadLength > packetLength - payloadOffset)
    {
        return "<invalid IGMPv3 report payload>";
    }
    const uint32_t igmpOffset = payloadOffset - 8;
    if (packet[igmpOffset] != 0x22)
    {
        HexDump(packet + payloadOffset, payloadLength, out);
        return out.str();
    }

    const uint16_t recordCount = static_cast<uint16_t>(
        (static_cast<uint16_t>(packet[igmpOffset + 6]) << 8) |
        packet[igmpOffset + 7]);
    uint32_t recordsLength = payloadLength;

    // The parser's last field may include Ethernet padding. When an enclosing
    // IPv4 header is available, constrain record decoding to its declared
    // total length so padding cannot satisfy a malformed auxiliary-data size.
    for (uint32_t headerLength = 20; headerLength <= 60; headerLength += 4)
    {
        if (igmpOffset < headerLength)
        {
            break;
        }
        const uint32_t ipOffset = igmpOffset - headerLength;
        const uint8_t versionAndLength = packet[ipOffset];
        const uint32_t declaredHeaderLength =
            static_cast<uint32_t>(versionAndLength & 0x0f) * 4;
        if ((versionAndLength >> 4) != 4 ||
            declaredHeaderLength != headerLength ||
            packet[ipOffset + 9] != 2)
        {
            continue;
        }

        const uint32_t ipTotalLength =
            (static_cast<uint32_t>(packet[ipOffset + 2]) << 8) |
            packet[ipOffset + 3];
        const uint64_t ipEnd = static_cast<uint64_t>(ipOffset) + ipTotalLength;
        if (ipTotalLength < headerLength + 8 || ipEnd > packetLength ||
            ipEnd < payloadOffset)
        {
            return "<malformed IGMPv3 IPv4 length>";
        }
        recordsLength = static_cast<uint32_t>(ipEnd - payloadOffset);
        break;
    }

    uint32_t offset = 0;
    for (uint16_t recordIdx = 0; recordIdx < recordCount; ++recordIdx)
    {
        if (offset > recordsLength || recordsLength - offset < 8)
        {
            return "<malformed IGMPv3 group record header>";
        }

        const uint8_t recordType = packet[payloadOffset + offset];
        const uint8_t auxiliaryWords = packet[payloadOffset + offset + 1];
        const uint16_t sourceCount = static_cast<uint16_t>(
            (static_cast<uint16_t>(packet[payloadOffset + offset + 2]) << 8) |
            packet[payloadOffset + offset + 3]);
        IPv4Address group;
        group.FromByteArray(packet + payloadOffset + offset + 4);
        offset += 8;

        const uint64_t sourceBytes = static_cast<uint64_t>(sourceCount) * 4;
        if (sourceBytes > recordsLength - offset)
        {
            return "<malformed IGMPv3 source list>";
        }

        out << "Record " << (recordIdx + 1) << ": type="
            << static_cast<unsigned>(recordType) << " group="
            << group.ToString() << " sources=" << sourceCount;
        for (uint16_t sourceIdx = 0; sourceIdx < sourceCount; ++sourceIdx)
        {
            IPv4Address source;
            source.FromByteArray(packet + payloadOffset + offset +
                static_cast<uint32_t>(sourceIdx) * 4);
            out << (sourceIdx == 0 ? " [" : ", ") << source.ToString();
        }
        if (sourceCount > 0)
        {
            out << ']';
        }
        offset += static_cast<uint32_t>(sourceBytes);

        // RFC 3376 encodes Aux Data Len as a count of 32-bit words.
        const uint32_t auxiliaryBytes =
            static_cast<uint32_t>(auxiliaryWords) * 4;
        if (auxiliaryBytes > recordsLength - offset)
        {
            return "<malformed IGMPv3 auxiliary data>";
        }
        out << " auxiliary=" << auxiliaryBytes << " bytes\n";
        offset += auxiliaryBytes;
    }

    if (recordCount == 0)
    {
        out << "No group records";
    }
    return out.str();
}

MACAddress PktDataValue::ToMacAddress(void) const
{
    if (!IsValid() || m_bitCount != MAC_ADDRESS_SIZE * 8)
    {
        throw std::out_of_range(
            "PktDataValue is not a 48-bit MAC address field");
    }
    uint8_t tmpBuffer[MAC_ADDRESS_SIZE] = {};
    ToByteArray(tmpBuffer, 0);
    MACAddress mac;
    mac.FromByteArray(tmpBuffer);
    return mac;
}

IPv4Address PktDataValue::ToIPv4Address(void) const
{
    if (!IsValid() || m_bitCount != IPV4_ADDRESS_SIZE * 8)
    {
        throw std::out_of_range(
            "PktDataValue is not a 32-bit IPv4 address field");
    }
    uint8_t tmpBuffer[IPV4_ADDRESS_SIZE] = {};
    ToByteArray(tmpBuffer, 0);
    IPv4Address ipv4;
    ipv4.FromByteArray(tmpBuffer);
    return ipv4;
}

IPv6Address PktDataValue::ToIPv6Address(void) const
{
    if (!IsValid() || m_bitCount != IPV6_ADDRESS_SIZE * 8)
    {
        throw std::out_of_range(
            "PktDataValue is not a 128-bit IPv6 address field");
    }
    uint8_t tmpBuffer[IPV6_ADDRESS_SIZE] = {};
    ToByteArray(tmpBuffer, 0);
    IPv6Address ipv6;
    ipv6.FromByteArray(tmpBuffer);
    return ipv6;
}

std::string PktDataValue::ToString(void) const
{
    std::stringstream ss;
    ss << *this;
    return ss.str();
}

int PktDataValue::FromString(std::string str)
{
    if (!Schema())
    {
        return -1;
    }

    m_sharedBuffer.reset();
    m_internalBuffer.clear();
    m_bitOffset = 0;
    m_bitCount = Schema()->BitCount();
    m_isValid = false;

    auto allocateBuffer = [this]()
    {
        m_internalBuffer.assign((m_bitCount + 7) / 8, 0);
    };
    auto writeBits = [this](uint64_t value)
    {
        for (uint32_t i = 0; i < m_bitCount; ++i)
        {
            const uint32_t valueBit = m_bitCount - i - 1;
            if (valueBit < 64 && (value & (uint64_t{1} << valueBit)))
            {
                BitSet(m_internalBuffer.data(), m_bitOffset + i);
            }
        }
    };

    try
    {
    switch (Schema()->DataType())
    {
    case DataTypeInteger:
    {
        if (m_bitCount == 0 || m_bitCount > 32)
        {
            return -1;
        }

        std::size_t parsed = 0;
        const int64_t val = std::stoll(str, &parsed, 0);
        if (parsed != str.size())
        {
            return -1;
        }
        const int64_t minVal = -(int64_t{1} << (m_bitCount - 1));
        const int64_t maxVal = (int64_t{1} << (m_bitCount - 1)) - 1;
        if (val < minVal || val > maxVal)
        {
            return -1;
        }
        allocateBuffer();
        const uint64_t mask = (uint64_t{1} << m_bitCount) - 1;
        writeBits(static_cast<uint64_t>(val) & mask);
    }
    break;

    case DataTypeUnsigned:
    {
        if (m_bitCount == 0 || m_bitCount > 64 ||
            (!str.empty() && str.front() == '-'))
        {
            return -1;
        }

        std::size_t parsed = 0;
        const uint64_t val = std::stoull(str, &parsed, 0);
        const uint64_t maxValue = m_bitCount == 64 ?
            std::numeric_limits<uint64_t>::max() :
            ((uint64_t{1} << m_bitCount) - 1);
        if (parsed != str.size() || val > maxValue)
        {
            return -1;
        }
        allocateBuffer();
        writeBits(val);
    }
    break;

    case DataTypeMacAddr:
    {
        if (m_bitCount != MAC_ADDR_LEN_BITS)
        {
            return -1;
        }
        MACAddress mac;
        if (mac.FromString(str.c_str()) != STATUS_OK)
        {
            return -1;
        }
        allocateBuffer();
        mac.ToByteArray(m_internalBuffer.data());
    }
    break;

    case DataTypeIpv4Addr:
    {
        if (m_bitCount != IPV4_ADDR_LEN_BITS)
        {
            return -1;
        }
        IPv4Address ipv4;
        if (ipv4.FromString(str.c_str()) != STATUS_OK)
        {
            return -1;
        }
        allocateBuffer();
        ipv4.ToByteArray(m_internalBuffer.data());
    }
    break;

    case DataTypeIpv6Addr:
    {
        if (m_bitCount != IPV6_ADDR_LEN_BITS)
        {
            return -1;
        }
        IPv6Address ipv6;
        if (ipv6.FromString(str.c_str()) != STATUS_OK)
        {
            return -1;
        }
        allocateBuffer();
        ipv6.ToByteArray(m_internalBuffer.data());
    }
    break;

    case DataTypeByteArray:
    {
        if (Schema()->DataFormat() == DataFormatHex)
        {
            strRemoveNonHex(str);
        }

        // Expecting hex string
        if ((str.size() % 2) != 0)
        {
            return -1;
        }

        const uint32_t inputBytes = static_cast<uint32_t>(str.size() / 2);
        if (inputBytes > ETH_MAX_PKT_LEN_B)
        {
            return -1;
        }
        if (m_bitCount == 0)
        {
            m_bitCount = inputBytes * 8;
        }
        if (inputBytes > (m_bitCount + 7) / 8)
        {
            return -1;
        }

        allocateBuffer();
        for (uint32_t i = 0; i < inputBytes; ++i)
        {
            std::size_t parsed = 0;
            const unsigned long value = std::stoul(str.substr(i * 2, 2),
                &parsed,
                16);
            if (parsed != 2 || value > 0xff)
            {
                return -1;
            }
            m_internalBuffer[i] = static_cast<uint8_t>(value);
        }
    }
    break;

    default:
        return -1;
    };
    }
    catch (const std::exception &)
    {
        m_internalBuffer.clear();
        return -1;
    }

    m_isValid = true;
    return 0;
}

std::ostream &operator<<(std::ostream &os, const PktDataValue &val)
{
    if (!val.IsValid() || !val.Schema())
    {
        return os << "<invalid>";
    }

    /*
        DataFormatUnknown,
    DataFormatHidden,
    DataFormatDec,
    DataFormatMacAddr,
    DataFormatIpv4Addr,
    DataFormatIpv6Addr,
    DataFormatHex,
    DataFormatMplsLabel
    */

    if (val.Schema()->DataFormat() == DataFormatHidden)
    {
        return os;
    }

    if (val.Schema()->DataFormat() == DataFormatPtpCorrection)
    {
        if (val.Schema()->DataType() != DataTypeUnsigned ||
            val.BitCount() != 64)
        {
            return os << "<invalid PTP correction field>";
        }

        // PTP correctionField is a signed 48.16 fixed-point number in
        // nanoseconds. Convert its exact binary fraction to decimal without
        // losing the sign or precision of negative values.
        const int64_t fixedPoint = std::bit_cast<int64_t>(val.ToU64());
        const bool negative = fixedPoint < 0;
        const int64_t whole = fixedPoint / 65536;
        const int64_t remainder = fixedPoint % 65536;
        uint32_t fraction = static_cast<uint32_t>(
            remainder < 0 ? -remainder : remainder);

        char fractionalDigits[17] = {};
        for (size_t i = 0; i < 16 && fraction != 0; ++i)
        {
            fraction *= 10;
            fractionalDigits[i] = static_cast<char>('0' + fraction / 65536);
            fraction %= 65536;
        }
        size_t fractionalLength = std::strlen(fractionalDigits);
        while (fractionalLength > 0 &&
            fractionalDigits[fractionalLength - 1] == '0')
        {
            fractionalDigits[--fractionalLength] = '\0';
        }

        if (negative)
        {
            os << '-';
        }
        os << (whole < 0 ? -whole : whole);
        if (fractionalLength > 0)
        {
            os << '.' << fractionalDigits;
        }
        return os << " ns";
    }
    if (val.Schema()->DataFormat() == DataFormatIgmpV3Records)
    {
        return os << FormatIgmpV3Records(val);
    }

    switch (val.Schema()->DataType())
    {
    case DataTypeInteger:
        if (val.Schema()->DataFormat() == DataFormatDec)
        {
            os << std::dec << val.ToS32();
        }
        else
        {
            uint32_t byteWidth = (val.Schema()->BitCount() + 7) / 8;
            os << "0x" << std::setfill('0') << std::setw(byteWidth * 2)
               << std::hex << val.ToS32();
        }
        break;

    case DataTypeUnsigned:
        if (val.Schema()->DataFormat() == DataFormatDec)
        {
            os << std::dec << val.ToU64();
        }
        else if (val.Schema()->DataFormat() == DataFormatMplsLabel)
        {
            MplsLabel mplsLabel(val.ToU32());
            os << mplsLabel;
        }
        else
        {
            uint32_t byteWidth = (val.BitCount() + 7) / 8;
            os << "0x" << std::setfill('0') << std::setw(byteWidth * 2)
               << std::hex << val.ToU64();
        }
        break;
    case DataTypeMacAddr:
    {
        os << val.ToMacAddress();
    }
    break;
    case DataTypeIpv4Addr:
    {
        os << val.ToIPv4Address();
    }
    break;
    case DataTypeIpv6Addr:
    {
        os << val.ToIPv6Address();
    }
    break;
    case DataTypeByteArray:
    {
        std::vector<uint8_t> bytes((val.m_bitCount + 7) / 8, 0);
        if (!bytes.empty())
        {
            val.ToByteArray(bytes.data(), 0);
        }
        HexDump(bytes.data(), static_cast<uint32_t>(bytes.size()), os);
    }
    break;

    default:
        os << "<unknown type>";
        break;
    };

    return os;
}

constexpr std::string_view DataTypeToString(DataType_t dataType)
{
    switch (dataType)
    {
    case DataTypeInteger:
        return "integer";
        break;
    case DataTypeUnsigned:
        return "unsigned";
        break;
    case DataTypeMacAddr:
        return "mac-address";
        break;
    case DataTypeIpv4Addr:
        return "ipv4-address";
        break;
    case DataTypeIpv6Addr:
        return "ipv6-address";
        break;
    case DataTypeByteArray:
        return "bytearray";
        break;
    default:
        return "unknown";
    }
}

DataType_t DataTypeFromString(const std::string &str)
{
    if (str == "integer" || str == "signed")
    {
        return DataTypeInteger;
    }
    else if (str == "unsigned")
    {
        return DataTypeUnsigned;
    }
    else if (str == "mac-address")
    {
        return DataTypeMacAddr;
    }
    else if (str == "ipv4-address")
    {
        return DataTypeIpv4Addr;
    }
    else if (str == "ipv6-address")
    {
        return DataTypeIpv6Addr;
    }
    else if (str == "bytearray")
    {
        return DataTypeByteArray;
    }
    else
    {
        return DataTypeUnknown;
    }
}

constexpr std::string_view DataFormatToString(DataFormat_t dataFormat)
{
    switch (dataFormat)
    {
    case DataFormatHidden:
        return "hidden";
        break;
    case DataFormatDec:
        return "dec";
        break;
    case DataFormatMacAddr:
        return "mac-address";
        break;
    case DataFormatIpv4Addr:
        return "ipv4-address";
        break;
    case DataFormatIpv6Addr:
        return "ipv6-address";
        break;
    case DataFormatHex:
        return "hex";
        break;
    case DataFormatMplsLabel:
        return "mpls-label";
        break;
    case DataFormatPtpCorrection:
        return "ptp-correction";
        break;
    case DataFormatIgmpV3Records:
        return "igmpv3-records";
        break;
    default:
        return "unknown";
    }
}

DataFormat_t DataFormatFromString(const std::string &str)
{
    if (str == "hidden")
    {
        return DataFormatHidden;
    }
    else if (str == "dec")
    {
        return DataFormatDec;
    }
    else if (str == "mac-address")
    {
        return DataFormatMacAddr;
    }
    else if (str == "ipv4-address")
    {
        return DataFormatIpv4Addr;
    }
    else if (str == "ipv6-address")
    {
        return DataFormatIpv6Addr;
    }
    else if (str == "hex")
    {
        return DataFormatHex;
    }
    else if (str == "mpls-label")
    {
        return DataFormatMplsLabel;
    }
    else if (str == "ptp-correction")
    {
        return DataFormatPtpCorrection;
    }
    else if (str == "igmpv3-records")
    {
        return DataFormatIgmpV3Records;
    }
    else
    {
        return DataFormatUnknown;
    }
}

DataFormat_t DataTypeDefaultFormat(DataType_t dataType)
{
    switch (dataType)
    {
    case DataTypeInteger:
        return DataFormatDec;
        break;
    case DataTypeUnsigned:
        return DataFormatDec;
        break;
    case DataTypeMacAddr:
        return DataFormatMacAddr;
        break;
    case DataTypeIpv4Addr:
        return DataFormatIpv4Addr;
        break;
    case DataTypeIpv6Addr:
        return DataFormatIpv6Addr;
        break;
    case DataTypeByteArray:
        return DataFormatHex;
        break;
    default:
        return DataFormatHidden;
    }
}

bool PktDataValue::IsValid(void) const
{
    return m_isValid;
}

uint32_t PktDataValue::BitOffset(void) const
{
    return m_bitOffset;
}

uint32_t PktDataValue::BitCount(void) const
{
    return m_bitCount;
}
