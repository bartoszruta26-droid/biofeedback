#!/usr/bin/env python3
"""Check that TUI panels may touch but not cross the screen borders."""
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
    mvaddch(LINES-1,COLS-1,'Z');
    mvaddch(LINES-5,COLS-8,'N');
    const auto untouched=screenBytes();

    // Each oversized panel must leave all cells untouched, not paint a partial frame.
    drawPanel(LINES-3,COLS-8,4,8,"T");
    if (screenBytes()!=untouched) { endwin(); return 31; }
    drawPanel(LINES-4,COLS-7,4,8,"T");
    if (screenBytes()!=untouched) { endwin(); return 32; }

    // Equality is a valid fit on both boundaries. The sentinel outside remains.
    drawPanel(LINES-4,COLS-8,4,8,"T");
    const bool title=(mvinch(LINES-4,COLS-6)&A_CHARTEXT)=='T';
    const bool corner=(mvinch(LINES-1,COLS-1)&A_CHARTEXT)==(ACS_LRCORNER&A_CHARTEXT);
    const bool neighbor=(mvinch(LINES-5,COLS-8)&A_CHARTEXT)=='N';
    endwin();
    if (!title || !corner || !neighbor) return 33;
}
"""


class NcursesPanelScreenBounds(unittest.TestCase):
    def test_panel_may_touch_but_not_cross_screen_bounds(self):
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
