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

#include <algorithm>
#include <iostream>
#include <memory>
#include <pkt_transmit_cfg.h>
#include <pkt_transmit_data.h>
#include <tinyxml2.h>
using namespace tinyxml2;

PktTransmitCfg::PktTransmitCfg()
{
}

PktTransmitCfg::~PktTransmitCfg()
{
    Clear();
}

int PktTransmitCfg::LoadFile(PktParserCfg *pParserCfg, std::string filePath)
{
    if (pParserCfg == nullptr)
    {
        return -1;
    }
    // std::cout << "Loading transmit config from " << filePath << std::endl;

    XMLDocument doc;
    XMLError xmlResult = doc.LoadFile(filePath.c_str());
    if (xmlResult != XML_SUCCESS)
    {
        doc.PrintError();
        return -1;
    }

    XMLElement *pTransmitNode = doc.FirstChildElement("transmit");
    while (pTransmitNode)
    {
        const char *pName = pTransmitNode->Attribute("name");
        uint32_t periodUS = 0;
        uint32_t noThreads = 0;

        if (pName == NULL)
        {
            std::cerr << "Transmit config missing name attribute " << std::endl;
            return 1;
        }
        if (pName[0] == '\0' ||
            pTransmitNode->QueryUnsignedAttribute("period", &periodUS) !=
                XML_SUCCESS ||
            pTransmitNode->QueryUnsignedAttribute("threads", &noThreads) !=
                XML_SUCCESS ||
            periodUS == 0 || noThreads == 0 || noThreads > 32)
        {
            std::cerr << "Invalid transmit attributes for " << pName
                      << std::endl;
            return 1;
        }
        else
        {
            std::cout << "Parsing transmit config " << std::string(pName)
                      << std::endl;
        }

        auto pPktTxData = std::make_unique<PktTransmitData>(
            std::string(pName), periodUS, noThreads);

        XMLElement *pFieldNode = pTransmitNode->FirstChildElement("field");
        while (pFieldNode)
        {
            const char *pFieldName = pFieldNode->Attribute("name");

            if (pFieldName == NULL)
            {
                std::cerr << "Transmit config field name attribute not found"
                          << std::endl;
                return 1;
            }

            std::string fieldNameStr = std::string(pFieldName);

            const PktParserCfgNode *pNode =
                pParserCfg->FindNodeByName(fieldNameStr);
            if (pNode == NULL)
            {
                std::cerr << "Field " << fieldNameStr << " not found"
                          << std::endl;
                return 1;
            }

            std::cout << "Found node " << fieldNameStr << std::endl;

            const char *pFieldValue = pFieldNode->Attribute("value");
            if (pFieldValue == NULL)
            {
                pFieldValue = pFieldNode->GetText();
            }

            if (pFieldValue == NULL)
            {
                std::cerr << "Transmit config field value attribute not found"
                          << std::endl;
                return 1;
            }

            std::string fieldValueStr = std::string(pFieldValue);

            if (const PktParserCfgField *pFieldPtr =
                    dynamic_cast<const PktParserCfgField *>(pNode))
            {
                PktDataValue val(pFieldPtr->Schema());
                if (0 != val.FromString(fieldValueStr))
                {
                    std::cerr << "ERROR: could not parse field value "
                              << fieldValueStr << " for transmit field "
                              << fieldNameStr << std::endl;
                    return 1;
                }

                pPktTxData->insert(val);
            }
            else
            {
                std::cerr << "Unsupported transmit node type " << std::endl;
                return 1;
            }

            pFieldNode = pFieldNode->NextSiblingElement("field");
        }

        auto [it, inserted] = emplace(std::string(pName), pPktTxData.get());
        if (!inserted)
        {
            delete it->second;
            it->second = pPktTxData.get();
        }
        pPktTxData.release();

        pTransmitNode = pTransmitNode->NextSiblingElement("transmit");
    }

    return 0;
}

void PktTransmitCfg::Clear(void)
{
    for (auto &[name, pData]: *this)
    {
        (void)name;
        delete pData;
    }
    clear();
}

void PktTransmitCfg::Swap(PktTransmitCfg &other) noexcept
{
    std::map<std::string, PktTransmitData *>::swap(other);
}
