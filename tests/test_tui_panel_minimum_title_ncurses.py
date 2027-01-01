#!/usr/bin/env python3
"""Check native ncurses cells for minimum-size TUI panels."""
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

@FUNCTIONS@

std::string screenBytes() {
    std::string cells;
    for (int y=0;y<LINES;++y) for (int x=0;x<COLS;++x)
        cells.push_back(static_cast<char>(mvinch(y,x)&A_CHARTEXT));
    return cells;
}

int main() {
    if (!std::setlocale(LC_CTYPE,"C.UTF-8") &&
        !std::setlocale(LC_CTYPE,"C.utf8")) return 21;
    if (!initscr()) return 22;
    if (resizeterm(25,72)==ERR) { endwin(); return 23; }
    constexpr int y=4, x=10;
    mvaddch(y,x-1,'L');
    mvaddch(y,x+5,'R');
    const auto untouched=screenBytes();

    drawPanel(y,x,2,4,"X");
    if (screenBytes()!=untouched) { endwin(); return 31; }
    drawPanel(y,x,3,3,"X");
    if (screenBytes()!=untouched) { endwin(); return 32; }

    drawPanel(y,x,3,4,"");
    const auto minimal=screenBytes();
    const auto topLeft=mvinch(y,x);
    const auto bottomRight=mvinch(y+2,x+3);
    if ((topLeft&A_CHARTEXT)!=(ACS_ULCORNER&A_CHARTEXT) ||
        (bottomRight&A_CHARTEXT)!=(ACS_LRCORNER&A_CHARTEXT)) {
        endwin(); return 33;
    }
    drawPanel(y,x,3,4,"X");
    if (screenBytes()!=minimal) { endwin(); return 34; }

    drawPanel(y,x,3,5,"");
    const auto oneColumn=screenBytes();
    drawPanel(y,x,3,5,u8"界X");
    if (screenBytes()!=oneColumn) { endwin(); return 35; }
    drawPanel(y,x,3,5,"XY");
    const auto title=screenBytes();
    const auto changed=static_cast<std::size_t>(y*COLS+x+2);
    for (std::size_t i=0;i<title.size();++i) {
        if (title[i]!=(i==changed?'X':oneColumn[i])) {
            endwin(); return 36;
        }
    }
    endwin();
}
"""


class NcursesPanelMinimumSize(unittest.TestCase):
    def test_smallest_panels_draw_only_a_whole_title_cell(self):
        compiler = shutil.which("c++")
        if not compiler:
            self.skipTest("C++17 compiler unavailable")
        main = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        start = main.index("std::size_t prefixBytesForColumns(")
        end = main.index("// Caller holds live.mutex.", start)
        with tempfile.TemporaryDirectory() as work:
            source = Path(work) / "fixture.cpp"
            output = source.with_suffix("")
            source.write_text(FIXTURE.replace("@FUNCTIONS@", main[start:end]), encoding="utf-8")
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
