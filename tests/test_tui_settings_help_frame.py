#!/usr/bin/env python3
"""Check the Settings shortcuts at the minimum panel size and above."""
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
#include <cstdint>
#include <cwchar>
#include <curses.h>
#include <mutex>
#include <string>
#include <vector>
#include "tui/SingleLineText.hpp"

namespace tui {enum class Screen {Settings};}
@FUNCTIONS@

chtype cell(int y,int x) { return mvinch(y,x)&A_CHARTEXT; }
bool shows(int row,int col,const std::string& value)
{
    for (const unsigned char ch: value) if (cell(row,col++)!=ch) return false;
    return true;
}
int check(int rows,int cols)
{
    if (resizeterm(rows,cols)==ERR || erase()==ERR) return 23;
    drawSettings();
    const int left=25,right=cols-3,bottom=rows-5;
    for (int row : {8,9,10,11,12})
        if (cell(row,right)!=(ACS_VLINE&A_CHARTEXT) || cell(row,right+1)!=' ') return 31;
    if (cell(bottom,left+2)!=(ACS_HLINE&A_CHARTEXT)) return 32;
    if (!shows(8,left+2,"Nawigacja: strzalki, Home/End, Enter") ||
        !shows(9,left+2,"Wyjscie: Q lub Esc") ||
        !shows(10,left+2,"Urzadzenia: lewo/prawo, R - skanuj") ||
        !shows(11,left+2,"C - polacz, D - rozlacz") ||
        !shows(12,left+2,"Predkosc transmisji: 115200 baud")) return 33;
    return 0;
}
int main()
{
    if (!std::setlocale(LC_CTYPE,"C.UTF-8") &&
        !std::setlocale(LC_CTYPE,"C.utf8")) return 21;
    if (!initscr()) return 22;
    for (int rows : {25, 32}) for (int cols : {72, 132})
        if (const int code=check(rows,cols)) {
            endwin(); return code;
        }
    endwin();
}
"""


class NcursesSettingsRows(unittest.TestCase):
    def test_settings_shortcuts_stay_readable_inside_frame(self):
        compiler = shutil.which("c++")
        if not compiler:
            self.skipTest("C++17 compiler unavailable")
        main = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        start = main.index("std::size_t prefixBytesForColumns(")
        end = main.index("// Caller holds live.mutex.", start)
        module = main.index("void drawModule(")
        geometry = main[module:main.index("    attron(", module)]
        geometry = geometry[geometry.index("    const int x"):].replace("info.title", '"USTAWIENIA"')
        case = main.index("    case tui::Screen::Settings:", module)
        case_end = main.index("    case tui::Screen::Dashboard:", case)
        fragment = "void drawSettings() {" + geometry + \
            "switch(tui::Screen::Settings){\n" + main[case:case_end] + "} }"
        with tempfile.TemporaryDirectory() as work:
            source = Path(work) / "fixture.cpp"
            output = source.with_suffix("")
            source.write_text(FIXTURE.replace("@FUNCTIONS@", main[start:end] + fragment), encoding="utf-8")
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