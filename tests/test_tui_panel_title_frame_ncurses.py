#!/usr/bin/env python3
"""Read frame cells around a synthetic title written by the actual TUI."""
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
    constexpr int y=3, x=54, width=8;
    mvaddch(y-1,x+2,'U');
    mvaddch(y,x-1,'L');
    mvaddch(y,x+width,'R');
    drawPanel(y,x,4,width,"");
    const auto leftCorner=mvinch(y,x);
    const auto leftGap=mvinch(y,x+1);
    const auto rightGap=mvinch(y,x+width-2);
    const auto rightCorner=mvinch(y,x+width-1);
    const auto bottomCorner=mvinch(y+3,x+width-1);
    drawPanel(y,x,4,width,u8"A界ZQ");
    wchar_t text[8]{};
    const int count=mvinnwstr(y,x+2,text,3);
    const bool title=count==3&&std::wstring(text)==L"A界Z";
    const bool frame=mvinch(y,x)==leftCorner&&mvinch(y,x+1)==leftGap&&
        mvinch(y,x+width-2)==rightGap&&mvinch(y,x+width-1)==rightCorner&&
        mvinch(y+3,x+width-1)==bottomCorner;
    const bool adjacent=(mvinch(y-1,x+2)&A_CHARTEXT)=='U'&&
        (mvinch(y,x-1)&A_CHARTEXT)=='L'&&(mvinch(y,x+width)&A_CHARTEXT)=='R';
    endwin();
    if (!title) return 31;
    if (!frame) return 32;
    if (!adjacent) return 33;
}
"""


class NcursesPanelTitleFrame(unittest.TestCase):
    def test_title_does_not_replace_frame_or_adjacent_cells(self):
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
