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

#if !defined(PKT_TRANSMIT_CFG_H)
#define PKT_TRANSMIT_CFG_H

#include "pkt_parser_cfg.h"
#include <map>
#include <pkt_transmit_data.h>
#include <string>

class PktTransmitCfg : public std::map<std::string, PktTransmitData *>
{
  public:
    PktTransmitCfg();
    ~PktTransmitCfg();
    PktTransmitCfg(const PktTransmitCfg &) = delete;
    PktTransmitCfg &operator=(const PktTransmitCfg &) = delete;
    int LoadFile(PktParserCfg *pParserCfg, std::string filePath);
    void Clear(void);
    void Swap(PktTransmitCfg &other) noexcept;
};

#endif // PKT_TRANSMIT_CFG_H
