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

#ifndef PKT_PARSER_CFG_H
#define PKT_PARSER_CFG_H

#include "pkt_parser_cfg_node.h"
#include <string>

#include <tinyxml2.h>
using namespace tinyxml2;

#include "pkt_parser_cfg_decision.h"
#include "pkt_parser_cfg_field.h"
#include "pkt_parser_cfg_format.h"

class PktParserCfg
{
    PktParserCfgNode *m_pStartNode;
    PktParserCfgFormats m_formats;
    std::vector<PktParserCfgNode *> m_allNodes;

  public:
    PktParserCfg();
    ~PktParserCfg();
    PktParserCfg(const PktParserCfg &) = delete;
    PktParserCfg &operator=(const PktParserCfg &) = delete;
    int LoadFile(const std::string &filePath);
    int ProcessConfig(void);
    void Clear(void);
    void Swap(PktParserCfg &other) noexcept;

    const PktParserCfgNode *Start(void) const
    {
        return m_pStartNode;
    }
    void SetStart(PktParserCfgNode *pStartNode);

  private:
    PktParserCfgFormat *ParseFormat(XMLElement *pFormatNode);
    static PktParserCfgField *ParseField(PktParserCfgFormat *pFormat,
        XMLElement *pFieldNode);
    static PktParserCfgDecision *ParseDecision(PktParserCfgFormat *pFormat,
        XMLElement *pDecisionNode);
    PktParserCfgNode *FindMutableNodeByName(const std::string &name);

  public:
    const PktParserCfgNode *FindNodeByName(const std::string &name) const;
    const PktParserCfgField *FindFieldByName(const std::string &name) const;
    std::vector<std::string> FieldNames() const;
};

#endif
