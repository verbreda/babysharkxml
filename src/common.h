/*
The MIT License (MIT)

Copyright (c) 2019 David Verbree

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

#ifndef COMMON_H
#define COMMON_H

#include <cassert>
#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdexcept>
#include <stdint.h>
#include <string>
#include <string_view>

#define ETH_MAX_PKT_LEN_B 2000

typedef enum Status_e
{
    STATUS_ERROR = -1,
    STATUS_OK = 0
} Status_t;

#define PACK_U16(b0, b1) \
    (((((uint16_t)(b0)) & 0x00FF) << 8) | ((((uint16_t)(b1)) & 0x00FF) << 0))

#define PACK_U32(b0, b1, b2, b3)                  \
    (((((uint32_t)(b0)) & 0x000000FF) << 24) |    \
        ((((uint32_t)(b1)) & 0x000000FF) << 16) | \
        ((((uint32_t)(b2)) & 0x000000FF) << 8) |  \
        ((((uint32_t)(b3)) & 0x000000FF) << 0))

#define PACK_U16_ARR(buf, bOff) PACK_U16((buf)[(bOff)], (buf)[(bOff) + 1])

#define PACK_U32_ARR(buf, bOff) \
    PACK_U32((buf)[(bOff)],     \
        (buf)[(bOff) + 1],      \
        (buf)[(bOff) + 2],      \
        (buf)[(bOff) + 3])

#define UNPACK_U32(w, bOff) ((uint8_t)(((w) >> ((3 - (bOff)) * 8)) & 0xFF))

#define UNPACK_U32_ARR(buf, bOff, w)        \
    (buf)[(bOff) + 0] = UNPACK_U32((w), 0); \
    (buf)[(bOff) + 1] = UNPACK_U32((w), 1); \
    (buf)[(bOff) + 2] = UNPACK_U32((w), 2); \
    (buf)[(bOff) + 3] = UNPACK_U32((w), 3);

#define UNPACK_U16_ARR(buf, bOff, w)        \
    (buf)[(bOff) + 0] = UNPACK_U16((w), 0); \
    (buf)[(bOff) + 1] = UNPACK_U16((w), 1);

#define UNPACK_U16(w, bOff) ((uint8_t)(((w) >> ((1 - (bOff)) * 8)) & 0xFF))

#define UNPACK_U8(b, bOff)  ((bool)(((b) >> (bOff)) & 0x01))

#define PACK_U8(b7, b6, b5, b4, b3, b2, b1, b0)                              \
    ((b0 << 0) | (b1 << 1) | (b2 << 2) | (b3 << 3) | (b4 << 4) | (b5 << 5) | \
        (b6 << 6) | (b7 << 7))

#define MAX(a, b) ((a) > (b) ? (a) : (b))

#define MIN(a, b) ((a) < (b) ? (a) : (b))

// Unsigned subtraction that clamps at zero. Geometry code derives row/column
// counts by subtracting header sizes from terminal dimensions; without this a
// small terminal wraps the result to a huge uint32_t and iterates or draws way
// past the screen.
inline uint32_t ClampSubtract(uint32_t value, uint32_t amount)
{
    return (value > amount) ? (value - amount) : 0;
}

// Return the longest prefix of text that fits in width columns.
inline std::string ClipToWidth(const std::string &text, uint32_t width)
{
    if (text.size() <= width)
    {
        return text;
    }
    return text.substr(0, width);
}

uint64_t getTimeUS();

namespace std
{
template <class T> inline void hash_combine(std::size_t &seed, const T &v)
{
    std::hash<T> hasher;
    seed ^= hasher(v) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
}
} // namespace std

bool stringToBool(std::string const &s);

enum Align
{
    AlignLeft,
    AlignCenter,
    AlignRight
};
Align StrToAlign(const std::string &str);

void BitSet(uint8_t *pRawPkt, uint32_t bitPos);
bool BitIsSet(const uint8_t *pRawPkt, uint32_t bitPos);
void BitClr(uint8_t *pRawPkt, uint32_t bitPos);
int BitCompare(const uint8_t *pBuf1,
    uint32_t bitOffset1,
    const uint8_t *pBuf2,
    uint32_t bitOffset2,
    uint32_t bitCount);

std::ostream &HexDump(const uint8_t *pPtr, uint32_t lenBytes, std::ostream &os);
std::ostream &HexLine(const uint8_t *pPtr, uint32_t lenBytes, std::ostream &os);

void strRemoveNonHex(std::string &str);

bool ends_with(std::string_view str, std::string_view suffix);

void replaceAll(std::string &str,
    const std::string &from,
    const std::string &to);

void removeSubscripts(std::string &str);

#endif
