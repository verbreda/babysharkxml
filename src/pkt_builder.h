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

#if !defined(PKT_BUILDER_H_)
#define PKT_BUILDER_H_

#include "common.h"
#include "pkt_parse_context.h"
#include <ostream>
#include <vector>

class PktParserCfg;
class PktParserCfgNode;
class PktData;

class PktBuilder
{
    uint8_t m_pktBuffer[ETH_MAX_PKT_LEN_B];
    uint32_t m_pktLengthBits;

  public:
    PktBuilder();
    void BuildPacket(const PktParserCfg *pParser, PktData *pData);
    uint32_t PacketLengthBytes() const
    {
        return (m_pktLengthBits + 7) / 8;
    }
    std::vector<uint8_t> PacketData() const
    {
        return std::vector<uint8_t>(m_pktBuffer,
            m_pktBuffer + PacketLengthBytes());
    }

    friend std::ostream &operator<<(std::ostream &os,
        const PktBuilder &pktBuilder);

  private:
    static const PktParserCfgNode *BuildFormatNode(
        const PktParserCfgNode *pNode);
    static const PktParserCfgNode *BuildDecisionNode(
        const PktParserCfgNode *pNode,
        const PktData *pData,
        PktParseContext &context);
    const PktParserCfgNode *BuildFieldNode(
        const PktParserCfgNode *pNode,
        const PktData *pData,
        PktParseContext &context);
};

#endif // PKT_BUILDER_H_
