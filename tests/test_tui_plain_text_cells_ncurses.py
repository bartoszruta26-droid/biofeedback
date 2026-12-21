#!/usr/bin/env python3
"""Observe actual ncurses cells for one-line text with normal line breaks."""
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

int main() {
    if (!std::setlocale(LC_CTYPE,"C.UTF-8") &&
        !std::setlocale(LC_CTYPE,"C.utf8")) return 21;
    if (!initscr()) return 22;
    if (resizeterm(25,72)==ERR) { endwin(); return 23; }
    constexpr int y=3, x=52;
    mvaddch(y-1,x,'U');
    mvaddch(y+1,x,'D');
    mvaddch(y,x-1,'L');
    mvaddch(y,x+5,'R');
    drawText(y,x,"A\tB\nC\rD",5);
    wchar_t text[8]{};
    const int count=mvinnwstr(y,x,text,5);
    const bool normalized=count==5&&std::wstring(text)==L"A B C";
    const bool surrounding=(mvinch(y-1,x)&A_CHARTEXT)=='U'&&
        (mvinch(y+1,x)&A_CHARTEXT)=='D'&&(mvinch(y,x-1)&A_CHARTEXT)=='L'&&
        (mvinch(y,x+5)&A_CHARTEXT)=='R';
    endwin();
    if (!normalized) return 31;
    if (!surrounding) return 32;
}
"""


class NcursesPlainTextCells(unittest.TestCase):
    def test_tabs_and_line_breaks_do_not_move_terminal_cursor(self):
        compiler = shutil.which("c++")
        if not compiler:
            self.skipTest("C++17 compiler unavailable")
        main = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        start = main.index("std::size_t prefixBytesForColumns(")
        end = main.index("\nvoid drawPanel(", start)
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
