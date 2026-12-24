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

#include "pkt_builder.h"
#include "pkt_data.h"
#include "pkt_parser.h"
#include <cstring>
#include <iomanip>

static bool HasDataForNode(const PktData *pData, const PktParserCfgNode *pNode)
{

    while (pNode != NULL)
    {
        if (const PktParserCfgFormat *pFormat =
                dynamic_cast<const PktParserCfgFormat *>(pNode))
        {
            pNode = pFormat->Start();
        }
        else if (const PktParserCfgField *pFieldPtr =
                     dynamic_cast<const PktParserCfgField *>(pNode))
        {
            if (pData->count(pFieldPtr->FullName()) > 0)
            {
                return true;
            }
            else
            {
                PktDataValue value = pFieldPtr->DefaultValue();
                if (!value.IsValid())
                {
                    return false;
                }
            }

            pNode = pFieldPtr->Next();
        }
        else if (const PktParserCfgDecision *pDecisionPtr =
                     dynamic_cast<const PktParserCfgDecision *>(pNode))
        {
            // for a decision node, if either branch has data return true
            if (HasDataForNode(pData, pDecisionPtr->TrueNext()))
            {
                return true;
            }
            if (HasDataForNode(pData, pDecisionPtr->FalseNext()))
            {
                return true;
            }
            return false;
        }
        else
        {
            return false;
        }
    }

    return false;
}

void AutoFill(const PktParserCfg *pParser, PktData *pData)
{
    if ((pData->count("udp.length") == 0) && (pData->count("udp.payload") > 0))
    {
        PktDataValue udpPayloadVal = pData->at("udp.payload");

        const PktParserCfgField *pField =
            pParser->FindFieldByName("udp.length");
        if (pField == NULL)
        {
            std::cerr << "ERROR: could not find udp.length field in parser cfg"
                      << std::endl;
            return;
        }

        uint32_t udpPayloadSizeB = udpPayloadVal.BitCount() / 8;
        PktDataValue udpLengthVal(pField->Schema(), udpPayloadSizeB + 8);
        pData->insert(udpLengthVal);
    }

    if ((pData->count("ipv4.total-length") == 0) &&
        (pData->count("udp.length") > 0))
    {
        PktDataValue udpLengthVal = pData->at("udp.length");

        const PktParserCfgField *pField =
            pParser->FindFieldByName("ipv4.total-length");
        if (pField == NULL)
        {
            std::cerr
                << "ERROR: could not find ipv4.total-length field in parser cfg"
                << std::endl;
            return;
        }

        PktDataValue ipIhlVal;
        if (pData->count("ipv4.ihl") > 0)
        {
            ipIhlVal = pData->at("ipv4.ihl");
        }
        else
        {
            const PktParserCfgField *pIhlField =
                pParser->FindFieldByName("ipv4.ihl");
            if (pIhlField == NULL)
            {
                std::cerr
                    << "ERROR: could not find ipv4.ihl field in parser cfg"
                    << std::endl;
                return;
            }
            ipIhlVal = pIhlField->DefaultValue();
        }

        uint32_t ipHeaderLengthB = ipIhlVal.ToU32() * 4;
        uint32_t udpLengthB = udpLengthVal.ToU32();
        uint32_t ipTotalLengthB = ipHeaderLengthB + udpLengthB;
        PktDataValue ipTotalLengthVal(pField->Schema(), ipTotalLengthB);
        pData->insert(ipTotalLengthVal);
    }
}

const PktParserCfgNode *PktBuilder::BuildFormatNode(
    const PktParserCfgNode *pNode)
{
    const PktParserCfgNode *pNextNode = NULL;

    const PktParserCfgFormat *pFormatNode =
        dynamic_cast<const PktParserCfgFormat *>(pNode);
    if (pFormatNode != NULL)
    {
        std::cout << "Building format " << pFormatNode->Name() << std::endl;
        pNextNode = pFormatNode->Start();
    }
    else
    {
        std::cerr << "ERROR: converted node to format type: "
                  << pNode->FullName() << std::endl;
    }
    return pNextNode;
}

const PktParserCfgNode *PktBuilder::BuildDecisionNode(
    const PktParserCfgNode *pNode,
    const PktData *pData,
    PktParseContext &context)
{
    const PktParserCfgNode *pNextNode = NULL;

    const PktParserCfgDecision *pDecisionNode =
        dynamic_cast<const PktParserCfgDecision *>(pNode);
    if (pDecisionNode != NULL)
    {
        std::cout << "Building decision " << pDecisionNode->Name() << std::endl;

        std::string cmpName = pDecisionNode->CompareFieldStr();
        if (cmpName == "")
        {
            std::cerr << "Invalid compare field" << std::endl;
        }
        else
        {
            const int index = context.NextIndex(pDecisionNode);
            if (index > 0)
            {
                cmpName += "[" + std::to_string(index) + "]";
            }

            if (pData->count(cmpName) == 0)
            {
                std::cerr << "ERROR: missing compare field " << cmpName
                          << std::endl;
                return NULL;
            }

            const PktDataValue &val = pData->at(cmpName);

            if (val == pDecisionNode->CompareValue())
            {
                pNextNode = pDecisionNode->TrueNext();
            }
            else
            {
                pNextNode = pDecisionNode->FalseNext();
            }
        }
    }
    else
    {
        std::cerr << "ERROR: converted node to decision type: "
                  << pNode->FullName() << std::endl;
    }
    return pNextNode;
}

const PktParserCfgNode *PktBuilder::BuildFieldNode(
    const PktParserCfgNode *pNode,
    const PktData *pData,
    PktParseContext &context)
{
    const PktParserCfgNode *pNextNode = NULL;

    const PktParserCfgField *pFieldNode =
        dynamic_cast<const PktParserCfgField *>(pNode);
    if (pFieldNode != NULL)
    {
        std::string fieldName = pFieldNode->FullName();
        const int index = context.NextIndex(pFieldNode);
        if (index > 0)
        {
            fieldName += "[" + std::to_string(index) + "]";
        }

        std::cout << "Building field " << fieldName << std::endl;

        PktDataValue value;
        if (pData->count(fieldName) > 0)
        {
            value = pData->at(fieldName);
        }
        else
        {
            value = pFieldNode->DefaultValue();
        }

        if (value.IsValid())
        {
            m_pktLengthBits = value.ToByteArray(m_pktBuffer, m_pktLengthBits);
        }
        else
        {
            std::cerr << "WARNING: no value for field "
                      << pFieldNode->FullName()
                      << " and no default value defined" << std::endl;
        }
        pNextNode = pFieldNode->Next();
    }
    else
    {
        std::cerr << "ERROR: converted node to field type: "
                  << pNode->FullName() << std::endl;
    }
    return pNextNode;
}

void PktBuilder::BuildPacket(const PktParserCfg *pParser, PktData *pData)
{
    if ((pParser == nullptr) || (pData == nullptr))
    {
        return;
    }

    m_pktLengthBits = 0;
    std::memset(m_pktBuffer, 0, sizeof(m_pktBuffer));

    AutoFill(pParser, pData);

    PktParseContext context;
    const PktParserCfgNode *pNode = pParser->Start();
    uint32_t steps = 0;

    while (pNode != NULL)
    {
        if (++steps > 100000)
        {
            std::cerr << "ERROR: builder configuration did not terminate"
                      << std::endl;
            m_pktLengthBits = 0;
            return;
        }

        switch (pNode->NodeType())
        {
        case PktParserCfgNodeTypeFormat:
            pNode = BuildFormatNode(pNode);
            break;

        case PktParserCfgNodeTypeDecision:
            pNode = BuildDecisionNode(pNode, pData, context);
            break;

        case PktParserCfgNodeTypeField:
            pNode = BuildFieldNode(pNode, pData, context);
            break;

        default:
            pNode = NULL;
            break;
        }
    }
}

PktBuilder::PktBuilder() : m_pktBuffer{}, m_pktLengthBits(0)
{
}

std::ostream &operator<<(std::ostream &os, const PktBuilder &pktBuilder)
{
    os << "Packet length: " << pktBuilder.m_pktLengthBits << std::endl;
    os << "Packet data: " << std::endl;

    HexDump(pktBuilder.m_pktBuffer, (pktBuilder.m_pktLengthBits + 7) / 8, os);

    return os;
}
