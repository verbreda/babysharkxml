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

#ifndef IPV6_ADDRESS_H
#define IPV6_ADDRESS_H

#define IPV6_ADDRESS_SIZE 16
// Maximum textual IPv6 address plus terminating NUL (INET6_ADDRSTRLEN).
#define IPV6_MAX_STR_LEN  46

#include "common.h"

class IPv6Address
{
    uint8_t ipAddr[IPV6_ADDRESS_SIZE];

  public:
    IPv6Address();

    void Zero();

    std::string ToString(void) const;

    Status_t FromString(const char *const str);

    uint32_t ToUint32(void) const;

    void FromUint32(uint32_t val);

    void FromByteArray(const uint8_t *const pArray);

    void ToByteArray(uint8_t *const pArray) const;

    IPv6Address &operator=(uint32_t val);

    bool operator==(const IPv6Address &other) const;

    bool operator!=(const IPv6Address &other) const;

    bool operator<(const IPv6Address &other) const;
    bool operator>(const IPv6Address &other) const;
    bool operator>=(const IPv6Address &other) const;
    bool operator<=(const IPv6Address &other) const;

    friend std::ostream &operator<<(std::ostream &os,
        const IPv6Address &ipv6Address);
};

#endif