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

#ifndef PKT_PARSER_CFG_NODE_H
#define PKT_PARSER_CFG_NODE_H

#include <string>

enum PktParserCfgNodeType
{
    PktParserCfgNodeTypeFormat,
    PktParserCfgNodeTypeField,
    PktParserCfgNodeTypeDecision
};

class PktParserCfgNode
{
    PktParserCfgNode *m_pParent;

    PktParserCfgNodeType m_nodeType;

    std::string m_name;
    bool m_isArray;

  public:
    PktParserCfgNode(PktParserCfgNode *pParent,
        PktParserCfgNodeType nodeType,
        const std::string &name);

    virtual ~PktParserCfgNode()
    {
    }

    const std::string &Name(void) const;
    std::string ParentName(void) const;
    std::string FullName(void) const;

    PktParserCfgNodeType NodeType(void) const
    {
        return m_nodeType;
    }

    bool IsArray(void) const
    {
        return m_isArray;
    }
};

#endif