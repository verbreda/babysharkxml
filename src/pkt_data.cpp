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

#include "pkt_data.h"
#include "pkt_data_value_hash.h"
#include <cstring>
#include <iomanip>
#include <iostream>
#include <memory>
#include <mutex>
#include <pkt_parser_cfg_field.h>
#include <regex>
#include <stdexcept>
#include <unordered_map>
#include <variant>

namespace
{
// View-config regexes are compiled once and shared between draws. A null entry
// records an invalid pattern so it is not retried (and cannot throw) later.
std::mutex g_fieldPatternMutex;
std::unordered_map<std::string, std::shared_ptr<const std::regex>> g_fieldPatterns;

std::shared_ptr<const std::regex> LookupFieldPattern(const std::string &pattern)
{
    {
        std::lock_guard<std::mutex> lock(g_fieldPatternMutex);
        auto it = g_fieldPatterns.find(pattern);
        if (it != g_fieldPatterns.end())
        {
            return it->second;
        }
    }

    std::shared_ptr<const std::regex> compiled;
    try
    {
        compiled = std::make_shared<const std::regex>(pattern,
            std::regex::ECMAScript);
    }
    catch (const std::regex_error &)
    {
        compiled = nullptr;
    }

    std::lock_guard<std::mutex> lock(g_fieldPatternMutex);
    const auto result = g_fieldPatterns.emplace(pattern, compiled);
    return result.first->second;
}
} // namespace

void PktData::PrecompileFieldPattern(const std::string &pattern)
{
    (void)LookupFieldPattern(pattern);
}

PktData::PktData()
{
    m_srcPort = 0;
    m_hash = 0;
    m_rawPktLenB = 0;
}

PktData::PktData(uint32_t srcPortIdx,
    const uint8_t *pRawPkt,
    uint32_t rawPktLenB)
{
    m_srcPort = srcPortIdx;
    m_hash = 0;
    m_rawPktLenB = 0;
    SetRawPktData(pRawPkt, rawPktLenB);
}

void PktData::SetRawPktData(const uint8_t *pRawPkt, uint32_t rawPktLenB)
{
    if (rawPktLenB > 0 && pRawPkt == nullptr)
    {
        throw std::invalid_argument("Cannot copy a non-empty null packet");
    }

    m_rawPkt = std::make_shared<std::vector<uint8_t>>();
    if (rawPktLenB > 0)
    {
        m_rawPkt->assign(pRawPkt, pRawPkt + rawPktLenB);
    }
    m_rawPktLenB = rawPktLenB;
}

PktData::~PktData()
{
    Clear();
}

const uint8_t *PktData::RawPkt(void) const
{
    return m_rawPkt && !m_rawPkt->empty() ? m_rawPkt->data() : nullptr;
}

std::shared_ptr<const std::vector<uint8_t>> PktData::RawPktShared(void) const
{
    return m_rawPkt;
}

uint32_t PktData::RawPktLengthB(void) const
{
    return m_rawPktLenB;
}

void PktData::Clear(void)
{
    PktDataMap::clear();
    m_rawPkt.reset();

    m_hash = 0;
    m_rawPktLenB = 0;
}

bool PktData::HasField(const std::string &key) const
{
    if (count(key) > 0)
    {
        return true;
    }

    // Support lookups by base name when repeated fields were stored as key[1], key[2], ...
    return count(key + "[1]") > 0;
}

const PktDataValue &PktData::FieldAt(const std::string &key) const
{
    auto it = find(key);
    if (it != end())
    {
        // Return the latest value for this base name if indexed duplicates exist.
        std::string indexedKey = key + "[1]";
        auto indexedIt = find(indexedKey);
        if (indexedIt == end())
        {
            return it->second;
        }

        uint32_t idx = 1;
        auto latest = indexedIt;
        while (true)
        {
            ++idx;
            indexedKey = key + "[" + std::to_string(idx) + "]";
            indexedIt = find(indexedKey);
            if (indexedIt == end())
            {
                return latest->second;
            }
            latest = indexedIt;
        }
    }

    // Allow direct lookup of an indexed key.
    const auto direct = find(key);
    if (direct != end())
    {
        return direct->second;
    }

    throw std::out_of_range("Field not found: " + key);
}

std::string PktData::StringAt(const std::string &key) const
{
    if (HasField(key))
    {
        return FieldAt(key).ToString();
    }

    if (key.find_first_of("*+?^$[](){}|\\") != std::string::npos)
    {
        // Look the pattern up in the load-time cache instead of compiling it
        // per cell. An invalid pattern is a non-match rather than a crash.
        const std::shared_ptr<const std::regex> pattern =
            LookupFieldPattern(key);
        if (pattern)
        {
            // Iterate fields in insertion order so competing patterns resolve
            // deterministically instead of depending on unordered_map order.
            for (size_t i = 0; i < size(); i++)
            {
                const std::string fieldKey = key_at(i);
                if (std::regex_match(fieldKey, *pattern))
                {
                    const auto found = find(fieldKey);
                    if (found != end())
                    {
                        return found->second.ToString();
                    }
                }
            }
        }
    }

    return "";
}

void PktData::insert(PktDataValue pktDataVal)
{
    const std::string baseKey = pktDataVal.Schema().fullName;
    std::string key = baseKey;

    if (count(key) > 0)
    {
        // Duplicate field: find the next free "name[n]" suffix. Only exact
        // matches (name or name[<n>]) count, so a field whose name is a prefix
        // of another is never renamed by mistake.
        uint32_t idx = 1;
        do
        {
            key = baseKey + '[' + std::to_string(idx) + ']';
            idx++;
        } while (count(key) > 0);
    }

    PktDataMap::insert(std::pair<std::string, PktDataValue>(key, pktDataVal));

    if (!pktDataVal.Schema().isHashed)
    {
        return;
    }

    if (baseKey == "udp.src-port" || baseKey == "udp.dst-port" ||
        baseKey == "tcp.src-port" || baseKey == "tcp.dst-port")
    {
        try
        {
            if (pktDataVal.Schema().bitCount <= 32)
            {
                const uint32_t port = pktDataVal.ToU32();
                if (port >= 49152)
                {
                    // ephemeral port, do not include in hash
                    return;
                }
            }
        }
        catch (const std::exception &)
        {
            // Non-numeric or malformed port field: hash it normally.
        }
    }

    std::hash_combine(m_hash, std::hash<PktDataValue>{}(pktDataVal));
}

std::string PktData::ToString(void)
{
    std::stringstream ss;
    ss << *this;
    return ss.str();
}

std::ostream &operator<<(std::ostream &os, const PktData &pktData)
{
    os << std::setfill('-') << std::setw(24) << "" << std::setfill(' ') << "  ";
    os << std::setfill('-') << std::setw(32) << "" << std::endl;

    os << std::setfill(' ');

    os << std::left << std::setw(24) << "Field" << "  ";
    os << std::left << std::setw(32) << "Value" << std::endl;

    os << std::setfill('-') << std::setw(24) << "" << std::setfill(' ') << "  ";
    os << std::setfill('-') << std::setw(32) << "" << std::endl;

    for (const auto &pair: pktData)
    {
        os << std::setfill(' ');
        os << std::left << std::setw(24) << pair.first << "  ";
        os << pair.second << std::endl;
    }

    os << std::setfill(' ');
    os << std::left << std::setw(24) << "Stream/flow hash" << "  ";
    os << std::hex << pktData.hash() << std::endl;

    return os;
}
