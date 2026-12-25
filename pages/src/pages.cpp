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
#include "page_list.h"
#include "page_log.h"
#include "page_options.h"
#include "page_raw.h"
#include "page_stats.h"
#include "draw_common.h"
#include <algorithm>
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

static bool g_terminalRestored = false;

static void OnTerminationSignal(int signalNumber)
{
    const int savedErrno = errno;
    g_terminationSignal = signalNumber;
    if (g_signalPipe[1] >= 0)
    {
        const unsigned char signalByte =
            static_cast<unsigned char>(signalNumber);
        const ssize_t written =
            write(g_signalPipe[1], &signalByte, sizeof(signalByte));
        (void)written;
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

WINDOW *NcursesSession::Begin()
{
    if (m_active)
    {
        return stdscr;
    }

    WINDOW *pWin = initscr();
    m_active = (pWin != NULL);
    return pWin;
}

void NcursesSession::End()
{
    if (!m_active)
    {
        return;
    }
    m_active = false;
    RestoreTerminal();
}

void RestoreTerminal()
{
    // Function-local guard keeps repeated calls from ending ncurses more than
    // once. This is only called from normal code, never from a signal handler.
    static bool restored = false;
    if (restored || g_terminalRestored)
    {
        return;
    }
    restored = true;
    g_terminalRestored = true;
    endwin();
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

    char msg[1024];

    snprintf(msg, sizeof(msg),
        "%s\n"
        "\n"
        "Network Sniffer\n"
        "Version %s\n"
        "Config: %s\n"
        "Rows: %02u Cols: %02u\n"
        "\n"
        "Copyright (c) 2023 David Verbree\n"
        "\n"
        "MIT License. See LICENSE file for full license text.\n",
        g_shark,
        VERSION,
        m_data.GetConfigFilePath().c_str(),
        m_pageRows,
        m_pageCols);

    uint32_t row = 0;
    uint32_t col = 0;

    SetThemeColor(THEME_COLOR_HEADER_FG, THEME_COLOR_PRIMARY_BG);

    for (uint32_t i = 0; i < strlen(msg); i++)
    {
        switch (msg[i])
        {
        default:
            if ((row < m_pageRows) && (col < m_pageCols))
            {
                mvwaddch(m_pWin, row, col, msg[i]);
            }
            col++;
            break;
        case '\n':
            row++;
            col = 0;
            break;
        }
    }

    wrefresh(m_pWin);
    sleep(1);
}

#define WIDTH  80
#define HEIGHT 25

// ncurses assigns the numeric codes for kUP5/kDN5/kHOM5/... dynamically from
// the terminfo entry (and they differ by build and by terminal). Hard-coded
// values therefore only work on the machine they were captured on. Bind the
// escape sequences to our own stable codes instead; define_key() overrides
// ncurses' built-in mappings, so modified navigation keys work with any TERM.
static void DefineControlKeys(void)
{
    define_key("\033[1;5A", KEY_CTRL_UP);
    define_key("\033[1;5B", KEY_CTRL_DN);
    define_key("\033[1;5H", KEY_CTRL_HOME);
    define_key("\033[1;5F", KEY_CTRL_END);
    define_key("\033[5;5~", KEY_CTRL_PGUP);
    define_key("\033[6;5~", KEY_CTRL_PGDN);

    // Older terminals omit the "1;" modifier on modified cursor keys.
    define_key("\033[5A", KEY_CTRL_UP);
    define_key("\033[6B", KEY_CTRL_DN);
}

Pages::Pages(Data &data) : m_data(data)
{
    m_pWin = m_session.Begin();

    if (ColorsEnabled())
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

    DefineControlKeys();

    // Restore normal stdout functionality
    setvbuf(stdout, NULL, _IOLBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);

    mousemask(ALL_MOUSE_EVENTS, NULL);

    m_pageCols = COLS;
    m_pageRows = LINES;

    ShowSplash();

    BuildPages();
}

void Pages::BuildPages()
{
    const std::string currentTitle =
        (m_pCurrentPage != nullptr) ? m_pCurrentPage->Title() : std::string();

    for (PageBase *pPage: m_pages)
    {
        delete pPage;
    }
    m_pages.clear();
    m_pCurrentPage = nullptr;

    m_pages.push_back(new PageIfaces(m_pWin, m_pageRows, m_pageCols, m_data));

    for (const auto &pTableCfg: m_data.Config.Tables)
    {
        m_pages.push_back(new PageView(m_pWin,
            m_pageRows,
            m_pageCols,
            m_data,
            pTableCfg.get()));
    }

    m_pages.push_back(new PageRaw(m_pWin, m_pageRows, m_pageCols, m_data));
    m_pages.push_back(new PageList(m_pWin, m_pageRows, m_pageCols, m_data));
    m_pages.push_back(new PageLog(m_pWin, m_pageRows, m_pageCols, m_data));
    m_pages.push_back(new PageStats(m_pWin, m_pageRows, m_pageCols, m_data));
    m_pages.push_back(new PageOptions(m_pWin, m_pageRows, m_pageCols, m_data));
    m_pages.push_back(new PageHelp(m_pWin, m_pageRows, m_pageCols, m_data));

    m_pageIdx = 0;
    ChangePage(currentTitle);
    if (m_pCurrentPage == nullptr)
    {
        m_pageIdx = 0;
        m_pCurrentPage = m_pages[m_pageIdx];
    }
    m_refreshPage = true;
}

Pages::~Pages()
{
    for (PageBase *pPage: m_pages)
    {
        delete pPage;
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

    if (m_data.CapturingCount() > 0)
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
    const uint32_t Mbps =
        (uint32_t)(m_data.Stats.WireBandwidth() / 1000000u);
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
        const uint32_t strLen = static_cast<uint32_t>(strlen(str));
        const uint32_t startCol = (m_pageCols > strLen) ?
            (m_pageCols - strLen) / 2 :
            0;
        if (m_pageCols > 0)
        {
            mvwaddnstr(m_pWin,
                GetInputRow(),
                static_cast<int>(startCol),
                str,
                static_cast<int>(std::min<uint32_t>(strLen, m_pageCols)));
        }
    }

    SetThemeColor(THEME_COLOR_STATUS_FG, THEME_COLOR_STATUS_BG);
}

namespace
{
// One mode-bar slot. Drawing and hit testing share these helpers so a click on
// a slot boundary can never select the previous or next page.
constexpr int MODE_SLOT_WIDTH = 6;
constexpr int MODE_BAR_START_COL = 1;

int ModeSlotStart(uint32_t idx)
{
    return MODE_BAR_START_COL + static_cast<int>(idx) * MODE_SLOT_WIDTH;
}

std::string BuildModeSlot(const std::string &title)
{
    std::string slot(static_cast<size_t>(MODE_SLOT_WIDTH), ' ');
    const std::string clipped =
        ClipToWidth(title, static_cast<uint32_t>(MODE_SLOT_WIDTH));
    const size_t pad =
        (static_cast<size_t>(MODE_SLOT_WIDTH) - clipped.size()) / 2;
    slot.replace(pad, clipped.size(), clipped);
    return slot;
}
} // namespace

bool Pages::OnModeBarClicked(int c)
{
    for (uint32_t idx = 0; idx < m_pages.size(); ++idx)
    {
        const int start = ModeSlotStart(idx);
        if ((c >= start) && (c < (start + MODE_SLOT_WIDTH)))
        {
            ChangePage(idx);
            return true;
        }
    }
    return false;
}

void Pages::DrawModeBar()
{
    const int row = MAIN_MODE_ROW;

    SetThemeColor(THEME_COLOR_MENU_FG, THEME_COLOR_MENU_BG);
    if (m_pageCols > 0)
    {
        mvwprintw(m_pWin, row, 0, "%-*s", static_cast<int>(m_pageCols), " ");
    }

    for (uint32_t idx = 0; idx < m_pages.size(); ++idx)
    {
        const int start = ModeSlotStart(idx);
        if (start >= static_cast<int>(m_pageCols))
        {
            break;
        }

        if (m_pageIdx == idx)
        {
            SetThemeColor(THEME_COLOR_MENU_SELECTED_FG,
                THEME_COLOR_MENU_SELECTED_BG);
        }
        else
        {
            SetThemeColor(THEME_COLOR_MENU_FG, THEME_COLOR_MENU_BG);
        }

        const std::string slot = BuildModeSlot(m_pages[idx]->Title());
        const int width = std::min<int>(MODE_SLOT_WIDTH,
            static_cast<int>(m_pageCols) - start);
        mvwaddnstr(m_pWin, row, start, slot.c_str(), width);
    }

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
                // Defer until OnKeyPress returns so the page handling this key
                // is not destroyed while its method is still on the stack.
                m_rebuildPages = true;
                m_refreshPage = true;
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

static bool IsEscapeKeyComplete(const int *keySeq, int seqCnt)
{
    if ((seqCnt <= 0) || (keySeq[0] != ASCII_KEY_ESC))
    {
        return false;
    }
    if (seqCnt < 2)
    {
        // A lone ESC may just be the first byte of a longer sequence. Keep
        // reading until a full sequence is recognised (or getch() returns ERR
        // in nodelay mode); a genuine lone ESC is still dispatched as-is once
        // input stops.
        return false;
    }
    if (keySeq[1] != ASCII_KEY_LBRACK)
    {
        return true;
    }
    if (seqCnt == 2)
    {
        return false;
    }
    if (seqCnt == 3)
    {
        const int key = keySeq[2];
        return (key == 'A') || (key == 'B') ||
            (key == 'H') || (key == 'F') || (key == 48) || (key == 46);
    }

    // Modifier sequences are only complete once the final character arrived.
    return seqCnt >= 6;
}

static int EscapeKeyToSpecial(const int *keySeq, int seqCnt)
{
    const int key = keySeq[seqCnt - 1];

    if (keySeq[0] != ASCII_KEY_ESC)
    {
        return 0;
    }
    if (keySeq[1] != ASCII_KEY_LBRACK)
    {
        return 0;
    }

    if ((seqCnt == 3) ||
        ((seqCnt >= 6) && (keySeq[2] == '1') && (keySeq[3] == ';') &&
            ((keySeq[4] == '5') || (keySeq[4] == '6'))))
    {
        switch (key)
        {
        case 'B':
            return KEY_CTRL_DN;
        case 'A':
            return KEY_CTRL_UP;
        case 'H':
        case 48:
            return KEY_CTRL_HOME;
        case 'F':
        case 46:
            return KEY_CTRL_END;
        default:
            break;
        }
    }

    return 0;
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

            if (seqCnt >= 6)
            {
                int specialKey = EscapeKeyToSpecial(keySeq, seqCnt);
                if (specialKey != 0)
                {
                    keySeq[0] = specialKey;
                    seqCnt = 1;
                }
                break;
            }

            // Only stop once a complete sequence has been consumed, so that
            // 6-byte modifier sequences (e.g. ESC [ 1 ; 5 A) are reachable.
            if (IsEscapeKeyComplete(keySeq, seqCnt))
            {
                int specialKey = EscapeKeyToSpecial(keySeq, seqCnt);
                if (specialKey != 0)
                {
                    keySeq[0] = specialKey;
                    seqCnt = 1;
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

        if (m_rebuildPages)
        {
            m_rebuildPages = false;
            BuildPages();
            m_pCurrentPage->NoticeMsg("(Re)loaded config from file");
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
        m_pCurrentPage->DrawNotice();

        wrefresh(m_pWin);

        usleep(50000);
    }
    m_session.End();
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
