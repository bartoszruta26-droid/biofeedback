#!/usr/bin/env python3
"""Check that narrow TUI text cannot overwrite the next terminal row."""
import errno
import os
from pathlib import Path
import pty
import select
import shutil
import subprocess
from tempfile import TemporaryDirectory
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

static int cell(int y,int x){return mvinch(y,x)&A_CHARTEXT;}

int main(){
    std::setlocale(LC_CTYPE,"C");
    if(!initscr())return 20;
    if(resizeterm(25,72)==ERR){endwin();return 21;}
    mvaddch(4,0,'N');
    mvaddch(4,1,'Q');
    mvaddch(8,50,'Z');
    mvaddch(8,51,'R');
    drawText(3,COLS-1,"AB",5);
    const bool fitted=cell(3,COLS-1)=='A';
    const bool nextRowIntact=cell(4,0)=='N'&&cell(4,1)=='Q';
    drawText(8,50,"ABC",0);
    const bool zeroWidthIntact=cell(8,50)=='Z'&&cell(8,51)=='R';
    drawText(LINES-1,COLS-1,"CX");
    const bool last=cell(LINES-1,COLS-1)=='C'&&cell(LINES-2,COLS-1)==' ';
    endwin();
    if(!fitted||!last)return 31;
    if(!nextRowIntact)return 32;
    if(!zeroWidthIntact)return 33;
}
"""


class NcursesTerminalEdgeTests(unittest.TestCase):
    def test_explicit_and_implicit_limits_stop_at_right_edge(self):
        compiler = shutil.which("c++")
        if not compiler:
            self.skipTest("C++17 compiler unavailable")
        main = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        start = main.index("std::size_t prefixBytesForColumns(")
        end = main.index("\nvoid drawPanel(", start)
        with TemporaryDirectory() as work:
            source = Path(work) / "fixture.cpp"
            output = source.with_suffix("")
            source.write_text(FIXTURE.replace("@FUNCTIONS@", main[start:end]), encoding="utf-8")
            subprocess.run([compiler, "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            "-I", str(ROOT / "include"), str(source),
                            "-o", str(output), "-lncursesw"], check=True, timeout=30)
            master, slave = pty.openpty()
            try:
                with subprocess.Popen([str(output)], stdin=slave, stdout=slave,
                                      stderr=subprocess.PIPE, env={**os.environ, "TERM": "xterm"},
                                      cwd=work) as run:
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
