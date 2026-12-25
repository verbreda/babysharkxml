/*
The MIT License (MIT)

Copyright (c) 2023 David Verbree

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
the Software, and to permit persons to whom the Software is furnished to do so,
subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

#include "config.h"
#include "logstore.h"
#include "pkt_data.h"
#include "pkt_parser_cfg.h"
#include "pktstats.h"
#include "theme.h"
#include "tinyxml2.h"
#include <regex>
#include <string>
#include <vector>

using namespace tinyxml2;

namespace {

std::string AttributeToString(const XMLElement *pElement, const char *pName)
{
    const char *pValue = pElement->Attribute(pName);
    return (pValue != NULL) ? std::string(pValue) : std::string();
}

void ApplyFieldColor(const XMLElement *pField,
    const char *pAttribute,
    Color_t &target)
{
    const char *pColor = pField->Attribute(pAttribute);
    if (pColor != NULL)
    {
        target = StringToColor(std::string(pColor));
    }
}

} // namespace

ConfigData::ConfigData()
{
    m_selectedThemeIndex = 0;
}

Status_t ConfigData::LoadTablesFromXmlFile(const std::string &filePath)
{
    XMLDocument doc;
    if (doc.LoadFile(filePath.c_str()) != XML_SUCCESS)
    {
        return STATUS_ERROR;
    }

    XMLElement *pTables = doc.FirstChildElement("tables");
    if (pTables == NULL)
    {
        return STATUS_OK;
    }

    std::vector<std::unique_ptr<TableConfig>> loadedTables;
    auto cleanup = [&loadedTables]()
    {
        loadedTables.clear();
    };

    for (XMLElement *pTable = pTables->FirstChildElement("table");
        pTable != NULL;
        pTable = pTable->NextSiblingElement("table"))
    {
        const char *pTableName = pTable->Attribute("name");
        if (pTableName == NULL)
        {
            LogError("config") << "ERROR: table missing name attribute in "
                               << filePath;
            cleanup();
            return STATUS_ERROR;
        }

        loadedTables.push_back(std::make_unique<TableConfig>(pTableName));
        TableConfig *pTableCfg = loadedTables.back().get();

        for (XMLElement *pColumn = pTable->FirstChildElement("column");
            pColumn != NULL;
            pColumn = pColumn->NextSiblingElement("column"))
        {
            uint32_t fieldWidth = 0;
            if (pColumn->QueryUnsignedAttribute("width", &fieldWidth) !=
                    XML_SUCCESS ||
                fieldWidth == 0)
            {
                LogError("config")
                    << "ERROR: table " << pTableName
                    << " has a column with an invalid width";
                cleanup();
                return STATUS_ERROR;
            }

            XMLElement *pField1 = pColumn->FirstChildElement("field");
            if (pField1 == NULL)
            {
                LogError("config")
                    << "ERROR: table " << pTableName
                    << " has a column without a field";
                cleanup();
                return STATUS_ERROR;
            }

            const std::string label1 = AttributeToString(pField1, "label");
            const std::string data1 = AttributeToString(pField1, "data");
            const Align label1Align =
                StrToAlign(AttributeToString(pField1, "label-align"));
            const Align data1Align =
                StrToAlign(AttributeToString(pField1, "data-align"));

            TableFieldDef *pNewTableField = NULL;
            const XMLElement *pField2 = pField1->NextSiblingElement("field");
            if (pField2 == NULL)
            {
                pNewTableField = pTableCfg->AddField(fieldWidth,
                    label1,
                    label1Align,
                    data1,
                    data1Align);
            }
            else
            {
                const std::string label2 =
                    AttributeToString(pField2, "label");
                const std::string data2 = AttributeToString(pField2, "data");
                pNewTableField = pTableCfg->AddField(fieldWidth,
                    label1,
                    label1Align,
                    data1,
                    data1Align,
                    label2,
                    StrToAlign(AttributeToString(pField2, "label-align")),
                    data2,
                    StrToAlign(AttributeToString(pField2, "data-align")));
            }

            if (pNewTableField == NULL)
            {
                LogError("config") << "ERROR: unable to add field to table "
                                   << pTableName;
                cleanup();
                return STATUS_ERROR;
            }

            ApplyFieldColor(pField1, "label-color-fg",
                pNewTableField->header1.fgColor);
            ApplyFieldColor(pField1, "label-color-bg",
                pNewTableField->header1.bgColor);
            ApplyFieldColor(pField1, "data-color-fg",
                pNewTableField->recordRow1.fgColor);
            ApplyFieldColor(pField1, "data-color-bg",
                pNewTableField->recordRow1.bgColor);

            if (pField2 != NULL)
            {
                ApplyFieldColor(pField2, "label-color-fg",
                    pNewTableField->header2.fgColor);
                ApplyFieldColor(pField2, "label-color-bg",
                    pNewTableField->header2.bgColor);
                ApplyFieldColor(pField2, "data-color-fg",
                    pNewTableField->recordRow2.fgColor);
                ApplyFieldColor(pField2, "data-color-bg",
                    pNewTableField->recordRow2.bgColor);
            }
        }
    }

    for (auto &pTableCfg: loadedTables)
    {
        Tables.push_back(std::move(pTableCfg));
    }
    loadedTables.clear();
    return STATUS_OK;
}

static bool IsViewRegex(const std::string &data)
{
    // Plain dots separate parser field name components; require another
    // regex operator so a mistyped dotted field is not treated as a pattern.
    return data.find_first_of("*+?^$[](){}|\\") != std::string::npos;
}

Status_t ConfigData::ValidateViewFields(const PktParserCfg *pParserCfg) const
{
    if (pParserCfg == nullptr)
    {
        LogError("config")
            << "ERROR: no parser configuration for view validation";
        return STATUS_ERROR;
    }

    const std::vector<std::string> fieldNames = pParserCfg->FieldNames();
    for (const auto &pTable: Tables)
    {
        for (const auto &field: *pTable)
        {
            const std::string *const dataFields[2] = {
                &field.recordRow1.dataField,
                &field.recordRow2.dataField
            };
            for (const std::string *pData: dataFields)
            {
                const std::string &data = *pData;
                if (data.empty() || data == "index" ||
                    data == "src-port-idx" ||
                    PktStats::IsStatsField(data) ||
                    pParserCfg->FindFieldByName(data) != nullptr)
                {
                    continue;
                }

                if (IsViewRegex(data))
                {
                    try
                    {
                        const std::regex pattern(data, std::regex::ECMAScript);
                        // Cache the compiled pattern now so per-cell draws do
                        // not recompile it at capture display rates.
                        PktData::PrecompileFieldPattern(data);
                        bool matched = false;
                        for (const std::string &fieldName: fieldNames)
                        {
                            if (std::regex_match(fieldName, pattern))
                            {
                                matched = true;
                                break;
                            }
                        }
                        if (matched)
                        {
                            continue;
                        }
                    }
                    catch (const std::regex_error &)
                    {
                        LogError("config")
                            << "ERROR: invalid regex in table "
                            << pTable->GetName() << ": " << data;
                        return STATUS_ERROR;
                    }
                }

                LogError("config")
                    << "ERROR: view data field '" << data << "' in table "
                    << pTable->GetName()
                    << " does not match any parser or stats field";
                return STATUS_ERROR;
            }
        }
    }

    return STATUS_OK;
}

Status_t ConfigData::LoadFromXmlFile(const std::string &filePath)
{
    XMLDocument doc;
    if (doc.LoadFile(filePath.c_str()) == 0)
    {

        // PacketDefs.clear();

        // XMLElement * pPktDefs = doc.FirstChildElement("packetDefs");

        // if(pPktDefs != NULL)
        // {
        //     for(XMLElement *pPktDef = pPktDefs->FirstChildElement(); pPktDef
        //     != NULL; pPktDef = pPktDef->NextSiblingElement())
        //     {
        //         PktDef pktDef;
        //         pktDef.name = std::string(pPktDef->Attribute("name"));
        //         pktDef.def.ethHdr.dstMac.FromString(pPktDef->Attribute("dstMAC"));
        //         pktDef.def.ethHdr.srcMac.FromString(pPktDef->Attribute("srcMAC"));
        //         pktDef.def.ethHdr.ethType =
        //         pPktDef->UnsignedAttribute("ethType");
        //         pktDef.def.ethHdr.isCTagged =
        //         pPktDef->BoolAttribute("isVlanTagged"); pktDef.def.ethHdr.vid
        //         = pPktDef->UnsignedAttribute("vid", 1); pktDef.def.ethHdr.pcp
        //         = pPktDef->UnsignedAttribute("pcp", 0);
        //         pktDef.def.ethHdr.isRTagged =
        //         pPktDef->BoolAttribute("isRTagged");
        //         pktDef.def.ipHdr.dstAddress.FromString(pPktDef->Attribute("dstIP"));
        //         pktDef.def.ipHdr.srcAddress.FromString(pPktDef->Attribute("srcIP"));
        //         pktDef.def.ipHdr.protocol =
        //         pPktDef->UnsignedAttribute("protocol");
        //         pktDef.def.udpHdr.dstPort =
        //         pPktDef->UnsignedAttribute("dstUdpPort");
        //         pktDef.def.udpHdr.srcPort =
        //         pPktDef->UnsignedAttribute("srcUdpPort"); pktDef.def.pktLenB
        //         = pPktDef->UnsignedAttribute("pktLenB", 0);
        //         pktDef.def.payloadLen =
        //         pPktDef->UnsignedAttribute("payloadLenB", 0);

        //         if((pktDef.def.pktLenB == 0) && (pktDef.def.payloadLen == 0))
        //         {
        //             pktDef.def.pktLenB = pktDef.def.GetPktMinLen();
        //             pktDef.def.payloadLen = pktDef.def.GetPayloadMinLen();
        //         }
        //         else if(pktDef.def.pktLenB == 0)
        //         {
        //             pktDef.def.PayloadLenToPktLen();
        //         }
        //         else
        //         {
        //             pktDef.def.PktLenToPayloadLen();
        //         }

        //         pktDef.periodUS = pPktDef->UnsignedAttribute("periodUS",
        //         1000000); pktDef.noThreads =
        //         pPktDef->UnsignedAttribute("noThreads", 1);

        //         PacketDefs.push_back(pktDef);
        //     }
        // }

        XMLElement *pThemes = doc.FirstChildElement("themes");

        if (pThemes != NULL)
        {
            for (XMLElement *pTheme = pThemes->FirstChildElement();
                pTheme != NULL;
                pTheme = pTheme->NextSiblingElement())
            {
                const char *pThemeName = pTheme->Attribute("name");
                if (pThemeName == NULL)
                {
                    LogError("config")
                        << "ERROR: theme missing name attribute in " << filePath;
                    return STATUS_ERROR;
                }

                Theme theme;
                theme.name = std::string(pThemeName);

                for (uint32_t i = 0; i < THEME_COLOR_COUNT; i++)
                {
                    ThemeColor c = (ThemeColor)i;
                    const char *colorString = ThemeColorEnumToString(c);
                    theme.colors[i] = pTheme->UnsignedAttribute(colorString);
                }

                m_themes.AddOrReplace(theme);
            }
        }

        const XMLElement *pAppearance = doc.FirstChildElement("appearance");
        if (pAppearance != NULL)
        {
            const char *pSelectedTheme =
                pAppearance->Attribute("selectedTheme");
            if (pSelectedTheme != NULL)
            {
                m_selectedThemeIndex =
                    m_themes.NameToIndex(std::string(pSelectedTheme));
            }
        }

        return STATUS_OK;
    }
    else
    {
        return STATUS_ERROR;
    }
}

Status_t ConfigData::SaveToXmlFile(const std::string &filePath)
{
    XMLDocument doc;

    // XMLElement *pPktDefs = doc.NewElement("packetDefs");
    // doc.InsertEndChild(pPktDefs);

    // for(auto it = PacketDefs.begin(); it != PacketDefs.end(); it++)
    // {
    //     XMLElement *pPktDef = pPktDefs->InsertNewChildElement("pktDef");
    //     pPktDef->SetAttribute("name", it->name.c_str());
    //     pPktDef->SetAttribute("dstMAC",
    //     it->def.ethHdr.dstMac.ToString().c_str());
    //     pPktDef->SetAttribute("srcMAC",
    //     it->def.ethHdr.srcMac.ToString().c_str());
    //     pPktDef->SetAttribute("ethType", it->def.ethHdr.ethType);
    //     pPktDef->SetAttribute("isVlanTagged", it->def.ethHdr.isCTagged);
    //     pPktDef->SetAttribute("vid", it->def.ethHdr.vid);
    //     pPktDef->SetAttribute("pcp", it->def.ethHdr.pcp);
    //     pPktDef->SetAttribute("isRTagged", it->def.ethHdr.isRTagged);

    //     pPktDef->SetAttribute("dstIP",
    //     it->def.ipHdr.dstAddress.ToString().c_str());
    //     pPktDef->SetAttribute("srcIP",
    //     it->def.ipHdr.srcAddress.ToString().c_str());
    //     pPktDef->SetAttribute("protocol", it->def.ipHdr.protocol);

    //     pPktDef->SetAttribute("dstUdpPort", it->def.udpHdr.dstPort);
    //     pPktDef->SetAttribute("srcUdpPort", it->def.udpHdr.srcPort);

    //     pPktDef->SetAttribute("pktLenB", it->def.pktLenB);
    //     pPktDef->SetAttribute("payloadLenB", it->def.payloadLen);
    //     pPktDef->SetAttribute("periodUS", it->periodUS);

    //     pPktDef->SetAttribute("noThreads", it->noThreads);

    //     pPktDefs->InsertEndChild(pPktDef);
    // }

    XMLElement *pThemes = doc.NewElement("themes");
    doc.InsertEndChild(pThemes);

    for (uint32_t t = 0; t < m_themes.GetCount(); t++)
    {
        XMLElement *pTheme = pThemes->InsertNewChildElement("theme");
        pTheme->SetAttribute("name", m_themes.GetByIndex(t).name.c_str());

        for (uint32_t i = 0; i < THEME_COLOR_COUNT; i++)
        {
            ThemeColor c = (ThemeColor)i;
            const char *colorString = ThemeColorEnumToString(c);
            pTheme->SetAttribute(colorString, m_themes.GetByIndex(t).colors[i]);
        }

        pThemes->InsertEndChild(pTheme);
    }

    XMLElement *pAppearance = doc.NewElement("appearance");
    doc.InsertEndChild(pAppearance);
    pAppearance->SetAttribute("selectedTheme", GetSelectedThemeName().c_str());

    if (doc.SaveFile(filePath.c_str()) == 0)
    {
        return STATUS_OK;
    }
    else
    {
        return STATUS_ERROR;
    }
}