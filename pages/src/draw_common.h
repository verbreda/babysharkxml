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

#ifndef DRAW_COMMON_H
#define DRAW_COMMON_H

#include "common.h"
#include "ipv4_address.h"
#include "mac_address.h"
#include <ncurses.h>

#define COL_GAP            2

#define COL_S_WIDTH        2
#define COL_S              0

#define MAIN_MODE_ROW      0
#define HEADER_ROW_START   1

#define SUBPAGE_MODE_ROW   1
#define SUBPAGE_HEADER_ROW 2

#define PAGE_INPUT_COL     COL_S

// Only works with normal letters
#define ctrl(x)            ((x) & 0x1f)

#define ASCII_KEY_ESC      0x1b
#define ASCII_KEY_LBRACK   0x5b

// xterm-256color
#define KEY_CTRL_DN        530
#define KEY_CTRL_END       535
#define KEY_CTRL_HOME      540
#define KEY_CTRL_PGDN      555
#define KEY_CTRL_PGUP      560
#define KEY_CTRL_UP        571

// tmux-256color
#define KEY_CTRL_DN_2      (KEY_CTRL_DN + 3)
#define KEY_CTRL_END_2     (KEY_CTRL_END + 3)
#define KEY_CTRL_HOME_2    (KEY_CTRL_HOME + 3)
#define KEY_CTRL_PGDN_2    (KEY_CTRL_PGDN + 3)
#define KEY_CTRL_PGUP_2    (KEY_CTRL_PGUP + 3)
#define KEY_CTRL_UP_2      (KEY_CTRL_UP + 3)

#define MOUSE_SCROLL_UP    (0x10000)
#define MOUSE_SCROLL_DOWN  (0x200000)

// Number of hex-view rows needed to display a packet (partial row included).
inline uint32_t HexViewRowCount(uint32_t pktLenB)
{
    constexpr uint32_t bytesPerRow = 16;
    return (pktLenB + bytesPerRow - 1) / bytesPerRow;
}

// Returns true only when ncurses reports color support and colors have not
// been disabled with --no-color.
bool ColorsEnabled();
void SetColorsEnabled(bool enabled);

void init_colorpairs(void);
int colornum(int fg, int bg);
void setcolor(WINDOW *win, int fg, int bg);

void setbackground(WINDOW *win, int fg, int bg);

Status_t InputStr(const char *promptStr, char *str, uint32_t maxLen);
Status_t InputMACAddress(const char *promptStr, MACAddress &mac);
Status_t InputIPv4Address(const char *promptStr, IPv4Address &ip);
Status_t InputS32(const char *promptStr,
    int32_t *pNum,
    int32_t min,
    int32_t max);
Status_t InputU32(const char *promptStr,
    uint32_t *pNum,
    uint32_t min,
    uint32_t max);
Status_t InputU8(const char *promptStr,
    uint8_t *pNum,
    uint8_t min,
    uint8_t max);
Status_t InputU16(const char *promptStr,
    uint16_t *pNum,
    uint16_t min,
    uint16_t max);

#endif