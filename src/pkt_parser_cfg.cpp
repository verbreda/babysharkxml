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

#include "pkt_parser_cfg.h"

#include "common.h"
#include <algorithm>
#include <iostream>
#include <limits>
#include <string>

#include <tinyxml2.h>
using namespace tinyxml2;

PktParserCfg::PktParserCfg()
{
    Clear();
}

void PktParserCfg::SetStart(PktParserCfgNode *pStartNode)
{
    m_pStartNode = pStartNode;
}

PktParserCfgFormat *PktParserCfg::ParseFormat(XMLElement *pFormatNode)
{
    const char *formatName;

    if (XML_SUCCESS != pFormatNode->QueryStringAttribute("name", &formatName))
    {
        std::cerr << "Format node missing name attribute" << std::endl;
        return NULL;
    }

    // std::cout << "Parsing format " << std::string(formatName) << std::endl;

    PktParserCfgFormat *pFormat = new PktParserCfgFormat(formatName);

    PktParserCfgField *pPrevField = NULL;
    PktParserCfgDecision *pPrevDecision = NULL;

    XMLElement *pChildNode = pFormatNode->FirstChildElement();

    m_allNodes.push_back(pFormat);

    while (pChildNode)
    {
        if (strcasecmp(pChildNode->Name(), "field") == 0)
        {
            PktParserCfgField *pNewField = ParseField(pFormat, pChildNode);
            if (pNewField == NULL)
            {
                return NULL;
            }

            if ((pPrevField) && (pPrevField->NextString() == ""))
            {
                pPrevField->SetNextString(pNewField->FullName());
            }

            if ((pPrevDecision) && (pPrevDecision->FalseNextStr() == ""))
            {
                pPrevDecision->SetFalseNextStr(pNewField->FullName());
            }

            if (pFormat->Start() == NULL)
            {
                pFormat->SetStart(pNewField);
            }

            pPrevField = pNewField;
            pPrevDecision = NULL;

            m_allNodes.push_back(pNewField);
        }
        else if (strcasecmp(pChildNode->Name(), "decision") == 0)
        {
            PktParserCfgDecision *pNewDecision =
                ParseDecision(pFormat, pChildNode);
            if (pNewDecision == NULL)
            {
                return NULL;
            }

            if ((pPrevField) && (pPrevField->NextString() == ""))
            {
                pPrevField->SetNextString(pNewDecision->FullName());
            }

            if ((pPrevDecision) && (pPrevDecision->FalseNextStr() == ""))
            {
                pPrevDecision->SetFalseNextStr(pNewDecision->FullName());
            }

            if (pFormat->Start() == NULL)
            {
                pFormat->SetStart(pNewDecision);
            }

            pPrevField = NULL;
            pPrevDecision = pNewDecision;

            m_allNodes.push_back(pNewDecision);
        }
        else
        {
            std::cerr << "Error: invalid element type -- " << pChildNode->Name()
                      << std::endl;
            return NULL;
        }

        pChildNode = pChildNode->NextSiblingElement();
    }

    m_formats.push_back(pFormat);
    if (m_pStartNode == NULL)
    {
        m_pStartNode = pFormat;
    }

    return pFormat;
}

PktParserCfgField *PktParserCfg::ParseField(PktParserCfgFormat *pFormat,
    XMLElement *pNode)
{
    const char *nodeName = NULL;
    const char *nodeFormat = NULL;
    const char *nodeType = NULL;
    const char *nodeColor = NULL;
    unsigned int lengthBits = 0;
    unsigned int lengthBytes = 0;
    const char *nodeNext = NULL;
    const char *lengthField = NULL;
    const char *hashed = NULL;
    const char *defaultValue = NULL;

    PktParserCfgField *pNewField = NULL;

    nodeName = pNode->Attribute("name");
    if (!nodeName)
    {
        std::cerr << "ERROR: node missing name attribute" << std::endl;
        return NULL;
    }

    nodeType = pNode->Attribute("type");
    if (!nodeType)
    {
        std::cerr << std::string(pNode->Name())
                  << "ERROR: node missing type attribute" << std::endl;
        return NULL;
    }
    const DataType_t dataType = DataTypeFromString(nodeType);
    if (dataType == DataTypeUnknown)
    {
        std::cerr << "ERROR: unsupported field type " << nodeType
                  << " for field " << nodeName << std::endl;
        return nullptr;
    }

    nodeFormat = pNode->Attribute("format");
    if (!nodeFormat)
    {
        nodeFormat = "";
    }
    if (nodeFormat[0] != '\0' && std::string(nodeFormat) != "default" &&
        DataFormatFromString(nodeFormat) == DataFormatUnknown)
    {
        std::cerr << "ERROR: unsupported field format " << nodeFormat
                  << " for field " << nodeName << std::endl;
        return nullptr;
    }

    lengthField = pNode->Attribute("lengthField");
    if (lengthField != nullptr && lengthField[0] == '\0')
    {
        std::cerr << "ERROR: empty lengthField for field " << nodeName
                  << std::endl;
        return nullptr;
    }

    const bool hasLengthBytes = pNode->Attribute("lengthBytes") != nullptr;
    const bool hasLengthBits = pNode->Attribute("lengthBits") != nullptr;
    const uint32_t lengthModes = static_cast<uint32_t>(lengthField != nullptr) +
        static_cast<uint32_t>(hasLengthBytes) +
        static_cast<uint32_t>(hasLengthBits);
    if (lengthModes > 1)
    {
        std::cerr << "ERROR: field " << nodeName
                  << " specifies multiple length attributes" << std::endl;
        return nullptr;
    }

    if (lengthField != NULL)
    {
    }
    else if (XML_SUCCESS ==
        pNode->QueryUnsignedAttribute("lengthBytes", &lengthBytes))
    {
        if (lengthBytes > std::numeric_limits<uint32_t>::max() / 8)
        {
            std::cerr << "ERROR: lengthBytes is too large for field "
                      << nodeName << std::endl;
            return nullptr;
        }
        lengthBits = lengthBytes * 8;
    }
    else if (XML_SUCCESS ==
        pNode->QueryUnsignedAttribute("lengthBits", &lengthBits))
    {
    }
    else if (hasLengthBytes || hasLengthBits)
    {
        std::cerr << "ERROR: invalid length attribute for field " << nodeName
                  << std::endl;
        return nullptr;
    }
    else
    {
        std::cout
            << "WARNING: " << std::string(pNode->Name())
            << " node missing lengthBytes, lengthBits, or lengthField attribute"
            << std::endl
            << "Will default to remaining length of packet" << std::endl;
    }

    if (lengthField == nullptr &&
        lengthBits > ETH_MAX_PKT_LEN_B * 8u)
    {
        std::cerr << "ERROR: field " << nodeName
                  << " exceeds maximum packet size" << std::endl;
        return nullptr;
    }

    const bool hasExplicitLength =
        (lengthField != NULL) || hasLengthBytes || hasLengthBits;
    if (dataType != DataTypeByteArray)
    {
        if (lengthField != NULL)
        {
            std::cerr << "ERROR: field " << nodeName << " of type " << nodeType
                      << " cannot use lengthField; only bytearray fields may "
                         "have dynamic lengths"
                      << std::endl;
            return nullptr;
        }
        if (!hasExplicitLength)
        {
            std::cerr << "ERROR: field " << nodeName << " of type " << nodeType
                      << " requires lengthBytes or lengthBits" << std::endl;
            return nullptr;
        }

        uint32_t requiredBits = 0;
        switch (dataType)
        {
        case DataTypeMacAddr:
            requiredBits = MAC_ADDRESS_SIZE * 8;
            break;
        case DataTypeIpv4Addr:
            requiredBits = IPV4_ADDRESS_SIZE * 8;
            break;
        case DataTypeIpv6Addr:
            requiredBits = IPV6_ADDRESS_SIZE * 8;
            break;
        case DataTypeInteger:
            if ((lengthBits == 0) || (lengthBits > 32))
            {
                std::cerr << "ERROR: signed field " << nodeName
                          << " must be 1-32 bits wide" << std::endl;
                return nullptr;
            }
            break;
        case DataTypeUnsigned:
            if ((lengthBits == 0) || (lengthBits > 64))
            {
                std::cerr << "ERROR: unsigned field " << nodeName
                          << " must be 1-64 bits wide" << std::endl;
                return nullptr;
            }
            break;
        default:
            break;
        }

        if ((requiredBits != 0) && (lengthBits != requiredBits))
        {
            std::cerr << "ERROR: field " << nodeName << " of type " << nodeType
                      << " must be " << requiredBits << " bits wide, got "
                      << lengthBits << std::endl;
            return nullptr;
        }
    }

    hashed = pNode->Attribute("hash");
    bool isHashed = (hashed) ? stringToBool(std::string(hashed)) : false;

    // optional -- ignore error
    nodeNext = pNode->Attribute("next");

    std::string nodeNextString = "";
    if (nodeNext != NULL)
    {
        nodeNextString = std::string(nodeNext);
    }

    if (lengthField == NULL)
    {
        pNewField = new PktParserCfgField(pFormat,
            nodeName,
            nodeType,
            nodeFormat,
            isHashed,
            lengthBits,
            nodeNextString);
    }
    else
    {
        pNewField = new PktParserCfgField(pFormat,
            nodeName,
            nodeType,
            nodeFormat,
            isHashed,
            lengthField,
            nodeNextString);
    }

    defaultValue = pNode->Attribute("default");

    if (defaultValue)
    {
        if (!pNewField->SetDefaultValue(std::string(defaultValue)))
        {
            delete pNewField;
            return nullptr;
        }
    }

    nodeColor = pNode->Attribute("color");
    if (nodeColor)
    {
        Color_t color = StringToColor(std::string(nodeColor));
        pNewField->SetColor(color);
    }

    std::cout << "\tAdded field " << std::string(nodeName) << std::endl;

    return pNewField;
}

PktParserCfgDecision *PktParserCfg::ParseDecision(PktParserCfgFormat *pFormat,
    XMLElement *pNode)
{
    const char *nodeName = NULL;
    const char *compareFieldStr = NULL;
    const char *compareValueStr = NULL;
    const char *trueNext = NULL;
    const char *falseNext = NULL;

    PktParserCfgDecision *pNewDecision = NULL;

    nodeName = pNode->Attribute("name");
    if (!nodeName)
    {
        std::cerr << "ERROR: node missing name attribute" << std::endl;
        return NULL;
    }

    compareFieldStr = pNode->Attribute("compareField");
    compareValueStr = pNode->Attribute("compareValue");
    if (compareFieldStr == nullptr || compareValueStr == nullptr)
    {
        std::cerr << "ERROR: decision node requires compareField and "
                     "compareValue attributes"
                  << std::endl;
        return nullptr;
    }

    trueNext = pNode->Attribute("trueNext");
    std::string trueNextString = "";
    if (trueNext != NULL)
    {
        trueNextString = std::string(trueNext);
    }

    falseNext = pNode->Attribute("falseNext");
    std::string falseNextString = "";
    if (falseNext != NULL)
    {
        falseNextString = std::string(falseNext);
    }

    pNewDecision = new PktParserCfgDecision(pFormat,
        std::string(nodeName),
        std::string(compareFieldStr),
        std::string(compareValueStr),
        trueNextString,
        falseNextString);

    std::cout << "\tAdded decision " << std::string(nodeName) << std::endl;

    return pNewDecision;
}

int PktParserCfg::LoadFile(const std::string &filePath)
{
    std::cout << "Loading config from " << filePath << std::endl;

    XMLDocument doc;
    XMLError xmlResult = doc.LoadFile(filePath.c_str());
    if (xmlResult != XML_SUCCESS)
    {
        doc.PrintError();
        return -1;
    }

    XMLElement *pFormatNode = doc.FirstChildElement("format");

    // For each format
    while (pFormatNode)
    {
        PktParserCfgFormat *pFormat = ParseFormat(pFormatNode);
        if (pFormat == NULL)
        {
            return -1;
        }

        pFormatNode = pFormatNode->NextSiblingElement("format");
    }

    return 0;
}

int PktParserCfg::ProcessConfig(void)
{
    std::cout << "Processing config..." << std::endl;

    for (PktParserCfgNode *pNode: m_allNodes)
    {
        std::cout << "\t" << pNode->FullName() << std::endl;

        if ([[maybe_unused]] PktParserCfgFormat *pFormat =
                dynamic_cast<PktParserCfgFormat *>(pNode))
        {
            // No processing needed
        }
        else if (PktParserCfgField *pFieldPtr =
                     dynamic_cast<PktParserCfgField *>(pNode))
        {
            if (pFieldPtr->NextString() == "DONE")
            {
                pFieldPtr->SetNext(NULL);
            }
            else if (pFieldPtr->NextString() != "")
            {
                PktParserCfgNode *pNextNode =
                    FindMutableNodeByName(pFieldPtr->NextString());
                if (pNextNode)
                {
                    pFieldPtr->SetNext(pNextNode);
                    std::cout << "\t\tLinked next node to "
                              << pFieldPtr->NextString() << std::endl;
                }
                else
                {
                    std::cerr << "ERROR could not find field next node named "
                              << pFieldPtr->NextString() << std::endl;
                    return -1;
                }
            }
            else
            {
                pFieldPtr->SetNext(NULL);
                std::cout << "WARNING: field " << pFieldPtr->FullName()
                          << " has no implicit or explicit next node defined. "
                             "Processing will stop here"
                          << std::endl;
            }

            if (pFieldPtr->LengthString() != "")
            {
                // Make sure the node exists
                PktParserCfgNode *pLengthNode =
                    FindMutableNodeByName(pFieldPtr->LengthString());
                if (!pLengthNode)
                {
                    std::cerr << "ERROR could not find length node named "
                              << pFieldPtr->LengthString() << std::endl;
                    return -1;
                }

                PktParserCfgField *pLengthField =
                    dynamic_cast<PktParserCfgField *>(pLengthNode);
                if (pLengthField == nullptr ||
                    pLengthField->DataType() != DataTypeUnsigned)
                {
                    std::cerr << "ERROR length node "
                              << pFieldPtr->LengthString()
                              << " must be an unsigned field" << std::endl;
                    return -1;
                }

                pFieldPtr->SetLengthNode(pLengthNode);
            }
        }
        else if (PktParserCfgDecision *pDecisionPtr =
                     dynamic_cast<PktParserCfgDecision *>(pNode))
        {
            if (pDecisionPtr->TrueNextStr() == "DONE")
            {
                pDecisionPtr->SetTrueNext(NULL);
            }
            else if (pDecisionPtr->TrueNextStr() != "")
            {
                PktParserCfgNode *pTrueNextNode =
                    FindMutableNodeByName(pDecisionPtr->TrueNextStr());
                if (pTrueNextNode)
                {
                    pDecisionPtr->SetTrueNext(pTrueNextNode);
                    std::cout << "\t\tLinked true next node to "
                              << pDecisionPtr->TrueNextStr() << std::endl;
                }
                else
                {
                    std::cerr
                        << "ERROR could not find decision true next node named "
                        << pDecisionPtr->TrueNextStr() << std::endl;
                    return -1;
                }
            }
            else
            {
                std::cout << "WARNING: decision " << pDecisionPtr->FullName()
                          << " has no true next node defined. Processing will "
                             "stop here."
                          << std::endl;
            }

            if (pDecisionPtr->FalseNextStr() == "DONE")
            {
                pDecisionPtr->SetFalseNext(NULL);
            }
            else if (pDecisionPtr->FalseNextStr() != "")
            {
                PktParserCfgNode *pFalseNextNode =
                    FindMutableNodeByName(pDecisionPtr->FalseNextStr());
                if (pFalseNextNode)
                {
                    pDecisionPtr->SetFalseNext(pFalseNextNode);
                    std::cout << "\t\tLinked false next node to "
                              << pDecisionPtr->FalseNextStr() << std::endl;
                }
                else
                {
                    std::cerr << "ERROR could not find decision false next "
                                 "node named "
                              << pDecisionPtr->FalseNextStr() << std::endl;
                    return -1;
                }
            }
            else
            {
                std::cout << "WARNING: decision " << pDecisionPtr->FullName()
                          << " has no implicit or explicit false next node "
                             "defined. Processing will stop here."
                          << std::endl;
            }

            if (pDecisionPtr->CompareFieldStr() != "")
            {
                PktParserCfgField *pFieldPtr =
                    dynamic_cast<PktParserCfgField *>(
                        FindMutableNodeByName(
                            pDecisionPtr->CompareFieldStr()));
                if (!pFieldPtr)
                {
                    std::cerr << "ERROR could not find decision compare field "
                                 "node named "
                              << pDecisionPtr->CompareFieldStr() << std::endl;
                    return -1;
                }

                PktDataValue compareValue(pFieldPtr->Schema());

                if (0 !=
                    compareValue.FromString(pDecisionPtr->CompareValueStr()))
                {
                    std::cerr << "ERROR: could not parse compare value "
                              << pDecisionPtr->CompareValueStr()
                              << " for decision " << pDecisionPtr->FullName()
                              << std::endl;
                    return -1;
                }

                pDecisionPtr->SetCompareValue(compareValue);
            }
            else
            {
                std::cout << "WARNING: decision " << pDecisionPtr->FullName()
                          << " has no compare field defined." << std::endl;
                return -1;
            }
        }
    }

    m_pStartNode = FindMutableNodeByName("eth.dst-mac");
    if (m_pStartNode == nullptr)
    {
        std::cerr << "ERROR: parser config has no eth.dst-mac start field"
                  << std::endl;
        return -1;
    }

    return 0;
}

PktParserCfgNode *PktParserCfg::FindMutableNodeByName(
    const std::string &name)
{
    for (PktParserCfgNode *pNode: m_allNodes)
    {
        std::string cmp1 = name;
        std::string cmp2 = pNode->FullName();

        removeSubscripts(cmp1);
        removeSubscripts(cmp2);

        if (cmp1 == cmp2)
        {
            return pNode;
        }
    }

    return NULL;
}

const PktParserCfgField *PktParserCfg::FindFieldByName(
    const std::string &name) const
{
    for (const PktParserCfgNode *pNode: m_allNodes)
    {
        if (const PktParserCfgField *pField =
                dynamic_cast<const PktParserCfgField *>(pNode))
        {
            std::string cmp1 = name;
            std::string cmp2 = pField->FullName();

            removeSubscripts(cmp1);
            removeSubscripts(cmp2);

            if (cmp1 == cmp2)
            {
                return pField;
            }
        }
    }

    return NULL;
}

const PktParserCfgNode *PktParserCfg::FindNodeByName(
    const std::string &name) const
{
    for (const PktParserCfgNode *pNode: m_allNodes)
    {
        std::string cmp1 = name;
        std::string cmp2 = pNode->FullName();

        removeSubscripts(cmp1);
        removeSubscripts(cmp2);

        if (cmp1 == cmp2)
        {
            return pNode;
        }
    }

    return NULL;
}

std::vector<std::string> PktParserCfg::FieldNames() const
{
    std::vector<std::string> names;
    for (const PktParserCfgNode *pNode: m_allNodes)
    {
        if (const auto *pField =
                dynamic_cast<const PktParserCfgField *>(pNode))
        {
            names.push_back(pField->FullName());
        }
    }
    return names;
}

void PktParserCfg::Clear(void)
{

    for (PktParserCfgNode *it: m_allNodes)
    {
        delete it;
    }
    m_allNodes.clear();

    m_formats.clear();
    m_pStartNode = NULL;
}

void PktParserCfg::Swap(PktParserCfg &other) noexcept
{
    using std::swap;
    swap(m_pStartNode, other.m_pStartNode);
    m_formats.swap(other.m_formats);
    m_allNodes.swap(other.m_allNodes);
}

PktParserCfg::~PktParserCfg()
{
    Clear();
}
