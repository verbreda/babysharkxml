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

#include "draw_common.h"
#include "data.h"
#include <ctype.h>
#include <limits.h>
#include <ncurses.h>
#include <stdlib.h>
#include <unistd.h>

static bool g_colorsEnabled = true;

bool ColorsEnabled()
{
    return g_colorsEnabled && has_colors();
}

void SetColorsEnabled(bool enabled)
{
    g_colorsEnabled = enabled;
}

void init_colorpairs(void)
{
    for (int bg = 0; bg < 8; bg++)
    {
        for (int fg = 0; fg < 8; fg++)
        {
            init_pair(colornum(fg, bg), fg, bg);
        }
    }
}

int colornum(int fg, int bg)
{
    return ((bg & 0x7) << 3) + (fg & 0x7);
}

void setbackground(WINDOW *win, int fg, int bg)
{
    wbkgd(win, COLOR_PAIR(colornum(fg, bg)));
}

void setcolor(WINDOW *win, int fg, int bg)
{
    wattroff(win, A_BLINK);
    if (has_colors())
    {
        wattron(win, COLOR_PAIR(colornum(fg, bg)));
        if (fg & COLOR_BRIGHT)
        {
            wattron(win, A_BOLD);
        }
        else
        {
            wattroff(win, A_BOLD);
        }
    }
}

Status_t InputMACAddress(const char *promptStr, MACAddress &mac)
{
    char str[MAC_ADDRESS_STR_LEN] = {0};

    if (STATUS_OK == InputStr(promptStr, str, MAC_ADDRESS_STR_LEN))
    {
        if (STATUS_OK == mac.FromString(str))
        {
            return STATUS_OK;
        }
    }
    return STATUS_ERROR;
}

static bool IsValidChar(int ch)
{
    if ((ch < 0) || (ch > 255))
    {
        return false;
    }

    if ((ch >= 32 && ch <= 127))
    {
        return true;
    }
    else
    {
        return false;
    }
}

Status_t InputStr(const char *promptStr, char *str, uint32_t maxLen)
{
    int n = 0;

    uint32_t height = 5;
    uint32_t width = MAX(maxLen, strlen(promptStr)) + 4;

    WINDOW *pTmpWin =
        newwin(height, width, LINES / 2 - height / 2, COLS / 2 - width / 2);
    setbackground(pTmpWin, COLOR_BLACK, COLOR_WHITE);
    box(pTmpWin, 0, 0);
    mvwprintw(pTmpWin, 1, 2, "%s", promptStr);
    setcolor(pTmpWin, COLOR_BRIGHT_WHITE, COLOR_BLACK);
    mvwprintw(pTmpWin, 3, 2, "%-*s", width - 4, " ");

    wmove(pTmpWin, 3, 2);

    wrefresh(pTmpWin);

    for (;;)
    {
        int ch = wgetch(pTmpWin);

        if ((ch == '\n') || (ch == KEY_ENTER))
        {
            return STATUS_OK;
        }
        else if ((ch == 0x8) || (ch == KEY_BACKSPACE) || (ch == 0x7f))
        {
            if (n > 0)
            {
                n--;
                str[n] = 0;

                int x, y;
                getyx(pTmpWin, y, x);
                mvwaddch(pTmpWin, y, x - 1, ' ');
                wmove(pTmpWin, y, x - 1);
            }
        }
        else if (ch == 0x1b) // escape
        {
            return STATUS_ERROR;
        }
        else if (IsValidChar(ch))
        {
            if (n < (int)maxLen - 1)
            {
                waddch(pTmpWin, ch);
                str[n++] = (char)ch;
                str[n] = 0;
            }
        }
    }

    delwin(pTmpWin);

    return STATUS_ERROR;
}

Status_t InputIPv4Address(const char *promptStr, IPv4Address &ip)
{
    char str[IPV4_MAX_STR_LEN] = {0};

    if (STATUS_OK == InputStr(promptStr, str, IPV4_MAX_STR_LEN))
    {
        if (STATUS_OK == ip.FromString(str))
        {
            return STATUS_OK;
        }
    }
    return STATUS_ERROR;
}

Status_t InputS32(const char *promptStr,
    int32_t *pNum,
    int32_t min,
    int32_t max)
{
    char str[10] = {0};
    if (STATUS_OK == InputStr(promptStr, str, 10))
    {
        long val = strtol(str, NULL, 0);
        if ((val >= min) && (val <= max))
        {
            *pNum = (int32_t)val;
            return STATUS_OK;
        }
    }

    return STATUS_ERROR;
}

Status_t InputU32(const char *promptStr,
    uint32_t *pNum,
    uint32_t min,
    uint32_t max)
{
    int32_t val = 0;
    if (STATUS_OK == InputS32(promptStr, &val, (int32_t)min, (int32_t)max))
    {
        *pNum = (uint32_t)val;
        return STATUS_OK;
    }
    return STATUS_ERROR;
}

Status_t InputU8(const char *promptStr, uint8_t *pNum, uint8_t min, uint8_t max)
{
    int32_t val = 0;
    if (STATUS_OK == InputS32(promptStr, &val, (int32_t)min, (int32_t)max))
    {
        *pNum = (uint8_t)val;
        return STATUS_OK;
    }
    return STATUS_ERROR;
}

Status_t InputU16(const char *promptStr,
    uint16_t *pNum,
    uint16_t min,
    uint16_t max)
{
    int32_t val = 0;
    if (STATUS_OK == InputS32(promptStr, &val, (int32_t)min, (int32_t)max))
    {
        *pNum = (uint16_t)val;
        return STATUS_OK;
    }
    return STATUS_ERROR;
}
