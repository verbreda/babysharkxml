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

#include "pkt_parser.h"
#include "pkt_data.h"
#include <iostream>
#include <limits>

std::unique_ptr<PktData> PktParser::ParsePkt(const PktParserCfg *pParserCfg,
    uint32_t srcPortIdx,
    const uint8_t *pPacket,
    uint32_t packetLen)
{
    if (pParserCfg == nullptr || packetLen > ETH_MAX_PKT_LEN_B ||
        (packetLen > 0 && pPacket == nullptr))
    {
        return nullptr;
    }

    auto pPktData = std::make_unique<PktData>(srcPortIdx, pPacket, packetLen);
    const PktParserCfgNode *pNode = pParserCfg->Start();
    uint64_t totalBitOffset = 0;
    const uint64_t packetBits = static_cast<uint64_t>(packetLen) * 8;
    uint32_t steps = 0;

    while (pNode != nullptr)
    {
        // Protect the capture thread against cyclic/malformed configuration
        // graphs while allowing repeated array fields in valid definitions.
        if (++steps > 100000)
        {
            std::cerr << "ERROR: parser configuration did not terminate"
                      << std::endl;
            return nullptr;
        }

        if (totalBitOffset > packetBits)
        {
            std::cerr << "ERROR: parser bit offset exceeded packet length"
                      << std::endl;
            return nullptr;
        }

        if (const auto *pFormat =
                dynamic_cast<const PktParserCfgFormat *>(pNode))
        {
            pNode = pFormat->Start();
        }
        else if (const auto *pField =
                     dynamic_cast<const PktParserCfgField *>(pNode))
        {
            uint32_t lengthBits = pField->BitCount();
            if (!pField->LengthString().empty())
            {
                if (!pPktData->HasField(pField->LengthString()) ||
                    pField->LengthNode() == nullptr ||
                    pField->LengthNode()->NodeType() !=
                        PktParserCfgNodeTypeField)
                {
                    std::cerr << "ERROR: invalid length field configuration for "
                              << pField->FullName() << std::endl;
                    return nullptr;
                }

                const auto *pLengthField = dynamic_cast<const PktParserCfgField *>(
                    pField->LengthNode());
                if (pLengthField == nullptr ||
                    pLengthField->DataType() != DataTypeUnsigned)
                {
                    std::cerr << "ERROR: length node is not an unsigned field"
                              << std::endl;
                    return nullptr;
                }

                uint32_t lengthValue = 0;
                try
                {
                    lengthValue =
                        pPktData->FieldAt(pField->LengthString()).ToU32();
                }
                catch (const std::exception &)
                {
                    std::cerr << "ERROR: invalid length value for field "
                              << pField->FullName() << std::endl;
                    return nullptr;
                }

                if (pField->LengthString() == "ipv4.ihl")
                {
                    if (lengthValue < 5)
                    {
                        std::cerr << "ERROR: IPv4 IHL is below its minimum"
                                  << std::endl;
                        return nullptr;
                    }
                    lengthBits = 32 * (lengthValue - 5);
                }
                else if (pField->LengthString() == "udp.length")
                {
                    if (lengthValue < 8)
                    {
                        std::cerr << "ERROR: UDP length is below its header size"
                                  << std::endl;
                        return nullptr;
                    }
                    lengthBits = 8 * (lengthValue - 8);
                }
                else
                {
                    if (lengthValue > std::numeric_limits<uint32_t>::max() / 8)
                    {
                        return nullptr;
                    }
                    lengthBits = 8 * lengthValue;
                }
            }
            else if (lengthBits == 0)
            {
                const uint64_t remainingBits = packetBits - totalBitOffset;
                if (remainingBits > std::numeric_limits<uint32_t>::max())
                {
                    return nullptr;
                }
                lengthBits = static_cast<uint32_t>(remainingBits);
            }

            if (static_cast<uint64_t>(lengthBits) >
                packetBits - totalBitOffset)
            {
                std::cerr << "ERROR: field " << pField->FullName()
                          << " extends past packet length" << std::endl;
                return nullptr;
            }

            PktDataValue value(pField->Schema(),
                pPktData->RawPktShared(),
                static_cast<uint32_t>(totalBitOffset),
                lengthBits);
            pPktData->insert(value);
            totalBitOffset += lengthBits;
            pNode = pField->Next();
        }
        else if (const auto *pDecision =
                     dynamic_cast<const PktParserCfgDecision *>(pNode))
        {
            if (pDecision->CompareFieldStr().empty() ||
                !pPktData->HasField(pDecision->CompareFieldStr()))
            {
                std::cerr << "ERROR: decision compare field is missing"
                          << std::endl;
                return nullptr;
            }

            const PktDataValue &value =
                pPktData->FieldAt(pDecision->CompareFieldStr());
            pNode = (value == pDecision->CompareValue()) ?
                pDecision->TrueNext() : pDecision->FalseNext();
        }
        else
        {
            std::cerr << "ERROR: unknown parser node type" << std::endl;
            return nullptr;
        }
    }

    return pPktData;
}
