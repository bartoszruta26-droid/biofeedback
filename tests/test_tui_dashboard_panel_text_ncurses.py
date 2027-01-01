#!/usr/bin/env python3
"""Verify that dashboard text cannot overwrite panel borders in ncurses."""
from pathlib import Path
import errno
import os
import pty
import select
import shutil
import subprocess
import tempfile
import time
import unittest

ROOT = Path(__file__).resolve().parents[1]
FIXTURE = r"""
#include <algorithm>
#include <clocale>
#include <cwchar>
#include <curses.h>
#include <string>
#include "tui/SingleLineText.hpp"

struct LiveData {};
namespace sensor {
struct SerialCommunication {
    bool connected;
    bool isConnected() const { return connected; }
    std::string getPortName() const {
        return "/dev/synthetic-port-with-a-long-label";
    }
};
}
std::string sampleValue(const LiveData&, bool connected)
{
    return connected ? "synthetic dashboard sample" : "--";
}

@FUNCTIONS@

chtype cell(int y, int x) { return mvinch(y,x)&A_CHARTEXT; }

int check(int cols, bool connected)
{
    if (resizeterm(25,cols)==ERR || erase()==ERR) return 23;
    drawDashboard(sensor::SerialCommunication{connected}, LiveData{});
    const int left=25, content=cols-left-2;
    const int top=std::max(22,(content-3)/2);
    const int second=left+top+2;
    const auto bar=ACS_VLINE&A_CHARTEXT;
    for (int row=5;row<=8;++row) {
        if (cell(row,left)!=bar || cell(row,left+top-1)!=bar) return 31;
        if (cell(row,second)!=bar || cell(row,second+top-1)!=bar) return 32;
        if (cell(row,left+top)!=' ' || cell(row,second-1)!=' ' ||
            cell(row,second+top)!=' ') return 33;
    }
    for (int row=13;row<=15;++row) {
        if (cell(row,left+content-1)!=bar || cell(row,left+content)!=' ') return 34;
    }
    if (cell(5,left+2)!='A' || cell(5,second+2)!='S' || cell(13,left+2)!='W') return 35;
    if (cols==132 && (cell(8,left+2+27)!='r' ||
                      cell(6,second+2+38)!='a' ||
                      cell(14,left+2+57)!='.')) return 36;
    return 0;
}

int main()
{
    if (!std::setlocale(LC_CTYPE,"C.UTF-8") &&
        !std::setlocale(LC_CTYPE,"C.utf8")) return 21;
    if (!initscr()) return 22;
    int status=0;
    for (const int cols : {72, 90, 132}) {
        for (const bool connected : {false,true}) {
            status=check(cols,connected);
            if (status) { endwin(); return status; }
        }
    }
    endwin();
}
"""


class NcursesDashboardPanelText(unittest.TestCase):
    def test_dashboard_text_stays_inside_three_panel_borders(self):
        compiler = shutil.which("c++")
        if not compiler:
            self.skipTest("C++17 compiler unavailable")
        main = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        start = main.index("std::size_t prefixBytesForColumns(")
        end = main.index("// Caller holds live.mutex.", start)
        dashboard = main.index("void drawDashboard(")
        dashboard_end = main.index("void drawModule(", dashboard)
        with tempfile.TemporaryDirectory() as work:
            source = Path(work) / "fixture.cpp"
            output = source.with_suffix("")
            source.write_text(FIXTURE.replace("@FUNCTIONS@", main[start:end] + main[dashboard:dashboard_end]), encoding="utf-8")
            subprocess.run([compiler, "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            "-I", str(ROOT / "include"), str(source),
                            "-o", str(output), "-lncursesw"], check=True, timeout=30)
            master, slave = pty.openpty()
            try:
                run = subprocess.Popen([str(output)], stdin=slave, stdout=slave,
                                       stderr=subprocess.PIPE, env={**os.environ,"TERM":"xterm"},
                                       cwd=work)
                with run:
                    os.close(slave)
                    slave = -1
                    limit = time.monotonic() + 5
                    while run.poll() is None and time.monotonic() < limit:
                        if select.select([master], [], [], 0.1)[0]:
                            try:
                                os.read(master, 16384)
                            except OSError as err:
                                if err.errno != errno.EIO:
                                    raise
                                break
                    try:
                        _, errors = run.communicate(timeout=1)
                    except subprocess.TimeoutExpired:
                        run.kill()
                        run.communicate()
                        self.fail("terminal fixture timed out")
                    self.assertEqual(run.returncode, 0, errors.decode(errors="replace"))
            finally:
                os.close(master)
                if slave != -1:
                    os.close(slave)


if __name__ == "__main__":
    unittest.main()