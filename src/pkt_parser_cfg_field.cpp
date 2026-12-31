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

#include "pkt_parser_cfg_field.h"
#include "logstore.h"
#include "pkt_data_value.h"
#include <string_view>

PktParserCfgField::PktParserCfgField(PktParserCfgFormat *pFormat,
    const std::string & name,
    const std::string & dataType,
    const std::string & dataFormat,
    bool isHashed,
    uint32_t lengthBits,
    const std::string & nextString) :
    PktParserCfgNode(pFormat, PktParserCfgNodeTypeField, name),
    m_color(ColorDefault),
    m_pNextNode(nullptr),
    m_pLengthNode(nullptr),
    m_lengthUnitBits(8),
    m_lengthAdjust(0)
{
    m_dataType = DataTypeFromString(dataType);
    m_dataFormat = DataFormatFromString(dataFormat);
    if (m_dataFormat == DataFormatUnknown)
    {
        m_dataFormat = DataTypeDefaultFormat(m_dataType);
    }
    m_isHashed = isHashed;
    m_lengthBits = lengthBits;
    m_lengthString = "";
    m_nextString = nextString;
    InitSchema();
}

PktParserCfgField::PktParserCfgField(PktParserCfgFormat *pFormat,
    const std::string & name,
    const std::string & dataType,
    const std::string & dataFormat,
    bool isHashed,
    const std::string & lengthField,
    const std::string & nextString) :
    PktParserCfgNode(pFormat, PktParserCfgNodeTypeField, name),
    m_color(ColorDefault),
    m_pNextNode(nullptr),
    m_pLengthNode(nullptr),
    m_lengthUnitBits(8),
    m_lengthAdjust(0)
{
    m_dataType = DataTypeFromString(dataType);
    m_dataFormat = DataFormatFromString(dataFormat);
    if (m_dataFormat == DataFormatUnknown)
    {
        m_dataFormat = DataTypeDefaultFormat(m_dataType);
    }
    m_isHashed = isHashed;
    m_lengthBits = 0;
    m_lengthString = lengthField;
    m_nextString = nextString;
    InitSchema();
}

void PktParserCfgField::InitSchema(void)
{
    m_schema.fullName = FullName();
    m_schema.dataType = m_dataType;
    m_schema.dataFormat = m_dataFormat;
    m_schema.bitCount = m_lengthBits;
    m_schema.isHashed = m_isHashed;
}

const std::string & PktParserCfgField::NextString(void) const
{
    return m_nextString;
}

void PktParserCfgField::SetNextString(const std::string & nextString)
{
    m_nextString = nextString;
}

PktParserCfgNode *PktParserCfgField::SetNext(PktParserCfgNode *pNext)
{
    m_pNextNode = pNext;
    return pNext;
}

void PktParserCfgField::SetLengthNode(PktParserCfgNode *pLengthNode)
{
    m_pLengthNode = pLengthNode;
}

uint32_t PktParserCfgField::BitCount(void) const
{
    return m_lengthBits;
}

bool PktParserCfgField::SetDefaultValue(const std::string &defaultValueStr)
{
    m_defaultValue = PktDataValue(Schema());
    if (0 != m_defaultValue.FromString(defaultValueStr))
    {
        LogError("parser")
            << "ERROR: could not parse default value " << defaultValueStr
            << " for field " << FullName();
        return false;
    }
    return true;
}
