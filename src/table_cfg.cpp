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

#include "table_cfg.h"
#include <array>
#include <vector>

#define COL_GAP 2


TableConfig::TableConfig(const std::string &name) : name(name), rowsPerRecord(1)
{
}

uint32_t TableConfig::GetRowsPerRecord() const
{
    return rowsPerRecord;
}


const std::string & TableConfig::GetName() const
{
    return name;
}


TableFieldDef *TableConfig::AddField(uint32_t fieldWidth,
    const std::string &label,
    Align labelAlign,
    const std::string &dataField,
    Align dataAlign)
{
    TableFieldDef def;

    def.fieldWidth = fieldWidth;
    def.header1.label = label;
    def.header1.align = labelAlign;
    def.header1.fgColor = ColorDefault;
    def.header1.bgColor = ColorDefault;
    def.header2.label = "";
    def.header2.align = labelAlign;
    def.header2.fgColor = ColorDefault;
    def.header2.bgColor = ColorDefault;

    def.recordRow1.dataField = dataField;
    def.recordRow1.align = dataAlign;
    def.recordRow1.fgColor = ColorDefault;
    def.recordRow1.bgColor = ColorDefault;
    def.recordRow2.dataField = "";
    def.recordRow2.align = dataAlign;
    def.recordRow2.fgColor = ColorDefault;
    def.recordRow2.bgColor = ColorDefault;

    push_back(def);
    return &back();
}

TableFieldDef *TableConfig::AddField(uint32_t fieldWidth,
    const std::string &label1,
    Align label1Align,
    const std::string &data1Field,
    Align data1Align,
    const std::string &label2,
    Align label2Align,
    const std::string &data2Field,
    Align data2Align)
{
    TableFieldDef def;

    rowsPerRecord = 2;

    def.fieldWidth = fieldWidth;
    def.header1.label = label1;
    def.header1.align = label1Align;
    def.header1.fgColor = ColorDefault;
    def.header1.bgColor = ColorDefault;
    def.header2.label = label2;
    def.header2.align = label2Align;
    def.header2.fgColor = ColorDefault;
    def.header2.bgColor = ColorDefault;

    def.recordRow1.dataField = data1Field;
    def.recordRow1.fgColor = ColorDefault;
    def.recordRow1.bgColor = ColorDefault;
    def.recordRow1.align = data1Align;
    def.recordRow2.dataField = data2Field;
    def.recordRow2.fgColor = ColorDefault;
    def.recordRow2.bgColor = ColorDefault;
    def.recordRow2.align = data2Align;
    push_back(def);

    return &back();
}

uint32_t TableConfig::CalcTableWidth(void)
{
    uint32_t tableWidth = 0;
    for (uint32_t c = 0; c < size(); c++)
    {
        if (c > 0)
        {
            tableWidth += COL_GAP;
        }
        tableWidth += (*this)[c].fieldWidth;
    }
    return tableWidth;
}

uint32_t TableConfig::CalcFieldStartPos(uint32_t fieldIdx)
{
    uint32_t startPos = 0;

    for (uint32_t c = 0; c < fieldIdx; c++)
    {
        startPos += (*this)[c].fieldWidth;
        startPos += COL_GAP;
    }

    return startPos;
}


TableData::TableData()
{
    m_pConfig = NULL;
    recordCnt = 0;
}

void TableData::SetConfig(TableConfig *pConfig)
{
    recordCnt = 0;
    m_pConfig = pConfig;
}