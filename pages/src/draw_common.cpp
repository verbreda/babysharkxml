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
#include <cstring>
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
    if ((str == nullptr) || (maxLen == 0))
    {
        return STATUS_ERROR;
    }
    str[0] = '\0';

    const char *prompt = (promptStr != nullptr) ? promptStr : "";
    const uint32_t promptLen = static_cast<uint32_t>(std::strlen(prompt));
    const uint32_t desiredWidth = MAX(maxLen, promptLen) + 4;

    // Clamp the dialog to the terminal so newwin() cannot fail on a small or
    // narrow screen and no negative origin is passed.
    const uint32_t terminalRows =
        (LINES > 0) ? static_cast<uint32_t>(LINES) : 0;
    const uint32_t terminalCols =
        (COLS > 0) ? static_cast<uint32_t>(COLS) : 0;
    if ((terminalRows < 4) || (terminalCols < 8))
    {
        return STATUS_ERROR;
    }

    uint32_t height = MIN(5u, terminalRows);
    uint32_t width = MIN(desiredWidth, terminalCols);
    if (width < 4)
    {
        width = terminalCols;
    }

    WINDOW *pTmpWin = newwin(static_cast<int>(height),
        static_cast<int>(width),
        static_cast<int>((terminalRows - height) / 2),
        static_cast<int>((terminalCols - width) / 2));
    if (pTmpWin == nullptr)
    {
        return STATUS_ERROR;
    }

    // RAII guard so every exit path (including ESC and Enter) frees the window.
    struct WindowGuard
    {
        WINDOW *pWin;
        ~WindowGuard()
        {
            if (pWin != nullptr)
            {
                delwin(pWin);
            }
        }
    } guard {pTmpWin};

    const int inputRow = static_cast<int>(height) - 2;
    const int inputCol = 2;
    const uint32_t inputWidth = (width > 4) ? (width - 4) : 0;

    setbackground(pTmpWin, COLOR_BLACK, COLOR_WHITE);
    box(pTmpWin, 0, 0);
    if (height >= 3)
    {
        mvwprintw(pTmpWin, 1, inputCol, "%s", prompt);
    }
    setcolor(pTmpWin, COLOR_BRIGHT_WHITE, COLOR_BLACK);
    mvwprintw(pTmpWin,
        inputRow,
        inputCol,
        "%-*s",
        static_cast<int>(inputWidth),
        " ");
    wmove(pTmpWin, inputRow, inputCol);
    wrefresh(pTmpWin);

    int n = 0;
    Status_t status = STATUS_ERROR;
    for (;;)
    {
        const int ch = wgetch(pTmpWin);

        if ((ch == '\n') || (ch == KEY_ENTER))
        {
            status = STATUS_OK;
            break;
        }
        else if ((ch == 0x8) || (ch == KEY_BACKSPACE) || (ch == 0x7f))
        {
            if (n > 0)
            {
                n--;
                str[n] = 0;

                int x = 0;
                int y = 0;
                getyx(pTmpWin, y, x);
                if (x > inputCol)
                {
                    mvwaddch(pTmpWin, y, x - 1, ' ');
                    wmove(pTmpWin, y, x - 1);
                }
            }
        }
        else if (ch == 0x1b) // escape
        {
            status = STATUS_ERROR;
            break;
        }
        else if (IsValidChar(ch))
        {
            if (n < static_cast<int>(maxLen) - 1)
            {
                waddch(pTmpWin, ch);
                str[n++] = static_cast<char>(ch);
                str[n] = 0;
            }
        }
    }

    // Clear the dialog area before destroying the window so the page beneath is
    // repainted instead of leaving stale box characters behind.
    werase(pTmpWin);
    wrefresh(pTmpWin);
    return status;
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
