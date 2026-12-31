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

#ifndef PKT_PARSER_CFG_FIELD_H
#define PKT_PARSER_CFG_FIELD_H

#include <string>
#include <string_view>

#include "pkt_data_value.h"
#include "pkt_parser_cfg_field.h"
#include "pkt_parser_cfg_format.h"
#include "pkt_parser_cfg_node.h"

class PktParserCfgField : public PktParserCfgNode
{
    DataType_t m_dataType;
    DataFormat_t m_dataFormat;
    uint32_t m_lengthBits;
    std::string m_lengthString;
    std::string m_nextString;
    bool m_isHashed;
    Color_t m_color;
    PktDataValue m_defaultValue;

    PktParserCfgNode *m_pNextNode;
    PktParserCfgNode *m_pLengthNode;
    uint32_t m_lengthUnitBits;
    int32_t m_lengthAdjust;
    PktFieldSchema m_schema;

  public:
    PktParserCfgField(PktParserCfgFormat *pFormat,
        const std::string & name,
        const std::string & dataType,
        const std::string & dataFormat,
        bool isHashed,
        uint32_t lengthBits,
        const std::string & nextString);

    PktParserCfgField(PktParserCfgFormat *pFormat,
        const std::string & name,
        const std::string & dataType,
        const std::string & dataFormat,
        bool isHashed,
        const std::string & lengthField,
        const std::string & nextString);

    inline bool IsHashed(void) const
    {
        return m_isHashed;
    }

    inline enum DataType_t DataType(void) const
    {
        return m_dataType;
    }

    inline enum DataFormat_t DataFormat(void) const
    {
        return m_dataFormat;
    }

    uint32_t BitCount(void) const;

    const std::string & NextString(void) const;
    void SetNextString(const std::string & nextString);

    void SetColor(Color_t color)
    {
        m_color = color;
    }

    Color_t Color(void) const
    {
        return m_color;
    }

    inline PktParserCfgNode *Next(void) const
    {
        return m_pNextNode;
    }

    inline PktParserCfgNode *LengthNode(void) const
    {
        return m_pLengthNode;
    }

    const PktFieldSchema &Schema(void) const
    {
        return m_schema;
    }

    PktParserCfgNode *SetNext(PktParserCfgNode *pNext);
    void SetLengthNode(PktParserCfgNode *pLengthNode);

  private:
    void InitSchema(void);

  public:

    const std::string & LengthString(void) const
    {
        return m_lengthString;
    };

    // Declarative length decoding for dynamic (lengthField) fields: the
    // referenced length value has the signed adjustment added, then is scaled
    // by the unit size in bits. Defaults are bytes (8 bits) and adjustment 0,
    // so a plain "bytes" length needs no extra attributes.
    inline uint32_t LengthUnitBits(void) const
    {
        return m_lengthUnitBits;
    }

    void SetLengthUnitBits(uint32_t lengthUnitBits)
    {
        m_lengthUnitBits = lengthUnitBits;
    }

    inline int32_t LengthAdjust(void) const
    {
        return m_lengthAdjust;
    }

    void SetLengthAdjust(int32_t lengthAdjust)
    {
        m_lengthAdjust = lengthAdjust;
    }

    bool SetDefaultValue(const std::string &defaultValueStr);

    const PktDataValue & DefaultValue(void) const
    {
        return m_defaultValue;
    }
};

#endif
