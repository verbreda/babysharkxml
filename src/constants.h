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

#ifndef CONSTANTS_H
#define CONSTANTS_H

#define ENTRY_EXPIRE_MS           10000

#define STREAM_MAX_COUNT          100
#define PKT_LIST_MAX_COUNT        100
#define LOG_MESSAGE_MAX_COUNT     5000

#define PKT_LIST_MAX_ITEMS        15

#define DEFAULT_SRC_MAC           "00:00:00:00:00:00"
#define DEFAULT_DST_MAC           "01-00-5e-00-00-01"
#define DEFAULT_PAYLOAD_LEN       108

#define PAGE_SCROLL_DEFAULT_COUNT (10)

#endif