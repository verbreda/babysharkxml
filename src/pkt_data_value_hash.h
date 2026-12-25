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
 *all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 ******************************************************************************/

#if !defined(PKT_DATA_VALUE_HASH_H)
#define PKT_DATA_VALUE_HASH_H

#include "ipv4_address.h"
#include "ipv6_address.h"
#include "mac_address.h"
#include "pkt_data_value.h"
#include "pkt_parser_cfg_field.h"

#include <cstdint>
#include <vector>

namespace std
{
template <> struct hash<PktDataValue>
{
    std::size_t operator()(const PktDataValue &v) const noexcept
    {
        size_t h = std::hash<uint32_t>{}(v.Schema().bitCount);

        // This specialization is noexcept, so every accessor that can throw on
        // a malformed or oversized field must be contained here. Returning the
        // partial hash is preferable to std::terminate on the capture thread.
        try
        {
            switch (v.Schema().dataType)
            {
            case DataTypeInteger:
                hash_combine(h, v.ToS32());
                break;
            case DataTypeUnsigned:
                if (v.BitCount() <= 64)
                {
                    hash_combine(h, v.ToU64());
                }
                break;
            case DataTypeMacAddr:
                hash_combine(h, v.ToMacAddress());
                break;
            case DataTypeIpv4Addr:
                hash_combine(h, v.ToIPv4Address());
                break;
            case DataTypeIpv6Addr:
                hash_combine(h, v.ToIPv6Address());
                break;
            case DataTypeByteArray:
            {
                const uint32_t byteCount = (v.BitCount() + 7) / 8;
                if (byteCount <= ETH_MAX_PKT_LEN_B)
                {
                    std::vector<uint8_t> bytes(byteCount, 0);
                    if (byteCount > 0)
                    {
                        v.ToByteArray(bytes.data(), 0);
                    }
                    for (uint8_t byte: bytes)
                    {
                        hash_combine(h, byte);
                    }
                }
                break;
            }
            default:
                break;
            }
        }
        catch (...)
        {
            // Keep the noexcept contract: hash whatever parts succeeded.
        }

        return h;
    }
};

template <> struct hash<MACAddress>
{
    std::size_t operator()(const MACAddress &v) const noexcept
    {

        uint8_t byteArray[MAC_ADDRESS_SIZE];
        v.ToByteArray(byteArray);
        size_t h = std::hash<uint8_t>{}(byteArray[0]);

        for (uint32_t i = 1; i < MAC_ADDRESS_SIZE; i++)
        {
            hash_combine(h, byteArray[i]);
        }

        return h;
    }
};

template <> struct hash<IPv4Address>
{
    std::size_t operator()(const IPv4Address &v) const noexcept
    {

        uint8_t byteArray[IPV4_ADDRESS_SIZE];
        v.ToByteArray(byteArray);
        size_t h = std::hash<uint8_t>{}(byteArray[0]);

        for (uint32_t i = 1; i < IPV4_ADDRESS_SIZE; i++)
        {
            hash_combine(h, byteArray[i]);
        }

        return h;
    }
};

template <> struct hash<IPv6Address>
{
    std::size_t operator()(const IPv6Address &v) const noexcept
    {

        uint8_t byteArray[IPV6_ADDRESS_SIZE];
        v.ToByteArray(byteArray);
        size_t h = std::hash<uint8_t>{}(byteArray[0]);

        for (uint32_t i = 1; i < IPV6_ADDRESS_SIZE; i++)
        {
            hash_combine(h, byteArray[i]);
        }

        return h;
    }
};
} // namespace std

#endif // PKT_DATA_VALUE_HASH_H
