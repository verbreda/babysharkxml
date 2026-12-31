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
#include "logstore.h"
#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <limits>
#include <string>

#include <tinyxml2.h>
using namespace tinyxml2;

namespace
{

// Declarative units for dynamic (lengthField) fields. A unit maps a raw
// length count to its size in bits; the default is one byte per count.
int LengthUnitBitsFromString(const std::string &unit)
{
    if (unit == "bytes")
    {
        return 8;
    }
    if (unit == "words32")
    {
        return 32;
    }
    return -1;
}

bool ParseLengthAdjust(const std::string &text, int32_t &out)
{
    errno = 0;
    char *pEnd = nullptr;
    const long value = std::strtol(text.c_str(), &pEnd, 10);
    if (errno != 0 || pEnd == text.c_str() || *pEnd != '\0' ||
        value < std::numeric_limits<int32_t>::min() ||
        value > std::numeric_limits<int32_t>::max())
    {
        return false;
    }
    out = static_cast<int32_t>(value);
    return true;
}

} // namespace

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
        LogError("parser") << "Format node missing name attribute";
        return NULL;
    }

    // LogDebug("parser") << "Parsing format " << std::string(formatName);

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
            LogError("parser")
                << "Error: invalid element type -- " << pChildNode->Name();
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
    const char *lengthUnit = NULL;
    const char *lengthAdjust = NULL;
    const char *hashed = NULL;
    const char *defaultValue = NULL;

    PktParserCfgField *pNewField = NULL;

    nodeName = pNode->Attribute("name");
    if (!nodeName)
    {
        LogError("parser") << "ERROR: node missing name attribute";
        return NULL;
    }

    nodeType = pNode->Attribute("type");
    if (!nodeType)
    {
        LogError("parser") << std::string(pNode->Name())
                           << "ERROR: node missing type attribute";
        return NULL;
    }
    const DataType_t dataType = DataTypeFromString(nodeType);
    if (dataType == DataTypeUnknown)
    {
        LogError("parser") << "ERROR: unsupported field type " << nodeType
                           << " for field " << nodeName;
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
        LogError("parser") << "ERROR: unsupported field format " << nodeFormat
                           << " for field " << nodeName;
        return nullptr;
    }

    lengthField = pNode->Attribute("lengthField");
    if (lengthField != nullptr && lengthField[0] == '\0')
    {
        LogError("parser")
            << "ERROR: empty lengthField for field " << nodeName;
        return nullptr;
    }

    lengthUnit = pNode->Attribute("lengthUnit");
    lengthAdjust = pNode->Attribute("lengthAdjust");
    if (lengthField == nullptr &&
        (lengthUnit != nullptr || lengthAdjust != nullptr))
    {
        LogError("parser")
            << "ERROR: field " << nodeName
            << " specifies lengthUnit or lengthAdjust without lengthField";
        return nullptr;
    }

    // Declarative length decoding: an optional named unit scales the
    // referenced length value and an optional signed adjustment is added
    // before scaling. Defaults preserve the plain "value in bytes" behavior.
    uint32_t lengthUnitBits = 8;
    int32_t lengthAdjustValue = 0;
    if (lengthField != nullptr)
    {
        if (lengthUnit != nullptr)
        {
            const int unitBits = LengthUnitBitsFromString(lengthUnit);
            if (unitBits < 0)
            {
                LogError("parser")
                    << "ERROR: unsupported lengthUnit " << lengthUnit
                    << " for field " << nodeName;
                return nullptr;
            }
            lengthUnitBits = static_cast<uint32_t>(unitBits);
        }

        if (lengthAdjust != nullptr &&
            !ParseLengthAdjust(lengthAdjust, lengthAdjustValue))
        {
            LogError("parser")
                << "ERROR: invalid lengthAdjust " << lengthAdjust
                << " for field " << nodeName;
            return nullptr;
        }
    }

    const bool hasLengthBytes = pNode->Attribute("lengthBytes") != nullptr;
    const bool hasLengthBits = pNode->Attribute("lengthBits") != nullptr;
    const uint32_t lengthModes = static_cast<uint32_t>(lengthField != nullptr) +
        static_cast<uint32_t>(hasLengthBytes) +
        static_cast<uint32_t>(hasLengthBits);
    if (lengthModes > 1)
    {
        LogError("parser")
            << "ERROR: field " << nodeName
            << " specifies multiple length attributes";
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
            LogError("parser")
                << "ERROR: lengthBytes is too large for field " << nodeName;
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
        LogError("parser")
            << "ERROR: invalid length attribute for field " << nodeName;
        return nullptr;
    }
    else
    {
        LogWarning("parser")
            << "WARNING: " << std::string(pNode->Name())
            << " node missing lengthBytes, lengthBits, or lengthField attribute; "
               "will default to remaining length of packet";
    }

    if (lengthField == nullptr &&
        lengthBits > ETH_MAX_PKT_LEN_B * 8u)
    {
        LogError("parser") << "ERROR: field " << nodeName
                           << " exceeds maximum packet size";
        return nullptr;
    }

    const bool hasExplicitLength =
        (lengthField != NULL) || hasLengthBytes || hasLengthBits;
    if (dataType != DataTypeByteArray)
    {
        if (lengthField != NULL)
        {
            LogError("parser")
                << "ERROR: field " << nodeName << " of type " << nodeType
                << " cannot use lengthField; only bytearray fields may "
                   "have dynamic lengths";
            return nullptr;
        }
        if (!hasExplicitLength)
        {
            LogError("parser")
                << "ERROR: field " << nodeName << " of type " << nodeType
                << " requires lengthBytes or lengthBits";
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
                LogError("parser")
                    << "ERROR: signed field " << nodeName
                    << " must be 1-32 bits wide";
                return nullptr;
            }
            break;
        case DataTypeUnsigned:
            if ((lengthBits == 0) || (lengthBits > 64))
            {
                LogError("parser")
                    << "ERROR: unsigned field " << nodeName
                    << " must be 1-64 bits wide";
                return nullptr;
            }
            break;
        default:
            break;
        }

        if ((requiredBits != 0) && (lengthBits != requiredBits))
        {
            LogError("parser") << "ERROR: field " << nodeName << " of type "
                               << nodeType << " must be " << requiredBits
                               << " bits wide, got " << lengthBits;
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

    pNewField->SetLengthUnitBits(lengthUnitBits);
    pNewField->SetLengthAdjust(lengthAdjustValue);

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

    LogDebug("parser") << "Added field " << std::string(nodeName);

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
        LogError("parser") << "ERROR: node missing name attribute";
        return NULL;
    }

    compareFieldStr = pNode->Attribute("compareField");
    compareValueStr = pNode->Attribute("compareValue");
    if (compareFieldStr == nullptr || compareValueStr == nullptr)
    {
        LogError("parser")
            << "ERROR: decision node requires compareField and "
               "compareValue attributes";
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

    LogDebug("parser") << "Added decision " << std::string(nodeName);

    return pNewDecision;
}

int PktParserCfg::LoadFile(const std::string &filePath)
{
    LogInfo("parser") << "Loading config from " << filePath;

    XMLDocument doc;
    XMLError xmlResult = doc.LoadFile(filePath.c_str());
    if (xmlResult != XML_SUCCESS)
    {
        LogError("parser") << doc.ErrorStr();
        return -1;
    }

    XMLElement *pRoot = doc.RootElement();
    if (pRoot == nullptr)
    {
        return 0;
    }

    XMLElement *pFormatNode = nullptr;
    if (std::string(pRoot->Name()) == "format")
    {
        pFormatNode = pRoot;
    }
    else
    {
        // Support a single wrapper root (e.g. <formats>) containing one or
        // more <format> elements so config files remain well-formed XML.
        pFormatNode = pRoot->FirstChildElement("format");
    }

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
    LogInfo("parser") << "Processing config...";

    for (PktParserCfgNode *pNode: m_allNodes)
    {
        LogDebug("parser") << pNode->FullName();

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
                    LogDebug("parser")
                        << "Linked next node to " << pFieldPtr->NextString();
                }
                else
                {
                    LogError("parser")
                        << "ERROR could not find field next node named "
                        << pFieldPtr->NextString();
                    return -1;
                }
            }
            else
            {
                pFieldPtr->SetNext(NULL);
                LogWarning("parser")
                    << "WARNING: field " << pFieldPtr->FullName()
                    << " has no implicit or explicit next node defined. "
                       "Processing will stop here";
            }

            if (pFieldPtr->LengthString() != "")
            {
                // Make sure the node exists
                PktParserCfgNode *pLengthNode =
                    FindMutableNodeByName(pFieldPtr->LengthString());
                if (!pLengthNode)
                {
                    LogError("parser")
                        << "ERROR could not find length node named "
                        << pFieldPtr->LengthString();
                    return -1;
                }

                PktParserCfgField *pLengthField =
                    dynamic_cast<PktParserCfgField *>(pLengthNode);
                if (pLengthField == nullptr ||
                    pLengthField->DataType() != DataTypeUnsigned)
                {
                    LogError("parser") << "ERROR length node "
                                       << pFieldPtr->LengthString()
                                       << " must be an unsigned field";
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
                    LogDebug("parser")
                        << "Linked true next node to "
                        << pDecisionPtr->TrueNextStr();
                }
                else
                {
                    LogError("parser")
                        << "ERROR could not find decision true next node named "
                        << pDecisionPtr->TrueNextStr();
                    return -1;
                }
            }
            else
            {
                LogWarning("parser")
                    << "WARNING: decision " << pDecisionPtr->FullName()
                    << " has no true next node defined. Processing will "
                       "stop here.";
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
                    LogDebug("parser")
                        << "Linked false next node to "
                        << pDecisionPtr->FalseNextStr();
                }
                else
                {
                    LogError("parser")
                        << "ERROR could not find decision false next node named "
                        << pDecisionPtr->FalseNextStr();
                    return -1;
                }
            }
            else
            {
                LogWarning("parser")
                    << "WARNING: decision " << pDecisionPtr->FullName()
                    << " has no implicit or explicit false next node defined. "
                       "Processing will stop here.";
            }

            if (pDecisionPtr->CompareFieldStr() != "")
            {
                PktParserCfgField *pFieldPtr =
                    dynamic_cast<PktParserCfgField *>(
                        FindMutableNodeByName(
                            pDecisionPtr->CompareFieldStr()));
                if (!pFieldPtr)
                {
                    LogError("parser")
                        << "ERROR could not find decision compare field node "
                           "named "
                        << pDecisionPtr->CompareFieldStr();
                    return -1;
                }

                PktDataValue compareValue(pFieldPtr->Schema());

                if (0 !=
                    compareValue.FromString(pDecisionPtr->CompareValueStr()))
                {
                    LogError("parser")
                        << "ERROR: could not parse compare value "
                        << pDecisionPtr->CompareValueStr() << " for decision "
                        << pDecisionPtr->FullName();
                    return -1;
                }

                pDecisionPtr->SetCompareValue(compareValue);
            }
            else
            {
                LogWarning("parser")
                    << "WARNING: decision " << pDecisionPtr->FullName()
                    << " has no compare field defined.";
                return -1;
            }
        }
    }

    m_pStartNode = FindMutableNodeByName("eth.dst-mac");
    if (m_pStartNode == nullptr)
    {
        LogError("parser")
            << "ERROR: parser config has no eth.dst-mac start field";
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
