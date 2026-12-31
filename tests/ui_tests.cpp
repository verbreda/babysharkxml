// ncurses-backed tests for the table/chart widgets and the page layer. The
// pages are driven directly through an off-screen terminal created with
// newterm(), so no real tty is required.
#include "chart.h"
#include "config.h"
#include "data.h"
#include "draw_common.h"
#include "logstore.h"
#include "page_base.h"
#include "page_help.h"
#include "page_ifaces.h"
#include "page_list.h"
#include "page_log.h"
#include "page_options.h"
#include "page_raw.h"
#include "page_stats.h"
#include "page_view.h"
#include "table.h"
#include "table_cfg.h"

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace
{

int g_failures = 0;

void Check(bool condition, const std::string &message)
{
    if (!condition)
    {
        std::cerr << "FAIL: " << message << '\n';
        ++g_failures;
    }
}

// Concrete TableDef used to exercise the shared table drawing/layout code.
class TestTable : public TableDef
{
    uint32_t m_rows;
    uint32_t m_cols;
    int32_t m_selected;

  public:
    TestTable(ConfigData &config, uint32_t rows, uint32_t cols) :
        TableDef(config, 3, rows, cols),
        m_rows(5),
        m_cols(2),
        m_selected(1)
    {
    }

    int32_t GetSelectedIdx() override
    {
        return m_selected;
    }

    uint32_t GetColumnWidth(uint32_t colIdx) override
    {
        return colIdx == 0 ? 10 : 6;
    }

    Align GetColumnAlignment(uint32_t colIdx) override
    {
        return colIdx == 0 ? AlignLeft : AlignRight;
    }

    std::string GetColumnHeader1(uint32_t colIdx) override
    {
        return colIdx == 0 ? "Name" : "Val";
    }

    std::string GetColumnHeader2(uint32_t colIdx) override
    {
        return colIdx == 0 ? "n" : "v";
    }

    uint32_t GetHeaderCount() override
    {
        return 2;
    }

    uint32_t GetRowsPerEntry() override
    {
        return 2;
    }

    uint32_t GetRowCount() override
    {
        return m_rows;
    }

    uint32_t GetColumnCount() override
    {
        return m_cols;
    }

    std::string GetCellStringData(uint32_t entryIdx,
        uint32_t line,
        uint32_t colIdx) override
    {
        return "e" + std::to_string(entryIdx) + "l" + std::to_string(line) +
            "c" + std::to_string(colIdx) + "long-value";
    }

    ThemeColor GetCellForeColor(uint32_t, uint32_t) override
    {
        return THEME_COLOR_NORMAL_FG;
    }
};

MEVENT MakeMouse(unsigned long bstate, int x, int y)
{
    MEVENT event{};
    event.bstate = bstate;
    event.x = x;
    event.y = y;
    return event;
}

void DriveKeys(PageBase &page, const std::vector<int> &keys)
{
    for (int key: keys)
    {
        page.OnKeyPress(key);
    }
}

const std::vector<int> &NavKeys()
{
    static const std::vector<int> keys = {
        KEY_HOME,
        KEY_END,
        KEY_PPAGE,
        KEY_NPAGE,
        KEY_UP,
        KEY_DOWN,
        KEY_CTRL_UP,
        KEY_CTRL_UP_2,
        KEY_CTRL_DN,
        KEY_CTRL_DN_2,
        KEY_CTRL_HOME,
        KEY_CTRL_HOME_2,
        KEY_CTRL_END,
        KEY_CTRL_END_2,
        KEY_CTRL_PGUP,
        KEY_CTRL_PGUP_2,
        KEY_CTRL_PGDN,
        KEY_CTRL_PGDN_2,
        '\t',
        '-',
        '+',
        '=',
        'W',
        'B',
        'M',
        'S',
        'C',
        0x1b,
    };
    return keys;
}

void DriveMouse(PageBase &page)
{
    page.OnMouseEvent(MakeMouse(BUTTON1_CLICKED, 2, 5));
    page.OnMouseEvent(MakeMouse(MOUSE_SCROLL_UP, 2, 5));
    page.OnMouseEvent(MakeMouse(MOUSE_SCROLL_DOWN, 2, 5));
    page.OnMouseEvent(MakeMouse(0, 0, 0));
}

} // namespace

int main()
{
    setenv("TERM", "xterm", 1);

    FILE *pOut = tmpfile();
    FILE *pIn = tmpfile();
    Check(pOut != nullptr && pIn != nullptr, "could not create temp streams");
    if (pOut == nullptr || pIn == nullptr)
    {
        return 1;
    }

    SCREEN *pScreen = newterm(nullptr, pOut, pIn);
    Check(pScreen != nullptr, "newterm failed");
    if (pScreen == nullptr)
    {
        return 1;
    }

    start_color();
    init_colorpairs();

    const uint32_t rows =
        static_cast<uint32_t>(LINES) > 8 ? static_cast<uint32_t>(LINES) : 24;
    const uint32_t cols =
        static_cast<uint32_t>(COLS) > 40 ? static_cast<uint32_t>(COLS) : 100;
    WINDOW *pWin = stdscr;

    Data data;

    // TableDef layout and drawing through an adapter.
    {
        Check(data.Config.Tables.empty(), "unexpected tables at startup");
        TestTable table(data.Config, rows, cols);
        Check(table.GetColumnStartPos(0) == 0,
            "first column did not start at 0");
        Check(table.GetColumnStartPos(1) == 12,
            "second column start position is wrong");
        Check(table.GetTableWidth() == 18, "table width is wrong");
        Check(table.GetEntryByRow(6) >= 0,
            "GetEntryByRow found no entry in view");

        table.DrawHeaders(pWin);
        table.DrawData(pWin);
        table.DrawEntry(pWin, 0, 6);
        table.SetSize(10, 80);
    }

    // TableRowDef header/data rows.
    {
        TableRowDef row;
        row.AddCol("A", "aa", 8, AlignCenter);
        row.AddCol("B", "bb", 8, AlignRight);
        row.SetHeaderRowCount(2);
        row.SetData(0, "left");
        row.SetData(1, "right");
        row.DrawHeaderRow(pWin, 4);
        row.DrawDataRow(pWin, 6);
        row.DrawDataRow(pWin, 7);
        row.ClrData();
        row.DrawDataRow(pWin, 8);
    }

    // Chart::Draw with auto-scaling on and off.
    {
        Chart chart("Bandwidth", "sec", "Mbps", 1, 0, 18, 70);
        const double series[] = {0.0, 12.0, 400.0, 250.0, 999.0, 3.0};
        chart.Draw(pWin, series, 6, true);
        chart.Draw(pWin, series, 6, false);
        chart.Draw(pWin, nullptr, 0, true);

        // A flat series exercises the horizontal-line drawing branch.
        const double flat[] = {5.0, 5.0, 5.0, 5.0};
        chart.Draw(pWin, flat, 4, true);

        // A steep zig-zag forces the rising/falling mark branches.
        const double zig[] = {0.0, 100.0, 0.0, 100.0, 0.0, 100.0};
        chart.Draw(pWin, zig, 6, false);
    }

    // Pages.
    {
        PageIfaces ifaces(pWin, rows, cols, data);
        ifaces.DrawHeaders();
        ifaces.DrawData();
        DriveKeys(ifaces, NavKeys());
        DriveMouse(ifaces);
        ifaces.Resize(rows, cols);
    }

    {
        PageOptions options(pWin, rows, cols, data);
        options.DrawData();
        DriveKeys(options, NavKeys());
        Check(data.Config.GetSelectedThemeIndex() <
                data.Config.GetThemes().GetCount(),
            "theme index out of range after options navigation");
    }

    {
        PageHelp help(pWin, rows, cols, data);
        help.DrawHeaders();
        help.DrawData();
        DriveKeys(help, NavKeys());
    }

    {
        GetLogStore().Add(LogSeverity::Info, "ui-test", "hello from ui test");
        GetLogStore().Add(LogSeverity::Warning, "ui-test", "a warning");
        PageLog log(pWin, rows, cols, data);
        log.DrawHeaders();
        log.DrawData();
        DriveKeys(log, NavKeys());
        DriveMouse(log);
        log.Resize(rows, cols);
    }

    {
        PageStats stats(pWin, rows, cols, data);
        stats.DrawHeaders();
        stats.DrawData();
        DriveKeys(stats, NavKeys());
        DriveMouse(stats);
        stats.Resize(rows, cols);
    }

    {
        PageRaw raw(pWin, rows, cols, data);
        raw.DrawHeaders();
        raw.DrawData();
        DriveKeys(raw, NavKeys());
        DriveMouse(raw);
        raw.ZoomIn();
        raw.ZoomOut();
        raw.PageUp();
        raw.PageDown();
        raw.CtrlHome();
        raw.CtrlEnd();
        raw.SetPacketView(PacketViewDecode);
        raw.DrawData();
        raw.SetPacketView(PacketViewGraph);
        raw.DrawData();
        raw.SetPacketView(PacketViewHex);
    }

    {
        PageList list(pWin, rows, cols, data);
        list.DrawHeaders();
        list.DrawData();
        DriveKeys(list, NavKeys());
        DriveMouse(list);
        list.Home();
        list.End();
        list.PageUp();
        list.PageDown();
        list.LineUp();
        list.LineDown();
        list.CtrlUp();
        list.CtrlDown();
        list.CtrlPageUp();
        list.CtrlPageDown();
        list.CtrlHome();
        list.CtrlEnd();
        list.Resize(rows, cols);
        Check(list.GetPacketView() == PacketViewHex ||
                list.GetPacketView() == PacketViewDecode,
            "packet view toggled to an unexpected value");
    }

    // PageView needs a table configuration; load one from the shipped views.
    {
        const std::string viewPath =
            std::string(BABYSHARK_CONFIG_DIR) + "/view_l2.xml";
        if (data.Config.LoadTablesFromXmlFile(viewPath) == STATUS_OK &&
            !data.Config.Tables.empty())
        {
            PageView view(pWin, rows, cols, data, data.Config.Tables[0].get());
            view.DrawHeaders();
            view.DrawData();
            DriveKeys(view, NavKeys());
            DriveMouse(view);
            view.Resize(rows, cols);
        }
        else
        {
            Check(false, "could not load view_l2.xml for PageView test");
        }
    }

    endwin();
    delscreen(pScreen);

    if (g_failures != 0)
    {
        std::cerr << g_failures << " UI test(s) failed\n";
        return 1;
    }

    std::cout << "UI page tests passed\n";
    return 0;
}
