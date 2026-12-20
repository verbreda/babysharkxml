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

#include "pages.h"
#include "page_view.h"

#include "data.h"
#include "page_help.h"
#include "page_ifaces.h"
#include "page_log.h"
#include "page_options.h"
#include "page_raw.h"
#include "page_stats.h"
#include <cerrno>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

static int g_signalPipe[2] = {-1, -1};
static volatile sig_atomic_t g_terminationSignal = 0;
static const int g_handledSignals[] = {SIGTERM, SIGHUP, SIGINT};
static struct sigaction g_previousSignalActions[
    sizeof(g_handledSignals) / sizeof(g_handledSignals[0])];
static size_t g_installedSignalCount = 0;

static void OnTerminationSignal(int signalNumber)
{
    const int savedErrno = errno;
    g_terminationSignal = signalNumber;
    if (g_signalPipe[1] >= 0)
    {
        const unsigned char signalByte =
            static_cast<unsigned char>(signalNumber);
        (void)write(g_signalPipe[1], &signalByte, sizeof(signalByte));
    }
    errno = savedErrno;
}

bool InstallTerminationSignalHandlers()
{
    const size_t signalCount =
        sizeof(g_handledSignals) / sizeof(g_handledSignals[0]);
    if (g_installedSignalCount == signalCount)
    {
        return true;
    }
    if (g_signalPipe[0] < 0 && pipe(g_signalPipe) != 0)
    {
        return false;
    }

    for (int descriptor: g_signalPipe)
    {
        const int statusFlags = fcntl(descriptor, F_GETFL, 0);
        const int descriptorFlags = fcntl(descriptor, F_GETFD, 0);
        if (statusFlags < 0 || descriptorFlags < 0 ||
            fcntl(descriptor, F_SETFL, statusFlags | O_NONBLOCK) < 0 ||
            fcntl(descriptor, F_SETFD, descriptorFlags | FD_CLOEXEC) < 0)
        {
            close(g_signalPipe[0]);
            close(g_signalPipe[1]);
            g_signalPipe[0] = g_signalPipe[1] = -1;
            return false;
        }
    }

    struct sigaction action = {};
    action.sa_handler = OnTerminationSignal;
    sigemptyset(&action.sa_mask);

    g_terminationSignal = 0;
    unsigned char staleByte = 0;
    while (read(g_signalPipe[0], &staleByte, sizeof(staleByte)) > 0)
    {
    }

    for (size_t i = 0; i < signalCount; ++i)
    {
        if (sigaction(g_handledSignals[i], &action,
                &g_previousSignalActions[i]) != 0)
        {
            while (g_installedSignalCount > 0)
            {
                --g_installedSignalCount;
                sigaction(g_handledSignals[g_installedSignalCount],
                    &g_previousSignalActions[g_installedSignalCount], nullptr);
            }
            return false;
        }
        ++g_installedSignalCount;
    }
    return true;
}

int ConsumeTerminationSignal()
{
    if (g_signalPipe[0] >= 0)
    {
        unsigned char signalByte = 0;
        while (read(g_signalPipe[0], &signalByte, sizeof(signalByte)) > 0)
        {
            // Drain the pipe; the sig_atomic_t stores the last signal.
        }
    }
    return static_cast<int>(g_terminationSignal);
}

int TerminationSignal()
{
    return static_cast<int>(g_terminationSignal);
}

void ShutdownTerminationSignalHandlers()
{
    while (g_installedSignalCount > 0)
    {
        --g_installedSignalCount;
        sigaction(g_handledSignals[g_installedSignalCount],
            &g_previousSignalActions[g_installedSignalCount], nullptr);
    }
    // Keep the pipe descriptors open: a handler that was already running on
    // another thread may still be writing to the pipe while dispositions are
    // restored. The process reclaims them at exit.
}

static const char *g_shark =
    " ____          ______     __   _____ _    _          _____  _  __\n"
    "|  _ \\   /\\   |  _ \\ \\   / /  / ____| |  | |   /\\   |  __ \\| |/ /\n"
    "| |_) | /  \\  | |_) \\ \\_/ /  | (___ | |__| |  /  \\  | |__) | ' / \n"
    "|  _ < / /\\ \\ |  _ < \\   /    \\___ \\|  __  | / /\\ \\ |  _  /|  <  \n"
    "| |_) / ____ \\| |_) | | |     ____) | |  | |/ ____ \\| | \\ \\| . \\ \n"
    "|____/_/    \\_\\____/  |_|    |_____/|_|  |_/_/    \\_\\_|  "
    "\\_\\_|\\_\\\n";

void Pages::ShowSplash(void)
{
    wclear(m_pWin);
    wmove(m_pWin, 0, 0);

#if 0
    int c = 0;
    int r = 0;

    wprintw(m_pWin, "Colors: %d ColorPairs %d", COLORS, COLOR_PAIRS);
    r++;

    for (int bg = 0; bg < 8; bg++)
    {
        if(bg % 2 ==0)
        {
            c = 0;
            r++;
        }

        wmove(m_pWin, r, c);
        for (int fg = 0; fg < 8; fg++)
        {
            wattron(m_pWin, COLOR_PAIR(colornum(fg, bg)));
            wprintw(m_pWin, "%02d", colornum(fg, bg));
            c+=2;
            wattroff(m_pWin, COLOR_PAIR(colornum(fg, bg)));
            waddch(m_pWin, ' ');
            c++;
        }
    }
    r++;

    wattron(m_pWin, A_BOLD);
    for (int bg = 0; bg < 8; bg++)
    {
        if(bg % 2 ==0)
        {
            c = 0;
            r++;
        }

        wmove(m_pWin, r, c);
        for (int fg = 0; fg < 8; fg++)
        {
            wattron(m_pWin, COLOR_PAIR(colornum(fg, bg)));
            wprintw(m_pWin, "%02d", colornum(fg, bg));
            c+=2;
            wattroff(m_pWin, COLOR_PAIR(colornum(fg, bg)));
            waddch(m_pWin, ' ');
            c++;
        }
    }
    r++;

    wattroff(m_pWin, A_BOLD);

    while(getch() == -1)
    {
        sleep(1);
    }
#endif

    char msg[1024];

    sprintf(msg,
        "%s\n"
        "\n"
        "Network Sniffer\n"
        "Version " VERSION "\n"
        "Config: %s\n"
        "Rows: %02u Cols: %02u\n"
        "\n"
        "Copyright (c) 2023 David Verbree\n"
        "\n"
        "MIT License. See LICENSE file for full license text.\n",
        g_shark,
        m_data.GetConfigFilePath().c_str(),
        m_pageRows,
        m_pageCols);

    uint32_t row = 0;
    uint32_t col = 0;

    SetThemeColor(THEME_COLOR_NORMAL_FG, THEME_COLOR_PRIMARY_BG);

    for (uint32_t i = 0; i < strlen(msg); i++)
    {

        switch (msg[i])
        {
        default:
            mvwaddch(m_pWin, row, col++, msg[i]);
            break;
        case '\n':
            row++;
            col = 0;
            break;
        }
    }

    col = 0;
    row++;

    wmove(m_pWin, row, col);

    for (int bg = 0; bg < 8; bg++)
    {
        wmove(m_pWin, row, col);

        wattroff(m_pWin, A_BOLD);
        for (int fg = 0; fg < 8; fg++)
        {
            wattron(m_pWin, COLOR_PAIR(colornum(fg, bg)));
            wprintw(m_pWin, " %02d ", colornum(fg, bg));
            col += 4;
            wattroff(m_pWin, COLOR_PAIR(colornum(fg, bg)));
        }
        wattron(m_pWin, A_BOLD);
        for (int fg = 0; fg < 8; fg++)
        {
            wattron(m_pWin, COLOR_PAIR(colornum(fg, bg)));
            wprintw(m_pWin, " %02d ", colornum(fg, bg));
            col += 4;
            wattroff(m_pWin, COLOR_PAIR(colornum(fg, bg)));
        }

        row++;
        col = 0;
    }
    row++;
    wattroff(m_pWin, A_BOLD);

    wrefresh(m_pWin);
    while (wgetch(m_pWin) == -1)
        ;
}

#define WIDTH  80
#define HEIGHT 25

Pages::Pages(Data &data) : m_data(data)
{
    m_pWin = initscr();

    if (has_colors())
    {
        use_default_colors();
        start_color();
        init_colorpairs();

        setbackground(m_pWin,
            GetConfig().GetThemeColor(THEME_COLOR_NORMAL_FG),
            GetConfig().GetThemeColor(THEME_COLOR_PRIMARY_BG));
    }

    // raw();  //instead of cbreak(); so we can capture ctrl-c and exit
    // gracefully
    raw();
    // cbreak();
    noecho();
    meta(m_pWin, TRUE);

    keypad(m_pWin, TRUE);
    nodelay(m_pWin, TRUE);

    // Restore normal stdout functionality
    setvbuf(stdout, NULL, _IOLBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);

    mousemask(ALL_MOUSE_EVENTS, NULL);

    m_pageCols = COLS;
    m_pageRows = LINES;

    ShowSplash();

    m_pages.push_back(new PageIfaces(m_pWin, m_pageRows, m_pageCols, m_data));

    for (uint32_t i = 0; i < m_data.Config.Tables.size(); i++)
    {
        m_pages.push_back(new PageView(m_pWin,
            m_pageRows,
            m_pageCols,
            m_data,
            m_data.Config.Tables[i]));
    }

    m_pages.push_back(new PageRaw(m_pWin, m_pageRows, m_pageCols, m_data));
    m_pages.push_back(new PageLog(m_pWin, m_pageRows, m_pageCols, m_data));
    m_pages.push_back(new PageStats(m_pWin, m_pageRows, m_pageCols, m_data));
    m_pages.push_back(new PageOptions(m_pWin, m_pageRows, m_pageCols, m_data));
    m_pages.push_back(new PageHelp(m_pWin, m_pageRows, m_pageCols, m_data));

    m_pageIdx = 0;
    m_pCurrentPage = m_pages[m_pageIdx];
    m_refreshPage = true;
}

Pages::~Pages()
{
    for (uint32_t idx = 0; idx < m_pages.size(); ++idx)
    {
        delete m_pages[idx];
    }
}

void Pages::Resize(uint32_t rows, uint32_t cols)
{
    m_pageRows = rows;
    m_pageCols = cols;

    for (uint32_t idx = 0; idx < m_pages.size(); ++idx)
    {
        m_pages[idx]->Resize(rows, cols);
    }
}

void Pages::DrawStatusBar()
{
    SetThemeColor(THEME_COLOR_STATUS_FG, THEME_COLOR_STATUS_BG);
    mvwprintw(m_pWin, GetStatusRow(), 0, "%-*s", m_pageCols, " ");

    SetThemeColor(THEME_COLOR_STATUS_FG, THEME_COLOR_STATUS_BG);
    mvwprintw(m_pWin, GetStatusRow(), 0, "RX: ");

    if (m_data.Ports.CapturingCount() > 0)
    {
        SetThemeColor(THEME_COLOR_STATUS_ENABLE_FG, THEME_COLOR_STATUS_BG);
        wprintw(m_pWin, "%-3s", "on");
    }
    else
    {
        SetThemeColor(THEME_COLOR_STATUS_DISABLE_FG, THEME_COLOR_STATUS_BG);
        wprintw(m_pWin, "%-3s", "off");
    }

    SetThemeColor(THEME_COLOR_STATUS_FG, THEME_COLOR_STATUS_BG);
    wprintw(m_pWin, " cnt: ");

    // SetThemeColor(THEME_COLOR_MENU_SELECTED_FG,
    // THEME_COLOR_MENU_SELECTED_BG);
    wprintw(m_pWin, "%7lu", m_data.Stats.TotalPkts());

    // SetThemeColor(THEME_COLOR_STATUS_FG, THEME_COLOR_STATUS_BG);
    wprintw(m_pWin, " Mbps: ");

    // SetThemeColor(THEME_COLOR_MENU_SELECTED_FG,
    // THEME_COLOR_MENU_SELECTED_BG);
    uint32_t Mbps = (uint32_t)(m_data.Stats.WireBandwidth() / 1000000u);
    wprintw(m_pWin, "%4u", Mbps);

    // SetThemeColor(THEME_COLOR_STATUS_FG, THEME_COLOR_STATUS_BG);
    wprintw(m_pWin, " TX: ");

    if (m_data.Ports.TransmittingCount() > 0)
    {
        SetThemeColor(THEME_COLOR_STATUS_ENABLE_FG, THEME_COLOR_STATUS_BG);
        wprintw(m_pWin, "%-3s", "on");
    }
    else
    {
        SetThemeColor(THEME_COLOR_STATUS_DISABLE_FG, THEME_COLOR_STATUS_BG);
        wprintw(m_pWin, "%-3s", "off");
    }

    SetThemeColor(THEME_COLOR_STATUS_FG, THEME_COLOR_STATUS_BG);
    wprintw(m_pWin, " cnt: ");

    // SetThemeColor(THEME_COLOR_MENU_SELECTED_FG,
    // THEME_COLOR_MENU_SELECTED_BG);
    wprintw(m_pWin, "%7lu", m_data.TxStats.TotalPkts());

    // SetThemeColor(THEME_COLOR_STATUS_FG, THEME_COLOR_STATUS_BG);
    wprintw(m_pWin, " Mbps: ");

    // SetThemeColor(THEME_COLOR_MENU_SELECTED_FG,
    // THEME_COLOR_MENU_SELECTED_BG);
    Mbps = (uint32_t)(m_data.TxStats.WireBandwidth() / 1000000u);
    wprintw(m_pWin, "%4u", Mbps);

    // SetThemeColor(THEME_COLOR_STATUS_FG, THEME_COLOR_STATUS_BG);
    wprintw(m_pWin, " Mouse: ");
    if (m_data.IsMouseEnabled())
    {
        SetThemeColor(THEME_COLOR_STATUS_ENABLE_FG, THEME_COLOR_STATUS_BG);
        wprintw(m_pWin, "%-3s", "on");
    }
    else
    {
        SetThemeColor(THEME_COLOR_STATUS_DISABLE_FG, THEME_COLOR_STATUS_BG);
        wprintw(m_pWin, "%-3s", "off");
    }

    if (m_data.IsPaused())
    {
        setcolor(m_pWin,
            COLOR_BRIGHT_RED,
            GetConfig().GetThemeColor(THEME_COLOR_PRIMARY_BG));
        wattron(m_pWin, A_BLINK);
        const char str[] = " Screen updates paused ";
        mvwprintw(m_pWin,
            GetInputRow(),
            m_pageCols / 2 - strlen(str) / 2,
            "%s",
            str);
    }

    SetThemeColor(THEME_COLOR_STATUS_FG, THEME_COLOR_STATUS_BG);
}

bool Pages::OnModeBarClicked(int c)
{
    int col = 1;

    for (uint32_t idx = 0; idx < m_pages.size(); ++idx)
    {
        if ((c >= col) && (c <= (col + 6)))
        {
            ChangePage(idx);
            return true;
        }
        col += 6;
    }
    return false;
}

void Pages::DrawModeBar()
{
    int row = MAIN_MODE_ROW;
    int col = 0;

    SetThemeColor(THEME_COLOR_MENU_FG, THEME_COLOR_MENU_BG);
    mvwprintw(m_pWin, row, col, "  %-*s", 1, " ");
    col = 1;

    for (uint32_t idx = 0; idx < m_pages.size(); ++idx)
    {
        if (m_pageIdx == idx)
        {
            SetThemeColor(THEME_COLOR_MENU_SELECTED_FG,
                THEME_COLOR_MENU_SELECTED_BG);
        }
        else
        {
            SetThemeColor(THEME_COLOR_MENU_FG, THEME_COLOR_MENU_BG);
        }

        uint32_t pad = (8 - m_pages[idx]->Title().size()) / 2;
        mvwprintw(m_pWin,
            row,
            col,
            " %*s%*s",
            pad,
            m_pages[idx]->Title().c_str(),
            pad,
            " ");

        col += 6;
    }

    SetThemeColor(THEME_COLOR_MENU_FG, THEME_COLOR_MENU_BG);
    mvwprintw(m_pWin, row, col, "  %-*s", m_pageCols - col - 2, " ");
    SetThemeColor(THEME_COLOR_NORMAL_FG, THEME_COLOR_PRIMARY_BG);
}

bool Pages::OnMouseEvent(const MEVENT &event)
{
    if (m_data.IsMouseEnabled())
    {

        if ((event.y == MAIN_MODE_ROW) && (event.bstate == BUTTON1_CLICKED))
        {
            return OnModeBarClicked(event.x);
        }
        if (m_pCurrentPage->OnMouseEvent(event))
        {
            return true;
        }

        // m_pCurrentPage->NoticeMsg("Row: %d Col: %d Event: 0x%x", event.y,
        // event.x, event.bstate);
    }

    return false;
}

bool Pages::OnKeyPress(int ch)
{
    bool retval = false;
    // If consumed by the page, do not do further processing
    if (m_pCurrentPage->OnKeyPress(ch))
    {
        m_refreshPage = true;
    }
    else
    {
        switch (ch)
        {
        case 'U':
            if (m_data.IsMouseEnabled())
            {
                m_data.SetMouseDisabled();
            }
            else
            {
                m_data.SetMouseEnabled();
            }
            break;

        case KEY_RESIZE:
            Resize(LINES, COLS);
            m_refreshPage = true;
            break;

        case ctrl('c'):
        case 'Q':
        case 'q':
            m_data.StopThreads();
            break;

        case '?':
            ChangePage(PAGE_NAME_HELP);
            m_refreshPage = true;
            break;

        case KEY_LEFT:
            ChangePage(m_pageIdx - 1);
            m_refreshPage = true;
            break;

        case KEY_RIGHT:
            ChangePage(m_pageIdx + 1);
            m_refreshPage = true;
            break;

        case 'L':
            if (m_data.LoadConfig() == STATUS_OK)
            {
                m_pCurrentPage->NoticeMsg("(Re)loaded config from file");
            }
            else
            {
                m_pCurrentPage->ErrorMsg(
                    "ERROR: unable to load config from file");
            }
            break;

        case 'S':
            if (m_data.SaveConfig() == STATUS_OK)
            {
                m_pCurrentPage->NoticeMsg("Saved config to file");
            }
            else
            {
                m_pCurrentPage->ErrorMsg(
                    "ERROR: unable to save config to file");
            }
            break;

        case 'p':
            if (m_data.IsPaused())
            {
                m_data.Resume();
            }
            else
            {
                m_data.Pause();
            }
            break;

        default:
            // m_pCurrentPage->NoticeMsg("Unknown command: %d", ch);
            break;
        }
    }

    retval = m_refreshPage;
    return retval;
}

void Pages::GuiThread(void)
{
    m_refreshPage = true;

    ChangePage(PAGE_NAME_IFACES);

    while (m_data.IsRunning())
    {
        if (ConsumeTerminationSignal() != 0)
        {
            m_data.StopThreads();
            break;
        }

        int seqCnt = 0;
        int keySeq[6] = {0};

        int ch;
        while (ERR != (ch = getch()))
        {
            keySeq[seqCnt++] = ch;
            // printf("Seq: %u Key: 0x%04x ", seqCnt, ch);
            if (seqCnt >= 6)
            {
                // Check for asci sequence
                if ((keySeq[0] == ASCII_KEY_ESC) && (keySeq[1] == '[') &&
                    (keySeq[2] == '1') && (keySeq[3] == ';') &&
                    (keySeq[4] == '5'))
                {
                    if (keySeq[5] == 'B')
                    {
                        keySeq[0] = KEY_CTRL_DN;
                        seqCnt = 1;
                    }
                    else if (keySeq[5] == 'A')
                    {
                        keySeq[0] = KEY_CTRL_UP;
                        seqCnt = 1;
                    }
                    else if (keySeq[5] == 48)
                    {
                        keySeq[0] = KEY_CTRL_HOME;
                        seqCnt = 1;
                    }
                    else if (keySeq[5] == 46)
                    {
                        keySeq[0] = KEY_CTRL_END;
                        seqCnt = 1;
                    }
                }

                break;
            }
            else if (seqCnt == 3)
            {
                if ((keySeq[0] == ASCII_KEY_ESC) && (keySeq[1] == '['))
                {
                    if (keySeq[2] == 'B')
                    {
                        keySeq[0] = KEY_CTRL_DN;
                        seqCnt = 1;
                    }
                    else if (keySeq[2] == 'A')
                    {
                        keySeq[0] = KEY_CTRL_UP;
                        seqCnt = 1;
                    }
                    else if (keySeq[2] == 48)
                    {
                        keySeq[0] = KEY_CTRL_HOME;
                        seqCnt = 1;
                    }
                    else if (keySeq[2] == 46)
                    {
                        keySeq[0] = KEY_CTRL_END;
                        seqCnt = 1;
                    }
                }
                break;
            }
        }

        for (int i = 0; i < seqCnt; i++)
        {
            if (keySeq[i] == KEY_MOUSE)
            {
                MEVENT event;
                if (getmouse(&event) == OK)
                {
                    if (OnMouseEvent(event))
                    {
                        m_refreshPage = true;
                    }
                }
            }
            else
            {
                if (OnKeyPress(keySeq[i]))
                {
                    m_refreshPage = true;
                }
            }
        }

        if (!m_data.IsPaused())
        {
            m_data.Streams.RemoveOld(ENTRY_EXPIRE_MS);
            m_data.UpdateStats();
        }

        if (m_refreshPage)
        {
            m_refreshPage = false;
            wclear(m_pWin);
            setbackground(m_pWin,
                GetConfig().GetThemeColor(THEME_COLOR_NORMAL_FG),
                GetConfig().GetThemeColor(THEME_COLOR_PRIMARY_BG));

            DrawModeBar();
            m_pCurrentPage->DrawHeaders();
        }

        m_pCurrentPage->DrawData();
        DrawStatusBar();

        wrefresh(m_pWin);

        usleep(50000);
    }
    endwin();
}

void Pages::ChangePage(uint32_t newpage)
{
    if (newpage < m_pages.size())
    {
        m_pCurrentPage = m_pages[newpage];
        m_pageIdx = newpage;
    }
}

void Pages::ChangePage(const std::string &name)
{
    for (uint32_t idx = 0; idx < m_pages.size(); ++idx)
    {
        if (m_pages[idx]->Title() == name)
        {
            m_pCurrentPage = m_pages[idx];
            m_pageIdx = idx;
            break;
        }
    }
}

void Pages::SetThemeColor(ThemeColor fg, ThemeColor bg)
{
    if (has_colors())
    {
        setcolor(m_pWin,
            GetConfig().GetThemeColor(fg),
            GetConfig().GetThemeColor(bg));
    }
    else
    {
        switch (fg)
        {
        case THEME_COLOR_HIGHLIGHTED_FG:
        case THEME_COLOR_MENU_SELECTED_FG:
        case THEME_COLOR_SELECTED_FG:
            wattron(m_pWin, A_STANDOUT);
            break;

        default:
            wattroff(m_pWin, A_STANDOUT);
            break;
        };
    }
}
